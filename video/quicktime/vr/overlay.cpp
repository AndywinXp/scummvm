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

#include "video/quicktime/vr/overlay.h"

#include "common/util.h"

namespace QuickTimeVr {

HotSpotPicture::HotSpotPicture() : _width(0), _height(0), _rowBytes(0) {
	for (int i = 0; i < 256; i++)
		_answering[i] = false;
}

void HotSpotPicture::create(int width, int height) {
	_width = MAX(width, 0);
	_height = MAX(height, 0);
	_rowBytes = (_width + 3) & ~3;

	// The memory goes a little past the last row, which the checks of the pixels near the end read
	_ids.clear();
	_ids.resize(_rowBytes * (_height + 2) + 16);

	for (int i = 0; i < 256; i++)
		_answering[i] = false;
}

void HotSpotPicture::setId(int x, int y, byte id) {
	if (x >= 0 && y >= 0 && x < _width && y < _height)
		_ids[y * _rowBytes + x] = id;
}

byte HotSpotPicture::id(int x, int y) const {
	if (x < 0 || y < 0 || x >= _width || y >= _height)
		return 0;

	return _ids[y * _rowBytes + x];
}

byte HotSpotPicture::memory(int offset) const {
	if (offset < 0 || (uint)offset >= _ids.size())
		return 0;

	return _ids[offset];
}

void HotSpotPicture::addRegion(uint32 id, const QuickTime::Region &region) {
	if (id == 0 || id > 255)
		return;

	Common::Rect bounds = region.bounds();

	bounds.clip(Common::Rect(_width, _height));

	for (int y = bounds.top; y < bounds.bottom; y++) {
		for (int x = bounds.left; x < bounds.right; x++) {
			if (region.contains(x, y))
				_ids[y * _rowBytes + x] = (byte)id;
		}
	}
}

void HotSpotPicture::setAnswering(uint32 id, bool answers) {
	if (id < 256)
		_answering[id] = answers;
}

namespace {

// The 8-bit values of the colours that shade a hot spot: what is added to each channel
struct Shade {
	int red;
	int green;
	int blue;
};

// The picture is darkened to three quarters of its value in the release of 4.1.2, and in the last
// one by a quarter taken from the value itself
const Shade kTint4 = {0, 0x0C, 0x3F};
const Shade kTint5 = {0, 0x18, 0x3F};

/**
 * Reads and writes the colours of a picture in any format. A colour is handled as
 * three values up to 255; a picture with fewer bits for a channel has the low bits
 * of the values that it gives clear, or half a step added when the middle of the
 * step is asked for.
 */
class PixelEditor {
public:
	explicit PixelEditor(Graphics::ManagedSurface &surface) : _surface(surface), _indexed(false) {
		if (surface.format.bytesPerPixel == 1 && surface.hasPalette()) {
			surface.grabPalette(_palette, 0, 256);
			_indexed = true;
		}
	}

	bool usable() const { return _surface.format.bytesPerPixel != 1 || _indexed; }

	void read(int x, int y, int &red, int &green, int &blue) const {
		const Graphics::PixelFormat &format = _surface.format;

		if (_indexed) {
			const int index = *((const byte *)_surface.getBasePtr(x, y));

			red = _palette[index * 3];
			green = _palette[index * 3 + 1];
			blue = _palette[index * 3 + 2];
			return;
		}

		const uint32 color = pixel(x, y);

		red = (int)((color >> format.rShift) & ((1u << format.rBits()) - 1)) << format.rLoss;
		green = (int)((color >> format.gShift) & ((1u << format.gBits()) - 1)) << format.gLoss;
		blue = (int)((color >> format.bShift) & ((1u << format.bBits()) - 1)) << format.bLoss;
	}

	// The colour with half a step added to each channel that has fewer than 8 bits: the middle of
	// the step that a value stands for
	void readMiddle(int x, int y, int &red, int &green, int &blue) const {
		read(x, y, red, green, blue);

		if (_indexed)
			return;

		red += (1 << _surface.format.rLoss) >> 1;
		green += (1 << _surface.format.gLoss) >> 1;
		blue += (1 << _surface.format.bLoss) >> 1;
	}

