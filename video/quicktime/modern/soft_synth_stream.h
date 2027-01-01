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

#ifndef VIDEO_QUICKTIME_MODERN_SOFT_SYNTH_STREAM_H
#define VIDEO_QUICKTIME_MODERN_SOFT_SYNTH_STREAM_H

#include "audio/audiostream.h"
#include "common/array.h"

#include "video/quicktime/modern/music_synth.h"

namespace Common {
class Mutex;
}

namespace QuickTimeModern {

/**
 * The commands that wait for their time: a ring of a fixed size that drops what
 * does not fit, as the queue of the original does. It has no lock; the stream
 * guards it.
 */
class SynthCommandRing {
public:
	explicit SynthCommandRing(uint capacity);

	/** @return false, and the command is lost, when the ring is full */
	bool push(const SynthCommand &command);

	bool empty() const { return _count == 0; }
	uint size() const { return _count; }
	uint capacity() const { return _items.size(); }

	/** The oldest command; the ring must not be empty. */
	const SynthCommand &front() const { return _items[_head]; }

	void pop();

private:
	Common::Array<SynthCommand> _items;
	uint _head;
	uint _count;
};

/**
 * The sound of a software synthesizer as a stream for the mixer: 16 bit stereo,
 * never at its end.
 *
 * The mixer reads the stream from its own thread and the commands come from the
 * main thread. A command is given the time at which the renderer gets it: the
 * position of the stream, which counts the frames that were rendered, plus a
 * latency. No clock of the host is used, so that what is heard depends only on
 * the commands and on how many frames were read. The stream renders whole slices
 * of the renderer and hands over the commands that are due between two slices.
 */
class SoftSynthStream : public Audio::AudioStream {
public:
	/** @param renderer  The synthesis; it must outlive the stream. */
	explicit SoftSynthStream(SynthRenderer *renderer);
	~SoftSynthStream() override;

	int readBuffer(int16 *buffer, const int numSamples) override;
	bool isStereo() const override { return true; }
	int getRate() const override { return _rate; }
	bool endOfData() const override { return false; }
	bool endOfStream() const override { return false; }

	/**
	 * Queue a command, from the main thread: it is given the due frame of the
	 * stream position plus the latency, never one before an earlier command.
	 *
	 * @return false when the ring was full and the command was dropped
	 */
	bool post(SynthCommand command);

	/** The frame at which the next slice starts. */
	uint64 position() const;

	/**
	 * The time that a command waits before the renderer gets it, in frames; 40
	 * ms at the start.
	 */
	void setLatency(uint frames);
	uint latency() const;

	/** How many commands were dropped because the ring was full. */
	uint droppedCommands() const;

private:
	SynthRenderer *_renderer;
	int _rate;
	uint _sliceFrames;
	Common::Mutex *_lock;   // 0 where there is no system: the tests of the pure parts.
	SynthCommandRing _ring;
	Common::Array<int16> _slice;
	uint _sliceUsed;
	uint64 _position;
	uint64 _lastDue;
	uint _latency;
	uint _dropped;

	void renderSlice();
};

} // End of namespace QuickTimeModern

#endif
