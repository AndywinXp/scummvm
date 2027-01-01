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

// The corners are cut in doubles and stored as floats, in the order that the original did.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "common/util.h"

#include "video/quicktime/vr/cubic_raster.h"

namespace QuickTimeVr {

namespace {

// The sides that a corner is outside of: bit 0 left, 1 right, 2 above, 3 below, where a side is x =
// -w, x = w, y = -w and y = w.
void outcodes(const CubicVertex *vertices, int count, int &anyOutside, int &allOutside) {
	anyOutside = 0;
	allOutside = 15;

	for (int i = 0; i < count; i++) {
		double negatedW = -vertices[i].w;
		int left = negatedW > vertices[i].x;
		int right = vertices[i].x > (double)vertices[i].w;
		int above = negatedW > vertices[i].y;
		int below = vertices[i].y > (double)vertices[i].w;
		int code = left | (2 * (right | (2 * (above | (2 * below)))));

		anyOutside |= code;
		allOutside &= code;
	}
}

// Keep the part of the polygon that is on the inner side of one of the four sides: the distance of
// a corner is w + x, w - x, w + y or w - y.
void clipToSide(int side, int &count, const CubicVertex *source, CubicVertex *destination) {
	if (count < 3)
		return;

	double distance = 0.0;
	double previousDistance = 0.0;
	int previous = 0;
	int kept = 0;

	for (int step = 0; step <= count; step++) {
		int index = step == count ? 0 : step;

		switch (side) {
		case 0:
			distance = (double)source[index].w + (double)source[index].x;
			break;

		case 1:
			distance = (double)source[index].w - (double)source[index].x;
			break;

		case 2:
			distance = (double)source[index].w + (double)source[index].y;
			break;

		default:
			distance = (double)source[index].w - (double)source[index].y;
			break;
		}

		if (step != 0) {
			// A segment that crosses the side gives a corner on it.
			if ((previousDistance > 0.0 && cubicLess(distance, 0.0)) || (cubicLess(previousDistance, 0.0) && distance > 0.0)) {
				double parameter = distance / (distance - previousDistance);

				destination[kept].x = (float)(((double)source[previous].x - (double)source[index].x) * parameter + (double)source[index].x);
				destination[kept].y = (float)(((double)source[previous].y - (double)source[index].y) * parameter + (double)source[index].y);
				destination[kept].w = (float)(((double)source[previous].w - (double)source[index].w) * parameter + (double)source[index].w);
				kept++;
			}

			if (distance >= 0.0)
				destination[kept++] = source[index];
		}

		previousDistance = distance;
		previous = index;
	}

	count = kept;
}

} // End of anonymous namespace

void cubicClipPolygon(CubicVertex *vertices, int &count, int width, int height) {
	CubicVertex scratch[kCubicMaxVertices * 2];
	float halfWidth = (float)((double)width * 0.5);
	float halfHeight = (float)((double)height * 0.5);
	float centerX = (float)(0.0 + (double)halfWidth - 0.5);
	float centerY = (float)(0.0 + (double)halfHeight - 0.5);
	float inverseHalfWidth = (float)(1.0 / halfWidth);
	float inverseHalfHeight = (float)(1.0 / halfHeight);

	// The rectangle becomes the square from -1 to 1 around the origin.
	for (int i = 0; i < count; i++) {
		vertices[i].x = (float)(((double)vertices[i].x - (double)centerX * (double)vertices[i].w) * (double)inverseHalfWidth);
		vertices[i].y = (float)(((double)vertices[i].y - (double)centerY * (double)vertices[i].w) * (double)inverseHalfHeight);
	}

	int anyOutside;
	int allOutside;

	outcodes(vertices, count, anyOutside, allOutside);
	if (allOutside != 0) {
		count = 0;
		return;
	}

	if (anyOutside != 0) {
		// The two buffers take turns as the source of the next side.
		CubicVertex *from = vertices;
		CubicVertex *to = scratch;
		int sidesClipped = 0;

		for (int side = 0; side < 4; side++) {
			if (((1 << side) & anyOutside) == 0)
				continue;

			clipToSide(side, count, from, to);
			SWAP(from, to);
			if (count < 3) {
				count = 0;
				return;
			}

			sidesClipped++;
		}

		if (sidesClipped & 1) {
			for (int i = 0; i < count; i++)
				vertices[i] = scratch[i];
		}
	}

	for (int i = 0; i < count; i++) {
		double xOffset = (double)centerX * (double)vertices[i].w;
		double xScaled = (double)halfWidth * (double)vertices[i].x;

		vertices[i].x = (float)(xOffset + xScaled);
		vertices[i].y = (float)((double)centerY * (double)vertices[i].w + (double)halfHeight * (double)vertices[i].y);
	}
}

} // End of namespace QuickTimeVr
