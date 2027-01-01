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

#include "video/quicktime/modern/tween_types.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

typedef QuickTime::AtomContainer::Atom Atom;

// The error of an atom that has children when its data is asked for
const ComponentResult kAtomHasChildren = -2102;

// The sizes of the values of the built-in kinds in the data atom, which holds two of them
const uint32 kShortSize = 2;
const uint32 kLongSize = 4;
const uint32 kPointSize = 4;
const uint32 kFixedPointSize = 8;
const uint32 kRectSize = 8;
const uint32 kRgbColorSize = 6;
const uint32 kGraphicsModeSize = 10;
const uint32 kMatrixSize = 36;

int16 readInt16(const byte *data, uint32 offset) {
	return (int16)READ_BE_UINT16(data + offset);
}

uint16 readUint16(const byte *data, uint32 offset) {
	return READ_BE_UINT16(data + offset);
}

int32 readInt32(const byte *data, uint32 offset) {
	return (int32)READ_BE_UINT32(data + offset);
}

// The start of a value plus the part of the way to its end that the percent says, in the number of
// the kind
int16 interpolate(int16 start, int16 end, Fixed percent) {
	return (int16)(start + fixMul((int32)end - (int32)start, percent));
}

uint16 interpolate(uint16 start, uint16 end, Fixed percent) {
	return (uint16)(start + fixMul((int32)end - (int32)start, percent));
}

int32 interpolate(int32 start, int32 end, Fixed percent) {
	return (int32)((uint32)start + (uint32)fixMul((Fixed)((uint32)end - (uint32)start), percent));
}

// The percent as a floating point number: 1.0 for 0x10000
double percentAsDouble(Fixed percent) {
	return (double)(percent & 0xFFFF) * 0.0000152587890625 + (double)(percent >> 16);
}

ComponentResult tweenShort(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kShortSize)
		return kParamErr;

	output.setInt16(interpolate(readInt16(data, 0), readInt16(data, 2), percent));
	return kNoErr;
}

ComponentResult tweenLong(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kLongSize)
		return kParamErr;

	output.setInt32(interpolate(readInt32(data, 0), readInt32(data, 4), percent));
	return kNoErr;
}

float floatFromBits(uint32 bits) {
	float value;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

ComponentResult tweenFloat(const byte *data, uint32 size, Fixed percent, Version version, TweenOutput &output) {
	if (size < 8)
		return kParamErr;

	const double fraction = percentAsDouble(percent);
	if (version < kVersion4_12) {
		// The numbers are not read as the floating point numbers that the file holds: the bytes are
		// taken as a number of the host, turned into a whole number, swapped, and the whole numbers
		// are interpolated
		const uint32 startBits = (uint32)READ_LE_UINT32(data);
		const uint32 endBits = (uint32)READ_LE_UINT32(data + 4);
		const uint32 start = SWAP_BYTES_32((uint32)(int32)(int64)floatFromBits(startBits));
		const uint32 end = SWAP_BYTES_32((uint32)(int32)(int64)floatFromBits(endBits));
		output.setFloat((float)((double)start + fraction * ((double)end - (double)start)));
		return kNoErr;
	}

	const double start = floatFromBits(READ_BE_UINT32(data));
	const double end = floatFromBits(READ_BE_UINT32(data + 4));
	output.setFloat((float)(fraction * (end - start) + start));
	return kNoErr;
}

double doubleFromBits(uint64 bits) {
	double value;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

ComponentResult tweenDouble(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 16)
		return kParamErr;

	const double start = doubleFromBits(READ_BE_UINT64(data));
	const double end = doubleFromBits(READ_BE_UINT64(data + 8));
	output.setDouble(percentAsDouble(percent) * (end - start) + start);
	return kNoErr;
}

ComponentResult tweenPoint(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kPointSize)
		return kParamErr;

	int16 value[2];
	for (int i = 0; i < 2; i++)
		value[i] = interpolate(readInt16(data, 2 * i), readInt16(data, kPointSize + 2 * i), percent);

	output.set(value, sizeof(value));
	return kNoErr;
}