	void write(int x, int y, int red, int green, int blue) {
		const byte r = (byte)CLIP(red, 0, 255);
		const byte g = (byte)CLIP(green, 0, 255);
		const byte b = (byte)CLIP(blue, 0, 255);

		if (_indexed) {
			_surface.setPixel(x, y, nearest(r, g, b));
			return;
		}

		_surface.setPixel(x, y, _surface.format.RGBToColor(r, g, b));
	}

private:
	uint32 pixel(int x, int y) const {
		const byte *at = (const byte *)_surface.getBasePtr(x, y);

		switch (_surface.format.bytesPerPixel) {
		case 2:
			return *((const uint16 *)at);
		case 3:
			return READ_UINT24(at);
		default:
			break;
		}

		return *((const uint32 *)at);
	}

	int nearest(byte red, byte green, byte blue) const {
		int best = 0;
		int bestDistance = 0x7FFFFFFF;

		for (int i = 0; i < 256; i++) {
			const int dr = (int)_palette[i * 3] - red;
			const int dg = (int)_palette[i * 3 + 1] - green;
			const int db = (int)_palette[i * 3 + 2] - blue;
			const int distance = dr * dr + dg * dg + db * db;

			if (distance < bestDistance) {
				bestDistance = distance;
				best = i;
			}
		}

		return best;
	}

	Graphics::ManagedSurface &_surface;
	bool _indexed;
	byte _palette[256 * 3];
};

/**
 * Draws the overlay of the release whose hot spots are regions: the pixels of a hot spot are
 * blended with a blue, the pixels that touch what is not the hot spot are white, and the ones next
 * to those black.
 */
class RegionOverlay {
public:
	RegionOverlay(PixelEditor &editor, const HotSpotPicture &picture, const Common::Rect &area) : _editor(editor), _picture(picture), _area(area) {}

	void draw() {
		for (int y = 0; y < _picture.height(); y++) {
			for (int x = 0; x < _picture.width(); x++) {
				const byte id = _picture.id(x, y);

				if (id != 0 && _picture.answering(id))
					drawPixel(x, y, id);
			}
		}
	}

private:
	// Whether every pixel of a square of the picture is of the hot spot: a pixel that is not is
	// outside the region of the hot spot
	bool covers(int x, int y, int radius, byte id) const {
		for (int dy = -radius; dy <= radius; dy++) {
			for (int dx = -radius; dx <= radius; dx++) {
				if (_picture.id(x + dx, y + dy) != id)
					return false;
			}
		}

		return true;
	}

	void drawPixel(int x, int y, byte id) {
		const int atX = _area.left + x;
		const int atY = _area.top + y;

		if (!covers(x, y, 1, id)) {
			_editor.write(atX, atY, 255, 255, 255);
		} else if (!covers(x, y, 2, id)) {
			_editor.write(atX, atY, 0, 0, 0);
		} else {
			blend(atX, atY);
		}
	}

	// A quarter of the colour of the overlay and three quarters of what was there
	static int blendChannel(int value, int color) {
		return (value * 0xC001 + color * 0x3FFF) >> 16;
	}

	void blend(int x, int y) {
		int red, green, blue;

		_editor.readMiddle(x, y, red, green, blue);
		_editor.write(x, y, blendChannel(red, 0), blendChannel(green, 49), blendChannel(blue, 255));
	}

	PixelEditor &_editor;
	const HotSpotPicture &_picture;
	Common::Rect _area;
};

/**
 * Draws the overlay of the releases whose hot spots are a picture: the same
 * marks as the regions, found from the pixels around each one in a row-by-row
 * pass that knows a pixel to be inside when the one before it was.
 */
class PictureOverlay {
public:
	PictureOverlay(PixelEditor &editor, const HotSpotPicture &picture, const Common::Rect &area, bool newest)
		: _editor(editor), _picture(picture), _area(area), _newest(newest) {}

	void draw() {
		const int width = _picture.width();
		const int height = _picture.height();

		for (int y = 0; y < height; y++) {
			bool skipNext = false;

			for (int x = 0; x < width; x++) {
				const int at = y * _picture.rowBytes() + x;
				byte id = _picture.memory(at);
				bool onEdge = false;
				bool nearEdge = false;

				if (!skipNext && id != 0 && !_picture.answering(id))
					id = 0;

				if (!skipNext && id != 0) {
					onEdge = isEdge(x, y, at, id);

					if (onEdge)
						paint(x, y, 255, 255, 255);
					else
						nearEdge = isNearEdge(x, y, at, id);
				}

				skipNext = false;

				if (id == 0)
					continue;

				// A pixel that follows one in the middle of a hot spot needs only the column that
				// came into reach
				if (!onEdge && !nearEdge && ((_newest && x >= width - 2) || differsTwoToTheRight(at, id)))
					nearEdge = true;

				if (nearEdge) {
					paint(x, y, 0, 0, 0);
				} else if (!onEdge) {
					skipNext = true;
					shade(x, y);
				}
			}
		}
	}

private:
	// The memory is one block, so a place past the end of a row is a pixel of the next one
	bool differsTwoToTheRight(int at, byte id) const {
		const int rowBytes = _picture.rowBytes();

		for (int dy = -2; dy <= 2; dy++) {
			if (_picture.memory(at + dy * rowBytes + 2) != id)
				return true;
		}

		return false;
	}

