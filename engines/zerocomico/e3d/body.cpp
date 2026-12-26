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

#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/body.h"

namespace ZeroComico {
namespace E3d {

static const int kMeshPartTag = kTagMesh;
static const int kDummyPartTag = kTagDummyPart;
static const int32 kChunkEnd = -4864;
static const int32 kRangeMarker = -252702156;

static int32 readInt32(const void *data) {
	return (int32)READ_LE_UINT32(static_cast<const uint8 *>(data));
}

static float readFloat32(const void *data) {
	uint32 bits = READ_LE_UINT32(static_cast<const uint8 *>(data));
	float value;

	memcpy(&value, &bits, sizeof(value));

	return value;
}

static float readKeyFloat(const float *data, int index) {
	return readFloat32(data + index);
}

static Animation *findAnimation(Body *body, const char *animationName) {
	Animation *animation = body->_animationHead;
	while (animation) {
		if (!scumm_stricmp(animationName, animation->_name))
			return animation;

		animation = static_cast<Animation *>(animation->_nextLink);
	}

	return nullptr;
}

static SequenceNode *appendSequenceNode(LinkedList *list, Animation *animation) {
	SequenceNode *node = new SequenceNode();

	node->animation = animation;

	if (list->_head) {
		list->_tail->next = node;
		node->prev = list->_tail;
		node->next = nullptr;
		list->_tail = node;
		list->_count++;
	} else {
		list->_head = node;
		list->_tail = node;
		node->next = nullptr;
		node->prev = nullptr;
		list->_count = 1;
	}

	return node;
}

float *ScalarTrack::setFirstTangent(float *first, float *second, float *third) {
	float span = third[4] - first[4];
	float timeSpan = *third - *first;

	first[6] = ((0.25f - (*second - *first) / (timeSpan + timeSpan)) * span + (second[4] - first[4] - span * 0.5f) * 1.5f + span * 0.5f) * (1.0f - first[1]);

	return first;
}

float *ScalarTrack::setLastTangent(float *previous, float *beforeLast, float *last) {
	float span = last[4] - previous[4];
	float timeSpan = *last - *previous;

	last[5] = ((0.25f - (*last - *beforeLast) / (timeSpan + timeSpan)) * span + (last[4] - beforeLast[4] - span * 0.5f) * 1.5f + span * 0.5f) * (1.0f - last[1]);

	return last;
}

float *ScalarTrack::setTwoKeyTangentOut(float *first, float *second) {
	first[6] = (second[4] - first[4]) * (1.0f - first[1]);

	return first;
}

float *ScalarTrack::setTwoKeyTangentIn(float *first, float *second) {
	second[5] = (second[4] - first[4]) * (1.0f - second[1]);

	return second;
}

void ScalarTrack::freeKeys() {
	if ((_flags & 1) == 0 && _keys)
		free(_keys);
}

float *ScalarTrack::load(int full, int count, float *data, int rebase, int firstFrame, int lastFrame) {
	float *cursor = data;

	_keyCount = count;

	if (count <= 0)
		return nullptr;

	if (!data)
		return nullptr;

	_keys = static_cast<float *>(malloc(28 * count));
	if (!_keys)
		return nullptr;

	_startFrame = firstFrame;

	float *key = _keys;

	if (full) {
		for (int i = 0; i < _keyCount; i++) {
			if ((double)firstFrame == readKeyFloat(cursor, 0))
				_startIndex = i;

			for (int j = 0; j < 5; j++)
				key[j] = readKeyFloat(cursor, j);

			key += 7;
			cursor += 5;
		}
	} else {
		for (int i = 0; i < _keyCount; i++) {
			memset(key, 0, 28);

			if ((double)firstFrame == readKeyFloat(cursor, 0))
				_startIndex = i;

			key[0] = readKeyFloat(cursor, 0);
			key[4] = readKeyFloat(cursor, 1);
			key += 7;
			cursor += 2;
		}
	}

	_valueDelta = _keys[7 * _keyCount - 3] - _keys[4];
	buildTangents();

	return cursor;
}

int ScalarTrack::buildTangents() {
	int result = _keyCount;
	float *key = _keys;

	if (_keyCount > 1) {
		if (result <= 2) {
			setTwoKeyTangentOut(key, key + 7);
			setTwoKeyTangentIn(_keys, _keys + 7);

			return _keyCount;
		}

		int index = 1;

		if (result - 1 > 1) {
			float *cursor = key + 18;
			float factors[4];

			do {
				AnimationTrack::computeTcbFactors(key, cursor - 11, cursor - 4, factors);

				float current = *(cursor - 7);
				float previousDelta = current - *(cursor - 14);

				index++;
				key += 7;
				cursor += 7;

				float nextDelta = *(cursor - 7) - current;

				*(cursor - 13) = factors[0] * previousDelta + nextDelta * factors[1];
				*(cursor - 12) = factors[3] * nextDelta + factors[2] * previousDelta;
			} while (index < _keyCount - 1);
		}

		setFirstTangent(_keys, _keys + 7, _keys + 14);

		float *end = _keys + 7 * _keyCount;

		setLastTangent(end - 21, end - 14, end - 7);

		return _keyCount;
	}

	return result;
}

int ScalarTrack::reset() {
	if (_keyCount > 1) {
		_keyTime = 0.0f;
		_keyDuration = (float)(int)(int64)(_keys[7 * _startIndex + 7] - _keys[7 * _startIndex]);
		_currentKey = _keys + 7 * _startIndex;

		return 1;
	}

	if (_keyCount) {
		_keyTime = 0.0f;
		_keyDuration = 0.0f;

		return 1;
	}

	return 0;
}

int ScalarTrack::evaluate(float *out, float step) {
	if (_keyCount > 1) {
		float *current = _currentKey;
		float *next = current + 7;

		if (_keyTime >= (double)_keyDuration) {
			float *end = _keys + 7 * _keyCount;
			if (next >= end) {
				*out = *(end - 3);

				return 0;
			}

			current += 7;
			_keyTime = _keyTime - _keyDuration;
			_currentKey = next;
			next += 7;
			if (next >= _keys + 7 * _keyCount) {
				_keyDuration = 1.0f;
				*out = _keys[7 * _keyCount - 3];

				return 0;
			}

			_keyDuration = (float)(int)(int64)(*next - *current);
		}

		float fraction = 1.0f;

		if (_keyDuration == 0.0f)
			warning("ScalarTrack::evaluate(): zero key duration");
		else
			fraction = _keyTime / _keyDuration;

		if (fraction > 1.0f)
			fraction = 1.0f;

		if (_keyDuration == 1.0f)
			fraction = 0.0f;

		_keyTime = step + _keyTime;

		float squared = fraction * fraction;
		float cubed = squared * fraction;
		float twiceCubed = cubed + cubed;
		float triple = squared * 3.0f;
		float basisStart = twiceCubed - triple + 1.0f;
		float basisEnd = triple - twiceCubed;
		float value = (cubed - squared) * next[5] + (fraction + (cubed - (squared + squared))) * current[6] + basisEnd * next[4] + basisStart * current[4];

		*out = value;
		_lastValue = value;

		return 1;
	}

	if (_keyCount)
		*out = _keys[4];

	return 0;
}

void *ScalarTrack::shareFrom(void *destination) {
	memcpy(destination, this, sizeof(ScalarTrack));
	static_cast<ScalarTrack *>(destination)->_flags |= 1;

	return destination;
}

float *Vec3Track::setFirstTangent(float *first, float *second, float *third) {
	float timeSpan = *third - *first;
	float firstSpan = *second - *first;
	float spanX = third[4] - first[4];
	float ease = 0.25f - firstSpan / (timeSpan + timeSpan);
	float scaleFactor = 1.0f - first[1];

	first[10] = ((second[4] - first[4] - spanX * 0.5f) * 1.5f + spanX * ease + spanX * 0.5f) * scaleFactor;

	float spanY = third[5] - first[5];

	first[11] = ((second[5] - first[5] - spanY * 0.5f) * 1.5f + spanY * ease + spanY * 0.5f) * scaleFactor;

	float spanZ = third[6] - first[6];

	first[12] = ((second[6] - first[6] - spanZ * 0.5f) * 1.5f + spanZ * ease + spanZ * 0.5f) * scaleFactor;

	return first;
}

float *Vec3Track::setLastTangent(float *previous, float *beforeLast, float *last) {
	float timeSpan = *last - *previous;
	float spanX = last[4] - previous[4];
	float ease = 0.25f - (*last - *beforeLast) / (timeSpan + timeSpan);
	float scaleFactor = 1.0f - last[1];

	last[7] = ((last[4] - beforeLast[4] - spanX * 0.5f) * 1.5f + spanX * ease + spanX * 0.5f) * scaleFactor;

	float spanY = last[5] - previous[5];

	last[8] = ((last[5] - beforeLast[5] - spanY * 0.5f) * 1.5f + spanY * ease + spanY * 0.5f) * scaleFactor;

	float spanZ = last[6] - previous[6];

	last[9] = ((last[6] - beforeLast[6] - spanZ * 0.5f) * 1.5f + spanZ * ease + spanZ * 0.5f) * scaleFactor;

	return last;
}

float *Vec3Track::setTwoKeyTangentOut(float *first, float *second) {
	float scaleFactor = 1.0f - first[1];

	first[10] = (second[4] - first[4]) * scaleFactor;
	first[11] = (second[5] - first[5]) * scaleFactor;
	first[12] = (second[6] - first[6]) * scaleFactor;

	return first;
}

float *Vec3Track::setTwoKeyTangentIn(float *first, float *second) {
	float scaleFactor = 1.0f - second[1];

	second[7] = (second[4] - first[4]) * scaleFactor;
	second[8] = (second[5] - first[5]) * scaleFactor;
	second[9] = (second[6] - first[6]) * scaleFactor;

	return second;
}

void Vec3Track::freeKeys() {
	if ((_flags & 1) == 0 && _keys)
		free(_keys);
}

float *Vec3Track::load(int full, int count, float *data, int rebase, int firstFrame, int lastFrame) {
	float *start = data;
	Vec3 offset;

	offset.set(0.0f, 0.0f, 0.0f);

	if (count <= 0)
		return nullptr;

	if (!data)
		return nullptr;

	_keyCount = count;
	_keys = static_cast<float *>(malloc(52 * count));
	if (!_keys)
		return nullptr;

	memset(_keys, 0, 52 * _keyCount);
	_startFrame = firstFrame;
	_firstValue.set(readKeyFloat(data, 4), readKeyFloat(data, 5), readKeyFloat(data, 6));

	float *key = _keys;

	if (full) {
		if (rebase) {
			float *cursor = data;

			for (int i = 0; i < _keyCount; i++) {
				if ((double)firstFrame == readKeyFloat(cursor, 0)) {
					_startIndex = i;
					offset.set(readKeyFloat(cursor, 4), readKeyFloat(cursor, 5), readKeyFloat(cursor, 6));
				}

				cursor += 7;
			}
		} else {
			offset.set(0.0f, 0.0f, 0.0f);
		}

		for (int i = 0; i < _keyCount; i++) {
			for (int j = 0; j < 7; j++)
				key[j] = readKeyFloat(data, j);

			key[4] -= offset._x;
			key[5] -= offset._y;
			key[6] -= offset._z;

			float frame = (double)firstFrame;
			if (readKeyFloat(data, 0) == frame)
				_startIndex = i;

			key += 13;
			data += 7;
		}
	} else {
		if (rebase) {
			float *cursor = data;

			for (int i = 0; i < _keyCount; i++) {
				if ((double)firstFrame == readKeyFloat(cursor, 0)) {
					_startIndex = i;
					offset.set(readKeyFloat(cursor, 1), readKeyFloat(cursor, 2), readKeyFloat(cursor, 3));
				}

				cursor += 4;
			}
		} else {
			offset.set(0.0f, 0.0f, 0.0f);
		}

		for (int i = 0; i < _keyCount; i++) {
			Vec3 value;
			Vec3 rebased;

			memset(key, 0, 52);
			key[0] = readKeyFloat(start, 0);
			value.set(readKeyFloat(start, 1), readKeyFloat(start, 2), readKeyFloat(start, 3));
			value.sub(&rebased, &offset);
			key[4] = rebased._x;
			key[5] = rebased._y;
			key[6] = rebased._z;
			key += 13;
			start += 4;
		}
	}

	Vec3 last;
	Vec3 first;
	Vec3 delta;
	Vec3 unit;

	last.set(_keys[13 * _keyCount - 9], _keys[13 * _keyCount - 8], _keys[13 * _keyCount - 7]);
	first.set(_keys[4], _keys[5], _keys[6]);
	last.sub(&delta, &first);

	float lengthSquared = delta._y * delta._y + delta._z * delta._z + delta._x * delta._x;
	if (lengthSquared == 0.0f)
		_length = 0.0f;
	else
		_length = (float)sqrt(lengthSquared);

	delta.normalizeTo(&unit);
	_direction = unit;
	buildTangents();

	if (full)
		return data;

	return start;
}

int Vec3Track::buildTangents() {
	int result = _keyCount;
	float *key = _keys;

	if (_keyCount > 1) {
		if (result <= 2) {
			setTwoKeyTangentOut(key, key + 13);
			setTwoKeyTangentIn(_keys, _keys + 13);

			return _keyCount;
		}

		int index = 1;

		if (result - 1 > 1) {
			float *cursor = key + 30;
			float factors[4];

			do {
				AnimationTrack::computeTcbFactors(key, cursor - 17, cursor - 4, factors);

				float currentX = *(cursor - 13);
				float previousDeltaX = currentX - *(cursor - 26);

				index++;
				key += 13;
				cursor += 13;

				float nextDeltaX = *(cursor - 13) - currentX;

				*(cursor - 23) = factors[0] * previousDeltaX + nextDeltaX * factors[1];
				*(cursor - 20) = factors[3] * nextDeltaX + factors[2] * previousDeltaX;

				float currentY = *(cursor - 25);
				float previousDeltaY = currentY - *(cursor - 38);
				float nextDeltaY = *(cursor - 12) - currentY;

				*(cursor - 22) = previousDeltaY * factors[0] + nextDeltaY * factors[1];
				*(cursor - 19) = factors[3] * nextDeltaY + factors[2] * previousDeltaY;

				float currentZ = *(cursor - 24);
				float previousDeltaZ = currentZ - *(cursor - 37);
				float nextDeltaZ = *(cursor - 11) - currentZ;

				*(cursor - 21) = previousDeltaZ * factors[0] + nextDeltaZ * factors[1];
				*(cursor - 18) = factors[3] * nextDeltaZ + factors[2] * previousDeltaZ;
			} while (index < _keyCount - 1);
		}

		setFirstTangent(_keys, _keys + 13, _keys + 26);

		float *end = _keys + 13 * _keyCount;

		setLastTangent(end - 39, end - 26, end - 13);

		return _keyCount;
	}

	return result;
}

int Vec3Track::reset() {
	if (_keyCount > 1) {
		_keyTime = 0.0f;
		_keyDuration = (float)(int)(int64)(_keys[13 * _startIndex + 13] - _keys[13 * _startIndex]);
		_currentKey = _keys + 13 * _startIndex;

		return 1;
	}

	if (_keyCount) {
		_keyTime = 0.0f;
		_keyDuration = 0.0f;

		return 1;
	}

	return 0;
}

int Vec3Track::advance(int frames) {
	if (_keyCount > 1) {
		int target = _startFrame + frames;
		int index = 0;

		if (target > 0) {
			if ((double)target > _keys[13 * _keyCount - 13])
				target = (int64)_keys[13 * _keyCount - 13];

			index = _keyCount - 2;
			if (index >= 0) {
				float *cursor = &_keys[13 * index];

				do {
					float frame = (float)target;
					if (frame >= (double)*cursor)
						break;

					index--;
					cursor -= 13;
				} while (index >= 0);
			}
		}

		if (index < 0) {
			warning("Vec3Track::advance(): frame %d before the first key", target);
			index = 0;
		}

		_keyTime = (double)target - _keys[13 * index];
		_keyDuration = (float)(int)(int64)(_keys[13 * index + 13] - _keys[13 * index]);
		_currentKey = _keys + 13 * index;

		return 1;
	}

	if (_keyCount) {
		_keyTime = 0.0f;
		_keyDuration = 0.0f;

		return 1;
	}

	return 0;
}

int Vec3Track::evaluate(float *out, float step) {
	if (_keyCount > 1) {
		float *current = _currentKey;
		float *next = current + 13;

		if (_keyTime >= (double)_keyDuration) {
			float *end = _keys + 13 * _keyCount;
			bool finished = next >= end;
			if (!finished) {
				current += 13;
				_keyTime = _keyTime - _keyDuration;
				_currentKey = next;
				next += 13;
				end = _keys + 13 * _keyCount;
				finished = next >= end;
			}

			if (finished) {
				float *last = end - 9;

				out[0] = last[0];
				out[1] = last[1];
				out[2] = last[2];
				_keyDuration = 0.0f;
				_keyTime = 0.0f;

				return 0;
			}

			_keyDuration = (float)(int)(int64)(*next - *current);
		}

		float fraction = 1.0f;

		if (_keyDuration == 0.0f)
			warning("Vec3Track::evaluate(): zero key duration");
		else
			fraction = _keyTime / _keyDuration;

		if (fraction > 1.0f)
			fraction = 1.0f;

		if (_keyDuration == 1.0f)
			fraction = 0.0f;

		_keyTime = step + _keyTime;

		float squared = fraction * fraction;
		float cubed = squared * fraction;
		float twiceCubed = cubed + cubed;
		float triple = squared * 3.0f;
		float basisStart = twiceCubed - triple + 1.0f;
		float basisEnd = triple - twiceCubed;
		float tangentInWeight = fraction + (cubed - (squared + squared));
		float tangentOutWeight = cubed - squared;

		out[0] = tangentOutWeight * next[7] + tangentInWeight * current[10] + basisEnd * next[4] + basisStart * current[4];
		out[1] = tangentOutWeight * next[8] + tangentInWeight * current[11] + basisEnd * next[5] + basisStart * current[5];
		out[2] = tangentOutWeight * next[9] + tangentInWeight * current[12] + basisEnd * next[6] + basisStart * current[6];
		_currentValue.set(out[0], out[1], out[2]);

		return 1;
	}

	if (_keyCount) {
		out[0] = _keys[4];
		out[1] = _keys[5];
		out[2] = _keys[6];
	}

	return 0;
}

void *Vec3Track::shareFrom(void *destination) {
	memcpy(destination, this, sizeof(Vec3Track));
	static_cast<Vec3Track *>(destination)->_flags |= 1;

	return destination;
}

int QuatTrack::computeTangent(float *previous, float *current, float *next) {
	float tension = current[1];
	float continuity = current[2];
	float bias = current[3];
	Quaternion currentAxisAngle;
	Quaternion previousAxisAngle;
	Quaternion previousLog;
	Quaternion nextLog;
	Quaternion nextQuat;
	Quaternion working;
	float currentQuat[4];
	float nextAngle = 0.0f;
	float nextX = 0.0f;
	float nextY = 0.0f;
	float nextZ = 0.0f;

	currentAxisAngle._x = current[4];
	currentAxisAngle._y = current[5];
	currentAxisAngle._z = current[6];
	currentAxisAngle._w = current[7];
	currentQuat[0] = current[8];
	currentQuat[1] = current[9];
	currentQuat[2] = current[10];
	currentQuat[3] = current[11];
	previousAxisAngle = currentAxisAngle;
	previousLog._x = 0.0f;
	previousLog._y = 0.0f;
	previousLog._z = 0.0f;
	previousLog._w = 0.0f;
	nextLog = previousLog;
	nextQuat = previousLog;

	if (previous) {
		previousAxisAngle._x = previous[4];
		previousAxisAngle._y = previous[5];
		previousAxisAngle._z = previous[6];
		previousAxisAngle._w = previous[7];
		previousLog._x = previous[8];
		previousLog._y = previous[9];
		previousLog._z = previous[10];
		previousLog._w = previous[11];
	}

	if (next) {
		nextX = next[4];
		nextY = next[5];
		nextZ = next[6];
		nextAngle = next[7];
		nextQuat._x = next[8];
		nextQuat._y = next[9];
		nextQuat._z = next[10];
		nextQuat._w = next[11];
	}

	if (previous) {
		if (fabs(currentAxisAngle._w - previousAxisAngle._w) <= 6.283184307179586) {
			working = previousLog;
			if (working.dot(currentQuat) < 0.0)
				working.conjugateNormalized();

			previousLog.logDifference(&working._x, currentQuat);
		} else {
			previousLog._x = current[4];
			previousLog._y = current[5];
			previousLog._z = current[6];
			previousLog._w = 0.0f;
			previousLog.log();
		}
	}

	if (next) {
		if (fabs(nextAngle - currentAxisAngle._w) <= 6.283184307179586) {
			working = nextQuat;
			if (working.dot(currentQuat) < 0.0)
				working.conjugateNormalized();

			nextLog.logDifference(currentQuat, &working._x);
		} else {
			nextLog._y = nextY;
			nextLog._w = 0.0f;
			nextLog._x = nextX;
			nextLog._z = nextZ;
			nextLog.log();
		}
	}

	if (!previous)
		previousLog = nextLog;

	if (!next)
		nextLog = previousLog;

	float weightA = 1.0f;
	float weightB = 1.0f;
	float oneMinusContinuity = 1.0f - continuity;
	float ratio = 0.0f;

	if (previous && next) {
		float averageDuration = (previous[0] + current[0]) * 0.5f;
		if (averageDuration == 0.0f) {
			warning("QuatTrack::computeTangent(): zero key duration");
		} else {
			ratio = previous[0] / averageDuration;
			weightB = current[0] / averageDuration;

			float absoluteContinuity = (float)fabs(continuity);

			weightA = absoluteContinuity + ratio - absoluteContinuity * ratio;
			weightB = absoluteContinuity + weightB - absoluteContinuity * weightB;
		}
	}

	float halfTension = (1.0f - tension) * 0.5f;
	float oneMinusBias = 1.0f - bias;
	float twoMinusBias = 2.0f - oneMinusBias;
	float inScale = halfTension * oneMinusContinuity;
	float outScale = (2.0f - oneMinusContinuity) * halfTension;
	float coefficientA = 1.0f - inScale * twoMinusBias * weightA;
	float coefficientB = -(weightA * (outScale * oneMinusBias));
	float coefficientC = outScale * twoMinusBias * weightB;
	float coefficientD = inScale * oneMinusBias * weightB - 1.0f;
	Quaternion tangentIn;
	Quaternion tangentOut;
	Quaternion expIn;
	Quaternion expOut;

	tangentIn._x = (nextLog._x * coefficientD + previousLog._x * coefficientC) * 0.5f;
	tangentOut._x = (nextLog._x * coefficientB + previousLog._x * coefficientA) * 0.5f;
	tangentIn._y = (nextLog._y * coefficientD + previousLog._y * coefficientC) * 0.5f;
	tangentOut._y = (nextLog._y * coefficientB + previousLog._y * coefficientA) * 0.5f;
	tangentIn._z = (nextLog._z * coefficientD + previousLog._z * coefficientC) * 0.5f;
	tangentOut._z = (nextLog._z * coefficientB + previousLog._z * coefficientA) * 0.5f;
	tangentIn._w = (nextLog._w * coefficientD + previousLog._w * coefficientC) * 0.5f;
	expIn = tangentIn;
	tangentOut._w = (nextLog._w * coefficientB + previousLog._w * coefficientA) * 0.5f;
	expIn.exp();
	expOut = tangentOut;
	expOut.exp();
	reinterpret_cast<Quaternion *>(current + 12)->multiply(currentQuat, &expIn._x);

	return reinterpret_cast<Quaternion *>(current + 16)->multiply(currentQuat, &expOut._x);
}

void QuatTrack::freeKeys() {
	if ((_flags & 1) == 0 && _keys)
		free(_keys);
}

void *QuatTrack::load(int full, int count, void *data, int firstFrame, int lastFrame) {
	const uint8 *source = static_cast<const uint8 *>(data);
	const uint8 *start = source;

	if (count <= 0)
		return nullptr;

	if (!data)
		return nullptr;

	_keyCount = count;
	_keys = static_cast<float *>(malloc(80 * count));
	_startFrame = firstFrame;
	_startIndex = 0;

	if (!_keys)
		return nullptr;

	float *key = _keys;

	if (full) {
		for (int i = 0; i < _keyCount; i++) {
			for (int j = 0; j < 8; j++)
				key[j] = readFloat32(source + 4 * j);

			key += 20;
			source += 32;
		}
	} else if (_keyCount > 0) {
		for (int i = 0; i < _keyCount; i++) {
			memset(key, 0, 80);
			key[0] = readFloat32(start);
			key[4] = readFloat32(start + 4);
			key[5] = readFloat32(start + 8);
			key[6] = readFloat32(start + 12);
			key[7] = readFloat32(start + 16);
			key += 20;
			start += 20;
		}
	}

	int index = 0;

	if (_keyCount - 1 > 0) {
		int offset = 0;

		do {
			if ((double)firstFrame == _keys[offset])
				_startIndex = index;

			index++;

			float duration = _keys[offset + 20] - _keys[offset];

			offset += 20;
			_keys[offset - 20] = duration;
		} while (index < _keyCount - 1);
	}

	_keys[20 * index] = _keys[20 * _startIndex];
	buildTangents();
	reinterpret_cast<Quaternion *>(_keys + 20 * _startIndex + 8)->toMatrix(_currentMatrix._m);

	if (full)
		return const_cast<uint8 *>(source);

	return const_cast<uint8 *>(start);
}

void QuatTrack::buildTangents() {
	int count = _keyCount;
	float *key = _keys;

	if (_keyCount >= 1) {
		Quaternion running;
		Quaternion step;
		Matrix3 initial;
		float axis[3];
		int accumulated = 0;

		running._x = 0.0f;
		running._y = 0.0f;
		running._z = 0.0f;
		running._w = 1.0f;
		initial.fromAxisAngle(key[4], key[5], key[6], key[7]);

		int remaining = count - 1;

		if (count > 0) {
			float *cursor = key + 7;
			int previousRemaining;

			do {
				float angle = *cursor;

				axis[0] = -*(cursor - 3);
				axis[1] = -*(cursor - 2);
				axis[2] = -*(cursor - 1);
				step.setAxisAngle(axis, angle);

				float rawAngle = *cursor;

				if (remaining == _keyCount - 1)
					accumulated = (int64)rawAngle;
				else
					accumulated += (int64)rawAngle;

				*cursor = (float)accumulated;
				running.multiply(&step._x, &running._x);
				cursor[1] = running._x;
				cursor[2] = running._y;
				cursor[3] = running._z;
				cursor[4] = running._w;
				cursor += 20;
				previousRemaining = remaining;
				remaining--;
			} while (previousRemaining > 0);
		}

		if (_keyCount != 1) {
			float *keyStart = _keys;

			if (_keyCount <= 2) {
				computeTangent(nullptr, keyStart, keyStart + 20);
				computeTangent(_keys, _keys + 20 * _keyCount - 20, nullptr);
			} else {
				int index = 1;

				if (_keyCount - 1 > 1) {
					float *current = keyStart + 20;

					do {
						computeTangent(keyStart, current, current + 20);
						index++;
						keyStart += 20;
						current += 20;
					} while (index < _keyCount - 1);
				}

				computeTangent(nullptr, _keys, _keys + 20);
				computeTangent(_keys + 20 * _keyCount - 40, _keys + 20 * _keyCount - 20, nullptr);
			}
		}
	}
}

int QuatTrack::reset() {
	if (_keyCount > 1) {
		_keyTime = 0.0f;
		_keyDuration = (float)(int64)_keys[20 * _startIndex];
		_currentKey = _keys + 20 * _startIndex;
		reinterpret_cast<Quaternion *>(_currentKey + 8)->toMatrix(_startMatrix._m);

		return 1;
	}

	if (_keyCount) {
		_keyTime = 0.0f;
		_keyDuration = 0.0f;

		return 1;
	}

	return 0;
}

int QuatTrack::resetAndStep(int frames) {
	float matrix[9];

	reset();

	for (int i = 0; i < frames; i++)
		evaluate(matrix, 1.0f);

	return 1;
}

int QuatTrack::evaluate(float *out, float step) {
	if (_keyCount <= 1) {
		if (_keyCount)
			reinterpret_cast<Quaternion *>(_keys + 8)->toMatrix(out);
		else
			reinterpret_cast<Matrix3 *>(out)->setIdentity();

		return 0;
	}

	float *current = _currentKey;
	float *next = current + 20;
	float from[4];
	float to[4];
	Quaternion blendedA;
	Quaternion blendedB;
	Quaternion result;
	double spin;
	float fraction;

	if (_keyTime >= (double)_keyDuration) {
		if (next < _keys + 20 * _keyCount) {
			current += 20;
			_keyTime = _keyTime - _keyDuration;
			_currentKey = next;
			next += 20;
			if (next >= _keys + 20 * _keyCount) {
				_keyDuration = 0.0f;
				reinterpret_cast<Quaternion *>(current + 8)->toMatrix(out);
				memcpy(_startMatrix._m, out, sizeof(_startMatrix._m));

				return 1;
			}

			_keyDuration = (float)(int64)current[0];
		} else {
			from[0] = current[-12];
			from[1] = current[-11];
			from[2] = current[-10];
			from[3] = current[-9];
			to[0] = current[8];
			to[1] = current[9];
			to[2] = current[10];
			to[3] = current[11];

			float angleDelta = current[7] - current[-13];
			float turns = (float)(angleDelta * 0.1591549430918953);
			if (!(angleDelta > 0.0f))
				spin = ceil(turns);
			else
				spin = floor(turns);

			float spinFloat = (float)spin;

			blendedA.slerp(from, to, spinFloat, 1.0f);
			blendedB.slerp(current - 4, current + 12, spinFloat, 1.0f);
			result.slerp(&blendedA._x, &blendedB._x, 0.0f, 0.0f);
			result.toMatrix(out);
			memcpy(_startMatrix._m, out, sizeof(_startMatrix._m));

			return 0;
		}
	}

	float ratio = 1.0f;

	if (_keyDuration == 0.0f)
		warning("QuatTrack::evaluate(): zero key duration");
	else
		ratio = _keyTime / _keyDuration;

	fraction = ratio;

	if (ratio > 1.0f)
		fraction = 1.0f;

	if (_keyDuration == 1.0f)
		fraction = 0.0f;

	from[0] = current[8];
	from[1] = current[9];
	from[2] = current[10];
	from[3] = current[11];
	to[0] = next[8];
	to[1] = next[9];
	to[2] = next[10];
	to[3] = next[11];

	float angleDelta = next[7] - current[7];
	float turns = (float)(angleDelta * 0.1591549430918953);
	if (!(angleDelta > 0.0f))
		spin = ceil(turns);
	else
		spin = floor(turns);

	float spinFloat = (float)spin;

	blendedA.slerp(from, to, spinFloat, fraction);
	blendedB.slerp(current + 16, next + 12, spinFloat, fraction);

	float blendWeight = ((1.0f - fraction) + (1.0f - fraction)) * fraction;

	result.slerp(&blendedA._x, &blendedB._x, 0.0f, blendWeight);
	result.toMatrix(out);
	_keyTime = step + _keyTime;
	if (_keyTime < _keyDuration)
		return 1;

	memcpy(_startMatrix._m, out, sizeof(_startMatrix._m));

	return 1;
}

void *QuatTrack::shareFrom(void *destination) {
	memcpy(destination, this, sizeof(QuatTrack));
	static_cast<QuatTrack *>(destination)->_flags |= 1;

	return destination;
}

Property *PropertyLink::resolveProperty(Scene *scene, List *properties, const char *name) {
	int kinds = -1;
	char head[256];
	char full[256];

	Common::strlcpy(head, name, sizeof(head));
	Common::strlcpy(full, name, sizeof(full));

	char *ampersand = strchr(head, '&');
	if (ampersand) {
		*ampersand = 0;

		if (!scumm_stricmp(head, "light"))
			kinds = 1;
		else if (!scumm_stricmp(head, "material"))
			kinds = 2;
		else if (!scumm_stricmp(head, "camera"))
			kinds = 4;
		else if (!scumm_stricmp(head, "mesh"))
			kinds = 8;
		else if (!scumm_stricmp(head, "body"))
			kinds = 16;
		else if (!scumm_stricmp(head, "scene"))
			kinds = 0x10000;

		Common::strlcpy(full, ampersand + 1, sizeof(full));
	}

	char *dot = strchr(full, '.');
	if (!dot)
		return static_cast<Property *>(properties->find(full, 2));

	*dot = 0;

	if ((kinds & 1) != 0) {
		Light *light = scene->findLight(full);
		if (light)
			return light->findProperty(dot + 1);
	}

	if ((kinds & 2) != 0) {
		Material *material = scene->findMaterial(full);
		if (material)
			return material->findProperty(dot + 1);
	}

	if ((kinds & 4) != 0) {
		Camera *camera = scene->findCamera(full);
		if (camera)
			return camera->findProperty(dot + 1);
	}

	if ((kinds & 8) != 0) {
		Mesh *mesh = scene->findMesh(full);
		if (mesh)
			return mesh->findProperty(dot + 1);
	}

	if ((kinds & 0x10) != 0) {
		Body *body = scene->findBody(full);
		if (body)
			return body->findProperty(dot + 1);
	}

	if ((kinds & 0x10000) != 0)
		return scene->findProperty(dot + 1);

	return nullptr;
}

bool PropertyLink::create(Scene *scene, List *properties, const char *targetName, char *modeText, const char *sourceName) {
	Property *target = resolveProperty(scene, properties, targetName);
	if (!target)
		scene->_api->_debugLog.error("LINK_ERROR: '%s' is not a valid property!", targetName);

	Property *source = resolveProperty(scene, properties, sourceName);
	if (!source)
		scene->_api->_debugLog.error("LINK_ERROR: '%s' is not a valid property!", sourceName);

	if (!target) {
		warning("PropertyLink::create(): property %s not found", targetName);

		return false;
	}

	target->_source = source;

	if (*modeText == '[') {
		sscanf(modeText, "[%f|%f]", &target->_rangeMin, &target->_rangeMax);
	} else {
		target->_rangeMin = 0.0f;
		target->_rangeMax = 30000.0f;

		if (!scumm_stricmp(modeText, "to"))
			target->_mode = 1;
		else if (!scumm_stricmp(modeText, "copy"))
			target->_mode = 1;
		else if (!scumm_stricmp(modeText, "assign"))
			target->_mode = 1;
		else if (!scumm_stricmp(modeText, "multiplicate"))
			target->_mode = 2;
		else if (!scumm_stricmp(modeText, "add"))
			target->_mode = 3;
	}

	if (!source)
		return false;

	void *node = scene->_links.newNode(const_cast<char *>(target->_name), target);

	scene->_links.append(node, 0);

	return true;
}

int *Property::toBool(float low, float high) {
	float *floatValue = static_cast<float *>(_value);

	if (_typeCode > 196612) {
		if (_typeCode == 262156) {
			float lengthSquared = floatValue[0] * floatValue[0] + floatValue[1] * floatValue[1] + floatValue[2] * floatValue[2];
			float length;

			if (lengthSquared == 0.0f)
				length = 0.0f;
			else
				length = (float)sqrt(lengthSquared);

			if (length > low && length <= high)
				_boolResult = 1;
			else
				_boolResult = 0;

			return &_boolResult;
		}

		if (_typeCode == 327716) {
			_boolResult = 1;

			return &_boolResult;
		}

		return nullptr;
	}

	if (_typeCode == 196612) {
		int32 intValue = *static_cast<int32 *>(_value);

		_boolResult = intValue > (int64)low && intValue <= (int64)high;

		return &_boolResult;
	}

	if (_typeCode == 65540)
		return static_cast<int *>(_value);

	if (_typeCode != 131076)
		return nullptr;

	if (*floatValue > low && *floatValue <= high)
		_boolResult = 1;
	else
		_boolResult = 0;

	return &_boolResult;
}

float *Property::toFloat() {
	float *floatValue = static_cast<float *>(_value);

	if (_typeCode > 196612) {
		if (_typeCode == 262156) {
			float lengthSquared = floatValue[0] * floatValue[0] + floatValue[1] * floatValue[1] + floatValue[2] * floatValue[2];
			if (lengthSquared == 0.0f)
				_floatResult = 0.0f;
			else
				_floatResult = (float)sqrt(lengthSquared);

			return &_floatResult;
		}

		if (_typeCode == 327716) {
			_floatResult = 1.0f;

			return &_floatResult;
		}
	} else if (_typeCode == 196612) {
		_floatResult = (float)*static_cast<int32 *>(_value);

		return &_floatResult;
	} else if (_typeCode == 65540) {
		if (*static_cast<int32 *>(_value))
			_floatResult = 1.0f;
		else
			_floatResult = 0.0f;

		return &_floatResult;
	}

	return floatValue;
}

int *Property::toInt() {
	float *floatValue = static_cast<float *>(_value);

	if (_typeCode > 196612) {
		if (_typeCode == 262156) {
			float lengthSquared = floatValue[0] * floatValue[0] + floatValue[1] * floatValue[1] + floatValue[2] * floatValue[2];
			if (lengthSquared == 0.0f)
				_intResult = (int64)0.0f;
			else
				_intResult = (int64)(float)sqrt(lengthSquared);

			return &_intResult;
		}

		if (_typeCode == 327716) {
			_intResult = 1;

			return &_intResult;
		}
	} else if (_typeCode != 196612) {
		if (_typeCode == 65540) {
			_intResult = *static_cast<int32 *>(_value) != 0;

			return &_intResult;
		}

		if (_typeCode == 131076) {
			_intResult = (int64)*floatValue;

			return &_intResult;
		}
	}

	return static_cast<int *>(_value);
}

Vec3 *Property::toVec3() {
	Vec3 *result = static_cast<Vec3 *>(_value);
	float scalar;

	if (_typeCode > 196612) {
		if (_typeCode == 327716) {
			Vec3 forward;
			Vec3 rotated;

			forward.set(0.0f, 0.0f, -1.0f);
			forward.mulMat3To(&rotated, static_cast<Matrix3 *>(_value));
			_vec3Result = rotated;

			return &_vec3Result;
		}

		return result;
	}

	switch (_typeCode) {
	case 196612:
		scalar = (float)*static_cast<int32 *>(_value);
		break;
	case 65540:
		if (*static_cast<int32 *>(_value))
			scalar = 1.0f;
		else
			scalar = 0.0f;

		break;
	case 131076:
		scalar = *static_cast<float *>(_value);
		break;
	default:
		return result;
	}

	_vec3Result._x = scalar;
	_vec3Result._y = scalar;
	_vec3Result._z = scalar;

	return &_vec3Result;
}

int *Property::toRotation() {
	float *floatValue = static_cast<float *>(_value);

	if (_typeCode > 196612) {
		if (_typeCode == 262156) {
			float angleZ = (float)(floatValue[2] * 6.283185307179586);
			float angleY = (float)(floatValue[1] * 6.283185307179586);
			float angleX = (float)(*floatValue * 6.283185307179586);

			_matrixResult.fromEuler(angleX, angleY, angleZ);

			return reinterpret_cast<int *>(&_matrixResult);
		}

		if (_typeCode == 327716)
			return static_cast<int *>(_value);
	} else if (_typeCode == 196612) {
		float scalar = (float)*static_cast<int32 *>(_value);

		_matrixResult.setIdentity();

		for (int i = 0; i < 9; i++)
			_matrixResult._m[i] = scalar * _matrixResult._m[i];

		return reinterpret_cast<int *>(&_matrixResult);
	} else if (_typeCode == 65540) {
		if (*static_cast<int32 *>(_value))
			_matrixResult.setIdentity();
		else
			_matrixResult.setZero();

		return reinterpret_cast<int *>(&_matrixResult);
	} else if (_typeCode == 131076) {
		float scalar = *floatValue;

		_matrixResult.setIdentity();

		for (int i = 0; i < 9; i++)
			_matrixResult._m[i] = scalar * _matrixResult._m[i];

		return reinterpret_cast<int *>(&_matrixResult);
	}

	return nullptr;
}

int *Property::convert(int targetType, float low, float high) {
	if (targetType > 196612) {
		if (targetType == 262156)
			return reinterpret_cast<int *>(toVec3());

		if (targetType == 327716)
			return toRotation();
	} else {
		switch (targetType) {
		case 196612:
			return toInt();
		case 65540:
			return toBool(low, high);
		case 131076:
			return reinterpret_cast<int *>(toFloat());
		default:
			break;
		}
	}

	return nullptr;
}

uint32 PropertyLink::step() {
	if (!_source) {
		warning("PropertyLink::step(): link %s has no source", _name);

		return 0;
	}

	int *result = _source->convert(_typeCode, _rangeMin, _rangeMax);
	if (!result) {
		warning("PropertyLink::step(): cannot convert the source of %s", _name);

		return 0;
	}

	if (_mode == 2) {
		if (_typeCode > 262156) {
			if (_typeCode == 327716) {
				Matrix3 *matrix = static_cast<Matrix3 *>(_value);
				float product[9];

				matrix->product(product, reinterpret_cast<float *>(result));
				memcpy(matrix, product, sizeof(Matrix3));
			}
		} else {
			switch (_typeCode) {
			case 262156: {
				Vec3 *vector = static_cast<Vec3 *>(_value);
				Vec3 crossed;

				vector->cross(&crossed, reinterpret_cast<Vec3 *>(result));
				*vector = crossed;

				break;
			}
			case 131076:
				*static_cast<float *>(_value) = *static_cast<float *>(_value) * *reinterpret_cast<float *>(result);

				break;
			case 196612:
				*static_cast<int32 *>(_value) *= *result;

				break;
			default:
				break;
			}
		}

		return 0;
	}

	if (_mode != 3) {
		memcpy(_value, result, (uint16)_typeCode);

		return 0;
	}

	if (_typeCode <= 262156) {
		if (_typeCode != 262156) {
			if (_typeCode == 131076)
				*static_cast<float *>(_value) = *static_cast<float *>(_value) + *reinterpret_cast<float *>(result);
			else if (_typeCode == 196612)
				*static_cast<int32 *>(_value) += *result;

			return 0;
		}

		Vec3 *vector = static_cast<Vec3 *>(_value);
		Vec3 sum;

		vector->add(&sum, reinterpret_cast<Vec3 *>(result));
		*vector = sum;
	} else if (_typeCode == 327716) {
		Matrix3 *matrix = static_cast<Matrix3 *>(_value);
		float sum[9];

		matrix->add(sum, reinterpret_cast<float *>(result));
		memcpy(matrix, sum, sizeof(Matrix3));
	}

	return 0;
}

Property::Property(const char *propertyName, int propertyType, void *propertyValue) {
	_listValue = nullptr;
	_next = nullptr;
	_prev = nullptr;
	_name = propertyName;
	_typeCode = propertyType;
	_value = propertyValue;
	_rangeMin = -32000.0f;
	_rangeMax = 32000.0f;
	_source = nullptr;
	_mode = 0;
	_boolResult = 0;
	_floatResult = 0.0f;
	_intResult = 0;
	_vec3Result.set(0.0f, 0.0f, 0.0f);
	_matrixResult.setZero();
}

BodyPart::BodyPart() {
	_name[0] = 0;
	_tag = 0;
	_prevLink = nullptr;
	_nextLink = nullptr;
	_api = nullptr;
	_flags = 0;
	_kindTag = 0;
	_animationCount = 0;
	_animationCapacity = 0;
	_animationHead = nullptr;
	_animationTail = nullptr;
	_animationTable = nullptr;
	_positionPointer = nullptr;
	_matrixPointer = nullptr;
	_offset.set(0.0f, 0.0f, 0.0f);
	_matrix.setIdentity();
	_fractionalTime = 0.0f;
	_hookFunction = nullptr;
	_hookData = nullptr;
	_lookAtData = nullptr;
	_poseCallback = nullptr;
	_currentAnimationTable = nullptr;
	_object = nullptr;
	_objectName = nullptr;
	_parent = nullptr;
	_body = nullptr;
	_owner = nullptr;
}

int BodyPart::buildAnimationIndex() {
	if (_animationCount) {
		if (_animationCapacity < _animationCount || !_animationTable) {
			if (_animationTable)
				free(_animationTable);

			_animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * _animationCount));
			_animationCapacity = _animationCount;
		}

