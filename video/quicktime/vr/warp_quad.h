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

#ifndef VIDEO_QUICKTIME_VR_WARP_QUAD_H
#define VIDEO_QUICKTIME_VR_WARP_QUAD_H

#include "video/quicktime/vr/warp.h"
#include "video/quicktime/vr/warp_kernels.h"

namespace QuickTimeVr {

/**
 * The warp of the second generation of panoramas, for upright canvases.
 *
 * The columns after the last of the canvas must repeat its first four, and the
 * pixel after the last of a row and the row after the last must be readable: a
 * view inside the limits of its node reads no further. The warp never writes
 * past the area it is given.
 *
 * Of a 32-bit pixel the blend of the highest quality writes the three colours
 * and clears the byte of the alpha channel, as the original did: a caller that
 * needs an opaque picture sets the alpha afterwards.
 */
class QuadWarp : public WarpEngine {
public:
	explicit QuadWarp(QuickTime::Version version);

	QuickTime::PanoramaWarp kind() const override { return QuickTime::kWarpQuad; }
	bool render(const PanoWarpPacket &packet, Graphics::ManagedSurface &destination, const Common::Rect &area) override;

	/**
	 * How the canvas is sampled for a quality.
	 *
	 * @return kLevelNearest, kLevelAverage or kLevelBlend
	 */
	int levelOf(uint32 quality) const;

	/**
	 * How many spans so far were drawn from a piece of the fit that the set up of
	 * their picture had not worked out. That happens to a picture so small that
	 * its pixels are further apart than a piece is wide. The original read what
	 * its stack held for the piece; here such a piece is made of zeros.
	 */
	uint32 unfilledPiecesUsed() const { return _unfilledPiecesUsed; }

private:
	enum {
		kPieceCount = 18
	};

	/** A piece of the fit of the projection, scaled to the canvas. */
	struct Piece {
		float x0, x1, x2; // The polynomial of the position along the pan.
		float y0, y1, y2; // The polynomial of the position across the rows.
	};

	/** What the rows of a picture share. */
	struct Band {
		const byte *canvas;
		int32 canvasRowBytes;
		int32 canvasWidth;
		int32 stripWidth;     // The width that the pan is counted in turns of: the canvas, or the strip of it that was kept.
		int32 stripBase;      // The column of the canvas that the strip starts at when the pan is not wrapped.
		byte *destination;
		int32 destinationRowBytes;
		int32 width;
		int32 height;
		int level;
		PixelKind kind;
		const QuadKernels *kernels;

		float verticalScale;
		float horizontalScale;
		float verticalOffset;
		int32 panLimitPixels;
		int32 panWrapOffset;  // The part of the limit that is inside one width of the canvas.
		float panDistance;    // How far the view is from the end of the pan range, in radians.
		float negatedTilt;
		float focalLength;
	};

	/** What the perspective drawing carries from one row to the next. */
	struct Perspective {
		float leftEdge;            // The position of the left edge of the picture from its middle.
		float numerator;
		float numeratorStep;
		float denominator;
		float denominatorStep;
		float verticalOffsetFixed; // The vertical offset of the canvas in 14.18.
		int32 edgeX;               // Where the pan wraps in the row, in 14.18 pixels.
		int32 edgeDX;
		int firstPiece;            // The piece that the left edge of the steepest row is in.
		int endPiece;              // The first piece after the ones that the set up worked out.
		QuadRow row;
		Piece pieces[kPieceCount];
	};

	bool drawPerspective(const Band &band);
	bool setUpPerspectiveWithFloats(const Band &band, Perspective &state);
	bool setUpPerspectiveWithDoubles(const Band &band, Perspective &state);
	void fillPieces(const Band &band, Perspective &state, float rowFixedOffset);
	static void setColumnOffsets(const Band &band, int32 column, int32 *offsets);
	void advanceRowWithFloats(const Band &band, Perspective &state);
	void advanceRowWithDoubles(const Band &band, Perspective &state);

	bool drawLinear(const Band &band);

	int32 roundFixed(double value) const;

	QuickTime::Version _version;
	uint32 _unfilledPiecesUsed;
};

} // End of namespace QuickTimeVr

#endif
