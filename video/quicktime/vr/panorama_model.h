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

#ifndef VIDEO_QUICKTIME_VR_PANORAMA_MODEL_H
#define VIDEO_QUICKTIME_VR_PANORAMA_MODEL_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTimeVr {

/**
 * How the tiles of one image of a panorama are arranged, as the view needs
 * them to work out its scales.
 *
 * The names are those of the tile set of the original. In the layout that is
 * stored as it comes (rotated canvas) a tile column runs around the pan; in the
 * layout that is turned upright the two are exchanged, which is why a tile
 * width can be the height that the file gives.
 */
struct PanoramaTiles {
	int tileWidth;      // The width of one tile of the canvas, in pixels.
	int tileHeight;
	int tileRows;       // How many tiles the image has along the first axis.
	int tileColumns;
	int canvasRows;     // How many of them the canvas holds; the whole image holds all.
	int canvasColumns;
	bool rotated;       // The canvas is the image as it is stored: its rows run around the pan.

	PanoramaTiles() : tileWidth(0), tileHeight(0), tileRows(0), tileColumns(0), canvasRows(0), canvasColumns(0), rotated(true) {}
};

/**
 * The state of the view of one image of a cylindrical panorama: the pan and
 * tilt it looks at, the field of view, the limits that the node and the host
 * set, the scales between the angles and the pixels of the canvas, and the
 * constraints that keep the view inside them.
 *
 * It is the part of the view that does not touch pixels. The view of a node
 * has one for the scene and one for the hot spot picture, which follows the
 * first. The numbers are 32-bit floats that every step works out in doubles,
 * as the original did, and the release chooses which order and
 * rounding to follow.
 */
class PanoramaModel {
public:
	explicit PanoramaModel(QuickTime::Version version);

	/**
	 * The limits that the view keeps its pan angle inside, set to 0..2pi at
	 * first.
	 */
	int setPanLimits(float minimum, float maximum);
	void setTiltLimits(float minimum, float maximum);
	void setFieldOfViewLimits(float minimum, float maximum);
	void getPanLimits(float &minimum, float &maximum) const;
	void getTiltLimits(float &minimum, float &maximum) const;

	/**
	 * The limits of the field of view, cut to what the tilt limits leave.
	 */
	void getFieldOfViewLimits(float &minimum, float &maximum) const;

	/** Tell the view where the image lies; the scales are worked out again. */
	void setTiles(const PanoramaTiles &tiles);
	bool hasTiles() const { return _hasTiles; }

	/** The ranges that the image covers: the pan and the tilt of its edges. */
	void setPanRange(float minimum, float maximum);
	void setTiltRange(float minimum, float maximum);
	void getPanRange(float &minimum, float &maximum) const;
	void getTiltRange(float &minimum, float &maximum) const;

	/** The size of the picture; the view is constrained again. */
	void setViewSize(int width, int height);
	int width() const { return _width; }
	int height() const { return _height; }

	void setProjectionKind(int kind);
	int projectionKind() const { return _projectionKind; }
	void setZoom(float zoom);
	float zoom() const { return _zoom; }

	/** @name The view */
	//@{
	void setFieldOfView(float fieldOfView);
	void setTilt(float tilt);
	void setPan(float pan);

	float fieldOfView() const;
	float tilt() const { return _tilt; }
	float pan() const;
	float previousFieldOfView() const;
	float previousTilt() const { return _previousTiltA; }
	float previousPan() const;
	float horizontalFieldOfView() const;
	//@}

	/** The ConstraintBits of the limits that the view is at. */
	uint32 limitFlags() const { return _limitFlags; }

	/** @name The conversions of the view */
	//@{
	double panToPixel(float pan) const;
	double pixelToPan(float pixel) const;
	double tiltToY(float tilt) const;
	double yToTilt(float y) const;

	/**
	 * The pixel of the image under a point of the picture.
	 *
	 * @param x          The column of the point, from the left of the picture.
	 * @param panPixel   Receives the position around the pan, in pixels of the image.
	 * @param tiltPixel  Receives the position down the image.
	 */
	void projectPoint(int x, int y, float &panPixel, float &tiltPixel) const;