ComponentResult tweenFixedPoint(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kFixedPointSize)
		return kParamErr;

	int32 value[2];
	for (int i = 0; i < 2; i++)
		value[i] = interpolate(readInt32(data, 4 * i), readInt32(data, kFixedPointSize + 4 * i), percent);

	output.set(value, sizeof(value));
	return kNoErr;
}

ComponentResult tweenRect(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kRectSize)
		return kParamErr;

	int16 value[4];
	for (int i = 0; i < 4; i++)
		value[i] = interpolate(readInt16(data, 2 * i), readInt16(data, kRectSize + 2 * i), percent);

	output.set(value, sizeof(value));
	return kNoErr;
}

ComponentResult tweenRgbColor(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kRgbColorSize)
		return kParamErr;

	uint16 value[3];
	for (int i = 0; i < 3; i++)
		value[i] = interpolate(readUint16(data, 2 * i), readUint16(data, kRgbColorSize + 2 * i), percent);

	output.set(value, sizeof(value));
	return kNoErr;
}

// The graphics mode of the start, with the colour between the two
ComponentResult tweenGraphicsMode(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kGraphicsModeSize)
		return kParamErr;

	// The mode and the red, green and blue that follow it, in the same bytes as QuickTime handed
	// them on
	byte value[kGraphicsModeSize];
	const uint32 mode = READ_BE_UINT32(data);
	memcpy(value, &mode, 4);
	for (int i = 0; i < 3; i++) {
		const uint16 color = interpolate(readUint16(data, 4 + 2 * i), readUint16(data, kGraphicsModeSize + 4 + 2 * i), percent);
		memcpy(value + 4 + 2 * i, &color, 2);
	}

	output.set(value, sizeof(value));
	return kNoErr;
}

ComponentResult tweenMatrix(const byte *data, uint32 size, Fixed percent, TweenOutput &output) {
	if (size < 2 * kMatrixSize)
		return kParamErr;

	int32 value[9];
	for (int i = 0; i < 9; i++)
		value[i] = interpolate(readInt32(data, 4 * i), readInt32(data, kMatrixSize + 4 * i), percent);

	output.set(value, sizeof(value));
	return kNoErr;
}


// The sine and the cosine of an angle in radians (16.16) as 2.30 numbers, the way the Toolbox makes
// them: the part of the angle in its eighth of the circle goes through a polynomial that is added
// to a power of two, so that the bits of the sum hold the number
uint64 sumBits(bool sineLike, uint32 octant, uint32 remainder) {
	volatile double argument = (octant & 1u) ? (double)(int32)(0x19220u - remainder) : (double)(int32)remainder;
	argument = argument * 7.62939453125e-06;
	volatile double square = argument * argument;
	volatile double accumulator;

	if (sineLike) {
		accumulator = square * 0.2598898155860769;
		accumulator = accumulator - 1.3328129532011865;
		accumulator = accumulator * square;
		accumulator = accumulator + 1.9999899949540323;
		accumulator = accumulator * argument;
		accumulator = accumulator + 4194304.0;
	} else {
		accumulator = square * -0.08702605744713808;
		accumulator = accumulator + 0.666500711384623;
		accumulator = accumulator * square;
		accumulator = accumulator - 1.999995791183554;
		accumulator = accumulator * square;
		accumulator = accumulator + 4194305.0;
	}

	union {
		double value;
		uint64 bits;
	} stored;
	stored.value = accumulator;
	return stored.bits;
}

Fract fracSine(Fixed radians) {
	uint32 magnitude = (uint32)radians;
	uint32 octant;
	uint32 remainder;
	if (magnitude & 0x80000000u) {
		magnitude = 0u - magnitude;
		octant = ((magnitude / 0xC910u) + 4u) & 7u;
		remainder = magnitude % 0x19220u;
	} else {
		octant = (uint32)(radians / 0xC910) & 7u;
		remainder = (uint32)(radians % 0x19220);
	}

	// The sine is the first polynomial in the octants 0, 3, 4 and 7 and the second in the others,
	// and it is negative in the second half
	const bool sineLike = octant == 0 || octant == 3 || octant == 4 || octant == 7;
	const uint32 bits = (uint32)sumBits(sineLike, octant, remainder);
	return octant >= 4 ? (Fract)(0u - bits) : (Fract)bits;
}

