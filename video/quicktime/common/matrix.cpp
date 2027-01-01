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

#include "video/quicktime/common/matrix.h"

#include "common/util.h"

namespace QuickTime {

namespace {

const Fixed kOne = 0x00010000;
const Fract kFractOne = 0x40000000;

// The wide numbers of the original are 64 bit two's complement numbers that wrap around, and
// unsigned arithmetic does the same
typedef uint64 Wide;

inline Wide multiplyToWide(int32 left, int32 right) {
	return (Wide)((int64)left * (int64)right);
}

inline int32 lowWord(Wide value) {
	return (int32)(uint32)value;
}

// value >> count, rounded half up. A negative count shifts to the left. A shift of exactly 32 also
// rounds every negative number up, as the original does.
Wide shiftWideRounded(Wide value, int32 count) {
	if (count == 0)
		return value;

	if (count < 0)
		return (-count >= 64) ? 0 : value << (uint32)-count;

	int64 signedValue = (int64)value;
	if (count >= 64)
		return (Wide)(signedValue < 0 ? -1 : 0);

	int64 shifted = signedValue >> count;
	int64 roundBit = (signedValue >> (count - 1)) & 1;
	if (count == 32 && signedValue < 0)
		roundBit = 1;

	return (Wide)(shifted + roundBit);
}

// The position of the highest set bit, -1 for none
int highestSetBit(uint32 value) {
	int result = -1;
	while (value) {
		result++;
		value >>= 1;
	}

	return result;
}

// accumulator += addend, answering true when the sum does not fit
bool addOverflowed(int32 addend, int32 &accumulator) {
	int32 previous = accumulator;
	int32 sum = (int32)((uint32)addend + (uint32)previous);
	accumulator = sum;
	return (previous > sum) != (addend < 0);
}

// result = left * right >> shift (rounded), added to the accumulator when there is one. Answers
// true when the result does not fit 32 bits.
bool multiplyShifted(int32 left, int32 right, int32 shift, Fixed &result, bool accumulate) {
	Wide product = shiftWideRounded(multiplyToWide(left, right), shift);
	if (accumulate)
		product += (Wide)(int64)result;

	result = lowWord(product);
	return (int64)product != (int64)(int32)product;
}

bool multiplyFixedChecked(int32 left, int32 right, Fixed &result) {
	return multiplyShifted(left, right, 16, result, false);
}

bool multiplyFixedAccumulate(int32 left, int32 right, Fixed &accumulator) {
	return multiplyShifted(left, right, 16, accumulator, true);
}

bool multiplyFractAccumulate(int32 left, int32 right, Fixed &accumulator) {
	return multiplyShifted(left, right, 30, accumulator, true);
}

Fixed sumOfThree(Fixed first, Fixed second, Fixed third) {
	return (Fixed)((uint32)first + (uint32)second + (uint32)third);
}

Fixed saturatingAdd(Fixed left, Fixed right) {
	Fixed result = (Fixed)((uint32)left + (uint32)right);
	if (left < 0 && right < 0 && result > 0)
		return (Fixed)0x80000000;

	if (left > 0 && right > 0 && result < 0)
		return 0x7FFFFFFF;

	return result;
}

// The quotient of a wide number and a long, rounded half away from zero. A quotient that does not
// fit answers the end of the range of its sign.
int32 divideWideByLong(Wide dividend, uint32 divisor) {
	bool negative = false;
	uint64 magnitude = dividend;

	if ((int64)dividend < 0) {
		magnitude = 0 - magnitude;
		negative = true;
	}

	if ((int32)divisor < 0) {
		negative = !negative;
		divisor = 0 - divisor;
	}

	magnitude += divisor >> 1;
	if (magnitude >= ((uint64)divisor << 31))
		return negative ? (int32)0x80000000 : 0x7FFFFFFF;

	uint32 quotient = (uint32)(magnitude / divisor);
	return negative ? (int32)(0 - quotient) : (int32)quotient;
}

// The point (x, y, 1.0) times a column of the matrix, divided by the divisor
Fixed dotProductDivide(const Fixed point[3], const Matrix &matrix, int column, uint32 divisor) {
	Wide sum = 0;
	for (int k = 0; k < 3; k++)
		sum += multiplyToWide(point[k], matrix.m[k][column]);

	return divideWideByLong(sum, divisor);
}

// The elements of a product of two matrices as wide numbers are brought back to 32 bits. The shifts
// say how many bits each group (the 2x2 block, the right column, the bottom row and the corner)
// carries below the point.
void reduceWideMatrix(const Wide product[3][3], Matrix &destination, const int shifts[4]) {
	uint64 absolute[3][3];
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++) {
			uint64 value = product[row][column];
			absolute[row][column] = ((int64)value < 0) ? 0 - value : value;
		}
	}

