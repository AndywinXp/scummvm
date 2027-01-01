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

#include "video/quicktime/modern/soft_synth_device.h"

#include "common/util.h"

namespace QuickTimeModern {

SoftSynthDevice::SoftSynthDevice(Audio::Mixer *mixer, SynthBank *bank, SynthRenderer *renderer) : _bank(bank), _renderer(renderer),
		_stream(renderer), _mixer(mixer) {
	_open.resize(renderer->channelLimit());
	for (uint i = 0; i < _open.size(); i++)
		_open[i] = false;

	if (_mixer)
		_mixer->playStream(Audio::Mixer::kMusicSoundType, &_handle, &_stream, -1, Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO);
}

SoftSynthDevice::~SoftSynthDevice() {
	if (_mixer)
		_mixer->stopHandle(_handle);
}

bool SoftSynthDevice::isOpen(uint32 channel) const {
	return channel >= 1 && channel <= _open.size() && _open[channel - 1];
}

uint SoftSynthDevice::openChannelCount() const {
	uint count = 0;
	for (uint i = 0; i < _open.size(); i++) {
		if (_open[i])
			count++;
	}

	return count;
}

void SoftSynthDevice::post(SynthCommand::Op op, uint32 channel, int32 a, int32 b) {
	SynthCommand command;
	command.op = op;
	command.channel = channel;
	command.a = a;
	command.b = b;
	_renderer->prepare(command);
	_stream.post(command);
}

uint32 SoftSynthDevice::openChannel(const TuneNoteRequest &request) {
	for (uint i = 0; i < _open.size(); i++) {
		if (_open[i])
			continue;

		_open[i] = true;
		SynthCommand command;
		command.op = SynthCommand::kOpenChannel;
		command.channel = i + 1;
		command.request = request;
		_renderer->prepare(command);
		_stream.post(command);
		return i + 1;
	}

	return 0;
}

void SoftSynthDevice::closeChannel(uint32 channel) {
	if (!isOpen(channel))
		return;

	post(SynthCommand::kCloseChannel, channel, 0, 0);
	_open[channel - 1] = false;
}

void SoftSynthDevice::playNote(uint32 channel, uint32 pitch, uint32 velocity) {
	if (isOpen(channel))
		post(SynthCommand::kPlayNote, channel, (int32)pitch, (int32)velocity);
}

void SoftSynthDevice::setController(uint32 channel, int32 controller, int32 value) {
	if (isOpen(channel))
		post(SynthCommand::kSetController, channel, controller, value);
}

void SoftSynthDevice::setInstrument(uint32 channel, uint32 instrumentNumber) {
	if (isOpen(channel))
		post(SynthCommand::kSetInstrument, channel, (int32)instrumentNumber, 0);
}

void SoftSynthDevice::resetChannel(uint32 channel) {
	if (isOpen(channel))
		post(SynthCommand::kResetChannel, channel, 0, 0);
}

void SoftSynthDevice::setVolume(uint32 channel, QuickTime::Fixed volume) {
	if (isOpen(channel))
		post(SynthCommand::kSetVolume, channel, volume, 0);
}

void SoftSynthDevice::setBalance(uint32 channel, int32 balance) {
	if (isOpen(channel))
		post(SynthCommand::kSetBalance, channel, balance, 0);
}

void SoftSynthDevice::setKnob(uint32 channel, int32 knob, int32 value) {
	if (isOpen(channel))
		post(SynthCommand::kSetKnob, channel, knob, value);
}

SilentSynthRenderer::SilentSynthRenderer(uint rate, uint sliceFrames, uint channelLimit, uint commandLimit) : _rate(rate), _sliceFrames(sliceFrames),
		_channelLimit(channelLimit), _commandLimit(commandLimit), _rendered(0) {
}

void SilentSynthRenderer::command(const SynthCommand &command) {
	if (_log.size() >= kMaxLogged)
		return;

	Logged entry;
	entry.sliceStart = _rendered;
	entry.command = command;
	_log.push_back(entry);
}

void SilentSynthRenderer::render(int16 *out, uint frames) {
	memset(out, 0, frames * 2 * sizeof(int16));
	_rendered += frames;
}

SilentSynthDevice::SilentSynthDevice(Audio::Mixer *mixer, uint commandLimit)
		: SoftSynthDevice(mixer, nullptr, new SilentSynthRenderer(44100, 128, 48, commandLimit)) {
}

const Common::Array<SilentSynthRenderer::Logged> &SilentSynthDevice::log() const {
	return static_cast<SilentSynthRenderer *>(renderer())->log();
}

} // End of namespace QuickTimeModern
