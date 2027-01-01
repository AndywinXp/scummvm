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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_HYBRID_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_HYBRID_H

#include "video/quicktime/modern/sound_mp3_tables.h"

namespace QuickTimeModern {

/**
 * The inverse transform of the lines of a granule into the samples of the
 * 32 subbands: the lines of a subband (18 of them) become 18 samples, the
 * second half of the transform of the granule before them is added, and the
 * second half of this one is kept for the next. A short block is three
 * transforms of 12 samples; the odd samples of the odd subbands change sign.
 */
class Mp3Hybrid {
public:
	Mp3Hybrid();

	void setFrameParameters(const Mp3FrameParameters *params) { _params = params; }

	/** Drop what the earlier granules left to add. */
	void reset();

	/**
	 * Transform the lines of a channel, in place.
	 *
	 * @param spectrum  576 lines, 18 for every subband.
	 */
	void synthesizeGranule(int channel, const Mp3GranuleInfo &granule, float *spectrum);

private:
	float _transformBuffer[54];
	const Mp3FrameParameters *_params;
	float _overlap[2][32][18];

	static void imdct12Window(const float *input, float *output, const float *window);
	static void dct9(const float *input, float *output);
	void imdct36Long(float *overlap, float *spectrum, const float *window);
	void imdct12Short(float *overlap, float *spectrum, const float *window);
	void windowOverlapAdd36(float *overlap, float *spectrum, const float *window);
};

} // End of namespace QuickTimeModern

#endif
