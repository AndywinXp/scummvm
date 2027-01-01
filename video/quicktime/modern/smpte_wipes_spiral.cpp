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

// The spiral shapes that the matrix wipes draw: a path that winds in from the border of the rectangle.
int32 buildSpiralWipePath(Version version, int32 *path, int16 index, int32 wipeID, int32 *mode, int32 rectLeft, int32 rectTop, int32 rectRight,
	int32 rectBottom, Fixed percent) {
	static const int16 kSideOrder[8][4] = {{1, 2, 3, 0}, {2, 3, 0, 1}, {3, 0, 1, 2}, {0, 1, 2, 3}, {0, 3, 2, 1}, {1, 0, 3, 2}, {2, 1, 0, 3}, {3, 2, 1, 0}};
	static const char kFirstStripIsColumns[8] = {1, 0, 1, 0, 0, 1, 0, 1};

	int16 sideOrder[4];
	int16 sideCount[4];
	int16 longSide;
	int16 shortSide;
	int16 partialSide = -1;
	int16 cursor;
	int16 lastPoint;
	int16 movedPoints;
	int32 remaining;
	int32 columns;
	int32 rows;
	int32 cellWidth;
	int32 cellHeight;
	int32 contourStart;
	int32 savedStripCount;
	int32 *pointCount;
	char endsOnRectEdge = 0;
	char directContour = 1;

	sideCount[0] = 0;
	sideCount[1] = 0;
	sideCount[2] = 0;
	sideCount[3] = 0;

	if (*mode == 1)
		*mode = 2;

	int32 height = rectBottom - rectTop;
	int32 width = rectRight - rectLeft;
	int32 cellScale;

	if (rectBottom - rectTop >= rectRight - rectLeft)
		cellScale = fixDiv(rectRight - rectLeft, 0x80000);
	else
		cellScale = fixDiv(rectBottom - rectTop, 0x80000);

	int32 clampedScale = cellScale;
	if (cellScale > 0x100000)
		clampedScale = 0x100000;

	if (clampedScale < 196608)
		clampedScale = 196608;

	columns = fixDiv(width, clampedScale) >> 16;
	rows = fixDiv(height, clampedScale) >> 16;
	cellWidth = fixDiv(width, columns << 16);
	cellHeight = fixDiv(height, rows << 16);
	remaining = (int16)((uint32)(fixMul((columns * rows) << 16, percent) + 0x8000) >> 16);

	if (wipeID >= 310 && wipeID <= 317) {
		int32 wipeIndex = wipeID - 310;

		for (int16 lapStrip = 0; lapStrip < 4; ++lapStrip)
			sideOrder[lapStrip] = kSideOrder[wipeIndex][lapStrip];

		if (kFirstStripIsColumns[wipeIndex]) {
			longSide = (int16)columns;
			shortSide = (int16)(rows - 2);
		} else {
			longSide = (int16)rows;
			shortSide = (int16)(columns - 2);
		}

		if (wipeID >= 314)
			directContour = 0;
	} else {
		sideOrder[0] = 0;
		sideOrder[1] = 0;
		sideOrder[2] = 0;
		sideOrder[3] = 0;
		longSide = sideCount[0];
		shortSide = sideCount[0];
	}

	for (; longSide < remaining; shortSide -= 2) {
		for (int16 lapStrip = 0; lapStrip < 4; ++lapStrip) {
			int16 stripLength = (lapStrip & 1) ? shortSide : longSide;

			if (partialSide == -1) {
				if (version >= kVersion4_12 ? remaining < stripLength : remaining <= stripLength) {
					partialSide = sideOrder[lapStrip];
				} else {
					remaining -= stripLength;
					++sideCount[sideOrder[lapStrip]];
				}
			}
		}

		longSide -= 2;
	}

	if (partialSide == -1)
		partialSide = sideOrder[0];

	if (*mode == 2) {
		cursor = index;
	} else {
		path[index] = 4;
		path[(int16)(index + 1)] = 0;
		path[(int16)(index + 2)] = rectLeft;
		path[(int16)(index + 3)] = rectTop;
		path[(int16)(index + 4)] = rectRight;
		path[(int16)(index + 5)] = rectTop;
		path[(int16)(index + 6)] = rectRight;
		path[(int16)(index + 7)] = rectBottom;
		path[(int16)(index + 8)] = rectLeft;
		cursor = index + 10;
		path[(int16)(index + 9)] = rectBottom;
	}

	contourStart = cursor;
	pointCount = &path[contourStart];
	*pointCount = 4;
	path[(int16)(cursor + 1)] = 0;
	cursor = (int16)(cursor + 2);

	if (directContour) {
		if ((version >= kVersion4_12 ? remaining > 0 : remaining != 0) && partialSide == 1) {
			*pointCount += 2;
			int32 partialX = cellWidth * (remaining + sideCount[0]) + rectLeft;

			path[cursor] = partialX;
			path[cursor + 1] = rectTop + cellHeight * sideCount[1];
			cursor += 2;

			if (*mode == 2) {
				if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
					endsOnRectEdge = 1;

				if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
					cursor -= 2;
					--*pointCount;
				}
			}

			path[cursor] = partialX;
			path[cursor + 1] = rectTop + cellHeight * ++sideCount[1];
			cursor += 2;

			if (*mode == 2) {
				if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
					endsOnRectEdge = 1;

				if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
					cursor -= 2;
					--*pointCount;
				}
			}
		}

		savedStripCount = sideCount[1];
		int32 leftX = cellWidth * sideCount[0] + rectLeft;

		path[cursor] = leftX;
		path[cursor + 1] = rectTop + cellHeight * sideCount[1];
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}

		if ((version >= kVersion4_12 ? remaining > 0 : remaining != 0) && !partialSide) {
			*pointCount += 2;
			int32 partialY = rectBottom - cellHeight * (remaining + sideCount[3]);

			path[cursor] = leftX;
			path[cursor + 1] = partialY;
			cursor += 2;

			if (*mode == 2) {
				if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
					endsOnRectEdge = 1;

				if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
					cursor -= 2;
					--*pointCount;
				}
			}

			path[cursor] = rectLeft + cellWidth * ++sideCount[0];
			path[cursor + 1] = partialY;
			cursor += 2;

			if (*mode == 2) {
				if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
					endsOnRectEdge = 1;

				if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
					cursor -= 2;
					--*pointCount;
				}
			}
		}

		int32 bottomY = rectBottom - cellHeight * sideCount[3];

		path[cursor] = rectLeft + cellWidth * sideCount[0];
		path[cursor + 1] = bottomY;
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}

		if ((version >= kVersion4_12 ? remaining > 0 : remaining != 0) && partialSide == 3) {
			*pointCount += 2;
			int32 partialX = rectRight - cellWidth * (remaining + sideCount[2]);

			path[cursor] = partialX;
			path[cursor + 1] = bottomY;
			cursor += 2;

			if (*mode == 2) {
				if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
					endsOnRectEdge = 1;

				if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
					cursor -= 2;
					--*pointCount;
				}
			}

			path[cursor] = partialX;
			++sideCount[3];
			path[cursor + 1] = rectBottom - cellHeight * sideCount[3];
			cursor += 2;

			if (*mode == 2) {
				if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
					endsOnRectEdge = 1;

				if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
					cursor -= 2;
					--*pointCount;
				}
			}
		}

		int32 rightX = rectRight - cellWidth * sideCount[2];

		path[cursor] = rightX;
		path[cursor + 1] = rectBottom - cellHeight * sideCount[3];
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}

		if (version >= kVersion4_12 ? remaining > 0 : remaining != 0) {
			if (partialSide == 2) {
				*pointCount += 2;
				int32 partialY = cellHeight * (savedStripCount + remaining) + rectTop;

				path[cursor] = rightX;
				path[cursor + 1] = partialY;
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}

				++sideCount[2];
				path[cursor] = rectRight - cellWidth * sideCount[2];
				path[cursor + 1] = partialY;
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}
			}

			if (partialSide == 1)
				--sideCount[1];
		}

		path[cursor] = rectRight - cellWidth * sideCount[2];
		path[cursor + 1] = rectTop + cellHeight * sideCount[1];
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}
	} else {
		if (version >= kVersion4_12 ? remaining > 0 : remaining != 0) {
			if (partialSide == 1) {
				++sideCount[1];
				*pointCount += 2;
				int32 partialX = rectRight - cellWidth * (remaining + sideCount[0]);

				path[cursor] = partialX;
				path[cursor + 1] = rectTop + cellHeight * sideCount[1];
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}

				path[cursor] = partialX;
				path[cursor + 1] = rectTop + cellHeight * --sideCount[1];
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}
			}

			if (!partialSide)
				++sideCount[0];
		}

		savedStripCount = sideCount[1];
		int32 leftX = cellWidth * sideCount[0] + rectLeft;

		path[cursor] = leftX;
		path[cursor + 1] = rectTop + cellHeight * sideCount[1];
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}

		if (version >= kVersion4_12 ? remaining > 0 : remaining != 0) {
			if (!partialSide) {
				*pointCount += 2;
				int32 partialY = cellHeight * (remaining + sideCount[3]) + rectTop;

				path[cursor] = leftX;
				path[cursor + 1] = partialY;
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}

				path[cursor] = rectLeft + cellWidth * --sideCount[0];
				path[cursor + 1] = partialY;
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}
			}

			if (partialSide == 3)
				++sideCount[3];
		}

		int32 bottomY = rectBottom - cellHeight * sideCount[3];

		path[cursor] = rectLeft + cellWidth * sideCount[0];
		path[cursor + 1] = bottomY;
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}

		if (version >= kVersion4_12 ? remaining > 0 : remaining != 0) {
			if (partialSide == 3) {
				*pointCount += 2;
				int32 partialX = cellWidth * (remaining + sideCount[2]) + rectLeft;

				path[cursor] = partialX;
				path[cursor + 1] = bottomY;
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}

				path[cursor] = partialX;
				--sideCount[3];
				path[cursor + 1] = rectBottom - cellHeight * sideCount[3];
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}
			}

			if (partialSide == 2)
				++sideCount[2];
		}

		int32 rightX = rectRight - cellWidth * sideCount[2];

		path[cursor] = rightX;
		path[cursor + 1] = rectBottom - cellHeight * sideCount[3];
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}

		if (version >= kVersion4_12 ? remaining > 0 : remaining != 0) {
			if (partialSide == 2) {
				*pointCount += 2;
				int32 partialY = rectBottom - cellHeight * (savedStripCount + remaining);

				path[cursor] = rightX;
				path[cursor + 1] = partialY;
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}

				--sideCount[2];
				path[cursor] = rectRight - cellWidth * sideCount[2];
				path[cursor + 1] = partialY;
				cursor += 2;

				if (*mode == 2) {
					if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
						endsOnRectEdge = 1;

					if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
						cursor -= 2;
						--*pointCount;
					}
				}
			}

			if (partialSide == 1)
				++sideCount[1];
		}

		path[cursor] = rectRight - cellWidth * sideCount[2];
		path[cursor + 1] = rectTop + cellHeight * sideCount[1];
		cursor += 2;

		if (*mode == 2) {
			if (isOnRectEdgeLine(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom))
				endsOnRectEdge = 1;

			if (isRectCorner(&path[cursor - 2], rectLeft, rectTop, rectRight, rectBottom)) {
				cursor -= 2;
				--*pointCount;
			}
		}
	}

	if (endsOnRectEdge) {
		movedPoints = 0;
		*mode = 1;
		if (2 * *pointCount > 0) {
			int32 *firstPoint = pointCount + 2;

			do {
				const bool firstOnEdge = isOnRectEdgeLine(firstPoint, rectLeft, rectTop, rectRight, rectBottom);
				if (!firstOnEdge || isOnRectEdgeLine(pointCount + 4, rectLeft, rectTop, rectRight, rectBottom)) {
					int32 firstX = *firstPoint;
					int32 firstY = pointCount[3];

					blockMove(pointCount + 4, firstPoint, 8 * *pointCount - 8);
					path[2 * *pointCount + contourStart] = firstX;
					path[2 * *pointCount + 1 + contourStart] = firstY;
				}

				++movedPoints;
			} while (2 * *pointCount > movedPoints);
		}

		for (lastPoint = *pointCount - 1; lastPoint > 1; --*pointCount) {
			int32 *point = &path[2 * lastPoint + contourStart];

			if (!isOnRectEdgeLine(point + 2, rectLeft, rectTop, rectRight, rectBottom))
				break;

			if (!isOnRectEdgeLine(point, rectLeft, rectTop, rectRight, rectBottom))
				break;

			if (*pointCount <= 2)
				break;

			cursor -= 2;
			--lastPoint;
		}
	}

	return cursor;
}

} // End of namespace SmpteWipes

} // End of namespace QuickTimeModern