Fract fracCosine(Fixed radians) {
	uint32 magnitude = (uint32)radians;
	if (magnitude & 0x80000000u)
		magnitude = 0u - magnitude;

	const uint32 octant = (magnitude / 0xC910u) & 7u;
	const bool sineLike = octant == 1 || octant == 2 || octant == 5 || octant == 6;
	const uint32 bits = (uint32)sumBits(sineLike, octant, magnitude % 0x19220u);
	return octant >= 2 && octant <= 5 ? (Fract)(0u - bits) : (Fract)bits;
}

// The quotient of a product by a number, rounded to the nearest and away from 0 at the half, with
// the answer of the Toolbox for a result that does not fit in 32 bits
int32 mulDivRounded(int32 value, int32 multiplier, int32 divisor) {
	if (divisor == 0)
		return ((int64)value * multiplier) < 0 ? (int32)0x80000000 : 0x7FFFFFFF;

	const bool negative = (((int64)value * multiplier) < 0) != (divisor < 0);
	const uint64 magnitude = (uint64)((int64)value * multiplier < 0 ? -((int64)value * multiplier) : (int64)value * multiplier);
	const uint64 divisorMagnitude = (uint64)(divisor < 0 ? -(int64)divisor : (int64)divisor);
	const uint64 quotient = (magnitude + (divisorMagnitude >> 1)) / divisorMagnitude;
	if (quotient >= 0x80000000ull)
		return negative ? (int32)0x80000000 : 0x7FFFFFFF;

	return negative ? -(int32)quotient : (int32)quotient;
}

void rotateMatrix(Matrix &matrix, Fixed degrees) {
	Fixed reduced = degrees;
	if ((uint32)degrees >= 0x1680000u) {
		reduced = degrees % 0x1680000;
		if (reduced < 0)
			reduced += 0x1680000;
	}

	const Fixed radians = mulDivRounded(reduced, 0xC910, 0x2D0000);
	const Fract cosine = fracCosine(radians);
	const Fract sine = fracSine(radians);
	for (int row = 0; row < 3; row++) {
		const Fixed first = matrix.m[row][0];
		const Fixed second = matrix.m[row][1];
		matrix.m[row][0] = (Fixed)((uint32)fracMul(cosine, first) - (uint32)fracMul(sine, second));
		matrix.m[row][1] = (Fixed)((uint32)fracMul(cosine, second) + (uint32)fracMul(sine, first));
	}
}

// The 'spin' tween: a rotation about the origin; the data hold the angle at the start and the
// number of turns, both in full turns (16.16)
class SpinTweener : public Tweener {
public:
	SpinTweener() : _startAngle(0), _rotations(0) {}

	ComponentResult initialize(const QuickTime::AtomContainer &container, Atom tweenAtom, Atom dataAtom) override {
		uint32 size = 0;
		const byte *data = container.dataOf(dataAtom, size);
		if (!data || size != 8) {
			_rotations = 0;
			return data ? kParamErr : kAtomHasChildren;
		}

		_startAngle = (Fixed)READ_BE_UINT32(data);
		_rotations = (Fixed)READ_BE_UINT32(data + 4);
		return kNoErr;
	}

	ComponentResult doTween(Fixed percent, TweenOutput &output) override {
		Matrix matrix;
		matrixIdentity(matrix);

		// Only the part of the angle that is less than a turn counts
		const uint32 angle = (uint32)_startAngle + (uint32)fixMul(percent, _rotations);
		rotateMatrix(matrix, fixMul((Fixed)(angle & 0xFFFF), long2Fix(360)));
		output.set(matrix.m, sizeof(matrix.m));
		return kNoErr;
	}

private:
	Fixed _startAngle;
	Fixed _rotations;
};

// The 'atom' tween: the data atom holds a number of atoms of one type, and the percent picks one of
// them. The atom 'type' of the data names the type of the atoms of the list and 'daty' the kind of
// value that each holds (a tween type); the value goes out as it was read, swapped to the byte
// order of the host
class ListTweener : public Tweener {
public:
	ListTweener() : _container(nullptr), _dataAtom(0), _atomType(0), _valueType(0), _count(0) {}

