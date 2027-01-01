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

#ifndef VIDEO_QUICKTIME_VR_WARP_H
#define VIDEO_QUICKTIME_VR_WARP_H

#include "common/rect.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/vr/tiles.h"

namespace QuickTimeVr {

/**
 * Everything a warp of a cylindrical panorama reads: the canvas, the geometry
 * of the node and the view. It is the packet that the view of the original hands
 * to its codec, with the pixel format named by a layout. A warp reads the
 * fields it needs; the comments say which engine does.
 */
struct PanoWarpPacket {
	/** @name The canvas */
	//@{
	const byte *canvas;           // The first pixel of the canvas.
	int32 canvasRowBytes;
	PixelKind canvasKind;
	int32 canvasExtentX;          // The size of the canvas in pixels, without what was added at its edges.
	int32 canvasExtentY;
	int32 tileOffsetX;            // The column and the row of the first tile of the canvas, in pixels (column pass only).
	int32 tileOffsetY;
	int32 imageWidth;             // The size of the whole stored image (column pass only).
	int32 imageHeight;
	//@}

	/** @name The quality and the correction */
	//@{
	uint32 imagingQuality;        // 0x100 and 0x300 are the usual values for a view in motion and at rest.
	int32 projectionKind;         // A ImagingCorrection: 0 none, 1 partial, 2 full.
	bool fullCircle;              // The node covers 360 degrees of pan.
	//@}

	/** @name The node */
	//@{
	float panPixelsPerTwoPi;      // The horizontal scale times two pi (column pass only).
	float projectionHeight;
	float zoom;
	float halfTiltRange;
	float tiltCenter;
	float panRangeMin;
	float panRangeMax;
	float tanHalfTiltRange;
	float maxTiltForFieldOfView;  // Column pass only.
	float verticalScale;          // Pixels of the canvas for a unit of the tangent of the tilt.
	float horizontalScale;        // Pixels of the canvas for a radian of pan.
	float verticalOffset;
	int32 panLimitPixels;         // The distance in pixels from the first column of the canvas to the end of the pan range.

	/**
	 * The width in pixels of the strip of tiles that the original kept in memory when its canvas
	 * could not hold the whole image, which the pan of the quad warp is counted in turns of. It is
	 * 0 for a canvas that holds the whole image, and for the canvas of the column warp.
	 */
	int32 stripExtentX;
	//@}

	/** @name The view */
	//@{
	float pan;
	float tilt;
	float halfFieldOfView;
	float focalLength;
	float halfHorizontalFieldOfView;
	float tanTop;
	float tanBottom;
	float visibleHalfWidth;       // Column pass only.
	float panPixel;               // Column pass only.
	//@}

	PanoWarpPacket() : canvas(nullptr), canvasRowBytes(0), canvasKind(kPixelNone), canvasExtentX(0), canvasExtentY(0), tileOffsetX(0), tileOffsetY(0),
		imageWidth(0), imageHeight(0), imagingQuality(0), projectionKind(0), fullCircle(false), panPixelsPerTwoPi(0.0f), projectionHeight(0.0f),
		zoom(1.0f), halfTiltRange(0.0f), tiltCenter(0.0f), panRangeMin(0.0f), panRangeMax(0.0f), tanHalfTiltRange(0.0f), maxTiltForFieldOfView(0.0f),
		verticalScale(0.0f), horizontalScale(0.0f), verticalOffset(0.0f), panLimitPixels(0), stripExtentX(0), pan(0.0f), tilt(0.0f), halfFieldOfView(0.0f),
		focalLength(0.0f), halfHorizontalFieldOfView(0.0f), tanTop(0.0f), tanBottom(0.0f), visibleHalfWidth(0.0f), panPixel(0.0f) {}
};

/**
 * A warp of cylindrical panoramas: from the canvas and a view to the pixels of
 * the picture. The releases have different ones (see QuickTime::PanoramaWarp)
 * and they do not give the same pixels, so every engine is a class of its own;
 * the one of a release is chosen once.
 */
class WarpEngine {
public:
	virtual ~WarpEngine() {}

	virtual QuickTime::PanoramaWarp kind() const = 0;

	/**
	 * Draw the view of a packet.
	 *
	 * @param destination  The surface to draw into. Its layout is the one of the
	 *                     canvas, except for an indexed canvas, which is drawn
	 *                     into an indexed surface.
	 * @param area         The rectangle of the destination to fill, which is the
	 *                     size of the view.
	 * @return false when the layout of the canvas or of the destination is not
	 *         one that the engine draws, or the area is empty
	 */
	virtual bool render(const PanoWarpPacket &packet, Graphics::ManagedSurface &destination, const Common::Rect &area) = 0;
};

/**
 * Make the warp of a release.
 *
 * @return the engine, 0 for kWarpNone and for kWarpLegacy: the player of the
 *         first generation draws with an engine of its own
 */
WarpEngine *createWarpEngine(QuickTime::PanoramaWarp kind, QuickTime::Version version);

} // End of namespace QuickTimeVr

#endif