	/**
	 * As projectPoint(), for a point that is first brought inside the picture.
	 */
	void projectViewPoint(int x, int y, float &panPixel, float &tiltPixel) const;

	/**
	 * The point of the picture where a pan and tilt show: the inverse of the
	 * above.
	 */
	void anglesToPoint(float panPixel, float tiltY, float &x, float &y) const;
	//@}

	/**
	 * The pixels along the pan that the picture needs, as a range of the image.
	 */
	void visiblePanRange(int &first, int &last) const;

	/** @name What the warp reads */
	//@{
	const PanoramaTiles &tiles() const { return _tiles; }
	float projectionHeight() const { return _projectionHeight; }
	float halfTiltRange() const { return _halfTiltRange; }
	float tiltCenter() const { return _tiltCenter; }
	float panRangeMin() const { return _panRangeMin; }
	float panRangeMax() const { return _panRangeMax; }
	float tanHalfTiltRange() const { return _tanHalfTiltRange; }
	float tanTop() const { return _tanTop; }
	float tanBottom() const { return _tanBottom; }
	float maxTiltForFieldOfView() const { return _maxTiltForFieldOfView; }
	float verticalScale() const { return _verticalScale; }
	float horizontalScale() const { return _horizontalScale; }
	float verticalOffset() const { return _verticalOffset; }
	float focalLength() const { return _focalLength; }
	float halfFieldOfView() const { return _halfFieldOfView; }
	float sinTilt() const { return _sinTilt; }
	float cosTilt() const { return _cosTilt; }
	float halfHorizontalFieldOfView() const { return _halfHorizontalFieldOfView; }
	float visibleHalfWidth() const { return _visibleHalfWidth; }
	float panPixel() const { return _panPixel; }
	bool fullCircle() const { return _fullCircle; }
	//@}

private:
	QuickTime::Version _version;
	PanoramaTiles _tiles;
	bool _hasTiles;
	int _width;
	int _height;

	float _projectionHeight;
	float _zoom;
	float _halfTiltRange;
	float _tiltCenter;
	float _panRangeMin;
	float _panRangeMax;
	bool _clampPanFlag;
	bool _clampTiltFlag;
	float _tiltFloor;
	float _tiltCeiling;
	float _tiltCeilingSpan;
	float _tiltConstrainMin;
	float _tiltConstrainMax;
	float _halfFieldOfView;
	float _tilt;
	float _sinTilt;
	float _cosTilt;
	float _panPixel;
	float _tiltMax;
	float _tiltMin;
	float _panMin;
	float _panMax;
	bool _panWraps;
	float _fieldOfViewMin;
	float _fieldOfViewMax;
	float _verticalScale;
	float _horizontalScale;
	float _verticalOffset;
	float _focalLength;
	float _previousHalfFieldOfView;
	float _previousTiltA;
	float _previousTiltB;
	float _previousPanPixel;
	float _halfHorizontalFieldOfView;
	float _tanHalfTiltRange;
	float _tanTop;
	float _tanBottom;
	float _maxTiltForFieldOfView;
	mutable float _visibleHalfWidth; // Worked out again by every call that reads the visible range.
	bool _fullCircle;
	int _projectionKind;
	uint32 _limitFlags;

	bool inset() const { return _version >= QuickTime::kVersion4_12; }

	int rowsExtent() const;
	int columnsExtent() const;
	double tiltTop() const;
	double tiltBottom() const;
	double maxHalfFieldOfView() const;
	double halfAngleBetween(float first, float second) const;
	double tiltMargin(float pixels, float verticalScale, float angle) const;
	double tiltInset(float halfHeight, float focalLength, float angle) const;

	void updateScales();
	void updateTiltBounds();
	void updateVisibleWidth() const;
	void updateFocalLength();
	void constrainFieldOfView();
	void constrainFieldOfViewPlain();
	void constrainFieldOfViewInset();
	void constrainTilt();
	void constrainTiltPlain();
	void constrainTiltInset();
	void constrainPan();
	void constrainAll();
};

} // End of namespace QuickTimeVr

#endif