	// A pixel is on the edge of the hot spot when one of the eight around it is not of it, or the
	// picture ends there
	bool isEdge(int x, int y, int at, byte id) const {
		const int rowBytes = _picture.rowBytes();

		if ((_newest && x >= _picture.width() - 1) || _picture.memory(at + 1) != id)
			return true;

		if (x <= 0 || _picture.memory(at - 1) != id)
			return true;

		if (y <= 0)
			return true;

		if (_picture.memory(at - rowBytes - 1) != id || _picture.memory(at - rowBytes) != id || _picture.memory(at - rowBytes + 1) != id)
			return true;

		if (y >= _picture.height() - 1)
			return true;

		return _picture.memory(at + rowBytes - 1) != id || _picture.memory(at + rowBytes) != id || _picture.memory(at + rowBytes + 1) != id;
	}

	// Next to the edge: a pixel is when one of the pixels two away on the left is not of the hot
	// spot, or the rows two above and below
	bool isNearEdge(int x, int y, int at, byte id) const {
		const int rowBytes = _picture.rowBytes();

		if (y <= 1 || y >= _picture.height() - 2)
			return true;

		for (int dy = -2; dy <= 2; dy += 4) {
			for (int dx = -1; dx <= 1; dx++) {
				if (_picture.memory(at + dy * rowBytes + dx) != id)
					return true;
			}
		}

		if (x <= 1)
			return true;

		for (int dy = -2; dy <= 2; dy++) {
			if (_picture.memory(at + dy * rowBytes - 2) != id)
				return true;
		}

		return false;
	}

	void paint(int x, int y, int red, int green, int blue) {
		_editor.write(_area.left + x, _area.top + y, red, green, blue);
	}

	// The release of 4.1.2 darkens a pixel to three quarters of it and tints it; the last one keeps
	// what a quarter takes away and tints it
	int shadeChannel(int value, int tint) const {
		return _newest ? value - (value >> 2) + tint : (value >> 2) + (value >> 1) + tint;
	}

	void shade(int x, int y) {
		const Shade &tint = _newest ? kTint5 : kTint4;
		int red, green, blue;

		_editor.readMiddle(_area.left + x, _area.top + y, red, green, blue);
		paint(x, y, shadeChannel(red, tint.red), shadeChannel(green, tint.green), shadeChannel(blue, tint.blue));
	}

	PixelEditor &_editor;
	const HotSpotPicture &_picture;
	Common::Rect _area;
	bool _newest;
};

}

void HotSpotOverlay::draw(Graphics::ManagedSurface &target, const Common::Rect &area, const HotSpotPicture &picture) const {
	PixelEditor editor(target);

	if (!editor.usable() || picture.width() == 0 || picture.height() == 0)
		return;

	// The overlay is drawn only where the picture of the view is
	Common::Rect fits = area;

	fits.clip(Common::Rect(target.w, target.h));

	if (fits != area || area.width() != picture.width() || area.height() != picture.height())
		return;

	switch (_version >= QuickTime::kVersion5_02 ? QuickTime::kOverlayPictureShaded :
			(_version >= QuickTime::kVersion4_12 ? QuickTime::kOverlayPicture : QuickTime::kOverlayRegions)) {
	case QuickTime::kOverlayRegions: {
		RegionOverlay overlay(editor, picture, area);

		overlay.draw();
		break;
	}
	case QuickTime::kOverlayPicture:
	case QuickTime::kOverlayPictureShaded: {
		PictureOverlay overlay(editor, picture, area, _version >= QuickTime::kVersion5_02);

		overlay.draw();
		break;
	}
	}

	target.addDirtyRect(area);
}

} // End of namespace QuickTimeVr
