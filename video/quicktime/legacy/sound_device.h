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

#ifndef VIDEO_QUICKTIME_LEGACY_SOUND_DEVICE_H
#define VIDEO_QUICKTIME_LEGACY_SOUND_DEVICE_H

#include "common/scummsys.h"

#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

using QuickTime::Fixed;

/**
 * The rate the modelled output device plays for a sound: 11025, 22050 or
 * 44100 Hz, as the original chose them for a card that plays no other rate.
 *
 * @param rate  The sample rate of the sound, whole Hz.
 */
uint32 roundOutputRate(uint32 rate);

/**
 * The gain of the output device for the volume of a movie, from 0 to 65535, as
 * the original sets the volume of its wave device (the volume of the device is
 * a 16 bit number for each channel).
 *
 * @param volume   The volume of the movie; 256 is the full volume and the sign is
 *                 not used.
 * @param stepped  The release sets the device from a table of 256 steps (2.01 and
 *                 2.12); 1.1 sets it in proportion to the volume.
 */
uint32 deviceGain(int16 volume, bool stepped);

/** The rates the original works out when it opens the output. */
struct OutputRates {
	uint32 rate;    // device rate in Hz
	Fixed device16; // device rate as 16.16, 0 when the release does not keep it
	int32 ratio;    // device rate over sample rate, 8.24

	OutputRates() : rate(0), device16(0), ratio(0) {}
};

/**
 * Works out the rates of the output for a sound.
 *
 * @param sampleRate16  The sample rate of the sound, 16.16.
 * @param keepDevice16  Keep the device rate as a 16.16 number.
 */
OutputRates evaluateOutputRates(const FixMath &math, uint32 sampleRate16, bool keepDevice16);

/**
 * The automatic rate adjustment of 2.12.
 *
 * The sound card plays at its own clock, which is never exactly the rate it
 * was opened at. While a track plays, the original compares the bytes the
 * device has played with the time that passed and, when they drift apart by
 * more than 1843 bytes, moves the rate it resamples the next pieces to. The
 * output here is the mixer of the host, which pulls the bytes it has played
 * through noteConsumed(); the algorithm is the one of the original, with the
 * position taken from there and the INI write left out.
 *
 * Positions are bytes played since the output was last reset, times are
 * milliseconds of the clock of the movie.
 */
class RateAdjuster {
public:
	explicit RateAdjuster(const FixMath &math);

	/**
	 * Starts to measure at the moment the output starts or goes on after a
	 * pause. The rate to adjust is the one given, in frames a second.
	 *
	 * @param position  Bytes played so far.
	 * @param time      Clock in milliseconds.
	 * @param rate      Device rate in frames a second.
	 */
	void start(int32 position, uint32 time, int32 rate);

	/**
	 * Stops to measure, as long as the output does not play.
	 */
	void stop();

	/**
	 * Counts bytes that were queued since the rate last changed.
	 */
	void written(int32 bytes);

	/**
	 * Forgets the bytes counted by written(), as the pause of the output does.
	 */
	void clearWritten();

	/**
	 * Looks at the output and moves the rate if it has drifted.
	 *
	 * @param position   Bytes played so far.
	 * @param now        Clock in milliseconds.
	 * @param frameShift Log2 of the bytes of a frame.
	 * @return           True when the rate has changed.
	 */
	bool adjust(int32 position, uint32 now, uint frameShift);

	bool measuring() const { return _measuring; }
	int32 rate() const { return _rate; }
	int32 measuredRate() const { return _measuredRate; }
	uint32 adjustments() const { return _adjustments; }

private:
	const FixMath &_math;
	bool _measuring;
	int32 _rate;                 // rate the pieces are resampled to, frames a second
	int32 _measuredRate;         // rate measured over the last long window
	int32 _idealPosition;        // where the device should be at _idealTime, bytes
	uint32 _idealTime;
	int32 _writtenBytes;         // queued since the last change of the rate
	int32 _windowPositionOld;    // start of the window the rate is measured over
	uint32 _windowTimeOld;
	int32 _windowPosition;       // start of the next window
	uint32 _windowTime;
	uint32 _longTermTime;
	uint32 _adjustments;
};

} // End of namespace QuickTimeLegacy

#endif
