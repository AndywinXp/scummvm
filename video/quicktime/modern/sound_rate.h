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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_RATE_H
#define VIDEO_QUICKTIME_MODERN_SOUND_RATE_H

#include "common/array.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The largest ratio of source frames to output frames that a converter takes
 * (22.16): a rate that asks for more is held to it.
 */
static const uint32 kLargestRateStep = 0x3FFFC0;

/**
 * The ratio of source frames to output frames for a sample rate played on an
 * output of another rate, 16.16: the sample rate times the rate multiplier
 * over the rate of the output (all 16.16), held to the largest that a
 * converter takes.
 */
uint32 rateStepFor(uint32 sourceRate16, QuickTime::Fixed rateMultiplier, uint32 outputRate16);

/**
 * The rates of a stretch of sound: its frame rate times a factor (an octave that the pitch of the sound channel takes back) on an output
 * of another rate.
 */
struct RateParameters {
	uint32 sourceRate16;              // The frame rate of the samples, 16.16.
	QuickTime::Fixed multiplier;      // The factor, 16.16.
	uint32 outputRate16;              // The frame rate of the output, 16.16.

	RateParameters() : sourceRate16(0), multiplier(0x10000), outputRate16(0) {}

	RateParameters(uint32 source, QuickTime::Fixed factor, uint32 output) : sourceRate16(source), multiplier(factor), outputRate16(output) {}

	/** Source frames per output frame, 16.16. */
	uint32 step() const { return rateStepFor(sourceRate16, multiplier, outputRate16); }

	bool operator==(const RateParameters &other) const {
		return sourceRate16 == other.sourceRate16 && multiplier == other.multiplier && outputRate16 == other.outputRate16;
	}
};

/**
 * Brings the samples of a sound track to the rate of the output.
 *
 * The samples are appended as the sound handler prepares them, each stretch
 * with the ratio of its own rate, and come out as frames of the output rate.
 * The converter keeps its position between the stretches, so that a sound that
 * goes on across the end of one stretch is converted as if it were one: the
 * stretches are not told apart. A sample is an element of the arrays: a signed
 * 16 bit number, or an unsigned byte for 8 bit sound; the frames are
 * interleaved.
 */
class RateConverter {
public:
	virtual ~RateConverter() {}

	/** Set the format of the samples; a change drops what was held. */
	virtual void setFormat(uint8 bits, uint16 channels) = 0;

	/** Drop everything held and start the position again. */
	virtual void reset() = 0;

	/**
	 * Add source frames at the end.
	 *
	 * @param samples     The frames, interleaved.
	 * @param parameters  The rates of this stretch.
	 */
	virtual void append(const int16 *samples, uint32 frames, const RateParameters &parameters) = 0;

	/**
	 * Make output frames.
	 *
	 * @param out     Receives the frames, as many elements as the format of the
	 *                samples says for each of them.
	 * @return how many were made; fewer when the frames that were appended are used up
	 */
	virtual uint32 generate(int16 *out, uint32 frames) = 0;

	/** The source frames that are appended and not used up. */
	virtual uint32 pendingFrames() const = 0;
};

/**
 * The converter of QuickTime 3.0: it reads the source at a position that
 * moves by the step for every output frame, and takes the frame at the
 * position (a step that is a whole number of frames) or interpolates linearly
 * between the frame before the position and the one at it, with a fraction of
 * 16 bits. The first frames of a sound start flat: until the position moves
 * on, the frame before it is the first one itself.
 */
class LinearRateConverter : public RateConverter {
public:
	/**
	 * @param interpolate  Whether a fractional step interpolates (the quality
	 *                     that the sound channel was opened with).
	 */
	explicit LinearRateConverter(bool interpolate = true);

	void setFormat(uint8 bits, uint16 channels) override;
	void reset() override;
	void append(const int16 *samples, uint32 frames, const RateParameters &parameters) override;
	uint32 generate(int16 *out, uint32 frames) override;
	uint32 pendingFrames() const override;

private:
	struct Stretch {
		uint64 first;   // The number of the first frame of the stretch, counted from the start.
		uint32 step16;
	};

	bool _interpolate;
	uint8 _bits;
	uint16 _channels;
	Common::Array<int16> _data;     // The frames from `_firstFrame` on.
	uint64 _firstFrame;             // The number of the first frame in `_data`.
	Common::Array<Stretch> _stretches;
	uint64 _position;               // The frame that the position is in.
	uint32 _fraction;               // How far the position is into it, 16 bits.

	uint64 totalFrames() const { return _firstFrame + _data.size() / _channels; }
	uint32 stepAt(uint64 position);
	void dropPlayed();
};

} // End of namespace QuickTimeModern

#endif
