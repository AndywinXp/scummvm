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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_CACHE_H
#define VIDEO_QUICKTIME_VR_LEGACY_CACHE_H

#include "common/array.h"
#include "graphics/pixelformat.h"

#include "video/quicktime/vr/legacy_blit.h"
#include "video/quicktime/vr/tiles.h"

/**
 * @file
 * The tiles of a panorama of the first file format, as the player keeps them.
 *
 * The image of a panorama is stored turned by a quarter: a row of the stored
 * image is a column of what the viewer sees. It is cut into a grid of tiles,
 * a tile being one sample of the video track of the node, in the order of
 * the rows of the grid. The player keeps as many rows of tiles in memory as
 * it was told to, in a ring: the row of the grid that comes after the last one
 * in memory takes the place of the oldest.
 */

namespace QuickTimeVr {

/**
 * The pixel format that a layout of the first generation asks the decoder for.
 *
 * @param redFirst  For 24-bit pictures, whether the bytes are red, green and
 *                  blue instead of blue, green and red.
 */
Graphics::PixelFormat legacyPixelFormat(LegacyLayout layout, bool redFirst);

class LegacyTileCache {
public:
	/**
	 * @param trackId      The track of the tiles of the image.
	 * @param redFirst     For 24-bit pictures, the bytes are red, green and blue.
	 * @param tileWidth    The size of a tile, which is that of its track: the width
	 *                     is the extent of the image up and down the view.
	 * @param tileHeight   The height is the extent around the pan.
	 * @param cacheRows    How many rows of tiles are kept in memory.
	 * @param columns      The columns of tiles of the grid, all of which are kept.
	 */
	LegacyTileCache(TileDecoder &decoder, uint32 trackId, LegacyLayout layout, bool redFirst, int tileWidth, int tileHeight, int cacheRows, int columns);

	/**
	 * Set the size of the grid of the panorama.
	 *
	 * A grid of more than 192 tiles is not taken: the grid stays what it was.
	 */
	void setGrid(int rows, int columns);

	/** Whether a grid of tiles is one that the cache can keep the state of. */
	static bool gridFits(int rows, int columns);

	/**
	 * Set the number of the sample of the first tile of the image of the node,
	 * counted from 1.
	 */
	void setSampleBase(int32 base) { _sampleBase = base; }

	/** Forget which tiles are in memory. */
	void reset();

	/**
	 * Decode the tiles that a rectangle of the stored image touches and that
	 * are not in memory.
	 *
	 * @param bounds  The top, left, bottom and right of the rectangle in pixels of
	 *                the stored image; left and right run around the pan.
	 */
	void loadVisibleTiles(const int32 bounds[4]);

	int tileWidth() const { return _tileWidth; }
	int tileHeight() const { return _tileHeight; }
	int cacheRows() const { return _cacheRows; }
	int cacheColumns() const { return _cacheColumns; }
	int panoramaRows() const { return _panoramaRows; }
	int panoramaColumns() const { return _panoramaColumns; }
	int bytesPerPixel() const { return _bytesPerPixel; }
	LegacyLayout layout() const { return _layout; }

	/**
	 * The width of the part of the memory that the view may read, in pixels.
	 */
	int cachedWidth() const;

	/** The same for the height, which runs around the pan. */
	int cachedHeight() const;

	/**
	 * The memory of the tiles; its rows are the rows of tiles in memory, one
	 * after the other.
	 */
	const byte *buffer() const { return &_buffer[0]; }

	/** The distance in bytes between two rows of the stored image in memory. */
	int rowBytes() const { return _rowBytes; }

	int ringBytes() const { return _rowBytes * _tileHeight * _cacheRows; }

	/**
	 * The bytes that the buffer holds: the ring and the room that the copy
	 * loops need behind it.
	 */
	int bufferBytes() const { return (int)_buffer.size(); }

private:
	enum TileState {
		kTileAbsent = 0,
		kTileLoaded = 1
	};

	int wrappedTile(int row, int column) const;
	bool loadTile(int row, int column);
	void storeTile(const Graphics::ManagedSurface &picture, byte *destination) const;

	TileDecoder &_decoder;
	uint32 _trackId;
	LegacyLayout _layout;
	bool _redFirst;
	Graphics::PixelFormat _format;
	int _tileWidth;
	int _tileHeight;
	int _cacheRows;
	int _cacheColumns;
	int _panoramaRows;
	int _panoramaColumns;
	int _bytesPerPixel;
	int _rowBytes;
	int32 _sampleBase;
	Common::Array<byte> _buffer;
	Common::Array<int16> _cellTiles;     // The tile that each cell of the ring holds, -1 for none.
	Common::Array<int32> _tileStates;    // For each tile of the grid whether it is in memory.
};

} // End of namespace QuickTimeVr

#endif
