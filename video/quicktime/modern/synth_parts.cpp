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

#include "video/quicktime/modern/synth_engine.h"

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/synth_math.h"

namespace QuickTimeModern {

namespace {

bool isValidPart(int32 partNumber) {
	return partNumber >= 1 && partNumber <= kSynthPartCount;
}

// The controller slots, in the order that a part gets their defaults
const int8 kControllerOrder[14] = {12, 3, 1, 2, 11, 5, 6, 7, 8, 9, 10, 4, 13, 14};

enum {
	kControllerVolume = 1,
	kControllerExpression = 2,
	kControllerPortamentoTime = 3,
	kControllerPortamentoSwitch = 4,
	kControllerSustainPedal = 10,
	kControllerPan = 11,
	kControllerModWheel = 12
};

} // End of anonymous namespace

int32 SynthEngine::setPart(int32 partNumber, int32 midiChannel, int32 polyphony) {
	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	int32 partIndex = partNumber - 1;
	int32 total = 0;
	for (int i = 0; i < kSynthPartCount; i++)
		total += _parts[i].polyphony;

	SynthPart &part = _parts[partIndex];
	if (polyphony == 0 && part.polyphony == 0)
		return 0;

	if (polyphony - part.polyphony + total > kMaxPartPolyphony)
		return kSynthIllegalVoiceAllocation;

	setPartInstrumentIndex(partIndex, 0);
	applyDefaultControllers(partIndex);
	part.polyphony = polyphony;
	part.requestedInstrumentID = 0;
	part.resolvedInstrumentID = 0;
	part.name.clear();
	part.nameStale = false;
	return 0;
}

int32 SynthEngine::getPart(int32 partNumber, int32 &midiChannel, int32 &polyphony) const {
	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	midiChannel = 0;
	polyphony = _parts[partNumber - 1].polyphony;
	return 0;
}

// The part has an instrument for the entry of the cache and tells the mixer.
void SynthEngine::setPartInstrumentIndex(int32 partIndex, int32 entry) {
	SynthPart &part = _parts[partIndex];

	part.instrumentIndex = 0;
	part.requestedInstrumentID = 0;
	part.resolvedInstrumentID = 0;

	if (entry) {
		const SynthInstrument *instrument = _cache.instrument(entry);
		part.instrumentIndex = entry;
		part.requestedInstrumentID = instrument->requestedNumber;
		if (!part.requestedInstrumentID)
			part.requestedInstrumentID = -1;

		part.resolvedInstrumentID = _cache.resolvedNumber(entry);
	}

	_runtime[partIndex].instrumentIndex = entry;
}

int32 SynthEngine::setPartInstrumentNumber(int32 partNumber, uint32 instrumentNumber) {
	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	return setPartInstrument(partNumber - 1, instrumentNumber);
}

int32 SynthEngine::setPartInstrument(int32 partIndex, uint32 instrumentNumber) {
	SynthPart &part = _parts[partIndex];
	int32 result = 0;
	int32 resolved;

	result = _cache.resolve((int32)instrumentNumber, resolved);
	if (!result && part.resolvedInstrumentID != resolved) {
		setPartInstrumentIndex(partIndex, 0);

		int32 entry = _cache.acquire(resolved, result);
		if (entry) {
			part.resolvedInstrumentID = resolved;
			setPartInstrumentIndex(partIndex, entry);
		}
	}

	if (!result)
		rebuildPartKnobs(partIndex);

	part.nameStale = true;
	return result;
}

int32 SynthEngine::getPartInstrumentNumber(int32 partNumber) const {
	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	return _parts[partNumber - 1].requestedInstrumentID;
}

// The knobs of the part are those of the instrument over the defaults, and the mixer gets them.
void SynthEngine::rebuildPartKnobs(int32 partIndex) {
	SynthPart &part = _parts[partIndex];

	for (int k = 0; k < kSynthKnobCount; k++)
		part.knobs[k] = _data.instrumentKnobDefault(k);

	const SynthInstrument *instrument = _cache.instrument(part.instrumentIndex);
	if (instrument)
		instrument->applyKnobs(part.knobs, kSynthKnobCount);

	// Every knob that has a value is handed on
	for (int k = 1; k < kSynthKnobCount; k++) {
		if (part.knobs[k] != kSynthKnobUnset)
			applyKnob(partIndex, k + 0x2000000, part.knobs[k]);
	}
}

void SynthEngine::applyKnob(int32 partIndex, int32 knobID, int32 value) {
	SynthPartRuntime &runtime = _runtime[partIndex];

	if (knobID < 0x2000040)
		runtime.knobs[knobID & 0xFFFFFF] = value;

	switch (knobID & 0xFFFFFF) {
	case 11:
	case 23:
	case 36:
	case 37:
		updateVoiceDerivedPosition(runtime);
		break;
	default:
		break;
	}
}

void SynthEngine::applyDefaultControllers(int32 partIndex) {
	SynthPart &part = _parts[partIndex];

	for (int i = 0; i < 14; i++)
		part.controllers[kControllerOrder[i]] = _data.controllerDefault(kControllerOrder[i]);

	for (int i = 0; i < 14; i++)
		applyController(partIndex, kControllerOrder[i], part.controllers[kControllerOrder[i]]);
}

int32 SynthEngine::playNote(int32 partNumber, int32 pitch, int32 velocity) {
	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	int32 partIndex = partNumber - 1;
	const SynthPart &part = _parts[partIndex];
	if (part.polyphony == 0)
		return kSynthIllegalPart;

	int32 scaledPitch = pitch < 128 ? pitch << 8 : pitch;
	if (!velocity || !part.pendingInstrumentID)
		startOrStopVoice(partIndex, scaledPitch, velocity);

	return 0;
}

// A controller is a slot of the part, or the number of a MIDI controller that has a slot.
int32 SynthEngine::resolveController(int32 requested, int32 &resolved, int32 *value, bool clamp) const {
	int32 slot = requested;
	resolved = 0;

	if (((uint32)requested & 0xFF000000) == 0x03000000) {
		if (requested >= 0x0300000F)
			return kSynthIllegalController;
	} else {
		int controller = 1;
		while (_data.controllerNumber(controller) != (uint32)requested) {
			if (++controller >= 15)
				return kSynthIllegalController;
		}

		slot = controller + 0x03000000;
	}

	if (clamp && value) {
		int32 v = *value;

		switch (slot) {
		case 0x03000003:
		case 0x0300000A:
		case 0x0300000B:
		case 0x0300000C:
		case 0x0300000D:
		case 0x0300000E:
			if ((uint32)v > 0x7FFF) {
				*value = 0x7FFF;
				resolved = slot;
				return 0;
			}

			break;
		case 0x03000005:
			if (v < -0x7F00) {
				*value = -0x7F00;
				resolved = slot;
				return 0;
			}

			if (v > 0x7F00)
				v = 0x7F00;

			break;
		default:
			break;
		}

		*value = v;
	}

	resolved = slot;
	return 0;
}

int32 SynthEngine::setPartController(int32 partNumber, int32 controller, int32 value) {
	switch (controller) {
	case 114:
		_masterTune = value;
		return 0;
	case 115:
		_masterVolume = value;
		for (int i = 0; i < kSynthPartCount; i++)
			_runtime[i].outputGain = kSentinel;

		return 0;
	case 116:
		setKnob(0x01000005, value);
		return 0;
	case 117:
		setKnob(0x0100001F, value);
		return 0;
	default:
		break;
	}

	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	int32 resolved;
	int32 result = resolveController(controller, resolved, &value, true);
	if (result)
		return result;

	_parts[partNumber - 1].controllers[resolved & 0xFFFFFF] = value;
	applyController(partNumber - 1, resolved & 0xFFFFFF, value);
	return 0;
}

int32 SynthEngine::getPartController(int32 partNumber, int32 controller) const {
	if (controller == 114)
		return _masterTune;

	if (controller == 115)
		return _masterVolume;

	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	int32 resolved;
	int32 result = resolveController(controller, resolved, nullptr, false);
	if (!result)
		result = _parts[partNumber - 1].controllers[resolved & 0xFFFFFF];

	if (controller == 10 && result == 0x180)
		result = 0;

	return result;
}

// The values that a controller has for the mixer are not those that it was given: the levels are
// doubled and a wide pan is compressed.
void SynthEngine::applyController(int32 partIndex, int32 slot, int32 value) {
	SynthPartRuntime &runtime = _runtime[partIndex];

	switch (slot) {
	case 1:
	case 2:
	case 8:
	case 9:
		runtime.outputGain = kSentinel;
		value += value;
		break;
	case kControllerPan:
		if (value > 0x8FF)
			value = (value >> 7) + 0x100;

		break;
	default:
		break;
	}

	runtime.controllers[slot] = value;

	switch (slot) {
	case kControllerPortamentoTime:
	case kControllerPortamentoSwitch:
		updateVoiceRateIndex(runtime);
		break;
	case kControllerSustainPedal:
		updateMatchingVoices(partIndex, value);
		break;
	case kControllerModWheel:
		updateVoiceDerivedPosition(runtime);
		break;
	default:
		break;
	}
}

// The depth of the two low frequency oscillators is the knob plus the modulation wheel scaled by a
// knob.
void SynthEngine::updateVoiceDerivedPosition(SynthPartRuntime &runtime) {
	runtime.lfoBDepth = runtime.knobs[23] + synthMulDivRound(runtime.controllers[kControllerModWheel], runtime.knobs[37], 0x8000);
	runtime.lfoADepth = runtime.knobs[11] + synthMulDivRound(runtime.controllers[kControllerModWheel], runtime.knobs[36], 0x8000);
}

// The glide of a note to the next one: the time controller is taken through three straight
// segments of the exponent of a power of two. 0xFFFF is no glide.
void SynthEngine::updateVoiceRateIndex(SynthPartRuntime &runtime) {
	int32 time = runtime.controllers[kControllerPortamentoTime] >> 8;

	if (runtime.controllers[kControllerPortamentoSwitch] < 0x4000 || time < 1 || time > 127) {
		runtime.portamentoStep = 0xFFFF;
		return;
	}

	int32 lowTime, highTime, lowExponent, highExponent;

	if (time > 8) {
		if (time > 120) {
			lowTime = 120;
			highTime = 127;
			lowExponent = -128830;
			highExponent = -346536;
		} else {
			lowTime = 8;
			highTime = 120;
			lowExponent = 410454;
			highExponent = -128830;
		}
	} else {
		lowTime = 1;
		highTime = 8;
		lowExponent = 628160;
		highExponent = 410454;
	}

	int32 exponent = synthMulDivRound(time - lowTime, highExponent - lowExponent, highTime - lowTime);
	QuickTime::Fixed rate = synthFixExp2(lowExponent + exponent);
	runtime.portamentoStep = (QuickTime::fixMul(rate, _controlMilliseconds16) >> 16) + 1;
}

// A pedal that goes down or up reaches the voices that the part plays.
void SynthEngine::updateMatchingVoices(int32 partIndex, int32 value) {
	bool pedalDown = value >= 0x4000;

	for (int i = 0; i < kVoiceCount; i++) {
		SynthVoice &voice = _voices[i];
		if (voice.volumeEnvelope.stage > 0 && voice.partIndex == partIndex) {
			voice.volumeEnvelope.pedalChange(pedalDown);
			voice.envelopeB.pedalChange(pedalDown);
			voice.envelopeC.pedalChange(pedalDown);
		}
	}
}

// The notes of the part stop at once.
void SynthEngine::cancelPartNotes(int32 partIndex) {
	for (int i = 0; i < kVoiceCount; i++) {
		if (_voices[i].partIndex == partIndex)
			_voices[i].volumeEnvelope.stage = 0;
	}
}

int32 SynthEngine::resetPart(int32 partNumber) {
	if (partNumber == 0) {
		for (int i = 1; i <= kSynthPartCount; i++)
			resetPart(i);

		return 0;
	}

	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	int32 partIndex = partNumber - 1;
	SynthPart &part = _parts[partIndex];

	cancelPartNotes(partIndex);
	if (part.polyphony != 0) {
		_runtime[partIndex].instrumentIndex = part.instrumentIndex;

		for (int i = 0; i < kSynthControllerCount; i++)
			part.controllers[i] = _data.controllerDefault(i);

		for (int slot = 1; slot < 15; slot++)
			applyController(partIndex, slot, part.controllers[slot]);
	}

	return 0;
}

int32 SynthEngine::setPartKnob(int32 partNumber, int32 knobID, int32 value) {
	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	int32 partIndex = partNumber - 1;
	SynthPart &part = _parts[partIndex];
	if (part.requestedInstrumentID == 0)
		return kSynthIllegalPart;

	int32 slot;
	int32 result = _data.lookupKnob(knobID, slot, &value, nullptr, SynthData::kInstrumentKnobs);
	if (!result && slot) {
		part.knobs[slot & 0xFFFFFF] = value;
		applyKnob(partIndex, slot, value);
	}

	return result;
}

int32 SynthEngine::getPartKnob(int32 partNumber, int32 knobID) const {
	if (!isValidPart(partNumber))
		return kSynthIllegalPart;

	const SynthPart &part = _parts[partNumber - 1];
	if (part.requestedInstrumentID == 0)
		return kSynthIllegalPart;

	int32 slot;
	SynthKnobRecord record;
	int32 result = _data.lookupKnob(knobID, slot, nullptr, &record, SynthData::kInstrumentKnobs);
	if (!result && slot) {
		int32 value = part.knobs[slot & 0xFFFFFF];
		return value == kSynthKnobUnset ? value : CLIP(value, record.lowValue, record.highValue);
	}

	return result;
}

// The settings are kept. The ones that decide how the output is made (the share of the processor,
// the number of voices and the low latency mode) make the original start its renderer again, which
// clears its buffers; the configuration that it then chooses is the one that this engine always
// has.
int32 SynthEngine::setKnob(int32 knobID, int32 value) {
	int32 slot;
	int32 result = _data.lookupKnob(knobID, slot, &value, nullptr, SynthData::kGlobalKnobs);
	if (result || !slot)
		return result;

	int32 *cell;
	if (((uint32)slot & 0xFF000000) == 0x0F000000)
		cell = &_statisticKnobValues[slot & 0xFFFFFF];
	else
		cell = &_globalKnobValues[slot & 0xFFFFFF];

	bool changed = *cell != value;
	*cell = value;

	if (changed && (slot == 0x01000005 || slot == 0x0100001F || slot == 0x01000020))
		restartRenderer();

	return result;
}

void SynthEngine::restartRenderer() {
	allocateMixBuffer(_mixBuffer, kSliceFrames * 4);
	allocateMixBuffer(_reverbBuffer, kSliceFrames * (uint32)(QuickTime::fixDiv(300, _blockMilliseconds16) + 1));
	buildFilterCosineTable();

	_masterVolume = 0x7FFF;
	for (int i = 0; i < kVoiceCount; i++) {
		_voices[i].pitchCacheKey = kSentinel;
		_voices[i].controlCountdown = 0;
	}
}

int32 SynthEngine::getKnob(int32 knobID) const {
	int32 slot;
	SynthKnobRecord record;
	int32 result = _data.lookupKnob(knobID, slot, nullptr, &record, SynthData::kGlobalKnobs);
	if (result || !slot)
		return result;

	if (((uint32)slot & 0xFF000000) == 0x0F000000)
		return _statisticKnobValues[slot & 0xFFFFFF];

	return _globalKnobValues[slot & 0xFFFFFF];
}

int32 SynthEngine::setMasterTune(uint16 masterTune) {
	_masterTune = masterTune;
	return 0;
}

} // End of namespace QuickTimeModern
