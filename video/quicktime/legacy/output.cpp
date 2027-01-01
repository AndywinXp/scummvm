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

#include "video/quicktime/legacy/output.h"

#include "common/array.h"
#include "common/endian.h"
#include "common/memory.h"
#include "common/textconsole.h"
#include "common/util.h"

namespace QuickTimeLegacy {

namespace {

// The largest surface that is allocated (256 MB at 32 bits per pixel)
const uint32 kMaxPixels = 1 << 26;

// A half open span of a row
struct Span {
	int left;
	int right;
};

// The part of an area that lies inside a box; false when nothing does
bool clipToBox(const Common::Rect &box, const Common::Rect &area, Common::Rect &clipped) {
	int left = MAX(area.left, box.left);
	int top = MAX(area.top, box.top);
	int right = MIN(area.right, box.right);
	int bottom = MIN(area.bottom, box.bottom);

	if (left >= right || top >= bottom)
		return false;

	clipped.left = (int16)left;
	clipped.top = (int16)top;
	clipped.right = (int16)right;
	clipped.bottom = (int16)bottom;
	return true;
}

} // End of anonymous namespace

MovieOutput::MovieOutput(const QuickTime::DisplayModel &display) : _display(display), _background(0), _damaged(false), _paletteSeed(0), _paletteChanged(false) {
	_background = colorOf(255, 255, 255);
}

uint32 MovieOutput::colorOf(byte red, byte green, byte blue) const {
	if (!_display.isIndexed())
		return _display.format.RGBToColor(red, green, blue);

	uint nearest = 0;
	uint nearestDistance = 0xFFFFFFFFu;
	for (uint i = 0; i < _display.paletteSize(); i++) {
		int differenceRed = (int)_display.palette[i * 3] - red;
		int differenceGreen = (int)_display.palette[i * 3 + 1] - green;
		int differenceBlue = (int)_display.palette[i * 3 + 2] - blue;
		uint distance = (uint)(differenceRed * differenceRed + differenceGreen * differenceGreen + differenceBlue * differenceBlue);

		if (distance < nearestDistance) {
			nearest = i;
			nearestDistance = distance;
		}
	}

	return nearest;
}

void MovieOutput::setBox(const Common::Rect &box) {
	_box = box;
	_surface.free();
	_damaged = false;
	_damagedArea = Common::Rect();

	int width = box.right - box.left;
	int height = box.bottom - box.top;
	if (width <= 0 || height <= 0)
		return;

	if (width > 32767 || height > 32767 || (uint32)width * (uint32)height > kMaxPixels) {
		warning("QuickTime: a movie box of %dx%d pixels is too large to draw", width, height);
		return;
	}

	_surface.create((int16)width, (int16)height, _display.frameFormat());
	if (_display.isIndexed())
		_surface.setPalette(_display.palette, 0, 256);

	fill(box, _background);
}

void MovieOutput::fillSpan(int x1, int x2, int y, uint32 color) {
	int count = x2 - x1;
	byte *pixels = (byte *)_surface.getBasePtr(x1 - _box.left, y - _box.top);

	switch (_surface.format.bytesPerPixel) {
	case 1:
		memset(pixels, (byte)color, count);
		break;
	case 2:
		Common::memset16((uint16 *)pixels, (uint16)color, count);
		break;
	case 3:
		for (int i = 0; i < count; i++)
			WRITE_UINT24(pixels + i * 3, color);
		break;
	default:
		Common::memset32((uint32 *)pixels, color, count);
		break;
	}
}

void MovieOutput::fill(const Common::Rect &area, uint32 color) {
	Common::Rect clipped;
	if (!clipToBox(_box, area, clipped) || _surface.w == 0)
		return;

	for (int y = clipped.top; y < clipped.bottom; y++)
		fillSpan(clipped.left, clipped.right, y, color);

	extendDamage(clipped);
}

void MovieOutput::fillOutside(const Common::Rect *covered, uint count) {
	if (_surface.w == 0 || _surface.h == 0)
		return;

	Common::Array<Span> spans;
	spans.reserve(count);
	Common::Rect filled;
	bool anyFilled = false;

	for (int y = _box.top; y < _box.bottom; y++) {
		// The spans of the row that a rectangle covers, from the left to the right
		spans.clear();
		for (uint i = 0; i < count; i++) {
			if (covered[i].top > y || covered[i].bottom <= y || covered[i].left >= covered[i].right)
				continue;

			Span span;
			span.left = MAX<int>(covered[i].left, _box.left);
			span.right = MIN<int>(covered[i].right, _box.right);
			if (span.left >= span.right)
				continue;

			uint position = spans.size();
			spans.push_back(span);
			while (position > 0 && spans[position - 1].left > span.left) {
				spans[position] = spans[position - 1];
				position--;
			}
			spans[position] = span;
		}

		// The gaps between them are the exposed part
		int next = _box.left;
		for (uint i = 0; i <= spans.size(); i++) {
			int gapEnd = i < spans.size() ? spans[i].left : (int)_box.right;
			if (gapEnd > next) {
				fillSpan(next, gapEnd, y, _background);
				Common::Rect gap((int16)next, (int16)y, (int16)gapEnd, (int16)(y + 1));
				if (anyFilled) {
					filled.extend(gap);
				} else {
					filled = gap;
					anyFilled = true;
				}
			}

			if (i < spans.size())
				next = MAX(next, spans[i].right);
		}
	}

	if (anyFilled)
		extendDamage(filled);
}

void MovieOutput::damage(const Common::Rect &area) {
	Common::Rect clipped;
	if (clipToBox(_box, area, clipped))
		extendDamage(clipped);
}

void MovieOutput::extendDamage(const Common::Rect &area) {
	if (_damaged)
		_damagedArea.extend(area);
	else
		_damagedArea = area;

	_damaged = true;
}

void MovieOutput::clearDamage() {
	_damaged = false;
	_damagedArea = Common::Rect();
}

void MovieOutput::setPalette(const byte *rgb, uint start, uint count) {
	if (!_display.isIndexed() || !rgb || start >= 256)
		return;

	if (count > 256 - start)
		count = 256 - start;

	if (count == 0 || memcmp(_display.palette + start * 3, rgb, count * 3) == 0)
		return;

	memcpy(_display.palette + start * 3, rgb, count * 3);
	_paletteSeed++;
	_paletteChanged = true;

	if (_surface.w != 0 && _surface.h != 0) {
		_surface.setPalette(rgb, start, count);
		damage(_box);
	}
}

} // End of namespace QuickTimeLegacy
