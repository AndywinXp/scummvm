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

#include "video/quicktime/vr/tiles.h"

namespace QuickTimeVr {

int bytesPerPixel(PixelKind kind) {
	switch (kind) {
	case kPixelIndexed8:
		return 1;
	case kPixelRgb555Be:
	case kPixelRgb555Le:
	case kPixelRgb565Be:
	case kPixelRgb565Le:
		return 2;
	case kPixelRgb24:
	case kPixelBgr24:
		return 3;
	case kPixelArgb32:
	case kPixelAbgr32:
	case kPixelBgra32:
	case kPixelRgba32:
		return 4;
	default:
		return 0;
	}
}

PixelKind pixelKindOf(const Graphics::PixelFormat &format) {
	if (format.bytesPerPixel == 1)
		return kPixelIndexed8;

	// The words of the host: on a big endian host the same format is the big endian layout.
#ifdef SCUMM_LITTLE_ENDIAN
	static const bool kLittle = true;
#else
	static const bool kLittle = false;
#endif

	if (format.bytesPerPixel == 2) {
		if (format.rBits() == 5 && format.gBits() == 5 && format.bBits() == 5 && format.rShift == 10 && format.gShift == 5 && format.bShift == 0)
			return kLittle ? kPixelRgb555Le : kPixelRgb555Be;

		if (format.rBits() == 5 && format.gBits() == 6 && format.bBits() == 5 && format.rShift == 11 && format.gShift == 5 && format.bShift == 0)
			return kLittle ? kPixelRgb565Le : kPixelRgb565Be;

		return kPixelNone;
	}

	if (format.bytesPerPixel == 3)
		return format.rShift == 16 ? (kLittle ? kPixelBgr24 : kPixelRgb24) : (kLittle ? kPixelRgb24 : kPixelBgr24);

	if (format.bytesPerPixel != 4)
		return kPixelNone;

	// A 32-bit word with the colours in the low 24 bits is an alpha byte followed by red, green and blue on a big endian host.
	if (format.rShift == 16 && format.gShift == 8 && format.bShift == 0)
		return kLittle ? kPixelBgra32 : kPixelArgb32;

	if (format.rShift == 0 && format.gShift == 8 && format.bShift == 16)
		return kLittle ? kPixelRgba32 : kPixelAbgr32;

	return kPixelNone;
}

TileCanvas::TileCanvas() : _rowBytes(0), _width(0), _height(0), _kind(kPixelNone), _decoded(0) {
}

bool TileCanvas::load(const TileSetInfo &set, PixelKind kind, QuickTime::CanvasLayout layout, TileDecoder &decoder) {
	// Decoding the tiles and putting them in the layout of the release is the work of the data package.
	_pixels.clear();
	_decoded = 0;
	_kind = kind;
	return false;
}

} // End of namespace QuickTimeVr
