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

// The first header of a runner decides what common/forbidden.h allows, and codec_svq3_corpus.h
// reads environment variables.
#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "video/quicktime/codecs/svq3_dsp.h"

namespace QuickTimeCodecSvq3Kernels {

/** A source of numbers that is the same on every host. */
class Noise {
public:
	Noise(uint32 seed) : _state(seed) {}

	/** A number from 0 to @p max, both included. */
	uint32 next(uint32 max) {
		_state = _state * 1664525u + 1013904223u;
		return (_state >> 8) % (max + 1);
	}

private:
	uint32 _state;
};

/**
 * The inverse transform as a product of matrices: the four basis vectors are weighted 13, 17, 13
 * and 7 in the first column of a row, and the result of the two passes is rounded and scaled down
 * by 2^20.
 */
void referenceTransform(const int32 *coefficients, int32 *out) {
	static const int kBasis[4][4] = {{13, 17, 13, 7}, {13, 7, -13, -17}, {13, -7, -13, 17}, {13, -17, 13, -7}};
	int64 rows[4][4];
	for (int r = 0; r < 4; r++) {
		for (int k = 0; k < 4; k++) {
			rows[r][k] = 0;
			for (int j = 0; j < 4; j++)
				rows[r][k] += (int64)kBasis[k][j] * coefficients[4 * r + j];
		}
	}

	for (int c = 0; c < 4; c++) {
		for (int k = 0; k < 4; k++) {
			int64 sum = 0;
			for (int j = 0; j < 4; j++)
				sum += (int64)kBasis[k][j] * rows[j][c];

			out[4 * k + c] = (int32)((sum + 0x80000) >> 20);
		}
	}
}

/**
 * The prediction of the pixel (x, y) of a block from the pixels a, b (right), c
 * (below) and d, by the definition of the filter.
 */
int referenceFilter(QuickTime::Svq3Filter filter, int a, int b, int c, int d) {
	switch (filter) {
	case QuickTime::kSvq3FilterCopy:
		return a;
	case QuickTime::kSvq3FilterHalfH:
		return (a + b + 1) / 2;
	case QuickTime::kSvq3FilterHalfV:
		return (a + c + 1) / 2;
	case QuickTime::kSvq3FilterHalfHV:
		return (a + b + c + d + 2) / 4;
	case QuickTime::kSvq3FilterThird10:
		return (4 * a + 2 * b + 3) / 6;
	case QuickTime::kSvq3FilterThird20:
		return (2 * a + 4 * b + 3) / 6;
	case QuickTime::kSvq3FilterThird01:
		return (4 * a + 2 * c + 3) / 6;
	case QuickTime::kSvq3FilterThird11:
		return (4 * a + 3 * b + 3 * c + 2 * d + 6) / 12;
	case QuickTime::kSvq3FilterThird21:
		return (3 * a + 4 * b + 2 * c + 3 * d + 6) / 12;
	case QuickTime::kSvq3FilterThird02:
		return (2 * a + 4 * c + 3) / 6;
	case QuickTime::kSvq3FilterThird12:
		return (3 * a + 2 * b + 4 * c + 3 * d + 6) / 12;
	default:
		return (2 * a + 3 * b + 3 * c + 4 * d + 6) / 12;
	}
}

} // End of namespace QuickTimeCodecSvq3Kernels

/**
 * Tests the pixel kernels of the Sorenson Video 3 decoder against the definitions: the transforms,
 * the filters of motion compensation, the predictions of intra blocks and the smoothing of the
 * edges.
 */
class QuickTimeCodecSvq3KernelsTestSuite : public CxxTest::TestSuite {
public:
	void test_a_dc_coefficient_alone() {
		static const int32 kValues[] = {0, 1, 1000, 123456, -98765, 5000000, -7654321};
		for (uint i = 0; i < ARRAYSIZE(kValues); i++) {
			int32 full[16] = {0};
			int32 dcOnly[16] = {0};
			full[0] = dcOnly[0] = kValues[i];
			QuickTime::svq3InverseTransform(full);
			QuickTime::svq3InverseTransformDc(dcOnly);
			const int32 expected = (int32)(((int64)169 * kValues[i] + 0x80000) >> 20);
			for (int k = 0; k < 16; k++) {
				TS_ASSERT_EQUALS(full[k], expected);
				TS_ASSERT_EQUALS(dcOnly[k], expected);
			}
		}
	}

