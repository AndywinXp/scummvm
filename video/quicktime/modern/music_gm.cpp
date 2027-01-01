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

#include "video/quicktime/modern/music_gm.h"

#include "common/endian.h"

#include "video/quicktime/common/fixmath.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const uint32 kGeneralMidiType = MKTAG('g', 'm', ' ', ' ');
const uint32 kLastInstrument = 16512;

// The channels that melodic parts take (all but the tenth) and the one of the drums, as bits of a
// mask
const uint32 kMelodicChannelMask = 0xFDFF;
const uint32 kDrumChannelMask = 0x0200;

// What the part is reset to: the controllers that are set to a value, in the order they go out
const uint8 kResetControllers[][2] = {
	{120, 0}, {121, 0}, {123, 0}, {8, 64}, {10, 64}, {7, 127}, {65, 127},
	{5, 0}, {100, 0}, {101, 0}, {6, 24}, {38, 0}, {100, 127}, {101, 127}
};

const uint8 kGeneralMidiOn[] = {0x7E, 0x7F, 0x09, 0x01};

bool isValidInstrument(uint32 number) {
	return (number >= 1 && number <= 128) || (number > 0x4000 && number <= 0x4080);
}

// The instrument of the synthesizer that a tone is: the General MIDI number when it names an
// instrument or a drum kit, and the first instrument for the others
uint32 findInstrument(uint32 gmNumber) {
	if ((gmNumber == 0 || gmNumber > 128) && (gmNumber <= 0x4000 || gmNumber >= kLastInstrument))
		return 1;

	return gmNumber;
}

} // End of anonymous namespace

void GeneralMidiSynth::Channel::resetRequested() {
	memset(requested, 0, sizeof(requested));
	requested[7] = 0x7FFF;
	requested[11] = 0x7FFF;
}

GeneralMidiSynth::GeneralMidiSynth(MusicOutput *output, DisposeAfterUse::Flag dispose)
		: _ownedOutput(dispose == DisposeAfterUse::YES ? output : nullptr), _output(output), _melodicInUse(0), _drumsInUse(0), _reset(false),
		_resetEndsNotes(false) {
	_parts.resize(kMelodicParts + kDrumParts);
	memset(_channelInUse, 0, sizeof(_channelInUse));
}

GeneralMidiSynth::~GeneralMidiSynth() {
	for (uint i = 0; i < _channels.size(); i++) {
		if (_channels[i].open)
			closeChannel(i + 1);
	}
}

void GeneralMidiSynth::sendShort(uint8 status, uint8 first, uint8 second) {
	_output->send((uint32)status | ((uint32)first << 8) | ((uint32)second << 16));
}

void GeneralMidiSynth::sendShort(uint8 status, uint8 first) {
	_output->send((uint32)status | ((uint32)first << 8));
}

GeneralMidiSynth::Channel *GeneralMidiSynth::channelOf(uint32 channel) {
	if (!channel || channel > _channels.size() || !_channels[channel - 1].open)
		return nullptr;

	return &_channels[channel - 1];
}

uint32 GeneralMidiSynth::openChannel(const TuneNoteRequest &request) {
	if (!request.instrumentNumber && !request.hasInstrumentName && !request.gmNumber)
		return 0;

	// A drum kit goes to the part of the drums; the synthesizer of the request names the number
	// that tells
	bool percussion;
	if (request.synthesizerType == kGeneralMidiType) {
		if (request.instrumentNumber)
			percussion = (request.instrumentNumber >= 0x4000 && request.instrumentNumber <= kLastInstrument) ||
				(request.instrumentNumber >= 49152 && request.instrumentNumber <= 0xFFFF);
		else
			percussion = request.gmNumber >= 0x4000 && request.gmNumber <= kLastInstrument;
	} else {
		percussion = (int32)request.gmNumber >= 0x4000;
	}

	const uint32 mask = percussion ? kDrumChannelMask : kMelodicChannelMask;
	uint midi = 0;
	while (midi < 16 && (!((mask >> midi) & 1) || _channelInUse[midi]))
		midi++;

	if (midi == 16)
		return 0;

	const uint first = percussion ? kMelodicParts : 0;
	const uint last = percussion ? kMelodicParts + kDrumParts : kMelodicParts;
	uint index = first;
	while (index < last && _parts[index].midiChannel)
		index++;

	if (index == last)
		return 0;

	int polyphony = request.polyphony;
	if (polyphony < 0)
		polyphony = 2;

	int total = 0;
	for (uint i = 0; i < _parts.size(); i++)
		total += _parts[i].polyphony;

	if (total + polyphony > kVoices)
		return 0;

	// The device is told to start from a clean state the first time that a part is asked for
	if (!_reset) {
		_output->sysEx(kGeneralMidiOn, sizeof(kGeneralMidiOn));
		_reset = true;
	}

	_channelInUse[midi] = true;
	Part &part = _parts[index];
	part.midiChannel = (int)midi + 1;
	part.polyphony = polyphony;
	part.instrument = 0;
	resetPart(part);

	uint slot = 0;
	while (slot < _channels.size() && _channels[slot].open)
		slot++;

	if (slot == _channels.size())
		_channels.push_back(Channel());

	Channel &channel = _channels[slot];
	channel = Channel();
	channel.open = true;
	channel.percussion = percussion;
	channel.part = (int)index;
	channel.instrumentNumber = request.instrumentNumber;
	channel.gmNumber = request.gmNumber;

	if (percussion)
		_drumsInUse++;
	else
		_melodicInUse++;

	setPartInstrument(part, findInstrument(request.gmNumber));
	setVolume(slot + 1, channel.volume);
	return slot + 1;
}

