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

// Every sum of products is taken in doubles and cut to a float at the end, as the original did.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "common/util.h"

#include "video/quicktime/vr/cubic_math.h"

namespace QuickTimeVr {

void cubicIdentity(CubicMatrix &matrix) {
	for (int i = 0; i < 9; i++)
		matrix.m[i] = 0.0f;

	matrix.m[0] = 1.0f;
	matrix.m[4] = 1.0f;
	matrix.m[8] = 1.0f;
}

void cubicMultiply(const CubicMatrix &a, const CubicMatrix &b, CubicMatrix &result) {
	CubicMatrix product;

	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++) {
			double sum = 0.0;

			for (int k = 0; k < 3; k++)
				sum = sum + (double)a.m[row * 3 + k] * (double)b.m[column + k * 3];

			product.m[row * 3 + column] = (float)sum;
		}
	}

	result = product;
}

namespace {

// The decomposition of the transposed matrix: row i of the table is column i of the matrix.
struct Decomposition {
	double lu[3][3];
	int pivot[3];
};

bool decompose(const CubicMatrix &matrix, Decomposition &d) {
	double scale[3];

	for (int i = 0; i < 3; i++) {
		double largest = 0.0;

		for (int r = 0; r < 3; r++) {
			double value = matrix.m[i + r * 3];
			double magnitude = fabs(value);

			d.lu[i][r] = value;
			if (magnitude > largest)
				largest = magnitude;
		}

		if (largest == 0.0)
			return false;

		scale[i] = 1.0 / largest;
		d.pivot[i] = i;
	}

	for (int k = 0; k < 2; k++) {
		double best = 0.0;
		int bestIndex = 0;

		for (int j = k; j < 3; j++) {
			int row = d.pivot[j];
			double candidate = fabs(d.lu[row][k]) * scale[row];

			if (cubicLess(best, candidate)) {
				best = candidate;
				bestIndex = j;
			}
		}

		if (!(best < 0.0 || best > 0.0))
			return false;

		if (bestIndex != k) {
			int swapped = d.pivot[k];

			d.pivot[k] = d.pivot[bestIndex];
			d.pivot[bestIndex] = swapped;
		}

		int pivotRow = d.pivot[k];
		double pivotValue = d.lu[pivotRow][k];

		for (int j = k + 1; j < 3; j++) {
			int row = d.pivot[j];
			double factor = d.lu[row][k] / pivotValue;

			d.lu[row][k] = factor;
			if (factor < 0.0 || factor > 0.0) {
				for (int c = k + 1; c < 3; c++)
					d.lu[row][c] = d.lu[row][c] - factor * d.lu[pivotRow][c];
			}
		}
	}

	double last = d.lu[d.pivot[2]][2];
	return last < 0.0 || last > 0.0;
}

void solve(const Decomposition &d, const float b[3], float x[3]) {
	for (int i = 0; i < 3; i++) {
		double sum = 0.0;
		int row = d.pivot[i];

		for (int k = 0; k < i; k++)
			sum = sum + (double)x[k] * d.lu[row][k];

		x[i] = (float)((double)b[row] - sum);
	}

	for (int i = 2; i >= 0; i--) {
		double sum = 0.0;
		int row = d.pivot[i];

		for (int k = i + 1; k < 3; k++)
			sum = sum + (double)x[k] * d.lu[row][k];

		x[i] = (float)(((double)x[i] - sum) / d.lu[row][i]);
	}
}

} // End of anonymous namespace

bool cubicInvert(const CubicMatrix &matrix, CubicMatrix &inverse) {
	Decomposition d;

	if (!decompose(matrix, d))
		return false;

	for (int i = 0; i < 3; i++) {
		float unit[3] = {0.0f, 0.0f, 0.0f};

		unit[i] = 1.0f;
		solve(d, unit, &inverse.m[i * 3]);
	}

	return true;
}

void cubicRotationX(float angle, CubicMatrix &matrix) {
	double cosine = cos((double)angle);
	double sine = sin((double)angle);

	matrix.m[0] = 1.0f;
	matrix.m[1] = 0.0f;
	matrix.m[2] = 0.0f;
	matrix.m[3] = 0.0f;
	matrix.m[6] = 0.0f;
	matrix.m[4] = (float)cosine;
	matrix.m[5] = (float)sine;
	matrix.m[7] = (float)-sine;
	matrix.m[8] = (float)cosine;
}

void cubicRotationY(float angle, CubicMatrix &matrix) {
	double sine = sin((double)angle);
	float cosine = (float)cos((double)angle);

	matrix.m[1] = 0.0f;
	matrix.m[3] = 0.0f;
	matrix.m[5] = 0.0f;
	matrix.m[7] = 0.0f;
	matrix.m[4] = 1.0f;
	matrix.m[0] = cosine;
	matrix.m[2] = (float)-sine;
	matrix.m[8] = cosine;
	matrix.m[6] = (float)sine;
}

double cubicNormalize(const float *source, float *destination, int count) {
	double length = 0.0;

	for (int i = 0; i < count; i++)
		length = length + (double)source[i] * (double)source[i];

	if (length < 0.0 || length > 0.0) {
		length = sqrt(length);
		for (int i = 0; i < count; i++)
			destination[i] = (float)((double)source[i] * (1.0 / length));
	}

	return length;
}

void cubicTransformPoint(const CubicMatrix &matrix, float x, float y, float result[3]) {
	for (int column = 0; column < 3; column++) {
		double sum = 0.0;

		sum = sum + (double)x * (double)matrix.m[column];
		sum = sum + (double)y * (double)matrix.m[column + 3];
		result[column] = (float)((double)matrix.m[column + 6] + sum);
	}
}

int32 cubicFixMul24(int32 a, int32 b) {
	uint64 sum = (uint64)((int64)b * (int64)a + 0x800000);

	return (int32)(uint32)(sum >> 24);
}

int32 cubicFixDiv16(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return 0;

	return (int32)(((int64)numerator * 65536) / denominator);
}

int32 cubicFixDiv24(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return 0;

	return (int32)(((int64)numerator * 16777216) / denominator);
}

} // End of namespace QuickTimeVr
