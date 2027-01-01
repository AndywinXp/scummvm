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

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/gx_path.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

typedef QuickTime::AtomContainer::Atom Atom;

const OSType kTagFlag = MKTAG('f', 'l', 'a', 'g');
const OSType kTagTurn = MKTAG('i', 'n', 'r', 'o');
const OSType kTagPath = MKTAG('p', 'a', 't', 'h');
const OSType kTagZero = MKTAG('z', 'e', 'r', 'o');

// The size of the header of a chunk of the data: its size, which counts the header, and its type
const uint32 kChunkHeaderSize = 8;

// The largest path that is kept; a chunk that claims more cannot be allocated
const uint32 kMaxPathSize = 0x10000000;

double fixedToDouble(Fixed value) {
	return (double)value * 0.0000152587890625;
}

// A double as a 16.16 number the way the Toolbox rounds it: the number is added to a power of two
// and the bits of the sum are read. A number that is too large to fit saturates, and so does one
// that is not a number.
Fixed doubleToFixed(double value) {
	union {
		double value;
		uint64 bits;
	} number;

	number.value = value;
	const bool negative = (number.bits >> 63) != 0;
	number.bits &= UINT64_C(0x7FFFFFFFFFFFFFFF);

	const Fixed saturated = negative ? (Fixed)0x80000000u : 0x7FFFFFFF;
	const uint32 exponent = (uint32)(number.bits >> 32) & 0x7FF00000u;
	if (exponent == 0x7FF00000u)
		return saturated;

	if (exponent == 0)
		return 0;

	union {
		double value;
		uint64 bits;
	} biased;

	biased.value = number.value + 34359738368.0;
	if (((uint32)(biased.bits >> 32) & 0xFFFFFu) != 0)
		return saturated;

	const uint32 magnitude = (uint32)biased.bits >> 1;
	return negative ? (Fixed)(0u - magnitude) : (Fixed)magnitude;
}

/**
 * The tweens of a path ('gxfp', 'gxmr', 'gxmt', 'gxpr', 'gxxy' and 'gxyx'): a point that moves along a
 * QuickDraw GX path, as its position, as the matrix that places an object on the path (a
 * move, a turn to follow the direction, or both) or, for the two others, as one coordinate of
 * the path found from the other.
 *
 * The data of the tween is a series of chunks, of which the one of the type 'path' holds the
 * path. The atoms 'flag' (the values are then the differences from the previous ones) and
 * 'inro' (a turn, in whole turns, added to the direction) belong to the tween atom.
 */
class PathTweener : public Tweener {
public:
	PathTweener(OSType type, Version version) : _type(type), _path(version), _pathLength(0), _coordinateRange(0), _lastCoordinate(0),
			_relative(false), _rotationEnabled(false) {
		_lastPoint[0] = _lastPoint[1] = 0;
		_start[0] = _start[1] = 0;
		matrixIdentity(_rotation);
	}

	ComponentResult initialize(const QuickTime::AtomContainer &container, Atom tweenAtom, Atom dataAtom) override {
		uint32 dataSize = 0;
		const byte *data = dataAtom ? container.dataOf(dataAtom, dataSize) : nullptr;
		if (!data)
			dataSize = 0;

		const Atom flagAtom = container.findChild(tweenAtom, kTagFlag, 1);
		if (flagAtom) {
			byte raw[4];
			if (container.copyData(flagAtom, raw, sizeof(raw)) < 0)
				return kParamErr;

			// The first byte of the number, whose lowest bit is the flag
			_relative = (raw[0] & 1) != 0;
		}

		_rotationEnabled = false;
		const Atom turnAtom = container.findChild(tweenAtom, kTagTurn, 1);
		if (turnAtom) {
			byte raw[4];
			if (container.copyData(turnAtom, raw, sizeof(raw)) < 0)
				return kParamErr;

			const Fixed turns = (Fixed)READ_BE_UINT32(raw);
			matrixIdentity(_rotation);
			rotateMatrixByDegrees(_rotation, fixMul(turns, long2Fix(360)));
			_rotationEnabled = true;
		}

		if (!dataSize)
			return kNoErr;

		// The chunks go one after the other up to the path; a chunk of the type 'zero' stops the search
		uint32 offset = 0;
		uint32 chunkSize = 0;
		uint32 chunkType = 0;
		const byte *payload = data;
		while (chunkType != kTagPath) {
			offset += chunkSize;
			if (dataSize < kChunkHeaderSize || offset > dataSize - kChunkHeaderSize)
				return kInvalidMedia;

			chunkSize = READ_BE_UINT32(data + offset);
			chunkType = READ_BE_UINT32(data + offset + 4);
			payload = data + offset + kChunkHeaderSize;
			if (chunkType == kTagZero || (chunkSize == 0 && chunkType != kTagPath))
				return kInvalidMedia;
		}

		// The path takes as many bytes as the size of the chunk says, the header included; the ones
		// past the data of the atom are zero
		if (chunkSize > kMaxPathSize)
			return kMemFullErr;

		Common::Array<byte> bytes;
		bytes.resize(chunkSize);
		const uint32 available = dataSize - (uint32)(payload - data);
		for (uint32 i = 0; i < chunkSize && i < available; i++)
			bytes[i] = payload[i];

		_path.load(bytes.data(), chunkSize);

		const uint32 count = _path.pointCount();
		Fixed point[2] = {0, 0};
		Fixed lastPoint[2] = {0, 0};
		bool onCurve = false;
		bool lastOnCurve = false;
		_path.point(0, point, onCurve);
		_path.point(count - 1, lastPoint, lastOnCurve);

		_pathLength = _path.length();
		matrixIdentity(_matrix);

		ComponentResult result = kNoErr;
		if (_type == kTweenPathMatrixTranslationRotation || _type == kTweenPathPoint || _type == kTweenPathMatrixTranslation) {
			if (_relative) {
				_lastPoint[0] = point[0];
				_lastPoint[1] = point[1];
			}
		} else if (_type == kTweenPathXToY || _type == kTweenPathYToX) {
			_start[0] = point[0];
			_start[1] = point[1];

			// The coordinate has to be found along a path that starts and ends on the curve
			if (!onCurve || !lastOnCurve) {
				result = kInvalidMedia;
			} else {
				const bool xToY = _type == kTweenPathXToY;
				_coordinateRange = (Fixed)((uint32)lastPoint[xToY ? 0 : 1] - (uint32)point[xToY ? 0 : 1]);
				if (_relative)
					_lastCoordinate = point[xToY ? 1 : 0];
			}
		}

		return result;
	}

