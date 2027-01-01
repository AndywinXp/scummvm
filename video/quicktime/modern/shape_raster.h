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

#ifndef VIDEO_QUICKTIME_MODERN_SHAPE_RASTER_H
#define VIDEO_QUICKTIME_MODERN_SHAPE_RASTER_H

#include "common/array.h"
#include "common/rect.h"
#include "common/util.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * A line, or a curve with a control point, going down the picture, with what the scan needs to
 * follow it from row to row.
 */
struct PathEdge {
	PathEdge *next;
	int16 direction;      // 1 when the outline went down, -1 when it went up
	int16 shift;          // the shift of the differences of a curve
	int32 x0, y0, controlX, controlY, x2, y2;
	int32 slope;          // The change of x from a row to the next
	int32 scanX;          // x at the row that is being made
	int32 previousScanX;
	int32 secondDeltaX, secondDeltaY, doubleSecondX, doubleSecondY;
	int32 forwardX, forwardY, deltaX, deltaY;
	bool isLine;

	PathEdge() : next(nullptr), direction(0), shift(0), x0(0), y0(0), controlX(0), controlY(0), x2(0), y2(0), slope(0), scanX(0), previousScanX(0),
		secondDeltaX(0), secondDeltaY(0), doubleSecondX(0), doubleSecondY(0), forwardX(0), forwardY(0), deltaX(0), deltaY(0), isLine(false) {}
};

/**
 * A contour of a path: its points, each with the flag that says that it is off
 * the curve.
 */
struct PathContour {
	Common::Array<int32> x;
	Common::Array<int32> y;
	Common::Array<bool> off;
};

/**
 * A segment of a contour: a line from the first point to the second, or a curve
 * through a control point.
 */
struct PathSegment {
	bool curve;
	bool closing;   // the line that goes back to the start of the contour
	int32 p[6];     // x, y of the start, then of the end of a line or of the control point and the end of a curve
};

/**
 * Walks the segments of a closed contour, as the shape code does: a contour that starts off the
 * curve starts at its last point or, when that is off the curve too, at the middle of the two;
 * two points off the curve in a row have the point on the curve between them.
 */
class ContourWalker {
public:
	explicit ContourWalker(const PathContour &contour);

	/** The point where the contour starts. */
	const int32 *start() const { return _start; }

	/** Make the next segment; false after the last. */
	bool next(PathSegment &segment);

private:
	const PathContour &_contour;
	int32 _count;
	int32 _index;
	int32 _current[2];
	int32 _start[2];
	bool _closeIt;
	bool _closed;
};

/**
 * Read the contours of a path of 16.16 numbers: the number of contours, then for each contour
 * its number of points, one word of flags for every 32 points (the top bit is the first point;
 * a set bit marks a point off the curve) and the points as pairs of x and y.
 *
 * @return false when the path ends before the contours do
 */
bool readPathContours(const int32 *path, uint32 words, Common::Array<PathContour> &contours);

/**
 * What the scan converter gives for a row of a span of a shape: the first column and the one
 * past the last, and for a shape that fades at its border the pixels that fade in on the left
 * and out on the right, with the part of the pixel that they cover (16.16).
 */
struct SpanRow {
	int32 row;
	int32 start, end;
	int32 leftPixels, leftCoverage;
	int32 rightPixels, rightCoverage;
};

/**
 * The scan converter that fills the outline of a shape, with the rows of pixels that the
 * shape covers and, if asked, pixels at its border that fade in and out.
 *
 * What a pixel becomes is up to the class that draws: it sets or reads the pixels that the
 * filler asks for, and may change the colour that a pixel takes (shade). The clip rectangle is
 * the area that the fill may reach: the edges of the shape are cut to it before they are
 * filled, and no pixel above, below or to the left of it is asked for. A pixel that fades in at
 * the start of a span with no width can be the one just past its right end.
 */
class PathFiller {
public:
	PathFiller(QuickTime::Version version, const Common::Rect &clip) : _version(version), _clip(clip), _memory(nullptr), _haveBounds(false),
			_skipEvenRows(false), _skipOddRows(false) {
		_bounds[0] = _bounds[1] = _bounds[2] = _bounds[3] = 0;
	}
	virtual ~PathFiller() {}

	void setClip(const Common::Rect &clip) { _clip = clip; }

	/**
	 * Let a span run past the right of the clip: its pixels go on in the rows
	 * after (a fill of what an outline leaves out can start beyond the
	 * picture).
	 */
	void setPastRight(bool pastRight) { _pastRight = pastRight; }

	/**
	 * Leave out the rows of one parity: the fill of one field of an interlaced picture draws every
	 * other row. The parity is the one of the row in the picture that the filler writes.
	 */
	void setRowFilter(bool skipEvenRows, bool skipOddRows) {
		_skipEvenRows = skipEvenRows;
		_skipOddRows = skipOddRows;
	}

	/**
	 * Keep the column that each edge ended at in a memory that other fillers share. The edges of a
	 * fill are in the order that they are made in, and each starts with the column that the edge
	 * of the same place had at the end of the fill before; the soft edges at the first row of an
	 * edge depend on it.
	 */
	void setEdgeMemory(Common::Array<int32> *memory) { _memory = memory; }