	// Every group of elements asks for a shift that brings its largest element to the top of the 32
	// bits: the high word of the elements decides, the low word when the high words are empty
	int shift = -64;
	for (int index = 0; index < 4; index++) {
		uint64 combined = 0;
		switch (index) {
		case 0:
			combined = absolute[0][0] | absolute[0][1] | absolute[1][0] | absolute[1][1];
			break;
		case 1:
			combined = absolute[0][2] | absolute[1][2];
			break;
		case 2:
			combined = absolute[2][0] | absolute[2][1];
			break;
		default:
			combined = absolute[2][2];
			break;
		}

		uint32 high = (uint32)(combined >> 32);
		uint32 low = (uint32)combined;
		int candidate = -64;
		if (high != 0)
			candidate = highestSetBit(high) - shifts[index] + 2;
		else if (low != 0)
			candidate = highestSetBit(low) - shifts[index] - 30;

		if (candidate > shift)
			shift = candidate;
	}

	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++) {
			int group = (row == 2 ? 2 : 0) + (column == 2 ? 1 : 0);
			destination.m[row][column] = lowWord(shiftWideRounded(product[row][column], shift + shifts[group]));
		}
	}
}

// A perspective matrix is scaled so that its largest elements fill their range
void normalizePerspective(Matrix &matrix) {
	if (matrixType(matrix) != kMatrixPerspective)
		return;

	uint32 absolute[3][3];
	uint32 combined = 0;
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++) {
			int32 entry = matrix.m[row][column];
			if (entry < 0)
				entry = (int32)(0u - (uint32)entry);

			absolute[row][column] = (uint32)entry;
			combined |= (uint32)entry;
		}
	}

	int shift = highestSetBit(combined) - 30;
	uint32 perspective = absolute[0][2] + absolute[1][2];
	if (perspective != 0) {
		uint32 limit = 0x3FFF0000;
		int needed = highestSetBit(perspective) - 29;
		if (needed >= 0)
			limit <<= (uint32)needed;
		else
			perspective <<= (uint32)-needed;

		if (limit < perspective)
			needed++;

		if (needed > shift)
			shift = needed;
	} else {
		uint32 weight = (uint32)matrix.m[2][2];
		if (((weight - 1) & weight) != 0) {
			int remainingRows = 3;
			for (int row = 0; row < 3 && remainingRows != 0; row++) {
				if ((absolute[row][0] >> 1) >= weight)
					break;

				if ((absolute[row][1] >> 1) >= weight)
					break;

				remainingRows--;
			}

			if (remainingRows == 0) {
				for (int row = 0; row < 3; row++) {
					matrix.m[row][0] = fracDiv(matrix.m[row][0], (int32)weight);
					matrix.m[row][1] = fracDiv(matrix.m[row][1], (int32)weight);
				}

				matrix.m[2][2] = kFractOne;
				return;
			}
		}
	}

	if (shift <= 0) {
		if (shift != 0) {
			for (int row = 0; row < 3; row++) {
				for (int column = 0; column < 3; column++)
					matrix.m[row][column] = (Fixed)((uint32)matrix.m[row][column] << (uint32)-shift);
			}
		}

		return;
	}

	uint32 rounding = 1u << (shift - 1);
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++)
			matrix.m[row][column] = (Fixed)((int32)((uint32)matrix.m[row][column] + rounding) >> shift);
	}
}

