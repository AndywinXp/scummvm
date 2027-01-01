/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma STDC FP_CONTRACT OFF

#include "common/util.h"

#include "video/quicktime/modern/dls_voice_math.h"
#include "video/quicktime/modern/soft_synth5.h"

namespace QuickTimeModern {

namespace {

// The numbers of the controllers of the device that the synthesizer sends
enum {
	kScopePart = 3,
	kControllerBankSelect = 0,
	kControllerDataEntryMSB = 6,
	kControllerDataEntryLSB = 38,
	kControllerRpnLSB = 100,
	kControllerRpnMSB = 101,
	kControllerReverbSend = 91,
	kControllerGain = 256,
	kParameterMasterTune = 0,
	kParameterMasterVolume = 1,
	kMessagePitchBend = 224
};

union FloatBits {
	float value;
	uint32 bits;
};

} // End of anonymous namespace

SoftSynth5Part::SoftSynth5Part() : instrument(0), index(-1), owner(nullptr), noteNow(true) {
	for (int i = 0; i < 256; i++)
		controllers[i] = 0;

	resetControllers();
}

// A number of the first range is the number of a program, one of the second a drum kit, one of the third a bank
// variation; the program is in the low seven bits of the patch and the bank above them.
int32 SoftSynth5Part::devicePatch() const {
	return patchOfInstrumentNumber(instrument);
}

int32 SoftSynth5Part::patchOfInstrumentNumber(int32 number) {
	if (number < 1)
		return -1;

	if (number >= 0x4000 && number <= 0x4080)
		return number - 0x3F80 - 1;

	if (number >= 0x10000)
		return number - 0xFC00 - 1;

	number = number - 1;

	int32 program = number & 0x7F;

	return (number << 8) - (program * 256 - program);
}

int32 SoftSynth5Part::instrumentNumberOfPatch(int32 patch) {
	if (patch < 0)
		return 0;

	if (patch >= 128 && patch < 256)
		return patch + 0x3F80 + 1;

	if (patch >= 1024)
		patch = patch + 0xFC00;

	return patch + 1;
}

int32 SoftSynth5Part::setInstrument(int32 number, bool notify) {
	if (instrument == number)
		return 0;

	instrument = number;

	int32 patch = devicePatch();

	if (patch < 0)
		return 0;

	DLSMusicDevice *device = owner->device();

	if (!device)
		return 0;

	if (notify)
		device->setQueueEvents(!owner->isOffline());

	device->queueEvent((uint32)patch);

	if (notify)
		device->setQueueEvents(false);

	// The part starts again with the registered parameters of the pitch bend range (12 semitones)
	device->sendController(index, kControllerRpnLSB, 0.0f, 0);
	device->sendController(index, kControllerRpnMSB, 0.0f, 0);
	device->sendController(index, kControllerDataEntryLSB, 0.0f, 0);
	device->sendController(index, kControllerDataEntryMSB, 12.0f, 0);
	device->setWidePitchBendRange();
	return 0;
}

int32 SoftSynth5Part::playNote(int32 pitch, int32 velocity) {
	int32 patch = devicePatch();

	if (patch < 0)
		return patch;

	int32 samplePosition;

	if (!owner->isOffline()) {
		if (!noteNow) {
			owner->scheduleNote(patch, index, (uint8)pitch, (uint8)velocity);
			return 0;
		}

		samplePosition = 0;
	} else if (!noteNow) {
		samplePosition = owner->offlineSampleCount();
	} else {
		samplePosition = 0;
	}

	owner->startNote(patch, index, (uint8)pitch, (uint8)velocity, samplePosition);
	return 0;
}

// A controller without a conversion of its own is sent as the first one (the bank), with the bits of the clamped
// number read as a float, which is a number too small to be anything but 0.
void SoftSynth5Part::setController(int32 controller, int32 value) {
	if ((uint32)controller < 0x100)
		controllers[controller] = value;

	int32 clampedByte = value >> 8;

	if (clampedByte > 127)
		clampedByte = 127;

	uint16 messageController = 0;
	double messageValue;
	FloatBits integerAsFloat;

	if (controller > 67) {
		if (controller == kControllerReverbSend) {
			messageController = kControllerReverbSend;
			messageValue = (double)clampedByte;

			if (messageValue > 127.0)
				messageValue = 127.0;
		} else if (controller >= 92 && controller <= 95) {
			return;
		} else if (controller >= 113 && controller <= 118) {
			return;
		} else if (controller == 256) {
			double volume = (double)value * (double)1.52587890625e-05f;
			float volumeFloat = (float)volume;

			if (volume >= 0.0 && (double)volumeFloat < 4.0)
				owner->device()->sendController(index, kControllerGain, volumeFloat, 0);

			return;
		} else {
			integerAsFloat.bits = (uint32)clampedByte;
			messageValue = (double)integerAsFloat.value;
		}
	} else if (controller < 65) {
		switch (controller) {
		case 1:
			messageController = 1;
			messageValue = (double)clampedByte;
			break;
		case 7:
			messageController = 7;
			messageValue = (double)clampedByte;

			if (messageValue > 127.0)
				messageValue = 127.0;

			break;
		case 10: {
			int32 pan = value;

			messageController = 10;

			if (pan > 0x8FF)
				pan = (pan >> 7) + 256;

			int32 panByte = (pan - 256) >> 1;

			if (panByte < 0)
				panByte = 0;
			else if (panByte > 127)
				panByte = 127;

			messageValue = (double)panByte;
			break;
		}
		case 11:
			messageController = 11;
			messageValue = (double)clampedByte;
			break;
		case 32: {
			double bend = (double)(int16)value * 0.390625;

			messageController = kMessagePitchBend;

			if (bend < -1200.0)
				bend = -1200.0;

			if (bend > 1200.0)
				bend = 1200.0;

			messageValue = (double)(int16)dlsTruncate(bend * (double)0.00083333335f * (double)8191.0f + (double)8192.0f);
			break;
		}
		case 40: {
			double cents = (double)value * 0.390625;
			int32 semitones = dlsTruncate(cents * 0.01);
			int32 fraction = dlsTruncate((cents - (double)(100 * semitones)) * 0.63);

			if (fraction > 127) {
				fraction = fraction - 64;
				semitones = semitones + 1;
			}

			if (fraction < 0) {
				semitones = semitones - 1;
				fraction = fraction + 64;
			}

			owner->scheduleParameter(index, kControllerRpnMSB, 0.0);
			owner->scheduleParameter(index, kControllerRpnLSB, 2.0);
			owner->scheduleParameter(index, kControllerDataEntryMSB, (double)(semitones + 64));
			owner->scheduleParameter(index, kControllerRpnLSB, 1.0);
			owner->scheduleParameter(index, kControllerDataEntryMSB, (double)fraction);
			return;
		}
		case 64:
			messageController = 64;
			messageValue = (value <= 0) ? 0.0 : 64.0;
			break;
		default:
			integerAsFloat.bits = (uint32)clampedByte;
			messageValue = (double)integerAsFloat.value;
			break;
		}
	} else {
		return;
	}

	if (owner->isOffline())
		owner->setParameter(index, messageController, messageValue, owner->offlineSampleCount());
	else
		owner->scheduleParameter(index, messageController, messageValue);
}

int32 SoftSynth5Part::getController(uint32 controller) const {
	if (controller < 0x100)
		return controllers[controller];

	return 0;
}

int32 SoftSynth5Part::resetControllers() {
	for (int i = 0; i < 256; i++)
		controllers[i] = 0;

	controllers[7] = 0x7FFF;
	controllers[11] = 0x7FFF;
	controllers[42] = 0x7FFF;
	controllers[43] = 0x7FFF;
	controllers[10] = 384;

	if (owner) {
		owner->clearEvents();

		int32 result = devicePatch();

		if (result >= 0) {
			owner->device()->resetChannel(index);
			return 0;
		}

		return result;
	}

	return 0;
}

int32 SoftSynth5Part::reset() {
	return resetControllers();
}

SoftSynth5::SoftSynth5(DLSCollection *collection, DLSEffectFactory factory, double sampleRate) : _collection(collection),
		_effectFactory(factory), _sampleRate(sampleRate), _offline(true), _initialized(false), _initResult(0), _offlineSampleCount(0), _events(nullptr) {
}

SoftSynth5::~SoftSynth5() {
	_device.reset();
}

void SoftSynth5::setEvents(SoftSynth5Events *events) {
	_events = events;
	_offline = events == nullptr;
}

void SoftSynth5::startNote(int32 patch, int32 group, uint8 pitch, uint8 velocity, int32 offsetSampleFrame) {
	if (!_device)
		return;

	DLSNoteEvent note;

	note.key = (float)pitch;
	note.velocity = (float)velocity;
	_device->startNote((uint32)patch, group, offsetSampleFrame, note);
}

void SoftSynth5::setParameter(int32 element, int32 parameter, double value, int32 offsetSampleFrame) {
	if (_device)
		_device->sendController(element, parameter, (float)value, offsetSampleFrame);
}

void SoftSynth5::scheduleNote(int32 patch, int32 group, uint8 pitch, uint8 velocity) {
	if (_events)
		_events->scheduleNote(patch, group, pitch, velocity);
}

void SoftSynth5::scheduleParameter(int32 element, uint16 parameter, double value) {
	if (_events)
		_events->scheduleParameter(element, parameter, value);
}

void SoftSynth5::clearEvents() {
	if (_events)
		_events->clear();
}

void SoftSynth5::prepareInstrumentNumber(int32 instrumentNumber) const {
	int32 patch = SoftSynth5Part::patchOfInstrumentNumber(instrumentNumber);

	if (patch < 0 || !_collection)
		return;

	uint32 program = (uint32)patch & 0x7F;
	const DLSInstrument *instrument = _collection->findInstrument(program, (uint32)patch >> 7);

	if (!instrument)
		instrument = _collection->findInstrument(program, program >> 7);

	if (instrument)
		_collection->prepare(*instrument);
}

int32 SoftSynth5::ensureInitialized() {
	if (_initResult)
		return _initResult;

	if (_initialized)
		return 0;

	Common::ScopedPtr<DLSMusicDevice> device(new DLSMusicDevice(_collection));

	// With a clock the reverb is a unit of the graph and the device has two outputs
	device->setEffectsEnabled(_offline);
	device->setEffectFactory(_offline ? _effectFactory : nullptr);
	device->setSampleRate((float)_sampleRate);

	if (!device->initialize()) {
		_initResult = -1;
		return _initResult;
	}

	_device.reset(device.release());

	SoftSynth5Part model;

	model.index = -1;
	model.owner = nullptr;
	model.noteNow = true;
	model.resetControllers();
	_parts.resize(kPartCount);

	for (int i = 0; i < kPartCount; i++)
		_parts[i] = model;

	_initialized = true;

	for (int i = 0; i < kPartCount; i++) {
		_parts[i].index = i;
		_parts[i].owner = this;
	}

	return 0;
}

int32 SoftSynth5::getPart(int32 partNumber, SoftSynth5Part **part) {
	int32 result = ensureInitialized();

	if (result)
		return result;

	if (partNumber < 0) {
		*part = nullptr;
		return kIllegalPartErr;
	}

	uint32 partCount = _parts.size();

	if ((uint32)partNumber >= partCount) {
		int32 missing = partNumber - (int32)partCount + 1;

		if (missing >= 50) {
			*part = nullptr;
			return kIllegalPartErr;
		}

		SoftSynth5Part model;

		model.index = -1;
		model.owner = nullptr;
		model.noteNow = true;
		model.resetControllers();

		while (missing > 0) {
			uint32 newIndex = _parts.size();

			_parts.push_back(model);
			_parts[newIndex].index = (int32)newIndex;
			_parts[newIndex].owner = this;
			missing--;
		}
	}

	*part = &_parts[partNumber];
	return 0;
}

int32 SoftSynth5::setPartInstrumentNumber(int32 partNumber, int32 instrumentNumber) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result)
		return part->setInstrument(instrumentNumber, false);

	return result;
}