	void test_the_transform_is_the_product_of_the_matrices() {
		using namespace QuickTimeCodecSvq3Kernels;

		Noise noise(1);
		for (int round = 0; round < 200; round++) {
			int32 block[16], expected[16];
			for (int k = 0; k < 16; k++)
				block[k] = (int32)noise.next(80000) - 40000;

			referenceTransform(block, expected);
			QuickTime::svq3InverseTransform(block);
			for (int k = 0; k < 16; k++)
				TS_ASSERT_EQUALS(block[k], expected[k]);
		}
	}

	void test_the_transform_wraps_instead_of_overflowing() {
		// huge coefficients of a damaged stream: the result is not meaningful, but the arithmetic
		// must not trap
		int32 block[16];
		for (int k = 0; k < 16; k++)
			block[k] = (k & 1) ? (int32)0x7FFFFFFF : (int32)0x80000000;

		QuickTime::svq3InverseTransform(block);
		QuickTime::svq3InverseTransformDc(block);
	}

	void test_the_dc_coefficients_of_chroma() {
		int32 blocks[4][16] = {{0}};
		const int32 dc[4] = {4, 2, 6, 8};
		QuickTime::svq3InverseChromaDc(dc, blocks);
		TS_ASSERT_EQUALS(blocks[0][0], 10);
		TS_ASSERT_EQUALS(blocks[1][0], 0);
		TS_ASSERT_EQUALS(blocks[2][0], -4);
		TS_ASSERT_EQUALS(blocks[3][0], 2);

		// halves are rounded towards zero
		const int32 odd[4] = {-1, 0, 0, 0};
		QuickTime::svq3InverseChromaDc(odd, blocks);
		for (int i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(blocks[i][0], 0);

		const int32 negative[4] = {-5, 0, 0, 0};
		QuickTime::svq3InverseChromaDc(negative, blocks);
		for (int i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(blocks[i][0], -2);
	}

	void test_adding_a_residual_clips() {
		byte pixels[4 * 8];
		memset(pixels, 250, sizeof(pixels));
		memset(pixels + 8, 5, 4);
		int32 residual[16];
		for (int k = 0; k < 16; k++)
			residual[k] = 10;

		residual[5] = -10;           // row 1, column 1 over a pixel of 5
		residual[6] = (int32)0x7FFFFFFF;
		residual[7] = (int32)0x80000000;
		QuickTime::svq3AddResidual(pixels, 8, residual);
		TS_ASSERT_EQUALS(pixels[0], 255);
		TS_ASSERT_EQUALS(pixels[8 + 1], 0);
		TS_ASSERT_EQUALS(pixels[8], 15);
		TS_ASSERT_EQUALS(pixels[8 + 2], 255);
		TS_ASSERT_EQUALS(pixels[8 + 3], 0);
		TS_ASSERT_EQUALS(pixels[4], 250); // outside the block
	}

	void test_the_filter_for_a_position() {
		using namespace QuickTime;

		TS_ASSERT_EQUALS(svq3FilterAt(0, 0, 2), kSvq3FilterCopy);
		TS_ASSERT_EQUALS(svq3FilterAt(1, 0, 2), kSvq3FilterHalfH);
		TS_ASSERT_EQUALS(svq3FilterAt(0, 1, 2), kSvq3FilterHalfV);
		TS_ASSERT_EQUALS(svq3FilterAt(1, 1, 2), kSvq3FilterHalfHV);
		TS_ASSERT_EQUALS(svq3FilterAt(1, 0, 3), kSvq3FilterThird10);
		TS_ASSERT_EQUALS(svq3FilterAt(2, 0, 3), kSvq3FilterThird20);
		TS_ASSERT_EQUALS(svq3FilterAt(0, 1, 3), kSvq3FilterThird01);
		TS_ASSERT_EQUALS(svq3FilterAt(1, 1, 3), kSvq3FilterThird11);
		TS_ASSERT_EQUALS(svq3FilterAt(2, 1, 3), kSvq3FilterThird21);
		TS_ASSERT_EQUALS(svq3FilterAt(0, 2, 3), kSvq3FilterThird02);
		TS_ASSERT_EQUALS(svq3FilterAt(1, 2, 3), kSvq3FilterThird12);
		TS_ASSERT_EQUALS(svq3FilterAt(2, 2, 3), kSvq3FilterThird22);
	}

	void test_a_third_of_the_way() {
		// the pixels 0 and 255: one third of the way is 85, two thirds are 170, and half way is
		// rounded up
		byte source[2 * 4];
		byte out[1];
		for (int i = 0; i < 4; i++) {
			source[i] = 0;
			source[4 + i] = 0;
		}

		source[1] = 255;
		source[5] = 255;
		QuickTime::svq3Interpolate(source, 4, out, 1, 1, 1, QuickTime::kSvq3FilterThird10);
		TS_ASSERT_EQUALS(out[0], 85);
		QuickTime::svq3Interpolate(source, 4, out, 1, 1, 1, QuickTime::kSvq3FilterThird20);
		TS_ASSERT_EQUALS(out[0], 170);
		QuickTime::svq3Interpolate(source, 4, out, 1, 1, 1, QuickTime::kSvq3FilterHalfH);
		TS_ASSERT_EQUALS(out[0], 128);
		QuickTime::svq3Interpolate(source, 4, out, 1, 1, 1, QuickTime::kSvq3FilterCopy);
		TS_ASSERT_EQUALS(out[0], 0);
	}

	void test_every_filter_at_every_size() {
		using namespace QuickTimeCodecSvq3Kernels;

		Noise noise(2);
		static const int kSizes[] = {2, 4, 8, 16};
		byte pixels[18 * 18];
		for (uint i = 0; i < sizeof(pixels); i++)
			pixels[i] = (byte)noise.next(255);

		for (int f = QuickTime::kSvq3FilterCopy; f <= QuickTime::kSvq3FilterThird22; f++) {
			const QuickTime::Svq3Filter filter = (QuickTime::Svq3Filter)f;
			for (uint s = 0; s < ARRAYSIZE(kSizes); s++) {
				byte out[16 * 16];
				memset(out, 0, sizeof(out));
				QuickTime::svq3Interpolate(pixels + 18 + 1, 18, out, 16, kSizes[s], kSizes[s], filter);
				for (int y = 0; y < kSizes[s]; y++) {
					for (int x = 0; x < kSizes[s]; x++) {
						const byte *p = pixels + 18 + 1 + y * 18 + x;
						TS_ASSERT_EQUALS((int)out[y * 16 + x], referenceFilter(filter, p[0], p[1], p[18], p[19]));
					}
				}
			}
		}
	}

	void test_a_filter_does_not_write_outside_its_block() {
		byte source[6 * 6];
		memset(source, 200, sizeof(source));
		byte out[6 * 6];
		memset(out, 7, sizeof(out));
		QuickTime::svq3Interpolate(source, 6, out + 6 + 1, 6, 4, 4, QuickTime::kSvq3FilterThird22);
		for (int y = 0; y < 6; y++) {
			for (int x = 0; x < 6; x++) {
				const bool inside = x >= 1 && x < 5 && y >= 1 && y < 5;
				TS_ASSERT_EQUALS((int)out[y * 6 + x], inside ? 200 : 7);
			}
		}
	}

	void test_intra_4x4_predictions() {
		// a block at (2, 2) of an 8x8 plane: the corner is 5, the row above 10 20 30 40 and the
		// column to the left 50 60 70 80
		byte plane[8 * 8];
		const int stride = 8;
		byte *block = plane + 2 * stride + 2;
		resetPlane(plane, stride);

		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 0, true, true));
		for (int y = 0; y < 4; y++)
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS((int)block[y * stride + x], 45);

		resetPlane(plane, stride);
		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 0, true, false));
		TS_ASSERT_EQUALS((int)block[0], 65);
		resetPlane(plane, stride);
		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 0, false, true));
		TS_ASSERT_EQUALS((int)block[0], 25);
		resetPlane(plane, stride);
		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 0, false, false));
		TS_ASSERT_EQUALS((int)block[3 * stride + 3], 128);

		resetPlane(plane, stride);
		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 1, true, true));
		for (int y = 0; y < 4; y++)
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS((int)block[y * stride + x], 10 * (x + 1));

		resetPlane(plane, stride);
		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 2, true, true));
		for (int y = 0; y < 4; y++)
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS((int)block[y * stride + x], 50 + 10 * y);

		// the diagonal mode: every diagonal from the top left has one value
		resetPlane(plane, stride);
		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 3, true, true));
		static const int kDiagonal[4][4] = {{18, 11, 20, 30}, {41, 18, 11, 20}, {60, 41, 18, 11}, {70, 60, 41, 18}};
		for (int y = 0; y < 4; y++)
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS((int)block[y * stride + x], kDiagonal[y][x]);

		// the mode that is flat but for three pixels
		resetPlane(plane, stride);
		TS_ASSERT(QuickTime::svq3PredictIntra4x4(block, stride, 4, true, true));
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				int expected = 60;
				if (y == 0 && x == 0)
					expected = 40;
				else if ((y == 0 && x == 1) || (y == 1 && x == 0))
					expected = 50;

				TS_ASSERT_EQUALS((int)block[y * stride + x], expected);
			}
		}
	}

	void test_intra_4x4_modes_that_need_missing_pixels() {
		byte plane[8 * 8];
		resetPlane(plane, 8);
		byte *block = plane + 2 * 8 + 2;
		TS_ASSERT(!QuickTime::svq3PredictIntra4x4(block, 8, 1, true, false));
		TS_ASSERT(!QuickTime::svq3PredictIntra4x4(block, 8, 2, false, true));
		TS_ASSERT(!QuickTime::svq3PredictIntra4x4(block, 8, 3, true, false));
		TS_ASSERT(!QuickTime::svq3PredictIntra4x4(block, 8, 3, false, true));
		TS_ASSERT(!QuickTime::svq3PredictIntra4x4(block, 8, 4, false, false));
		TS_ASSERT(!QuickTime::svq3PredictIntra4x4(block, 8, 5, true, true));
		TS_ASSERT(!QuickTime::svq3PredictIntra4x4(block, 8, 9, true, true));
	}

	void test_intra_16x16_predictions() {
		static const int stride = 40;
		byte plane[stride * 40];
		memset(plane, 0, sizeof(plane));
		byte *block = plane + 8 * stride + 8;
		for (int i = 0; i < 16; i++) {
			block[-stride + i] = (byte)(100 + i);   // the row above
			block[i * stride - 1] = (byte)(50 + i); // the column to the left
		}

		// DC from both: the sum of the 32 pixels, rounded
		TS_ASSERT(QuickTime::svq3PredictIntra16x16(block, stride, 0, true, true));
		int sum = 0;
		for (int i = 0; i < 16; i++)
			sum += 100 + i + 50 + i;

		TS_ASSERT_EQUALS((int)block[0], (sum + 16) / 32);
		TS_ASSERT_EQUALS((int)block[15 * stride + 15], (sum + 16) / 32);

		TS_ASSERT(QuickTime::svq3PredictIntra16x16(block, stride, 0, false, false));
		TS_ASSERT_EQUALS((int)block[5 * stride + 5], 128);

		TS_ASSERT(QuickTime::svq3PredictIntra16x16(block, stride, 1, false, true));
		TS_ASSERT_EQUALS((int)block[9 * stride + 3], 103);
		TS_ASSERT(QuickTime::svq3PredictIntra16x16(block, stride, 2, true, false));
		TS_ASSERT_EQUALS((int)block[9 * stride + 3], 59);
		TS_ASSERT(!QuickTime::svq3PredictIntra16x16(block, stride, 1, true, false));
		TS_ASSERT(!QuickTime::svq3PredictIntra16x16(block, stride, 2, false, true));
		TS_ASSERT(!QuickTime::svq3PredictIntra16x16(block, stride, 3, true, false));
		TS_ASSERT(!QuickTime::svq3PredictIntra16x16(block, stride, 4, true, true));
	}

	void test_the_plane_of_a_flat_border_is_flat() {
		static const int stride = 40;
		byte plane[stride * 40];
		memset(plane, 100, sizeof(plane));
		byte *block = plane + 8 * stride + 8;
		TS_ASSERT(QuickTime::svq3PredictIntra16x16(block, stride, 3, true, true));
		for (int y = 0; y < 16; y++)
			for (int x = 0; x < 16; x++)
				TS_ASSERT_EQUALS((int)block[y * stride + x], 100);
	}

	void test_chroma_dc_prediction() {
		static const int stride = 16;
		byte plane[stride * 16];
		byte *block = plane + 4 * stride + 4;
		static const int kExpectedBoth[4] = {30, 70, 30, 50};
		static const int kExpectedLeft[4] = {10, 10, 30, 30};
		static const int kExpectedAbove[4] = {50, 70, 50, 70};

		for (int mode = 0; mode < 4; mode++) {
			memset(plane, 0, sizeof(plane));
			for (int i = 0; i < 8; i++) {
				block[-stride + i] = (byte)(i < 4 ? 50 : 70);
				block[i * stride - 1] = (byte)(i < 4 ? 10 : 30);
			}

			QuickTime::svq3PredictChromaDc(block, stride, mode & 1, mode & 2);
			const int *expected = nullptr;
			if (mode == 3)
				expected = kExpectedBoth;
			else if (mode == 1)
				expected = kExpectedLeft;
			else if (mode == 2)
				expected = kExpectedAbove;

			for (int y = 0; y < 8; y++) {
				for (int x = 0; x < 8; x++) {
					const int quarter = (y >= 4 ? 2 : 0) + (x >= 4 ? 1 : 0);
					TS_ASSERT_EQUALS((int)block[y * stride + x], expected ? expected[quarter] : 128);
				}
			}
		}
	}

	void test_smoothing_an_edge() {
		byte plane[8 * 8];
		for (int y = 0; y < 8; y++)
			for (int x = 0; x < 8; x++)
				plane[y * 8 + x] = x < 4 ? 100 : 108;

		// the edge between the columns 3 and 4 moves by 3, but at most by the strength of the
		// quantizer, which is 2 at 16
		QuickTime::svq3DeblockPlane(plane, 8, 8, 8, 16);
		for (int y = 0; y < 8; y++) {
			static const int kRow[8] = {100, 100, 100, 102, 106, 108, 108, 108};
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS((int)plane[y * 8 + x], kRow[x]);
		}

		for (int y = 0; y < 8; y++)
			for (int x = 0; x < 8; x++)
				plane[y * 8 + x] = x < 4 ? 100 : 108;

		QuickTime::svq3DeblockPlane(plane, 8, 8, 8, 31);
		TS_ASSERT_EQUALS((int)plane[3], 103);
		TS_ASSERT_EQUALS((int)plane[4], 105);

		// no change below the quantizer 11, nor for an index that does not exist
		for (int y = 0; y < 8; y++)
			for (int x = 0; x < 8; x++)
				plane[y * 8 + x] = x < 4 ? 100 : 108;

		QuickTime::svq3DeblockPlane(plane, 8, 8, 8, 10);
		QuickTime::svq3DeblockPlane(plane, 8, 8, 8, 77);
		QuickTime::svq3DeblockPlane(plane, 8, 8, 8, -1);
		TS_ASSERT_EQUALS((int)plane[3], 100);
		TS_ASSERT_EQUALS((int)plane[4], 108);
	}

	void test_smoothing_the_edges_between_rows() {
		byte plane[8 * 8];
		for (int y = 0; y < 8; y++)
			for (int x = 0; x < 8; x++)
				plane[y * 8 + x] = y < 4 ? 40 : 50;

		// the rows 3 and 4 move towards each other by 3, which the strength of 2 at the quantizer
		// 16 cuts down
		QuickTime::svq3DeblockPlane(plane, 8, 8, 8, 16);
		for (int x = 0; x < 8; x++) {
			TS_ASSERT_EQUALS((int)plane[2 * 8 + x], 40);
			TS_ASSERT_EQUALS((int)plane[3 * 8 + x], 42);
			TS_ASSERT_EQUALS((int)plane[4 * 8 + x], 48);
			TS_ASSERT_EQUALS((int)plane[5 * 8 + x], 50);
		}
	}

private:
	static void resetPlane(byte *plane, int stride) {
		memset(plane, 0, stride * 8);
		byte *block = plane + 2 * stride + 2;
		block[-stride - 1] = 5;
		for (int i = 0; i < 4; i++) {
			block[-stride + i] = (byte)(10 * (i + 1));
			block[i * stride - 1] = (byte)(50 + 10 * i);
		}
	}
};
