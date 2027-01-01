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

#include "video/quicktime/common/mpeg_yuv.h"

#include "common/util.h"

namespace QuickTime {

namespace {

// The exponent of the table of levels: the 2.2 that a picture of this kind carries as a 16.16
// number, scaled by 0.4, as a 16.16 number again
const int32 kGammaLevel = 57671;

// The levels of the luma that the table spreads: the video range of 16 to 235
const int kLevelsLow = 16;
const int kLevelsHigh = 236;

// The contribution of a chroma sample to a colour component, as a multiple of the sample
const double kRedFromCr = 1.371;
const double kGreenFromCb = -0.337;
const double kGreenFromCr = -0.698;
const double kBlueFromCb = 1.733;

// A contribution, rounded to the nearest whole number; the sum is lifted by 1024 so that the
// conversion to a whole number cuts what is positive
int16 contribution(int sample, double factor) {
	return (int16)((int64)((double)sample * factor + 1024.5) - 1024);
}

} // End of anonymous namespace

MpegYuvConverter::MpegYuvConverter() {
	for (int i = 0; i < 256; i++) {
		_redFromCr[i] = contribution(i - 128, kRedFromCr);
		_greenFromCb[i] = contribution(i - 128, kGreenFromCb);
		_greenFromCr[i] = contribution(i - 128, kGreenFromCr);
		_blueFromCb[i] = contribution(i - 128, kBlueFromCb);
	}

	const double exponent = (double)kGammaLevel * 1.52587890625e-05;
	const double span = (double)(kLevelsHigh - kLevelsLow - 1);
	for (int i = 0; i < kLevelsSize; i++) {
		const int level = i - kLevelsBelow;
		if (level < kLevelsLow)
			_levels[i] = 0;
		else if (level >= kLevelsHigh)
			_levels[i] = 255;
		else
			_levels[i] = (byte)(uint32)(int64)(pow((double)(level - kLevelsLow) / span, exponent) * 255.0 + 0.5);
	}
}

void MpegYuvConverter::convert(const MpegPlanes &planes, Graphics::Surface &surface) const {
	const uint rows = MIN<uint>(planes.height, surface.h);
	const uint columns = MIN<uint>(planes.width, surface.w);
	const Graphics::PixelFormat &format = surface.format;

	for (uint y = 0; y < rows; y++) {
		const byte *luma = planes.luma + y * planes.lumaPitch;
		const byte *cb = planes.cb + (y >> 1) * planes.chromaPitch;
		const byte *cr = planes.cr + (y >> 1) * planes.chromaPitch;
		byte *out = (byte *)surface.getBasePtr(0, y);

		for (uint x = 0; x < columns; x++) {
			byte red, green, blue;
			convertPixel(luma[x], cb[x >> 1], cr[x >> 1], red, green, blue);

			if (format.bytesPerPixel == 4) {
				*(uint32 *)(out + 4 * x) = format.ARGBToColor(0xFF, red, green, blue);
			} else if (format.bytesPerPixel == 3) {
				surface.setPixel(x, y, format.RGBToColor(red, green, blue));
			} else {
				// A 15 or 16 bit pixel is made of the 5 bit levels, each at the top of its field
				const uint32 r5 = red >> 3;
				const uint32 g5 = green >> 3;
				const uint32 b5 = blue >> 3;
				const uint32 pixel = (r5 << (format.rBits() - 5) << format.rShift) | (g5 << (format.gBits() - 5) << format.gShift) |
					(b5 << (format.bBits() - 5) << format.bShift);
				*(uint16 *)(out + 2 * x) = (uint16)pixel;
			}
		}
	}
}

} // End of namespace QuickTime