		PartAnimation *animation = _animationHead;
		PartAnimation **entry = _animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->_nextLink);
			entry++;
		}
	}

	_currentAnimationTable = _animationTable;

	return 1;
}

int BodyPart::getAnimationInfo(int index, Animation *animation, float *scale) {
	return 0;
}

int BodyPart::copyLinks(MeshPart *source) {
	return 0;
}

int MeshPart::copyLinks(MeshPart *source) {
	_object = source->_object;
	_matrixPointer = source->_matrixPointer;
	_positionPointer = source->_positionPointer;
	_owner = source->_owner;
	_objectName = source->_objectName;

	return 1;
}

void *MeshPart::newAnimation() {
	MeshPartAnimation *animation = new MeshPartAnimation();

	animation->_api = _api;

	return animation;
}

int MeshPart::buildAnimationIndex() {
	if (_animationCount) {
		if (_animationCapacity < _animationCount || !_animationTable) {
			if (_animationTable)
				free(_animationTable);

			_animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * _animationCount));
			_animationCapacity = _animationCount;
		}

		PartAnimation *animation = _animationHead;
		PartAnimation **entry = _animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->_nextLink);
			entry++;
		}
	}

	_currentAnimationTable = _animationTable;

	return 1;
}

int MeshPart::getAnimationInfo(int index, Animation *animation, float *scale) {
	float defaultScale[3] = { 1.0f, 1.0f, 1.0f };
	float *scaleValues = scale;
	MeshPartAnimation *partAnimation;

	if (!scaleValues)
		scaleValues = defaultScale;

	if (index >= _animationCount)
		return 0;

	if (!_animationCount) {
		partAnimation = nullptr;
	} else {
		int position = index % _animationCount;

		if (_animationTable) {
			partAnimation = static_cast<MeshPartAnimation *>(_animationTable[position]);
		} else {
			partAnimation = static_cast<MeshPartAnimation *>(_animationHead);

			int walked = 0;
			while (partAnimation && position != walked) {
				partAnimation = static_cast<MeshPartAnimation *>(partAnimation->_nextLink);
				walked++;
			}
		}
	}

	if (!partAnimation) {
		warning("MeshPart::getAnimationInfo(): animation %d of %s not found", index, _name);

		return 0;
	}

	float endPoint[3] = { 0.0f, 0.0f, 0.0f };
	float startPoint[3] = { 0.0f, 0.0f, 0.0f };

	partAnimation->_position.reset();
	partAnimation->_position.evaluate(startPoint, 1.0f);

	int lastFrame = animation->_frameCount - 1;

	startPoint[0] = startPoint[0] * scaleValues[0];
	startPoint[1] = startPoint[1] * scaleValues[1];
	startPoint[2] = startPoint[2] * scaleValues[2];
	partAnimation->_position.advance(lastFrame);
	partAnimation->_position.evaluate(endPoint, 1.0f);
	endPoint[0] = endPoint[0] * scaleValues[0];
	endPoint[1] = endPoint[1] * scaleValues[1];
	endPoint[2] = endPoint[2] * scaleValues[2];

	float differenceZ = endPoint[2] - startPoint[2];
	float differenceY = endPoint[1] - startPoint[1];
	float differenceX = endPoint[0] - startPoint[0];
	float lengthSquared = differenceZ * differenceZ + differenceY * differenceY + differenceX * differenceX;
	float distance;

	if (lengthSquared == 0.0f)
		distance = 0.0f;
	else
		distance = (float)sqrt(lengthSquared);

	animation->_distance = distance;
	partAnimation->_position.reset();
	animation->_direction = partAnimation->_position._direction;
	animation->_startPosition = partAnimation->_position._firstValue;
	animation->_startPosition._x = scaleValues[0] * animation->_startPosition._x;
	animation->_startPosition._y = animation->_startPosition._y * scaleValues[1];
	animation->_startPosition._z = animation->_startPosition._z * scaleValues[2];
	animation->_startMatrix = partAnimation->_rotation._currentMatrix;

	return 1;
}

