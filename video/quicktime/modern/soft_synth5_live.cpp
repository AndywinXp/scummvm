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

#include "video/quicktime/modern/soft_synth5_live.h"

namespace QuickTimeModern {

void SoftSynth5LiveRenderer::Events::scheduleNote(int32 patch, int32 group, uint8 pitch, uint8 velocity) {
	_queue->scheduleNote(patch, group, pitch, velocity);
}

void SoftSynth5LiveRenderer::Events::scheduleParameter(int32 element, uint16 parameter, double value) {
	_queue->scheduleParameter(element, parameter, value);
}

void SoftSynth5LiveRenderer::Events::clear() {
	_queue->clear();
}

int32 SoftSynth5LiveRenderer::Events::startNote(int32 patch, int32 group, float pitch, float velocity, int32 offsetSampleFrame) {
	_synth->startNote(patch, group, (uint8)pitch, (uint8)velocity, offsetSampleFrame);
	return 0;
}

int32 SoftSynth5LiveRenderer::Events::setPartParameter(uint32 parameter, uint32 element, float value, int32 offsetSampleFrame) {
	_synth->setParameter((int32)element, (int32)parameter, (double)value, offsetSampleFrame);
	return 0;
}

SoftSynth5LiveRenderer::SoftSynth5LiveRenderer(DLSCollection *collection, double rate)
		: AudioGraphRenderer(new AudioGraph(rate)), _graphOwner(graph()), _synth(collection, nullptr, rate), _channels(&_synth) {
	_scheduler.setGraph(graph());
	_scheduler.setSampleRate(rate);
	_synth.setEvents(&_events);

	if (_synth.ensureInitialized())
		return;

	// The graph asks for both outputs in every block
	_synth.device()->voiceManager()->setCountBlocksOnce(true);
	_queue.reset(new SynthEventQueue(&_scheduler, &_events));
	_events.connect(&_synth, _queue.get());
	_source.reset(new DLSDeviceSource(_synth.device()));
	graph()->addDevice(_source.get());
}

SoftSynth5LiveRenderer::~SoftSynth5LiveRenderer() {
	if (_source)
		graph()->removeDevice(_source.get());
}

void SoftSynth5LiveRenderer::command(const SynthCommand &command) {
	if (!_source)
		return;

	_channels.command(command);

	// The instruments that were asked for are read by the task of the synthesizer
	_synth.device()->playQueuedEvents();
}

} // End of namespace QuickTimeModern