	ComponentResult doTween(Fixed percent, TweenOutput &output) override {
		// A tween whose path was not read makes no value
		if (!_path.isLoaded())
			return kNoErr;

		if (_type == kTweenPathXToY || _type == kTweenPathYToX) {
			const bool xToY = _type == kTweenPathXToY;
			const Fixed along = fixMul(percent, _coordinateRange);
			const Fixed coordinate = (Fixed)((uint32)_start[xToY ? 0 : 1] + (uint32)along);

			Fixed found = (Fixed)_path.findCoordinate(coordinate, xToY);
			if (_relative) {
				const Fixed current = found;
				found = (Fixed)((uint32)found - (uint32)_lastCoordinate);
				_lastCoordinate = current;
			}

			output.setInt32(found);
			return kNoErr;
		}

		matrixIdentity(_matrix);
		Fixed point[2] = {0, 0};
		Fixed tangent[2] = {0, 0};
		_path.pointAtLength(fixMul(percent, _pathLength), point, tangent);

		if (_relative) {
			const Fixed current[2] = {point[0], point[1]};
			point[0] = (Fixed)((uint32)point[0] - (uint32)_lastPoint[0]);
			point[1] = (Fixed)((uint32)point[1] - (uint32)_lastPoint[1]);
			_lastPoint[0] = current[0];
			_lastPoint[1] = current[1];
		}

		if (_type == kTweenPathPoint) {
			output.set(point, sizeof(point));
			return kNoErr;
		}

		if (_type != kTweenPathMatrixTranslation) {
			setRotationFromTangent(tangent);
			if (_rotationEnabled)
				matrixConcat(_rotation, _matrix);
		}

		if (_type != kTweenPathMatrixRotation) {
			_matrix.m[2][0] = point[0];
			_matrix.m[2][1] = point[1];
		}

		output.set(_matrix.m, sizeof(_matrix.m));
		return kNoErr;
	}

private:
	OSType _type;
	GxPath _path;
	Fixed _pathLength;
	Matrix _matrix;
	Fixed _lastPoint[2]; // The previous point, for the tweens that give the differences
	Fixed _start[2];
	Fixed _coordinateRange; // How far the path goes along the coordinate that is tweened
	Fixed _lastCoordinate;
	bool _relative;
	bool _rotationEnabled;
	Matrix _rotation;

	// The direction of the path as the turn of the matrix. The y component goes through a single
	// precision number.
	void setRotationFromTangent(const Fixed tangent[2]) {
		const double value = fixedToDouble(tangent[0]);
		const float negatedY = (float)-fixedToDouble(tangent[1]);

		_matrix.m[0][0] = doubleToFixed(value);
		_matrix.m[0][1] = doubleToFixed(-(double)negatedY);
		_matrix.m[1][0] = doubleToFixed((double)negatedY);
		_matrix.m[1][1] = doubleToFixed(value);
	}
};

} // End of anonymous namespace

Tweener *createPathTweener(OSType type, Version version) {
	return new PathTweener(type, version);
}

} // End of namespace QuickTimeModern