int MeshPart::cloneInto(Scene *scene, const char *suffix) {
	Mesh *mesh = static_cast<Mesh *>(_owner);
	char *cloneName = Scene::makeCloneName(_api, mesh->_name, suffix);
	ObjectNode *existing = scene->_meshes.head;
	while (existing) {
		if (!scumm_stricmp(cloneName, existing->_name))
			return 0;

		existing = existing->_nextLink;
	}

	Mesh *clone = mesh->clone(scene, cloneName, const_cast<char *>(suffix), nullptr);
	if (!clone) {
		warning("MeshPart::cloneInto(): cannot clone mesh %s", mesh->_name);

		return 0;
	}

	if (scene->_meshes.head) {
		scene->_meshes.tail->_nextLink = clone;
		clone->_prevLink = scene->_meshes.tail;
		clone->_nextLink = nullptr;
		scene->_meshes.tail = clone;
		scene->_meshes.count++;
	} else {
		scene->_meshes.head = clone;
		scene->_meshes.tail = clone;
		clone->_nextLink = nullptr;
		clone->_prevLink = nullptr;
		scene->_meshes.count = 1;
	}

	return 1;
}

int MeshPart::copyAnimations(BodyPart *destination) {
	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(_animationHead);
	while (animation) {
		MeshPartAnimation *copy = static_cast<MeshPartAnimation *>(newAnimation());

		animation->_position.shareFrom(&copy->_position);
		animation->_scale.shareFrom(&copy->_scale);
		animation->_rotation.shareFrom(&copy->_rotation);
		copy->_visibilityState = animation->_visibilityState;
		copy->_visibilityCount = animation->_visibilityCount;
		copy->_visibilityFrames = animation->_visibilityFrames;
		copy->_visibilityCursor = animation->_visibilityCursor;
		copy->_morphCount = animation->_morphCount;
		copy->_morphIndex = animation->_morphIndex;
		copy->_morphTime = animation->_morphTime;
		copy->_morphPreviousFrame = animation->_morphPreviousFrame;
		copy->_morphMesh = animation->_morphMesh;
		copy->_morphs = animation->_morphs;
		Common::strlcpy(copy->_name, animation->_name, sizeof(copy->_name));

		if (destination->_animationHead) {
			destination->_animationTail->_nextLink = copy;
			copy->_prevLink = destination->_animationTail;
			copy->_nextLink = nullptr;
			destination->_animationTail = copy;
			destination->_animationCount++;
		} else {
			destination->_animationHead = copy;
			destination->_animationTail = copy;
			copy->_nextLink = nullptr;
			copy->_prevLink = nullptr;
			destination->_animationCount = 1;
		}

		animation = static_cast<MeshPartAnimation *>(animation->_nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int MeshPart::resetAnimation(int index, int flag) {
	Mesh *mesh = static_cast<Mesh *>(_owner);

	mesh->_flags2 |= 0x40;

	if (index >= _animationCount)
		return 1;

	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(_currentAnimationTable[index]);

	animation->_position.reset();
	animation->_scale.reset();
	animation->_rotation.reset();

	if (animation->_visibilityCount) {
		animation->_visibilityCursor = 0;
		animation->_visibilityState = 1;
		mesh->clearFlags(1);
	}

	Morph *morphs = animation->_morphs;
	if (morphs) {
		animation->_morphIndex = 0;
		animation->_morphPreviousFrame = 0.0f;
		animation->_morphTime = 0.0f;
		animation->_morphMesh = mesh;

		if (!morphs->mesh) {
			Scene *scene = _api->_currentScene;
			MeshPartAnimation *other = static_cast<MeshPartAnimation *>(_animationHead);
			while (other) {
				if (other->_morphs) {
					for (int i = 0; i < other->_morphCount; i++) {
						other->_morphs[i].mesh = scene->findMesh(other->_morphs[i].meshName);
						if (!other->_morphs[i].mesh)
							_api->_debugLog.showMessage("Error! Mesh %s not Found in Morphing KeyFrame of %s object", other->_morphs[i].meshName, _name);
					}
				}

				other = static_cast<MeshPartAnimation *>(other->_nextLink);
			}
		}
	}

	_fractionalTime = 0.0f;

	return 1;
}

int MeshPart::update(int index, int time, int frameCount, float step) {
	Mesh *mesh = static_cast<Mesh *>(_owner);
	int animationIndex = index;
	bool wrapped = false;

	if (index >= _animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + _fractionalTime;

		_fractionalTime = sum;

		if (!(sum < 1.0f)) {
			wrapped = true;
			_fractionalTime = sum - 1.0f;
		}
	} else {
		wrapped = true;
	}

	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(_currentAnimationTable[animationIndex]);
	Vec3 translation;
	Vec3 rotated;

	translation.set(0.0f, 0.0f, 0.0f);
	animation->_position.evaluate(&translation._x, step);
	animation->_scale.evaluate(&mesh->_scale._x, step);

	if (_parent && _parent->_matrixPointer) {
		Matrix3 rotation;

		animation->_rotation.evaluate(rotation._m, step);
		rotation.scaleDiagonal(&mesh->_scale._x);
		reinterpret_cast<Matrix3 *>(_matrixPointer)->multiply(_parent->_matrixPointer, rotation._m);
		translation.mulMat3To(&rotated, reinterpret_cast<Matrix3 *>(_parent->_matrixPointer));
		*reinterpret_cast<Vec3 *>(_positionPointer) = rotated;
		reinterpret_cast<Vec3 *>(_positionPointer)->addAssign(reinterpret_cast<Vec3 *>(_parent->_positionPointer));
	} else {
		*reinterpret_cast<Vec3 *>(_positionPointer) = translation;
		animation->_rotation.evaluate(_matrixPointer, step);
		reinterpret_cast<Matrix3 *>(_matrixPointer)->scaleDiagonal(&mesh->_scale._x);
	}

	if ((_flags & 0x10) != 0 && _poseCallback)
		_poseCallback(this, time, frameCount);

	if ((_flags & 8) != 0)
		memcpy(_matrixPointer, _matrix._m, sizeof(_matrix._m));

	if ((_flags & 2) != 0)
		reinterpret_cast<Matrix3 *>(_matrixPointer)->multiplyInPlace(_matrix._m);

	if ((_flags & 4) != 0) {
		_positionPointer[0] = _offset._x;
		_positionPointer[1] = _offset._y;
		_positionPointer[2] = _offset._z;
	}

	if ((_flags & 1) != 0)
		reinterpret_cast<Vec3 *>(_positionPointer)->addAssign(&_offset);

	uint32 visibilityCount = animation->_visibilityCount;
	if (visibilityCount && (wrapped || !time) && time != frameCount) {
		uint32 cursor = animation->_visibilityCursor;
		if (cursor != visibilityCount && time == animation->_visibilityFrames[cursor] && cursor < visibilityCount) {
			animation->_visibilityState ^= 1;
			animation->_visibilityCursor = cursor + 1;
		}

		if (animation->_visibilityState)
			mesh->clearFlags(1);
		else
			mesh->setFlags(1);
	}

	Morph *morphs = animation->_morphs;
	if (morphs) {
		int morphIndex = animation->_morphIndex;
		if (morphIndex >= 0) {
			Morph *morph = &morphs[morphIndex];
			if (animation->_morphTime >= morph->frame) {
				animation->_morphMesh = morph->mesh;

				uint32 next = morphIndex + 1;
				if (next <(uint32)animation->_morphCount) {
					animation->_morphPreviousFrame = morphs[next - 1].frame;
					animation->_morphIndex = next;
				} else {
					animation->_morphIndex = -1;
				}
			}
		}

		if (animation->_morphIndex < 0) {
			warning("MeshPart::update(): morph index out of range in %s", _name);
		} else {
			float span = morphs[animation->_morphIndex].frame - animation->_morphPreviousFrame;
			if (span == 0.0f)
				warning("MeshPart::update(): zero morph span in %s", _name);
			else
				mesh->setBlend(animation->_morphMesh, morphs[animation->_morphIndex].mesh, (animation->_morphTime - animation->_morphPreviousFrame) / span);
		}

		animation->_morphTime = step + animation->_morphTime;
	}

	return 1;
}

char *MeshPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(animationObject);
	Mesh *mesh = static_cast<Mesh *>(_owner);
	int effectiveRebase = rebase;
	const uint8 *cursor = static_cast<const uint8 *>(data);

	if (_parent)
		effectiveRebase = 0;

	animation->_visibilityCount = 0;
	animation->_visibilityFrames = nullptr;
	animation->_morphCount = 0;
	animation->_morphs = nullptr;

	int32 morphTag = readInt32(cursor);

	cursor += 4;

	if (morphTag == 120576) {
		int32 count = readInt32(cursor);

		animation->_morphCount = count;
		cursor += 4;
		animation->_morphs = static_cast<Morph *>(malloc(count * sizeof(Morph)));

		for (int i = 0; i < animation->_morphCount; i++) {
			Morph *morph = &animation->_morphs[i];

			morph->frame = readFloat32(cursor);

			float frame = morph->frame;

			memcpy(morph->meshName + 36, cursor + 4, 4);
			memcpy(morph->meshName + 32, cursor + 8, 4);
			Common::strlcpy(morph->meshName, reinterpret_cast<const char *>(cursor + 12), 32);
			cursor += 44;
			morph->mesh = nullptr;
			_api->_debugLog.error("%s/morph[%d] f: %f mesh: %s", mesh->_name, i, frame, morph->meshName);
		}

		cursor = static_cast<const uint8 *>(data) + 4 + 4 + 44 * animation->_morphCount;
	} else {
		cursor = static_cast<const uint8 *>(data);
	}

	float *track = const_cast<float *>(reinterpret_cast<const float *>(cursor));
	int32 full = readInt32(track);
	int32 count = readInt32(track + 1);

	track = animation->_position.load(full, count, track + 2, effectiveRebase, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	full = readInt32(track);
	count = readInt32(track + 1);
	track = animation->_scale.load(full, count, track + 2, 0, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	full = readInt32(track);
	count = readInt32(track + 1);

	uint8 *rest = static_cast<uint8 *>(animation->_rotation.load(full, count, track + 2, firstFrame, lastFrame));
	if (!rest)
		return nullptr;

	int32 hasList = readInt32(rest);
	char *result = reinterpret_cast<char *>(rest + 4);

	if (hasList) {
		int32 listCount = readInt32(result);
		uint8 *listData = reinterpret_cast<uint8 *>(result) + 4;

		animation->_visibilityCount = listCount;
		animation->_visibilityFrames = static_cast<int *>(malloc(4 * listCount));

		for (int i = 0; i < listCount; i++)
			animation->_visibilityFrames[i] = readInt32(listData + 4 * i);

		result = reinterpret_cast<char *>(listData + 4 * listCount);
		mesh->clearFlags(1);
		animation->_visibilityState = 1;
	}

	return result;
}

void MeshPart::destroyAnimations() {
	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(_animationHead);
	while (animation) {
		MeshPartAnimation *next = static_cast<MeshPartAnimation *>(animation->_nextLink);

		animation->_position.freeKeys();
		animation->_scale.freeKeys();
		animation->_rotation.freeKeys();

		if (animation->_visibilityFrames) {
			free(animation->_visibilityFrames);
			animation->_visibilityFrames = nullptr;
		}

		if (animation->_morphs) {
			free(animation->_morphs);
			animation->_morphs = nullptr;
		}

		delete animation;
		animation = next;
	}

	if (_animationTable) {
		free(_animationTable);
		_animationTable = nullptr;
	}

	_animationHead = nullptr;
	_animationTail = nullptr;
	_animationCount = 0;
	_animationCapacity = 0;

	if (_kindTag == kDummyPartTag && _owner)
		delete static_cast<Mesh *>(_owner);

	_owner = nullptr;
}

MeshPart *MeshPart::createDummy(E3dApi *api, const char *name, float *pivotValue, float *positionOffset) {
	MeshPart *part = new MeshPart();

	part->_api = api;
	part->_kindTag = kDummyPartTag;

	Mesh *mesh = new Mesh();

	mesh->_api = api;
	part->_owner = mesh;
	part->_tag = kDummyPartTag;
	Common::strlcpy(mesh->_name, name, sizeof(mesh->_name));
	part->_matrixPointer = mesh->_rotation._m;
	part->_positionPointer = &mesh->_position._x;
	mesh->_pivot.set(pivotValue[0], pivotValue[1], pivotValue[2]);

	Vec3 offsetVector;
	Vec3 sum;

	offsetVector.set(positionOffset[0], positionOffset[1], positionOffset[2]);
	mesh->_pivot.add(&sum, &offsetVector);
	mesh->_position = sum;
	mesh->_rotation.setIdentity();
	part->_object = mesh;
	part->_objectName = mesh->_name;

	return part;
}

void *TargetPart::newAnimation() {
	TargetPartAnimation *animation = new TargetPartAnimation();

	animation->_api = _api;

	return animation;
}

int TargetPart::buildAnimationIndex() {
	if (_animationCount) {
		if (_animationCapacity < _animationCount || !_animationTable) {
			if (_animationTable)
				free(_animationTable);

			_animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * _animationCount));
			_animationCapacity = _animationCount;
		}

		PartAnimation *animation = _animationHead;
		PartAnimation **entry = _animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->_nextLink);
			entry++;
		}
	}

	_currentAnimationTable = _animationTable;

	return 1;
}

