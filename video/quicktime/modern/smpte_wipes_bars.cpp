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

// The bar wipes (1 to 74): the second picture grows from a side, a corner or the middle, in bars, boxes, diagonals, bow ties and zig zags.
int32 buildBarWipePath(Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	Fixed percent, int32 *path) {
	int32 width = rectRight - rectLeft;
	int32 height = rectBottom - rectTop;
	int32 centerX = rectLeft + fixDiv(rectRight - rectLeft, 0x20000);
	int32 centerY = rectTop + fixDiv(rectBottom - rectTop, 0x20000);
	int32 next;

	switch (wipeID) {
	case 1:
		next = 3;
		*path = 1;
		path[1] = 2;
		path[2] = 0;

		if (*mode != 1) {
			next = 7;
			path[3] = rectLeft;
			path[4] = rectTop;
			path[5] = rectLeft;
			path[6] = rectBottom;
			path[1] += 2;
		}

		path[next++] = rectLeft + fixMul(percent, width);
		path[next++] = rectBottom;
		path[next++] = rectLeft + fixMul(percent, width);
		path[next++] = rectTop;

		return next;
	case 2:
		next = 3;
		*path = 1;
		path[1] = 2;
		path[2] = 0;

		if (*mode != 1) {
			next = 7;
			path[3] = rectLeft;
			path[4] = rectTop;
			path[5] = rectRight;
			path[6] = rectTop;
			path[1] += 2;
		}

		path[next++] = rectRight;
		path[next++] = rectTop + fixMul(percent, height);
		path[next++] = rectLeft;
		path[next++] = rectTop + fixMul(percent, height);

		return next;
	case 3:
		next = 3;
		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode != 1) {
			next = 5;
			path[3] = rectLeft;
			path[4] = rectTop;
			++path[1];
		}

		path[next++] = rectLeft + fixMul(percent, width);
		path[next++] = rectTop;
		path[next++] = rectLeft + fixMul(percent, width);
		path[next++] = rectTop + fixMul(percent, height);
		path[next++] = rectLeft;
		path[next++] = rectTop + fixMul(percent, height);

		return next;
	case 4:
		next = 3;
		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode != 1) {
			next = 5;
			path[3] = rectRight;
			path[4] = rectTop;
			++path[1];
		}

		path[next++] = rectRight - fixMul(percent, width);
		path[next++] = rectTop;
		path[next++] = rectRight - fixMul(percent, width);
		path[next++] = rectTop + fixMul(percent, height);
		path[next++] = rectRight;
		path[next++] = rectTop + fixMul(percent, height);

		return next;
	case 5:
		next = 3;
		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode != 1) {
			next = 5;
			path[3] = rectRight;
			path[4] = rectBottom;
			++path[1];
		}

		path[next++] = rectRight - fixMul(percent, width);
		path[next++] = rectBottom;
		path[next++] = rectRight - fixMul(percent, width);
		path[next++] = rectBottom - fixMul(percent, height);
		path[next++] = rectRight;
		path[next++] = rectBottom - fixMul(percent, height);

		return next;
	case 6:
		next = 3;
		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode != 1) {
			next = 5;
			path[3] = rectLeft;
			path[4] = rectBottom;
			++path[1];
		}

		path[next++] = rectLeft + fixMul(percent, width);
		path[next++] = rectBottom;
		path[next++] = rectLeft + fixMul(percent, width);
		path[next++] = rectBottom - fixMul(percent, height);
		path[next++] = rectLeft;
		path[next++] = rectBottom - fixMul(percent, height);

		return next;
	case 7: {
		int32 halfWidth = fixDiv(width, 0x20000);
		int32 halfHeight = fixDiv(height, 0x20000);
		int32 header;
		int32 insetX;

		next = 3;
		*path = 4;
		path[1] = 3;
		path[2] = 0;
		header = 1;

		if (*mode != 1) {
			next = 5;
			path[3] = rectLeft;
			path[4] = rectTop;
			++path[1];
		}

		path[next++] = rectLeft + fixMul(percent, halfWidth);
		path[next++] = rectTop;
		path[next++] = rectLeft + fixMul(percent, halfWidth);
		path[next++] = rectTop + fixMul(percent, halfHeight);
		path[next++] = rectLeft;
		path[next++] = rectTop + fixMul(percent, halfHeight);

		header = next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode != 1) {
			path[next++] = rectRight;
			path[next++] = rectTop;
			++path[header];
		}

		path[next++] = rectRight - fixMul(percent, halfWidth);
		path[next++] = rectTop;
		insetX = rectRight - fixMul(percent, halfWidth);
		path[next++] = insetX;
		path[next++] = rectTop + fixMul(percent, halfHeight);
		path[next++] = rectRight;
		path[next++] = rectTop + fixMul(percent, halfHeight);

		header = next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode != 1) {
			path[next++] = rectRight;
			path[next++] = rectBottom;
			++path[header];
		}

		path[next++] = rectRight - fixMul(percent, halfWidth);
		path[next++] = rectBottom;
		path[next++] = rectRight - fixMul(percent, halfWidth);
		path[next++] = rectBottom - fixMul(percent, halfHeight);
		path[next++] = rectRight;
		path[next++] = rectBottom - fixMul(percent, halfHeight);

		header = next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode != 1) {
			path[next++] = rectLeft;
			path[next++] = rectBottom;
			++path[header];
		}

		path[next++] = rectLeft + fixMul(percent, halfWidth);
		path[next++] = rectBottom;
		path[next++] = rectLeft + fixMul(percent, halfWidth);
		path[next++] = rectBottom - fixMul(percent, halfHeight);
		path[next++] = rectLeft;
		path[next++] = rectBottom - fixMul(percent, halfHeight);

		return next;
	}
	case 8: {
		int32 halfWidth = fixDiv(width, 0x20000);
		int32 halfHeight = fixDiv(height, 0x20000);
		int32 quarterWidth = fixDiv(halfWidth, 0x20000);
		int32 insetX = fixMul(0x10000 - percent, quarterWidth);
		int32 quarterHeight = fixDiv(halfHeight, 0x20000);
		int32 insetY = fixMul(0x10000 - percent, quarterHeight);
		int32 leftX = rectLeft + insetX;
		int32 innerRightX = halfWidth + rectLeft - insetX;
		int32 innerBottomY = halfHeight + rectTop - insetY;
		int32 rightX = rectRight - insetX;
		int32 innerLeftX = insetX + rectRight - halfWidth;
		int32 bottomY = rectBottom - insetY;
		int32 innerTopY = rectBottom + insetY - halfHeight;

		*path = 4;

		if (*mode == 1)
			*mode = 2;

		path[1] = 4;
		path[2] = 0;
		path[3] = leftX;
		path[4] = insetY + rectTop;
		path[5] = innerRightX;
		path[6] = insetY + rectTop;
		path[7] = innerRightX;
		path[8] = innerBottomY;
		path[9] = leftX;
		path[10] = innerBottomY;
		path[11] = 4;
		path[12] = 0;
		path[13] = rightX;
		path[14] = insetY + rectTop;
		path[15] = rightX;
		path[16] = innerBottomY;
		path[17] = innerLeftX;
		path[18] = innerBottomY;
		path[19] = innerLeftX;
		path[20] = insetY + rectTop;
		path[21] = 4;
		path[22] = 0;
		path[23] = rightX;
		path[24] = bottomY;
		path[25] = innerLeftX;
		path[26] = bottomY;
		path[27] = innerLeftX;
		path[28] = innerTopY;
		path[29] = rightX;
		path[30] = innerTopY;
		path[31] = 4;
		path[32] = 0;
		path[33] = leftX;
		path[34] = bottomY;
		path[35] = innerRightX;
		path[36] = bottomY;
		path[37] = innerRightX;
		path[38] = innerTopY;
		path[39] = leftX;
		path[40] = innerTopY;

		return 41;
	}
	case 21: {
		int32 halfWidth = fixDiv(width, 0x20000);
		int32 grown = fixMul(percent, halfWidth);

		if (*mode == 1) {
			*path = 2;
			path[1] = 2;
		} else {
			*path = 1;
			path[1] = 4;
		}

		path[2] = 0;
		path[3] = centerX - grown;
		path[4] = rectBottom;
		path[5] = centerX - grown;
		path[6] = rectTop;
		next = 7;

		if (*mode == 1) {
			path[7] = 2;
			path[8] = 0;
			next = 9;
		}

		path[next++] = centerX + grown;
		path[next++] = rectTop;
		path[next++] = centerX + grown;
		path[next++] = rectBottom;

		return next;
	}
	case 22: {
		int32 halfHeight = fixDiv(height, 0x20000);
		int32 grown = fixMul(percent, halfHeight);

		if (*mode == 1) {
			*path = 2;
			path[1] = 2;
		} else {
			*path = 1;
			path[1] = 4;
		}

		path[2] = 0;
		path[3] = rectLeft;
		path[4] = centerY - grown;
		path[5] = rectRight;
		path[6] = centerY - grown;
		next = 7;

		if (*mode == 1) {
			path[7] = 2;
			path[8] = 0;
			next = 9;
		}

		path[next++] = rectRight;
		path[next++] = centerY + grown;
		path[next++] = rectLeft;
		path[next++] = centerY + grown;

		return next;
	}
	case 23: {
		int32 halfWidth = fixDiv(width, 0x20000);
		int32 growX = fixMul(percent, halfWidth);
		int32 growY = fixMul(percent, height);
		int32 bottomY = rectTop + growY;

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = growX + centerX;
		path[4] = rectTop;
		path[5] = growX + centerX;
		path[6] = bottomY;
		path[7] = centerX - growX;
		path[8] = bottomY;
		path[9] = centerX - growX;
		path[10] = rectTop;

		return 11;
	}
	case 24: {
		int32 halfHeight = fixDiv(height, 0x20000);
		int32 growY = fixMul(percent, halfHeight);
		int32 growX = fixMul(percent, width);

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = rectRight;
		path[4] = growY + centerY;
		path[5] = rectRight - growX;
		path[6] = growY + centerY;
		path[7] = rectRight - growX;
		path[8] = centerY - growY;
		path[9] = rectRight;
		path[10] = centerY - growY;

		return 11;
	}
	case 25: {
		int32 halfWidth = fixDiv(width, 0x20000);
		int32 growX = fixMul(percent, halfWidth);
		int32 growY = fixMul(percent, height);

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = centerX - growX;
		path[4] = rectBottom;
		path[5] = centerX - growX;
		path[6] = rectBottom - growY;
		path[7] = growX + centerX;
		path[8] = rectBottom - growY;
		path[9] = growX + centerX;
		path[10] = rectBottom;

		return 11;
	}
	case 26: {
		int32 halfHeight = fixDiv(height, 0x20000);
		int32 growY = fixMul(percent, halfHeight);
		int32 growX = fixMul(percent, width);
		int32 rightX = rectLeft + growX;

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = rectLeft;
		path[4] = centerY - growY;
		path[5] = rightX;
		path[6] = centerY - growY;
		path[7] = rightX;
		path[8] = growY + centerY;
		path[9] = rectLeft;
		path[10] = growY + centerY;

		return 11;
	}
	case 41: {
		int32 growY = fixMul(percent, height);
		int32 doubledGrowY = fixMul(0x20000, growY);
		int32 growX = fixMul(percent, width);
		int32 doubledGrowX = fixMul(0x20000, growX);

		*path = 1;

		if (*mode == 1) {
			path[1] = 2;
			path[2] = 0;
			next = 3;
		} else {
			path[1] = 3;
			path[2] = 0;
			next = 5;
			path[3] = rectLeft;
			path[4] = rectTop;
		}

		path[next++] = rectLeft + doubledGrowX;
		path[next++] = rectTop;
		path[next++] = rectLeft;
		path[next++] = rectTop + doubledGrowY;

		return next;
	}
	case 42: {
		int32 growY = fixMul(percent, height);
		int32 doubledGrowY = fixMul(0x20000, growY);
		int32 growX = fixMul(percent, width);
		int32 doubledGrowX = fixMul(0x20000, growX);

		*path = 1;

		if (*mode == 1) {
			path[1] = 2;
			path[2] = 0;
			next = 3;
		} else {
			next = 5;
			path[1] = 3;
			path[2] = 0;
			path[3] = rectRight;
			path[4] = rectTop;
		}

		path[next++] = rectRight - doubledGrowX;
		path[next++] = rectTop;
		path[next++] = rectRight;
		path[next++] = rectTop + doubledGrowY;

		return next;
	}
	case 43: {
		LineSegment line1;
		LineSegment line2;
		int32 grow = fixMul(percent, height);
		int32 inset = centerY - grow - rectTop;
		int32 topEdgeY = rectTop - inset;
		int32 bottomEdgeY = rectBottom + inset;
		int32 closeY = rectTop;
		int32 apexY;
		int32 firstHalfLast = 0;
		int32 secondHeader;
		bool firstHalfEndsAtCentre = false;

		*path = 2;

		if (*mode == 1)
			path[1] = 3;
		else
			path[1] = 5;

		path[2] = 0;
		path[3] = rectRight;
		path[4] = topEdgeY;
		next = 0;

		if (*mode == 1) {
			apexY = rectTop + grow;
			if (centerY >= rectTop + grow) {
				path[5] = centerX;
				firstHalfLast = 8;
				path[6] = apexY;
				path[7] = rectLeft;
				path[8] = topEdgeY;
				firstHalfEndsAtCentre = true;
			} else {
				line1.x1 = rectRight;
				line1.y1 = topEdgeY;
				line1.x2 = centerX;
				line1.y2 = apexY;
				line2.x1 = rectRight;
				closeY = bottomEdgeY;
				line2.x2 = centerX;
				line2.y1 = bottomEdgeY;
				next = 7;
				line2.y2 = rectBottom - grow;
				intersectLines(&line1, &line2, path + 5);
			}
		} else {
			path[5] = centerX;
			apexY = rectTop + grow;
			path[6] = apexY;
			path[7] = rectLeft;
			next = 11;
			path[8] = topEdgeY;
			path[9] = rectLeft;
			path[10] = rectTop;
		}

		if (!firstHalfEndsAtCentre) {
			path[next] = rectRight;
			path[next + 1] = closeY;
			firstHalfLast = next + 1;
		}

		secondHeader = firstHalfLast + 1;
		if (*mode == 1)
			path[secondHeader] = 3;
		else
			path[secondHeader] = 5;

		path[secondHeader + 1] = 0;
		path[secondHeader + 2] = rectLeft;
		path[secondHeader + 3] = bottomEdgeY;
		next = secondHeader + 4;

		if (*mode == 1) {
			if (centerY >= apexY) {
				path[next++] = centerX;
				path[next++] = rectBottom - grow;
				path[next++] = rectRight;
				path[next++] = bottomEdgeY;

				return next;
			}

			line1.x1 = rectLeft;
			line1.y1 = topEdgeY;
			line1.x2 = centerX;
			line1.y2 = apexY;
			line2.x1 = rectLeft;
			line2.x2 = centerX;
			line2.y1 = bottomEdgeY;
			line2.y2 = rectBottom - grow;
			intersectLines(&line1, &line2, &path[next]);
			path[next + 2] = rectLeft;
			path[next + 3] = topEdgeY;

			return next + 4;
		}

		path[next++] = centerX;
		path[next++] = rectBottom - grow;
		path[next++] = rectRight;
		path[next++] = bottomEdgeY;
		path[next++] = rectRight;
		path[next++] = rectBottom;
		path[next++] = rectLeft;
		path[next++] = rectBottom;

		return next;
	}
	case 44: {
		LineSegment line1;
		LineSegment line2;
		int32 grow = fixMul(percent, width);
		int32 inset = centerX - grow - rectLeft;
		int32 leftEdgeX = rectLeft - inset;
		int32 rightEdgeX = rectRight + inset;
		int32 closeX = rectLeft;
		int32 apexX;
		int32 firstHalfLast = 0;
		int32 secondHeader;
		bool firstHalfEndsAtCentre = false;

		*path = 2;

		if (*mode == 1)
			path[1] = 3;
		else
			path[1] = 5;

		path[2] = 0;
		path[3] = leftEdgeX;
		path[4] = rectBottom;
		next = 0;

		if (*mode == 1) {
			apexX = rectLeft + grow;
			if (centerX >= rectLeft + grow) {
				path[5] = apexX;
				firstHalfLast = 8;
				path[6] = centerY;
				path[7] = leftEdgeX;
				path[8] = rectTop;
				firstHalfEndsAtCentre = true;
			} else {
				line1.x1 = leftEdgeX;
				line1.y1 = rectBottom;
				line1.x2 = apexX;
				line1.y2 = centerY;
				line2.y1 = rectBottom;
				closeX = rightEdgeX;
				line2.y2 = centerY;
				line2.x1 = rightEdgeX;
				next = 7;
				line2.x2 = rectRight - grow;
				intersectLines(&line1, &line2, path + 5);
			}
		} else {
			apexX = rectLeft + grow;
			path[5] = apexX;
			path[6] = centerY;
			next = 11;
			path[7] = leftEdgeX;
			path[8] = rectTop;
			path[9] = rectLeft;
			path[10] = rectTop;
		}

		if (!firstHalfEndsAtCentre) {
			path[next] = closeX;
			firstHalfLast = next + 1;
			path[firstHalfLast] = rectBottom;
		}

		secondHeader = firstHalfLast + 1;
		if (*mode == 1)
			path[secondHeader] = 3;
		else
			path[secondHeader] = 5;

		path[secondHeader + 1] = 0;
		path[secondHeader + 2] = rightEdgeX;
		path[secondHeader + 3] = rectTop;
		next = secondHeader + 4;

		if (*mode == 1) {
			if (centerX >= apexX) {
				path[next++] = rectRight - grow;
				path[next++] = centerY;
				path[next++] = rightEdgeX;
				path[next++] = rectBottom;

				return next;
			}

			line1.x1 = leftEdgeX;
			line1.y1 = rectTop;
			line1.x2 = apexX;
			line1.y2 = centerY;
			line2.y1 = rectTop;
			line2.y2 = centerY;
			line2.x1 = rightEdgeX;
			line2.x2 = rectRight - grow;
			intersectLines(&line1, &line2, &path[next]);
			path[next + 2] = leftEdgeX;
			path[next + 3] = rectTop;

			return next + 4;
		}

		path[next++] = rectRight - grow;
		path[next++] = centerY;
		path[next++] = rightEdgeX;
		path[next++] = rectBottom;
		path[next++] = rectRight;
		path[next++] = rectBottom;
		path[next++] = rectRight;
		path[next++] = rectTop;

		return next;
	}
	case 45: {
		int32 growY = fixMul(percent, height);
		int32 growX = fixMul(percent, width);

		if (*mode == 1) {
			next = 3;
			*path = 2;
			path[1] = 2;
			path[2] = 0;
		} else {
			next = 5;
			*path = 1;
			path[1] = 6;
			path[2] = 0;
			path[3] = rectLeft;
			path[4] = rectBottom;
		}

		path[next++] = rectLeft;
		path[next++] = rectBottom - growY;
		path[next++] = rectRight - growX;
		path[next++] = rectTop;

		if (*mode == 1) {
			path[next++] = 2;
			path[next++] = 0;
		} else {
			path[next++] = rectRight;
			path[next++] = rectTop;
		}

		path[next++] = rectRight;
		path[next++] = rectTop + growY;
		path[next++] = rectLeft + growX;
		path[next++] = rectBottom;

		return next;
	}
	case 46: {
		int32 growY = fixMul(percent, height);
		int32 growX = fixMul(percent, width);

		if (*mode == 1) {
			next = 3;
			*path = 2;
			path[1] = 2;
			path[2] = 0;
		} else {
			next = 5;
			*path = 1;
			path[1] = 6;
			path[2] = 0;
			path[3] = rectLeft;
			path[4] = rectTop;
		}

		path[next++] = growX + rectLeft;
		path[next++] = rectTop;
		path[next++] = rectRight;
		path[next++] = rectBottom - growY;

		if (*mode == 1) {
			path[next++] = 2;
			path[next++] = 0;
		} else {
			path[next++] = rectRight;
			path[next++] = rectBottom;
		}

		path[next++] = rectRight - growX;
		path[next++] = rectBottom;
		path[next++] = rectLeft;
		path[next++] = rectTop + growY;

		return next;
	}
	case 47: {
		int32 growY = fixMul(percent, height);
		int32 halfGrowY = fixDiv(growY, 0x20000);
		int32 growX = fixMul(percent, width);
		int32 halfGrowX = fixDiv(growX, 0x20000);

		if (*mode == 1) {
			LineSegment line1;
			LineSegment line2;
			int32 leftCrossX = rectRight - halfGrowX;
			int32 rightCrossX;

			*path = 4;
			path[1] = 3;
			path[2] = 0;
			path[3] = rectLeft;
			path[4] = rectTop + halfGrowY;
			line1.x1 = rectLeft;
			line1.y1 = rectTop + halfGrowY;
			line1.x2 = rectRight - halfGrowX;
			line1.y2 = rectBottom;
			line2.x1 = rectLeft;
			line2.y1 = rectBottom - halfGrowY;
			line2.x2 = rectRight - halfGrowX;
			line2.y2 = rectTop;
			intersectLines(&line1, &line2, path + 5);
			path[7] = rectLeft;
			path[8] = rectBottom - halfGrowY;
			path[9] = 3;
			path[10] = 0;
			path[11] = rectRight;
			path[12] = rectTop + halfGrowY;
			line1.x1 = rectRight;
			line1.y1 = rectTop + halfGrowY;
			rightCrossX = rectLeft + halfGrowX;
			line1.x2 = rectLeft + halfGrowX;
			line1.y2 = rectBottom;
			line2.x1 = rectRight;
			line2.y1 = rectBottom - halfGrowY;
			line2.x2 = rectLeft + halfGrowX;
			line2.y2 = rectTop;
			intersectLines(&line1, &line2, path + 13);
			path[15] = rectRight;
			path[16] = rectBottom - halfGrowY;
			path[17] = 3;
			path[18] = 0;
			path[19] = leftCrossX;
			path[20] = rectTop;
			line1.x1 = leftCrossX;
			line1.y1 = rectTop;
			line1.x2 = rectLeft;
			line1.y2 = rectBottom - halfGrowY;
			line2.x1 = rightCrossX;
			line2.y1 = rectTop;
			line2.x2 = rectRight;
			line2.y2 = rectBottom - halfGrowY;
			intersectLines(&line1, &line2, path + 21);
			path[23] = rightCrossX;
			path[24] = rectTop;
			path[25] = 3;
			path[26] = 0;
			path[27] = leftCrossX;
			path[28] = rectBottom;
			line1.x1 = leftCrossX;
			line1.y1 = rectBottom;
			line1.x2 = rectLeft;
			line1.y2 = rectTop + halfGrowY;
			line2.x1 = rightCrossX;
			line2.y1 = rectBottom;
			line2.x2 = rectRight;
			line2.y2 = rectTop + halfGrowY;
			intersectLines(&line1, &line2, path + 29);
			path[31] = rightCrossX;
			path[32] = rectBottom;

			return 33;
		}

		*path = 2;
		path[1] = 6;
		path[2] = 0;
		path[3] = rectLeft;
		path[4] = rectBottom;
		path[5] = rectLeft;
		path[6] = rectBottom - halfGrowY;
		path[7] = rectRight - halfGrowX;
		path[8] = rectTop;
		path[9] = rectRight;
		path[10] = rectTop;
		path[11] = rectRight;
		path[12] = rectTop + halfGrowY;
		path[13] = rectLeft + halfGrowX;
		path[14] = rectBottom;
		path[15] = 6;
		path[16] = 0;
		path[17] = rectLeft;
		path[18] = rectTop;
		path[19] = rectLeft + halfGrowX;
		path[20] = rectTop;
		path[21] = rectRight;
		path[22] = rectBottom - halfGrowY;
		path[23] = rectRight;
		path[24] = rectBottom;
		path[25] = rectRight - halfGrowX;
		path[26] = rectBottom;
		path[27] = rectLeft;
		path[28] = rectTop + halfGrowY;

		return 29;
	}
	case 48: {
		int32 growY = fixMul(percent, height);
		int32 growX = fixMul(percent, width);
		int32 halfGrowY;
		int32 halfGrowX;

		*path = 2;

		if (*mode == 1)
			*mode = 2;

		if (*mode == 4)
			*mode = 3;

		if (*mode == 6)
			*mode = 5;

		path[1] = 4;
		path[2] = 0;
		path[3] = centerX;
		path[4] = rectTop - growY;
		path[5] = rectRight + growX;
		path[6] = centerY;
		path[7] = centerX;
		path[8] = growY + rectBottom;
		path[9] = rectLeft - growX;
		path[10] = centerY;
		halfGrowY = fixDiv(growY, 0x20000);
		halfGrowX = fixDiv(growX, 0x20000);
		path[11] = 4;
		path[12] = 0;
		path[13] = centerX;
		path[14] = halfGrowY + rectTop;
		path[15] = rectRight - halfGrowX;
		path[16] = centerY;
		path[17] = centerX;
		path[18] = rectBottom - halfGrowY;
		path[19] = rectLeft + halfGrowX;
		path[20] = centerY;

		return 21;
	}
	case 61: {
		int32 grow = fixMul(percent, height);
		int32 doubledGrow = fixMul(grow, 0x20000);
		int32 inset;

		if (*mode == 4)
			*mode = 3;

		if (*mode == 6)
			*mode = 5;

		inset = height - doubledGrow;
		*path = 1;
		if (*mode == 1)
			path[1] = 3;
		else
			path[1] = 5;

		path[2] = 0;
		path[3] = rectRight;
		path[4] = rectTop - inset;
		path[5] = centerX;
		path[6] = doubledGrow + rectTop;
		path[7] = rectLeft;
		path[8] = rectTop - inset;

		if (*mode == 1)
			return 9;

		path[9] = rectLeft;
		path[10] = rectTop - doubledGrow;
		path[11] = rectRight;
		path[12] = rectTop - doubledGrow;

		return 13;
	}
	case 62: {
		int32 grow = fixMul(percent, width);
		int32 doubledGrow = fixMul(grow, 0x20000);
		int32 outerX;

		if (*mode == 4)
			*mode = 3;

		if (*mode == 6)
			*mode = 5;

		*path = 1;
		if (*mode == 1)
			path[1] = 3;
		else
			path[1] = 5;

		outerX = rectRight + width - doubledGrow;
		path[2] = 0;
		path[3] = outerX;
		path[4] = rectBottom;
		path[5] = rectRight - doubledGrow;
		path[6] = centerY;
		path[7] = outerX;
		path[8] = rectTop;

		if (*mode == 1)
			return 9;

		path[9] = rectRight + doubledGrow;
		path[10] = rectTop;
		path[11] = rectRight + doubledGrow;
		path[12] = rectBottom;

		return 13;
	}
	case 63: {
		int32 grow = fixMul(percent, height);
		int32 doubledGrow = fixMul(grow, 0x20000);
		int32 inset;
		int32 outerY;

		if (*mode == 4)
			*mode = 3;

		if (*mode == 6)
			*mode = 5;

		inset = height - doubledGrow;
		*path = 1;
		if (*mode == 1)
			path[1] = 3;
		else
			path[1] = 5;

		outerY = rectBottom + inset;
		path[2] = 0;
		path[3] = rectRight;
		path[4] = outerY;
		path[5] = centerX;
		path[6] = rectBottom - doubledGrow;
		path[7] = rectLeft;
		path[8] = outerY;

		if (*mode == 1)
			return 9;

		path[9] = rectLeft;
		path[10] = rectBottom + doubledGrow;
		path[11] = rectRight;
		path[12] = rectBottom + doubledGrow;

		return 13;
	}
	case 64: {
		int32 grow = fixMul(percent, width);
		int32 doubledGrow = fixMul(grow, 0x20000);
		int32 inset;

		if (*mode == 4)
			*mode = 3;

		if (*mode == 6)
			*mode = 5;

		inset = width - doubledGrow;
		*path = 1;
		if (*mode == 1)
			path[1] = 3;
		else
			path[1] = 5;

		path[2] = 0;
		path[3] = rectLeft - inset;
		path[4] = rectBottom;
		path[5] = doubledGrow + rectLeft;
		path[6] = centerY;
		path[7] = rectLeft - inset;
		path[8] = rectTop;

		if (*mode == 1)
			return 9;

		path[9] = rectLeft - doubledGrow;
		path[10] = rectTop;
		path[11] = rectLeft - doubledGrow;
		path[12] = rectBottom;

		return 13;
	}
	case 65: {
		int32 grow = fixMul(height, percent);

		if (*mode == 1) {
			next = 3;
			*path = 2;
			path[1] = 3;
			path[2] = 0;
		} else {
			next = 5;
			*path = 1;
			path[1] = 8;
			path[2] = 0;
			path[3] = rectLeft;
			path[4] = rectTop;
		}

		path[next++] = rectLeft;
		path[next++] = grow + rectTop;
		path[next++] = centerX;
		path[next++] = grow + rectBottom;
		path[next++] = rectRight;
		path[next++] = grow + rectTop;

		if (*mode == 1) {
			path[next++] = 3;
			path[next++] = 0;
		} else {
			path[next++] = rectRight;
			path[next++] = rectTop;
		}

		path[next++] = rectRight;
		path[next++] = rectTop - grow;
		path[next++] = centerX;
		path[next++] = rectBottom - grow;
		path[next++] = rectLeft;
		path[next++] = rectTop - grow;

		return next;
	}
	case 66: {
		int32 grow = fixMul(width, percent);

		if (*mode == 1) {
			next = 3;
			*path = 2;
			path[1] = 3;
			path[2] = 0;
		} else {
			next = 5;
			*path = 1;
			path[1] = 8;
			path[2] = 0;
			path[3] = rectRight;
			path[4] = rectTop;
		}

		path[next++] = rectRight - grow;
		path[next++] = rectTop;
		path[next++] = rectLeft - grow;
		path[next++] = centerY;
		path[next++] = rectRight - grow;
		path[next++] = rectBottom;

		if (*mode == 1) {
			path[next++] = 3;
			path[next++] = 0;
		} else {
			path[next++] = rectRight;
			path[next++] = rectBottom;
		}

		path[next++] = grow + rectRight;
		path[next++] = rectBottom;
		path[next++] = rectLeft + grow;
		path[next++] = centerY;
		path[next++] = grow + rectRight;
		path[next++] = rectTop;

		return next;
	}
	case 67: {
		int32 grow = fixMul(height, percent);

		if (*mode == 1) {
			next = 3;
			*path = 2;
			path[1] = 3;
			path[2] = 0;
		} else {
			next = 5;
			*path = 1;
			path[1] = 8;
			path[2] = 0;
			path[3] = rectLeft;
			path[4] = rectBottom;
		}

		path[next++] = rectLeft;
		path[next++] = rectBottom - grow;
		path[next++] = centerX;
		path[next++] = rectTop - grow;
		path[next++] = rectRight;
		path[next++] = rectBottom - grow;

		if (*mode == 1) {
			path[next++] = 3;
			path[next++] = 0;
		} else {
			path[next++] = rectRight;
			path[next++] = rectBottom;
		}

		path[next++] = rectRight;
		path[next++] = grow + rectBottom;
		path[next++] = centerX;
		path[next++] = rectTop + grow;
		path[next++] = rectLeft;
		path[next++] = grow + rectBottom;

		return next;
	}
	case 68: {
		int32 grow = fixMul(width, percent);

		if (*mode == 1) {
			next = 3;
			*path = 2;
			path[1] = 3;
			path[2] = 0;
		} else {
			next = 5;
			*path = 1;
			path[1] = 8;
			path[2] = 0;
			path[3] = rectLeft;
			path[4] = rectTop;
		}

		path[next++] = grow + rectLeft;
		path[next++] = rectTop;
		path[next++] = grow + rectRight;
		path[next++] = centerY;
		path[next++] = grow + rectLeft;
		path[next++] = rectBottom;

		if (*mode == 1) {
			path[next++] = 3;
			path[next++] = 0;
		} else {
			path[next++] = rectLeft;
			path[next++] = rectBottom;
		}

		path[next++] = rectLeft - grow;
		path[next++] = rectBottom;
		path[next++] = rectRight - grow;
		path[next++] = centerY;
		path[next++] = rectLeft - grow;
		path[next++] = rectTop;

		return next;
	}
	case 71:
		// The zig zag wipes (71 to 74) exist from 4.1.2: the older release goes on from one to the next and draws nothing
		if (version >= kVersion4_12) {
			int32 stepY = fixDiv(height, 655360);
			int32 stepX = fixDiv(width, 655360);
			Fixed advance = fixMul(percent, width + stepX);
			int32 startX;
			int32 rightX;
			int32 farX;
			int32 y;
			int32 count;

			*path = 1;
			if (*mode == 1)
				path[1] = 11;
			else
				path[1] = 13;

			path[2] = 0;
			startX = rectLeft - stepX;
			next = 3;

			if (*mode != 1) {
				path[3] = startX;
				path[4] = rectTop;
				next = 5;
			}

			rightX = startX + advance;
			path[next++] = rightX;
			path[next++] = rectTop;
			farX = advance + startX + stepX;
			y = rectTop;

			for (count = 5; count != 0; --count) {
				int32 nextY = stepY + y;

				path[next++] = farX;
				path[next++] = nextY;
				y = stepY + nextY;
				path[next++] = rightX;
				path[next++] = y;
			}

			if (*mode == 1)
				return next;

			path[next++] = startX;
			path[next++] = rectBottom;

			return next;
		} else {
			int32 step = fixDiv(height, 655360);
			int32 offset = 0;
			Fixed advance = fixMul(percent, width + step);
			int32 startX;
			int16 count;

			*path = 1;

			if (*mode == 1)
				path[1] = 11;
			else
				path[1] = 13;

			path[2] = 0;
			next = 3;
			startX = rectLeft - step;

			if (*mode != 1) {
				path[3] = startX;
				path[4] = rectTop;
				next = 5;
			}

			path[next++] = advance + startX;
			path[next++] = rectTop;

			for (count = 5; count != 0; --count) {
				offset += step;
				path[next++] = advance + rectLeft;
				path[next++] = rectTop + offset;
				offset += step;
				path[next++] = advance + startX;
				path[next++] = rectTop + offset;
			}

			if (*mode == 1)
				return next;

			path[next++] = startX;
			path[next++] = rectBottom;

			return next;
		}
	case 72:
		if (version >= kVersion4_12) {
			int32 stepX = fixDiv(width, 655360);
			int32 stepY = fixDiv(height, 655360);
			Fixed advance = fixMul(percent, height + stepY);
			int32 startY;
			int32 bottomY;
			int32 farY;
			int32 x;
			int32 count;

			*path = 1;
			if (*mode == 1)
				path[1] = 11;
			else
				path[1] = 13;

			path[2] = 0;
			startY = rectTop - stepY;
			next = 3;

			if (*mode != 1) {
				path[3] = rectLeft;
				path[4] = startY;
				next = 5;
			}

			path[next++] = rectLeft;
			bottomY = startY + advance;
			path[next++] = bottomY;
			farY = advance + startY + stepY;
			x = rectLeft;

			for (count = 5; count != 0; --count) {
				int32 nextX = stepX + x;

				path[next++] = nextX;
				path[next++] = farY;
				x = stepX + nextX;
				path[next++] = x;
				path[next++] = bottomY;
			}

			if (*mode == 1)
				return next;

			path[next++] = rectRight;
			path[next++] = startY;

			return next;
		} else {
			int32 step = fixDiv(width, 655360);
			int32 offset = 0;
			Fixed advance = fixMul(percent, height + step);
			int32 startY;
			int16 count;

			*path = 1;

			if (*mode == 1)
				path[1] = 11;
			else
				path[1] = 13;

			path[2] = 0;
			next = 3;
			startY = rectTop - step;

			if (*mode != 1) {
				path[3] = rectLeft;
				path[4] = startY;
				next = 5;
			}

			path[next++] = rectLeft;
			path[next++] = advance + startY;

			for (count = 5; count != 0; --count) {
				offset += step;
				path[next++] = rectLeft + offset;
				path[next++] = rectTop + advance;
				offset += step;
				path[next++] = rectLeft + offset;
				path[next++] = advance + startY;
			}

			if (*mode == 1)
				return next;

			path[next++] = rectRight;
			path[next++] = startY;

			return next;
		}
	case 73:
		if (version >= kVersion4_12) {
			int32 stepY = fixDiv(height, 655360);
			int32 stepX = fixDiv(width, 655360);
			Fixed shift;
			int32 midX;
			int32 lastIndex;
			int32 farX;
			int32 y;
			int32 leftX;
			int32 lowerX;
			int32 negativeStep;
			int32 count;

			if (!percent)
				return 0;

			shift = fixMul(percent, centerX + stepX - rectLeft);
			midX = stepX / -2 + centerX;
			if (*mode == 1) {
				*path = 2;
				path[1] = 11;
				path[2] = 0;
				next = 3;
			} else {
				*path = 1;
				path[1] = 25;
				path[2] = 0;
				path[3] = midX;
				path[4] = rectTop;
				next = 5;
			}

			path[next++] = midX + shift;
			path[next++] = rectTop;
			farX = shift + midX + stepX;
			y = rectTop;

			for (count = 5; count != 0; --count) {
				int32 nextY = stepY + y;

				path[next++] = farX;
				path[next++] = nextY;
				y = stepY + nextY;
				path[next++] = midX + shift;
				path[next++] = y;
			}

			if (*mode == 1) {
				path[next] = 11;
				lastIndex = next + 1;
				path[lastIndex] = 0;
			} else {
				path[next] = shift + stepY + midX;
				lastIndex = next + 1;
				path[lastIndex] = rectBottom;
			}

			leftX = midX - shift;
			path[lastIndex + 1] = leftX;
			path[lastIndex + 2] = rectBottom;
			next = lastIndex + 3;
			lowerX = midX + stepX - shift;
			negativeStep = -stepY;
			y = rectBottom;

			for (count = 5; count != 0; --count) {
				int32 nextY = negativeStep + y;

				path[next++] = lowerX;
				path[next++] = nextY;
				y = nextY + negativeStep;
				path[next++] = leftX;
				path[next++] = y;
			}

			if (*mode == 1)
				return next;

			path[next++] = leftX;
			path[next++] = rectTop;

			return next;
		} else {
			int32 step = fixDiv(height, 655360);
			int32 offset = 0;
			Fixed shift;
			int32 midX;
			int32 rightPointX;
			int32 leftX;
			int16 count;

			if (!percent)
				return 0;

			shift = fixMul(percent, centerX + step - rectLeft);
			midX = centerX - step / 2;
			if (*mode == 1) {
				next = 3;
				*path = 2;
				path[1] = 11;
				path[2] = 0;
			} else {
				next = 5;
				*path = 1;
				path[1] = 25;
				path[2] = 0;
				path[3] = midX;
				path[4] = rectTop;
			}

			path[next++] = midX + shift;
			path[next++] = rectTop;
			rightPointX = midX + step + shift;

			for (count = 5; count != 0; --count) {
				offset += step;
				path[next++] = rightPointX;
				path[next++] = rectTop + offset;
				offset += step;
				path[next++] = midX + shift;
				path[next++] = rectTop + offset;
			}

			if (*mode == 1) {
				path[next++] = 11;
				path[next++] = 0;
			} else {
				path[next++] = rightPointX;
				path[next++] = rectBottom;
			}

			leftX = midX - shift;
			path[next++] = leftX;
			path[next++] = rectBottom;
			offset = 0;

			for (count = 5; count != 0; --count) {
				int32 upper = step + offset;

				path[next++] = step - shift + midX;
				path[next++] = rectBottom - upper;
				offset = step + upper;
				path[next++] = leftX;
				path[next++] = rectBottom - offset;
			}

			if (*mode == 1)
				return next;

			path[next++] = leftX;
			path[next++] = rectTop;

			return next;
		}
	case 74:
		if (version >= kVersion4_12) {
			int32 stepX = fixDiv(width, 655360);
			int32 stepY = fixDiv(height, 655360);
			Fixed shift;
			int32 midY;
			int32 lowY;
			int32 farY;
			int32 x;
			int32 lastIndex;
			int32 topY;
			int32 nextY;
			int32 negativeStep;
			int32 rightX;
			int32 count;

			if (!percent)
				return 0;

			shift = fixMul(percent, centerY + stepY - rectTop);
			midY = stepY / -2 + centerY;
			if (*mode == 1) {
				*path = 2;
				path[1] = 11;
				path[2] = 0;
				next = 3;
			} else {
				*path = 1;
				path[1] = 25;
				path[2] = 0;
				path[3] = rectLeft;
				path[4] = midY;
				next = 5;
			}

			path[next++] = rectLeft;
			lowY = midY + shift;
			path[next++] = lowY;
			farY = shift + midY + stepY;
			x = rectLeft;

			for (count = 5; count != 0; --count) {
				int32 nextX = stepX + x;

				path[next++] = nextX;
				path[next++] = farY;
				x = stepX + nextX;
				path[next++] = x;
				path[next++] = lowY;
			}

			if (*mode == 1) {
				path[next] = 11;
				lastIndex = next + 1;
				path[lastIndex] = 0;
			} else {
				path[next] = rectRight;
				lastIndex = next + 1;
				path[lastIndex] = farY;
			}

			topY = midY - shift;
			nextY = stepY - shift;
			path[lastIndex + 1] = rectRight;
			nextY = midY + nextY;
			path[lastIndex + 2] = topY;
			next = lastIndex + 3;
			negativeStep = -stepX;
			rightX = rectRight;

			for (count = 5; count != 0; --count) {
				int32 nextRightX = rightX + negativeStep;

				path[next++] = nextRightX;
				path[next++] = nextY;
				rightX = nextRightX + negativeStep;
				path[next++] = rightX;
				path[next++] = topY;
			}

			if (*mode != 1) {
				path[next++] = rectLeft;
				path[next++] = topY;
			}

			return next;
		} else {
			int32 step = fixDiv(width, 655360);
			int32 offset = 0;
			Fixed shift;
			int32 midY;
			int32 lowerY;
			int32 topY;
			int16 count;

			if (!percent)
				return 0;

			shift = fixMul(percent, step + centerY - rectTop);
			midY = centerY - step / 2;
			if (*mode == 1) {
				next = 3;
				*path = 2;
				path[1] = 11;
				path[2] = 0;
			} else {
				next = 5;
				*path = 1;
				path[1] = 25;
				path[2] = 0;
				path[3] = rectLeft;
				path[4] = midY;
			}

			path[next++] = rectLeft;
			path[next++] = shift + midY;
			lowerY = shift + midY + step;

			for (count = 5; count != 0; --count) {
				offset += step;
				path[next++] = rectLeft + offset;
				path[next++] = lowerY;
				offset += step;
				path[next++] = rectLeft + offset;
				path[next++] = shift + midY;
			}

			if (*mode == 1) {
				path[next++] = 11;
				path[next++] = 0;
			} else {
				path[next++] = rectRight;
				path[next++] = lowerY;
			}

			path[next++] = rectRight;
			topY = midY - shift;
			path[next++] = topY;
			offset = 0;

			for (count = 5; count != 0; --count) {
				int32 farther = step + offset;

				path[next++] = rectRight - farther;
				path[next++] = midY - shift + step;
				offset = step + farther;
				path[next++] = rectRight - offset;
				path[next++] = topY;
			}

			if (*mode != 1) {
				path[next++] = rectLeft;
				path[next++] = topY;
			}

			return next;
		}
	default:
		return 0;
	}
}

} // End of namespace SmpteWipes

} // End of namespace QuickTimeModern