// The concatenation in wide numbers, for the matrices that the quicker ways overflow or do not
// handle
void concatWide(const Matrix &source, Matrix &destination) {
	Wide product[3][3];
	static const int shifts[4] = { 16, 16, 16, 16 };

	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++) {
			Wide entry = shiftWideRounded(multiplyToWide(destination.m[row][2], source.m[2][column]), 14);
			entry += multiplyToWide(destination.m[row][1], source.m[1][column]);
			entry += multiplyToWide(destination.m[row][0], source.m[0][column]);
			product[row][column] = entry;
		}
	}

	reduceWideMatrix(product, destination, shifts);
	normalizePerspective(destination);
}

int inversePerspective(const Matrix &source, Matrix &inverse) {
	const Fixed (*m)[3] = source.m;
	Wide adjugate[3][3];
	static const int shifts[4] = { 30, 16, 16, 2 };

	adjugate[0][0] = multiplyToWide(m[1][1], m[2][2]) - multiplyToWide(m[1][2], m[2][1]);
	adjugate[0][1] = multiplyToWide(m[0][2], m[2][1]) - multiplyToWide(m[0][1], m[2][2]);
	adjugate[0][2] = multiplyToWide(m[0][1], m[1][2]) - multiplyToWide(m[0][2], m[1][1]);
	adjugate[1][0] = multiplyToWide(m[1][2], m[2][0]) - multiplyToWide(m[1][0], m[2][2]);
	adjugate[1][1] = multiplyToWide(m[0][0], m[2][2]) - multiplyToWide(m[2][0], m[0][2]);
	adjugate[1][2] = multiplyToWide(m[0][2], m[1][0]) - multiplyToWide(m[0][0], m[1][2]);
	adjugate[2][0] = multiplyToWide(m[1][0], m[2][1]) - multiplyToWide(m[2][0], m[1][1]);
	adjugate[2][1] = multiplyToWide(m[2][0], m[0][1]) - multiplyToWide(m[0][0], m[2][1]);
	adjugate[2][2] = multiplyToWide(m[0][0], m[1][1]) - multiplyToWide(m[1][0], m[0][1]);

	reduceWideMatrix(adjugate, inverse, shifts);
	normalizePerspective(inverse);
	return 0;
}

} // End of anonymous namespace

void matrixIdentity(Matrix &matrix) {
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++)
			matrix.m[row][column] = 0;
	}

	matrix.m[0][0] = kOne;
	matrix.m[1][1] = kOne;
	matrix.m[2][2] = kFractOne;
}

MatrixType matrixType(const Matrix &matrix) {
	if (matrix.m[0][2] != 0 || matrix.m[1][2] != 0 || matrix.m[2][2] != kFractOne)
		return kMatrixPerspective;

	int type = (matrix.m[2][0] != 0 || matrix.m[2][1] != 0) ? kMatrixTranslate : kMatrixIdentity;
	if (matrix.m[0][1] != 0 || matrix.m[1][0] != 0)
		type += kMatrixRotate;
	else if (matrix.m[0][0] != kOne || matrix.m[1][1] != kOne)
		type += kMatrixScale;

	return (MatrixType)type;
}

bool matrixEqual(const Matrix &first, const Matrix &second) {
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++) {
			if (first.m[row][column] != second.m[row][column])
				return false;
		}
	}

	return true;
}

void matrixTranslate(Matrix &matrix, Fixed horizontal, Fixed vertical) {
	if (matrixType(matrix) == kMatrixPerspective) {
		for (int row = 0; row < 3; row++) {
			Fixed perspective = matrix.m[row][2];
			if (multiplyFractAccumulate(perspective, horizontal, matrix.m[row][0]))
				break;

			if (multiplyFractAccumulate(perspective, vertical, matrix.m[row][1]))
				break;
		}
	} else {
		matrix.m[2][0] = (Fixed)((uint32)matrix.m[2][0] + (uint32)horizontal);
		matrix.m[2][1] = (Fixed)((uint32)matrix.m[2][1] + (uint32)vertical);
	}
}