int TargetPart::copyAnimations(BodyPart *destination) {
	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(_animationHead);
	while (animation) {
		TargetPartAnimation *copy = static_cast<TargetPartAnimation *>(newAnimation());

		animation->_position.shareFrom(&copy->_position);
		Common::strlcpy(copy->_name, animation->_name, sizeof(copy->_name));

		if (destination->_animationHead) {
			destination->_animationTail->_nextLink = copy;
			copy->_prevLink = destination->_animationTail;
			copy->_nextLink = nullptr;
			destination->_animationTail = copy;
			destination->_animationCount++;
		} else {
			destination->_animationHead = copy;
			destination->_animationTail = copy;
			copy->_nextLink = nullptr;
			copy->_prevLink = nullptr;
			destination->_animationCount = 1;
		}

		animation = static_cast<TargetPartAnimation *>(animation->_nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int TargetPart::cloneInto(Scene *scene, const char *suffix) {
	return 0;
}

int TargetPart::resetAnimation(int index, int flag) {
	if (index < _animationCount) {
		static_cast<TargetPartAnimation *>(_currentAnimationTable[index])->_position.reset();
		_fractionalTime = 0.0f;
	}

	return 1;
}

int TargetPart::update(int index, int time, int frameCount, float step) {
	int animationIndex = index;

	if (index >= _animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + _fractionalTime;

		_fractionalTime = sum;

		if (!(sum < 1.0f))
			_fractionalTime = sum - 1.0f;
	}

	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(_currentAnimationTable[animationIndex]);

	if (_parent) {
		Vec3 translation;
		Vec3 transformed;

		translation.set(0.0f, 0.0f, 0.0f);
		animation->_position.evaluate(&translation._x, step);

		if (_parent->_matrixPointer) {
			translation.mulMat3To(&transformed, reinterpret_cast<Matrix3 *>(_parent->_matrixPointer));
			*reinterpret_cast<Vec3 *>(_positionPointer) = transformed;
			reinterpret_cast<Vec3 *>(_positionPointer)->addAssign(reinterpret_cast<Vec3 *>(_parent->_positionPointer));
		} else {
			translation.add(&transformed, reinterpret_cast<Vec3 *>(_parent->_positionPointer));
			*reinterpret_cast<Vec3 *>(_positionPointer) = transformed;
		}

		return 1;
	}

	animation->_position.evaluate(_positionPointer, step);

	return 1;
}

char *TargetPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(animationObject);
	float *track = static_cast<float *>(data);
	int effectiveRebase = rebase;

	if (_parent)
		effectiveRebase = 0;

	return reinterpret_cast<char *>(animation->_position.load(readInt32(track), readInt32(track + 1), track + 2, effectiveRebase, firstFrame, lastFrame));
}

void TargetPart::destroyAnimations() {
	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(_animationHead);
	while (animation) {
		TargetPartAnimation *next = static_cast<TargetPartAnimation *>(animation->_nextLink);

		animation->_position.freeKeys();
		delete animation;
		animation = next;
	}

	if (_animationTable) {
		free(_animationTable);
		_animationTable = nullptr;
	}

	_animationHead = nullptr;
	_animationTail = nullptr;
	_animationCount = 0;
	_animationCapacity = 0;
}

void *CameraPart::newAnimation() {
	CameraPartAnimation *animation = new CameraPartAnimation();

	animation->_api = _api;

	return animation;
}

int CameraPart::buildAnimationIndex() {
	if (_animationCount) {
		if (_animationCapacity < _animationCount || !_animationTable) {
			if (_animationTable)
				free(_animationTable);

			_animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * _animationCount));
			_animationCapacity = _animationCount;
		}

		PartAnimation *animation = _animationHead;
		PartAnimation **entry = _animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->_nextLink);
			entry++;
		}
	}

	_currentAnimationTable = _animationTable;

	return 1;
}