	/**
	 * Fill a path.
	 *
	 * @param path       The words of the path.
	 * @param words      How many words it has.
	 * @param color      What the pixels of the shape take.
	 * @param antialias  Whether the pixels at the border fade.
	 * @param winding    Whether a pixel is inside when the outline turns around it at least once
	 *                   (else when the outline crosses a line from it an odd number of times).
	 */
	void fill(const int32 *path, uint32 words, uint32 color, bool antialias, bool winding);

protected:
	virtual uint32 read(int32 x, int32 y) const = 0;
	virtual void write(int32 x, int32 y, uint32 value) = 0;

	/**
	 * What a pixel becomes when a shape covers a part of it: the colour weighed by the coverage
	 * (a part of 0x10000) against the pixel that is there. The pixels are four bytes by default.
	 */
	virtual uint32 blend(uint32 destination, uint32 color, int32 alpha) const;

	/**
	 * Called when the soft pixels of a span of a row have been drawn, with the first and the last
	 * column that were touched. A filler that stores its pixels in pairs rewrites the pairs.
	 */
	virtual void spanDone(int32 row, int32 first, int32 last) {}

	/**
	 * Called before the pixels of a span of a row are made, with the first column that the span
	 * touches; a filler whose colours change along the row moves to that column.
	 */
	virtual void beginSpan(int32 row, int32 column) {}

	/**
	 * The colour that a pixel of a shape takes. The pixels of a span are asked in the order that
	 * they are drawn, the ones that fall outside the clip included.
	 *
	 * @param color        The colour of the fill.
	 * @param destination  The pixel that is there.
	 */
	virtual uint32 shade(uint32 color, uint32 destination) { return color; }

	/**
	 * Called with the row of a span before any pixel of it is made; a filler that draws the row
	 * itself (in pairs of 16 bit pixels, as the original does) draws it and says so.
	 *
	 * @return true when the row is drawn
	 */
	virtual bool paintSpan(const SpanRow &span, uint32 pattern, bool antialias) { return false; }

	struct ScanLimits {
		int32 left, right;      // the columns that the pixels that fade at the sides may reach
		int32 top;              // the first row of a shape that fills what the outline leaves out
		bool inverse;           // fill what the outline leaves out of the box of the shape instead of what it encloses
	};

	QuickTime::Version _version;
	Common::Rect _clip;
	Common::Array<PathEdge> _edges;
	Common::Array<int32> *_memory;
	bool _haveBounds;
	bool _pastRight;
	int32 _bounds[4];
	bool _skipEvenRows;
	bool _skipOddRows;

	// A pixel past the last one of the rectangle is drawn too: the pixel that fades in at the start of a span with no width (it is in the
	// next row when the rectangle is the whole picture)
	bool inside(int32 x, int32 y) const { return x >= _clip.left && (_pastRight || x <= _clip.right) && y >= _clip.top && y < _clip.bottom; }
	void store(int32 x, int32 y, uint32 value) {
		if (inside(x, y))
			write(x, y, value);
	}

	uint32 get(int32 x, int32 y) const { return read(x, y); }

	// The column of the pixels that an edge reaches in the row that is made, kept inside the clip
	int32 columnOf(const PathEdge *edge) const { return CLIP<int32>(edge->scanX >> 16, _clip.left, _pastRight ? 0x7FFF : _clip.right); }

	void clearEdges();
	bool addEdge(const int32 *points, bool isLine, int16 direction);
	void addLineEdge(int32 x0, int32 y0, int32 x1, int32 y1);
	void addCurveEdges(const int32 *points);

	/**
	 * The box of the edges: the columns that they reach, the first row and the
	 * one past the last (left, top, right, bottom).
	 */
	void edgeExtent(int32 box[4]) const;

	/**
	 * Sort the edges and join them in a list, giving each the column that the
	 * edge of its place ended at last time.
	 */
	PathEdge *prepareEdges();
	void finishEdges();
	void scan(PathEdge *head, uint32 pattern, bool antialias, bool winding, const ScanLimits &limits);

private:
	void addLine(int32 x0, int32 y0, int32 x1, int32 y1);
	void addCurve(const int32 *points);
	void grow(int32 x, int32 y);
	void growCurve(const int32 *curve);
	void addSegments(const PathContour &contour);
	static bool splitAtVerticalExtremum(int32 curve[6], int32 secondHalf[6]);
	void sortEdges(Common::Array<PathEdge *> &order);
	PathEdge *reinsert(PathEdge *edge, PathEdge **head);
	void blendRow(int32 y, int32 start, int32 end, uint32 pattern, bool antialias, int32 leftPixels, int32 leftCoverage, int32 rightPixels,
		int32 rightCoverage);
	void paint(int32 x, int32 y, uint32 pattern);
	void paintBlended(int32 x, int32 y, uint32 pattern, int32 coverage);
	void paintBand(int32 &row, int32 rows, int32 left, int32 right, uint32 pattern, bool antialias, int32 &leftPixels, int32 &rightPixels);
};

} // End of namespace QuickTimeModern

#endif
