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

#ifndef VIDEO_QUICKTIME_VR_WARP_COLUMN_H
#define VIDEO_QUICKTIME_VR_WARP_COLUMN_H

#include "common/array.h"

#include "video/quicktime/vr/warp.h"
#include "video/quicktime/vr/warp_kernels.h"

namespace QuickTimeVr {

/**
 * The warp of the first generation of panoramas, for the canvas as the file
 * stores it: a row of the canvas is a column of the panorama.
 *
 * Where the picture corrects the perspective of a tilted view, the columns are
 * drawn into an image of the size of the picture first, and a second pass reads
 * the rows of that image at the scale that the tilt gives each one.
 *
 * The rows of the canvas have to be at least canvasExtentX pixels long, and
 * the pixel after the last of a row, and the rows that follow the last one, must
 * be readable: a view inside the limits of its node reads no further.
 *
 * At the higher qualities a column that is half a pixel off is read from the
 * mean of two rows of the canvas, made in a buffer that the columns two apart
 * share. A blend may read one pixel past what was averaged; it then gets what
 * the earlier columns left there, or zero in the first ones of a picture.
 */
class ColumnWarp : public WarpEngine {
public:
	explicit ColumnWarp(QuickTime::Version version);

	QuickTime::PanoramaWarp kind() const override { return QuickTime::kWarpColumn; }
	bool render(const PanoWarpPacket &packet, Graphics::ManagedSurface &destination, const Common::Rect &area) override;

	/**
	 * The scale and the place along the pan of each column of a picture, as 16.16
	 * numbers.
	 *
	 * The right half of the table is the left half mirrored about its last
	 * column, so that the two middle columns of a picture of an even width are on
	 * the same place.
	 *
	 * @param scale     Receives the scale of every column, 65536 for none.
	 * @param position  Receives the distance of every column from the first.
	 */
	static void columnTables(const PanoWarpPacket &packet, int width, int height, Common::Array<int32> &scale, Common::Array<int32> &position);

	/**
	 * What the second pass needs for each row of the picture: where its row
	 * of the first image starts, in 16.16.
	 *
	 * @param table   Receives the start of the row of the image of every row.
	 * @return the scale of the rows
	 */
	static float rowTable(const PanoWarpPacket &packet, int width, int height, Common::Array<int32> &table);

private:
	/** What the two passes need of a picture. */
	struct Band {
		const PanoWarpPacket *packet;
		const ColumnKernels *kernels;
		int width;
		int height;
		int bytes;
		uint32 quality;

		// Where a column of the first pass starts along its row of the canvas: centre - scale *
		// centreOffset - tileStart
		int32 rowStep;          // How far a column advances for a row of the picture at the scale of one, in 16.16.
		int32 centre;           // The middle of the projection, in 16.16.
		int32 tileStart;        // Where the canvas starts in the projection, in 16.16.
		int32 centreOffset;     // How far the top of the view is from the middle of the projection, in rows of the canvas.
		int32 rowSpan;          // The bytes of the canvas that the pan wraps around.
		int64 firstRow;         // Where the left edge of the picture is in the canvas, in bytes.
		int32 canvasWidthFixed; // The length of a row of the canvas in 16.16.
	};

	/** The pixels that one column of the picture is read from. */
	struct ColumnSource {
		const byte *pixels;
		uint32 position; // The part of the position below a pixel, without the bias that the loop of the quality adds.
		int32 step;
	};

	bool drawColumns(const Band &band, byte *target, int32 targetRowBytes);
	void sourceOfColumn(const Band &band, int column, byte *scratch, ColumnSource &source) const;
	bool drawRows(const Band &band, const byte *image, int32 imageRowBytes, byte *destination, int32 destinationRowBytes);

	Common::Array<int32> _columnScale;
	Common::Array<int32> _columnPosition;
	Common::Array<int32> _rowTable;
	Common::Array<byte> _scratchA;
	Common::Array<byte> _scratchB;
	Common::Array<byte> _image;
};

} // End of namespace QuickTimeVr

#endif
