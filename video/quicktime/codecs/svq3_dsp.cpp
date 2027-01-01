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

#include "video/quicktime/codecs/svq3_dsp.h"

#include "common/util.h"

namespace QuickTime {

namespace {

// One dimension of the 4x4 transform. The odd inputs are weighted 17 and 7, the even ones 13.
void transformLine(uint32 in0, uint32 in1, uint32 in2, uint32 in3, uint32 out[4]) {
	const uint32 evenSum = 13u * (in0 + in2);
	const uint32 evenDifference = 13u * (in0 - in2);
	const uint32 oddSum = 17u * in1 + 7u * in3;
	const uint32 oddDifference = 7u * in1 - 17u * in3;
	out[0] = oddSum + evenSum;
	out[1] = oddDifference + evenDifference;
	out[2] = evenDifference - oddDifference;
	out[3] = evenSum - oddSum;
}

byte clipToByte(int value) {
	return (byte)(value < 0 ? 0 : (value > 255 ? 255 : value));
}

// The weights of the pixels a, b (to the right), c (below) and d (below and to the right) at a
// third of a pixel from a.
struct ThirdWeights {
	uint8 a, b, c, d;
};

const ThirdWeights kThirdWeights[8] = {
	{4, 2, 0, 0}, {2, 4, 0, 0}, {4, 0, 2, 0}, {4, 3, 3, 2}, {3, 4, 2, 3}, {2, 0, 4, 0}, {3, 2, 4, 3}, {2, 3, 3, 4}
};

// How far the pixels of an edge move at every quantizer index.
const uint8 kDeblockStrength[32] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1,
	2, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5
};

// The pixels at the edge between p0 and q0 move towards each other by a part of the difference of
// the pixels around it.
void smoothEdge(byte *p0, byte *q0, int p1, int q1, int limit) {
	int correction = (p1 + 4 * ((int)*q0 - (int)*p0) - q1) / 8;
	if (correction > limit)
		correction = limit;
	else if (correction < -limit)
		correction = -limit;

	*p0 = clipToByte(*p0 + correction);
	*q0 = clipToByte(*q0 - correction);
}

} // End of anonymous namespace

void svq3InverseTransform(int32 *block) {
	for (int row = 0; row < 4; row++) {
		int32 *line = block + 4 * row;
		uint32 out[4];
		transformLine((uint32)line[0], (uint32)line[1], (uint32)line[2], (uint32)line[3], out);
		for (int i = 0; i < 4; i++)
			line[i] = (int32)out[i];
	}

	for (int column = 0; column < 4; column++) {
		uint32 out[4];
		transformLine((uint32)block[column], (uint32)block[4 + column], (uint32)block[8 + column], (uint32)block[12 + column], out);
		for (int i = 0; i < 4; i++)
			block[4 * i + column] = (int32)(out[i] + 0x80000u) >> 20;
	}
}

void svq3InverseTransformDc(int32 *block) {
	const int32 value = (int32)(169u * (uint32)block[0] + 0x80000u) >> 20;
	for (int i = 0; i < 16; i++)
		block[i] = value;
}

void svq3InverseChromaDc(const int32 *dc, int32 (*blocks)[16]) {
	const uint32 in0 = (uint32)dc[0];
	const uint32 in1 = (uint32)dc[1];
	const uint32 in2 = (uint32)dc[2];
	const uint32 in3 = (uint32)dc[3];
	blocks[0][0] = (int32)(in0 + in1 + in3 + in2) / 2;
	blocks[1][0] = (int32)(in0 + in2 - in3 - in1) / 2;
	blocks[2][0] = (int32)(in0 + in1 - in3 - in2) / 2;
	blocks[3][0] = (int32)(in0 + in3 - in2 - in1) / 2;
}

void svq3AddResidual(byte *dst, int stride, const int32 *residual) {
	for (int row = 0; row < 4; row++) {
		for (int column = 0; column < 4; column++) {
			const int32 delta = CLIP<int32>(residual[4 * row + column], -256, 256);
			dst[column] = clipToByte(dst[column] + delta);
		}

		dst += stride;
	}
}

Svq3Filter svq3FilterAt(int fractionX, int fractionY, int divisions) {
	if (divisions == 2) {
		if (fractionX)
			return fractionY ? kSvq3FilterHalfHV : kSvq3FilterHalfH;

		return fractionY ? kSvq3FilterHalfV : kSvq3FilterCopy;
	}

	static const Svq3Filter kThirds[3][3] = {
		{kSvq3FilterCopy, kSvq3FilterThird10, kSvq3FilterThird20},
		{kSvq3FilterThird01, kSvq3FilterThird11, kSvq3FilterThird21},
		{kSvq3FilterThird02, kSvq3FilterThird12, kSvq3FilterThird22}
	};

	return kThirds[fractionY][fractionX];
}

