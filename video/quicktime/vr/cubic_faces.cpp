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

#include "common/util.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/vr/cubic_camera.h"
#include "video/quicktime/vr/cubic_faces.h"

namespace QuickTimeVr {

CubicFaceSet::CubicFaceSet() : _kind(kPixelNone), _hotSpots(false) {
}

bool CubicFaceSet::load(TileDecoder &decoder, const TileSetInfo &set, uint count, const Graphics::PixelFormat &format,
		const Common::Array<CubicFace> &orientations) {
	_faces.clear();
	_kind = pixelKindOf(format);
	_hotSpots = format.bytesPerPixel == 1;

	int bytes = bytesPerPixel(_kind);

	if (bytes == 0 || count == 0 || set.trackId == 0)
		return false;

	_faces.resize(count);

	// The size of the faces is that of the first picture, unless the node says it.
	int width = set.tileWidth;
	int height = set.tileHeight;
	uint decoded = 0;
	Common::Array<bool> usable;

	usable.resize(count);
	for (uint i = 0; i < count; i++) {
		Graphics::ManagedSurface tile;

		if (!decoder.decodeTile(set.trackId, set.firstSample + i, format, tile))
			continue;

		if (tile.w <= 0 || tile.h <= 0 || tile.format.bytesPerPixel != format.bytesPerPixel)
			continue;

		if (width == 0) {
			width = tile.w;
			height = tile.h;
		}

		// A picture of another size than the first one is not a face of this cube.
		if (tile.w != width || tile.h != height)
			continue;

		store(_faces[i], tile, bytes);
		usable[i] = true;
		decoded++;
	}

	if (decoded == 0 || width <= 0 || height <= 0) {
		_faces.clear();
		return false;
	}

	// The faces that are missing show a placeholder, which for hot spots is no hot spot at all.
	Face placeholder;

	placeholder.width = width;
	placeholder.height = height;
	placeholder.rowBytes = (width + 1) * bytes;
	placeholder.pixels.resize((uint)placeholder.rowBytes * (uint)(height + 1));
	if (!_hotSpots)
		drawPlaceholder(placeholder, format);

	for (uint i = 0; i < count; i++) {
		if (!usable[i]) {
			_faces[i].width = placeholder.width;
			_faces[i].height = placeholder.height;
			_faces[i].rowBytes = placeholder.rowBytes;
			_faces[i].pixels = placeholder.pixels;
		}

		CubicFace orientation;

		if (i < orientations.size())
			orientation = orientations[i];
		else
			cubicDefaultFace(i, orientation);

		cubicFaceMatrix(width, height, orientation, _faces[i].inverse);
	}

	return true;
}

// Copy a picture into the memory of a face, which has one more row and column that stay zero.
void CubicFaceSet::store(Face &face, const Graphics::ManagedSurface &picture, int bytes) {
	face.width = picture.w;
	face.height = picture.h;
	face.rowBytes = (picture.w + 1) * bytes;
	face.pixels.resize((uint)face.rowBytes * (uint)(picture.h + 1));

	for (int y = 0; y < picture.h; y++) {
		const byte *source = (const byte *)picture.getBasePtr(0, y);

		for (int x = 0; x < picture.w * bytes; x++)
			face.pixels[(uint)(y * face.rowBytes + x)] = source[x];
	}
}

namespace {

// The grey of the grid, as the original gets it. A layout of 16 bits has five bits for every
// colour, and a green of six bits has the sixth bit clear: 0xA4 becomes 20 in each, and 40 in a
// green of six.
uint32 gridGrey(const Graphics::PixelFormat &format) {
	if (format.bytesPerPixel != 2)
		return format.RGBToColor(0xA4, 0xA4, 0xA4);

	uint32 five = 0xA4 >> 3;
	uint32 green = format.gBits() == 6 ? five << 1 : five;

	return (five << format.rShift) | (green << format.gShift) | (five << format.bShift);
}

// A pixel as the memory of a face holds it: the word of the host. The colours of the grid have the
// same value in every channel, so the bytes of a layout of three are the same in any order.
void putPixel(byte *destination, uint32 color, int bytes) {
	switch (bytes) {
	case 1:
		destination[0] = (byte)color;
		break;

	case 2:
		WRITE_UINT16(destination, (uint16)color);
		break;

	case 3:
		destination[0] = (byte)color;
		destination[1] = (byte)(color >> 8);
		destination[2] = (byte)(color >> 16);
		break;

	default:
		WRITE_UINT32(destination, color);
		break;
	}
}

void fillArea(int rowBytes, int bytes, byte *pixels, const Common::Rect &area, uint32 color) {
	for (int y = area.top; y < area.bottom; y++) {
		for (int x = area.left; x < area.right; x++)
			putPixel(pixels + y * rowBytes + x * bytes, color, bytes);
	}
}

} // End of anonymous namespace

// A black picture with a grey grid: the lines are about a hundred and twenty-eighth of the height
// wide and every eighth of the height apart, but not closer than three pixels.
void CubicFaceSet::drawPlaceholder(Face &face, const Graphics::PixelFormat &format) {
	int bytes = format.bytesPerPixel;
	uint32 black = format.RGBToColor(0, 0, 0);
	uint32 grey = gridGrey(format);
	int width = face.width;
	int height = face.height;
	int step = MAX(height / 8, 3);
	int thickness = MAX(height / 128, 1);
	byte *pixels = face.pixels.data();

	fillArea(face.rowBytes, bytes, pixels, Common::Rect(0, 0, width, height), black);
	for (int line = 0; line <= height; line += step)
		fillArea(face.rowBytes, bytes, pixels, Common::Rect(0, MIN(line, height), width, MIN(line + thickness, height)), grey);

	for (int line = 0; line <= width; line += step)
		fillArea(face.rowBytes, bytes, pixels, Common::Rect(MIN(line, width), 0, MIN(line + thickness, width), height), grey);
}

byte CubicFaceSet::pixelAt(uint face, int x, int y) const {
	if (face >= _faces.size())
		return 0;

	const Face &f = _faces[face];

	if (x < 0 || y < 0 || x >= f.width || y >= f.height)
		return 0;

	return f.pixels[(uint)(y * f.rowBytes + x * bytesPerPixel(_kind))];
}

void CubicFaceSet::projections(const CubicMatrix &view, Common::Array<CubicMatrix> &result) const {
	result.resize(_faces.size());
	for (uint i = 0; i < _faces.size(); i++)
		cubicMultiply(_faces[i].inverse, view, result[i]);
}

void CubicFaceSet::textures(Common::Array<CubicTexture> &result) const {
	result.resize(_faces.size());
	for (uint i = 0; i < _faces.size(); i++) {
		result[i].pixels = _faces[i].pixels.data();
		result[i].rowBytes = _faces[i].rowBytes;
		result[i].width = _faces[i].width;
		result[i].height = _faces[i].height;
	}
}

} // End of namespace QuickTimeVr
