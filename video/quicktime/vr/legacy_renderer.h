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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_RENDERER_H
#define VIDEO_QUICKTIME_VR_LEGACY_RENDERER_H

#include "common/array.h"
#include "common/rect.h"

#include "video/quicktime/vr/legacy_blit.h"
#include "video/quicktime/vr/legacy_cache.h"

/**
 * @file
 * The panorama renderer of the first generation.
 *
 * The view of a cylindrical panorama is made in two passes. The first one
 * makes a picture of the size of the view from the stored image: every column
 * of the picture is a line of the stored image, picked by a map of 10-bit
 * positions along the pan and walked with a step that follows the perspective
 * of the column. When the view is tilted a second pass squeezes the rows of that
 * picture towards each other, a little more at the top or at the bottom, to
 * correct the perspective of the tilt.
 *
 * The renderer keeps the view in radians and works every table out in doubles,
 * as the original did. The pan is a position around the stored image, in
 * pixels, and the field of view is kept as half of what the host sets.
 */

namespace QuickTimeVr {

/** The bits that say which limit the view has reached. */
enum LegacyClamp {
	kClampPanHigh = 0x01,
	kClampPanLow = 0x02,
	kClampTiltHigh = 0x04,
	kClampTiltLow = 0x08,
	kClampFieldMin = 0x10,
	kClampFieldMax = 0x20
};

class LegacyPanoramaRenderer {
public:
	/**
	 * @param width         The size of the picture.
	 * @param height        The size of the picture.
	 * @param layout        The layout of the pixels of the tiles and of the picture.
	 * @param rowAlignment  The rows of the picture are padded to a multiple of this
	 *                      many bytes.
	 */
	LegacyPanoramaRenderer(int width, int height, LegacyLayout layout, int rowAlignment);

	/**
	 * Put the cache of the tiles to work. The scales of the panorama are worked
	 * out from its size; the view is kept inside the limits again.
	 */
	void setTileCache(LegacyTileCache *cache);

	/** Set the size of the picture; the tables are built again. */
	void setDimensions(int width, int height);

	/** The part of the window that the picture covers. */
	void setViewRect(const Common::Rect &rect) { _viewRect = rect; }

	/**
	 * Say what the stored image shows.
	 *
	 * @param panStart    The pan at the first row of the stored image.
	 * @param panEnd      The pan after its last row.
	 * @param upperTilt   The tilt of its first line, and
	 * @param lowerTilt   of its last one.
	 */
	void setGeometry(double panStart, double panEnd, double upperTilt, double lowerTilt, double aspect);

	/**
	 * Limit the view. The two tilts are given in either order; a pan range that
	 * ends before it starts goes once around.
	 */
	void setViewLimits(double minPan, double maxPan, double minTilt, double maxTilt);

	void setMinimumFieldOfView(double radians);
	void setMaximumFieldOfView(double radians);

	/**
	 * The field of view in radians, as the host sets it: twice what the
	 * renderer keeps.
	 */
	void applyFieldOfView(double radians);
	double fieldOfView() const { return _fieldOfView * 2.0; }

	void setCenterAngle(double angle);
	double centerAngle() const;
	void setTilt(double angle);
	double tilt() const { return _tilt; }

	/**
	 * The warp mode: 0 turns the view without correcting it, 1 and 2 correct
	 * the perspective (2 also of the tilt).
	 */
	void setWarpMode(int mode);
	int warpMode() const { return _warpMode; }

	void setQuality(uint32 quality) { _quality = quality; }
	uint32 quality() const { return _quality; }

	/** The limits that the view has reached, as LegacyClamp bits. */
	uint32 clampFlags() const { return _clampFlags; }

	/**
	 * Make ready for a picture: the defaults of an unset view and the tables
	 * are built again.
	 */
	void prepareForFrame();

	/**
	 * Make the picture of the view; the rows of the picture are those of
	 * frame().
	 */
	void renderFrame();