void matrixScale(Matrix &matrix, Fixed horizontalScale, Fixed verticalScale, Fixed aboutX, Fixed aboutY) {
	matrix.m[0][0] = fixMul(matrix.m[0][0], horizontalScale);
	matrix.m[0][1] = fixMul(matrix.m[0][1], verticalScale);
	matrix.m[1][0] = fixMul(matrix.m[1][0], horizontalScale);
	matrix.m[1][1] = fixMul(matrix.m[1][1], verticalScale);
	matrix.m[2][0] = (Fixed)((uint32)aboutX + (uint32)fixMul((Fixed)((uint32)matrix.m[2][0] - (uint32)aboutX), horizontalScale));
	matrix.m[2][1] = (Fixed)((uint32)aboutY + (uint32)fixMul((Fixed)((uint32)matrix.m[2][1] - (uint32)aboutY), verticalScale));
}

void matrixSkew(Matrix &matrix, Fixed skewX, Fixed skewY, Fixed aboutX, Fixed aboutY) {
	matrix.m[2][0] = (Fixed)((uint32)matrix.m[2][0] - (uint32)aboutX);
	matrix.m[2][1] = (Fixed)((uint32)matrix.m[2][1] - (uint32)aboutY);

	for (int row = 0; row < 3; row++) {
		Fixed original = matrix.m[row][0];
		if (skewX != 0)
			matrix.m[row][0] = (Fixed)((uint32)original + (uint32)fixMul(matrix.m[row][1], skewX));

		if (skewY != 0)
			matrix.m[row][1] = (Fixed)((uint32)matrix.m[row][1] + (uint32)fixMul(original, skewY));
	}

	matrix.m[2][0] = (Fixed)((uint32)matrix.m[2][0] + (uint32)aboutX);
	matrix.m[2][1] = (Fixed)((uint32)matrix.m[2][1] + (uint32)aboutY);
}

void matrixMap(Matrix &matrix, const Common::Rect &source, const Common::Rect &destination) {
	matrix.m[2][0] = (Fixed)((uint32)matrix.m[2][0] - ((uint32)(int32)source.left << 16));
	matrix.m[2][1] = (Fixed)((uint32)matrix.m[2][1] - ((uint32)(int32)source.top << 16));

	int32 sourceWidth = (int32)source.right - (int32)source.left;
	int32 sourceHeight = (int32)source.bottom - (int32)source.top;
	int32 destinationWidth = (int32)destination.right - (int32)destination.left;
	int32 destinationHeight = (int32)destination.bottom - (int32)destination.top;
	Fixed horizontalScale = fixDiv((int32)((uint32)destinationWidth << 16), (int32)((uint32)sourceWidth << 16));
	Fixed verticalScale = fixDiv((int32)((uint32)destinationHeight << 16), (int32)((uint32)sourceHeight << 16));
	matrixScale(matrix, horizontalScale, verticalScale, 0, 0);

	matrix.m[2][0] = (Fixed)((uint32)matrix.m[2][0] + ((uint32)(int32)destination.left << 16));
	matrix.m[2][1] = (Fixed)((uint32)matrix.m[2][1] + ((uint32)(int32)destination.top << 16));
}

void matrixFromRects(Matrix &matrix, const Common::Rect &source, const Common::Rect &destination) {
	matrixIdentity(matrix);
	matrixMap(matrix, source, destination);
}

