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

#include "video/quicktime/common/pixel/yuv_video_range.h"

namespace QuickTime {

VideoRangeYuvToRgb::VideoRangeYuvToRgb() {
	// the levels from 16 to 234 are spread over 0 to 254, with 255 for white, and each one is cut
	for (int sum = kBlack; sum < kWhite; sum++)
		_levels[sum - kBlack] = (byte)(int64)((double)(sum - kBlack) * 0.0045662100456621 * 255.0);

	for (int i = 0; i < 256; i++) {
		const double sample = (double)(i - 128);
		_blueFromCb[i] = (int16)(int64)(1.733 * sample);
		_greenFromCb[i] = (int16)(int64)(sample * -0.337);
		_redFromCr[i] = (int16)(int64)(1.371 * sample);
		_greenFromCr[i] = (int16)(int64)(sample * -0.698);
	}
}

} // End of namespace QuickTime