int CameraPart::copyAnimations(BodyPart *destination) {
	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(_animationHead);
	while (animation) {
		CameraPartAnimation *copy = static_cast<CameraPartAnimation *>(newAnimation());

		animation->_position.shareFrom(&copy->_position);
		animation->_fov.shareFrom(&copy->_fov);
		animation->_roll.shareFrom(&copy->_roll);
		Common::strlcpy(copy->_name, animation->_name, sizeof(copy->_name));

		if (destination->_animationHead) {
			destination->_animationTail->_nextLink = copy;
			copy->_prevLink = destination->_animationTail;
			copy->_nextLink = nullptr;
			destination->_animationTail = copy;
			destination->_animationCount++;
		} else {
			destination->_animationHead = copy;
			destination->_animationTail = copy;
			copy->_nextLink = nullptr;
			copy->_prevLink = nullptr;
			destination->_animationCount = 1;
		}

		animation = static_cast<CameraPartAnimation *>(animation->_nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int CameraPart::cloneInto(Scene *scene, const char *suffix) {
	Camera *camera = static_cast<Camera *>(_owner);
	char *cloneName = Scene::makeCloneName(_api, camera->_name, suffix);
	ObjectNode *existing = scene->_cameras.head;
	while (existing) {
		if (!scumm_stricmp(cloneName, existing->_name))
			return 0;

		existing = existing->_nextLink;
	}

	Camera *clone = camera->clone(scene, cloneName, nullptr);
	if (!clone) {
		warning("CameraPart::cloneInto(): cannot clone camera %s", camera->_name);

		return 0;
	}

	if (scene->_cameras.head) {
		scene->_cameras.tail->_nextLink = clone;
		clone->_prevLink = scene->_cameras.tail;
		clone->_nextLink = nullptr;
		scene->_cameras.tail = clone;
		scene->_cameras.count++;
	} else {
		scene->_cameras.head = clone;
		scene->_cameras.tail = clone;
		clone->_nextLink = nullptr;
		clone->_prevLink = nullptr;
		scene->_cameras.count = 1;
	}

	return 1;
}

int CameraPart::resetAnimation(int index, int flag) {
	if (index < _animationCount) {
		CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(_currentAnimationTable[index]);
		if (animation) {
			animation->_position.reset();
			animation->_fov.reset();
			animation->_roll.reset();
			_fractionalTime = 0.0f;
		}
	}

	return 1;
}

int CameraPart::update(int index, int time, int frameCount, float step) {
	Camera *camera = static_cast<Camera *>(_owner);
	int animationIndex = index;

	if (index >= _animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + _fractionalTime;

		_fractionalTime = sum;

		if (!(sum < 1.0f))
			_fractionalTime = sum - 1.0f;
	}

	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(_currentAnimationTable[animationIndex]);

	if (_parent) {
		Vec3 translation;
		Vec3 transformed;

		translation.set(0.0f, 0.0f, 0.0f);
		animation->_position.evaluate(&translation._x, step);

		if (_parent->_matrixPointer) {
			translation.mulMat3To(&transformed, reinterpret_cast<Matrix3 *>(_parent->_matrixPointer));
			*reinterpret_cast<Vec3 *>(_positionPointer) = transformed;
			reinterpret_cast<Vec3 *>(_positionPointer)->addAssign(reinterpret_cast<Vec3 *>(_parent->_positionPointer));
		} else {
			translation.add(&transformed, reinterpret_cast<Vec3 *>(_parent->_positionPointer));
			*reinterpret_cast<Vec3 *>(_positionPointer) = transformed;
		}
	} else {
		animation->_position.evaluate(_positionPointer, step);
	}

	animation->_fov.evaluate(&camera->_fov, step);
	animation->_roll.evaluate(&camera->_roll, step);

	return 1;
}

char *CameraPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(animationObject);
	float *track = static_cast<float *>(data);
	int effectiveRebase = rebase;

	if (_parent)
		effectiveRebase = 0;

	track = animation->_position.load(readInt32(track), readInt32(track + 1), track + 2, effectiveRebase, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	track = animation->_fov.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	return reinterpret_cast<char *>(animation->_roll.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame));
}

void CameraPart::destroyAnimations() {
	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(_animationHead);
	while (animation) {
		CameraPartAnimation *next = static_cast<CameraPartAnimation *>(animation->_nextLink);

		animation->_position.freeKeys();
		animation->_fov.freeKeys();
		animation->_roll.freeKeys();
		delete animation;
		animation = next;
	}

	if (_animationTable) {
		free(_animationTable);
		_animationTable = nullptr;
	}

	_animationHead = nullptr;
	_animationTail = nullptr;
	_animationCount = 0;
	_animationCapacity = 0;
}

void *LightPart::newAnimation() {
	LightPartAnimation *animation = new LightPartAnimation();

	animation->_api = _api;

	return animation;
}

int LightPart::buildAnimationIndex() {
	if (_animationCount) {
		if (_animationCapacity < _animationCount || !_animationTable) {
			if (_animationTable)
				free(_animationTable);

			_animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * _animationCount));
			_animationCapacity = _animationCount;
		}

		PartAnimation *animation = _animationHead;
		PartAnimation **entry = _animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->_nextLink);
			entry++;
		}
	}

	_currentAnimationTable = _animationTable;

	return 1;
}

int LightPart::copyAnimations(BodyPart *destination) {
	LightPartAnimation *animation = static_cast<LightPartAnimation *>(_animationHead);
	while (animation) {
		LightPartAnimation *copy = static_cast<LightPartAnimation *>(newAnimation());

		animation->_position.shareFrom(&copy->_position);
		animation->_color.shareFrom(&copy->_color);
		animation->_roll.shareFrom(&copy->_roll);
		animation->_falloff.shareFrom(&copy->_falloff);
		animation->_hotspot.shareFrom(&copy->_hotspot);
		Common::strlcpy(copy->_name, animation->_name, sizeof(copy->_name));

		if (destination->_animationHead) {
			destination->_animationTail->_nextLink = copy;
			copy->_prevLink = destination->_animationTail;
			copy->_nextLink = nullptr;
			destination->_animationTail = copy;
			destination->_animationCount++;
		} else {
			destination->_animationHead = copy;
			destination->_animationTail = copy;
			copy->_nextLink = nullptr;
			copy->_prevLink = nullptr;
			destination->_animationCount = 1;
		}

		animation = static_cast<LightPartAnimation *>(animation->_nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int LightPart::cloneInto(Scene *scene, const char *suffix) {
	Light *light = static_cast<Light *>(_owner);
	char *cloneName = Scene::makeCloneName(_api, light->_name, suffix);
	ObjectNode *existing = scene->_lights.head;
	while (existing) {
		if (!scumm_stricmp(cloneName, existing->_name))
			return 0;

		existing = existing->_nextLink;
	}

	Light *clone = light->clone(scene, cloneName, nullptr);
	if (!clone) {
		warning("LightPart::cloneInto(): cannot clone light %s", light->_name);

		return 0;
	}

	if (scene->_lights.head) {
		scene->_lights.tail->_nextLink = clone;
		clone->_prevLink = scene->_lights.tail;
		clone->_nextLink = nullptr;
		scene->_lights.tail = clone;
		scene->_lights.count++;
	} else {
		scene->_lights.head = clone;
		scene->_lights.tail = clone;
		clone->_nextLink = nullptr;
		clone->_prevLink = nullptr;
		scene->_lights.count = 1;
	}

	return 1;
}

int LightPart::resetAnimation(int index, int flag) {
	if (index >= _animationCount)
		return 1;

	LightPartAnimation *animation = static_cast<LightPartAnimation *>(_currentAnimationTable[index]);

	animation->_position.reset();
	animation->_color.reset();

	if ((static_cast<Light *>(_owner)->_flags & 1) != 0) {
		animation->_roll.reset();
		animation->_falloff.reset();
		animation->_hotspot.reset();
	}

	_fractionalTime = 0.0f;

	return 1;
}

int LightPart::update(int index, int time, int frameCount, float step) {
	Light *light = static_cast<Light *>(_owner);
	int animationIndex = index;

	if (index >= _animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + _fractionalTime;

		_fractionalTime = sum;

		if (!(sum < 1.0f))
			_fractionalTime = sum - 1.0f;
	}

	LightPartAnimation *animation = static_cast<LightPartAnimation *>(_currentAnimationTable[animationIndex]);

	if (_parent) {
		Vec3 translation;
		Vec3 transformed;

		translation.set(0.0f, 0.0f, 0.0f);
		animation->_position.evaluate(&translation._x, step);

		if (_parent->_matrixPointer) {
			translation.mulMat3To(&transformed, reinterpret_cast<Matrix3 *>(_parent->_matrixPointer));
			*reinterpret_cast<Vec3 *>(_positionPointer) = transformed;
			reinterpret_cast<Vec3 *>(_positionPointer)->addAssign(reinterpret_cast<Vec3 *>(_parent->_positionPointer));
		} else {
			translation.add(&transformed, reinterpret_cast<Vec3 *>(_parent->_positionPointer));
			*reinterpret_cast<Vec3 *>(_positionPointer) = transformed;
		}
	} else {
		animation->_position.evaluate(_positionPointer, step);
	}

	animation->_color.evaluate(&light->_color._r, step);

	float *color = &light->_color._r;
	float clamped;

	if (color[0] >= 0.0f)
		clamped = color[0];
	else
		clamped = 0.0f;

	color[0] = clamped;

	if (clamped > 1.0f)
		clamped = 1.0f;

	color[0] = clamped;

	if (color[1] >= 0.0f)
		clamped = color[1];
	else
		clamped = 0.0f;

	color[1] = clamped;

	if (clamped > 1.0f)
		clamped = 1.0f;

	color[1] = clamped;

	if (color[2] >= 0.0f)
		clamped = color[2];
	else
		clamped = 0.0f;

	color[2] = clamped;

	if (clamped > 1.0f)
		clamped = 1.0f;

	color[2] = clamped;
	light->_flags &= ~0x20u;

	if (light->_color._b + light->_color._g + light->_color._r == 0.0)
		light->_flags |= 0x20;

	if ((light->_flags & 1) != 0) {
		animation->_roll.evaluate(&light->_view._roll, step);
		animation->_hotspot.evaluate(&light->_hotspot, step);
		animation->_falloff.evaluate(&light->_falloff, step);
	}

	return 1;
}

char *LightPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	LightPartAnimation *animation = static_cast<LightPartAnimation *>(animationObject);
	float *track = static_cast<float *>(data);
	int effectiveRebase = rebase;

	if (_parent)
		effectiveRebase = 0;

	track = animation->_position.load(readInt32(track), readInt32(track + 1), track + 2, effectiveRebase, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	track = animation->_color.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);

	if (static_cast<Light *>(_owner)->_flags & 1) {
		if (!track)
			return nullptr;

		track = animation->_roll.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);
		if (!track)
			return nullptr;

		int32 marker = readInt32(track);

		track++;

		if (marker == kRangeMarker) {
			track = animation->_hotspot.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);
			if (!track)
				return nullptr;

			return reinterpret_cast<char *>(animation->_falloff.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame));
		}

		return reinterpret_cast<char *>(track - 1);
	}

	return reinterpret_cast<char *>(track);
}

void LightPart::destroyAnimations() {
	LightPartAnimation *animation = static_cast<LightPartAnimation *>(_animationHead);
	while (animation) {
		LightPartAnimation *next = static_cast<LightPartAnimation *>(animation->_nextLink);

		animation->_position.freeKeys();
		animation->_color.freeKeys();
		animation->_roll.freeKeys();
		animation->_falloff.freeKeys();
		animation->_hotspot.freeKeys();
		delete animation;
		animation = next;
	}

	if (_animationTable) {
		free(_animationTable);
		_animationTable = nullptr;
	}

	_animationHead = nullptr;
	_animationTail = nullptr;
	_animationCount = 0;
	_animationCapacity = 0;
}

Property *Body::findProperty(const char *propertyName) {
	if (!_properties._count)
		initProperties();

	return static_cast<Property *>(_properties.find(propertyName, 2));
}

void *Body::initProperties() {
	_properties.append(new Property("position", 262156, &_position._x), 0);
	_properties.append(new Property("posX", 131076, &_position._x), 0);
	_properties.append(new Property("posY", 131076, &_position._y), 0);
	_properties.append(new Property("posZ", 131076, &_position._z), 0);

	return _properties.append(new Property("rotation", 327716, _rotation._m), 0);
}

int Body::rebuildTables(Body *body) {
	body->buildTables();

	return 1;
}

