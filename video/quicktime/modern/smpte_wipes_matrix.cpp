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

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/smpte_wipes.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace SmpteWipes {

// The matrix wipes (301 to 353): the picture is cut into a grid of cells that fill in a pattern: snakes, spirals, rows and columns.
static bool clampHighThenLow(int32 *value, int32 low, int32 high) {
	bool clipped = false;

	if (*value > high) {
		clipped = true;
		*value = high;
	}

	if (*value < low) {
		clipped = true;
		*value = low;
	}

	return clipped;
}

static bool clampLowThenHigh(int32 *value, int32 low, int32 high) {
	bool clipped = false;

	if (*value < low) {
		clipped = true;
		*value = low;
	}

	if (*value > high) {
		clipped = true;
		*value = high;
	}

	return clipped;
}

int32 buildMatrixWipePath(Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	Fixed percent, int32 *path) {
	int16 pos = 0;
	int32 height = rectBottom - rectTop;
	int32 width = rectRight - rectLeft;
	int32 shorterSide;

	if (rectBottom - rectTop >= rectRight - rectLeft)
		shorterSide = rectRight - rectLeft;
	else
		shorterSide = rectBottom - rectTop;

	int32 cellSize = fixDiv(shorterSide, 0x80000);
	if (cellSize > 0x100000)
		cellSize = 0x100000;

	if (cellSize < 196608)
		cellSize = 196608;

	int32 columns = fixDiv(width, cellSize) >> 16;
	int32 rows = fixDiv(height, cellSize) >> 16;
	Fixed columnStep = fixDiv(width, columns << 16);
	Fixed rowStep = fixDiv(height, rows << 16);
	int32 wipedCells = (int16)((uint32)(fixMul((columns * rows) << 16, percent) + 0x8000) >> 16);

	switch (wipeID) {
	case 301: {
		int32 fullRows = wipedCells / columns;
		int32 rowCells = wipedCells % columns;

		path[0] = 1;
		path[1] = 4;
		path[2] = 0;
		pos = 3;

		if (*mode != 1) {
			path[1] += 2;
			pos = 7;
			path[3] = rectLeft;
			path[4] = rectTop;
			path[5] = rectRight;
			path[6] = rectTop;
		}

		Fixed rowTop = fixMul(fullRows << 16, rowStep);
		Fixed rowBottom = fixMul((fullRows + 1) << 16, rowStep);
		Fixed rowFill = fixMul(rowCells << 16, columnStep);
		fixMul((rowCells + 1) << 16, columnStep);
		int32 nextY;

		path[pos++] = rectRight;

		if ((fullRows & 1) != 0) {
			path[pos++] = rowTop + rectTop;
			path[pos++] = rectLeft + rowFill;
			path[pos++] = rowTop + rectTop;
			path[pos++] = rectLeft + rowFill;
			nextY = rowBottom + rectTop;
		} else {
			path[pos++] = rectTop + rowBottom;
			path[pos++] = rectRight - rowFill;
			path[pos++] = rectTop + rowBottom;
			path[pos++] = rectRight - rowFill;
			nextY = rowTop + rectTop;
		}

		path[pos++] = nextY;
		path[pos++] = rectLeft;
		path[pos++] = nextY;

		if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
			pos -= 2;
			--path[1];
		}

		break;
	}
	case 302: {
		int32 fullColumns = wipedCells / rows;
		int32 columnCells = wipedCells % rows;

		path[0] = 1;
		path[1] = 4;
		path[2] = 0;
		pos = 3;

		if (*mode != 1) {
			path[1] += 2;
			pos = 7;
			path[3] = rectLeft;
			path[4] = rectTop;
			path[5] = rectLeft;
			path[6] = rectBottom;
		}

		Fixed columnFill = fixMul(columnCells << 16, rowStep);
		fixMul((columnCells + 1) << 16, rowStep);
		Fixed columnLeft = fixMul(fullColumns << 16, columnStep);
		Fixed columnRight = fixMul((fullColumns + 1) << 16, columnStep);

		if ((fullColumns & 1) != 0) {
			path[pos++] = columnRight + rectLeft;
			path[pos++] = rectBottom;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnRight + rectLeft;
			path[pos++] = rectBottom - columnFill;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnLeft + rectLeft;
			path[pos++] = rectBottom - columnFill;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnLeft + rectLeft;
			path[pos++] = rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}
		} else {
			path[pos++] = columnLeft + rectLeft;
			path[pos++] = rectBottom;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnLeft + rectLeft;
			path[pos++] = rectTop + columnFill;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnRight + rectLeft;
			path[pos++] = rectTop + columnFill;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnRight + rectLeft;
			path[pos++] = rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}
		}

		break;
	}
	case 303:
	case 304:
	case 305:
	case 306: {
		Fixed stairColumns = fixMul(columns, 192512);
		Fixed stairRows = fixMul(rows, 192512);
		int32 stairCells = (int16)((uint32)(fixMul((stairColumns * stairRows) << 16, percent) + 0x8000) >> 16);
		int32 steps = (int64)sqrt((double)(2 * stairCells));

		if (steps * (steps + 1) / 2 > stairCells)
			--steps;

		int32 partialSteps = stairCells + steps * (-1 - steps) / 2;
		Fixed stairHeight = fixMul(steps << 16, rowStep);
		Fixed stairWidth = fixMul(steps << 16, columnStep);

		if ((steps & 1) == 0)
			stairWidth += columnStep;

		path[0] = 1;
		if (*mode == 1)
			path[1] = 1;
		else
			path[1] = 3;

		pos = 3;
		path[2] = 0;

		bool startsAtTop = wipeID == 303 || wipeID == 304;
		int32 cornerX = (wipeID == 303 || wipeID == 306) ? rectLeft : rectRight;
		int32 cornerY = startsAtTop ? rectTop : rectBottom;
		Fixed signedStairHeight = stairHeight;
		Fixed signedStairWidth = stairWidth;
		Fixed signedColumnStep = columnStep;
		Fixed signedRowStep = rowStep;

		if (wipeID == 305 || wipeID == 306)
			signedRowStep = -rowStep;

		if (wipeID == 304 || wipeID == 305) {
			signedStairWidth = -stairWidth;
			signedColumnStep = -columnStep;
		}

		int32 startY = cornerY + (startsAtTop ? signedStairHeight : -signedStairHeight);
		int32 clippedStartY = startY;
		clampHighThenLow(&clippedStartY, rectTop, rectBottom);

		if (*mode != 1) {
			path[3] = cornerX;
			path[4] = clippedStartY;
			path[5] = cornerX;
			pos = 7;
			path[6] = cornerY;
		}

		int32 firstX = signedStairWidth + cornerX;
		clampHighThenLow(&firstX, rectLeft, rectRight);
		path[pos++] = firstX;
		path[pos++] = cornerY;

		int32 stairY = 0;
		int32 stairX = signedStairWidth;

		for (int32 step = 0; steps > step; ++step) {
			stairY += signedRowStep;
			if ((steps & 1) != 0 && steps - partialSteps == step)
				stairY += signedRowStep;

			bool clipped = false;
			++path[1];
			int32 x = stairX + cornerX;
			if (clampHighThenLow(&x, rectLeft, rectRight))
				clipped = true;

			path[pos++] = x;
			int32 y = stairY + cornerY;
			if (clampHighThenLow(&y, rectTop, rectBottom))
				clipped = true;

			path[pos++] = y;

			if ((path[pos - 3] == path[pos - 1] && path[pos - 2] == path[pos - 4]) || (clipped && *mode == 1)) {
				int32 pointCount = path[1];
				if (pointCount == 2) {
					path[3] = path[5];
					path[4] = path[6];
				}

				if (pointCount > 1) {
					pos -= 2;
					path[1] = pointCount - 1;
				}
			}

			stairX -= signedColumnStep;
			if ((steps & 1) == 0 && partialSteps == step)
				stairX -= signedColumnStep;

			clipped = false;
			++path[1];
			x = stairX + cornerX;
			if (clampHighThenLow(&x, rectLeft, rectRight))
				clipped = true;

			path[pos++] = x;
			y = stairY + cornerY;
			if (clampHighThenLow(&y, rectTop, rectBottom))
				clipped = true;

			path[pos++] = y;

			if ((path[pos - 3] == path[pos - 1] && path[pos - 2] == path[pos - 4]) || (clipped && *mode == 1)) {
				int32 pointCount = path[1];
				if (pointCount == 2) {
					path[3] = path[5];
					path[4] = path[6];
				}

				if (pointCount > 1) {
					pos -= 2;
					path[1] = pointCount - 1;
				}
			}
		}

		if (*mode != 1) {
			path[pos++] = cornerX;
			path[pos++] = clippedStartY;
		}

		break;
	}
	case 310:
	case 311:
	case 312:
	case 313:
	case 314:
	case 315:
	case 316:
	case 317:
		if (*mode == 1)
			*path = 1;
		else
			*path = 2;

		pos = buildSpiralWipePath(version, path, 1, wipeID, mode, rectLeft, rectTop, rectRight, rectBottom, percent);
		break;
	case 320:
	case 321:
	case 322:
	case 323: {
		Fixed coveredCells = fixMul((columns * (rows + 1) / 2) << 16, percent);
		int32 completed = (int16)((uint32)(coveredCells + 0x8000) >> 16);
		int32 fullColumns = completed / rows;
		int32 columnCells = completed % rows;
		int16 leftFlag;
		int16 rightFlag;

		switch (wipeID) {
		case 320:
			leftFlag = 1;
			rightFlag = 1;
			break;
		case 321:
			leftFlag = 0;
			rightFlag = 0;
			break;
		case 322:
			rightFlag = 0;
			leftFlag = 1;
			break;
		default:
			rightFlag = 1;
			leftFlag = 0;
			break;
		}

		*path = 2;
		if (*mode == 1)
			path[1] = 4;
		else
			path[1] = 6;

		pos = 3;
		path[2] = 0;
		if (*mode != 1) {
			path[3] = rectLeft;
			path[4] = rectTop;
			path[5] = rectLeft;
			pos = 7;
			path[6] = rectBottom;
		}

		Fixed fillHeight = fixMul(columnCells << 16, rowStep);
		Fixed fillHeightNext = fixMul((columnCells + 1) << 16, rowStep);
		Fixed columnLeftOffset = fixMul(fullColumns << 16, columnStep);
		Fixed columnRightOffset = fixMul((fullColumns + 1) << 16, columnStep);

		if (*mode == 1) {
			int32 rightX = rectLeft + columnRightOffset;

			if (rectRight - columnRightOffset < rightX) {
				int32 leftX = rectLeft + columnLeftOffset;

				*path = 1;
				if (rectRight - columnLeftOffset > rectLeft + columnLeftOffset) {
					path[1] = 4;
					path[pos++] = rightX;

					switch (wipeID) {
					case 320:
						path[pos++] = rectTop;
						break;
					case 321:
						path[pos++] = rectBottom;
						break;
					case 322:
						path[pos++] = rectBottom - fillHeight;
						*mode = 2;

						if (rectBottom - fillHeightNext < rectTop + fillHeight)
							path[1] = 0;

						break;
					default:
						path[pos++] = rectTop + fillHeight;
						*mode = 2;

						if (rectBottom - fillHeightNext < rectTop + fillHeight)
							path[1] = 0;

						break;
					}

					path[pos++] = rightX;

					switch (wipeID) {
					case 320:
						path[pos++] = rectBottom - fillHeight;
						if (!fullColumns)
							path[1] = 0;

						if (rectTop >= rectBottom - fillHeight)
							path[1] = 0;

						break;
					case 321:
						path[pos++] = rectTop + fillHeight;
						if (rectBottom - fillHeight <= rectTop)
							path[1] = 0;

						break;
					default:
						path[pos++] = wipeID == 322 ? rectTop + fillHeight : rectBottom - fillHeight;
						break;
					}

					path[pos++] = leftX;
					path[pos] = path[pos - 2];
					++pos;
					path[pos++] = leftX;
					path[pos] = path[4];

					return (int16)(pos + 1);
				}

				path[1] = 0;
				return pos;
			}
		}

		int32 oddColumn = fullColumns & 1;

		if (leftFlag == oddColumn) {
			path[pos++] = columnRightOffset + rectLeft;
			path[pos++] = rectBottom;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnRightOffset + rectLeft;
			path[pos++] = rectBottom - fillHeight;
			path[pos++] = rectLeft + columnLeftOffset;
			path[pos++] = rectBottom - fillHeight;
			path[pos++] = rectLeft + columnLeftOffset;
			path[pos++] = rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 1], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}
		} else {
			path[pos++] = columnLeftOffset + rectLeft;
			path[pos++] = rectBottom;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = columnLeftOffset + rectLeft;
			path[pos++] = fillHeight + rectTop;
			path[pos++] = rectLeft + columnRightOffset;
			path[pos++] = fillHeight + rectTop;
			path[pos++] = rectLeft + columnRightOffset;
			path[pos++] = rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}
		}

		int16 secondPolygon = pos;

		if (*mode == 1)
			path[secondPolygon] = 4;
		else
			path[secondPolygon] = 6;

		pos = secondPolygon + 1;
		path[pos++] = 0;

		if (*mode != 1) {
			path[pos++] = rectRight;
			path[pos++] = rectBottom;
			path[pos++] = rectRight;
			path[pos++] = rectTop;
		}

		if (rightFlag == oddColumn) {
			path[pos++] = rectRight - columnLeftOffset;
			path[pos++] = rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}

			path[pos++] = rectRight - columnLeftOffset;
			path[pos++] = rectBottom - fillHeight;
			path[pos++] = rectRight - columnRightOffset;
			path[pos++] = rectBottom - fillHeight;
			path[pos++] = rectRight - columnRightOffset;
			path[pos++] = rectBottom;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}
		} else {
			path[pos++] = rectRight - columnRightOffset;
			path[pos++] = rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}

			path[pos++] = rectRight - columnRightOffset;
			path[pos++] = fillHeight + rectTop;
			path[pos++] = rectRight - columnLeftOffset;
			path[pos++] = fillHeight + rectTop;
			path[pos++] = rectRight - columnLeftOffset;
			path[pos++] = rectBottom;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}
		}

		break;
	}
	case 324:
	case 325:
	case 326:
	case 327: {
		int16 upperFlag;
		int16 lowerFlag;

		switch (wipeID) {
		case 324:
			upperFlag = 0;
			lowerFlag = 0;
			break;
		case 325:
			upperFlag = 1;
			lowerFlag = 1;
			break;
		case 326:
			upperFlag = 0;
			lowerFlag = 1;
			break;
		default:
			upperFlag = 1;
			lowerFlag = 0;
			break;
		}

		Fixed coveredCells = fixMul((columns * (rows + 1) / 2) << 16, percent);
		int32 fullRows = (int16)((uint32)(coveredCells + 0x8000) >> 16) / columns;
		int32 rowCells = (int16)((uint32)(coveredCells + 0x8000) >> 16) % columns;

		*path = 2;
		if (*mode == 1)
			path[1] = 4;
		else
			path[1] = 6;

		pos = 3;
		path[2] = 0;
		if (*mode != 1) {
			path[3] = rectLeft;
			path[4] = rectTop;
			path[5] = rectRight;
			pos = 7;
			path[6] = rectTop;
		}

		Fixed rowTopOffset = fixMul(fullRows << 16, rowStep);
		Fixed rowBottomOffset = fixMul((fullRows + 1) << 16, rowStep);
		Fixed fillWidth = fixMul(rowCells << 16, columnStep);
		Fixed fillWidthNext = fixMul((rowCells + 1) << 16, columnStep);

		if (*mode == 1) {
			int32 bottomY = rectTop + rowBottomOffset;

			if (rectBottom - rowBottomOffset < rectTop + rowBottomOffset) {
				if (version >= kVersion4_12) {
					int32 lowerY = rectBottom - rowTopOffset;
					int32 upperY = rowTopOffset + rectTop;

					*path = 1;
					if (upperY >= lowerY) {
						path[1] = 0;
						return pos;
					}

					path[1] = 4;
					switch (wipeID) {
					case 324:
						path[pos++] = rectRight;
						break;
					case 325:
						path[pos++] = rectLeft;
						break;
					case 326:
						path[pos++] = rectRight - fillWidth;
						*mode = 2;
						if (rectRight - fillWidthNext < fillWidth + rectLeft)
							path[1] = 0;

						break;
					default:
						path[pos++] = fillWidth + rectLeft;
						*mode = 2;
						if (rectRight - fillWidthNext < fillWidth + rectLeft)
							path[1] = 0;

						break;
					}

					path[pos++] = bottomY;

					switch (wipeID) {
					case 324:
						path[pos++] = fillWidth + rectLeft;
						if (rectRight - fillWidth <= rectLeft)
							path[1] = 0;

						break;
					case 325: {
						int32 edge = rectRight - fillWidth;

						path[pos++] = edge;
						if (!fullRows)
							path[1] = 0;

						if (edge <= rectLeft)
							path[1] = 0;

						break;
					}
					case 326:
						path[pos++] = fillWidth + rectLeft;
						break;
					default:
						path[pos++] = rectRight - fillWidth;
						break;
					}

					path[pos] = bottomY;
					path[pos + 1] = path[pos - 1];
					path[pos + 2] = upperY;
					path[pos + 3] = path[3];
					path[pos + 4] = upperY;

					return (int16)(pos + 5);
				}

				int32 upperY = rectTop + rowTopOffset;

				*path = 1;
				if (rectBottom - rowTopOffset > rectTop + rowTopOffset) {
					path[1] = 4;
					switch (wipeID) {
					case 324:
						path[pos++] = rectLeft;
						break;
					case 325:
						path[pos++] = rectRight;
						break;
					case 326:
						path[pos++] = rectRight - fillWidth;
						*mode = 2;

						if (rectRight - fillWidthNext < rectLeft + fillWidth)
							path[1] = 0;

						break;
					default:
						path[pos++] = fillWidth + rectLeft;
						*mode = 2;

						if (rectRight - fillWidthNext < fillWidth + rectLeft)
							path[1] = 0;

						break;
					}

					path[pos++] = bottomY;

					switch (wipeID) {
					case 324:
						path[pos++] = rectRight - fillWidth;
						if (!fullRows)
							path[1] = 0;

						if (rectLeft >= rectRight - fillWidth)
							path[1] = 0;

						break;
					case 325:
						path[pos++] = rectLeft + fillWidth;
						if (rectRight - fillWidth <= rectLeft)
							path[1] = 0;

						break;
					default:
						path[pos++] = wipeID == 326 ? rectLeft + fillWidth : rectRight - fillWidth;
						break;
					}

					path[pos] = bottomY;
					path[pos + 1] = upperY;
					path[pos + 3] = upperY;

					return (int16)(pos + 5);
				}

				path[1] = 0;
				return pos;
			}
		}

		int32 oddRow = fullRows & 1;

		path[pos] = rectRight;
		if (upperFlag == oddRow) {
			++pos;
			path[pos++] = rectTop + rowTopOffset;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = rectLeft + fillWidth;
			path[pos++] = rectTop + rowTopOffset;
			path[pos++] = rectLeft + fillWidth;
			path[pos++] = rowBottomOffset + rectTop;
			path[pos++] = rectLeft;
			path[pos++] = rowBottomOffset + rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}
		} else {
			++pos;
			path[pos++] = rectTop + rowBottomOffset;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}

			path[pos++] = rectRight - fillWidth;
			path[pos++] = rectTop + rowBottomOffset;
			path[pos++] = rectRight - fillWidth;
			path[pos++] = rowTopOffset + rectTop;
			path[pos++] = rectLeft;
			path[pos++] = rowTopOffset + rectTop;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[1];
			}
		}

		int16 secondPolygon = pos;

		if (*mode == 1)
			path[secondPolygon] = 4;
		else
			path[secondPolygon] = 6;

		pos = secondPolygon + 1;
		path[pos++] = 0;

		if (*mode != 1) {
			path[pos++] = rectRight;
			path[pos++] = rectBottom;
			path[pos++] = rectLeft;
			path[pos++] = rectBottom;
		}

		path[pos] = rectLeft;
		if (lowerFlag == oddRow) {
			++pos;
			path[pos++] = rectBottom - rowBottomOffset;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}

			path[pos++] = rectLeft + fillWidth;
			path[pos++] = rectBottom - rowBottomOffset;
			path[pos++] = rectLeft + fillWidth;
			path[pos++] = rectBottom - rowTopOffset;
			path[pos++] = rectRight;
			path[pos++] = rectBottom - rowTopOffset;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}
		} else {
			++pos;
			path[pos++] = rectBottom - rowTopOffset;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}

			path[pos++] = rectRight - fillWidth;
			path[pos++] = rectBottom - rowTopOffset;
			path[pos++] = rectRight - fillWidth;
			path[pos++] = rectBottom - rowBottomOffset;
			path[pos++] = rectRight;
			path[pos++] = rectBottom - rowBottomOffset;

			if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				pos -= 2;
				--path[secondPolygon];
			}
		}

		break;
	}
	case 328:
	case 329: {
		if (rows >= columns)
			columns = rows;
		else
			rows = columns;

		Fixed squareWidth = fixDiv(width, columns << 16);
		Fixed squareHeight = fixDiv(height, rows << 16);
		int32 coveredSquares = (fixMul(percent, (columns * rows / 2) << 16) + 0x8000) >> 16;

		if (!(uint16)coveredSquares)
			return 0;

		int32 coveredHalf = 2 * (int16)coveredSquares;
		int32 stripe = coveredHalf / rows;
		Fixed stripeHeight = fixMul((coveredHalf / rows + 1) << 16, squareHeight);
		Fixed stripeWidth = fixMul((coveredHalf / columns + 1) << 16, squareWidth);
		Fixed partHeight = fixMul((coveredHalf % rows + 1) << 16, squareHeight);
		Fixed partWidth = fixMul((coveredHalf % columns + 1) << 16, squareWidth);
		int32 doubleHeight = fixDiv(squareHeight, 0x20000);
		int32 doubleWidth = fixDiv(squareWidth, 0x20000);
		bool oddStripe = (stripe & 1) != 0;

		path[0] = 2;
		path[1] = 7;
		pos = 3;
		path[2] = 0;

		if (wipeID == 329) {
			if (oddStripe) {
				if (*mode == 1) {
					path[1] -= 2;
				} else {
					pos = 7;
					path[3] = rectLeft;
					path[4] = rectTop;
					path[5] = rectRight;
					path[6] = rectBottom;
				}

				int32 innerX = rectRight - partWidth - stripeWidth;

				path[pos++] = rectRight - stripeWidth;
				path[pos++] = rectBottom;
				path[pos++] = innerX;
				path[pos++] = rectBottom - partHeight;
				path[pos++] = doubleWidth + innerX;
				path[pos++] = rectBottom - partHeight - doubleHeight;
				path[pos++] = doubleWidth + rectLeft;
				path[pos++] = stripeHeight + rectTop - doubleHeight;
				path[pos++] = rectLeft;
				path[pos++] = stripeHeight + rectTop - 2 * doubleHeight;
			} else {
				if (*mode == 1) {
					--path[1];
				} else {
					pos = 5;
					path[3] = rectLeft;
					path[4] = rectTop;
				}

				path[pos++] = rectLeft;
				path[pos++] = rectTop + stripeHeight;
				path[pos++] = partWidth + rectLeft;
				path[pos++] = stripeHeight + rectTop + partHeight;
				path[pos++] = doubleWidth + partWidth + rectLeft;
				path[pos++] = stripeHeight + partHeight + rectTop - doubleHeight;
				path[pos++] = doubleWidth + rectRight - stripeWidth;
				path[pos++] = rectBottom - doubleHeight;
				path[pos++] = rectRight + 2 * doubleWidth - stripeWidth;
				path[pos++] = rectBottom;

				if (*mode != 1) {
					path[pos++] = rectRight;
					path[pos++] = rectBottom;
				} else {
					--path[1];
				}
			}
		} else if (!oddStripe) {
			if (*mode == 1) {
				--path[1];
			} else {
				pos = 5;
				path[3] = rectRight;
				path[4] = rectTop;
			}

			path[pos++] = rectRight;
			path[pos++] = rectTop + stripeHeight;
			path[pos++] = rectRight - partWidth;
			path[pos++] = stripeHeight + rectTop + partHeight;
			path[pos++] = rectRight - partWidth - doubleWidth;
			path[pos++] = stripeHeight + partHeight + rectTop - doubleHeight;
			path[pos++] = stripeWidth + rectLeft - doubleWidth;
			path[pos++] = rectBottom - doubleHeight;
			path[pos++] = stripeWidth + rectLeft - 2 * doubleWidth;
			path[pos++] = rectBottom;

			if (*mode != 1) {
				path[pos++] = rectLeft;
				path[pos++] = rectBottom;
			} else {
				--path[1];
			}
		} else {
			if (*mode == 1) {
				path[1] -= 2;
			} else {
				pos = 7;
				path[3] = rectRight;
				path[4] = rectTop;
				path[5] = rectLeft;
				path[6] = rectBottom;
			}

			path[pos++] = rectLeft + stripeWidth;
			path[pos++] = rectBottom;
			path[pos++] = stripeWidth + rectLeft + partWidth;
			path[pos++] = rectBottom - partHeight;
			path[pos++] = stripeWidth + partWidth + rectLeft - doubleWidth;
			path[pos++] = rectBottom - partHeight - doubleHeight;
			path[pos++] = rectRight - doubleWidth;
			path[pos++] = stripeHeight + rectTop - doubleHeight;
			path[pos++] = rectRight;
			path[pos++] = stripeHeight + rectTop - 2 * doubleHeight;
		}

		int16 secondPolygon = pos;

		path[pos++] = 7;
		path[pos++] = 0;

		if (wipeID == 328) {
			if (oddStripe) {
				if (*mode == 1) {
					path[secondPolygon] -= 2;
				} else {
					path[pos++] = rectLeft;
					path[pos++] = rectBottom;
					path[pos++] = rectRight;
					path[pos++] = rectTop;
				}

				int32 innerX = rectRight - partWidth - stripeWidth;

				path[pos++] = rectRight - stripeWidth;
				path[pos++] = rectTop;
				path[pos++] = innerX;
				path[pos++] = rectTop + partHeight;
				path[pos++] = doubleWidth + innerX;
				path[pos++] = doubleHeight + rectTop + partHeight;
				path[pos++] = doubleWidth + rectLeft;
				path[pos++] = doubleHeight + rectBottom - stripeHeight;
				path[pos++] = rectLeft;
				path[pos++] = rectBottom + 2 * doubleHeight - stripeHeight;
			} else {
				if (*mode == 1) {
					--path[secondPolygon];
				} else {
					path[pos++] = rectLeft;
					path[pos++] = rectBottom;
				}

				int32 innerY = rectBottom - partHeight - stripeHeight;

				path[pos++] = rectLeft;
				path[pos++] = rectBottom - stripeHeight;
				path[pos++] = rectLeft + partWidth;
				path[pos++] = innerY;
				path[pos++] = doubleWidth + rectLeft + partWidth;
				path[pos++] = doubleHeight + innerY;
				path[pos++] = doubleWidth + rectRight - stripeWidth;
				path[pos++] = doubleHeight + rectTop;
				path[pos++] = rectRight + 2 * doubleWidth - stripeWidth;
				path[pos++] = rectTop;

				if (*mode == 1) {
					--path[secondPolygon];
				} else {
					path[pos++] = rectRight;
					path[pos++] = rectTop;
				}
			}
		} else {
			if (oddStripe) {
				if (*mode == 1) {
					path[secondPolygon] -= 2;
				} else {
					path[pos++] = rectRight;
					path[pos++] = rectBottom;
					path[pos++] = rectLeft;
					path[pos++] = rectTop;
				}

				path[pos++] = rectLeft + stripeWidth;
				path[pos++] = rectTop;
				path[pos++] = stripeWidth + rectLeft + partWidth;
				path[pos++] = rectTop + partHeight;
				path[pos++] = stripeWidth + partWidth + rectLeft - doubleWidth;
				path[pos++] = doubleHeight + rectTop + partHeight;
				path[pos++] = rectRight - doubleWidth;
				path[pos++] = doubleHeight + rectBottom - stripeHeight;
				path[pos++] = rectRight;
				path[pos++] = rectBottom + 2 * doubleHeight - stripeHeight;
			} else {
				if (*mode == 1) {
					--path[secondPolygon];
				} else {
					path[pos++] = rectRight;
					path[pos++] = rectBottom;
				}

				int32 innerY = rectBottom - partHeight - stripeHeight;

				path[pos++] = rectRight;
				path[pos++] = rectBottom - stripeHeight;
				path[pos++] = rectRight - partWidth;
				path[pos++] = innerY;
				path[pos++] = rectRight - partWidth - doubleWidth;
				path[pos++] = doubleHeight + innerY;
				path[pos++] = stripeWidth + rectLeft - doubleWidth;
				path[pos++] = doubleHeight + rectTop;
				path[pos++] = stripeWidth + rectLeft - 2 * doubleWidth;
				path[pos++] = rectTop;

				if (*mode == 1) {
					--path[secondPolygon];
				} else {
					path[pos++] = rectLeft;
					path[pos++] = rectTop;
				}
			}
		}

		break;
	}
	case 340:
	case 341: {
		if (*mode == 1)
			*path = 2;
		else
			*path = 4;

		int32 middleX = fixDiv(width, 0x20000) + rectLeft;
		int16 next;

		if (wipeID == 340) {
			next = buildSpiralWipePath(version, path, 1, 314, mode, rectLeft, rectTop, middleX, rectBottom, percent);
			pos = buildSpiralWipePath(version, path, next, 311, mode, middleX, rectTop, rectRight, rectBottom, percent);
		} else {
			next = buildSpiralWipePath(version, path, 1, 313, mode, rectLeft, rectTop, middleX, rectBottom, percent);
			pos = buildSpiralWipePath(version, path, next, 316, mode, middleX, rectTop, rectRight, rectBottom, percent);
		}

		break;
	}
	case 342:
	case 343: {
		if (*mode == 1)
			*path = 2;
		else
			*path = 4;

		int32 middleY = fixDiv(height, 0x20000) + rectTop;
		int16 next;

		if (wipeID == 342) {
			next = buildSpiralWipePath(version, path, 1, 310, mode, rectLeft, rectTop, rectRight, middleY, percent);
			pos = buildSpiralWipePath(version, path, next, 317, mode, rectLeft, middleY, rectRight, rectBottom, percent);
		} else {
			next = buildSpiralWipePath(version, path, 1, 315, mode, rectLeft, rectTop, rectRight, middleY, percent);
			pos = buildSpiralWipePath(version, path, next, 312, mode, rectLeft, middleY, rectRight, rectBottom, percent);
		}

		break;
	}
	case 344:
	case 345: {
		if (*mode == 1)
			*path = 4;
		else
			*path = 8;

		int32 middleX = fixDiv(width, 0x20000) + rectLeft;
		int32 middleY = rectTop + fixDiv(rectBottom - rectTop, 0x20000);
		int16 next;

		if (wipeID == 344) {
			next = buildSpiralWipePath(version, path, 1, 314, mode, rectLeft, rectTop, middleX, middleY, percent);
			next = buildSpiralWipePath(version, path, next, 313, mode, rectLeft, middleY, middleX, rectBottom, percent);
			next = buildSpiralWipePath(version, path, next, 311, mode, middleX, rectTop, rectRight, middleY, percent);
			pos = buildSpiralWipePath(version, path, next, 316, mode, middleX, middleY, rectRight, rectBottom, percent);
		} else {
			next = buildSpiralWipePath(version, path, 1, 310, mode, rectLeft, rectTop, middleX, middleY, percent);
			next = buildSpiralWipePath(version, path, next, 317, mode, rectLeft, middleY, middleX, rectBottom, percent);
			next = buildSpiralWipePath(version, path, next, 315, mode, middleX, rectTop, rectRight, middleY, percent);
			pos = buildSpiralWipePath(version, path, next, 312, mode, middleX, middleY, rectRight, rectBottom, percent);
		}

		break;
	}
	case 350:
	case 351: {
		bool clipped = false;
		Fixed travelled = fixMul((rows + 2 * columns) << 16, percent);
		Fixed xOffset = 0;
		Fixed remaining = fixMul((int16)((uint32)(travelled + 0x8000) >> 16) << 16, rowStep);
		Fixed xStep = columnStep;
		int32 startX;

		if (wipeID == 351) {
			startX = rectRight;
			xStep = -columnStep;
		} else {
			startX = rectLeft;
		}

		*path = 1;
		pos = 5;
		path[1] = 0;
		path[2] = 0;
		path[3] = startX;
		path[4] = rectTop;
		++path[1];

		if (*mode == 1 && isRectCorner(path + 3, rectLeft, rectTop, rectRight, rectBottom)) {
			pos = 3;
			--path[1];
		}

		path[pos++] = startX;
		path[pos++] = rectBottom;
		++path[1];

		if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
			pos -= 2;
			--path[1];
		}

		do {
			if (clipped && *mode == 1)
				break;

			if (remaining <= height) {
				++path[1];
				int32 x = xOffset + startX;
				if (clampLowThenHigh(&x, rectLeft, rectRight))
					clipped = true;

				path[pos++] = x;
				path[pos++] = rectTop + remaining;
				xOffset += xStep;

				if (*mode == 1 && path[1] > 1) {
					if (isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						if (isOnRectEdgeLine(&path[pos - 4], rectLeft, rectTop, rectRight, rectBottom)) {
							if (path[pos - 1] == rectBottom) {
								path[pos - 4] = path[pos - 2];
								path[pos - 3] = path[pos - 1];
							}

							pos -= 2;
							--path[1];
						}
					}
				}

				++path[1];
				x = xOffset + startX;
				if (clampLowThenHigh(&x, rectLeft, rectRight))
					clipped = true;

				path[pos++] = x;
				path[pos++] = rectTop + remaining;

				if (*mode == 1 && path[1] > 1) {
					if (isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						if (isOnRectEdgeLine(&path[pos - 4], rectLeft, rectTop, rectRight, rectBottom)) {
							if (path[pos - 1] == rectBottom) {
								path[pos - 4] = path[pos - 2];
								path[pos - 3] = path[pos - 1];
							}

							pos -= 2;
							--path[1];
						}
					}
				}

				remaining -= fixMul(rowStep, 0x20000);
			} else {
				xOffset += xStep;
				remaining -= fixMul(rowStep, 0x20000);
				++path[1];
				int32 x = xOffset + startX;
				if (clampLowThenHigh(&x, rectLeft, rectRight))
					clipped = true;

				path[pos++] = x;
				path[pos++] = rectBottom;

				if (*mode == 1 && path[1] > 1) {
					if (isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						if (isOnRectEdgeLine(&path[pos - 4], rectLeft, rectTop, rectRight, rectBottom)) {
							path[pos - 4] = path[pos - 2];
							path[pos - 3] = path[pos - 1];
							pos -= 2;
							--path[1];
						}
					}
				}
			}
		} while (remaining > 0);

		int32 lastX = xOffset + startX;
		clampLowThenHigh(&lastX, rectLeft, rectRight);
		path[pos++] = lastX;
		path[pos++] = rectTop;
		++path[1];

		if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
			pos -= 2;
			--path[1];
		}

		break;
	}
	case 352:
	case 353: {
		bool clipped = false;
		Fixed xStep = columnStep;
		Fixed yStep = rowStep;
		Fixed travelled;
		Fixed yOffset;
		Fixed remaining;

		if (version >= kVersion4_12) {
			if (wipeID == 352) {
				xStep += 0x8000;
				yStep += 0x8000;
			}

			travelled = fixMul((columns + 2 * rows) << 16, percent);
			yOffset = 0;
			remaining = fixMul(travelled, xStep);
		} else {
			travelled = fixMul((columns + 2 * rows) << 16, percent);
			yOffset = 0;
			remaining = fixMul((int16)((uint32)(travelled + 0x8000) >> 16) << 16, xStep);
		}

		int32 startX;
		int32 endX;
		int32 direction;

		if (wipeID == 353) {
			startX = rectRight;
			endX = rectLeft;
			direction = -65536;
		} else {
			startX = rectLeft;
			endX = rectRight;
			direction = 0x10000;
		}

		*path = 1;
		pos = 5;
		path[1] = 0;
		path[2] = 0;
		path[3] = startX;
		path[4] = rectTop;
		++path[1];

		if (*mode == 1 && isRectCorner(path + 3, rectLeft, rectTop, rectRight, rectBottom)) {
			pos = 3;
			--path[1];
		}

		path[pos++] = endX;
		path[pos++] = rectTop;
		++path[1];

		if (*mode == 1 && isRectCorner(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
			pos -= 2;
			--path[1];
		}

		while (true) {
			if (clipped && *mode == 1)
				break;

			if (width >= remaining) {
				++path[1];
				int32 x = fixMul(direction, remaining) + startX;
				if (clampLowThenHigh(&x, rectLeft, rectRight))
					clipped = true;

				path[pos++] = x;
				int32 y = rectTop + yOffset;
				if (y < rectTop) {
					clipped = true;
					y = rectTop;
				}

				if (y >= rectBottom) {
					clipped = true;
					y = rectBottom;
				}

				path[pos++] = y;
				remaining -= fixMul(xStep, 0x20000);

				if (*mode == 1 && path[1] > 1) {
					if (isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						if (isOnRectEdgeLine(&path[pos - 4], rectLeft, rectTop, rectRight, rectBottom)) {
							if (clipped) {
								path[pos - 4] = path[pos - 2];
								path[pos - 3] = path[pos - 1];
							}

							pos -= 2;
							--path[1];
						}
					}
				}

				++path[1];
				x = fixMul(direction, remaining) + startX;
				path[pos++] = x;
				y = rectTop + yOffset;
				if (y < rectTop)
					y = rectTop;

				if (y >= rectBottom) {
					clipped = true;
					y = rectBottom;
				}

				path[pos++] = y;
				yOffset += yStep;

				if (*mode == 1 && path[1] > 1) {
					if (isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						if (isOnRectEdgeLine(&path[pos - 4], rectLeft, rectTop, rectRight, rectBottom)) {
							if (!clipped) {
								path[pos - 4] = path[pos - 2];
								path[pos - 3] = path[pos - 1];
							}

							pos -= 2;
							--path[1];
						}
					}
				}
			} else {
				yOffset += yStep;
				remaining -= fixMul(xStep, 0x20000);
				++path[1];
				path[pos++] = endX;
				int32 y = yOffset + rectTop;
				if (y <= rectTop)
					y = rectTop;

				if (y > rectBottom)
					y = rectBottom;

				path[pos++] = y;

				if (*mode == 1 && path[1] > 1) {
					if (isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						if (isOnRectEdgeLine(&path[pos - 4], rectLeft, rectTop, rectRight, rectBottom)) {
							if (!clipped) {
								path[pos - 4] = path[pos - 2];
								path[pos - 3] = path[pos - 1];
							}

							pos -= 2;
							--path[1];
						}
					}
				}
			}

			if (remaining <= 0)
				break;
		}

		int32 lastX = fixMul(direction, remaining) + startX;
		clampLowThenHigh(&lastX, rectLeft, rectRight);
		path[pos++] = lastX;
		path[pos++] = rectTop;
		++path[1];

		if (version >= kVersion4_12) {
			if (*mode == 1 && path[1] > 1) {
				do {
					if (!isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom))
						break;

					if (!isOnRectEdgeLine(&path[pos - 4], rectLeft, rectTop, rectRight, rectBottom))
						break;

					pos -= 2;
					--path[1];
				} while (path[1] > 1);
			}
		} else if (*mode == 1 && isOnRectEdgeLine(&path[pos - 2], rectLeft, rectTop, rectRight, rectBottom)) {
			pos -= 2;
			--path[1];
		}

		break;
	}
	default:
		break;
	}

	int32 pointCount = path[1];

	if (pointCount > 32) {
		int32 blocks = (pointCount + 31) / 32;
		int32 zeroWords = blocks - 1;

		if (blocks == 1)
			zeroWords = 1;

		blockMove(path + 3, &path[zeroWords + 3], 8 * pointCount);
		for (int16 i = 0; i < zeroWords; ++i)
			path[i + 3] = 0;
	}

	return pos;
}

} // End of namespace SmpteWipes

} // End of namespace QuickTimeModern
