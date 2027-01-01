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

#ifndef VIDEO_QUICKTIME_MODERN_SHAPE_FILL_H
#define VIDEO_QUICKTIME_MODERN_SHAPE_FILL_H

#include "video/quicktime/modern/shape_raster.h"

namespace QuickTimeModern {

/** The kinds of fill of a shape. */
enum ShapeFillKind {
	kShapeOpenOutline = 0,     // the line that the pen draws along the contours
	kShapeOpenOutlineAgain = 1,
	kShapeClosedOutline = 2,   // the line of the pen, the contours closed
	kShapeEvenOdd = 3,
	kShapeWinding = 4,
	kShapeInverseEvenOdd = 5,  // what the shape leaves out of its box
	kShapeInverseWinding = 6
};

/** What is asked of the shape code for one path. */
struct ShapeFill {
	const int32 *path;              // the words of the path, 16.16 numbers (see PathFiller)
	uint32 words;
	int32 kind;                     // ShapeFillKind
	const QuickTime::Matrix *matrix; // from the space of the path to the pixels; 0 for none
	const int32 *clip;              // left, top, right and bottom of the area that may be drawn, 16.16; 0 for the rectangle of the picture
	Common::Rect picture;           // the rectangle of the picture, when there is no clip
	uint32 color;
	bool antialias;
	int32 penSize;                  // the width of the pen, 16.16
	int32 miterLimit;               // how many widths of the pen a mitred corner may reach
	int32 join;                     // bit 0: round corners
	bool hasGradient;
	int32 gradientType;             // 0 linear, 1 radial, any other number a ramp that is never set up
	int32 gradientValue;            // the angle of a linear gradient, the radius of a radial one
	int32 centerX, centerY;         // the centre of a radial gradient, 16.16 in the space of the path

	ShapeFill() : path(nullptr), words(0), kind(kShapeEvenOdd), matrix(nullptr), clip(nullptr), color(0), antialias(false), penSize(0x10000),
		miterLimit(0x10000), join(0), hasGradient(false), gradientType(0), gradientValue(0), centerX(0), centerY(0) {}
};

/** Where a gradient lies in the picture, as the fill finds it for a shape. */
struct GradientPlace {
	int32 bounds[4];                // the box that the gradient spreads over: left, top, right, bottom
	int32 centerX, centerY;         // the centre of a radial gradient, in pixels
	int32 radius;                   // the radius of a radial gradient, 16.16 in pixels; else the angle
};

/**
 * The shape code: a path of 16.16 numbers is drawn into a picture through a matrix and a clip
 * rectangle. A kind of fill below 3 draws the outline with a pen instead of the shape.
 *
 * The shape is cut to the clip rectangle as the original does it. What the shape code makes of
 * a pixel is left to the class that draws (see PathFiller).
 */
class ShapeFiller : public PathFiller {
public:
	ShapeFiller(QuickTime::Version version, const Common::Rect &clip) : PathFiller(version, clip) {}

	void fillShape(const ShapeFill &shape);

protected:
	/** Called before the rows of a shape with a gradient are made. */
	virtual void startShape(const GradientPlace &place) {}

private:
	// How the points of the path become the points of the edges
	struct Build {
		const QuickTime::Matrix *matrix;
		int matrixType;
		bool transforms;         // the matrix does more than move the points
		bool transformsPoints;   // the points are moved by the matrix before they are cut
		bool clipsCurves;        // the shape reaches out of the clip rectangle
		bool needsClipping;
		int32 detail;
		int32 offsetX, offsetY;
		int32 scaleX, scaleY;
		int32 clip[4];           // the rectangle that the points of the path are cut to
		int32 pathBounds[4];     // the rectangle that the points on the picture are cut to
	};

	static bool mayIntersect(const PathContour &contour, const int32 clip[4]);
	static void pathBox(const Common::Array<PathContour> &contours, int32 bounds[4]);
	static void movePoints(const QuickTime::Matrix &matrix, int type, int32 *points, int count);
	static void moveRect(const QuickTime::Matrix &matrix, int32 rect[4]);
	void addRectangleEdges(const Build &build);
	void addLineSegment(const int32 *line, const Build &build);
	void addCurveSegment(const int32 *curve, const Build &build);
	void addLinePiece(const int32 *line, const Build &build);
	void addCurvePiece(const int32 *curve, const Build &build);
	void addPieces(const int32 *points, int count, int32 mask);
};

} // End of namespace QuickTimeModern

#endif