void matrixConcat(const Matrix &source, Matrix &destination) {
	MatrixType sourceType = matrixType(source);
	MatrixType destinationType = matrixType(destination);

	if (sourceType == kMatrixIdentity)
		return;

	if (destinationType == kMatrixIdentity) {
		destination = source;
		return;
	}

	if (destinationType != kMatrixPerspective && sourceType < kMatrixScale) {
		// The source only moves
		Fixed horizontal = destination.m[2][0];
		Fixed vertical = destination.m[2][1];
		if (!addOverflowed(source.m[2][0], destination.m[2][0]) && !addOverflowed(source.m[2][1], destination.m[2][1]))
			return;

		destination.m[2][0] = horizontal;
		destination.m[2][1] = vertical;
	} else if (sourceType < kMatrixRotate) {
		// The source scales and moves
		Matrix saved = destination;
		bool overflowed = false;
		for (int row = 2; row >= 0 && !overflowed; row--) {
			for (int column = 1; column >= 0 && !overflowed; column--) {
				if (sourceType >= kMatrixScale && multiplyFixedChecked(destination.m[row][column], source.m[column][column], destination.m[row][column])) {
					overflowed = true;
					break;
				}

				if (sourceType & 1) {
					if (row == 2) {
						if (destinationType == kMatrixPerspective)
							overflowed = multiplyFractAccumulate(destination.m[2][2], source.m[2][column], destination.m[2][column]);
						else
							overflowed = addOverflowed(source.m[2][column], destination.m[2][column]);
					} else if (destinationType == kMatrixPerspective) {
						overflowed = multiplyFractAccumulate(destination.m[row][2], source.m[2][column], destination.m[row][column]);
					}
				}
			}
		}

		if (!overflowed)
			return;

		destination = saved;
	} else if (sourceType < kMatrixPerspective) {
		// The source rotates (and perhaps moves)
		Matrix work = destination;
		bool overflowed = false;
		for (int row = 2; row >= 0 && !overflowed; row--) {
			work.m[row][2] = destination.m[row][2];
			for (int column = 1; column >= 0 && !overflowed; column--) {
				Fixed &element = work.m[row][column];
				if (multiplyFixedChecked(destination.m[row][column], source.m[column][column], element)) {
					overflowed = true;
					break;
				}

				if (multiplyFixedAccumulate(destination.m[row][1 - column], source.m[1 - column][column], element)) {
					overflowed = true;
					break;
				}

				if (sourceType & 1) {
					if (row == 2) {
						if (destinationType == kMatrixPerspective)
							overflowed = multiplyFractAccumulate(destination.m[2][2], source.m[2][column], work.m[2][column]);
						else
							overflowed = addOverflowed(source.m[2][column], work.m[2][column]);
					} else if (destinationType == kMatrixPerspective) {
						overflowed = multiplyFractAccumulate(destination.m[row][2], source.m[2][column], element);
					}
				}
			}
		}

		if (!overflowed) {
			destination = work;
			return;
		}
	}

	concatWide(source, destination);
}

void matrixMultiply(Matrix &out, const Matrix &first, const Matrix &second) {
	out.m[2][2] = first.m[2][2];

	for (int row = 0; row < 2; row++) {
		for (int column = 0; column < 3; column++) {
			out.m[row][column] = sumOfThree(mulFixed16(first.m[row][0], second.m[0][column]),
					mulFixed16(first.m[row][1], second.m[1][column]), mulFixed30(first.m[row][2], second.m[2][column]));
		}
	}

	for (int column = 0; column < 2; column++) {
		out.m[2][column] = sumOfThree(second.m[2][column], mulFixed16(first.m[2][0], second.m[0][column]),
				mulFixed16(first.m[2][1], second.m[1][column]));
	}
}

