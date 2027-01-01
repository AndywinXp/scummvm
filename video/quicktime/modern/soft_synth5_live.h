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

#ifndef VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_LIVE_H
#define VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_LIVE_H

#include "common/ptr.h"

#include "video/quicktime/modern/audio_graph_renderer.h"
#include "video/quicktime/modern/dls_device_source.h"
#include "video/quicktime/modern/soft_synth5_renderer.h"
#include "video/quicktime/modern/synth_scheduler.h"

namespace QuickTimeModern {

/**
 * The software synthesizer of QuickTime 5 as it plays when it is not offline: the music device
 * has two outputs that go through the audio graph (the send mixer, the reverb, the main mixer and
 * the limiter), and the controllers of the parts wait in a queue of events and are played, a
 * latency later, inside the blocks of the graph.
 */
class SoftSynth5LiveRenderer : public AudioGraphRenderer {
public:
	/**
	 * @param collection  The instruments; it must outlive the renderer.
	 * @param rate        The rate of the graph, 22050 or 44100.
	 */
	SoftSynth5LiveRenderer(DLSCollection *collection, double rate);
	~SoftSynth5LiveRenderer() override;

	void command(const SynthCommand &command) override;
	void prepare(const SynthCommand &command) override { _channels.prepare(command); }

	SoftSynth5 &synth() { return _synth; }
	SynthScheduler &scheduler() { return _scheduler; }

private:
	// Where the part of the synthesizer puts what waits, and where the queue plays what is due
	class Events : public SoftSynth5Events, public SynthEventTarget {
	public:
		Events() : _synth(nullptr), _queue(nullptr) {}

		void connect(SoftSynth5 *synth, SynthEventQueue *queue) {
			_synth = synth;
			_queue = queue;
		}

		void scheduleNote(int32 patch, int32 group, uint8 pitch, uint8 velocity) override;
		void scheduleParameter(int32 element, uint16 parameter, double value) override;
		void clear() override;
		int32 startNote(int32 patch, int32 group, float pitch, float velocity, int32 offsetSampleFrame) override;
		int32 setPartParameter(uint32 parameter, uint32 element, float value, int32 offsetSampleFrame) override;

	private:
		SoftSynth5 *_synth;
		SynthEventQueue *_queue;
	};

	Common::ScopedPtr<AudioGraph> _graphOwner;
	SynthScheduler _scheduler;
	Events _events;
	SoftSynth5 _synth;
	SoftSynth5Channels _channels;
	Common::ScopedPtr<DLSDeviceSource> _source;
	Common::ScopedPtr<SynthEventQueue> _queue;
};

} // End of namespace QuickTimeModern

#endif