void GeneralMidiSynth::closeChannel(uint32 channel) {
	Channel *info = channelOf(channel);
	if (!info)
		return;

	Part &part = _parts[info->part];
	if (part.midiChannel && part.polyphony)
		resetPart(part);

	_channelInUse[part.midiChannel - 1] = false;
	part = Part();
	if (info->percussion)
		_drumsInUse--;
	else
		_melodicInUse--;

	info->open = false;
}

uint32 GeneralMidiSynth::openChannelCount() const {
	return _melodicInUse + _drumsInUse;
}

uint32 GeneralMidiSynth::midiChannelOf(uint32 channel) const {
	if (!channel || channel > _channels.size() || !_channels[channel - 1].open)
		return 0;

	return _parts[_channels[channel - 1].part].midiChannel;
}

void GeneralMidiSynth::resetPart(Part &part) {
	if (_resetEndsNotes) {
		for (uint note = 0; note < kControllers; note++) {
			if (part.noteSounding[note])
				sendShort(0x90 + (uint8)(part.midiChannel - 1), (uint8)note, 0);
		}
	}

	memset(part.noteSounding, 0, sizeof(part.noteSounding));
	const uint8 status = 0xB0 + (uint8)(part.midiChannel - 1);
	for (uint i = 0; i < ARRAYSIZE(kResetControllers); i++)
		sendShort(status, kResetControllers[i][0], kResetControllers[i][1]);

	memset(part.controller, 0, sizeof(part.controller));
	part.controller[7] = 0x7FFF;
	part.controller[11] = 0x7FFF;
	part.bendActive = false;
	part.sounding = 0;
	part.volumeScale = 0x10000;
}

void GeneralMidiSynth::setPartInstrument(Part &part, uint32 instrument) {
	if (!part.midiChannel || !isValidInstrument(instrument))
		return;

	sendShort(0xC0 + (uint8)(part.midiChannel - 1), (uint8)((instrument - 1) & 0x7F));
	part.instrument = (int)instrument;
}

int32 GeneralMidiSynth::volumeController(const Channel &channel, int32 value) const {
	return fixMul(channel.volume, value);
}

// The balance that the part has makes the value of the pan controller: 384 is the middle, and the
// balance moves it
int32 GeneralMidiSynth::balanceController(const Channel &channel, int32 range) const {
	int32 clamped = range;
	int32 balance = channel.balance;
	if (range < 256 || range > 512)
		clamped = 384;

	if (balance < -128 || balance > 128)
		balance = 0;

	const int32 scaled = (balance * clamped) >> 7;
	if (balance <= 0)
		return clamped + scaled - 2 * balance;

	return 4 * balance - scaled + clamped;
}

void GeneralMidiSynth::setPartController(Part &part, int32 controller, int32 value) {
	if (!part.midiChannel || controller < 1 || controller > kControllers)
		return;

	int32 sent = value;
	if (controller == 7) {
		// A volume that is more than the most of the controller makes the notes louder
		if (sent <= 0x7FFF) {
			part.volumeScale = 0x10000;
		} else {
			part.volumeScale = sent + sent;
			sent = 0x7FFF;
		}
	}

	// The controller after the last one is the flag of the notes that are bent, and no message goes
	// out for it
	if (controller == kControllers) {
		part.bendActive = (int16)sent != 0;
		return;
	}

	part.controller[controller] = (int16)sent;

	const uint8 status = 0xB0 + (uint8)(part.midiChannel - 1);
	if (controller == 32) {
		// The controller 32 bends the pitch of the note that is sounding
		int32 bend = 4 * ((int32)(uint8)part.sounding + (int32)(int16)sent) / 3 + 0x2000;
		bend = bend < 0 ? 0 : (bend > 0x3FFF ? 0x3FFF : bend);
		sendShort(0xE0 + (uint8)(part.midiChannel - 1), (uint8)(bend & 0x7F), (uint8)(bend >> 7));
		return;
	}

	if (controller == 10) {
		// The pan: 0 is the middle, and the values from 256 to 511 go from the left to the right
		if (!sent) {
			sent = 0x4000;
		} else if (sent >= 256) {
			sent = sent < 512 ? (sent & 0xFF) << 7 : 32512;
		} else {
			sent = 0;
		}
	} else if (controller >= 32) {
		sendShort(status, (uint8)controller, (uint8)((sent & 0x7F00) >> 8));
		return;
	}

	// The controllers below 32 have a second byte on the controller 32 higher
	sendShort(status, (uint8)controller, (uint8)((sent & 0x7F00) >> 8));
	sendShort(status, (uint8)(controller + 32), (uint8)((sent & 0xFE) >> 1));
}

