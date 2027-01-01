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

// The clock wipes (201 to 264): sweeps that turn about a point, as the hands of a clock, a fan or a pinwheel do.
int32 buildClockWipePath(Version version, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom, int32 wipeID, int32 *mode,
	Fixed percent, int32 *path) {
	int32 width = rectRight - rectLeft;
	int32 centerX = fixDiv(rectRight - rectLeft, 0x20000) + rectLeft;
	int32 height = rectBottom - rectTop;
	int32 centerY = fixDiv(rectBottom - rectTop, 0x20000) + rectTop;
	int32 next;

	switch (wipeID) {
	case 201: {
		int32 degrees = fixMul(percent, 23592960);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 6.283);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);

		if (percent == 0x10000)
			sinPart = 0;

		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX;

		if (*mode == 1) {
			path[4] = rectTop;
			path[5] = centerX;
			path[6] = centerY;
			next = 7;
		} else {
			path[4] = centerY;
			path[5] = centerX;
			path[6] = rectTop;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectBottom;
			}

			if (degrees > 14745600) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectBottom;
			}

			if (degrees > 20643840) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectTop;
			}
		}

		path[next++] = centerX + sinPart;
		path[next++] = centerY - cosPart;

		return next;
	}
	case 202: {
		int32 degrees = fixMul(percent, 23592960);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 6.283);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (percent == 0x10000)
			sinPart = 0;

		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode == 1) {
			path[3] = rectRight;
			path[4] = centerY;
			path[5] = centerX;
			path[6] = centerY;
			next = 7;
		} else {
			path[3] = centerX;
			path[4] = centerY;
			path[5] = rectRight;
			path[6] = centerY;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectBottom;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectBottom;
			}

			if (degrees > 14745600) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectTop;
			}

			if (degrees > 20643840) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectTop;
			}
		}

		path[next++] = centerX + cosPart;
		path[next++] = centerY + sinPart;

		return next;
	}
	case 203: {
		int32 degrees = fixMul(percent, 23592960);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 6.283);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);

		if (percent == 0x10000)
			sinPart = 0;

		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX;

		if (*mode == 1) {
			path[4] = rectBottom;
			path[5] = centerX;
			path[6] = centerY;
			next = 7;
		} else {
			path[4] = centerY;
			path[5] = centerX;
			path[6] = rectBottom;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectLeft;
				path[8] = rectBottom;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectTop;
			}

			if (degrees > 14745600) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectTop;
			}

			if (degrees > 20643840) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectBottom;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = centerY + cosPart;

		return next;
	}
	case 204: {
		int32 degrees = fixMul(percent, 23592960);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 6.283);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (percent == 0x10000)
			sinPart = 0;

		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode == 1) {
			path[3] = rectLeft;
			path[4] = centerY;
			path[5] = centerX;
			path[6] = centerY;
			next = 7;
		} else {
			path[3] = centerX;
			path[4] = centerY;
			path[5] = rectLeft;
			path[6] = centerY;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectLeft;
				path[8] = rectTop;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectTop;
			}

			if (degrees > 14745600) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectBottom;
			}

			if (degrees > 20643840) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectBottom;
			}
		}

		path[next++] = centerX - cosPart;
		path[next++] = centerY - sinPart;

		return next;
	}
	case 205: {
		int32 degrees = fixMul(percent, 11796480);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int16 secondContour;

		if (percent == 0x10000)
			sinPart = 0;

		*path = 2;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX;

		if (*mode == 1) {
			path[4] = rectTop;
			path[5] = centerX;
			path[6] = centerY;
			next = 7;
		} else {
			path[4] = centerY;
			path[5] = centerX;
			path[6] = rectTop;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectBottom;
			}
		}

		path[next++] = centerX + sinPart;
		path[next++] = centerY - cosPart;
		secondContour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;
		path[next++] = centerX;

		if (*mode == 1) {
			path[next++] = rectBottom;
			path[next++] = centerX;
			path[next++] = centerY;
		} else {
			path[next++] = centerY;
			path[next++] = centerX;
			path[next++] = rectBottom;

			if (degrees > 2949120) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectBottom;
			}

			if (degrees > 8847360) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = centerY + cosPart;

		return next;
	}
	case 206: {
		int32 degrees = fixMul(percent, 11796480);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		int16 secondContour;

		if (percent == 0x10000)
			sinPart = 0;

		*path = 2;
		path[1] = 3;
		path[2] = 0;

		if (*mode == 1) {
			path[3] = rectRight;
			path[4] = centerY;
			path[5] = centerX;
			path[6] = centerY;
			next = 7;
		} else {
			path[3] = centerX;
			path[4] = centerY;
			path[5] = rectRight;
			path[6] = centerY;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectBottom;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectBottom;
			}
		}

		path[next++] = centerX + cosPart;
		path[next++] = centerY + sinPart;
		secondContour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode == 1) {
			path[next++] = rectLeft;
			path[next++] = centerY;
			path[next++] = centerX;
			path[next++] = centerY;
		} else {
			path[next++] = centerX;
			path[next++] = centerY;
			path[next++] = rectLeft;
			path[next++] = centerY;

			if (degrees > 2949120) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}

			if (degrees > 8847360) {
				++path[secondContour];
				path[next++] = rectRight;
				path[next++] = rectTop;
			}
		}

		path[next++] = centerX - cosPart;
		path[next++] = centerY - sinPart;

		return next;
	}
	case 207: {
		int32 degrees = fixMul(percent, 5898240);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int16 secondContour;
		int16 thirdContour;
		int16 fourthContour;

		if (percent == 0x10000)
			cosPart = 0;

		*path = 4;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX;

		if (*mode == 1) {
			path[4] = rectTop;
			path[5] = centerX;
			path[6] = centerY;
			next = 7;
		} else {
			path[4] = centerY;
			path[5] = centerX;
			path[6] = rectTop;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}
		}

		path[next++] = sinPart + centerX;
		path[next++] = centerY - cosPart;
		secondContour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode == 1) {
			path[next++] = rectRight;
			path[next++] = centerY;
			path[next++] = centerX;
			path[next++] = centerY;
		} else {
			path[next++] = centerX;
			path[next++] = centerY;
			path[next++] = rectRight;
			path[next++] = centerY;

			if (degrees > 2949120) {
				++path[secondContour];
				path[next++] = rectRight;
				path[next++] = rectBottom;
			}
		}

		path[next++] = centerX + cosPart;
		path[next++] = sinPart + centerY;
		thirdContour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;
		path[next++] = centerX;

		if (*mode == 1) {
			path[next++] = rectBottom;
			path[next++] = centerX;
			path[next++] = centerY;
		} else {
			path[next++] = centerY;
			path[next++] = centerX;
			path[next++] = rectBottom;

			if (degrees > 2949120) {
				++path[thirdContour];
				path[next++] = rectLeft;
				path[next++] = rectBottom;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = centerY + cosPart;
		fourthContour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode == 1) {
			path[next++] = rectLeft;
			path[next++] = centerY;
			path[next++] = centerX;
			path[next++] = centerY;
		} else {
			path[next++] = centerX;
			path[next++] = centerY;
			path[next++] = rectLeft;
			path[next++] = centerY;

			if (degrees > 2949120) {
				++path[fourthContour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}
		}

		path[next++] = centerX - cosPart;
		path[next++] = centerY - sinPart;

		return next;
	}
	case 211: {
		int32 degrees = fixMul(percent, 11796480);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int16 secondContour = 0;

		if (*mode == 1)
			*path = 1;
		else
			*path = 2;

		path[1] = 3;
		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = centerX;
			path[4] = centerY;
			path[5] = centerX;
			path[6] = rectTop;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectRight;
				path[next - 1] = rectBottom;
			}
		}

		path[next++] = centerX + sinPart;
		path[next++] = centerY - cosPart;

		if (*mode != 1) {
			secondContour = (int16)next;
			path[next++] = 3;
			path[next++] = 0;
		}

		path[next++] = centerX;
		path[next++] = centerY;

		if (*mode != 1) {
			path[next++] = centerX;
			path[next++] = rectTop;

			if (degrees > 2949120) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}

			if (degrees > 8847360) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectBottom;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = centerY - cosPart;

		return next;
	}
	case 212: {
		int32 degrees = fixMul(percent, 11796480);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		int32 endX;
		int16 secondContour = 0;

		if (*mode == 1)
			*path = 1;
		else
			*path = 2;

		path[1] = 3;
		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = centerX;
			path[4] = centerY;
			path[5] = rectRight;
			path[6] = centerY;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectBottom;
			}

			if (degrees > 8847360) {
				next += 2;
				++path[1];
				path[next - 2] = rectLeft;
				path[next - 1] = rectBottom;
			}
		}

		endX = centerX + cosPart;
		path[next++] = endX;
		path[next++] = centerY + sinPart;

		if (*mode != 1) {
			secondContour = (int16)next;
			path[next++] = 3;
			path[next++] = 0;
		}

		path[next++] = centerX;
		path[next++] = centerY;

		if (*mode != 1) {
			path[next++] = rectRight;
			path[next++] = centerY;

			if (degrees > 2949120) {
				++path[secondContour];
				path[next++] = rectRight;
				path[next++] = rectTop;
			}

			if (degrees > 8847360) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}
		}

		path[next++] = endX;
		path[next++] = centerY - sinPart;

		return next;
	}
	case 213: {
		int32 degrees = fixMul(percent, 5898240);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int16 contour = 0;

		if (*mode == 1)
			*path = 2;
		else
			*path = 4;

		path[1] = 3;
		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = centerX;
			path[4] = centerY;
			path[5] = centerX;
			path[6] = rectTop;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}
		}

		path[next++] = sinPart + centerX;
		path[next++] = centerY - cosPart;

		if (*mode != 1) {
			contour = (int16)next;
			path[next++] = 3;
			path[next++] = 0;
		}

		path[next++] = centerX;
		path[next++] = centerY;

		if (*mode != 1) {
			path[next++] = centerX;
			path[next++] = rectTop;

			if (degrees > 2949120) {
				++path[contour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = centerY - cosPart;
		contour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode != 1) {
			path[next++] = centerX;
			path[next++] = centerY;
			path[next++] = centerX;
			path[next++] = rectBottom;

			if (degrees > 2949120) {
				++path[contour];
				path[next++] = rectLeft;
				path[next++] = rectBottom;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = centerY + cosPart;

		if (*mode != 1) {
			contour = (int16)next;
			path[next++] = 3;
			path[next++] = 0;
		}

		path[next++] = centerX;
		path[next++] = centerY;

		if (*mode != 1) {
			path[next++] = centerX;
			path[next++] = rectBottom;

			if (degrees > 2949120) {
				++path[contour];
				path[next++] = rectRight;
				path[next++] = rectBottom;
			}
		}

		path[next++] = centerX + sinPart;
		path[next++] = centerY + cosPart;

		return next;
	}
	case 214: {
		int32 degrees = fixMul(percent, 5898240);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(rectRight - centerX, centerY - rectTop, 98304);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int16 contour = 0;

		if (*mode == 1)
			*path = 2;
		else
			*path = 4;

		path[1] = 3;
		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = centerX;
			path[4] = centerY;
			path[5] = rectRight;
			path[6] = centerY;
			next = 7;

			if (degrees > 2949120) {
				next += 2;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}
		}

		path[next++] = centerX + cosPart;
		path[next++] = centerY - sinPart;

		if (*mode != 1) {
			contour = (int16)next;
			path[next++] = 3;
			path[next++] = 0;
		}

		path[next++] = centerX;
		path[next++] = centerY;

		if (*mode != 1) {
			path[next++] = rectRight;
			path[next++] = centerY;

			if (degrees > 2949120) {
				++path[contour];
				path[next++] = rectRight;
				path[next++] = rectBottom;
			}
		}

		path[next++] = centerX + cosPart;
		path[next++] = sinPart + centerY;
		contour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;

		if (*mode != 1) {
			path[next++] = centerX;
			path[next++] = centerY;
			path[next++] = rectLeft;
			path[next++] = centerY;

			if (degrees > 2949120) {
				++path[contour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}
		}

		path[next++] = centerX - cosPart;
		path[next++] = centerY - sinPart;

		if (*mode != 1) {
			contour = (int16)next;
			path[next++] = 3;
			path[next++] = 0;
		}

		path[next++] = centerX;
		path[next++] = centerY;

		if (*mode != 1) {
			path[next++] = rectLeft;
			path[next++] = centerY;

			if (degrees > 2949120) {
				++path[contour];
				path[next++] = rectLeft;
				path[next++] = rectBottom;
			}
		}

		path[next++] = centerX - cosPart;
		path[next++] = centerY + sinPart;

		return next;
	}
	case 221: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = centerX;
		path[4] = rectTop;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectRight;
			path[6] = rectTop;

			if (cosPart + centerX < rectRight) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = rectBottom;

				if (rectTop + sinPart < rectBottom) {
					next = 11;
					++path[1];
					path[9] = rectLeft;
					path[10] = rectBottom;
				}
			}
		}

		path[next++] = centerX + cosPart;
		path[next++] = rectTop + sinPart;

		return next;
	}
	case 222: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(width, rectBottom - centerY, 0x10000);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = rectRight;
		path[4] = centerY;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectRight;
			path[6] = rectBottom;

			if (centerY + cosPart < rectBottom) {
				next = 9;
				++path[1];
				path[7] = rectLeft;
				path[8] = rectBottom;

				if (rectRight - sinPart > rectLeft) {
					next = 11;
					++path[1];
					path[9] = rectLeft;
					path[10] = rectTop;
				}
			}
		}

		path[next++] = rectRight - sinPart;
		path[next++] = centerY + cosPart;

		return next;
	}
	case 223: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = centerX;
		path[4] = rectBottom;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectLeft;
			path[6] = rectBottom;

			if (centerX - cosPart > rectLeft) {
				next = 9;
				++path[1];
				path[7] = rectLeft;
				path[8] = rectTop;

				if (rectBottom - sinPart > rectTop) {
					next = 11;
					++path[1];
					path[9] = rectRight;
					path[10] = rectTop;
				}
			}
		}

		path[next++] = centerX - cosPart;
		path[next++] = rectBottom - sinPart;

		return next;
	}
	case 224: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(width, rectBottom - centerY, 0x10000);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = rectLeft;
		path[4] = centerY;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectLeft;
			path[6] = rectTop;

			if (centerY - cosPart > rectTop) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;

				if (sinPart + rectLeft < rectRight) {
					next = 11;
					++path[1];
					path[9] = rectRight;
					path[10] = rectBottom;
				}
			}
		}

		path[next++] = sinPart + rectLeft;
		path[next++] = centerY - cosPart;

		return next;
	}
	case 225: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(rectRight - centerX, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		int16 secondContour;

		next = 5;
		*path = 2;
		path[1] = 2;
		path[2] = 0;
		path[3] = centerX;
		path[4] = rectTop;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectRight;
			path[6] = rectTop;

			if (centerX + cosPart < rectRight) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = rectBottom;
			}
		}

		path[next++] = centerX + cosPart;
		path[next++] = rectTop + sinPart;
		secondContour = (int16)next;
		path[next++] = 2;
		path[next++] = 0;
		path[next++] = centerX;
		path[next++] = rectBottom;

		if (*mode != 1) {
			++path[secondContour];
			path[next++] = rectLeft;
			path[next++] = rectBottom;

			if (centerX - cosPart > rectLeft) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectTop;
			}
		}

		path[next++] = centerX - cosPart;
		path[next++] = rectBottom - sinPart;

		return next;
	}
	case 226: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width, rectBottom - centerY, 0x10000);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int16 secondContour;

		next = 5;
		*path = 2;
		path[1] = 2;
		path[2] = 0;
		path[3] = rectLeft;
		path[4] = centerY;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectLeft;
			path[6] = rectTop;

			if (centerY - cosPart > rectTop) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}
		}

		path[next++] = sinPart + rectLeft;
		path[next++] = centerY - cosPart;
		secondContour = (int16)next;
		path[next++] = 2;
		path[next++] = 0;
		path[next++] = rectRight;
		path[next++] = centerY;

		if (*mode != 1) {
			++path[secondContour];
			path[next++] = rectRight;
			path[next++] = rectBottom;

			if (centerY + cosPart < rectBottom) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = rectBottom;
			}
		}

		path[next++] = rectRight - sinPart;
		path[next++] = centerY + cosPart;

		return next;
	}
	case 227: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, rectBottom - centerY, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		int32 endX;
		int16 secondContour;

		if (centerY - rectTop < sinPart)
			sinPart = centerY - rectTop;

		if (*mode == 1) {
			*path = 1;
			path[1] = 4;
		} else {
			*path = 2;
			path[1] = 3;
		}

		path[2] = 0;
		path[3] = centerX;
		path[4] = rectTop;
		next = 5;

		if (*mode != 1) {
			path[5] = rectRight;
			path[6] = rectTop;
			next = 7;

			if (cosPart + centerX < rectRight) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = centerY;

				if (rectTop + sinPart < centerY) {
					next = 11;
					++path[1];
					path[9] = rectLeft;
					path[10] = centerY;
				}
			}
		}

		endX = centerX + cosPart;
		path[next++] = endX;
		path[next++] = rectTop + sinPart;

		if (*mode == 1) {
			path[next++] = endX;
			path[next++] = rectBottom - sinPart;
			path[next++] = centerX;
			path[next++] = rectBottom;

			return next;
		}

		secondContour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;
		path[next++] = centerX;
		path[next++] = rectBottom;
		path[next++] = endX;
		path[next++] = rectBottom - sinPart;

		if (rectRight > endX) {
			if (rectLeft > endX) {
				++path[secondContour];
				path[next++] = rectLeft;
				path[next++] = centerY;
			}

			++path[secondContour];
			path[next++] = rectRight;
			path[next++] = centerY;
		}

		path[next++] = rectRight;
		path[next++] = rectBottom;

		return next;
	}
	case 228: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 3.1415);
		Fixed radius = scaledDistance(rectRight - centerX, rectBottom - centerY, 0x10000);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int32 endY;
		int16 secondContour;

		if (sinPart > centerX - rectLeft)
			sinPart = centerX - rectLeft;

		if (*mode == 1) {
			*path = 1;
			path[1] = 4;
		} else {
			*path = 2;
			path[1] = 3;
		}

		path[2] = 0;
		path[3] = rectLeft;
		path[4] = centerY;
		next = 5;

		if (*mode != 1) {
			path[5] = rectLeft;
			path[6] = rectTop;
			next = 7;

			if (rectTop < centerY - cosPart) {
				next = 9;
				++path[1];
				path[7] = centerX;
				path[8] = rectTop;

				if (rectBottom < centerY - cosPart) {
					next = 11;
					++path[1];
					path[9] = centerX;
					path[10] = rectBottom;
				}
			}
		}

		path[next++] = sinPart + rectLeft;
		endY = centerY - cosPart;
		path[next++] = centerY - cosPart;

		if (*mode == 1) {
			path[next++] = rectRight - sinPart;
			path[next++] = endY;
			path[next++] = rectRight;
			path[next++] = centerY;

			return next;
		}

		secondContour = (int16)next;
		path[next++] = 3;
		path[next++] = 0;
		path[next++] = rectRight;
		path[next++] = centerY;
		path[next++] = rectRight - sinPart;
		path[next++] = endY;

		if (rectTop < endY) {
			if (rectBottom < endY) {
				++path[secondContour];
				path[next++] = centerX;
				path[next++] = rectBottom;
			}

			++path[secondContour];
			path[next++] = centerX;
			path[next++] = rectTop;
		}

		path[next++] = rectRight;
		path[next++] = rectTop;

		return next;
	}
	case 231: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width / 2, height, 0x10000);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);

		if (sinPart > centerX - rectLeft)
			sinPart = centerX - rectLeft;

		if (cosPart > height)
			cosPart = rectBottom - rectTop;

		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode == 1) {
			path[3] = centerX + sinPart;
			path[4] = cosPart + rectTop;
			path[5] = centerX;
			path[6] = rectTop;
			next = 7;
		} else {
			path[3] = centerX;
			path[4] = rectTop;
			path[5] = centerX + sinPart;
			path[6] = cosPart + rectTop;
			next = 7;

			if (rectBottom > cosPart) {
				path[1] += 2;
				path[7] = rectRight;
				path[8] = rectBottom;
				path[9] = rectLeft;
				next = 11;
				path[10] = rectBottom;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = cosPart + rectTop;

		return next;
	}
	case 232: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width, height / 2, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (cosPart > width)
			cosPart = rectRight - rectLeft;

		if (sinPart > centerY - rectTop)
			sinPart = centerY - rectTop;

		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode == 1) {
			path[3] = rectRight - cosPart;
			path[4] = centerY - sinPart;
			path[5] = rectRight;
			path[6] = centerY;
			next = 7;
		} else {
			path[3] = rectRight;
			path[4] = centerY;
			path[5] = rectRight - cosPart;
			path[6] = centerY - sinPart;
			next = 7;

			if (rectTop == centerY - sinPart) {
				path[1] += 2;
				path[7] = rectLeft;
				path[8] = rectTop;
				path[9] = rectLeft;
				path[10] = rectBottom;
				next = 11;
			}
		}

		path[next++] = rectRight - cosPart;
		path[next++] = centerY + sinPart;

		return next;
	}
	case 233: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width / 2, height, 0x10000);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);

		if (sinPart > centerX - rectLeft)
			sinPart = centerX - rectLeft;

		if (cosPart > height)
			cosPart = rectBottom - rectTop;

		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode == 1) {
			path[3] = centerX + sinPart;
			path[4] = rectBottom - cosPart;
			path[5] = centerX;
			path[6] = rectBottom;
			next = 7;
		} else {
			path[3] = centerX;
			path[4] = rectBottom;
			path[5] = centerX + sinPart;
			path[6] = rectBottom - cosPart;
			next = 7;

			if (rectBottom > cosPart) {
				next = 11;
				path[1] += 2;
				path[7] = rectRight;
				path[8] = rectTop;
				path[9] = rectLeft;
				path[10] = rectTop;
			}
		}

		path[next++] = centerX - sinPart;
		path[next++] = rectBottom - cosPart;

		return next;
	}
	case 234: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width, height / 2, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (cosPart > width)
			cosPart = rectRight - rectLeft;

		if (sinPart > centerY - rectTop)
			sinPart = centerY - rectTop;

		*path = 1;
		path[1] = 3;
		path[2] = 0;

		if (*mode == 1) {
			path[3] = cosPart + rectLeft;
			path[4] = centerY - sinPart;
			path[5] = rectLeft;
			path[6] = centerY;
			next = 7;
		} else {
			path[3] = rectLeft;
			path[4] = centerY;
			path[5] = cosPart + rectLeft;
			path[6] = centerY - sinPart;
			next = 7;

			if (rectTop == centerY - sinPart) {
				path[1] += 2;
				path[7] = rectRight;
				path[8] = rectTop;
				path[9] = rectRight;
				path[10] = rectBottom;
				next = 11;
			}
		}

		path[next++] = cosPart + rectLeft;
		path[next++] = centerY + sinPart;

		return next;
	}
	case 235: {
		int32 degrees = fixMul(percent, 5898240);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(centerX - rectLeft, centerY - rectTop, 0x10000);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		int32 leftX;

		if (cosPart > centerY - rectTop)
			cosPart = centerY - rectTop;

		if (sinPart > centerX - rectLeft)
			sinPart = centerX - rectLeft;

		if (*mode == 1) {
			*path = 2;
			path[1] = 3;
		} else {
			*path = 1;
			path[1] = 6;
		}

		path[2] = 0;

		if (*mode == 1) {
			path[3] = centerX + sinPart;
			path[4] = rectTop + cosPart;
			path[5] = centerX;
			path[6] = rectTop;
			path[7] = centerX - sinPart;
			path[8] = rectTop + cosPart;
			path[9] = 3;
			path[10] = 0;
			next = 11;
		} else {
			path[3] = centerX;
			path[4] = rectTop;
			next = 7;
			path[5] = centerX + sinPart;
			path[6] = rectTop + cosPart;

			if (degrees > 2949120) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = centerY;
			}

			path[next++] = centerX + sinPart;
			path[next++] = rectBottom - cosPart;
		}

		if (*mode == 1) {
			path[next++] = centerX - sinPart;
			path[next++] = rectBottom - cosPart;
			path[next++] = centerX;
			path[next++] = rectBottom;
			path[next++] = centerX + sinPart;
			path[next++] = rectBottom - cosPart;

			return next;
		}

		path[next++] = centerX;
		leftX = centerX - sinPart;
		path[next++] = rectBottom;
		path[next++] = leftX;
		path[next++] = rectBottom - cosPart;

		if (degrees > 2949120) {
			++path[1];
			path[next++] = rectLeft;
			path[next++] = centerY;
		}

		path[next++] = leftX;
		path[next++] = rectTop + cosPart;

		return next;
	}
	case 236: {
		int32 degrees = fixMul(percent, 5898240);
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(centerX - rectLeft, centerY - rectTop, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (sinPart > centerY - rectTop)
			sinPart = centerY - rectTop;

		if (cosPart > centerX - rectLeft)
			cosPart = centerX - rectLeft;

		if (*mode == 1) {
			*path = 2;
			path[1] = 3;
			path[2] = 0;
			path[3] = cosPart + rectLeft;
			path[4] = centerY - sinPart;
			path[5] = rectLeft;
			path[6] = centerY;
			path[7] = cosPart + rectLeft;
			path[8] = centerY + sinPart;
			path[9] = 3;
			path[10] = 0;
			path[11] = rectRight - cosPart;
			path[12] = centerY - sinPart;
			path[13] = rectRight;
			path[14] = centerY;
			path[15] = rectRight - cosPart;
			path[16] = centerY + sinPart;

			return 17;
		}

		*path = 1;
		path[1] = 6;
		path[2] = 0;
		path[3] = rectLeft;
		path[4] = centerY;
		path[5] = cosPart + rectLeft;
		path[6] = centerY - sinPart;
		next = 7;

		if (degrees > 2949120) {
			next = 9;
			++path[1];
			path[7] = centerX;
			path[8] = rectTop;
		}

		path[next++] = rectRight - cosPart;
		path[next++] = centerY - sinPart;
		path[next++] = rectRight;
		path[next++] = centerY;
		path[next++] = rectRight - cosPart;
		path[next++] = centerY + sinPart;

		if (degrees > 2949120) {
			++path[1];
			path[next++] = centerX;
			path[next++] = rectBottom;
		}

		path[next++] = cosPart + rectLeft;
		path[next++] = centerY + sinPart;

		return next;
	}
	case 241: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (sinPart > height)
			sinPart = rectBottom - rectTop;

		if (cosPart > width)
			cosPart = rectRight - rectLeft;

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = rectLeft;
		path[4] = rectTop;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectRight;
			path[6] = rectTop;

			if (cosPart < width) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = rectBottom;
			}
		}

		path[next++] = cosPart + rectLeft;
		path[next++] = sinPart + rectTop;

		return next;
	}
	case 242: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (sinPart > height)
			sinPart = rectBottom - rectTop;

		if (cosPart > width)
			cosPart = rectRight - rectLeft;

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = rectLeft;
		path[4] = rectBottom;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectRight;
			path[6] = rectBottom;

			if (cosPart < width) {
				next = 9;
				++path[1];
				path[7] = rectRight;
				path[8] = rectTop;
			}
		}

		path[next++] = cosPart + rectLeft;
		path[next++] = rectBottom - sinPart;

		return next;
	}
	case 243: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (sinPart > height)
			sinPart = rectBottom - rectTop;

		if (cosPart > width)
			cosPart = rectRight - rectLeft;

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = rectRight;
		path[4] = rectBottom;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectLeft;
			path[6] = rectBottom;

			if (cosPart < width) {
				next = 9;
				++path[1];
				path[7] = rectLeft;
				path[8] = rectTop;
			}
		}

		path[next++] = rectRight - cosPart;
		path[next++] = rectBottom - sinPart;

		return next;
	}
	case 244: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 1.57075);
		Fixed radius = scaledDistance(width, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (sinPart > height)
			sinPart = rectBottom - rectTop;

		if (cosPart > width)
			cosPart = rectRight - rectLeft;

		next = 5;
		*path = 1;
		path[1] = 2;
		path[2] = 0;
		path[3] = rectRight;
		path[4] = rectTop;

		if (*mode != 1) {
			next = 7;
			++path[1];
			path[5] = rectLeft;
			path[6] = rectTop;

			if (cosPart < width) {
				next = 9;
				++path[1];
				path[7] = rectLeft;
				path[8] = rectBottom;
			}
		}

		path[next++] = rectRight - cosPart;
		path[next++] = sinPart + rectTop;

		return next;
	}
	case 245: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 0.785375);
		Fixed radius = scaledDistance(width, height, 0x10000);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);

		if (sinPart > height)
			sinPart = rectBottom - rectTop;

		if (cosPart > width)
			cosPart = rectRight - rectLeft;

		*path = 2;

		if (*mode == 1)
			path[1] = 2;
		else
			path[1] = 3;

		path[2] = 0;
		path[3] = rectRight;
		next = 5;
		path[4] = rectBottom;

		if (*mode != 1) {
			path[5] = rectLeft;
			path[6] = rectBottom;
			next = 7;
		}

		if (sinPart >= height) {
			path[next++] = rectLeft;
			path[next++] = rectTop;
		} else {
			path[next++] = rectRight - cosPart;
			path[next++] = rectBottom - sinPart;
		}

		if (*mode == 1)
			path[next] = 2;
		else
			path[next] = 3;

		path[next + 1] = 0;
		next += 2;
		path[next++] = rectLeft;
		path[next++] = rectTop;

		if (*mode != 1) {
			path[next++] = rectRight;
			path[next++] = rectTop;
		}

		if (sinPart < height) {
			path[next++] = cosPart + rectLeft;
			path[next++] = sinPart + rectTop;
		}

		path[next++] = rectRight;
		path[next++] = rectBottom;

		return next;
	}
	case 246: {
		double percentValue = fix2Double(percent);
		int32 angle = x2Fix(percentValue * 0.785375);
		Fixed radius = scaledDistance(width, height, 81920);
		Fixed cosUnit = frac2Fix(fracCos(angle));
		Fixed cosPart = fixMul(radius, cosUnit);
		Fixed sinUnit = frac2Fix(fracSin(angle));
		Fixed sinPart = fixMul(radius, sinUnit);

		if (height < cosPart)
			cosPart = rectBottom - rectTop;

		if (width < sinPart)
			sinPart = rectRight - rectLeft;

		*path = 2;

		if (*mode == 1)
			path[1] = 2;
		else
			path[1] = 3;

		path[2] = 0;
		path[3] = rectLeft;
		next = 5;
		path[4] = rectBottom;

		if (*mode != 1) {
			path[5] = rectLeft;
			path[6] = rectTop;
			next = 7;
		}

		if (width <= sinPart) {
			path[next++] = rectRight;
			path[next++] = rectTop;
		} else {
			path[next++] = sinPart + rectLeft;
			path[next++] = rectBottom - cosPart;
		}

		if (*mode == 1)
			path[next] = 2;
		else
			path[next] = 3;

		path[next + 1] = 0;
		next += 2;
		path[next++] = rectRight;
		path[next++] = rectTop;

		if (*mode != 1) {
			path[next++] = rectRight;
			path[next++] = rectBottom;
		}

		if (width <= sinPart) {
			path[next++] = rectLeft;
			path[next++] = rectBottom;

			return next;
		}

		path[next++] = rectRight - sinPart;
		path[next++] = cosPart + rectTop;

		return next;
	}
	case 251: {
		int32 inset = centerX - rectLeft;
		Fixed reach = fixMul(centerX - rectLeft + height, percent);
		int32 endY;

		if (height < reach) {
			inset = rectTop - rectBottom + reach;
			reach = rectBottom - rectTop;
		}

		if (*mode == 1) {
			*path = 2;
			path[1] = 2;
		} else {
			*path = 1;
			path[1] = 3;
		}

		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = rectLeft;
			path[4] = rectTop;
			next = 5;
		}

		path[next++] = rectRight;
		path[next++] = rectTop;

		if (rectBottom - reach == rectTop) {
			if (*mode != 1)
				++path[1];

			path[next++] = inset + centerX;
			path[next++] = rectBottom;

			if (*mode == 1) {
				path[next++] = 2;
				path[next++] = 0;
			}

			endY = rectBottom;
			path[next++] = centerX - inset;
		} else {
			if (*mode == 1) {
				path[next++] = centerX;
				path[next++] = reach + rectTop;
				path[next++] = 2;
				path[next++] = 0;
			}

			path[next++] = centerX;
			endY = reach + rectTop;
		}

		path[next++] = endY;

		if (*mode != 1)
			return next;

		path[next++] = rectLeft;
		path[next++] = rectTop;

		return next;
	}
	case 252: {
		int32 inset = centerY - rectTop;
		Fixed reach = fixMul(centerY - rectTop + width, percent);
		int32 endY = centerY;

		if (reach > width) {
			inset = rectLeft - rectRight + reach;
			reach = rectRight - rectLeft;
		}

		if (*mode == 1) {
			*path = 2;
			path[1] = 2;
		} else {
			*path = 1;
			path[1] = 3;
		}

		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = rectLeft;
			path[4] = rectTop;
			next = 5;
		}

		path[next++] = rectLeft;
		path[next++] = rectBottom;

		if (reach == width) {
			if (*mode != 1)
				++path[1];

			path[next++] = rectRight;
			path[next++] = centerY + inset;

			if (*mode == 1) {
				path[next++] = 2;
				path[next++] = 0;
			}

			endY = centerY - inset;
			path[next++] = rectRight;
		} else {
			if (*mode == 1) {
				path[next++] = reach + rectLeft;
				path[next++] = centerY;
				path[next++] = 2;
				path[next++] = 0;
			}

			path[next++] = reach + rectLeft;
		}

		path[next++] = endY;

		if (*mode != 1)
			return next;

		path[next++] = rectLeft;
		path[next++] = rectTop;

		return next;
	}
	case 253: {
		int32 inset = centerX - rectLeft;
		Fixed reach = fixMul(centerX - rectLeft + height, percent);
		int32 endY;

		if (reach > height) {
			inset = rectTop - rectBottom + reach;
			reach = rectBottom - rectTop;
		}

		if (*mode == 1) {
			*path = 2;
			path[1] = 2;
		} else {
			*path = 1;
			path[1] = 3;
		}

		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = rectLeft;
			path[4] = rectBottom;
			next = 5;
		}

		path[next++] = rectRight;
		path[next++] = rectBottom;

		if (reach == height) {
			if (*mode != 1)
				++path[1];

			path[next++] = centerX + inset;
			path[next++] = rectTop;

			if (*mode == 1) {
				path[next++] = 2;
				path[next++] = 0;
			}

			endY = rectTop;
			path[next++] = centerX - inset;
		} else {
			if (*mode == 1) {
				path[next++] = centerX;
				path[next++] = rectBottom - reach;
				path[next++] = 2;
				path[next++] = 0;
			}

			path[next++] = centerX;
			endY = rectBottom - reach;
		}

		path[next++] = endY;

		if (*mode != 1)
			return next;

		path[next++] = rectLeft;
		path[next++] = rectBottom;

		return next;
	}
	case 254: {
		int32 inset = centerY - rectTop;
		Fixed reach = fixMul(centerY - rectTop + width, percent);
		int32 endY = centerY;
		int32 lineX;

		if (reach > width) {
			inset = rectLeft - rectRight + reach;
			reach = rectRight - rectLeft;
		}

		if (*mode == 1) {
			*path = 2;
			path[1] = 2;
		} else {
			*path = 1;
			path[1] = 3;
		}

		path[2] = 0;
		next = 3;

		if (*mode != 1) {
			path[3] = rectRight;
			path[4] = rectTop;
			next = 5;
		}

		path[next++] = rectRight;
		path[next++] = rectBottom;
		lineX = rectRight - reach;

		if (rectLeft == rectRight - reach) {
			if (*mode != 1)
				++path[1];

			path[next++] = rectLeft;
			path[next++] = centerY + inset;

			if (*mode == 1) {
				path[next++] = 2;
				path[next++] = 0;
			}

			endY = centerY - inset;
			path[next++] = rectLeft;
		} else {
			if (*mode == 1) {
				path[next++] = lineX;
				path[next++] = centerY;
				path[next++] = 2;
				path[next++] = 0;
			}

			path[next++] = lineX;
		}

		path[next++] = endY;

		if (*mode != 1)
			return next;

		path[next++] = rectRight;
		path[next++] = rectTop;

		return next;
	}
	case 261: {
		int32 halfHeight = fixDiv(centerY - rectTop, 0x20000);
		Fixed halfWidth = fixMul(width, 0x20000);
		Fixed reach = fixMul(height + halfWidth, percent);
		int32 rightEnd = centerY - rectTop + rectRight - centerX;
		int32 bottomEnd = rightEnd + width;
		int32 leftEnd = centerY - rectTop + rightEnd + width;

		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfHeight;
		path[5] = centerX;
		path[6] = centerY + halfHeight;

		if (rectRight - centerX >= reach) {
			next = 9;
			path[7] = centerX + reach;
			path[8] = centerY;
		} else if (rightEnd >= reach) {
			int32 offset = reach - (rectRight - centerX);

			++path[1];
			next = 11;
			path[7] = rectRight;
			path[8] = offset + centerY;
			path[9] = rectRight;
			path[10] = centerY - offset;
		} else if (bottomEnd >= reach) {
			int32 edgeX = rectRight - (reach - rightEnd);

			path[1] += 3;
			path[7] = edgeX;
			path[8] = rectBottom;
			next = 15;
			path[9] = rectRight;
			path[10] = rectBottom;
			path[11] = rectRight;
			path[12] = rectTop;
			path[13] = edgeX;
			path[14] = rectTop;
		} else if (leftEnd >= reach) {
			int32 offset = reach - bottomEnd;

			path[1] += 5;
			path[7] = rectLeft;
			path[8] = rectBottom - offset;
			path[9] = rectLeft;
			path[10] = rectBottom;
			path[11] = rectRight;
			path[12] = rectBottom;
			path[13] = rectRight;
			next = 19;
			path[14] = rectTop;
			path[15] = rectLeft;
			path[16] = rectTop;
			path[17] = rectLeft;
			path[18] = rectTop + offset;
		} else {
			int32 edgeX = rectLeft + reach - leftEnd;

			path[1] += 7;
			path[7] = edgeX;
			path[8] = centerY;
			path[9] = rectLeft;
			path[10] = centerY;
			path[11] = rectLeft;
			path[12] = rectBottom;
			path[13] = rectRight;
			path[14] = rectBottom;
			path[15] = rectRight;
			path[16] = rectTop;
			path[17] = rectLeft;
			path[18] = rectTop;
			next = 23;
			path[19] = rectLeft;
			path[20] = centerY;
			path[21] = edgeX;
			path[22] = centerY;
		}

		if (*mode != 1)
			return next;

		if (path[1] < 4) {
			*mode = 2;

			return next;
		}

		{
			int32 lastX = path[next - 2];
			int32 lastY = path[next - 1];

			path[1] = 4;
			blockMove(path + 3, path + 5, 0x18u);
			path[3] = lastX;
			path[4] = lastY;
		}

		return next;
	}
	case 262: {
		int32 halfWidth = fixDiv(centerX - rectLeft, 0x20000);
		Fixed halfHeight = fixMul(height, 0x20000);
		Fixed reach = fixMul(width + halfHeight, percent);
		int32 topEnd = rectBottom - centerY - rectLeft + centerX;
		int32 rightEnd = topEnd + height;
		int32 bottomEnd = centerX + rightEnd - rectLeft;

		*path = 1;
		path[1] = 3;
		path[2] = 0;
		path[3] = centerX - halfWidth;
		path[4] = centerY;
		path[5] = centerX + halfWidth;
		path[6] = centerY;

		if (rectBottom - centerY >= reach) {
			next = 9;
			path[7] = centerX;
			path[8] = centerY - reach;
		} else if (topEnd >= reach) {
			int32 offset = reach - (rectBottom - centerY);

			++path[1];
			next = 11;
			path[7] = offset + centerX;
			path[8] = rectTop;
			path[9] = centerX - offset;
			path[10] = rectTop;
		} else if (rightEnd >= reach) {
			int32 edgeY = rectTop + reach - topEnd;

			path[1] += 3;
			path[7] = rectRight;
			path[8] = edgeY;
			next = 15;
			path[9] = rectRight;
			path[10] = rectTop;
			path[11] = rectLeft;
			path[12] = rectTop;
			path[13] = rectLeft;
			path[14] = edgeY;
		} else if (bottomEnd >= reach) {
			int32 offset = reach - rightEnd;

			path[1] += 5;
			path[7] = rectRight - offset;
			path[8] = rectBottom;
			path[9] = rectRight;
			path[10] = rectBottom;
			path[11] = rectRight;
			path[12] = rectTop;
			next = 19;
			path[13] = rectLeft;
			path[14] = rectTop;
			path[15] = rectLeft;
			path[16] = rectBottom;
			path[17] = rectLeft + offset;
			path[18] = rectBottom;
		} else {
			int32 edgeY = rectBottom - (reach - bottomEnd);

			path[1] += 7;
			path[7] = centerX;
			path[8] = edgeY;
			path[9] = centerX;
			path[10] = rectBottom;
			path[11] = rectRight;
			path[12] = rectBottom;
			path[13] = rectRight;
			path[14] = rectTop;
			path[15] = rectLeft;
			path[16] = rectTop;
			next = 23;
			path[17] = rectLeft;
			path[18] = rectBottom;
			path[19] = centerX;
			path[20] = rectBottom;
			path[21] = centerX;
			path[22] = edgeY;
		}

		if (*mode != 1)
			return next;

		if (path[1] < 4) {
			*mode = 2;

			return next;
		}

		{
			int32 lastX = path[next - 2];
			int32 lastY = path[next - 1];

			path[1] = 4;
			blockMove(path + 3, path + 5, 0x18u);
			path[3] = lastX;
			path[4] = lastY;
		}

		return next;
	}
	case 263: {
		int32 halfHeight = fixDiv(centerY - rectTop, 0x20000);
		int32 halfWidth = fixDiv(height, 0x20000);
		Fixed reach = fixMul(width + halfWidth, percent);
		int32 leftEnd = centerX - rectLeft;
		int32 bottomEnd = centerY + centerX - rectLeft - rectTop;
		int16 secondContour;

		*path = 2;
		path[1] = 1;
		path[2] = 0;
		path[3] = centerX;
		path[4] = centerY - halfHeight;

		if (leftEnd >= reach) {
			path[1] += 2;
			path[5] = centerX - reach;
			path[6] = rectTop;
			path[7] = centerX + reach;
			path[8] = rectTop;
			next = 9;
		} else if (bottomEnd >= reach) {
			int32 edgeY = rectTop + reach - leftEnd;

			path[1] += 4;
			path[5] = rectLeft;
			path[6] = edgeY;
			path[7] = rectLeft;
			path[8] = rectTop;
			path[9] = rectRight;
			path[10] = rectTop;
			next = 13;
			path[11] = rectRight;
			path[12] = edgeY;
		} else {
			int32 offset = reach - bottomEnd;

			path[1] += 6;
			path[5] = offset + rectLeft;
			path[6] = centerY;
			path[7] = rectLeft;
			path[8] = centerY;
			path[9] = rectLeft;
			path[10] = rectTop;
			path[11] = rectRight;
			path[12] = rectTop;
			next = 17;
			path[13] = rectRight;
			path[14] = centerY;
			path[15] = rectRight - offset;
			path[16] = centerY;
		}

		if (*mode == 1 && path[1] >= 3) {
			int32 lastX = path[next - 2];
			int32 lastY = path[next - 1];

			path[1] = 3;
			blockMove(path + 3, path + 5, 0x10u);
			path[3] = lastX;
			path[4] = lastY;
			next = 9;
		}

		secondContour = (int16)next;
		path[next++] = 1;
		path[next++] = 0;
		path[next++] = centerX;
		path[next++] = centerY + halfHeight;

		if (reach <= leftEnd) {
			path[secondContour] += 2;
			path[next++] = centerX + reach;
			path[next++] = rectBottom;
			path[next++] = centerX - reach;
			path[next++] = rectBottom;
		} else if (reach > bottomEnd) {
			path[secondContour] += 6;
			path[next++] = rectRight - (reach - bottomEnd);
			path[next++] = centerY;
			path[next++] = rectRight;
			path[next++] = centerY;
			path[next++] = rectRight;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = centerY;
			path[next++] = reach - bottomEnd + rectLeft;
			path[next++] = centerY;
		} else {
			int32 edgeY = rectBottom - (reach - leftEnd);

			path[secondContour] += 4;
			path[next++] = rectRight;
			path[next++] = edgeY;
			path[next++] = rectRight;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = edgeY;
		}

		if (*mode != 1 || path[secondContour] < 3)
			return next;

		{
			int32 lastX = path[next - 2];
			int32 lastY = path[next - 1];
			int16 headerIndex = (int16)(secondContour - 1);

			path[secondContour] = 3;
			blockMove(&path[headerIndex + 3], &path[headerIndex + 5], 0x10u);
			path[headerIndex + 3] = lastX;
			path[headerIndex + 4] = lastY;

			return headerIndex + 9;
		}
	}
	case 264: {
		int32 topEnd = centerY - rectTop;
		int32 halfHeight = fixDiv(centerY - rectTop, 0x20000);
		int32 halfWidth = fixDiv(width, 0x20000);
		Fixed reach = fixMul(height + halfWidth, percent);
		int32 rightEnd = centerX - rectLeft + centerY - rectTop;
		int16 secondContour;

		*path = 2;
		path[1] = 1;
		path[2] = 0;
		path[3] = centerX + halfHeight;
		path[4] = centerY;

		if (reach <= centerY - rectTop) {
			path[1] += 2;
			next = 9;
			path[5] = rectRight;
			path[6] = centerY - reach;
			path[7] = rectRight;
			path[8] = centerY + reach;
		} else if (reach <= rightEnd) {
			int32 edgeX = rectRight - (reach - topEnd);

			path[1] += 4;
			path[5] = edgeX;
			path[6] = rectTop;
			path[7] = rectRight;
			path[8] = rectTop;
			path[9] = rectRight;
			path[10] = rectBottom;
			path[11] = edgeX;
			path[12] = rectBottom;
			next = 13;
		} else {
			int32 offset = reach - rightEnd;

			path[1] += 6;
			path[5] = centerX;
			path[6] = offset + rectTop;
			path[7] = centerX;
			path[8] = rectTop;
			path[9] = rectRight;
			path[10] = rectTop;
			path[11] = rectRight;
			path[12] = rectBottom;
			path[13] = centerX;
			path[14] = rectBottom;
			next = 17;
			path[15] = centerX;
			path[16] = rectBottom - offset;
		}

		if (*mode == 1 && path[1] >= 3) {
			int32 lastX = path[next - 2];
			int32 lastY = path[next - 1];

			path[1] = 3;
			blockMove(path + 3, path + 5, 0x10u);
			path[3] = lastX;
			path[4] = lastY;
			next = 9;
		}

		secondContour = (int16)next;
		path[next++] = 1;
		path[next++] = 0;
		path[next++] = centerX - halfHeight;
		path[next++] = centerY;

		if (reach <= topEnd) {
			path[secondContour] += 2;
			path[next++] = rectLeft;
			path[next++] = centerY + reach;
			path[next++] = rectLeft;
			path[next++] = centerY - reach;
		} else if (reach <= rightEnd) {
			int32 edgeX = rectLeft + reach - topEnd;

			path[secondContour] += 4;
			path[next++] = edgeX;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = rectTop;
			path[next++] = edgeX;
			path[next++] = rectTop;
		} else {
			int32 offset = reach - rightEnd;

			path[secondContour] += 6;
			path[next++] = centerX;
			path[next++] = rectBottom - offset;
			path[next++] = centerX;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = rectBottom;
			path[next++] = rectLeft;
			path[next++] = rectTop;
			path[next++] = centerX;
			path[next++] = rectTop;
			path[next++] = centerX;
			path[next++] = offset + rectTop;
		}

		if (*mode == 1 && path[secondContour] >= 3) {
			int32 lastX = path[next - 2];
			int32 lastY = path[next - 1];
			int16 headerIndex = (int16)(secondContour - 1);

			path[secondContour] = 3;
			blockMove(&path[headerIndex + 3], &path[headerIndex + 5], 0x10u);
			next = headerIndex + 9;
			path[headerIndex + 3] = lastX;
			path[headerIndex + 4] = lastY;
		}

		return next;
	}
	default:
		return 0;
	}
}

} // End of namespace SmpteWipes

} // End of namespace QuickTimeModern
