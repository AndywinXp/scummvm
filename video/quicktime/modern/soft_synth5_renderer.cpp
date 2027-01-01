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

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/soft_synth5_renderer.h"

namespace QuickTimeModern {

namespace {

const uint32 kSoftwareSynthesizerType = MKTAG('s', 's', ' ', ' ');
const int32 kMaxInstrumentNumber = 16512;

} // End of anonymous namespace

SoftSynth5Channels::Channel::Channel() : open(false), part(0), volume(0x10000), balance(0), requestedVolume(0x7FFF), requestedBalance(0),
		toneInstrumentNumber(0), toneGmNumber(0), polyphony(0), softer(false) {
}

SoftSynth5Channels::SoftSynth5Channels(SoftSynth5 *synth) : _synth(synth) {
	_channels.resize(SoftSynth5::kPartCount);
	_partInUse.resize(SoftSynth5::kPartCount);

	for (uint i = 0; i < _partInUse.size(); i++)
		_partInUse[i] = false;
}

SoftSynth5Renderer::SoftSynth5Renderer(DLSCollection *collection, DLSEffectFactory factory, uint rate)
		: _rate(rate), _synth(collection, factory, (double)rate), _channels(&_synth) {
}

void SoftSynth5Renderer::render(int16 *out, uint frames) {
	_synth.renderBlock(out, (int32)frames);
}

// A channel takes the first part of the synthesizer that is free
int32 SoftSynth5Channels::findFreePart() {
	for (uint i = 0; i < _partInUse.size(); i++) {
		if (!_partInUse[i]) {
			_partInUse[i] = true;
			return (int32)i + 1;
		}
	}

	return 0;
}

// The volume that the channel asks for times the volume that the tune set for it
int32 SoftSynth5Channels::volumeControllerValue(const Channel &channel, int32 value) const {
	int32 scaled = QuickTime::fixMul(channel.volume, value);

	if (channel.softer)
		return QuickTime::fixMul(scaled, 0x8000);

	return scaled;
}

// The pan is the middle one, between 256 and 512, moved by the balance of the channel
int32 SoftSynth5Channels::balanceControllerValue(const Channel &channel, int32 range) const {
	int32 clampedRange = range;
	int32 balance = channel.balance;

	if (range < 256 || range > 512)
		clampedRange = 384;

	if (balance < -128 || balance > 128)
		balance = 0;

	int32 scaled = (clampedRange * balance) >> 7;

	if (balance <= 0)
		return clampedRange - 2 * balance + scaled;

	return clampedRange + 4 * balance - scaled;
}

void SoftSynth5Channels::open(uint channelNumber, const SynthCommand &command) {
	Channel &channel = _channels[channelNumber - 1];
	const TuneNoteRequest &request = command.request;

	// A channel needs an instrument
	int32 number = request.instrumentNumber ? (int32)request.instrumentNumber : (int32)request.gmNumber;

	if (!number && !request.hasInstrumentName)
		return;

	int32 part = findFreePart();

	if (!part)
		return;

	channel = Channel();
	channel.open = true;
	channel.part = part;
	channel.polyphony = request.polyphony < 0 ? 2 : request.polyphony;
	channel.toneInstrumentNumber = (int32)request.instrumentNumber;
	channel.toneGmNumber = (int32)request.gmNumber;

	_synth->setPart(part, 0, channel.polyphony);

	uint32 instrumentNumber;

	SoftSynth5::findTone(request.synthesizerType == kSoftwareSynthesizerType, request.instrumentNumber, request.gmNumber, &instrumentNumber, nullptr);
	_synth->setPartInstrumentNumber(part, (int32)instrumentNumber);
	setVolume(channel, channel.volume);
	_synth->setPartKnob(part, 0x10000, 1);
}

// The notes of the channel stop and the part is given back
void SoftSynth5Channels::close(Channel &channel) {
	_synth->resetPart(channel.part);
	_synth->setPart(channel.part, 0, 0);
	_partInUse[channel.part - 1] = false;
	channel = Channel();
}

void SoftSynth5Channels::setVolume(Channel &channel, QuickTime::Fixed volume) {
	channel.volume = volume;
	_synth->setPartController(channel.part, 7, volumeControllerValue(channel, channel.requestedVolume));
}

void SoftSynth5Channels::setBalance(Channel &channel, int32 balance) {
	channel.balance = balance;
	_synth->setPartController(channel.part, 10, balanceControllerValue(channel, channel.requestedBalance));
}

// The controller values that the tune set are forgotten, the part starts again and gets the
// volume and the balance of the channel (computed from what the tune had set before)
void SoftSynth5Channels::reset(Channel &channel) {
	_synth->resetPart(channel.part);
	setVolume(channel, channel.volume);
	setBalance(channel, channel.balance);
	channel.requestedVolume = 0x7FFF;
	channel.requestedBalance = 0;
}

void SoftSynth5Channels::setController(Channel &channel, int32 controller, uint32 value) {
	uint32 sentValue = value;

	// A 16 bit number of the upper half is a negative one
	if (controller < 113 && value >= 0x8000 && value <= 0xFFFF)
		sentValue = value | 0xFFFF0000u;

	if (controller == 7)
		sentValue = (uint32)volumeControllerValue(channel, (int32)sentValue);
	else if (controller == 10)
		sentValue = (uint32)balanceControllerValue(channel, (int32)sentValue);

	if (controller == 7)
		channel.requestedVolume = (int16)sentValue;
	else if (controller == 10)
		channel.requestedBalance = (int16)sentValue;

	_synth->setPartController(channel.part, controller, (int32)sentValue);
}

void SoftSynth5Channels::setInstrument(Channel &channel, int32 instrumentNumber) {
	int32 current = (instrumentNumber < 1 || instrumentNumber > kMaxInstrumentNumber) ? channel.toneInstrumentNumber : channel.toneGmNumber;

	if (current == instrumentNumber)
		return;

	_synth->setPart(channel.part, 0, channel.polyphony);

	if (!_synth->setPartInstrumentNumber(channel.part, instrumentNumber)) {
		channel.toneInstrumentNumber = instrumentNumber;
		channel.toneGmNumber = (instrumentNumber < 1 || instrumentNumber > kMaxInstrumentNumber) ? 0 : instrumentNumber;
	}
}

void SoftSynth5Channels::prepare(const SynthCommand &command) const {
	if (command.op == SynthCommand::kOpenChannel) {
		const TuneNoteRequest &request = command.request;
		uint32 instrumentNumber;

		SoftSynth5::findTone(request.synthesizerType == kSoftwareSynthesizerType, request.instrumentNumber, request.gmNumber, &instrumentNumber, nullptr);
		_synth->prepareInstrumentNumber((int32)instrumentNumber);
	} else if (command.op == SynthCommand::kSetInstrument) {
		_synth->prepareInstrumentNumber(command.a);
	}
}

void SoftSynth5Channels::command(const SynthCommand &command) {
	const uint number = command.channel;

	if (number == 0 || number > _channels.size())
		return;

	Channel &channel = _channels[number - 1];

	if (command.op == SynthCommand::kOpenChannel) {
		if (!channel.open)
			open(number, command);

		return;
	}

	if (!channel.open)
		return;

	switch (command.op) {
	case SynthCommand::kCloseChannel:
		close(channel);
		break;
	case SynthCommand::kPlayNote:
		_synth->playNote(channel.part, command.a < 0 ? 0 : command.a, command.b);
		break;
	case SynthCommand::kSetController:
		setController(channel, command.a, (uint32)command.b);
		break;
	case SynthCommand::kSetInstrument:
		setInstrument(channel, command.a);
		break;
	case SynthCommand::kResetChannel:
		reset(channel);
		break;
	case SynthCommand::kSetVolume:
		setVolume(channel, command.a);
		break;
	case SynthCommand::kSetBalance:
		setBalance(channel, command.a);
		break;
	case SynthCommand::kSetKnob:
		_synth->setPartKnob(channel.part, command.a, command.b);
		break;
	case SynthCommand::kOpenChannel:
		break;
	}
}

} // End of namespace QuickTimeModern
