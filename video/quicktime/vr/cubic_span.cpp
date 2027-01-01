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

// The positions are integers of 32 bits that wrap, and the lengths that divide a run are worked out
// in doubles.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/vr/cubic_raster.h"
#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

const int32 kReciprocalOne = 0x1000000;

// The longest run that is interpolated in one piece, and the shortest that is worth it.
const int32 kLongestSegment = 512;
const int32 kShortestSegment = 5;

int32 add32(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

int32 sub32(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

int32 mul32(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

// Prepare the next piece of a run: how long it is, where it ends, and the differences of the
// quadratic that fits its start, its middle and its end. A run that is too short is not cut; the
// pixels that are left are handed to the kernel one by one and nothing is left in the state.
bool nextSegment(CubicSpan &s) {
	int32 estimate = QuickTime::mulFixed30(s.spanScale, s.w) >> 10;

	s.segmentLength = estimate < 0 ? sub32(0, estimate) : estimate;

	int32 pixelsLeft = s.pixelsLeft;
	if (s.segmentLength <= pixelsLeft) {
		if (s.segmentLength < kShortestSegment) {
			s.segmentLength = pixelsLeft;
			s.pixelsLeft = 0;
			return false;
		}
	} else {
		s.segmentLength = pixelsLeft;
		if (pixelsLeft < kShortestSegment) {
			s.pixelsLeft = 0;
			return false;
		}
	}

	if (s.segmentLength > kLongestSegment)
		s.segmentLength = kLongestSegment;

	int32 length = s.segmentLength;
	int32 weightSpan = mul32(length, s.dwdx);
	int32 weightMiddle = add32(s.w, weightSpan >> 1);
	int32 weightEnd = add32(s.w, weightSpan);
	int32 uSpan = mul32(length, s.dudx);
	int32 vSpan = mul32(length, s.dvdx);

	s.pixelsLeft = pixelsLeft - length;

	int32 middleU = add32(s.bias, cubicFixDiv24(add32(s.u, uSpan >> 1), weightMiddle));
	int32 endU = add32(s.bias, cubicFixDiv24(add32(s.u, uSpan), weightEnd));
	int32 middleV = add32(s.bias, cubicFixDiv24(add32(s.v, vSpan >> 1), weightMiddle));
	int32 endV = add32(cubicFixDiv24(add32(s.v, vSpan), weightEnd), s.bias);

	s.segmentEndU = endU;
	s.segmentEndV = endV;

	int32 startU = s.segmentStartU;
	int32 startV = s.segmentStartV;

	// The second difference is (end + start - 2 * middle) * 512 / length^2 and the first (4 *
	// middle - 3 * start - end) * 128 / length plus half the second.
	double secondScale = 512.0 / (double)mul32(length, length);
	float firstScale = (float)(128.0 / (double)length);

	s.secondDifferenceU = ftol32((double)add32(endU, sub32(startU, mul32(2, middleU))) * secondScale);
	s.secondDifferenceV = ftol32((double)add32(endV, sub32(startV, mul32(2, middleV))) * secondScale);
	s.firstDifferenceU = ftol32((double)sub32(sub32(mul32(4, middleU), mul32(3, startU)), endU) * firstScale + (double)s.secondDifferenceU * 0.5);
	s.firstDifferenceV = ftol32((double)sub32(sub32(mul32(4, middleV), mul32(3, startV)), endV) * firstScale + (double)s.secondDifferenceV * 0.5);

	s.u = add32(uSpan, s.u);
	s.v = add32(vSpan, s.v);
	s.w = add32(weightSpan, s.w);
	return true;
}

// The blends read the memory as the original did, whatever the host: a 16-bit pixel is the little
// endian word of its two bytes. A weight is in sixteenths.

// Two pixels of a row, each with its channels spread apart to leave room for the weights, weighted
// and added: sixteen times the mean, in the spread form.
uint32 mixRow555(uint32 left, uint32 right, uint32 weightX) {
	uint32 spreadLeft = (left | (left << 16)) & 0x3E07C1Fu;
	uint32 spreadRight = (right | (right << 16)) & 0x3E07C1Fu;

	return ((spreadLeft * (16 - weightX) + spreadRight * weightX) & 0x3F07E1F8u) >> 3;
}

uint32 mixRow565(uint32 left, uint32 right, uint32 weightX) {
	uint32 spreadLeft = (left | (left << 16)) & 0x7E0F81Fu;
	uint32 spreadRight = (right | (right << 16)) & 0x7E0F81Fu;

	return ((spreadLeft * (16 - weightX) + spreadRight * weightX) & 0x7F0FC1F8u) >> 3;
}

// The words of 5-5-5 bits that are stored with the high byte first: the two bytes are read as the
// little endian word that a processor makes of them.
uint32 mixRow555BigEndian(uint32 left, uint32 right, uint32 weightX) {
	uint32 spreadLeft = ((left << 14) | (left >> 2)) & 0x7C0F81Fu;
	uint32 spreadRight = ((right << 14) | (right >> 2)) & 0x7C0F81Fu;

	return ((spreadLeft * (16 - weightX) + spreadRight * weightX) & 0x7E0FC1F8u) >> 3;
}

// Four pixels of a layout with the red, green and blue in a word of 16 bits, by the weights of the
// sides: the pixel at the point, the one to its right and the two below. The row below is not read
// when it has no weight.
uint32 blend555(uint32 weightX, uint32 weightY, const byte *pixels, int rowBytes) {
	uint32 lowerLeft = 0;
	uint32 lowerRight = 0;

	if (weightY != 0) {
		lowerLeft = READ_LE_UINT16(pixels + rowBytes);
		lowerRight = READ_LE_UINT16(pixels + rowBytes + 2);
	}

	uint32 upper = mixRow555(READ_LE_UINT16(pixels), READ_LE_UINT16(pixels + 2), weightX);
	uint32 lower = mixRow555(lowerLeft, lowerRight, weightX);
	uint32 result = ((weightY * lower + (16 - weightY) * upper + 33570832u) & 0x7C0F83E0u) >> 5;

	return (result >> 16) | result;
}

uint32 blend565(uint32 weightX, uint32 weightY, const byte *pixels, int rowBytes) {
	uint32 lowerLeft = 0;
	uint32 lowerRight = 0;

	if (weightY != 0) {
		lowerLeft = READ_LE_UINT16(pixels + rowBytes);
		lowerRight = READ_LE_UINT16(pixels + rowBytes + 2);
	}

	uint32 upper = mixRow565(READ_LE_UINT16(pixels), READ_LE_UINT16(pixels + 2), weightX);
	uint32 lower = mixRow565(lowerLeft, lowerRight, weightX);
	uint32 result = ((weightY * lower + (16 - weightY) * upper + 33587216u) & 0xFC1F03FFu) >> 5;

	return (result >> 16) | result;
}

uint32 blend555BigEndian(uint32 weightX, uint32 weightY, const byte *pixels, int rowBytes) {
	uint32 lowerLeft = 0;
	uint32 lowerRight = 0;

	if (weightY != 0) {
		lowerLeft = READ_LE_UINT16(pixels + rowBytes);
		lowerRight = READ_LE_UINT16(pixels + rowBytes + 2);
	}

	uint32 upper = mixRow555BigEndian(READ_LE_UINT16(pixels), READ_LE_UINT16(pixels + 2), weightX);
	uint32 lower = mixRow555BigEndian(lowerLeft, lowerRight, weightX);
	uint32 result = ((weightY * lower + (16 - weightY) * upper + 67141648u) & 0xF81F03E7u) >> 3;

	return (result >> 16) | result;
}

void blend24(uint32 weightX, uint32 weightY, const byte *pixels, int rowBytes, byte *dest) {
	for (int channel = 0; channel < 3; channel++) {
		uint32 upper = (16 - weightX) * pixels[channel] + weightX * pixels[channel + 3];
		uint32 lower = 0;

		if (weightY != 0)
			lower = (16 - weightX) * pixels[rowBytes + channel] + weightX * pixels[rowBytes + channel + 3];

		dest[channel] = (byte)((weightY * lower + (16 - weightY) * upper + 128) >> 8);
	}
}

// The bytes 0 and 2 of two pixels, or the ones above them when they come shifted down, weighted:
// sixteen times the mean, in two lanes of 16 bits.
uint32 mixBytes(uint32 left, uint32 right, uint32 weightX) {
	return weightX * (right & 0xFF00FFu) + (16 - weightX) * (left & 0xFF00FFu);
}

// Four bytes of a pixel, each blended on its own: the even bytes of the word are weighted together,
// and the odd ones.
uint32 blend32(uint32 weightX, uint32 weightY, const byte *pixels, int rowBytes) {
	uint32 upperLeft = READ_LE_UINT32(pixels);
	uint32 upperRight = READ_LE_UINT32(pixels + 4);
	const byte *lowerRightPixel = pixels + 4;

	if (weightY != 0)
		lowerRightPixel += rowBytes;

	uint32 lowerRight = READ_LE_UINT32(lowerRightPixel);
	uint32 lowerLeft = READ_LE_UINT32(lowerRightPixel - 4);
	uint32 upperEven = mixBytes(upperLeft, upperRight, weightX);
	uint32 lowerEven = mixBytes(lowerLeft, lowerRight, weightX);
	uint32 upperOdd = mixBytes(upperLeft >> 8, upperRight >> 8, weightX);
	uint32 lowerOdd = mixBytes(lowerLeft >> 8, lowerRight >> 8, weightX);
	uint32 evenBytes = ((16 - weightY) * upperEven + weightY * lowerEven + 8388736u) >> 8;
	uint32 oddBytes = (16 - weightY) * upperOdd + weightY * lowerOdd + 8388736u;

	return (evenBytes & 0xFF00FFu) | (oddBytes & 0xFF00FF00u);
}

// The pixel of a face at a position, kept inside the memory of the face. A blend reads the pixel
// after it, so the last row and column of the picture are the last that it starts at.
const byte *texelAt(const CubicSpan &s, const CubicKernel &kernel, int32 column, int32 row) {
	int32 lastColumn = kernel.blend ? s.textureWidth - 1 : s.textureWidth;
	int32 lastRow = kernel.blend ? s.textureHeight - 1 : s.textureHeight;

	column = CLIP<int32>(column, 0, lastColumn);
	row = CLIP<int32>(row, 0, lastRow);
	return s.source + (intptr)row * s.rowBytes + (intptr)column * kernel.bytes;
}

// Put the pixel at a position of the face into the picture: the nearest one, or the blend of four
// with the weights from the bits below the position.
void putPixel(const CubicSpan &s, const CubicKernel &kernel, byte *dest, int32 column, int32 row, uint32 weightX, uint32 weightY) {
	const byte *texel = texelAt(s, kernel, column, row);

	if (!kernel.blend) {
		for (int i = 0; i < kernel.bytes; i++)
			dest[i] = texel[i];

		return;
	}

	switch (kernel.kind) {
	case kPixelRgb555Le:
		WRITE_LE_UINT16(dest, (uint16)blend555(weightX, weightY, texel, s.rowBytes));
		break;

	case kPixelRgb565Le:
		WRITE_LE_UINT16(dest, (uint16)blend565(weightX, weightY, texel, s.rowBytes));
		break;

	case kPixelRgb555Be:
		WRITE_LE_UINT16(dest, (uint16)blend555BigEndian(weightX, weightY, texel, s.rowBytes));
		break;

	case kPixelRgb24:
	case kPixelBgr24:
		blend24(weightX, weightY, texel, s.rowBytes, dest);
		break;

	default:
		WRITE_LE_UINT32(dest, blend32(weightX, weightY, texel, s.rowBytes));
		break;
	}
}

} // End of anonymous namespace

bool cubicChooseKernel(PixelKind kind, CubicSampling sampling, CubicKernel &kernel) {
	kernel.kind = kind;
	kernel.bytes = bytesPerPixel(kind);
	kernel.blend = sampling == kSamplingBilinear && kernel.bytes > 1;
	kernel.bias = 0x8000;

	switch (kind) {
	case kPixelIndexed8:
		return true;

	case kPixelRgb555Le:
	case kPixelRgb565Le:
	case kPixelRgb555Be:
	case kPixelRgb24:
	case kPixelBgr24:
	case kPixelBgra32:
	case kPixelRgba32:
		break;

	case kPixelArgb32:
	case kPixelAbgr32:
		// The kernel that the highest quality asks for is missing for these layouts.
		if (sampling == kSamplingNearestHigh)
			return false;

		break;

	default:
		return false;
	}

	if (sampling == kSamplingBilinear)
		kernel.bias = 2048;
	else if (sampling == kSamplingNearestHigh)
		kernel.bias = 512;

	return true;
}

void cubicDrawSpan(const CubicKernel &kernel, CubicSpan &s) {
	if (s.pixelsLeft <= 0)
		return;

	byte *dest = s.dest;
	int32 reciprocal = cubicFixDiv24(kReciprocalOne, s.w);
	int32 endU = add32(s.bias, cubicFixMul24(s.u, reciprocal));
	int32 endV = add32(s.bias, cubicFixMul24(s.v, reciprocal));

	// The first pixel of the run is placed exactly.
	putPixel(s, kernel, dest, endU >> 16, endV >> 16, (endU >> 12) & 0xF, (endV >> 12) & 0xF);
	dest += kernel.bytes;
	s.pixelsLeft--;

	while (s.pixelsLeft > 0) {
		s.segmentStartU = endU;
		s.segmentStartV = endV;

		if (nextSegment(s)) {
			// The positions of a piece are 14.14 numbers that a quadratic carries from its start to
			// its end.
			int32 firstDifferenceU = s.firstDifferenceU;
			int32 firstDifferenceV = s.firstDifferenceV;
			int32 positionU = endU >> 2;
			int32 positionV = endV >> 2;

			for (int32 i = 0; i < s.segmentLength; i++) {
				positionV = add32(positionV, firstDifferenceV >> 9);
				positionU = add32(positionU, firstDifferenceU >> 9);
				putPixel(s, kernel, dest, positionU >> 14, positionV >> 14, (positionU >> 10) & 0xF, (positionV >> 10) & 0xF);
				dest += kernel.bytes;
				firstDifferenceU = add32(firstDifferenceU, s.secondDifferenceU);
				firstDifferenceV = add32(firstDifferenceV, s.secondDifferenceV);
			}

			endU = s.segmentEndU;
			endV = s.segmentEndV;
		} else {
			// What is left is too short for a quadratic: every pixel is placed exactly.
			int32 u = s.u;
			int32 v = s.v;
			int32 w = s.w;

			for (int32 i = 0; i < s.segmentLength; i++) {
				w = add32(w, s.dwdx);
				u = add32(u, s.dudx);
				v = add32(v, s.dvdx);
				reciprocal = cubicFixDiv24(kReciprocalOne, w);
				endU = add32(cubicFixMul24(u, reciprocal), s.bias);
				endV = add32(cubicFixMul24(v, reciprocal), s.bias);
				putPixel(s, kernel, dest, endU >> 16, endV >> 16, (endU >> 12) & 0xF, (endV >> 12) & 0xF);
				dest += kernel.bytes;
			}

			s.u = u;
			s.v = v;
			s.w = w;
		}
	}
}

} // End of namespace QuickTimeVr