int matrixInverse(const Matrix &source, Matrix &inverse) {
	MatrixType type = matrixType(source);
	const Fixed (*m)[3] = source.m;

	switch (type) {
	case kMatrixIdentity:
		inverse = source;
		return 1;

	case kMatrixTranslate:
		inverse = source;
		inverse.m[2][0] = (Fixed)(0u - (uint32)m[2][0]);
		inverse.m[2][1] = (Fixed)(0u - (uint32)m[2][1]);
		return 1;

	case kMatrixScale:
		inverse = source;
		inverse.m[0][0] = fixDiv(kOne, m[0][0]);
		inverse.m[1][1] = fixDiv(kOne, m[1][1]);
		return 1;

	case kMatrixScaleTranslate:
		inverse = source;
		inverse.m[0][0] = fixDiv(kOne, m[0][0]);
		inverse.m[1][1] = fixDiv(kOne, m[1][1]);
		inverse.m[2][0] = (Fixed)(0u - (uint32)fixDiv(m[2][0], m[0][0]));
		inverse.m[2][1] = (Fixed)(0u - (uint32)fixDiv(m[2][1], m[1][1]));
		return 1;

	case kMatrixRotate:
	case kMatrixRotateTranslate: {
		Fixed determinant = (Fixed)((uint32)fixMul(m[0][0], m[1][1]) - (uint32)fixMul(m[0][1], m[1][0]));
		inverse = source;

		if (determinant > 0x8000 || determinant < -32768) {
			Fract reciprocal = fracDiv(0x10000, determinant);
			inverse.m[0][0] = fracMul(reciprocal, m[1][1]);
			inverse.m[0][1] = fracMul(reciprocal, (Fixed)(0u - (uint32)m[0][1]));
			inverse.m[1][0] = fracMul(reciprocal, (Fixed)(0u - (uint32)m[1][0]));
			inverse.m[1][1] = fracMul(reciprocal, m[0][0]);
			if (type == kMatrixRotateTranslate) {
				Fixed horizontal = (Fixed)((uint32)fixMul(m[1][0], m[2][1]) - (uint32)fixMul(m[1][1], m[2][0]));
				Fixed vertical = (Fixed)((uint32)fixMul(m[0][1], m[2][0]) - (uint32)fixMul(m[0][0], m[2][1]));
				inverse.m[2][0] = fracMul(reciprocal, horizontal);
				inverse.m[2][1] = fracMul(reciprocal, vertical);
			}
		} else {
			// A determinant that small is inverted as a 16.16 number
			Fixed reciprocal = 0x7FFFFFFF;
			if (determinant != 0)
				reciprocal = fixDiv(kOne, determinant);

			inverse.m[0][0] = fixMul(reciprocal, m[1][1]);
			inverse.m[0][1] = fixMul(reciprocal, (Fixed)(0u - (uint32)m[0][1]));
			inverse.m[1][0] = fixMul(reciprocal, (Fixed)(0u - (uint32)m[1][0]));
			inverse.m[1][1] = fixMul(reciprocal, m[0][0]);
			if (type == kMatrixRotateTranslate) {
				Fixed horizontal = (Fixed)((uint32)fixMul(m[1][0], m[2][1]) - (uint32)fixMul(m[1][1], m[2][0]));
				Fixed vertical = (Fixed)((uint32)fixMul(m[0][1], m[2][0]) - (uint32)fixMul(m[0][0], m[2][1]));
				inverse.m[2][0] = fixMul(reciprocal, horizontal);
				inverse.m[2][1] = fixMul(reciprocal, vertical);
			}
		}

		return 1;
	}

	default:
		return inversePerspective(source, inverse);
	}
}

int transformPoints(const Matrix &matrix, Fixed *points, uint count) {
	MatrixType type = matrixType(matrix);

	switch (type) {
	case kMatrixIdentity:
		return 0;

	case kMatrixTranslate:
		for (uint i = 0; i < count; i++) {
			points[0] = saturatingAdd(matrix.m[2][0], points[0]);
			points[1] = saturatingAdd(matrix.m[2][1], points[1]);
			points += 2;
		}

		return 0;

	case kMatrixScale:
		for (uint i = 0; i < count; i++) {
			points[0] = fixMul(points[0], matrix.m[0][0]);
			points[1] = fixMul(points[1], matrix.m[1][1]);
			points += 2;
		}

		return 0;

	case kMatrixScaleTranslate:
		for (uint i = 0; i < count; i++) {
			points[0] = saturatingAdd(fixMul(points[0], matrix.m[0][0]), matrix.m[2][0]);
			points[1] = saturatingAdd(fixMul(points[1], matrix.m[1][1]), matrix.m[2][1]);
			points += 2;
		}

		return 0;

	case kMatrixRotate:
	case kMatrixRotateTranslate:
		for (uint i = 0; i < count; i++) {
			Fixed horizontal = points[0];
			Fixed vertical = points[1];
			points[0] = (Fixed)((uint32)fixMul(vertical, matrix.m[1][0]) + (uint32)fixMul(horizontal, matrix.m[0][0]) + (uint32)matrix.m[2][0]);
			points[1] = (Fixed)((uint32)fixMul(vertical, matrix.m[1][1]) + (uint32)fixMul(horizontal, matrix.m[0][1]) + (uint32)matrix.m[2][1]);
			points += 2;
		}

		return 0;

	default: {
		Fixed weight = (Fixed)((int32)((uint32)matrix.m[2][2] + 0x2000u) >> 14);
		for (uint i = 0; i < count; i++) {
			Fixed divisor = (Fixed)((uint32)fracMul(matrix.m[0][2], points[0]) + (uint32)fracMul(matrix.m[1][2], points[1]) + (uint32)weight);
			if (divisor <= 0)
				return -1;

			Fixed homogeneous[3] = { points[0], points[1], kOne };
			points[0] = dotProductDivide(homogeneous, matrix, 0, (uint32)divisor);
			points[1] = dotProductDivide(homogeneous, matrix, 1, (uint32)divisor);
			points += 2;
		}

		return 0;
	}
	}
}

