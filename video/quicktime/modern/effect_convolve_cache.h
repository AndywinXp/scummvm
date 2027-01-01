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

#ifndef VIDEO_QUICKTIME_MODERN_EFFECT_CONVOLVE_CACHE_H
#define VIDEO_QUICKTIME_MODERN_EFFECT_CONVOLVE_CACHE_H

#include "common/array.h"
#include "graphics/surface.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * Blur and sharpen of QuickTime 4.1.2 and later: a separable filter of up to seven taps that is
 * picked from a table of profiles by the acutance and the modulation transfer value. The vertical
 * and the horizontal pass run on three taps at a time with the contributions of the taps packed in
 * the fields of one 32 bit number.
 */
class ConvolveFilter {
public:
	/**
	 * Pick the profile of the filter.
	 *
	 * @param acutance  The wanted acutance; a positive one sharpens.
	 * @param mtf       The modulation transfer value.
	 */
	ConvolveFilter(double acutance, double mtf);

	/**
	 * Filter a picture of 32 bit pixels with the blue byte first, or of 16 bit ones
	 * (the channels then have 5 bits).
	 *
	 * @param version  The release; the byte that the sharpening leaves in the unused byte of
	 *                 the pixels depends on it.
	 */
	void apply(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, QuickTime::Version version);

private:
	struct Tables {
		int32 lookup[3][256]; // The contribution of each value of a channel, per group of three taps.
		int32 negativeWeightSum;
		int32 groupCount;
	};

	Tables _tables;
	bool _sharpen;
	int32 _fraction; // The weight of the unsharp mask, 16.16.

	void buildTables(const float *coefficients, int32 tapCount);
	void filterLine(const byte *source, int count, int sourceStep, byte *destination, int destinationStep, Common::Array<uint32> &scratch,
		int pixelBytes, bool green6) const;
	void sharpen(const Graphics::Surface &source, Graphics::Surface &out, int width, int height, QuickTime::Version version) const;
};

} // End of namespace QuickTimeModern

#endif