	ComponentResult initialize(const QuickTime::AtomContainer &container, Atom tweenAtom, Atom dataAtom) override {
		_container = nullptr;
		_dataAtom = dataAtom;
		if (!dataAtom)
			return kParamErr;

		uint32 value = 0;
		ComponentResult error = readNumber(container, container.findChild(dataAtom, MKTAG('t', 'y', 'p', 'e'), 1), value);
		if (error != kNoErr)
			return error;

		_atomType = value;
		error = readNumber(container, container.findChild(dataAtom, MKTAG('d', 'a', 't', 'y'), 1), value);
		if (error != kNoErr)
			return error;

		_valueType = value;
		_count = (uint16)container.countChildren(dataAtom, _atomType);
		_container = &container;
		_swapped.clear();
		return kNoErr;
	}

	ComponentResult doTween(Fixed percent, TweenOutput &output) override {
		if (!_container)
			return kParamErr;

		// The percent of the number of values, in whole values; a part of a value that is more than
		// the lowest bit moves on to the next
		const Fixed position = fixMul(percent, long2Fix(_count));
		int16 index = (int16)(position >> 16);
		if ((position & 0xFFFE) != 0)
			index = (int16)(index + 1);

		if (!index)
			index = 1;

		const Atom atom = index > 0 ? _container->findChild(_dataAtom, _atomType, (uint)index) : 0;
		uint32 size = 0;
		const byte *data = atom ? _container->dataOf(atom, size) : nullptr;
		if (!data)
			return kAtomHasChildren;

		Common::Array<byte> value;
		value.resize(size);
		for (uint32 i = 0; i < size; i++)
			value[i] = data[i];

		if (!fitsAtom(value, size))
			return kParamErr;

		return convert(index, value, output);
	}

private:
	const QuickTime::AtomContainer *_container;
	Atom _dataAtom;
	OSType _atomType;
	uint32 _valueType;
	uint16 _count;
	Common::Array<uint8> _swapped;   // For each value of a list of matrices, whether the last answer left it swapped in the atom.

	// A number of exactly 4 bytes in an atom that holds no atoms
	static ComponentResult readNumber(const QuickTime::AtomContainer &container, Atom atom, uint32 &value) {
		uint32 size = 0;
		const byte *data = atom ? container.dataOf(atom, size) : nullptr;
		if (!data)
			return atom ? kAtomHasChildren : kParamErr;

		if (size != 4)
			return kParamErr;

		value = READ_BE_UINT32(data);
		return kNoErr;
	}

	// Whether the atom holds the bytes that the kind of value needs
	bool fitsAtom(const Common::Array<byte> &value, uint32 size) const {
		uint32 needed;
		switch (_valueType) {
		case kTweenShort:
			needed = 2;
			break;
		case kTweenLong:
		case kTweenFixed:
		case kTweenPoint:
		case kTweenFloat:
			needed = 4;
			break;
		case kTweenRect:
		case kTweenDouble:
		case kTweenFixedPoint:
			needed = 8;
			break;
		case kTweenRegion: {
			// The size of the region in its first word, then eight bytes of bounds and the rows
			if (size < 2)
				return false;

			const uint16 regionSize = READ_BE_UINT16(value.data());
			const uint16 rest = (uint16)(regionSize - 2);
			needed = 2;
			if (rest >= 8)
				needed = (uint32)(5 + (uint16)((uint16)(rest - 8) >> 1)) * 2u;

			break;
		}
		case kTweenMatrix:
			needed = 36;
			break;
		case kTweenRgbColor:
			needed = 6;
			break;
		case kTweenGraphicsMode:
			needed = 10;
			break;
		default:
			return true;
		}

		return needed <= size;
	}

	static void toHost16(Common::Array<byte> &bytes, uint offset) {
		WRITE_UINT16(&bytes[offset], READ_BE_UINT16(&bytes[offset]));
	}

	static void toHost32(Common::Array<byte> &bytes, uint offset) {
		WRITE_UINT32(&bytes[offset], READ_BE_UINT32(&bytes[offset]));
	}