void GeneralMidiSynth::playPartNote(Part &part, int32 pitch, int32 velocity) {
	if (!part.midiChannel)
		return;

	int32 scaled = velocity;
	if (velocity && part.volumeScale > 0x10000) {
		scaled = fixMul(velocity, part.volumeScale);
		if (scaled > 127)
			scaled = 127;
	}

	const uint8 noteStatus = 0x90 + (uint8)(part.midiChannel - 1);
	int32 note = pitch;
	if (part.bendActive && pitch < 256)
		note = pitch << 8;

	if (note <= 256) {
		sendShort(noteStatus, (uint8)(note & 0x7F), (uint8)scaled);
		part.noteSounding[note & 0x7F] = scaled != 0;
		return;
	}

	// A note with a fraction of a semitone is played on the note below and the pitch is bent
	if (!part.bendActive) {
		sendShort(0xB0 + (uint8)(part.midiChannel - 1), 120, 0);
		part.bendActive = true;
	}

	if (!scaled) {
		if (part.sounding == note) {
			sendShort(noteStatus, (uint8)(part.sounding >> 8), 0);
			part.noteSounding[(part.sounding >> 8) & 0x7F] = false;
			part.sounding = 0;
		}

		return;
	}

	int32 bend = (4 * (int32)(uint8)note + 4 * (int32)part.controller[32]) / 3 + 0x2000;
	bend = bend < 0 ? 0 : (bend > 0x3FFF ? 0x3FFF : bend);
	if (part.sounding) {
		sendShort(noteStatus, (uint8)(part.sounding >> 8), 0);
		part.noteSounding[(part.sounding >> 8) & 0x7F] = false;
	}

	sendShort(0xE0 + (uint8)(part.midiChannel - 1), (uint8)(bend & 0x7F), (uint8)(bend >> 7));
	sendShort(noteStatus, (uint8)(note >> 8), (uint8)scaled);
	part.noteSounding[(note >> 8) & 0x7F] = true;
	part.sounding = (int16)note;
}

void GeneralMidiSynth::playNote(uint32 channel, uint32 pitch, uint32 velocity) {
	Channel *info = channelOf(channel);
	if (info)
		playPartNote(_parts[info->part], (int32)pitch, (int32)velocity);
}

void GeneralMidiSynth::setController(uint32 channel, int32 controller, int32 value) {
	Channel *info = channelOf(channel);
	if (!info)
		return;

	int32 sent = value;
	if (controller < 113 && value >= 0x8000 && value <= 0xFFFF)
		sent = (int32)((uint32)value | 0xFFFF0000u);

	if (controller >= 0 && controller < kControllers)
		info->requested[controller] = (int16)sent;

	if (controller == 7)
		sent = volumeController(*info, sent);
	else if (controller == 10)
		sent = balanceController(*info, sent);

	setPartController(_parts[info->part], controller, sent);
}

void GeneralMidiSynth::setInstrument(uint32 channel, uint32 instrumentNumber) {
	Channel *info = channelOf(channel);
	if (!info)
		return;

	// The instrument that the channel has is the General MIDI number or the number of the request
	const bool listed = instrumentNumber >= 1 && instrumentNumber <= kLastInstrument;
	const uint32 current = listed ? info->gmNumber : info->instrumentNumber;
	if (instrumentNumber == current)
		return;

	Part &part = _parts[info->part];
	if (!isValidInstrument(instrumentNumber))
		return;

	setPartInstrument(part, instrumentNumber);
	info->instrumentNumber = instrumentNumber;
	info->gmNumber = listed ? instrumentNumber : 0;
}

void GeneralMidiSynth::resetChannel(uint32 channel) {
	Channel *info = channelOf(channel);
	if (!info)
		return;

	resetPart(_parts[info->part]);
	setVolume(channel, info->volume);
	setBalance(channel, info->balance);
	info->resetRequested();
}

void GeneralMidiSynth::setVolume(uint32 channel, Fixed volume) {
	Channel *info = channelOf(channel);
	if (!info)
		return;

	info->volume = volume;
	setPartController(_parts[info->part], 7, volumeController(*info, info->requested[7]));
}

void GeneralMidiSynth::setBalance(uint32 channel, int32 balance) {
	Channel *info = channelOf(channel);
	if (!info)
		return;

	info->balance = balance;
	setPartController(_parts[info->part], 10, balanceController(*info, info->requested[10]));
}

} // End of namespace QuickTimeModern
