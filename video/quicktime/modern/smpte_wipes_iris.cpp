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

// The iris wipes (101 to 131): shapes that grow from the middle of the rectangle: boxes, diamonds, triangles, arrows, stars, circles and hearts.
int32 buildIrisWipePath(Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	Fixed percent, int32 *path) {
	Fixed scale;
	int32 width;
	int32 height;
	int32 centerX;
	int32 centerY;
	Fixed spanX;
	Fixed spanY;
	uint32 diagonal;
	int32 halfSpanX;
	int32 halfSpanY;
	int32 wordCount = 0;

	if (version >= kVersion4_12) {
		switch (wipeID) {
		case 102:
		case 120:
		case 124:
		case 130:
			scale = fixMul(98304, percent);
			break;
		case 111:
		case 112:
		case 113:
		case 129:
			scale = fixMul(81920, percent);
			break;
		case 114:
		case 119:
			scale = fixMul(73728, percent);
			break;
		case 121:
			scale = fixMul(106496, percent);
			break;
		case 122:
		case 127:
			scale = fixMul(0x20000, percent);
			break;
		case 123:
		case 125:
		case 128:
			scale = fixMul(122880, percent);
			break;
		default:
			scale = fixMul(163840, percent);
			break;
		}
	} else {
		scale = fixMul(163840, percent);
	}

	width = rectRight - rectLeft;
	height = rectBottom - rectTop;
	centerX = fixDiv(rectRight - rectLeft, 0x20000) + rectLeft;
	centerY = rectTop + fixDiv(rectBottom - rectTop, 0x20000);
	spanX = fixMul(scale, rectRight - rectLeft);
	spanY = fixMul(scale, rectBottom - rectTop);
	diagonal = compSquareRoot((uint64)((int64)spanX * spanX + (int64)spanY * spanY));
	halfSpanY = fixDiv(diagonal, 0x20000);
	halfSpanX = fixDiv(diagonal, 0x20000);

	if (*mode == 1)
		*mode = 2;

	switch (wipeID) {
	case 101: {
		int32 scaledWidth = fixDiv(width, 0x20000);
		Fixed halfWidth = fixMul(percent, scaledWidth);
		int32 scaledHeight = fixDiv(height, 0x20000);
		Fixed halfHeight = fixMul(percent, scaledHeight);
		int32 left = centerX - halfWidth;
		int32 top = centerY - halfHeight;
		int32 right = halfWidth + centerX;
		int32 bottom = centerY + halfHeight;

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = left;
		path[4] = top;
		path[5] = right;
		path[6] = top;
		path[7] = right;
		path[8] = bottom;
		path[9] = left;
		path[10] = bottom;
		wordCount = 11;
		break;
	}
	case 102:
		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfSpanY;
		path[5] = centerX + halfSpanX;
		path[6] = centerY;
		path[7] = centerX;
		path[8] = centerY + halfSpanY;
		path[9] = centerX - halfSpanX;
		path[10] = centerY;
		wordCount = 11;
		break;
	case 103:
		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfSpanY;
		path[5] = centerX + halfSpanX;
		path[6] = centerY + halfSpanY;
		path[7] = centerX - halfSpanX;
		path[8] = centerY + halfSpanY;
		wordCount = 9;
		break;
	case 104:
		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX + halfSpanX;
		path[4] = centerY;
		path[5] = centerX - halfSpanX;
		path[6] = centerY + halfSpanY;
		path[7] = centerX - halfSpanX;
		path[8] = centerY - halfSpanY;
		wordCount = 9;
		break;
	case 105:
		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY + halfSpanY;
		path[5] = centerX + halfSpanX;
		path[6] = centerY - halfSpanY;
		path[7] = centerX - halfSpanX;
		path[8] = centerY - halfSpanY;
		wordCount = 9;
		break;
	case 106:
		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX - halfSpanX;
		path[4] = centerY;
		path[5] = centerX + halfSpanX;
		path[6] = centerY + halfSpanY;
		path[7] = centerX + halfSpanX;
		path[8] = centerY - halfSpanY;
		wordCount = 9;
		break;
	case 107:
		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfSpanY;
		path[5] = centerX + halfSpanX;
		path[6] = centerY + halfSpanY;
		path[7] = centerX;
		path[8] = centerY + fixDiv(halfSpanY, 0x20000);
		path[9] = centerX - halfSpanX;
		path[10] = halfSpanY + centerY;
		wordCount = 11;
		break;
	case 108: {
		int32 leftX = centerX - halfSpanX;

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = centerX + halfSpanX;
		path[4] = centerY;
		path[5] = leftX;
		path[6] = centerY + halfSpanY;
		path[7] = centerX - fixDiv(halfSpanX, 0x20000);
		path[8] = centerY;
		path[9] = leftX;
		path[10] = centerY - halfSpanY;
		wordCount = 11;
		break;
	}
	case 109: {
		int32 topY = centerY - halfSpanY;

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY + halfSpanY;
		path[5] = centerX + halfSpanX;
		path[6] = topY;
		path[7] = centerX;
		path[8] = centerY - fixDiv(halfSpanY, 0x20000);
		path[9] = centerX - halfSpanX;
		path[10] = topY;
		wordCount = 11;
		break;
	}
	case 110: {
		int32 rightX = centerX + halfSpanX;

		*path = 1;
		path[1] = 4;
		path[2] = 0;
		path[3] = centerX - halfSpanX;
		path[4] = centerY;
		path[5] = rightX;
		path[6] = centerY + halfSpanY;
		path[7] = centerX + fixDiv(halfSpanX, 0x20000);
		path[8] = centerY;
		path[9] = rightX;
		path[10] = centerY - halfSpanY;
		wordCount = 11;
		break;
	}
	case 111: {
		Fixed cos54 = frac2Fix(fracCos(x2Fix(0.9424500000000001)));
		int32 sideX = fixMul(halfSpanX, cos54);
		Fixed sin54 = frac2Fix(fracSin(x2Fix(0.9424500000000001)));
		int32 sideY = fixMul(halfSpanY, sin54);
		Fixed cos72 = frac2Fix(fracCos(x2Fix(1.2566000000000002)));
		int32 doubledSideX = fixMul(sideX, 0x20000);
		int32 shoulderX = fixMul(doubledSideX, cos72);
		Fixed sin72 = frac2Fix(fracSin(x2Fix(1.2566000000000002)));
		doubledSideX = fixMul(sideX, 0x20000);
		int32 shoulderY = fixMul(doubledSideX, sin72);
		int32 rightX = centerX + sideX;
		int32 shoulderTopY = sideY + centerY - shoulderY;
		int32 lowerY = centerY + sideY;
		int32 leftX = centerX - sideX;

		*path = 1;
		path[1] = 5;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfSpanY;
		path[5] = centerX + sideX + shoulderX;
		path[6] = shoulderTopY;
		path[7] = rightX;
		path[8] = lowerY;
		path[9] = leftX;
		path[10] = lowerY;
		path[11] = leftX - shoulderX;
		path[12] = shoulderTopY;
		wordCount = 13;
		break;
	}
	case 112: {
		Fixed cos54 = frac2Fix(fracCos(x2Fix(0.9424500000000001)));
		int32 sideX = fixMul(halfSpanX, cos54);
		Fixed sin54 = frac2Fix(fracSin(x2Fix(0.9424500000000001)));
		int32 sideY = fixMul(halfSpanY, sin54);
		Fixed cos72 = frac2Fix(fracCos(x2Fix(1.2566000000000002)));
		int32 doubledSideX = fixMul(sideX, 0x20000);
		int32 shoulderX = fixMul(doubledSideX, cos72);
		Fixed sin72 = frac2Fix(fracSin(x2Fix(1.2566000000000002)));
		doubledSideX = fixMul(sideX, 0x20000);
		int32 shoulderY = fixMul(doubledSideX, sin72);
		int32 rightX = centerX + sideX;
		int32 shoulderBottomY = centerY + shoulderY - sideY;
		int32 upperY = centerY - sideY;
		int32 leftX = centerX - shoulderX;

		*path = 1;
		path[1] = 5;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY + halfSpanY;
		path[5] = centerX + sideX + shoulderX;
		path[6] = shoulderBottomY;
		path[7] = rightX;
		path[8] = upperY;
		path[9] = centerX - sideX;
		path[10] = upperY;
		path[11] = leftX - sideX;
		path[12] = shoulderBottomY;
		wordCount = 13;
		break;
	}
	case 113: {
		Fixed sin60 = frac2Fix(fracSin(x2Fix(1.0471666666666668)));
		Fixed cos60;
		int32 slopeX;
		int32 halfSideX;
		int32 leftX;
		int32 rightX;

		fixMul(halfSpanY, sin60);
		cos60 = frac2Fix(fracCos(x2Fix(1.0471666666666668)));
		slopeX = fixMul(halfSpanX, cos60);
		halfSideX = fixDiv(halfSpanX, 0x20000);
		leftX = centerX - halfSideX;
		rightX = centerX + halfSideX;

		*path = 1;
		path[1] = 6;
		path[2] = 0;
		path[3] = centerX - halfSideX;
		path[4] = centerY + halfSpanY;
		path[5] = centerX - slopeX - halfSideX;
		path[6] = centerY;
		path[7] = leftX;
		path[8] = centerY - halfSpanY;
		path[9] = rightX;
		path[10] = centerY - halfSpanY;
		path[11] = rightX + slopeX;
		path[12] = centerY;
		path[13] = rightX;
		path[14] = halfSpanY + centerY;
		wordCount = 15;
		break;
	}
	case 114: {
		Fixed sin60 = frac2Fix(fracSin(x2Fix(1.0471666666666668)));
		int32 slopeY = fixMul(halfSpanY, sin60);
		Fixed cos60;
		int32 halfSideY;

		cos60 = frac2Fix(fracCos(x2Fix(1.0471666666666668)));
		fixMul(halfSpanX, cos60);
		halfSideY = fixDiv(halfSpanY, 0x20000);

		*path = 1;
		path[1] = 6;
		path[2] = 0;
		path[3] = centerX + halfSpanX;
		path[4] = centerY - halfSideY;
		path[5] = centerX;
		path[6] = centerY - slopeY - halfSideY;
		path[7] = centerX - halfSpanX;
		path[8] = centerY - halfSideY;
		path[9] = centerX - halfSpanX;
		path[10] = centerY + halfSideY;
		path[11] = centerX;
		path[12] = centerY + halfSideY + slopeY;
		path[13] = centerX + halfSpanX;
		path[14] = centerY + halfSideY;
		wordCount = 15;
		break;
	}
	case 119: {
		int32 cornerY = fractMultiply(halfSpanY, 444758426);
		int32 cornerX = fractMultiply(halfSpanX, 444758426);
		int32 leftCornerX = centerX - cornerX;
		int32 topY = centerY - halfSpanY;
		int32 lowerCornerY = centerY + cornerY;

		*path = 1;
		path[1] = 8;
		path[2] = -1;
		path[3] = centerX - halfSpanX;
		path[4] = centerY - cornerY;
		path[5] = leftCornerX;
		path[6] = topY;
		path[7] = cornerX + centerX;
		path[8] = topY;
		path[9] = centerX + halfSpanX;
		path[10] = centerY - cornerY;
		path[11] = centerX + halfSpanX;
		path[12] = centerY + cornerY;
		path[13] = centerX + cornerX;
		path[14] = centerY + halfSpanY;
		path[15] = leftCornerX;
		path[16] = centerY + halfSpanY;
		path[17] = centerX - halfSpanX;
		path[18] = lowerCornerY;
		wordCount = 19;
		break;
	}
	case 120: {
		int32 scaledHeight = fixMul(scale, height);
		int32 halfHeight = fixDiv(scaledHeight, 0x20000);
		int32 scaledWidth = fixMul(scale, width);
		int32 halfWidth = fixDiv(scaledWidth, 0x20000);
		int32 cornerY = fractMultiply(halfHeight, 444758426);
		int32 cornerX = fractMultiply(halfWidth, 444758426);
		int32 leftX = centerX - halfWidth;
		int32 topY = centerY - halfHeight;
		int32 lowerCornerY = centerY + cornerY;

		*path = 1;
		path[1] = 8;
		path[2] = -1;
		path[3] = leftX;
		path[4] = centerY - cornerY;
		path[5] = centerX - cornerX;
		path[6] = topY;
		path[7] = cornerX + centerX;
		path[8] = topY;
		path[9] = centerX + halfWidth;
		path[10] = centerY - cornerY;
		path[11] = centerX + halfWidth;
		path[12] = centerY + cornerY;
		path[13] = centerX + cornerX;
		path[14] = centerY + halfHeight;
		path[15] = centerX - cornerX;
		path[16] = centerY + halfHeight;
		path[17] = leftX;
		path[18] = lowerCornerY;
		wordCount = 19;
		break;
	}
	case 121: {
		int32 scaledWidth = fixMul(scale, width);
		int32 extentY = fixDiv(scaledWidth, 0x20000);
		int32 scaledHeight = fixMul(scale, height);
		int32 extentX = fixDiv(scaledHeight, 0x20000);
		int32 cornerY = fractMultiply(extentY, 444758426);
		int32 cornerX = fractMultiply(extentX, 444758426);
		int32 leftX = centerX - extentX;
		int32 leftCornerX = centerX - cornerX;
		int32 lowerCornerY = centerY + cornerY;

		*path = 1;
		path[1] = 8;
		path[2] = -1;
		path[3] = leftX;
		path[4] = centerY - cornerY;
		path[5] = leftCornerX;
		path[6] = centerY - extentY;
		path[7] = cornerX + centerX;
		path[8] = centerY - extentY;
		path[9] = centerX + extentX;
		path[10] = centerY - cornerY;
		path[11] = centerX + extentX;
		path[12] = lowerCornerY;
		path[13] = centerX + cornerX;
		path[14] = centerY + extentY;
		path[15] = leftCornerX;
		path[16] = centerY + extentY;
		path[17] = leftX;
		path[18] = lowerCornerY;
		wordCount = 19;
		break;
	}
	case 122: {
		int32 scaledHeight = fixMul(scale, height);
		int32 halfHeight = fixDiv(scaledHeight, 0x20000);
		int32 scaledWidth = fixMul(scale, width);
		int32 halfWidth = fixDiv(scaledWidth, 0x20000);
		int32 cornerX;
		int32 leftCornerX;
		int32 rightCornerX;

		fractMultiply(halfHeight, 444758426);
		cornerX = fractMultiply(halfWidth, 444758426);
		leftCornerX = centerX - cornerX;
		rightCornerX = centerX + cornerX;

		*path = 1;
		path[1] = 6;
		path[2] = 1879048191;
		path[3] = centerX - halfWidth;
		path[4] = centerY;
		path[5] = leftCornerX;
		path[6] = centerY - halfHeight;
		path[7] = rightCornerX;
		path[8] = centerY - halfHeight;
		path[9] = centerX + halfWidth;
		path[10] = centerY;
		path[11] = rightCornerX;
		path[12] = halfHeight + centerY;
		path[13] = leftCornerX;
		path[14] = halfHeight + centerY;
		wordCount = 15;
		break;
	}
	case 123: {
		int32 scaledWidth = fixMul(scale, width);
		int32 extentY = fixDiv(scaledWidth, 0x20000);
		int32 scaledHeight = fixMul(scale, height);
		int32 extentX = fixDiv(scaledHeight, 0x20000);
		int32 cornerY = fractMultiply(extentY, 444758426);
		int32 lowerCornerY;

		fractMultiply(extentX, 444758426);
		lowerCornerY = centerY + cornerY;

		*path = 1;
		path[1] = 6;
		path[2] = -1207959553;
		path[3] = centerX - extentX;
		path[4] = centerY - cornerY;
		path[5] = centerX;
		path[6] = centerY - extentY;
		path[7] = centerX + extentX;
		path[8] = centerY - cornerY;
		path[9] = centerX + extentX;
		path[10] = lowerCornerY;
		path[11] = centerX;
		path[12] = centerY + extentY;
		path[13] = centerX - extentX;
		path[14] = lowerCornerY;
		wordCount = 15;
		break;
	}
	case 124: {
		int32 halfWidthUnscaled = fixDiv(width, 0x20000);
		Fixed halfWidth = fixMul(scale, halfWidthUnscaled);
		int32 halfHeightUnscaled = fixDiv(height, 0x20000);
		Fixed halfHeight = fixMul(scale, halfHeightUnscaled);
		int32 left = centerX - halfWidth;
		int32 top = centerY - halfHeight;
		int32 right = halfWidth + centerX;
		int32 bottom = centerY + halfHeight;

		*path = 1;
		path[1] = 4;
		path[2] = -1;
		path[3] = left;
		path[4] = top;
		path[5] = right;
		path[6] = top;
		path[7] = right;
		path[8] = bottom;
		path[9] = left;
		path[10] = bottom;
		wordCount = 11;
		break;
	}
	case 125: {
		int32 scaledWidth = fixMul(scale, width);
		int32 halfWidth = fixDiv(scaledWidth, 0x20000);
		int32 scaledHeight = fixMul(scale, height);
		int32 halfHeight = fixDiv(scaledHeight, 0x20000);
		int32 doubledHeight = fixDiv(halfHeight, 0x20000);
		Fixed extentX = fixMul(scale, doubledHeight);
		int32 doubledWidth = fixDiv(halfWidth, 0x20000);
		Fixed extentY = fixMul(scale, doubledWidth);
		int32 left = centerX - extentX;
		int32 top = centerY - extentY;
		int32 right = extentX + centerX;
		int32 bottom = centerY + extentY;

		*path = 1;
		path[1] = 4;
		path[2] = -1;
		path[3] = left;
		path[4] = top;
		path[5] = right;
		path[6] = top;
		path[7] = right;
		path[8] = bottom;
		path[9] = left;
		path[10] = bottom;
		wordCount = 11;
		break;
	}
	case 127: {
		int32 shoulderX = fixDiv(halfSpanX, 196608);
		int32 shoulderY = fixDiv(halfSpanY, 196608);
		int32 rightShoulderX = centerX + shoulderX;
		int32 upperShoulderY = centerY - shoulderY;
		int32 lowerShoulderY = centerY + shoulderY;
		int32 leftShoulderX = centerX - shoulderX;

		*path = 1;
		path[1] = 8;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfSpanY;
		path[5] = rightShoulderX;
		path[6] = upperShoulderY;
		path[7] = centerX + halfSpanX;
		path[8] = centerY;
		path[9] = rightShoulderX;
		path[10] = lowerShoulderY;
		path[11] = centerX;
		path[12] = centerY + halfSpanY;
		path[13] = leftShoulderX;
		path[14] = lowerShoulderY;
		path[15] = centerX - halfSpanX;
		path[16] = centerY;
		path[17] = leftShoulderX;
		path[18] = upperShoulderY;
		wordCount = 19;
		break;
	}
	case 128: {
		Fixed cos54 = frac2Fix(fracCos(x2Fix(0.9424500000000001)));
		int32 sideX = fixMul(halfSpanX, cos54);
		Fixed sin54 = frac2Fix(fracSin(x2Fix(0.9424500000000001)));
		int32 sideY = fixMul(halfSpanY, sin54);
		Fixed cos72 = frac2Fix(fracCos(x2Fix(1.2566000000000002)));
		int32 doubledSideX = fixMul(sideX, 0x20000);
		int32 shoulderX = fixMul(doubledSideX, cos72);
		Fixed sin72 = frac2Fix(fracSin(x2Fix(1.2566000000000002)));
		int32 shoulderY;
		int32 shoulderYScaled;
		int32 shoulderXScaled;
		int32 sideXScaled;
		int32 sideYScaled;
		int32 apexOffsetY;
		int32 upperY;
		int32 shoulderUpperY;
		int32 rightX;
		int32 rightShoulderX;
		int32 rightPointX;
		int32 lowerSideY;
		int32 leftX;
		int32 leftOuterX;

		doubledSideX = fixMul(sideX, 0x20000);
		shoulderY = fixMul(doubledSideX, sin72);
		shoulderYScaled = fixDiv(shoulderY, 0x20000);
		shoulderXScaled = fixDiv(shoulderX, 0x20000);
		sideXScaled = fixDiv(sideX, 0x20000);
		sideYScaled = fixDiv(sideY, 0x20000);
		upperY = centerY - sideYScaled;
		rightX = centerX + sideX;
		rightPointX = shoulderXScaled + centerX + sideXScaled;
		rightShoulderX = shoulderX + centerX + sideX;
		shoulderUpperY = centerY - shoulderY + sideY;
		lowerSideY = centerY + sideY;
		apexOffsetY = fixDiv(halfSpanY, 0x20000);
		leftX = centerX - sideX;
		leftOuterX = centerX - sideXScaled;

		*path = 1;
		path[1] = 10;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfSpanY;
		path[5] = centerX + sideXScaled;
		path[6] = upperY;
		path[7] = rightShoulderX;
		path[8] = shoulderUpperY;
		path[9] = rightPointX;
		path[10] = shoulderYScaled + upperY;
		path[11] = rightX;
		path[12] = lowerSideY;
		path[13] = centerX;
		path[14] = centerY + apexOffsetY;
		path[15] = leftX;
		path[16] = lowerSideY;
		path[17] = leftOuterX - shoulderXScaled;
		path[18] = shoulderYScaled + upperY;
		path[19] = leftX - shoulderX;
		path[20] = shoulderUpperY;
		path[21] = leftOuterX;
		path[22] = upperY;
		wordCount = 23;
		break;
	}
	case 129: {
		LineSegment seg[6];
		int32 rightX;

		seg[0].x1 = centerX;
		seg[0].y1 = centerY - halfSpanY;
		seg[0].x2 = centerX - halfSpanX;
		seg[0].y2 = centerY + fixDiv(diagonal, 0x40000);
		seg[1].x1 = seg[0].x2;
		seg[1].y1 = seg[0].y2;
		rightX = centerX + halfSpanX;
		seg[1].x2 = rightX;
		seg[1].y2 = centerY + fixDiv(diagonal, 0x40000);
		seg[2].x1 = seg[1].x2;
		seg[2].y1 = seg[1].y2;
		seg[2].x2 = seg[0].x1;
		seg[2].y2 = seg[0].y1;
		seg[3].x1 = centerX;
		seg[3].y1 = centerY + halfSpanY;
		seg[3].x2 = rightX;
		seg[3].y2 = centerY - fixDiv(diagonal, 0x40000);
		seg[4].x1 = seg[3].x2;
		seg[4].y1 = seg[3].y2;
		seg[4].x2 = centerX - halfSpanX;
		seg[4].y2 = centerY - fixDiv(diagonal, 0x40000);
		seg[5].x1 = seg[4].x2;
		seg[5].y1 = seg[4].y2;
		seg[5].x2 = seg[3].x1;
		seg[5].y2 = seg[3].y1;

		*path = 1;
		path[1] = 12;
		path[2] = 0;
		path[3] = seg[4].x2;
		path[4] = seg[4].y2;
		intersectLines(&seg[4], &seg[0], path + 5);
		path[7] = seg[0].x1;
		path[8] = seg[0].y1;
		intersectLines(&seg[4], &seg[2], path + 9);
		path[11] = seg[4].x1;
		path[12] = seg[4].y1;
		intersectLines(&seg[3], &seg[2], path + 13);
		path[15] = seg[2].x1;
		path[16] = seg[2].y1;
		intersectLines(&seg[3], &seg[1], path + 17);
		path[19] = seg[3].x1;
		path[20] = seg[3].y1;
		intersectLines(&seg[5], &seg[1], path + 21);
		path[23] = seg[1].x1;
		path[24] = seg[1].y1;
		intersectLines(&seg[5], &seg[0], path + 25);

		wordCount = 27;
		break;
	}
	case 130: {
		int32 reach;

		*path = 1;
		path[1] = 6;
		path[2] = 1811939328;
		path[3] = centerX;
		path[4] = centerY + halfSpanY;
		reach = fixDiv(diagonal, 0x40000);
		path[5] = centerX - fixMul(196608, reach);
		path[6] = centerY - fixDiv(diagonal, 0x40000);
		path[7] = centerX - fixDiv(diagonal, 0x40000);
		reach = fixDiv(diagonal, 0x40000);
		path[8] = centerY - fixMul(196608, reach);
		path[9] = centerX;
		path[10] = centerY - fixDiv(diagonal, 0x40000);
		path[11] = centerX + fixDiv(diagonal, 0x40000);
		reach = fixDiv(diagonal, 0x40000);
		path[12] = centerY - fixMul(196608, reach);
		reach = fixDiv(diagonal, 0x40000);
		path[13] = centerX + fixMul(196608, reach);
		path[14] = centerY - fixDiv(diagonal, 0x40000);
		wordCount = 15;
		break;
	}
	case 131: {
		int32 doubledSpanY = fixMul(halfSpanY, 0x20000);
		int32 rowStepY = fixDiv(halfSpanY, 81920);
		int32 columnStepX = fixDiv(halfSpanX, 81920);
		int32 rowCornerY = fractMultiply(rowStepY, 444758426);
		int32 columnCornerX = fractMultiply(columnStepX, 444758426);
		int32 baseY = centerY - columnStepX;
		int32 leftCornerX = centerX - columnCornerX;
		int32 lastY = baseY + rowCornerY;
		int32 lowerY = baseY + doubledSpanY;

		*path = 1;
		path[1] = 12;
		path[2] = -62914561;
		path[3] = centerX - columnStepX;
		path[4] = baseY - rowCornerY;
		path[5] = leftCornerX;
		path[6] = baseY - rowStepY;
		path[7] = columnCornerX + centerX;
		path[8] = baseY - rowStepY;
		path[9] = centerX + columnStepX;
		path[10] = baseY - rowCornerY;
		path[11] = centerX + columnStepX;
		path[12] = lastY;
		path[13] = columnCornerX + centerX;
		path[14] = baseY + rowStepY;
		path[15] = centerX + columnCornerX;
		path[16] = baseY + rowStepY;
		path[17] = centerX + columnStepX;
		path[18] = lowerY;
		path[19] = centerX - columnStepX;
		path[20] = lowerY;
		path[21] = leftCornerX;
		path[22] = baseY + rowStepY;
		path[23] = leftCornerX;
		path[24] = baseY + rowStepY;
		path[25] = centerX - columnStepX;
		path[26] = lastY;
		wordCount = 27;
		break;
	}
	default:
		return wordCount;
	}

	return wordCount;
}

} // End of namespace SmpteWipes

} // End of namespace QuickTimeModern