	// Turn the bytes of the value from the byte order of the file to the one of the host
	ComponentResult convert(int16 index, Common::Array<byte> &value, TweenOutput &output) {
		switch (_valueType) {
		case kTweenShort:
			toHost16(value, 0);
			break;
		case kTweenLong:
		case kTweenFixed:
			toHost32(value, 0);
			break;
		case kTweenPoint:
			toHost16(value, 0);
			toHost16(value, 2);
			break;
		case kTweenRect:
			for (uint i = 0; i < 4; i++)
				toHost16(value, 2 * i);

			break;
		case kTweenRegion: {
			// The size of the region, its bounds, and as many words of rows as the size says it has
			const uint16 regionSize = READ_BE_UINT16(value.data());
			toHost16(value, 0);
			const uint16 rest = (uint16)(regionSize - 2);
			if (rest >= 8) {
				for (uint i = 1; i < 5; i++)
					toHost16(value, 2 * i);

				const uint words = (uint16)((uint16)(rest - 8) >> 1);
				for (uint i = 0; i < words; i++)
					toHost16(value, 10 + 2 * i);
			}

			break;
		}
		case kTweenMatrix:
			matrixAnswer(index, value);
			break;
		case kTweenRgbColor:
			toHost16(value, 0);
			toHost16(value, 2);
			toHost16(value, 4);
			break;
		case kTweenGraphicsMode:
			toHost32(value, 0);
			toHost16(value, 4);
			toHost16(value, 6);
			toHost16(value, 8);
			break;
		case kTweenFloat: {
			// The bits are taken for a whole number that the float is made of
			const uint32 whole = READ_BE_UINT32(value.data());
			const float number = (float)(int64)(uint64)whole;
			memcpy(value.data(), &number, sizeof(number));
			break;
		}
		case kTweenDouble:
			WRITE_UINT64(value.data(), READ_BE_UINT64(value.data()));
			break;
		case kTweenFixedPoint:
			toHost32(value, 0);
			toHost32(value, 4);
			break;
		default:
			return kParamErr;
		}

		output.set(value.data(), value.size());
		return kNoErr;
	}

	// The matrix of a list is turned to the byte order of the host in the atom, where it stays, and
	// not in the answer: the answer is the bytes as the atom has them, which are the ones of the
	// file the first time and the ones of the host the next, and so on
	void matrixAnswer(int16 index, Common::Array<byte> &value) {
		if (_swapped.empty())
			_swapped.resize(_count + 1u);

		uint8 &swapped = _swapped[(uint)index <= _count ? (uint)index : 0];
		if (swapped) {
			for (uint i = 0; i < 9; i++)
				toHost32(value, 4 * i);
		}

		swapped = !swapped;
	}
};

} // End of anonymous namespace

void rotateMatrixByDegrees(Matrix &matrix, Fixed degrees) {
	rotateMatrix(matrix, degrees);
}

void TweenOutput::set(const void *data, uint32 size) {
	_bytes.resize(size);
	if (size)
		memcpy(_bytes.data(), data, size);
}

int32 TweenOutput::int32Value() const {
	if (_bytes.size() < sizeof(int32))
		return 0;

	int32 value;
	memcpy(&value, _bytes.data(), sizeof(value));
	return value;
}

ComponentResult tweenBuiltinValue(uint32 type, const byte *data, uint32 size, Fixed percent, Version version, TweenOutput &output) {
	switch (type) {
	case kTweenShort:
		return tweenShort(data, size, percent, output);
	case kTweenLong:
	case kTweenFixed:
		return tweenLong(data, size, percent, output);
	case kTweenPoint:
		return tweenPoint(data, size, percent, output);
	case kTweenRect:
		return tweenRect(data, size, percent, output);
	case kTweenMatrix:
		return tweenMatrix(data, size, percent, output);
	case kTweenRgbColor:
		return tweenRgbColor(data, size, percent, output);
	case kTweenGraphicsMode:
		return tweenGraphicsMode(data, size, percent, output);
	case kTweenFloat:
		return tweenFloat(data, size, percent, version, output);
	case kTweenDouble:
		return tweenDouble(data, size, percent, output);
	case kTweenFixedPoint:
		return tweenFixedPoint(data, size, percent, output);
	default:
		return kParamErr;
	}
}

Tweener *createListTweener() {
	return new ListTweener();
}

Tweener *createSpinTweener() {
	return new SpinTweener();
}

} // End of namespace QuickTimeModern
