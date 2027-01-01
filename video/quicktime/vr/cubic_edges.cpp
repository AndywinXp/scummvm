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

// The corners and the gradients are worked out in doubles and stored as floats, in the order that
// the original did.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/vr/cubic_raster.h"
#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

// The last pixel of a face is at its size less one, and the polygon ends just before it.
const float kLastPixelOffset = 0.99993896484375f;

// The longest piece of a run that a gradient allows.
const float kLongestRun = 32767.0f;
const float kRootCoefficient0 = 0.31364736f;
const float kRootCoefficient1 = 1.7967751f;
const float kRootCoefficient2 = 2.6808033f;
const float kRootCoefficient3 = 2.453459f;
const float kRootCoefficient4 = 0.88494319f;
const float kNegativeWeight = 100.0f;

struct FixedPoint {
	int32 x;
	int32 y;
};

int32 add32(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

int32 sub32(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

int32 mul32(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

// Round to the nearest integer, half away from zero, through a float as the original did, and keep
// the low 32 bits.
int32 roundToInteger(double value) {
	float argument = (float)value;
	double rounded;

	if (!(argument >= 0.0f))
		rounded = (double)argument - (double)0.5f;
	else
		rounded = (double)argument + (double)0.5f;

	return ftol32(rounded);
}

// The edge from one corner to the next, oriented downwards; it covers the rows from the one at or
// below the upper corner to the one at or below the lower corner. A part shorter than 1/256 of a
// pixel is vertical.
bool initEdge(CubicEdge &edge, const FixedPoint &p0, const FixedPoint &p1, const CubicGradient &gradient) {
	const FixedPoint *upper = &p0;
	const FixedPoint *lower = &p1;
	int32 height = sub32(p1.y, p0.y);

	if (height == 0)
		return false;

	if (height < 0) {
		upper = &p1;
		lower = &p0;
		height = sub32(0, height);
	}

	edge.row = (int32)((uint32)add32(upper->y, 0xFFFF) >> 16);
	edge.endRow = (int32)((uint32)add32(lower->y, 0xFFFF) >> 16);
	if (edge.row == edge.endRow)
		return false;

	int32 subpixel = (int32)(((uint32)edge.row << 16) - (uint32)upper->y);

	if (height < 256) {
		edge.x = upper->x;
		edge.dx = 0;
		edge.du = 0;
		edge.dv = 0;
		edge.dw = 0;
	} else {
		edge.dx = cubicFixDiv16(sub32(lower->x, upper->x), height);
		edge.x = add32(upper->x, QuickTime::mulFixed16(subpixel, edge.dx));
		edge.du = add32(gradient.dudy, QuickTime::mulFixed16(gradient.dudx, edge.dx));
		edge.dv = add32(gradient.dvdy, QuickTime::mulFixed16(gradient.dvdx, edge.dx));
		edge.dw = add32(gradient.dwdy, QuickTime::mulFixed16(gradient.dwdx, edge.dx));
	}

	edge.u = add32(add32(gradient.u0, mul32(edge.row, gradient.dudy)), QuickTime::mulFixed16(gradient.dudx, edge.x));
	edge.v = add32(add32(gradient.v0, mul32(edge.row, gradient.dvdy)), QuickTime::mulFixed16(gradient.dvdx, edge.x));
	edge.w = add32(add32(gradient.w0, mul32(edge.row, gradient.dwdy)), QuickTime::mulFixed16(gradient.dwdx, edge.x));
	return true;
}

// The edges of a polygon, from its highest corner (the leftmost of the highest) around; the last
// corner joins the first.
int buildEdgeList(const FixedPoint *points, int count, const CubicGradient &gradient, CubicEdge *edges) {
	if (count == 0)
		return 0;

	int start = 0;
	int32 topY = 0x7FFFFFFF;

	for (int i = 0; i < count; i++) {
		if (points[i].y < topY || (points[i].y == topY && points[i].x < points[start].x)) {
			topY = points[i].y;
			start = i;
		}
	}

	int created = 0;
	int current = start;

	for (int i = 0; i < count; i++) {
		int next = current + 1 == count ? 0 : current + 1;

		if (initEdge(edges[created], points[current], points[next], gradient))
			created++;

		current = next;
	}

	return created;
}

// How long a run of pixels can be interpolated by a quadratic, from the gradient of the perspective
// division. A face seen straight on has no gradient and gets the longest run. The length is the
// cube root of 0.8 / (|gradient in x and y| * z^2), found as a power of two times a polynomial of
// the mantissa.
double spanLength(const float gradient[3]) {
	float x = gradient[0];
	float y = gradient[1];
	float z = gradient[2];

	if (!(z < 0.0f || z > 0.0f))
		return kLongestRun;

	double squaredLength = (double)x * x + (double)y * y;

	if (z < 0.0f)
		squaredLength = squaredLength + (double)z * z * kNegativeWeight;

	int exponent;
	double mantissa = frexp((double)0.8f / (sqrt(squaredLength) * z * z), &exponent);
	int remainder = exponent % 3;

	if (remainder > 0)
		remainder -= 3;

	exponent = (exponent - remainder) / 3;

	double scaled = ldexp(mantissa, remainder);
	double polynomial = kRootCoefficient3 - scaled * kRootCoefficient4;

	polynomial = (polynomial * scaled - kRootCoefficient2) * scaled;
	polynomial = (polynomial + kRootCoefficient1) * scaled + kRootCoefficient0;
	double result = ldexp(polynomial, exponent);

	if (z < 0.0f)
		result = result / (1.0 - result * z);

	if (result > kLongestRun)
		return kLongestRun;

	return result;
}

// The gradients of u, v and w come from the inverse of the matrix that maps the picture to the
// face. They are scaled by a power of two so that the largest of them fits 16.16 with room, and w
// by 256 more.
void setupGradient(const CubicMatrix &projection, CubicFaceSetup &setup) {
	CubicMatrix inverse;

	for (int i = 0; i < 9; i++)
		inverse.m[i] = 0.0f;

	cubicInvert(projection, inverse);

	double largestPosition = 0.0;
	float largestDenominator = 0.0f;

	for (int row = 0; row < 3; row++) {
		double magnitude = fabs((double)inverse.m[3 * row]);

		if (cubicLess(largestPosition, magnitude))
			largestPosition = (float)magnitude;

		magnitude = fabs((double)inverse.m[3 * row + 1]);
		if (cubicLess(largestPosition, magnitude))
			largestPosition = (float)magnitude;

		magnitude = fabs((double)inverse.m[3 * row + 2]);
		if (magnitude > (double)largestDenominator)
			largestDenominator = (float)magnitude;
	}

	if (cubicLess(largestPosition, (double)largestDenominator * 256.0))
		largestPosition = (float)((double)largestDenominator * 256.0);

	int exponent = -1;

	frexp(largestPosition, &exponent);

	float scale = 65536.0f;

	if (exponent > 14)
		scale = (float)ldexp(65536.0, 14 - exponent);
	else if (exponent < 0)
		scale = (float)ldexp(65536.0, 12 - exponent);

	float denominatorScale = (float)((double)scale * 256.0);
	CubicGradient &g = setup.gradient;

	g.dudx = roundToInteger((double)(float)((double)inverse.m[0] * (double)scale));
	g.dvdx = roundToInteger((double)(float)((double)inverse.m[1] * (double)scale));
	g.dwdx = roundToInteger((double)(float)((double)inverse.m[2] * (double)denominatorScale));
	g.dudy = roundToInteger((double)(float)((double)inverse.m[3] * (double)scale));
	g.dvdy = roundToInteger((double)(float)((double)inverse.m[4] * (double)scale));
	g.dwdy = roundToInteger((double)(float)((double)inverse.m[5] * (double)denominatorScale));
	g.u0 = roundToInteger((double)(float)((double)inverse.m[6] * (double)scale));
	g.v0 = roundToInteger((double)(float)((double)inverse.m[7] * (double)scale));
	g.w0 = roundToInteger((double)(float)((double)inverse.m[8] * (double)denominatorScale));

	float alongX[3] = {inverse.m[0], inverse.m[1], inverse.m[2]};

	setup.spanScale = ftol32(spanLength(alongX) * 65536.0);
}

} // End of anonymous namespace

double cubicSpanLength(float dx, float dy, float dz) {
	float gradient[3] = {dx, dy, dz};

	return spanLength(gradient);
}

int cubicBuildEdges(const CubicTexture &texture, const CubicMatrix &projection, int width, int height, int owner, CubicFaceSetup &setup, CubicEdge *edges) {
	CubicVertex vertices[kCubicMaxVertices];
	FixedPoint points[kCubicMaxVertices];
	float corners[kCubicFaceCorners][2];

	// The corners of the face: the top left, the bottom left, the bottom right and the top right.
	corners[0][0] = 0.0f;
	corners[0][1] = 0.0f;
	corners[1][0] = 0.0f;
	corners[1][1] = (float)((double)texture.height - (double)kLastPixelOffset);
	corners[2][0] = (float)((double)texture.width - (double)kLastPixelOffset);
	corners[2][1] = (float)((double)texture.height - (double)kLastPixelOffset);
	corners[3][0] = (float)((double)texture.width - (double)kLastPixelOffset);
	corners[3][1] = 0.0f;

	int count = kCubicFaceCorners;

	// A corner is multiplied by the matrix as the row vector (x, y, 1).
	for (int i = 0; i < count; i++) {
		double x = corners[i][0];
		double y = corners[i][1];

		vertices[i].x = (float)((double)projection.m[0] * x + y * (double)projection.m[3] + (double)projection.m[6]);
		vertices[i].y = (float)((double)projection.m[4] * y + (double)projection.m[1] * x + (double)projection.m[7]);
		vertices[i].w = (float)((double)projection.m[2] * x + y * (double)projection.m[5] + (double)projection.m[8]);
	}

	cubicClipPolygon(vertices, count, width, height);
	if (count < 3)
		return 0;

	setupGradient(projection, setup);

	for (int i = 0; i < count; i++) {
		float x = (float)((double)vertices[i].x / (double)vertices[i].w);
		float y = (float)((double)vertices[i].y / (double)vertices[i].w);

		points[i].x = ftol32((double)x * 65536.0 + 0.5);
		points[i].y = ftol32((double)y * 65536.0 + 0.5);
	}

	int created = buildEdgeList(points, count, setup.gradient, edges);

	for (int i = 0; i < created; i++)
		edges[i].owner = owner;

	return created;
}

} // End of namespace QuickTimeVr