int32 SoftSynth5::setPartInstrumentNumberNotifying(int32 partNumber, int32 instrumentNumber) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result)
		return part->setInstrument(instrumentNumber, true);

	return result;
}

int32 SoftSynth5::getPartInstrumentNumber(int32 partNumber) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result)
		return part->instrument;

	return result;
}

int32 SoftSynth5::playNote(int32 partNumber, int32 pitch, int32 velocity) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result) {
		int32 playedPitch = pitch;

		// A pitch above 127 is a pitch with a fraction, and its integer part is played
		if (pitch > 127)
			playedPitch = pitch >> 8;

		part->playNote(playedPitch, velocity);
	}

	return result;
}

int32 SoftSynth5::setPartController(int32 partNumber, int32 controller, int32 value) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result) {
		// The controller 115 is the volume of the whole device too
		if (controller == 115)
			result = setMasterVolume(value);

		part->setController(controller, value);
	}

	return result;
}

int32 SoftSynth5::getPartController(int32 partNumber, int32 controller) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result)
		return part->getController((uint32)controller);

	return result;
}

int32 SoftSynth5::resetPart(int32 partNumber) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result)
		part->reset();

	return result;
}

int32 SoftSynth5::setPart(int32 partNumber, int32 midiChannel, int32 polyphony) {
	SoftSynth5Part *part;

	return getPart(partNumber, &part);
}

