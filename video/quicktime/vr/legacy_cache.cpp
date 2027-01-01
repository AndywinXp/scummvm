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

#include "video/quicktime/vr/legacy_cache.h"

#include "common/endian.h"
#include "common/util.h"
#include "graphics/managed_surface.h"

namespace QuickTimeVr {

namespace {

// The most tiles that a grid may have: what the table of the tiles in memory holds.
const int kMostTiles = 192;

// The bytes that the buffer has beyond the ring, for the loops that read and write four bytes at a
// time.
const int kBufferSlack = 16;

}

Graphics::PixelFormat legacyPixelFormat(LegacyLayout layout, bool redFirst) {
	switch (layout) {
	case kLegacyLayout555:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case kLegacyLayout565:
		return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	default:
		// Three bytes in the order of memory, which on a big endian host is the order of the
		// number's digits.
#ifdef SCUMM_LITTLE_ENDIAN
		return redFirst ? Graphics::PixelFormat(3, 8, 8, 8, 0, 0, 8, 16, 0) : Graphics::PixelFormat(3, 8, 8, 8, 0, 16, 8, 0, 0);
#else
		return redFirst ? Graphics::PixelFormat(3, 8, 8, 8, 0, 16, 8, 0, 0) : Graphics::PixelFormat(3, 8, 8, 8, 0, 0, 8, 16, 0);
#endif
	}
}

LegacyTileCache::LegacyTileCache(TileDecoder &decoder, uint32 trackId, LegacyLayout layout, bool redFirst, int tileWidth, int tileHeight, int cacheRows,
		int columns) : _decoder(decoder), _trackId(trackId), _layout(layout), _redFirst(redFirst), _format(legacyPixelFormat(layout, redFirst)),
		_tileWidth(tileWidth), _tileHeight(tileHeight), _cacheRows(cacheRows), _cacheColumns(columns), _panoramaRows(cacheRows),
		_panoramaColumns(columns), _bytesPerPixel(legacyBytesPerPixel(layout)), _rowBytes(columns * _bytesPerPixel * tileWidth), _sampleBase(1) {
	_buffer.resize(_rowBytes * _tileHeight * _cacheRows + kBufferSlack);
	for (uint i = 0; i < _buffer.size(); i++)
		_buffer[i] = 0;

	_cellTiles.resize(_cacheRows * _cacheColumns);
	_tileStates.resize(_panoramaRows * _panoramaColumns);
	reset();
}

bool LegacyTileCache::gridFits(int rows, int columns) {
	return rows > 0 && columns > 0 && (int64)rows * columns <= kMostTiles;
}

void LegacyTileCache::setGrid(int rows, int columns) {
	if (!gridFits(rows, columns))
		return;

	_panoramaRows = rows;
	_panoramaColumns = columns;
	_tileStates.resize(rows * columns);
}

void LegacyTileCache::reset() {
	for (uint i = 0; i < _cellTiles.size(); i++)
		_cellTiles[i] = -1;

	for (uint i = 0; i < _tileStates.size(); i++)
		_tileStates[i] = kTileAbsent;
}

int LegacyTileCache::cachedWidth() const {
	if (_panoramaColumns == _cacheColumns || _cacheColumns == 1)
		return _tileWidth * _cacheColumns;

	return _tileWidth * (_cacheColumns - 1);
}

int LegacyTileCache::cachedHeight() const {
	if (_panoramaRows == _cacheRows || _cacheRows == 1)
		return _tileHeight * _cacheRows;

	return _tileHeight * (_cacheRows - 1);
}

// The tile of a row and column of the grid, which wrap.
int LegacyTileCache::wrappedTile(int row, int column) const {
	row = row % _panoramaRows;
	if (row < 0)
		row += _panoramaRows;

	column = column % _panoramaColumns;
	if (column < 0)
		column += _panoramaColumns;

	return _panoramaColumns * row + column;
}

void LegacyTileCache::loadVisibleTiles(const int32 bounds[4]) {
	int firstRow = bounds[1] / _tileHeight;
	int lastRow = bounds[3] / _tileHeight;
	int firstColumn = bounds[0] / _tileWidth;
	int lastColumn = bounds[2] / _tileWidth;

	if (firstColumn < 0)
		firstColumn = 0;

	if (lastColumn >= _panoramaColumns)
		lastColumn = _panoramaColumns - 1;

	if (firstRow > lastRow)
		lastRow += _panoramaRows;

	// A view cannot show more rows than the image has: a range that is wider only repeats the
	// tiles.
	if (lastRow - firstRow >= _panoramaRows)
		lastRow = firstRow + _panoramaRows - 1;

	for (int row = firstRow; row <= lastRow; row++) {
		for (int column = firstColumn; column <= lastColumn; column++) {
			if (_tileStates[wrappedTile(row, column)] != kTileLoaded)
				loadTile(row, column);
		}
	}
}

bool LegacyTileCache::loadTile(int row, int column) {
	if (row < 0) {
		row = row % _panoramaRows;
		if (row < 0)
			row += _panoramaRows;
	}

	if (column < 0 || column >= _cacheColumns)
		return false;

	int tile = wrappedTile(row, column);
	int cellRow = row % _cacheRows;
	int cell = _cacheColumns * cellRow + column;
	byte *destination = &_buffer[0] + (_bytesPerPixel * _tileWidth * column + _tileHeight * _rowBytes * cellRow);

	Graphics::ManagedSurface picture;
	bool decoded = _decoder.decodeTile(_trackId, (uint32)(tile + _sampleBase - 1), _format, picture);
	int state = kTileLoaded;

	if (decoded && !picture.empty()) {
		storeTile(picture, destination);
	} else {
		// A tile that cannot be read is left black and asked for again at the next picture.
		for (int y = 0; y < _tileHeight; y++) {
			byte *line = destination + y * _rowBytes;
			for (int x = 0; x < _tileWidth * _bytesPerPixel; x++)
				line[x] = 0;
		}

		state = kTileAbsent;
	}

	int previous = _cellTiles[cell];
	if (previous != -1)
		_tileStates[previous] = kTileAbsent;

	_cellTiles[cell] = (int16)tile;
	_tileStates[tile] = state;
	return true;
}

void LegacyTileCache::storeTile(const Graphics::ManagedSurface &picture, byte *destination) const {
	int width = MIN<int>(picture.w, _tileWidth);
	int height = MIN<int>(picture.h, _tileHeight);
	const Graphics::PixelFormat &format = picture.format;
	bool sameFormat = format == _format;

	for (int y = 0; y < height; y++) {
		const byte *source = (const byte *)picture.getBasePtr(0, y);
		byte *line = destination + y * _rowBytes;

		for (int x = 0; x < width; x++) {
			if (_bytesPerPixel == 2) {
				uint32 value;
				if (format.bytesPerPixel == 2) {
					value = READ_UINT16(source + 2 * x);
				} else {
					value = format.bytesPerPixel == 4 ? READ_UINT32(source + 4 * x) : 0;
				}

				if (!sameFormat) {
					byte r, g, b;
					format.colorToRGB(value, r, g, b);
					value = _format.RGBToColor(r, g, b);
				}

				WRITE_LE_UINT16(line + 2 * x, (uint16)value);
				continue;
			}

			byte r, g, b;
			const byte *pixel = source + format.bytesPerPixel * x;
			uint32 value;
			if (format.bytesPerPixel == 3) {
#ifdef SCUMM_LITTLE_ENDIAN
				value = pixel[0] | (pixel[1] << 8) | (pixel[2] << 16);
#else
				value = (pixel[0] << 16) | (pixel[1] << 8) | pixel[2];
#endif
			} else {
				value = format.bytesPerPixel == 4 ? READ_UINT32(pixel) : READ_UINT16(pixel);
			}

			format.colorToRGB(value, r, g, b);
			byte *out = line + 3 * x;
			if (_redFirst) {
				out[0] = r;
				out[1] = g;
				out[2] = b;
			} else {
				out[0] = b;
				out[1] = g;
				out[2] = r;
			}
		}
	}
}

} // End of namespace QuickTimeVr