void svq3Interpolate(const byte *src, int srcStride, byte *dst, int dstStride, int width, int height, Svq3Filter filter) {
	if (filter == kSvq3FilterCopy) {
		for (int y = 0; y < height; y++)
			memcpy(dst + y * dstStride, src + y * srcStride, width);

		return;
	}

	if (filter <= kSvq3FilterHalfHV) {
		for (int y = 0; y < height; y++) {
			const byte *a = src + y * srcStride;
			const byte *c = a + srcStride;
			byte *out = dst + y * dstStride;
			for (int x = 0; x < width; x++) {
				if (filter == kSvq3FilterHalfH)
					out[x] = (byte)((a[x] + a[x + 1] + 1) >> 1);
				else if (filter == kSvq3FilterHalfV)
					out[x] = (byte)((a[x] + c[x] + 1) >> 1);
				else
					out[x] = (byte)((a[x] + a[x + 1] + c[x] + c[x + 1] + 2) >> 2);
			}
		}

		return;
	}

	const ThirdWeights &w = kThirdWeights[filter - kSvq3FilterThird10];
	const bool hasRight = w.b != 0;
	const bool hasBelow = w.c != 0;
	for (int y = 0; y < height; y++) {
		const byte *a = src + y * srcStride;
		const byte *c = a + srcStride;
		byte *out = dst + y * dstStride;
		if (hasRight && hasBelow) {
			for (int x = 0; x < width; x++)
				out[x] = (byte)((w.a * a[x] + w.b * a[x + 1] + w.c * c[x] + w.d * c[x + 1] + 6) / 12);
		} else if (hasRight) {
			for (int x = 0; x < width; x++)
				out[x] = (byte)((w.a * a[x] + w.b * a[x + 1] + 3) / 6);
		} else {
			for (int x = 0; x < width; x++)
				out[x] = (byte)((w.a * a[x] + w.c * c[x] + 3) / 6);
		}
	}
}

bool svq3PredictIntra4x4(byte *block, int stride, int mode, bool haveLeft, bool haveAbove) {
	const byte *above = block - stride;
	switch (mode) {
	case 0: {
		int dc = 128;
		if (!haveLeft) {
			if (haveAbove)
				dc = (above[0] + above[1] + above[2] + above[3] + 2) >> 2;
		} else if (!haveAbove) {
			dc = (block[-1] + block[stride - 1] + block[2 * stride - 1] + block[3 * stride - 1] + 2) >> 2;
		} else {
			dc = (above[0] + above[1] + above[2] + above[3] + block[-1] + block[stride - 1] + block[2 * stride - 1] + block[3 * stride - 1] + 4) >> 3;
		}

		for (int row = 0; row < 4; row++)
			memset(block + row * stride, dc, 4);

		return true;
	}
	case 1:
		if (!haveAbove)
			return false;

		for (int row = 0; row < 4; row++)
			memcpy(block + row * stride, above, 4);

		return true;
	case 2:
		if (!haveLeft)
			return false;

		for (int row = 0; row < 4; row++)
			memset(block + row * stride, block[row * stride - 1], 4);

		return true;
	case 3: {
		if (!haveLeft || !haveAbove)
			return false;

		// Every diagonal that runs from the top left to the bottom right has the weighted mean of
		// three neighbouring pixels of the border: the left column read upwards, the corner and
		// the top row.
		const int corner = above[-1];
		const int left0 = block[-1], left1 = block[stride - 1], left2 = block[2 * stride - 1], left3 = block[3 * stride - 1];
		const int top0 = above[0], top1 = above[1], top2 = above[2], top3 = above[3];
		const byte fromLeft3 = (byte)((left1 + left3 + 2 * left2 + 2) / 4);
		const byte fromLeft2 = (byte)((left0 + left2 + 2 * left1 + 2) / 4);
		const byte fromLeft1 = (byte)((corner + left1 + 2 * left0 + 2) / 4);
		const byte fromCorner = (byte)((top0 + left0 + 2 * corner + 2) / 4);
		const byte fromTop1 = (byte)((top1 + corner + 2 * top0 + 2) / 4);
		const byte fromTop2 = (byte)((top0 + top2 + 2 * top1 + 2) / 4);
		const byte fromTop3 = (byte)((top1 + top3 + 2 * top2 + 2) / 4);
		block[3 * stride] = fromLeft3;
		block[2 * stride] = block[3 * stride + 1] = fromLeft2;
		block[stride] = block[2 * stride + 1] = block[3 * stride + 2] = fromLeft1;
		block[0] = block[stride + 1] = block[2 * stride + 2] = block[3 * stride + 3] = fromCorner;
		block[1] = block[stride + 2] = block[2 * stride + 3] = fromTop1;
		block[2] = block[stride + 3] = fromTop2;
		block[3] = fromTop3;
		return true;
	}
	case 4: {
		if (!haveLeft || !haveAbove)
			return false;

		// The block is flat but for its top left corner, which follows the top row and the left
		// column.
		const byte first = (byte)((above[1] + block[stride - 1]) / 2);
		const byte second = (byte)((above[2] + block[2 * stride - 1]) / 2);
		const byte rest = (byte)((above[3] + block[3 * stride - 1]) / 2);
		for (int row = 0; row < 4; row++)
			memset(block + row * stride, rest, 4);

		block[0] = first;
		block[1] = second;
		block[stride] = second;
		return true;
	}
	default:
		return false;
	}
}

