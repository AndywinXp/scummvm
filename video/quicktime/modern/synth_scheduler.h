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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_SCHEDULER_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_SCHEDULER_H

#include "common/scummsys.h"

#include "video/quicktime/modern/audio_graph.h"

namespace QuickTimeModern {

/**
 * The device that the events of a queue are played on.
 */
class SynthEventTarget {
public:
	virtual ~SynthEventTarget() {}

	/**
	 * @param patch                The instrument.
	 * @param group                The part.
	 * @param offsetSampleFrame    The sample of the graph at which the note starts.
	 */
	virtual int32 startNote(int32 patch, int32 group, float pitch, float velocity, int32 offsetSampleFrame) = 0;

	/**
	 * Set a parameter of a part, at the sample of the graph given.
	 */
	virtual int32 setPartParameter(uint32 parameter, uint32 element, float value, int32 offsetSampleFrame) = 0;
};

class SynthEventQueue;

/**
 * The clock that the queues of events play by. It follows the time of the output of the graph in
 * microseconds, keeps its own time for the blocks that were rendered, and holds the events back by
 * a latency that grows when events arrive late.
 */
class SynthScheduler : public AudioRenderObserver {
public:
	enum {
		kMaxQueues = 64
	};

	SynthScheduler();

	/**
	 * The graph whose blocks the scheduler goes by: before every block the queues play the events
	 * that are due in it. 0 for none.
	 */
	void setGraph(AudioGraph *graph);
	AudioGraph *graph() const { return _graph; }

	/**
	 * The sample rate that the blocks are rendered at, which sets the length of
	 * a block in time.
	 */
	void setSampleRate(double rate) { _sampleRate = rate; }
	double sampleRate() const { return _sampleRate; }

	/** The time of the output of the graph in microseconds, 0 without one. */
	double outputTime() const;

	/**
	 * @return the number of queues
	 */
	int32 registerQueue(SynthEventQueue *queue);
	int32 unregisterQueue(SynthEventQueue *queue);

	/** Start the clock again; the latency goes back to 40 ms. */
	void resetClock();

	/** The time that the next block starts at, in microseconds. */
	double hostTime() const { return _hostTime; }
	int32 framesRendered() const { return _framesRendered; }
	double latency() const { return _latency; }
	void setLatency(double microseconds) { _latency = microseconds; }

	/**
	 * Keep the clock near the time of the output and let the queues play what is due in a block.
	 */
	void renderBlock(int32 frames);

	int32 renderNotify(uint32 actionFlags, const AudioTimeStamp &stamp, uint32 bus, const AudioBuffer &data) override;

private:
	AudioGraph *_graph;
	int32 _queueCount;
	SynthEventQueue *_queues[kMaxQueues];
	double _secondsRendered;
	int32 _framesRendered;
	double _hostTime;
	double _latency;
	double _sampleRate;
};

/**
 * The events of one device that wait for their time: notes and part parameters, in 512 places. An
 * event is given the time of the output when it is queued; when a block is about to be rendered the
 * ones that are due in it are played at the sample of the block that they fall on.
 */
class SynthEventQueue {
public:
	enum {
		kEvents = 512
	};

	/** The part parameters of the events are for the scope of a part. */
	enum {
		kPartScope = 3
	};

	SynthEventQueue(SynthScheduler *scheduler, SynthEventTarget *target);
	~SynthEventQueue();

	/**
	 * Queue a note. It is dropped when the graph is not running or the queue is full.
	 */
	int32 scheduleNote(int32 patch, int32 group, uint8 pitch, uint8 velocity);
	int32 scheduleParameter(int32 element, uint16 parameter, double value);

	/** Play a note or a parameter now, at the sample given. */
	int32 startNote(int32 patch, int32 group, uint8 pitch, uint8 velocity, int32 offsetSampleFrame);
	int32 setParameter(int32 element, int32 parameter, double value, int32 offsetSampleFrame);

	/** Drop every event that waits. */
	int32 clear();

	/** The next flush plays every event, whatever its time. */
	void setFlushAll(bool flushAll) { _flushAll = flushAll; }

	/**
	 * Play the events that are due in the block that the scheduler is about to render.
	 */
	void flush(int32 frames);

	bool isGraphRunning() const;

	uint32 waitingEvents() const;

private:
	enum Kind {
		kNote,
		kParameter
	};

	struct Event {
		double queuedAt;
		Kind kind;
		bool vacant;
		int32 patchOrParameter;
		int32 groupOrElement;
		int32 pitch;
		int32 velocity;
		float value;

		Event() : queuedAt(0.0), kind(kNote), vacant(true), patchOrParameter(0), groupOrElement(0),
				pitch(0), velocity(0), value(0.0f) {}
	};

	Event *takeFreeEvent();

	SynthScheduler *_scheduler;
	SynthEventTarget *_target;
	Event _events[kEvents];
	bool _flushAll;
};

} // End of namespace QuickTimeModern

#endif
