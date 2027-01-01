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

#include "video/quicktime/common/pixel/yuv.h"

#include "common/util.h"

namespace QuickTime {

YuvToRgb::YuvToRgb(double gamma) {
	// the contributions of a chroma sample, from the samples -128 up to 127; a fraction is cut off
	for (int sample = -128; sample < 128; sample++) {
		const double value = (double)sample;
		_blueFromCb[sample + 128] = (int16)(int64)(1.772 * value);
		_greenFromCb[sample + 128] = (int16)(int64)(value * -0.34414);
		_redFromCr[sample + 128] = (int16)(int64)(1.402 * value);
		_greenFromCr[sample + 128] = (int16)(int64)(value * -0.71414);
	}

	// the levels 0 to 254 go through the gamma and are cut, 255 stays; the sums outside of the
	// range are kept at its ends
	memset(_levels, 0, kLevelsBelow);
	for (int level = 0; level < 255; level++)
		_levels[kLevelsBelow + level] = (byte)(int64)(pow((double)level * 0.00392156862745098, gamma) * 255.0);

	_levels[kLevelsBelow + 255] = 0xFF;
	memset(_levels + kLevelsBelow + 256, 0xFF, kLevelsSize - kLevelsBelow - 256);
}

} // End of namespace QuickTime