bool transformRect(const Matrix &matrix, Common::Rect &rect, Fixed *quad) {
	Fixed rectangle[4] = {
		(Fixed)((uint32)(int32)rect.left << 16), (Fixed)((uint32)(int32)rect.top << 16),
		(Fixed)((uint32)(int32)rect.right << 16), (Fixed)((uint32)(int32)rect.bottom << 16)
	};
	Fixed local[8];
	Fixed *points = quad ? quad : local;
	MatrixType type = matrixType(matrix);
	bool exact = true;

	points[0] = rectangle[0];
	points[1] = rectangle[1];
	points[2] = rectangle[2];
	points[3] = rectangle[1];
	points[4] = rectangle[2];
	points[5] = rectangle[3];
	points[6] = rectangle[0];
	points[7] = rectangle[3];

	if (type != kMatrixIdentity) {
		transformPoints(matrix, points, 4);
		if (type < kMatrixScale) {
			rectangle[0] = points[0];
			rectangle[1] = points[1];
			rectangle[2] = points[4];
			rectangle[3] = points[5];
		} else {
			rectangle[0] = rectangle[2] = points[0];
			rectangle[1] = rectangle[3] = points[1];
			for (int i = 1; i < 4; i++) {
				rectangle[0] = MIN(rectangle[0], points[i * 2]);
				rectangle[2] = MAX(rectangle[2], points[i * 2]);
				rectangle[1] = MIN(rectangle[1], points[i * 2 + 1]);
				rectangle[3] = MAX(rectangle[3], points[i * 2 + 1]);
			}

			exact = type < kMatrixRotate;
		}
	}

	rect.left = fixRound(rectangle[0]);
	rect.top = fixRound(rectangle[1]);
	rect.right = fixRound(rectangle[2]);
	rect.bottom = fixRound(rectangle[3]);
	return exact;
}

