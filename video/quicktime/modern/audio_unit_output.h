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

#ifndef VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_OUTPUT_H
#define VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_OUTPUT_H

#include "video/quicktime/modern/audio_unit.h"

namespace QuickTimeModern {

/**
 * The end of the graph: it pulls its input in blocks of 256 frames and hands them over as 16 bit
 * stereo.
 */
class AudioOutputUnit : public AudioUnit {
public:
	enum {
		kBlockFrames = 256,
		kMaxRenderFrames = 0x800
	};

	AudioOutputUnit();

	void setSampleRate(double rate) override { _sampleRate = rate; }
	double sampleRate() const { return _sampleRate; }

	/** The time that the next block starts at, in samples. */
	int32 sampleTime() const { return _sampleTime; }

	/** Start again from the time 0 at the default rate. */
	void reset();

	/**
	 * The output unit makes 16 bit samples: this answers kAudioUnitFormatNotSupported.
	 */
	int32 render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) override;

	/**
	 * Make one block of 16 bit stereo: the observer is told before and after, the input is pulled
	 * and its floats are converted.
	 *
	 * @param out         2 * frames samples.
	 * @param floatBlock  Where the floats of the input are left, 0 if they are not wanted.
	 */
	int32 renderPcm16(const AudioTimeStamp &stamp, uint32 bus, int16 *out, uint32 frames, const float **floatBlock);

	/**
	 * Render blocks of 256 frames, each stamped with the time that the previous ones ended at.
	 *
	 * @param floatBlock  Receives the floats of the last block, if not 0.
	 * @return the status of the last block, 0 if there was none
	 */
	int32 renderBlocks(int16 *out, uint32 frames, const float **floatBlock);

	/**
	 * Float to 16 bit as the original converts it: the sample times 32768, truncated, the low 32
	 * bits of that, clamped.
	 */
	static void convertFloatToPcm16(const float *source, int16 *destination, int32 frames);

private:
	double _sampleRate;
	int32 _sampleTime;
};

} // End of namespace QuickTimeModern

#endif