BodyPart *Body::createPart(Scene *scene, int dummy, float *firstTriple, float *secondTriple, char *partName, char *parentName) {
	BodyPart *parentPart = nullptr;

	if (scumm_stricmp(parentName, "NULL")) {
		ObjectNode *candidate = _parts.head;
		while (candidate) {
			if (!scumm_stricmp(parentName, candidate->_name))
				break;

			candidate = candidate->_nextLink;
		}

		if (!candidate) {
			_api->_debugLog.error("Can't Find Object %s as a Father for %s", parentName, partName);

			return nullptr;
		}

		parentPart = static_cast<BodyPart *>(candidate);
	}

	char objectName[32];
	char extension[32];
	BodyPart *part;

	_api->_paths.splitExtension(partName, objectName, extension);

	if (dummy)
		part = MeshPart::createDummy(_api, objectName, firstTriple, secondTriple);
	else
		part = scene->bindObject(this, objectName, extension);

	if (!part) {
		warning("Body::createPart(): part %s of body %s not created", partName, _name);

		return nullptr;
	}

	part->_body = this;
	part->_parent = parentPart;

	if (!parentPart)
		part->_flags |= 0x20;

	if (!_parts.head && dummy)
		_flags |= 0x80;

	if (partName)
		Common::strlcpy(part->_name, partName, sizeof(part->_name));

	if (_parts.head) {
		_parts.tail->_nextLink = part;
		part->_prevLink = _parts.tail;
		part->_nextLink = nullptr;
		_parts.tail = part;
		_parts.count++;
	} else {
		_parts.head = part;
		_parts.tail = part;
		part->_nextLink = nullptr;
		part->_prevLink = nullptr;
		_parts.count = 1;
	}

	return part;
}

int *Body::readParts(Scene *scene, int *data) {
	float first[3] = { 0.0f, 0.0f, 0.0f };
	float second[3] = { 0.0f, 0.0f, 0.0f };
	int32 type = readInt32(data);
	int *cursor = data + 1;

	if (type == kChunkEnd)
		return cursor;

	while (true) {
		if (type == kDummyPartTag) {
			first[0] = readFloat32(cursor);
			first[1] = readFloat32(cursor + 1);
			first[2] = readFloat32(cursor + 2);
			second[0] = readFloat32(cursor + 3);
			second[1] = readFloat32(cursor + 4);
			second[2] = readFloat32(cursor + 5);
			cursor += 6;
		}

		char *partName = reinterpret_cast<char *>(cursor);
		char *parentName = reinterpret_cast<char *>(cursor + 8);

		cursor += 16;

		if (!createPart(scene, type, first, second, partName, parentName))
			break;

		type = readInt32(cursor);
		cursor++;

		if (type == kChunkEnd)
			return cursor;
	}

	return nullptr;
}

Animation *Body::cloneAnimation(const char *animationName) {
	Animation *result = new Animation();

	result->_api = _api;
	memcpy(result->_name, animationName, 32);

	return result;
}

char *Body::readAnimation(int index, char *data) {
	int32 endFrame = readInt32(data + 32);
	int32 startFrame = 0;
	int32 rangeEnd = endFrame;
	char *cursor = data + 36;

	if (readInt32(data + 36) == kRangeMarker) {
		startFrame = readInt32(data + 40);
		rangeEnd = readInt32(data + 44);
		endFrame = rangeEnd;
		cursor = data + 48;
	}

	Animation *animation = cloneAnimation(data);
	if (!animation)
		return nullptr;

	animation->_endFrame = endFrame;
	animation->_startFrame = startFrame;
	animation->_frameCount = endFrame - startFrame + 1;
	animation->_index = _animationCount;

	if (_animationHead) {
		_animationTail->_nextLink = animation;
		animation->_nextLink = nullptr;
		animation->_prevLink = _animationTail;
		_animationTail = animation;
		_animationCount++;
	} else {
		_animationHead = animation;
		_animationTail = animation;
		animation->_nextLink = nullptr;
		animation->_prevLink = nullptr;
		_animationCount = 1;
	}

	int32 separator = readInt32(cursor);
	char *trackName = cursor + 4;

	if (separator != kChunkEnd) {
		do {
			char *objectName = trackName;
			char *trackData = trackName + 32;
			ObjectNode *candidate = _parts.head;
			while (candidate) {
				if (!scumm_stricmp(objectName, candidate->_name))
					break;

				candidate = candidate->_nextLink;
			}

			if (!candidate) {
				_api->_debugLog.error("e3d:Cant find %s in body %s", objectName, _name);

				return nullptr;
			}

			BodyPart *part = static_cast<BodyPart *>(candidate);
			PartAnimation *partAnimation = static_cast<PartAnimation *>(part->newAnimation());

			if (data)
				Common::strlcpy(partAnimation->_name, data, sizeof(partAnimation->_name));

			if (part->_animationHead) {
				part->_animationTail->_nextLink = partAnimation;
				partAnimation->_prevLink = part->_animationTail;
				partAnimation->_nextLink = nullptr;
				part->_animationTail = partAnimation;
				part->_animationCount++;
			} else {
				part->_animationHead = partAnimation;
				part->_animationTail = partAnimation;
				partAnimation->_nextLink = nullptr;
				partAnimation->_prevLink = nullptr;
				part->_animationCount = 1;
			}

			char *next = part->load(partAnimation, animation->_frameCount, trackData, _flags & 8, startFrame, rangeEnd);
			if (!next)
				return nullptr;

			trackName = next + 4;
			separator = readInt32(next);
		} while (separator != kChunkEnd);
	}

	BodyPart *firstPart = static_cast<BodyPart *>(_parts.head);
	if (!firstPart) {
		warning("Body::readAnimation(): body %s has no parts", _name);

		return trackName;
	}

	firstPart->getAnimationInfo(_animationCount - 1, animation, nullptr);

	return trackName;
}

int Body::computeAnimationInfo(float *scaleValues) {
	BodyPart *firstPart = static_cast<BodyPart *>(_parts.head);
	Animation *animation = _animationHead;
	int result = 0;

	if (!firstPart)
		return result;

	for (int i = 0; animation; i++) {
		result = firstPart->getAnimationInfo(i, animation, scaleValues);
		animation = static_cast<Animation *>(animation->_nextLink);
	}

	return result;
}

int Body::buildTables() {
	if (_animationCount) {
		if (_animationCapacity < _animationCount || !_animationTable) {
			if (_animationTable)
				free(_animationTable);

			_animationTable = static_cast<Animation **>(malloc(sizeof(Animation *) * _animationCount));
			_animationCapacity = _animationCount;
		}

		Animation *animation = _animationHead;
		Animation **entry = _animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<Animation *>(animation->_nextLink);
			entry++;
		}
	}

	_animationCursor = _animationTable;

	if (_sequenceCount) {
		if (_sequenceCapacity < _sequenceCount || !_sequenceTable) {
			if (_sequenceTable)
				free(_sequenceTable);

			_sequenceTable = static_cast<Sequence **>(malloc(sizeof(Sequence *) * _sequenceCount));
			_sequenceCapacity = _sequenceCount;
		}

		Sequence *sequence = _sequenceHead;
		Sequence **entry = _sequenceTable;

		while (sequence) {
			*entry = sequence;
			sequence = static_cast<Sequence *>(sequence->_nextLink);
			entry++;
		}

		_sequenceCursor = _sequenceTable;

		if (!_sequenceTable)
			return _api->_debugLog.error("e3dBody->BuildTables(): Error Building SequenceTable");
	}

	ObjectNode *node = _parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);
		if (!part->buildAnimationIndex())
			return 0;

		node = node->_nextLink;
	}

	playByIndex(0, -1.0f);

	return 1;
}

int Body::playByName(char *animationName, float blend) {
	if (!_animationCount)
		return 0;

	Animation *animation = _animationHead;
	int index = 0;

	while (animation) {
		if (!scumm_stricmp(animationName, animation->_name))
			break;

		animation = static_cast<Animation *>(animation->_nextLink);
		index++;
	}

	if (!animation)
		index = -1;

	return playByIndex(index, blend);
}

int Body::playByIndex(int index, float blend) {
	int slot = index;
	Animation *animation = nullptr;

	if (index < 0 || index >= _animationCount)
		slot = 0;

	if (_animationCount) {
		if (_animationCursor)
			return startAnimation(_animationCursor[slot], blend, 0);

		slot %= _animationCount;

		if (_animationTable)
			return startAnimation(_animationTable[slot], blend, 0);

		animation = _animationHead;

		int walked = 0;
		while (animation && slot != walked) {
			animation = static_cast<Animation *>(animation->_nextLink);
			walked++;
		}
	}

	return startAnimation(animation, blend, 0);
}

int Body::startAnimation(Animation *animation, float blend, int keepSequence) {
	if (!keepSequence) {
		_flags &= 0xFFFFFDDF;
		_currentSequence = nullptr;
		_sequenceState = 0;
	}

	_time = 0.0f;
	_lastProcessedTime = 0.0f;
	_currentAnimation = animation;
	_currentAnimationIndex = 0;

	if (animation)
		_currentAnimationIndex = animation->_index;

	_flags &= 0xFFFFFFF9;

	ObjectNode *node = _parts.head;
	while (node) {
		if (!static_cast<BodyPart *>(node)->resetAnimation(_currentAnimationIndex, -1))
			return 0;

		node = node->_nextLink;
	}

	int frameCount = 0;

	if (animation)
		frameCount = animation->_frameCount;

	bool first = true;

	node = _parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);

		if (animation) {
			part->update(_currentAnimationIndex, 0, frameCount, blend);

			if (first) {
				if (part->_matrixPointer)
					reinterpret_cast<Matrix3 *>(part->_matrixPointer)->scaleDiagonal(&_scale._x);

				if (part->_positionPointer) {
					part->_positionPointer[0] = _scale._x * part->_positionPointer[0];
					part->_positionPointer[1] = _scale._y * part->_positionPointer[1];
					part->_positionPointer[2] = _scale._z * part->_positionPointer[2];
				}

				first = false;
			}
		}

		if ((part->_flags & 0x20) != 0) {
			if (part->_positionPointer)
				_rootPreviousPosition.set(part->_positionPointer[0], part->_positionPointer[1], part->_positionPointer[2]);

			applyRootTransform(part);
		}

		node = node->_nextLink;
	}

	_rootStartPosition = _rootPreviousPosition;

	if (_startCallback)
		_startCallback(this, 0, frameCount);

	return 1;
}

int Body::applyRootTransform(BodyPart *part) {
	if (!part->_parent || (part->_flags & 0x20) != 0) {
		if (part->_matrixPointer) {
			float product[9];

			_rotation.product(product, part->_matrixPointer);
			memcpy(part->_matrixPointer, product, sizeof(product));
		}

		if (part->_positionPointer) {
			Vec3 *partPosition = reinterpret_cast<Vec3 *>(part->_positionPointer);
			Vec3 delta;
			Vec3 moved;
			Vec3 sum;

			if ((_flags & 0x10) != 0) {
				if ((_flags & 8) != 0 && !_animationCount)
					partPosition->set(0.0f, 0.0f, 0.0f);

				partPosition->sub(&moved, &_rootPreviousPosition);
				delta = moved;
				_rootPreviousPosition = *partPosition;
				delta.mulMat3(&_rotation);
				_position.addAssign(&delta);
				_position.add(&sum, &_rootStartPosition);
				*partPosition = sum;
			} else {
				_position.add(&sum, partPosition);
				*partPosition = sum;
			}
		}
	}

	return 0;
}

int Body::queueSequenceByName(char *sequenceName, float *blend) {
	Sequence *sequence = _sequenceHead;
	int index = 0;

	while (sequence) {
		if (!scumm_stricmp(sequenceName, sequence->_name))
			break;

		sequence = static_cast<Sequence *>(sequence->_nextLink);
		index++;
	}

	if (!sequence)
		index = -1;

	return queueSequence(index, blend);
}

SequenceNode *Sequence::pickEndAnimation(Sequence *sequence, float time, float *blend) {
	SequenceNode *node = sequence->_endList._tail;
	if (node) {
		while (node->animation->_distance > time) {
			node = node->prev;
			if (!node) {
				node = sequence->_endList._head;

				break;
			}
		}
	} else {
		node = sequence->_endList._head;
	}

	if (!node) {
		warning("Sequence::pickEndAnimation(): sequence %s has no end animations", sequence->_name);

		return nullptr;
	}

	*blend = time - node->animation->_distance;

	return node;
}

int Body::runPathSequence(int index, float *points, int count) {
	if (count <= 0)
		return 0;

	if (index < 0) {
		_api->_debugLog.showMessage("ERROR! RunPathSequence on %s anim -1", _name);

		return 0;
	}

	Sequence *previous = _currentSequence;
	Sequence *sequence = nullptr;

	if (_sequenceCursor) {
		sequence = _sequenceCursor[index];
	} else if (_sequenceCount) {
		int slot = index % _sequenceCount;

		if (_sequenceTable) {
			sequence = _sequenceTable[slot];
		} else {
			sequence = _sequenceHead;

			int walked = 0;
			while (sequence && slot != walked) {
				sequence = static_cast<Sequence *>(sequence->_nextLink);
				walked++;
			}
		}
	}

	if (!sequence) {
		warning("Body::runPathSequence(): sequence %d of %s not found", index, _name);

		return 0;
	}

	if (previous != sequence)
		_sequenceState = 0;

	_flags &= 0xFFFFFFDF;
	_currentSequence = sequence;

	if (!points) {
		_flags &= 0xFFFFFDFF;
		sequence->_pathTraveled = 0.0f;
		sequence->_pathLength = 0.0f;
		_pathState = 0;

		return 0;
	}

	if ((_flags & 0x200) == 0 && (_sequenceState == 5 || !previous)) {
		if (!sequence->_startList._head) {
			warning("Body::runPathSequence(): sequence %s has no start animations", sequence->_name);

			return 0;
		}

		float *lastPoint = &points[3 * count - 3];

		_pathPoints = points;
		_pathEnd.set(lastPoint[0], lastPoint[1], lastPoint[2]);

		Vec3 firstPoint;

		firstPoint.set(points[0], points[1], points[2]);
		firstPoint.sub(&_pathDirection, &_position);

		float lengthSquared = _pathDirection._x * _pathDirection._x + _pathDirection._y * _pathDirection._y + _pathDirection._z * _pathDirection._z;
		float inverseLength;

		if (lengthSquared == 0.0f) {
			inverseLength = 0.0f;
		} else {
			inverseLength = (float)sqrt(lengthSquared);
			if (inverseLength != 0.0f)
				inverseLength = 1.0f / inverseLength;
		}

		_pathDirection._x = inverseLength * _pathDirection._x;
		_pathDirection._y = inverseLength * _pathDirection._y;
		_pathDirection._z = inverseLength * _pathDirection._z;
		sequence->_pathTraveled = 0.0f;
		sequence->_pathLength = 0.0f;

		Vec3 previousPoint;

		previousPoint = _position;

		float *point = points;

		for (int i = count; i; i--) {
			float deltaY = point[1] - previousPoint._y;
			float deltaZ = point[2] - previousPoint._z;
			float deltaX = point[0] - previousPoint._x;
			float distanceSquared = deltaZ * deltaZ + deltaY * deltaY + deltaX * deltaX;
			float distance;

			if (distanceSquared == 0.0f)
				distance = 0.0f;
			else
				distance = (float)sqrt(distanceSquared);

			sequence->_pathLength = distance + sequence->_pathLength;
			previousPoint.set(point[0], point[1], point[2]);
			point += 3;
		}

		Animation *startAnimationEntry = sequence->_startList._head->animation;

		_pathCurrentAnimation = startAnimationEntry;

		if (sequence->_pathLength > startAnimationEntry->_distance) {
			if (!sequence->_loopList._head) {
				warning("Body::runPathSequence(): sequence %s has no loop animations", sequence->_name);

				return 0;
			}

			_pathLoopCursor = sequence->_loopList._head;

			Animation *loopAnimation = sequence->_loopList._head->animation;
			int64 loops = 0;

			if (loopAnimation->_distance == 0.0f)
				warning("Body::runPathSequence(): zero loop distance in sequence %s", sequence->_name);
			else
				loops = (int64)((sequence->_pathLength - startAnimationEntry->_distance) / loopAnimation->_distance);

			_pathLoopCount = (int)loops;

			float remaining = sequence->_pathLength - startAnimationEntry->_distance - (float)(int)loops * loopAnimation->_distance;

			_pathFinalNode = Sequence::pickEndAnimation(sequence, remaining, &_leftoverDistance);

			int32 frames = _pathCurrentAnimation->_frameCount + _pathLoopCount * loopAnimation->_frameCount;
			float speed = 0.0f;

			if (frames == 0)
				warning("Body::runPathSequence(): zero frame count in sequence %s", sequence->_name);
			else
				speed = _leftoverDistance / (float)frames;

			_speedScale = speed;
			_pathDirection._x = speed * _pathDirection._x;
			_pathDirection._y = speed * _pathDirection._y;
			_pathDirection._z = speed * _pathDirection._z;
			_pathCurrentAnimation = sequence->_startList._head->animation;
			_pathLoopCursor = nullptr;

			if (_pathLoopCount) {
				if ((_pathLoopCount & 1) != 0) {
					_pathLoopCursor = sequence->_loopList._head;

					SequenceNode *next = sequence->_startList._head->next;
					if (next) {
						_pathCurrentAnimation = next->animation;
					} else {
						SequenceNode *loopNext = sequence->_loopList._head->next;
						if (loopNext)
							_pathLoopCursor = loopNext;
					}
				} else {
					_pathCurrentAnimation = sequence->_startList._head->animation;
					_pathLoopCursor = sequence->_loopList._head;
				}
			}
		} else {
			_pathLoopCount = 0;

			Animation *animation = sequence->_startList._head->animation;

			_pathLoopCursor = nullptr;
			_pathCurrentAnimation = animation;
			_pathFinalNode = sequence->_endList._head;

			float leftover = sequence->_pathLength - animation->_distance;
			float speed = 0.0f;

			_leftoverDistance = leftover;

			if (animation->_frameCount == 0)
				warning("Body::runPathSequence(): zero frame count in sequence %s", sequence->_name);
			else
				speed = leftover / (float)animation->_frameCount;

			_speedScale = speed;
			_pathDirection._x = speed * _pathDirection._x;
			_pathDirection._y = speed * _pathDirection._y;
			_pathDirection._z = speed * _pathDirection._z;
		}

		startAnimation(_pathCurrentAnimation, 0.0f, 1);
		_flags |= 0x200;
		_pathState = 1;
	}

	if ((_flags & 0x200) != 0 && _pathState == 5) {
		_pathState = 0;
		_flags &= 0xFFFFFDFF;

		return 0;
	}

	return 1;
}