int32 SoftSynth5::setPartKnob(int32 partNumber, int32 knob, int32 value) {
	SoftSynth5Part *part;
	int32 result = getPart(partNumber, &part);

	if (!result && knob == 0x10000)
		part->noteNow = value != 0;

	return result;
}

int32 SoftSynth5::setMasterVolume(int32 fixedVolume) {
	int32 result = ensureInitialized();

	if (result)
		return result;

	double linear = (double)fixedVolume * (double)1.52587890625e-05f;

	if (linear > 1.0)
		linear = 1.0;

	double decibels = dlsLinearToDecibels(linear);

	_device->setMasterController(kParameterMasterVolume, (float)decibels);
	return 0;
}

int32 SoftSynth5::setMasterTune(int32 masterTune) {
	ensureInitialized();

	float tune = (float)((double)masterTune * 0.0000152587890625 * 100.0);

	_device->setMasterController(kParameterMasterTune, tune);
	return 0;
}

int32 SoftSynth5::getMasterTune() {
	float cents = 0.0f;

	ensureInitialized();
	_device->getMasterController(kParameterMasterTune, &cents);
	return dlsTruncate((double)cents * 0.01 * 65536.0);
}

void SoftSynth5::findTone(bool synthesizerIsSoftware, uint32 number, uint32 gmNumber, uint32 *instrumentNumberOut, int32 *flagsOut) {
	int32 flags;

	if (number < 0x20000 || number > 0x2FFFF) {
		if (number && number <= 0x80 && ((gmNumber && gmNumber <= 0x80) || (gmNumber >= 0x4000 && gmNumber <= 0x4080)))
			number = gmNumber;

		if (!number || number == 0xFFFFFFFFu)
			number = gmNumber;

		if (!gmNumber)
			gmNumber = number;

		if (gmNumber >= 0x81 && gmNumber <= 0x3FFF)
			gmNumber = (((uint8)gmNumber - 1) & 0x7F) + 1;

		if ((number && number <= 0x80) || (number >= 0x81 && number <= 0x3FFF) || (number >= 0x4000 && number <= 0x4080)) {
			flags = (synthesizerIsSoftware ? 1 : 0) | 8;
		} else {
			flags = (synthesizerIsSoftware ? 1 : 0) | 0x10;
			number = gmNumber;
		}
	} else {
		flags = 9;
		number = (number & 0xFFFF) | (number & 0x10000);
	}

	if (flagsOut)
		*flagsOut = flags;

	if (instrumentNumberOut)
		*instrumentNumberOut = number;
}

void SoftSynth5::convertFloatsToSigned16(const float *source, int16 *destination, int32 count) {
	for (int32 i = 0; i < count; i++) {
		int32 value = dlsTruncate((double)source[i] * 32768.0);

		if (value > 0x7FFF)
			value = 0x7FFF;
		else if (value < -32768)
			value = -32768;

		destination[i] = (int16)value;
	}
}

void SoftSynth5::renderBlock(int16 *out, int32 frames) {
	if (ensureInitialized() || frames <= 0 || frames > kBlockFrames) {
		memset(out, 0, MAX<int32>(frames, 0) * 2 * sizeof(int16));
		return;
	}

	const float *samples = _device->render(_offlineSampleCount, frames, 0);

	_offlineSampleCount += frames;

	if (!samples) {
		memset(out, 0, frames * 2 * sizeof(int16));
		return;
	}

	convertFloatsToSigned16(samples, out, frames * 2);
}

} // End of namespace QuickTimeModern