namespace {

// The arithmetic of the corners wraps around like the 32 bit numbers of the original
Fixed subtractWrapped(Fixed left, Fixed right) {
	return (Fixed)((uint32)left - (uint32)right);
}

Fixed addWrapped(Fixed left, Fixed right) {
	return (Fixed)((uint32)left + (uint32)right);
}

// Whether the vector (left, right) is longer along its first axis, the comparison being made on
// magnitudes that wrap
bool magnitudeGreater(Fixed left, Fixed right) {
	if (left <= 0) {
		if (right <= 0)
			return left < right;

		return subtractWrapped(0, left) > right;
	}

	if (right <= 0)
		return left > subtractWrapped(0, right);

	return left > right;
}

int32 wideMulDiv(int32 left, int32 right, int32 divisor) {
	return divideWide((int64)left * right, divisor);
}

// The matrix of the unit square onto the quadrilateral of the points, its columns divided by the
// scales so that both quadrilaterals of a mapping use the same unit
void unitFrameProjective(const Fixed *points, Matrix &matrix, Fixed horizontalScale, Fixed verticalScale) {
	const int32 diagonalX = subtractWrapped(points[4], points[0]);
	const int32 diagonalY = subtractWrapped(points[5], points[1]);
	const int32 firstX = subtractWrapped(points[4], points[2]);
	const int32 firstY = subtractWrapped(points[5], points[3]);
	const int32 secondX = subtractWrapped(points[4], points[6]);
	const int32 secondY = subtractWrapped(points[5], points[7]);
	Fract perspectiveX = 0;
	Fract perspectiveY = 0;

	// The system is solved along the axis of larger magnitude; a term stays 0 when its divisor is 0
	if (magnitudeGreater(secondX, secondY)) {
		const int32 denominator = subtractWrapped(wideMulDiv(firstX, secondY, secondX), firstY);
		if (denominator != 0) {
			const int32 term = wideMulDiv(subtractWrapped(diagonalX, firstX), secondY, secondX);
			perspectiveX = fracDiv(addWrapped(subtractWrapped(firstY, diagonalY), term), denominator);
		}
	} else {
		const int32 denominator = subtractWrapped(firstX, wideMulDiv(firstY, secondX, secondY));
		if (denominator != 0) {
			const int32 term = wideMulDiv(subtractWrapped(diagonalY, firstY), secondX, secondY);
			perspectiveX = fracDiv(subtractWrapped(subtractWrapped(diagonalX, firstX), term), denominator);
		}
	}

	if (!magnitudeGreater(firstX, firstY)) {
		const int32 denominator = subtractWrapped(wideMulDiv(secondY, firstX, firstY), secondX);
		if (denominator != 0) {
			const int32 term = wideMulDiv(subtractWrapped(diagonalY, secondY), firstX, firstY);
			perspectiveY = fracDiv(addWrapped(subtractWrapped(secondX, diagonalX), term), denominator);
		}
	} else {
		const int32 denominator = subtractWrapped(secondY, wideMulDiv(secondX, firstY, firstX));
		if (denominator != 0) {
			const int32 term = wideMulDiv(subtractWrapped(diagonalX, secondX), firstY, firstX);
			perspectiveY = fracDiv(subtractWrapped(subtractWrapped(diagonalY, secondY), term), denominator);
		}
	}

	matrix.m[0][0] = fixDiv(addWrapped(fracMul(perspectiveY, points[6]), subtractWrapped(points[6], points[0])), horizontalScale);
	matrix.m[0][1] = fixDiv(addWrapped(fracMul(perspectiveY, points[7]), subtractWrapped(points[7], points[1])), horizontalScale);
	matrix.m[0][2] = fixDiv(perspectiveY, horizontalScale);
	matrix.m[1][0] = fixDiv(addWrapped(fracMul(perspectiveX, points[2]), subtractWrapped(points[2], points[0])), verticalScale);
	matrix.m[1][1] = fixDiv(addWrapped(fracMul(perspectiveX, points[3]), subtractWrapped(points[3], points[1])), verticalScale);
	matrix.m[1][2] = fixDiv(perspectiveX, verticalScale);
	matrix.m[2][0] = points[0];
	matrix.m[2][1] = points[1];
	matrix.m[2][2] = kFractOne;
}

} // End of anonymous namespace

void matrixFromQuads(Matrix &matrix, const Fixed source[8], const Fixed destination[8]) {
	// The scale factors of the edges of the source: the length of the first edge, and how far the
	// third corner is from it
	const int32 edgeX = subtractWrapped(source[2], source[0]);
	const int32 edgeY = subtractWrapped(source[3], source[1]);
	const Fixed length = (Fixed)hypotenuse(edgeX, edgeY);
	const int32 otherX = subtractWrapped(source[1], source[7]);
	const int32 otherY = subtractWrapped(source[6], source[0]);
	const Fixed width = divideWide((int64)edgeX * otherX + (int64)edgeY * otherY, length);

	Matrix frame;
	unitFrameProjective(source, frame, width, length);
	matrixInverse(frame, matrix);
	unitFrameProjective(destination, frame, width, length);
	matrixConcat(frame, matrix);
}

} // End of namespace QuickTime