int Body::queueSequence(int index, float *blend) {
	uint32 oldFlags = _flags;
	if ((oldFlags & 0x20) != 0)
		return 0;

	if (index < 0)
		return 0;

	Sequence *sequence = nullptr;

	if (_sequenceCursor) {
		sequence = _sequenceCursor[index];
	} else if (_sequenceCount) {
		int slot = index % _sequenceCount;

		if (_sequenceTable) {
			sequence = _sequenceTable[slot];
		} else {
			sequence = _sequenceHead;

			int walked = 0;
			while (sequence && slot != walked) {
				sequence = static_cast<Sequence *>(sequence->_nextLink);
				walked++;
			}
		}
	}

	if (_currentSequence != sequence)
		_sequenceState = 0;

	_currentSequence = sequence;
	_flags = oldFlags | 0x20;

	if (!sequence) {
		warning("Body::queueSequence(): sequence %d of %s not found", index, _name);

		return 1;
	}

	if (blend && *blend > 0.0)
		sequence->_counter = blend;
	else
		sequence->_counter = nullptr;

	return 1;
}

int Body::updateSequence(Sequence *sequence, float stepTime, int tick) {
	float *counter = _currentSequence->_counter;
	if (counter) {
		Animation *animation = _currentAnimation;
		if ((double)animation->_frameCount == _time)
			*counter = *counter - animation->_distance;
	}

	uint32 oldFlags = _flags;
	if ((oldFlags & 0x200) == 0) {
		if (!(tick & 0xFF)) {
			_flags = oldFlags & 0xFFFFFDFF;

			return 1;
		}

		if ((oldFlags & 0x20) != 0) {
			Animation *animation = _currentAnimation;
			bool startLoop = false;

			switch (_sequenceState) {
			case 0: {
				Animation *startEntry = sequence->_startList._head->animation;

				animation = _currentAnimation;
				if (animation != startEntry && sequence->_blendTable && sequence->_blendTable[animation->_index].from == animation) {
					if ((double)animation->_frameCount <= _time) {
						_blendEntry = &sequence->_blendTable[animation->_index];
						startAnimation(_blendEntry->to, 0.0f, 1);
						_sequenceState = 2;
					}
				} else {
					startAnimation(startEntry, 0.0f, 1);
					_sequenceState = 1;
				}

				break;
			}
			case 1:
				if ((double)animation->_frameCount <= _time) {
					_loopCursor = sequence->_loopList._head;
					_exitCursor = sequence->_exitList._head;
					startLoop = true;
				}

				break;
			case 2:
				if ((double)animation->_frameCount <= _time) {
					_loopCursor = _blendEntry->loopNode;
					_exitCursor = _blendEntry->exitNode;
					startLoop = true;
				}

				break;
			case 3:
				if ((double)animation->_frameCount <= _time) {
					_loopCursor = _loopCursor->next;
					_exitCursor = _exitCursor->next;

					if (!_loopCursor) {
						_loopCursor = sequence->_loopList._head;
						_exitCursor = sequence->_exitList._head;
					}

					startLoop = true;
				}

				break;
			default:
				break;
			}

			if (startLoop) {
				startAnimation(_loopCursor->animation, _time - (float)animation->_frameCount, 1);
				_sequenceState = 3;
			}

			_flags &= 0xFFFFFDDF;

			return 1;
		}

		Animation *nextAnimation = nullptr;
		bool switchAnimation = false;

		if (_sequenceState == 1) {
			if ((double)_currentAnimation->_frameCount <= _time) {
				nextAnimation = sequence->_exitList._tail->animation;
				switchAnimation = true;
			}
		} else if (_sequenceState == 2) {
			if ((double)_currentAnimation->_frameCount <= _time) {
				SequenceNode *exitNode = _blendEntry->exitNode->prev;
				if (!exitNode)
					exitNode = sequence->_exitList._tail;

				nextAnimation = exitNode->animation;
				switchAnimation = true;
			}
		} else if (_sequenceState == 3 && (double)_currentAnimation->_frameCount <= _time) {
			nextAnimation = _exitCursor->animation;
			switchAnimation = true;
		}

		if (switchAnimation) {
			_sequenceState = 5;
			startAnimation(nextAnimation, 0.0f, 0);
		}

		_flags &= 0xFFFFFDDF;

		return 1;
	}

	if (_pathState == 1) {
		float frames = (float)_currentAnimation->_frameCount;
		if (_time >= (double)frames) {
			if (_pathLoopCount) {
				startAnimation(_pathLoopCursor->animation, _time - frames, 1);
				_pathState = 3;
			} else {
				startAnimation(_pathFinalNode->animation, 0.0f, 1);
				_pathState = 4;
			}
		}
	} else if (_pathState != 3) {
		if (_pathState == 4 && (double)_currentAnimation->_frameCount <= _time) {
			_position = _pathEnd;
			_pathState = 5;
		}
	} else {
		Animation *animation = _currentAnimation;
		if ((double)animation->_frameCount <= _time) {
			int remaining = _pathLoopCount - 1;
			bool wasLast = _pathLoopCount == 1;

			_pathLoopCount = remaining;

			if (remaining >= 0 && !wasLast) {
				_pathLoopCursor = _pathLoopCursor->next;
				if (!_pathLoopCursor)
					_pathLoopCursor = sequence->_loopList._head;

				startAnimation(_pathLoopCursor->animation, _time - (float)animation->_frameCount, 1);
				_pathState = 3;
			} else {
				startAnimation(_pathFinalNode->animation, _time - (float)animation->_frameCount, 1);
				_pathState = 4;
			}
		}
	}

	if (_pathState != 4) {
		Vec3 stepVector;

		_pathDirection.scale(&stepVector, stepTime);
		_position.addAssign(&stepVector);
	}

	_flags &= ~0x20u;

	return 1;
}

int Body::step(float stepTime, int tick) {
	int result = 2;

	if ((_flags & 2) != 0)
		return result;

	if (!_currentAnimation) {
		if (_parts.head)
			applyRootTransform(static_cast<BodyPart *>(_parts.head));
		else
			warning("Body::step(): body %s has no parts", _name);

		return 0;
	}

	if (_currentSequence)
		updateSequence(_currentSequence, stepTime, tick);

	Animation *animation = _currentAnimation;
	if (!animation)
		return 0;

	float frameTotal = (float)animation->_frameCount;
	if (frameTotal < _time) {
		float remaining = frameTotal - _lastProcessedTime;
		bool first = true;

		if (remaining > 0.0f) {
			ObjectNode *node = _parts.head;
			while (node) {
				BodyPart *part = static_cast<BodyPart *>(node);

				part->update(_currentAnimationIndex, (int)(int64)_time, _currentAnimation->_frameCount, remaining);

				if (first) {
					float scaleValues[3] = { _scale._x, _scale._y, _scale._z };

					if (part->_matrixPointer)
						reinterpret_cast<Matrix3 *>(part->_matrixPointer)->scaleDiagonal(scaleValues);

					if (part->_positionPointer) {
						part->_positionPointer[0] = scaleValues[0] * part->_positionPointer[0];
						part->_positionPointer[1] = scaleValues[1] * part->_positionPointer[1];
						part->_positionPointer[2] = scaleValues[2] * part->_positionPointer[2];
					}

					first = false;
				}

				applyRootTransform(part);
				node = node->_nextLink;
			}
		}

		Animation *finished = _currentAnimation;

		_lastProcessedTime = (float)finished->_frameCount;

		if (_endCallback)
			_endCallback(this, (int)(int64)_time, finished->_frameCount);

		uint32 oldFlags = _flags;
		if ((oldFlags & 1) != 0) {
			playByIndex(_currentAnimationIndex, _time - (float)_currentAnimation->_frameCount);

			return 0;
		}

		_flags = oldFlags | 4;

		return 0;
	}

	bool first = true;
	ObjectNode *node = _parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);

		part->update(_currentAnimationIndex, (int)(int64)_time, _currentAnimation->_frameCount, stepTime);

		if (first) {
			if (part->_matrixPointer)
				reinterpret_cast<Matrix3 *>(part->_matrixPointer)->scaleDiagonal(&_scale._x);

			if (part->_positionPointer) {
				part->_positionPointer[0] = _scale._x * part->_positionPointer[0];
				part->_positionPointer[1] = _scale._y * part->_positionPointer[1];
				part->_positionPointer[2] = _scale._z * part->_positionPointer[2];
			}

			first = false;
		}

		applyRootTransform(part);
		node = node->_nextLink;
	}

	if ((tick & 0xFF) != 0 && _tickCallback)
		_tickCallback(this, (int)(int64)_time, _currentAnimation->_frameCount);

	float advanced = stepTime + _time;

	_lastProcessedTime = _time;
	_time = advanced;

	return 1;
}

int Body::setFlags(int mask, int value) {
	int result;

	if (value) {
		result = mask;
		_flags |= mask;
	} else {
		result = ~mask & _flags;
		_flags = result;
	}

	return result;
}

int Body::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char kindToken[1024];
	char partName[1024];
	char parentName[1024];
	float first[3] = { 0.0f, 0.0f, 0.0f };
	float second[3] = { 0.0f, 0.0f, 0.0f };

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{"))
			continue;

		if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues(&_userData, 0);
		} else if (!scumm_stricmp(token, "seq")) {
			char sequenceName[1024];
			int tokenResult = tokenizer->getToken(0, sequenceName);
			if (tokenResult < 0) {
				if (_api->_verboseLogging)
					_api->_debugLog.error("Errore nel parsing %d", tokenResult);

				return 0;
			}

			Sequence *sequence = _sequenceHead;
			while (sequence) {
				if (!scumm_stricmp(sequenceName, sequence->_name))
					break;

				sequence = static_cast<Sequence *>(sequence->_nextLink);
			}

			if (!sequence) {
				sequence = new Sequence();
				sequence->_api = _api;
				Common::strlcpy(sequence->_name, sequenceName, sizeof(sequence->_name));

				if (_sequenceHead) {
					_sequenceTail->_nextLink = sequence;
					sequence->_prevLink = _sequenceTail;
					sequence->_nextLink = nullptr;
					_sequenceTail = sequence;
					_sequenceCount++;
				} else {
					_sequenceHead = sequence;
					_sequenceTail = sequence;
					sequence->_nextLink = nullptr;
					sequence->_prevLink = nullptr;
					_sequenceCount = 1;
				}
			}

			if (!sequence->readProperties(this, tokenizer))
				return 0;
		} else if (!scumm_stricmp(token, "object")) {
			int kind = readKeywordIndex(tokenizer, kindToken, "dummy", "camera", "light", "mesh", (char *)nullptr);
			int dummy;

			tokenizer->getToken(0, partName);
			tokenizer->getToken(0, parentName);

			if (kind) {
				dummy = 0;
			} else {
				if (tokenizer->readFloat(&first[0], 0) && tokenizer->readFloat(&first[1], 0))
					tokenizer->readFloat(&first[2], 0);

				if (tokenizer->readFloat(&second[0], 0) && tokenizer->readFloat(&second[1], 0))
					tokenizer->readFloat(&second[2], 0);

				dummy = 1;
			}

			if (!createPart(scene, dummy, first, second, partName, parentName))
				return 0;
		} else if (!scumm_stricmp(token, "Position")) {
			if (tokenizer->readFloat(&_position._x, 0) && tokenizer->readFloat(&_position._y, 0))
				tokenizer->readFloat(&_position._z, 0);
		}
	}

	return 1;
}

void Sequence::freeTransitions() {
	_loopList.clear();
	_exitList.clear();
	_endList.clear();

	if (_blendTable) {
		free(_blendTable);
		_blendTable = nullptr;
	}
}

