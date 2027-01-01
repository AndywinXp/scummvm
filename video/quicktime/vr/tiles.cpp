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

#include "common/rect.h"

namespace QuickTimeVr {

namespace {

// The most memory that a canvas may take, which stops a damaged size from asking for a gigabyte
const uint64 kMaxCanvasBytes = 512ull * 1024 * 1024;

// The columns that an upright canvas holds after its last one
const int kExtraColumns = 4;

// The largest width and height of a canvas: the coordinates of a rectangle are 16 bits
const uint64 kMaxDimension = 32767;

const uint32 kSlackBytes = 16;

// What the missing-tile pattern is drawn with: 0xA410 of 0xFFFF, on black
const int kGrey = 0xA4;

// Where the bytes of the colours of a layout of 24 or 32 bits lie in memory, -1 for none
struct ByteOrder {
	int red;
	int green;
	int blue;
	int alpha;
};

ByteOrder byteOrderOf(PixelKind kind) {
	switch (kind) {
	case kPixelRgb24:
		return ByteOrder{0, 1, 2, -1};
	case kPixelBgr24:
		return ByteOrder{2, 1, 0, -1};
	case kPixelArgb32:
		return ByteOrder{1, 2, 3, 0};
	case kPixelAbgr32:
		return ByteOrder{3, 2, 1, 0};
	case kPixelBgra32:
		return ByteOrder{2, 1, 0, 3};
	case kPixelRgba32:
		return ByteOrder{0, 1, 2, 3};
	default:
		return ByteOrder{-1, -1, -1, -1};
	}
}

bool isBigEndianWord(PixelKind kind) {
	return kind == kPixelRgb555Be || kind == kPixelRgb565Be;
}

bool hostIsBigEndian() {
#ifdef SCUMM_BIG_ENDIAN
	return true;
#else
	return false;
#endif
}

// The bytes of a pixel of a colour, in the order that the layout keeps them in memory. Layouts with
// an alpha byte get an opaque one.
void makeColor(PixelKind kind, int red, int green, int blue, byte *out) {
	switch (kind) {
	case kPixelIndexed8:
		out[0] = 0;
		break;
	case kPixelRgb555Be:
	case kPixelRgb555Le:
	case kPixelRgb565Be:
	case kPixelRgb565Le: {
		bool is555 = kind == kPixelRgb555Be || kind == kPixelRgb555Le;
		uint16 word;
		if (is555)
			word = (uint16)(((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3));
		else
			word = (uint16)(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
		if (isBigEndianWord(kind)) {
			out[0] = (byte)(word >> 8);
			out[1] = (byte)word;
		} else {
			out[0] = (byte)word;
			out[1] = (byte)(word >> 8);
		}
		break;
	}
	default: {
		ByteOrder order = byteOrderOf(kind);
		if (order.red < 0)
			break;

		out[order.red] = (byte)red;
		out[order.green] = (byte)green;
		out[order.blue] = (byte)blue;
		if (order.alpha >= 0)
			out[order.alpha] = 0xFF;
		break;
	}
	}
}

struct Buffer {
	byte *pixels;
	int rowBytes;
	int width;
	int height;
	int bytes;

	byte *at(int x, int y) const { return pixels + (int32)y * rowBytes + (int32)x * bytes; }

	void fill(const Common::Rect &area, const byte *color) const {
		uint32 word = 0;
		if (bytes == 4)
			memcpy(&word, color, 4);

		for (int y = area.top; y < area.bottom; y++) {
			byte *row = at(area.left, y);
			if (bytes == 1) {
				memset(row, color[0], (size_t)(area.right - area.left));
			} else if (bytes == 4) {
				for (int x = area.left; x < area.right; x++, row += 4)
					memcpy(row, &word, 4);
			} else {
				for (int x = area.left; x < area.right; x++, row += bytes)
					memcpy(row, color, bytes);
			}
		}
	}
};

// A line that the pen of the original draws: a square of the pen size follows the line from one end
// to the other, and only what falls inside the clip is painted.
void drawLine(const Buffer &buffer, const Common::Rect &clip, int x0, int y0, int x1, int y1, int pen, const byte *color) {
	int dx = x1 > x0 ? x1 - x0 : x0 - x1;
	int dy = y1 > y0 ? y1 - y0 : y0 - y1;
	int stepX = x0 < x1 ? 1 : -1;
	int stepY = y0 < y1 ? 1 : -1;
	int error = dx - dy;

	for (;;) {
		Common::Rect square(x0, y0, x0 + pen, y0 + pen);
		square.clip(clip);
		if (!square.isEmpty())
			buffer.fill(square, color);

		if (x0 == x1 && y0 == y1)
			break;

		int doubled = 2 * error;
		if (doubled > -dy) {
			error -= dy;
			x0 += stepX;
		}

		if (doubled < dx) {
			error += dx;
			y0 += stepY;
		}
	}
}

// What a tile that cannot be decoded shows: black, with grey lines on it that belong to the picture
// as a whole, so that the missing tiles of a picture form one pattern. A turned picture (the first
// format's rotated canvas) is drawn with a grid of eight columns; an upright one with a grid of
// eight rows. The lines at the edges of the tiles and the two diagonals are the same.
void drawMissingTile(const Buffer &buffer, PixelKind kind, const Common::Rect &area, int imageWidth, int imageHeight, bool rotatedCanvas, int tileWidth,
		int tileHeight) {
	byte black[4] = {0, 0, 0, 0};
	byte grey[4] = {0, 0, 0, 0};
	makeColor(kind, 0, 0, 0, black);
	makeColor(kind, kGrey, kGrey, kGrey, grey);
	buffer.fill(area, black);

	int extent = rotatedCanvas ? imageWidth : imageHeight;
	int pen = extent / 128;
	int spacing = extent / 8;
	if (spacing < 3)
		spacing = 3;

	if (pen < 1)
		pen = 1;

	int half = pen / 2;
	if (rotatedCanvas) {
		for (int x = 0; x <= imageWidth; x += spacing)
			drawLine(buffer, area, x, 0, x, imageHeight, pen, grey);

		for (int y = 0; y <= imageHeight; y += tileHeight)
			drawLine(buffer, area, 0, y - half, imageWidth, y - half, pen, grey);

		drawLine(buffer, area, imageWidth / 20, 0, imageWidth - imageWidth / 20, imageHeight, pen, grey);
		drawLine(buffer, area, imageWidth - imageWidth / 20, 0, imageWidth / 20, imageHeight, pen, grey);
	} else {
		for (int y = 0; y <= imageHeight; y += spacing)
			drawLine(buffer, area, 0, y, imageWidth, y, pen, grey);

		for (int x = 0; x <= imageWidth; x += tileWidth)
			drawLine(buffer, area, x - half, 0, x - half, imageHeight, pen, grey);

		drawLine(buffer, area, 0, imageHeight / 20, imageWidth, imageHeight - imageHeight / 20, pen, grey);
		drawLine(buffer, area, 0, imageHeight - imageHeight / 20, imageWidth, imageHeight / 20, pen, grey);
	}
}

// Put the picture of a tile into the area of the canvas that it fills, turned by a quarter
// clockwise when the canvas is the turned one. What the picture has beyond its area is left out.
void placeTile(const Buffer &buffer, const Graphics::ManagedSurface &tile, const Common::Rect &area, bool turned, bool swapWords) {
	const int bytes = buffer.bytes;
	const int rows = MIN<int>(tile.h, turned ? area.width() : area.height());
	const int columns = MIN<int>(tile.w, turned ? area.height() : area.width());

	for (int row = 0; row < rows; row++) {
		const byte *source = (const byte *)tile.getBasePtr(0, row);

		// The original keeps the tiles in the slots of a cache of samples and decodes them when a view asks for them. Every tile is decoded
		// here at the start; a tile that is not turned lands as rows of the canvas
		if (!turned && !(swapWords && bytes == 2)) {
			if (columns > 0)
				memcpy(buffer.at(area.left, area.top + row), source, (size_t)columns * bytes);

			continue;
		}

		for (int column = 0; column < columns; column++, source += bytes) {
			// Turned, a column of the picture becomes a row of the canvas, and its rows are counted
			// from the bottom
			int targetX = turned ? area.left + (area.width() - 1 - row) : area.left + column;
			int targetY = turned ? area.top + column : area.top + row;
			byte *target = buffer.at(targetX, targetY);
			if (swapWords && bytes == 2) {
				target[0] = source[1];
				target[1] = source[0];
			} else {
				memcpy(target, source, bytes);
			}
		}
	}
}

} // End of anonymous namespace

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

	// A 32-bit word with the colours in the low 24 bits is an alpha byte followed by red, green and
	// blue on a big endian host.
	if (format.rShift == 16 && format.gShift == 8 && format.bShift == 0)
		return kLittle ? kPixelBgra32 : kPixelArgb32;

	if (format.rShift == 0 && format.gShift == 8 && format.bShift == 16)
		return kLittle ? kPixelRgba32 : kPixelAbgr32;

	return kPixelNone;
}

Graphics::PixelFormat pixelFormatOf(PixelKind kind) {
	switch (kind) {
	case kPixelIndexed8:
		return Graphics::PixelFormat::createFormatCLUT8();
	case kPixelRgb555Be:
	case kPixelRgb555Le:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case kPixelRgb565Be:
	case kPixelRgb565Le:
		return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	case kPixelRgb24:
		return Graphics::PixelFormat::createFormatRGB24();
	case kPixelBgr24:
		return Graphics::PixelFormat::createFormatBGR24();
	case kPixelArgb32:
		return Graphics::PixelFormat::createFormatARGB32();
	case kPixelAbgr32:
		return Graphics::PixelFormat::createFormatABGR32();
	case kPixelBgra32:
		return Graphics::PixelFormat::createFormatBGRA32();
	case kPixelRgba32:
		return Graphics::PixelFormat::createFormatRGBA32();
	default:
		return Graphics::PixelFormat(0, 0, 0, 0, 0, 0, 0, 0, 0);
	}
}

TileCanvas::TileCanvas() : _rowBytes(0), _width(0), _height(0), _kind(kPixelNone), _decoded(0) {
}

bool TileCanvas::load(const TileSetInfo &set, PixelKind kind, QuickTime::CanvasLayout layout, TileDecoder &decoder) {
	_pixels.clear();
	_rowBytes = 0;
	_width = 0;
	_height = 0;
	_decoded = 0;
	_kind = kind;

	const int bytes = bytesPerPixel(kind);
	if (bytes == 0 || set.trackId == 0 || set.tileWidth == 0 || set.tileHeight == 0 || set.tilesAcross == 0 || set.tilesDown == 0)
		return false;

	// The pictures make an image as it is stored; the upright canvas of a file that stores it
	// turned has the pictures turned back
	const bool upright = layout == QuickTime::kCanvasUpright;
	const bool turned = upright && set.verticalLayout;
	const uint64 tileWidth = set.tileWidth;
	const uint64 tileHeight = set.tileHeight;
	const uint64 storedWidth = tileWidth * set.tilesAcross;
	const uint64 storedHeight = tileHeight * set.tilesDown;
	const uint64 imageWidth = turned ? storedHeight : storedWidth;
	const uint64 imageHeight = turned ? storedWidth : storedHeight;

	// The canvas of the first generation has rows after the last: the first of them repeats the
	// first row, for the reads that go past the end; the upright one has columns after the last
	// that repeat the first ones, so that the pan wraps without a test
	const uint64 width = imageWidth + (upright ? kExtraColumns : 0);
	const uint64 height = imageHeight + (upright ? 0 : 2 * bytes);
	if (width > kMaxDimension || height > kMaxDimension)
		return false;

	const uint32 rowBytes = ((uint32)width * bytes + 3) & ~3u;
	const uint64 total = (uint64)rowBytes * height;
	if (total > kMaxCanvasBytes)
		return false;

	// A few bytes after the last row are the room that the readers of the pixels may go over
	_pixels.resize((uint32)total + kSlackBytes);
	_rowBytes = (int)rowBytes;
	_width = (int)width;
	_height = (int)height;

	Buffer buffer;
	buffer.pixels = _pixels.data();
	buffer.rowBytes = _rowBytes;
	buffer.width = _width;
	buffer.height = _height;
	buffer.bytes = bytes;

	byte black[4] = {0, 0, 0, 0};
	makeColor(kind, 0, 0, 0, black);

	// The canvas is cleared already, by the resize of the array: black that is made of zero bytes is there
	bool blackIsZero = true;
	for (int i = 0; i < bytes; i++)
		blackIsZero = blackIsZero && black[i] == 0;

	if (!blackIsZero)
		buffer.fill(Common::Rect(0, 0, _width, _height), black);

	// Ask for the colours of the layout in the order of the host, and put the bytes of a 16-bit
	// word right afterwards when the layout has them the other way round
	const Graphics::PixelFormat format = pixelFormatOf(kind);
	const bool swapWords = bytes == 2 && isBigEndianWord(kind) != hostIsBigEndian();

	// A file that stores the image upright numbers its tiles down the columns, one that stores it
	// turned along the rows
	const bool numberedAlongRows = set.verticalLayout;

	Graphics::ManagedSurface tile;
	for (uint32 down = 0; down < set.tilesDown; down++) {
		for (uint32 across = 0; across < set.tilesAcross; across++) {
			uint32 index = numberedAlongRows ? across + down * set.tilesAcross : down + across * set.tilesDown;

			Common::Rect area;
			if (turned)
				area = Common::Rect((int)((set.tilesDown - 1 - down) * tileHeight), (int)(across * tileWidth), (int)((set.tilesDown - down) * tileHeight),
					(int)((across + 1) * tileWidth));
			else
				area = Common::Rect((int)(across * tileWidth), (int)(down * tileHeight), (int)((across + 1) * tileWidth), (int)((down + 1) * tileHeight));

			bool decoded = decoder.decodeTile(set.trackId, set.firstSample + index, format, tile) && tile.format == format && tile.w > 0 && tile.h > 0;
			if (decoded) {
				placeTile(buffer, tile, area, turned, swapWords);
				_decoded++;
			} else if (kind != kPixelIndexed8) {
				// The pattern is drawn on the canvas without its extra rows or columns
				drawMissingTile(buffer, kind, area, (int)imageWidth, (int)imageHeight, !upright, turned ? (int)tileHeight : (int)tileWidth, (int)tileHeight);
			}
		}
	}

	if (_decoded == 0) {
		_pixels.clear();
		_rowBytes = 0;
		_width = 0;
		_height = 0;
		return false;
	}

	if (upright) {
		for (int y = 0; y < (int)imageHeight; y++)
			memcpy(buffer.at((int)imageWidth, y), buffer.at(0, y), kExtraColumns * bytes);
	} else {
		memcpy(buffer.at(0, (int)imageHeight), buffer.at(0, 0), (int)imageWidth * bytes);
	}

	return true;
}

} // End of namespace QuickTimeVr