	/**
	 * @name The transition
	 *
	 * A view that moves from the angles it had before to the ones it has now, through the pictures
	 * in between.
	 */
	//@{
	/**
	 * How many pictures the transition takes: as many as the largest of the turns in tilt, in
	 * field of view and in pan needs at the speed that a step of the time gives, and at least one.
	 *
	 * @param step  What a unit of the turn is in radians of the view, from the time of the transition.
	 */
	int transitionFrameCount(double step) const;

	/** Get ready for a transition of a number of pictures; nothing is drawn yet. */
	void beginTransition(int frameCount);

	/**
	 * Draw the next picture of the transition.
	 *
	 * @return whether a picture follows
	 */
	bool stepTransition();

	bool transitionRunning() const { return _transitionLeft > 0; }
	//@}
	const byte *frame() const { return _presented ? &_presented->bytes[0] : nullptr; }
	int frameRowBytes() const { return _presented ? _presented->rowBytes : 0; }

	int width() const { return _width; }
	int height() const { return _height; }
	LegacyLayout layout() const { return _layout; }

	/**
	 * The position of a point of the picture in the stored image, in pixels.
	 */
	void viewPointToPanorama(const Common::Point &point, double &x, double &y);

	/** The limits of the view as the controls see them. */
	void effectiveLimits(double &minPan, double &maxPan, double &maxTilt, double &minTilt);
	double maximumFieldOfView();
	double minimumFieldOfView() const { return _minFieldOfView; }
	double upperTiltLimit() const;
	double lowerTiltLimit() const;
	double horizontalScale() const { return _horizontalScale; }
	double verticalScale() const { return _verticalScale; }
	double projectedHorizontalSpan() const { return _projectedHorizontalSpan; }
	bool panWraps() const { return _wraps; }

private:
	struct Frame {
		Common::Array<byte> bytes;
		int rowBytes;
		Frame() : rowBytes(0) {}
	};

	void recomputeProjection();
	void clampView();
	void normalizeCenter();
	double visibleVerticalSpan() const;
	double sourceXOfAngle(double angle) const;
	double angleOfSourceX(double sourceX) const;
	void buildColumnMaps();
	void buildRowMap();
	void visibleBounds(int32 bounds[4]);
	void ensureFrame(Frame &frame, bool &dirty);
	void renderColumns();
	void warpRows();
	int resolveSource(uint32 sourceSpan, int64 wrappedBase, int64 wrapBytes, int column, uint32 &position, int32 &step, int64 &source, byte *destination);

	LegacyLayout _layout;
	int _rowAlignment;
	int _bytesPerPixel;
	int _width;
	int _height;
	LegacyTileCache *_cache;
	Common::Rect _viewRect;

	uint32 _quality;
	int _warpMode;
	bool _wraps;
	uint32 _clampFlags;

	double _horizontalScale;
	double _verticalScale;
	double _aspect;
	double _maxVerticalHalfAngle;
	double _verticalCenter;
	double _sourcePanStart;
	double _sourcePanEnd;
	double _panoramaPixelHeight;

	double _fieldOfView;     // half of the field of view
	double _tilt;
	double _center;          // the pan, as a position around the stored image in pixels
	double _maxTilt;
	double _minTilt;
	double _minPan;
	double _maxPan;
	double _minFieldOfView;
	double _maxFieldOfView;
	double _previousFieldOfView;
	double _previousTilt;
	double _requestedTilt;
	double _previousCenter;
	int _transitionLeft;
	double _transitionFieldOfView;
	double _transitionFieldOfViewStep;
	double _transitionTilt;
	double _transitionTiltStep;
	double _transitionCenter;
	double _transitionCenterStep;
	double _projectedHorizontalSpan;
	double _projectedTop;
	double _projectedBottom;
	double _edgeAngle;
	double _warpScale;

	int32 _verticalStep;
	int32 _halfWidth;
	int32 _sourceVerticalExtent;
	int32 _verticalCenterOffset;
	int32 _centerOffset;

	bool _projectionDirty;
	bool _warpMapDirty;
	bool _primaryDirty;
	bool _secondaryDirty;

	Common::Array<int32> _rowMap;
	Common::Array<uint32> _columnMap;
	Common::Array<uint32> _warpMap;
	Frame _primary;
	Frame _secondary;
	Frame *_presented;
};

} // End of namespace QuickTimeVr

#endif