int Sequence::readProperties(Body *body, Tokenizer *tokenizer) {
	char token[1024];
	char argument[1024];

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{"))
			continue;

		if (!scumm_stricmp(token, "0>0") || !scumm_stricmp(token, "stop")) {
			while (tokenizer->getToken(1, argument) >= 0) {
				Animation *animation = findAnimation(body, argument);
				if (!animation)
					return _api->_debugLog.showMessage("seq: Cant'find %s in 1>0 nella stop %s del body %s", argument, _name, body->_name);

				appendSequenceNode(&_stopList, animation);
			}

			if (_api->_verboseLogging)
				_api->_debugLog.error("Parse error in seq [%s] 1>0 \"%s\"", _name, argument);
		} else if (!scumm_stricmp(token, "0>1") || !scumm_stricmp(token, "start")) {
			while (tokenizer->getToken(1, argument) >= 0) {
				Animation *animation = findAnimation(body, argument);
				if (!animation)
					return _api->_debugLog.showMessage("seq: Cant'find %s in 0>1 nella start %s del body %s", argument, _name, body->_name);

				appendSequenceNode(&_startList, animation);
			}

			if (_api->_verboseLogging)
				_api->_debugLog.error("Parse error in seq [%s] 0>1 \"%s\"", _name, argument);
		} else if (!scumm_stricmp(token, "1>1") || !scumm_stricmp(token, "seq")) {
			while (tokenizer->getToken(1, argument) >= 0) {
				Animation *animation = findAnimation(body, argument);
				if (!animation)
					return _api->_debugLog.showMessage("seq: Cant'find %s in 1>1 nella seq %s del body %s", argument, _name, body->_name);

				appendSequenceNode(&_loopList, animation);
			}

			if (_api->_verboseLogging)
				_api->_debugLog.error("Parse error in seq [%s] 1>1 \"%s\"", _name, argument);
		} else if (!scumm_stricmp(token, "1>0") || !scumm_stricmp(token, "fromseq")) {
			while (tokenizer->getToken(1, argument) >= 0) {
				Animation *animation = findAnimation(body, argument);
				if (!animation)
					return _api->_debugLog.showMessage("seq: Cant'find %s in 1>0 nella seq %s del body %s", argument, _name, body->_name);

				appendSequenceNode(&_exitList, animation);
			}

			if (_api->_verboseLogging)
				_api->_debugLog.error("Parse error in seq [%s] 1>0 \"%s\"", _name, argument);
		} else if (!scumm_stricmp(token, "end_seq") || !scumm_stricmp(token, "endseq")) {
			tokenizer->skipUntil(0, "{");

			while (tokenizer->getToken(0, argument) >= 0 && scumm_stricmp(argument, "}")) {
				Animation *animation = findAnimation(body, argument);
				if (animation)
					appendSequenceNode(&_endList, animation);
			}
		} else if (!scumm_stricmp(token, "table") || !scumm_stricmp(token, "blending")) {
			tokenizer->skipUntil(0, "{");
			_blendTable = static_cast<BlendEntry *>(malloc(sizeof(BlendEntry) * body->_animationCount));
			if (!_blendTable)
				return _api->_debugLog.error("Cannot allocate Blend Table for Seq %s of body %s", _name, body->_name);

			memset((void *)_blendTable, 0, sizeof(BlendEntry) * body->_animationCount);

			while (tokenizer->getToken(0, argument) >= 0 && scumm_stricmp(argument, "}")) {
				Animation *from = findAnimation(body, argument);
				if (!from) {
					_api->_debugLog.fatalError("Error searching ani %s in body %s", argument, body->_name);

					return 0;
				}

				BlendEntry *entry = &_blendTable[from->_index];

				entry->from = from;

				if (tokenizer->getToken(0, argument) < 0)
					break;

				Animation *to = findAnimation(body, argument);

				entry->to = to;

				if (!to) {
					_api->_debugLog.fatalError("Error searching ani %s in body %s", argument, body->_name);

					return 0;
				}

				if (tokenizer->getToken(0, argument) < 0)
					break;

				Animation *via = findAnimation(body, argument);
				if (!via)
					return _api->_debugLog.error("Error searching ani %s in body %s", argument, body->_name);

				SequenceNode *loopNode = _loopList._head;
				SequenceNode *exitNode = _exitList._head;

				if (loopNode) {
					while (loopNode->animation != via) {
						loopNode = loopNode->next;
						exitNode = exitNode->next;

						if (!loopNode)
							break;
					}

					if (loopNode) {
						entry->loopNode = loopNode;
						entry->exitNode = exitNode;
					}
				}
			}
		}
	}

	if (!_blendTable) {
		warning("Sequence::readProperties(): sequence %s of %s has no blending table", _name, body->_name);

		return 1;
	}

	SequenceNode *loopNode = _loopList._head;
	SequenceNode *exitNode = _exitList._head;

	for (; loopNode; loopNode = loopNode->next) {
		Animation *animation = loopNode->animation;
		if (!animation)
			break;

		if (!exitNode) {
			warning("Sequence::readProperties(): sequence %s has no exit animations", _name);

			break;
		}

		BlendEntry *entry = &_blendTable[animation->_index];

		entry->from = animation;

		SequenceNode *next = loopNode->next;
		if (!next)
			next = _loopList._head;

		entry->to = next->animation;

		SequenceNode *loopAfter = loopNode->next;
		if (!loopAfter)
			loopAfter = _loopList._head;

		SequenceNode *exitAfter = exitNode->next;
		if (!exitAfter) {
			exitAfter = _endList._head;
			if (!exitAfter)
				exitAfter = exitNode;
		}

		SequenceNode *loopTarget = loopAfter->next;
		if (!loopTarget)
			loopTarget = _loopList._head;

		entry->loopNode = loopTarget;

		SequenceNode *exitTarget = exitAfter->next;
		if (!exitTarget)
			exitTarget = _loopList._head;

		entry->exitNode = exitTarget;
		exitNode = exitNode->next;
		if (!exitNode)
			exitNode = _exitList._head;
	}

	for (SequenceNode *exitEntry = _exitList._head; exitEntry; exitEntry = exitEntry->next) {
		Animation *animation = exitEntry->animation;
		if (!animation)
			break;

		if (!_startList._head) {
			warning("Sequence::readProperties(): sequence %s has no start animations", _name);

			break;
		}

		BlendEntry *entry = &_blendTable[animation->_index];

		entry->from = animation;
		entry->to = _startList._head->animation;
		entry->loopNode = _loopList._head;
		entry->exitNode = _exitList._head;
	}

	for (int i = 0; i < body->_animationCount; i++) {
		BlendEntry *entry = &_blendTable[i];
		if (!entry->from)
			continue;

		if (!entry->to || !entry->loopNode) {
			warning("Sequence::readProperties(): incomplete blend entry %d in sequence %s", i, _name);

			continue;
		}

		Animation *to = entry->to;
		BlendEntry *target = &_blendTable[to->_index];

		target->from = to;
		target->to = entry->loopNode->animation;

		SequenceNode *afterLoop = entry->loopNode->next;
		if (!afterLoop)
			afterLoop = _loopList._head;

		Animation *afterAnimation = afterLoop->animation;
		SequenceNode *searchLoop = _loopList._head;
		SequenceNode *searchExit = _exitList._head;

		if (searchLoop) {
			while (searchLoop->animation != afterAnimation) {
				searchLoop = searchLoop->next;
				searchExit = searchExit->next;

				if (!searchLoop)
					break;
			}

			if (searchLoop) {
				target->loopNode = searchLoop;
				target->exitNode = searchExit;
			}
		}
	}

	return 1;
}

Body::~Body() {
	ListIterator iterator;

	iterator._list = &_properties;
	iterator._valid = false;
	iterator.init(0, 0, true, 1);

	void **entry = (iterator.*(iterator._nextFunc))();
	for (iterator._valid = entry != nullptr; entry; iterator._valid = entry != nullptr) {
		void *value = entry[1];
		if (value)
			delete static_cast<Property *>(value);

		if (entry != value && (_properties._flags & 2) == 0)
			delete static_cast<ListNode *>(static_cast<void *>(entry));

		entry = (iterator.*(iterator._nextFunc))();
	}

	_properties.clear(false);

	if (_parts.count) {
		static_cast<BodyPart *>(_parts.head)->_parent = nullptr;
		_flags &= ~0x40u;
	}

	if ((_flags & 0x100) == 0) {
		Sequence *sequence = _sequenceHead;
		while (sequence) {
			Sequence *next = static_cast<Sequence *>(sequence->_nextLink);

			sequence->freeTransitions();
			sequence->_endList.clear();
			sequence->_exitList.clear();
			sequence->_loopList.clear();
			sequence->_stopList.clear();

			SequenceNode *node = sequence->_startList._head;
			while (node) {
				SequenceNode *removed = node;

				node = node->next;
				sequence->_startList.remove(removed);
			}

			delete sequence;
			sequence = next;
		}

		if (_sequenceTable) {
			free(_sequenceTable);
			_sequenceTable = nullptr;
		}

		_sequenceHead = nullptr;
		_sequenceTail = nullptr;
		_sequenceCount = 0;
		_sequenceCapacity = 0;

		Animation *animation = _animationHead;
		while (animation) {
			Animation *next = static_cast<Animation *>(animation->_nextLink);

			delete animation;
			animation = next;
		}

		if (_animationTable) {
			free(_animationTable);
			_animationTable = nullptr;
		}

		_animationHead = nullptr;
		_animationTail = nullptr;
		_animationCount = 0;
		_animationCapacity = 0;
	}

	ObjectNode *node = _parts.head;
	while (node) {
		ObjectNode *next = node->_nextLink;
		BodyPart *part = static_cast<BodyPart *>(node);

		part->destroyAnimations();
		delete part;
		node = next;
	}

	if (_parts.indexTable) {
		free(_parts.indexTable);
		_parts.indexTable = nullptr;
	}

	_parts.head = nullptr;
	_parts.tail = nullptr;
	_parts.count = 0;
	_parts.indexCapacity = 0;

	NodeListEntry *sensorEntry = _sensorSets._head;
	while (sensorEntry) {
		SensorSet *item = static_cast<SensorSet *>(sensorEntry->item);
		NodeListEntry *next = sensorEntry->next;

		item->clearSpheres();
		delete item;
		sensorEntry = next;
	}

	_sensorSets.clear();

	if (_sensorBound) {
		delete _sensorBound;
		_sensorBound = nullptr;
	}

	_secondList.clear();
}

Body::Body() : _properties(false, nullptr) {
	_name[0] = 0;
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = nullptr;
	_parts.count = 0;
	_parts.tail = nullptr;
	_parts.head = nullptr;
	_parts.indexCapacity = 0;
	_parts.indexTable = nullptr;
	_animationCount = 0;
	_animationTail = nullptr;
	_animationHead = nullptr;
	_animationCapacity = 0;
	_animationTable = nullptr;
	_sequenceCount = 0;
	_sequenceTail = nullptr;
	_sequenceHead = nullptr;
	_sequenceCapacity = 0;
	_sequenceTable = nullptr;
	_pathEnd.set(0.0f, 0.0f, 0.0f);
	_pathDirection.set(0.0f, 0.0f, 0.0f);
	_scale.set(0.0f, 0.0f, 0.0f);
	_position.set(0.0f, 0.0f, 0.0f);
	_rootPreviousPosition.set(0.0f, 0.0f, 0.0f);
	_rootStartPosition.set(0.0f, 0.0f, 0.0f);
	_boundsMin.set(0.0f, 0.0f, 0.0f);
	_boundsMax.set(0.0f, 0.0f, 0.0f);
	_boundsCenter.set(0.0f, 0.0f, 0.0f);
	_boundsRadius = 0.0f;
	_boundsRadiusSquared = 0.0f;
	_depthMax.set(0.0f, 0.0f, 0.0f);
	_depthMin.set(0.0f, 0.0f, 0.0f);
	_shown = 1;
	_defaultValue = 0;
	_rotation.setIdentity();
	_flags = 0;
	_currentAnimationIndex = 0;
	_time = 0.0f;
	_currentAnimation = nullptr;
	_animationCursor = nullptr;
	_startCallback = nullptr;
	_tickCallback = nullptr;
	_endCallback = nullptr;
	_userData = nullptr;
	_sequenceCursor = nullptr;
	_currentSequence = nullptr;
	_sequenceState = 0;
	_exitCursor = nullptr;
	_loopCursor = nullptr;
	_pathLoopCursor = nullptr;
	_pathFinalNode = nullptr;
	_pathCurrentAnimation = nullptr;
	_pathPoints = nullptr;
	_pathState = 0;
	_pathLoopCount = 0;
	_leftoverDistance = 0.0f;
	_speedScale = 0.0f;
	_blendEntry = nullptr;
	_lastProcessedTime = 0.0f;
	_scale.set(1.0f, 1.0f, 1.0f);
	_sensorBound = new SensorBound();
	_sensorBound->_centroid.set(0.0f, 0.0f, 0.0f);
	_sensorBound->_radiusSquared = 0.0;
}

int Body::hasVisibleMeshPart() {
	ObjectNode *node = _parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);
		if (part->_kindTag == kMeshPartTag) {
			Mesh *mesh = static_cast<Mesh *>(part->_object);
			if ((mesh->_flags & 0x20000) == 0 && (int32)mesh->_flags2 >= 0)
				return 1;

			if ((mesh->_flags & 0x20000) != 0 && static_cast<SkinBone *>(mesh->_attachment)->_flesh)
				return 1;
		}

		node = node->_nextLink;
	}

	return 0;
}

void LinkedList::remove(SequenceNode *node) {
	SequenceNode *next = node->next;
	if (next) {
		SequenceNode *previous = node->prev;
		if (previous) {
			previous->next = next;
			node->next->prev = node->prev;
		} else {
			_head = next;
			node->next->prev = nullptr;
		}

		_count--;
	} else {
		SequenceNode *previous = node->prev;
		if (previous) {
			previous->next = nullptr;
			_tail = node->prev;
			_count--;
		} else {
			_tail = nullptr;
			_head = nullptr;
			_count = 0;
		}
	}

	delete node;
}

void LinkedList::clear() {
	SequenceNode *node = _head;
	while (node) {
		SequenceNode *current = node;

		node = node->next;
		if (node) {
			SequenceNode *previous = current->prev;
			if (previous) {
				previous->next = node;
				node->prev = current->prev;
			} else {
				_head = node;
				node->prev = nullptr;
			}

			_count--;
		} else {
			SequenceNode *previous = current->prev;
			if (previous) {
				previous->next = nullptr;
				_tail = current->prev;
				_count--;
			} else {
				_tail = nullptr;
				_head = nullptr;
				_count = 0;
			}
		}

		delete current;
	}
}

Body *Body::cloneHeader(Scene *scene, char *cloneName, Body *target) {
	Body *result = target;
	if (!result)
		result = scene->createBody(cloneName);

	result->_flags = _flags | 0x100;
	result->_animationCount = _animationCount;
	result->_animationCapacity = _animationCapacity;
	result->_animationHead = _animationHead;
	result->_animationTail = _animationTail;
	result->_animationTable = _animationTable;
	result->_animationCursor = _animationCursor;
	result->_sequenceCount = _sequenceCount;
	result->_sequenceCapacity = _sequenceCapacity;
	result->_sequenceHead = _sequenceHead;
	result->_sequenceTail = _sequenceTail;
	result->_sequenceTable = _sequenceTable;
	result->_sequenceCursor = _sequenceCursor;
	result->_position = _position;
	result->_rootPreviousPosition = _rootPreviousPosition;
	result->_rootStartPosition = _rootStartPosition;
	result->_rotation = _rotation;

	return result;
}

int Body::cloneParts(Scene *scene, const char *suffix, Body *target) {
	ObjectNode *node = _parts.head;
	if (!node)
		return 1;

	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);
		char partName[256];
		char parentName[256];
		int dummy = 0;
		float first[3] = { 0.0f, 0.0f, 0.0f };
		float second[3] = { 0.0f, 0.0f, 0.0f };

		parentName[0] = 0;

		if (part->_kindTag == kDummyPartTag) {
			Mesh *mesh = static_cast<Mesh *>(part->_object);
			Vec3 delta;

			dummy = kDummyPartTag;
			first[0] = mesh->_pivot._x;
			first[1] = mesh->_pivot._y;
			first[2] = mesh->_pivot._z;
			mesh->_position.sub(&delta, &mesh->_pivot);
			second[0] = delta._x;
			second[1] = delta._y;
			second[2] = delta._z;
		}

		Common::strlcpy(partName, Scene::makeCloneName(_api, part->_name, suffix), sizeof(partName));

		if (part->_parent)
			Common::strlcpy(parentName, Scene::makeCloneName(_api, part->_parent->_name, suffix), sizeof(parentName));

		const char *parentText = parentName;

		if (!part->_parent)
			parentText = "NULL";

		BodyPart *created = target->createPart(scene, dummy, first, second, partName, const_cast<char *>(parentText));
		if (!created) {
			_api->_debugLog.fatalError("Error Cloning body %s hierarchy, object %s from %s ", _name, parentName, part->_name);

			return 0;
		}

		part->copyAnimations(created);
		node = node->_nextLink;
	}

	return 1;
}

} // End of namespace E3d
} // End of namespace ZeroComico