bool svq3PredictIntra16x16(byte *block, int stride, int mode, bool haveLeft, bool haveAbove) {
	const byte *above = block - stride;
	switch (mode) {
	case 0: {
		int dc = 128;
		if (haveAbove || haveLeft) {
			int sum = 0;
			int count = 0;
			if (haveAbove) {
				for (int column = 0; column < 16; column++)
					sum += above[column];

				count = 16;
			}

			if (haveLeft) {
				for (int row = 0; row < 16; row++)
					sum += block[row * stride - 1];

				count += 16;
			}

			dc = (sum + count / 2) / count;
		}

		for (int row = 0; row < 16; row++)
			memset(block + row * stride, dc, 16);

		return true;
	}
	case 1:
		if (!haveAbove)
			return false;

		for (int row = 0; row < 16; row++)
			memcpy(block + row * stride, above, 16);

		return true;
	case 2:
		if (!haveLeft)
			return false;

		for (int row = 0; row < 16; row++)
			memset(block + row * stride, block[row * stride - 1], 16);

		return true;
	case 3: {
		if (!haveLeft || !haveAbove)
			return false;

		// A plane through the pixels around the block. Its slopes come from the weighted
		// differences of the pixels at the same distance on both sides of the middle of the
		// top row and of the left column; the slope of the row goes across the columns.
		int fromTop = 0;
		int fromLeft = 0;
		for (int weight = 1; weight <= 8; weight++) {
			fromTop += weight * (above[7 + weight] - above[7 - weight]);
			fromLeft += weight * (block[(7 + weight) * stride - 1] - block[(7 - weight) * stride - 1]);
		}

		const int slopeAcross = 5 * (fromLeft / 4) / 16;
		const int slopeDown = 5 * (fromTop / 4) / 16;
		int rowStart = 16 * (above[15] + block[15 * stride - 1]) - 7 * (slopeAcross + slopeDown) + 16;
		for (int row = 0; row < 16; row++) {
			int value = rowStart;
			for (int column = 0; column < 16; column++) {
				block[row * stride + column] = (byte)(value / 32);
				value += slopeAcross;
			}

			rowStart += slopeDown;
		}

		return true;
	}
	default:
		return false;
	}
}

void svq3PredictChromaDc(byte *block, int stride, bool haveLeft, bool haveAbove) {
	const byte *above = block - stride;
	int aboveLeft = 0, aboveRight = 0, leftTop = 0, leftBottom = 0;
	for (int i = 0; i < 4; i++) {
		if (haveAbove) {
			aboveLeft += above[i];
			aboveRight += above[4 + i];
		}

		if (haveLeft) {
			leftTop += block[i * stride - 1];
			leftBottom += block[(4 + i) * stride - 1];
		}
	}

	int quarter[4]; // top left, top right, bottom left, bottom right
	if (haveLeft && haveAbove) {
		quarter[0] = (leftTop + aboveLeft + 4) / 8;
		quarter[1] = (aboveRight + 2) / 4;
		quarter[2] = (leftBottom + 2) / 4;
		quarter[3] = (leftBottom + aboveRight + 4) / 8;
	} else if (haveLeft) {
		quarter[0] = quarter[1] = (leftTop + 2) / 4;
		quarter[2] = quarter[3] = (leftBottom + 2) / 4;
	} else if (haveAbove) {
		quarter[0] = quarter[2] = (aboveLeft + 2) / 4;
		quarter[1] = quarter[3] = (aboveRight + 2) / 4;
	} else {
		quarter[0] = quarter[1] = quarter[2] = quarter[3] = 128;
	}

	for (int row = 0; row < 8; row++) {
		memset(block + row * stride, quarter[row < 4 ? 0 : 2], 4);
		memset(block + row * stride + 4, quarter[row < 4 ? 1 : 3], 4);
	}
}

void svq3DeblockPlane(byte *plane, int width, int height, int stride, int quantizer) {
	if (quantizer < 0 || quantizer >= ARRAYSIZE(kDeblockStrength))
		return;

	const int limit = kDeblockStrength[quantizer];
	if (limit == 0)
		return;

	// The edges between columns 4k + 3 and 4k + 4, row by row, then the ones between rows.
	for (int y = 0; y < height; y++) {
		byte *row = plane + y * stride;
		for (int x = 3; x + 2 < width; x += 4)
			smoothEdge(row + x, row + x + 1, row[x - 1], row[x + 2], limit);
	}

	for (int y = 3; y + 2 < height; y += 4) {
		byte *row = plane + y * stride;
		for (int x = 0; x < width; x++)
			smoothEdge(row + x, row + stride + x, row[x - stride], row[2 * stride + x], limit);
	}
}

} // End of namespace QuickTime
