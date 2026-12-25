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

namespace {

const int kMeshPartTag = kTagMesh;
const int kDummyPartTag = kTagDummyPart;
const int32 kChunkEnd = -4864;
const int32 kRangeMarker = -252702156;

int32 readInt32(const void *data) {
	return (int32)READ_LE_UINT32(static_cast<const uint8 *>(data));
}

float readFloat32(const void *data) {
	uint32 bits = READ_LE_UINT32(static_cast<const uint8 *>(data));
	float value;

	memcpy(&value, &bits, sizeof(value));

	return value;
}

float readKeyFloat(const float *data, int index) {
	return readFloat32(data + index);
}

Animation *findAnimation(Body *body, const char *animationName) {
	Animation *animation = body->animationHead;
	while (animation) {
		if (!scumm_stricmp(animationName, animation->name))
			return animation;

		animation = static_cast<Animation *>(animation->nextLink);
	}

	return nullptr;
}

SequenceNode *appendSequenceNode(LinkedList *list, Animation *animation) {
	SequenceNode *node = new SequenceNode();

	node->animation = animation;

	if (list->head) {
		list->tail->next = node;
		node->prev = list->tail;
		node->next = nullptr;
		list->tail = node;
		list->count++;
	} else {
		list->head = node;
		list->tail = node;
		node->next = nullptr;
		node->prev = nullptr;
		list->count = 1;
	}

	return node;
}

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
	if ((flags & 1) == 0 && keys)
		free(keys);
}

float *ScalarTrack::load(int full, int count, float *data, int rebase, int firstFrame, int lastFrame) {
	float *cursor = data;

	keyCount = count;

	if (count <= 0)
		return nullptr;

	if (!data)
		return nullptr;

	keys = static_cast<float *>(malloc(28 * count));
	if (!keys)
		return nullptr;

	startFrame = firstFrame;

	float *key = keys;

	if (full) {
		for (int i = 0; i < keyCount; i++) {
			if ((double)firstFrame == readKeyFloat(cursor, 0))
				startIndex = i;

			for (int j = 0; j < 5; j++)
				key[j] = readKeyFloat(cursor, j);

			key += 7;
			cursor += 5;
		}
	} else {
		for (int i = 0; i < keyCount; i++) {
			memset(key, 0, 28);

			if ((double)firstFrame == readKeyFloat(cursor, 0))
				startIndex = i;

			key[0] = readKeyFloat(cursor, 0);
			key[4] = readKeyFloat(cursor, 1);
			key += 7;
			cursor += 2;
		}
	}

	valueDelta = keys[7 * keyCount - 3] - keys[4];
	buildTangents();

	return cursor;
}

int ScalarTrack::buildTangents() {
	int result = keyCount;
	float *key = keys;

	if (keyCount > 1) {
		if (result <= 2) {
			setTwoKeyTangentOut(key, key + 7);
			setTwoKeyTangentIn(keys, keys + 7);

			return keyCount;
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
			} while (index < keyCount - 1);
		}

		setFirstTangent(keys, keys + 7, keys + 14);

		float *end = keys + 7 * keyCount;

		setLastTangent(end - 21, end - 14, end - 7);

		return keyCount;
	}

	return result;
}

int ScalarTrack::reset() {
	if (keyCount > 1) {
		keyTime = 0.0f;
		keyDuration = (float)(int)(int64)(keys[7 * startIndex + 7] - keys[7 * startIndex]);
		currentKey = keys + 7 * startIndex;

		return 1;
	}

	if (keyCount) {
		keyTime = 0.0f;
		keyDuration = 0.0f;

		return 1;
	}

	return 0;
}

int ScalarTrack::evaluate(float *out, float step) {
	if (keyCount > 1) {
		float *current = currentKey;
		float *next = current + 7;

		if (keyTime >= (double)keyDuration) {
			float *end = keys + 7 * keyCount;
			if (next >= end) {
				*out = *(end - 3);

				return 0;
			}

			current += 7;
			keyTime = keyTime - keyDuration;
			currentKey = next;
			next += 7;
			if (next >= keys + 7 * keyCount) {
				keyDuration = 1.0f;
				*out = keys[7 * keyCount - 3];

				return 0;
			}

			keyDuration = (float)(int)(int64)(*next - *current);
		}

		float t = 1.0f;

		if (keyDuration == 0.0f)
			warning("ScalarTrack::evaluate(): zero key duration");
		else
			t = keyTime / keyDuration;

		if (t > 1.0f)
			t = 1.0f;

		if (keyDuration == 1.0f)
			t = 0.0f;

		keyTime = step + keyTime;

		float squared = t * t;
		float cubed = squared * t;
		float twiceCubed = cubed + cubed;
		float triple = squared * 3.0f;
		float basisStart = twiceCubed - triple + 1.0f;
		float basisEnd = triple - twiceCubed;
		float value = (cubed - squared) * next[5] + (t + (cubed - (squared + squared))) * current[6] + basisEnd * next[4] + basisStart * current[4];

		*out = value;
		lastValue = value;

		return 1;
	}

	if (keyCount)
		*out = keys[4];

	return 0;
}

void *ScalarTrack::shareFrom(void *destination) {
	memcpy(destination, this, sizeof(ScalarTrack));
	static_cast<ScalarTrack *>(destination)->flags |= 1;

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
	if ((flags & 1) == 0 && keys)
		free(keys);
}

float *Vec3Track::load(int full, int count, float *data, int rebase, int firstFrame, int lastFrame) {
	float *start = data;
	Vec3 offset;

	offset.set(0.0f, 0.0f, 0.0f);

	if (count <= 0)
		return nullptr;

	if (!data)
		return nullptr;

	keyCount = count;
	keys = static_cast<float *>(malloc(52 * count));
	if (!keys)
		return nullptr;

	memset(keys, 0, 52 * keyCount);
	startFrame = firstFrame;
	firstValue.set(readKeyFloat(data, 4), readKeyFloat(data, 5), readKeyFloat(data, 6));

	float *key = keys;

	if (full) {
		if (rebase) {
			float *cursor = data;

			for (int i = 0; i < keyCount; i++) {
				if ((double)firstFrame == readKeyFloat(cursor, 0)) {
					startIndex = i;
					offset.set(readKeyFloat(cursor, 4), readKeyFloat(cursor, 5), readKeyFloat(cursor, 6));
				}

				cursor += 7;
			}
		} else {
			offset.set(0.0f, 0.0f, 0.0f);
		}

		for (int i = 0; i < keyCount; i++) {
			for (int j = 0; j < 7; j++)
				key[j] = readKeyFloat(data, j);

			key[4] -= offset.x;
			key[5] -= offset.y;
			key[6] -= offset.z;

			float frame = (double)firstFrame;
			if (readKeyFloat(data, 0) == frame)
				startIndex = i;

			key += 13;
			data += 7;
		}
	} else {
		if (rebase) {
			float *cursor = data;

			for (int i = 0; i < keyCount; i++) {
				if ((double)firstFrame == readKeyFloat(cursor, 0)) {
					startIndex = i;
					offset.set(readKeyFloat(cursor, 1), readKeyFloat(cursor, 2), readKeyFloat(cursor, 3));
				}

				cursor += 4;
			}
		} else {
			offset.set(0.0f, 0.0f, 0.0f);
		}

		for (int i = 0; i < keyCount; i++) {
			Vec3 value;
			Vec3 rebased;

			memset(key, 0, 52);
			key[0] = readKeyFloat(start, 0);
			value.set(readKeyFloat(start, 1), readKeyFloat(start, 2), readKeyFloat(start, 3));
			value.sub(&rebased, &offset);
			key[4] = rebased.x;
			key[5] = rebased.y;
			key[6] = rebased.z;
			key += 13;
			start += 4;
		}
	}

	Vec3 last;
	Vec3 first;
	Vec3 delta;
	Vec3 unit;

	last.set(keys[13 * keyCount - 9], keys[13 * keyCount - 8], keys[13 * keyCount - 7]);
	first.set(keys[4], keys[5], keys[6]);
	last.sub(&delta, &first);

	float lengthSquared = delta.y * delta.y + delta.z * delta.z + delta.x * delta.x;
	if (lengthSquared == 0.0f)
		length = 0.0f;
	else
		length = (float)sqrt(lengthSquared);

	delta.normalizeTo(&unit);
	direction = unit;
	buildTangents();

	if (full)
		return data;

	return start;
}

int Vec3Track::buildTangents() {
	int result = keyCount;
	float *key = keys;

	if (keyCount > 1) {
		if (result <= 2) {
			setTwoKeyTangentOut(key, key + 13);
			setTwoKeyTangentIn(keys, keys + 13);

			return keyCount;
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
			} while (index < keyCount - 1);
		}

		setFirstTangent(keys, keys + 13, keys + 26);

		float *end = keys + 13 * keyCount;

		setLastTangent(end - 39, end - 26, end - 13);

		return keyCount;
	}

	return result;
}

int Vec3Track::reset() {
	if (keyCount > 1) {
		keyTime = 0.0f;
		keyDuration = (float)(int)(int64)(keys[13 * startIndex + 13] - keys[13 * startIndex]);
		currentKey = keys + 13 * startIndex;

		return 1;
	}

	if (keyCount) {
		keyTime = 0.0f;
		keyDuration = 0.0f;

		return 1;
	}

	return 0;
}

int Vec3Track::advance(int frames) {
	if (keyCount > 1) {
		int target = startFrame + frames;
		int index = 0;

		if (target > 0) {
			if ((double)target > keys[13 * keyCount - 13])
				target = (int64)keys[13 * keyCount - 13];

			index = keyCount - 2;
			if (index >= 0) {
				float *cursor = &keys[13 * index];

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

		keyTime = (double)target - keys[13 * index];
		keyDuration = (float)(int)(int64)(keys[13 * index + 13] - keys[13 * index]);
		currentKey = keys + 13 * index;

		return 1;
	}

	if (keyCount) {
		keyTime = 0.0f;
		keyDuration = 0.0f;

		return 1;
	}

	return 0;
}

int Vec3Track::evaluate(float *out, float step) {
	if (keyCount > 1) {
		float *current = currentKey;
		float *next = current + 13;

		if (keyTime >= (double)keyDuration) {
			float *end = keys + 13 * keyCount;
			bool finished = next >= end;
			if (!finished) {
				current += 13;
				keyTime = keyTime - keyDuration;
				currentKey = next;
				next += 13;
				end = keys + 13 * keyCount;
				finished = next >= end;
			}

			if (finished) {
				float *last = end - 9;

				out[0] = last[0];
				out[1] = last[1];
				out[2] = last[2];
				keyDuration = 0.0f;
				keyTime = 0.0f;

				return 0;
			}

			keyDuration = (float)(int)(int64)(*next - *current);
		}

		float t = 1.0f;

		if (keyDuration == 0.0f)
			warning("Vec3Track::evaluate(): zero key duration");
		else
			t = keyTime / keyDuration;

		if (t > 1.0f)
			t = 1.0f;

		if (keyDuration == 1.0f)
			t = 0.0f;

		keyTime = step + keyTime;

		float squared = t * t;
		float cubed = squared * t;
		float twiceCubed = cubed + cubed;
		float triple = squared * 3.0f;
		float basisStart = twiceCubed - triple + 1.0f;
		float basisEnd = triple - twiceCubed;
		float tangentInWeight = t + (cubed - (squared + squared));
		float tangentOutWeight = cubed - squared;

		out[0] = tangentOutWeight * next[7] + tangentInWeight * current[10] + basisEnd * next[4] + basisStart * current[4];
		out[1] = tangentOutWeight * next[8] + tangentInWeight * current[11] + basisEnd * next[5] + basisStart * current[5];
		out[2] = tangentOutWeight * next[9] + tangentInWeight * current[12] + basisEnd * next[6] + basisStart * current[6];
		currentValue.set(out[0], out[1], out[2]);

		return 1;
	}

	if (keyCount) {
		out[0] = keys[4];
		out[1] = keys[5];
		out[2] = keys[6];
	}

	return 0;
}

void *Vec3Track::shareFrom(void *destination) {
	memcpy(destination, this, sizeof(Vec3Track));
	static_cast<Vec3Track *>(destination)->flags |= 1;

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

	currentAxisAngle.x = current[4];
	currentAxisAngle.y = current[5];
	currentAxisAngle.z = current[6];
	currentAxisAngle.w = current[7];
	currentQuat[0] = current[8];
	currentQuat[1] = current[9];
	currentQuat[2] = current[10];
	currentQuat[3] = current[11];
	previousAxisAngle = currentAxisAngle;
	previousLog.x = 0.0f;
	previousLog.y = 0.0f;
	previousLog.z = 0.0f;
	previousLog.w = 0.0f;
	nextLog = previousLog;
	nextQuat = previousLog;

	if (previous) {
		previousAxisAngle.x = previous[4];
		previousAxisAngle.y = previous[5];
		previousAxisAngle.z = previous[6];
		previousAxisAngle.w = previous[7];
		previousLog.x = previous[8];
		previousLog.y = previous[9];
		previousLog.z = previous[10];
		previousLog.w = previous[11];
	}

	if (next) {
		nextX = next[4];
		nextY = next[5];
		nextZ = next[6];
		nextAngle = next[7];
		nextQuat.x = next[8];
		nextQuat.y = next[9];
		nextQuat.z = next[10];
		nextQuat.w = next[11];
	}

	if (previous) {
		if (fabs(currentAxisAngle.w - previousAxisAngle.w) <= 6.283184307179586) {
			working = previousLog;
			if (working.dot(currentQuat) < 0.0)
				working.conjugateNormalized();

			previousLog.logDifference(&working.x, currentQuat);
		} else {
			previousLog.x = current[4];
			previousLog.y = current[5];
			previousLog.z = current[6];
			previousLog.w = 0.0f;
			previousLog.log();
		}
	}

	if (next) {
		if (fabs(nextAngle - currentAxisAngle.w) <= 6.283184307179586) {
			working = nextQuat;
			if (working.dot(currentQuat) < 0.0)
				working.conjugateNormalized();

			nextLog.logDifference(currentQuat, &working.x);
		} else {
			nextLog.y = nextY;
			nextLog.w = 0.0f;
			nextLog.x = nextX;
			nextLog.z = nextZ;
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

	tangentIn.x = (nextLog.x * coefficientD + previousLog.x * coefficientC) * 0.5f;
	tangentOut.x = (nextLog.x * coefficientB + previousLog.x * coefficientA) * 0.5f;
	tangentIn.y = (nextLog.y * coefficientD + previousLog.y * coefficientC) * 0.5f;
	tangentOut.y = (nextLog.y * coefficientB + previousLog.y * coefficientA) * 0.5f;
	tangentIn.z = (nextLog.z * coefficientD + previousLog.z * coefficientC) * 0.5f;
	tangentOut.z = (nextLog.z * coefficientB + previousLog.z * coefficientA) * 0.5f;
	tangentIn.w = (nextLog.w * coefficientD + previousLog.w * coefficientC) * 0.5f;
	expIn = tangentIn;
	tangentOut.w = (nextLog.w * coefficientB + previousLog.w * coefficientA) * 0.5f;
	expIn.exp();
	expOut = tangentOut;
	expOut.exp();
	reinterpret_cast<Quaternion *>(current + 12)->multiply(currentQuat, &expIn.x);

	return reinterpret_cast<Quaternion *>(current + 16)->multiply(currentQuat, &expOut.x);
}

void QuatTrack::freeKeys() {
	if ((flags & 1) == 0 && keys)
		free(keys);
}

void *QuatTrack::load(int full, int count, void *data, int firstFrame, int lastFrame) {
	const uint8 *source = static_cast<const uint8 *>(data);
	const uint8 *start = source;

	if (count <= 0)
		return nullptr;

	if (!data)
		return nullptr;

	keyCount = count;
	keys = static_cast<float *>(malloc(80 * count));
	startFrame = firstFrame;
	startIndex = 0;

	if (!keys)
		return nullptr;

	float *key = keys;

	if (full) {
		for (int i = 0; i < keyCount; i++) {
			for (int j = 0; j < 8; j++)
				key[j] = readFloat32(source + 4 * j);

			key += 20;
			source += 32;
		}
	} else if (keyCount > 0) {
		for (int i = 0; i < keyCount; i++) {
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

	if (keyCount - 1 > 0) {
		int offset = 0;

		do {
			if ((double)firstFrame == keys[offset])
				startIndex = index;

			index++;

			float duration = keys[offset + 20] - keys[offset];

			offset += 20;
			keys[offset - 20] = duration;
		} while (index < keyCount - 1);
	}

	keys[20 * index] = keys[20 * startIndex];
	buildTangents();
	reinterpret_cast<Quaternion *>(keys + 20 * startIndex + 8)->toMatrix(currentMatrix.m);

	if (full)
		return const_cast<uint8 *>(source);

	return const_cast<uint8 *>(start);
}

void QuatTrack::buildTangents() {
	int count = keyCount;
	float *key = keys;

	if (keyCount >= 1) {
		Quaternion running;
		Quaternion step;
		Matrix3 initial;
		float axis[3];
		int accumulated = 0;

		running.x = 0.0f;
		running.y = 0.0f;
		running.z = 0.0f;
		running.w = 1.0f;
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

				if (remaining == keyCount - 1)
					accumulated = (int64)rawAngle;
				else
					accumulated += (int64)rawAngle;

				*cursor = (float)accumulated;
				running.multiply(&step.x, &running.x);
				cursor[1] = running.x;
				cursor[2] = running.y;
				cursor[3] = running.z;
				cursor[4] = running.w;
				cursor += 20;
				previousRemaining = remaining;
				remaining--;
			} while (previousRemaining > 0);
		}

		if (keyCount != 1) {
			float *keyStart = keys;

			if (keyCount <= 2) {
				computeTangent(nullptr, keyStart, keyStart + 20);
				computeTangent(keys, keys + 20 * keyCount - 20, nullptr);
			} else {
				int index = 1;

				if (keyCount - 1 > 1) {
					float *current = keyStart + 20;

					do {
						computeTangent(keyStart, current, current + 20);
						index++;
						keyStart += 20;
						current += 20;
					} while (index < keyCount - 1);
				}

				computeTangent(nullptr, keys, keys + 20);
				computeTangent(keys + 20 * keyCount - 40, keys + 20 * keyCount - 20, nullptr);
			}
		}
	}
}

int QuatTrack::reset() {
	if (keyCount > 1) {
		keyTime = 0.0f;
		keyDuration = (float)(int64)keys[20 * startIndex];
		currentKey = keys + 20 * startIndex;
		reinterpret_cast<Quaternion *>(currentKey + 8)->toMatrix(startMatrix.m);

		return 1;
	}

	if (keyCount) {
		keyTime = 0.0f;
		keyDuration = 0.0f;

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
	if (keyCount <= 1) {
		if (keyCount)
			reinterpret_cast<Quaternion *>(keys + 8)->toMatrix(out);
		else
			reinterpret_cast<Matrix3 *>(out)->setIdentity();

		return 0;
	}

	float *current = currentKey;
	float *next = current + 20;
	float from[4];
	float to[4];
	Quaternion blendedA;
	Quaternion blendedB;
	Quaternion result;
	double spin;
	float t;

	if (keyTime >= (double)keyDuration) {
		if (next < keys + 20 * keyCount) {
			current += 20;
			keyTime = keyTime - keyDuration;
			currentKey = next;
			next += 20;
			if (next >= keys + 20 * keyCount) {
				keyDuration = 0.0f;
				reinterpret_cast<Quaternion *>(current + 8)->toMatrix(out);
				memcpy(startMatrix.m, out, sizeof(startMatrix.m));

				return 1;
			}

			keyDuration = (float)(int64)current[0];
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
			result.slerp(&blendedA.x, &blendedB.x, 0.0f, 0.0f);
			result.toMatrix(out);
			memcpy(startMatrix.m, out, sizeof(startMatrix.m));

			return 0;
		}
	}

	float ratio = 1.0f;

	if (keyDuration == 0.0f)
		warning("QuatTrack::evaluate(): zero key duration");
	else
		ratio = keyTime / keyDuration;

	t = ratio;

	if (ratio > 1.0f)
		t = 1.0f;

	if (keyDuration == 1.0f)
		t = 0.0f;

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

	blendedA.slerp(from, to, spinFloat, t);
	blendedB.slerp(current + 16, next + 12, spinFloat, t);

	float blendWeight = ((1.0f - t) + (1.0f - t)) * t;

	result.slerp(&blendedA.x, &blendedB.x, 0.0f, blendWeight);
	result.toMatrix(out);
	keyTime = step + keyTime;
	if (keyTime < keyDuration)
		return 1;

	memcpy(startMatrix.m, out, sizeof(startMatrix.m));

	return 1;
}

void *QuatTrack::shareFrom(void *destination) {
	memcpy(destination, this, sizeof(QuatTrack));
	static_cast<QuatTrack *>(destination)->flags |= 1;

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
		scene->api->debugLog.error("LINK_ERROR: '%s' is not a valid property!", targetName);

	Property *source = resolveProperty(scene, properties, sourceName);
	if (!source)
		scene->api->debugLog.error("LINK_ERROR: '%s' is not a valid property!", sourceName);

	if (!target) {
		warning("PropertyLink::create(): property %s not found", targetName);

		return false;
	}

	target->source = source;

	if (*modeText == '[') {
		sscanf(modeText, "[%f|%f]", &target->rangeMin, &target->rangeMax);
	} else {
		target->rangeMin = 0.0f;
		target->rangeMax = 30000.0f;

		if (!scumm_stricmp(modeText, "to"))
			target->mode = 1;
		else if (!scumm_stricmp(modeText, "copy"))
			target->mode = 1;
		else if (!scumm_stricmp(modeText, "assign"))
			target->mode = 1;
		else if (!scumm_stricmp(modeText, "multiplicate"))
			target->mode = 2;
		else if (!scumm_stricmp(modeText, "add"))
			target->mode = 3;
	}

	if (!source)
		return false;

	void *node = scene->links.newNode(const_cast<char *>(target->name), target);

	scene->links.append(node, 0);

	return true;
}

int *Property::toBool(float low, float high) {
	float *floatValue = static_cast<float *>(value);

	if (typeCode > 196612) {
		if (typeCode == 262156) {
			float lengthSquared = floatValue[0] * floatValue[0] + floatValue[1] * floatValue[1] + floatValue[2] * floatValue[2];
			float length;

			if (lengthSquared == 0.0f)
				length = 0.0f;
			else
				length = (float)sqrt(lengthSquared);

			if (length > low && length <= high)
				boolResult = 1;
			else
				boolResult = 0;

			return &boolResult;
		}

		if (typeCode == 327716) {
			boolResult = 1;

			return &boolResult;
		}

		return nullptr;
	}

	if (typeCode == 196612) {
		int32 intValue = *static_cast<int32 *>(value);

		boolResult = intValue > (int64)low && intValue <= (int64)high;

		return &boolResult;
	}

	if (typeCode == 65540)
		return static_cast<int *>(value);

	if (typeCode != 131076)
		return nullptr;

	if (*floatValue > low && *floatValue <= high)
		boolResult = 1;
	else
		boolResult = 0;

	return &boolResult;
}

float *Property::toFloat() {
	float *floatValue = static_cast<float *>(value);

	if (typeCode > 196612) {
		if (typeCode == 262156) {
			float lengthSquared = floatValue[0] * floatValue[0] + floatValue[1] * floatValue[1] + floatValue[2] * floatValue[2];
			if (lengthSquared == 0.0f)
				floatResult = 0.0f;
			else
				floatResult = (float)sqrt(lengthSquared);

			return &floatResult;
		}

		if (typeCode == 327716) {
			floatResult = 1.0f;

			return &floatResult;
		}
	} else if (typeCode == 196612) {
		floatResult = (float)*static_cast<int32 *>(value);

		return &floatResult;
	} else if (typeCode == 65540) {
		if (*static_cast<int32 *>(value))
			floatResult = 1.0f;
		else
			floatResult = 0.0f;

		return &floatResult;
	}

	return floatValue;
}

int *Property::toInt() {
	float *floatValue = static_cast<float *>(value);

	if (typeCode > 196612) {
		if (typeCode == 262156) {
			float lengthSquared = floatValue[0] * floatValue[0] + floatValue[1] * floatValue[1] + floatValue[2] * floatValue[2];
			if (lengthSquared == 0.0f)
				intResult = (int64)0.0f;
			else
				intResult = (int64)(float)sqrt(lengthSquared);

			return &intResult;
		}

		if (typeCode == 327716) {
			intResult = 1;

			return &intResult;
		}
	} else if (typeCode != 196612) {
		if (typeCode == 65540) {
			intResult = *static_cast<int32 *>(value) != 0;

			return &intResult;
		}

		if (typeCode == 131076) {
			intResult = (int64)*floatValue;

			return &intResult;
		}
	}

	return static_cast<int *>(value);
}

Vec3 *Property::toVec3() {
	Vec3 *result = static_cast<Vec3 *>(value);
	float scalar;

	if (typeCode > 196612) {
		if (typeCode == 327716) {
			Vec3 forward;
			Vec3 rotated;

			forward.set(0.0f, 0.0f, -1.0f);
			forward.mulMat3To(&rotated, static_cast<Matrix3 *>(value));
			vec3Result = rotated;

			return &vec3Result;
		}

		return result;
	}

	switch (typeCode) {
	case 196612:
		scalar = (float)*static_cast<int32 *>(value);
		break;
	case 65540:
		if (*static_cast<int32 *>(value))
			scalar = 1.0f;
		else
			scalar = 0.0f;

		break;
	case 131076:
		scalar = *static_cast<float *>(value);
		break;
	default:
		return result;
	}

	vec3Result.x = scalar;
	vec3Result.y = scalar;
	vec3Result.z = scalar;

	return &vec3Result;
}

int *Property::toRotation() {
	float *floatValue = static_cast<float *>(value);

	if (typeCode > 196612) {
		if (typeCode == 262156) {
			float angleZ = (float)(floatValue[2] * 6.283185307179586);
			float angleY = (float)(floatValue[1] * 6.283185307179586);
			float angleX = (float)(*floatValue * 6.283185307179586);

			matrixResult.fromEuler(angleX, angleY, angleZ);

			return reinterpret_cast<int *>(&matrixResult);
		}

		if (typeCode == 327716)
			return static_cast<int *>(value);
	} else if (typeCode == 196612) {
		float scalar = (float)*static_cast<int32 *>(value);

		matrixResult.setIdentity();

		for (int i = 0; i < 9; i++)
			matrixResult.m[i] = scalar * matrixResult.m[i];

		return reinterpret_cast<int *>(&matrixResult);
	} else if (typeCode == 65540) {
		if (*static_cast<int32 *>(value))
			matrixResult.setIdentity();
		else
			matrixResult.setZero();

		return reinterpret_cast<int *>(&matrixResult);
	} else if (typeCode == 131076) {
		float scalar = *floatValue;

		matrixResult.setIdentity();

		for (int i = 0; i < 9; i++)
			matrixResult.m[i] = scalar * matrixResult.m[i];

		return reinterpret_cast<int *>(&matrixResult);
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
	if (!source) {
		warning("PropertyLink::step(): link %s has no source", name);

		return 0;
	}

	int *result = source->convert(typeCode, rangeMin, rangeMax);
	if (!result) {
		warning("PropertyLink::step(): cannot convert the source of %s", name);

		return 0;
	}

	if (mode == 2) {
		if (typeCode > 262156) {
			if (typeCode == 327716) {
				Matrix3 *matrix = static_cast<Matrix3 *>(value);
				float product[9];

				matrix->product(product, reinterpret_cast<float *>(result));
				memcpy(matrix, product, sizeof(Matrix3));
			}
		} else {
			switch (typeCode) {
			case 262156: {
				Vec3 *vector = static_cast<Vec3 *>(value);
				Vec3 crossed;

				vector->cross(&crossed, reinterpret_cast<Vec3 *>(result));
				*vector = crossed;

				break;
			}
			case 131076:
				*static_cast<float *>(value) = *static_cast<float *>(value) * *reinterpret_cast<float *>(result);

				break;
			case 196612:
				*static_cast<int32 *>(value) *= *result;

				break;
			default:
				break;
			}
		}

		return 0;
	}

	if (mode != 3) {
		memcpy(value, result, (uint16)typeCode);

		return 0;
	}

	if (typeCode <= 262156) {
		if (typeCode != 262156) {
			if (typeCode == 131076)
				*static_cast<float *>(value) = *static_cast<float *>(value) + *reinterpret_cast<float *>(result);
			else if (typeCode == 196612)
				*static_cast<int32 *>(value) += *result;

			return 0;
		}

		Vec3 *vector = static_cast<Vec3 *>(value);
		Vec3 sum;

		vector->add(&sum, reinterpret_cast<Vec3 *>(result));
		*vector = sum;
	} else if (typeCode == 327716) {
		Matrix3 *matrix = static_cast<Matrix3 *>(value);
		float sum[9];

		matrix->add(sum, reinterpret_cast<float *>(result));
		memcpy(matrix, sum, sizeof(Matrix3));
	}

	return 0;
}

Property::Property(const char *propertyName, int propertyType, void *propertyValue) {
	unk4 = nullptr;
	next = nullptr;
	prev = nullptr;
	name = propertyName;
	typeCode = propertyType;
	value = propertyValue;
	rangeMin = -32000.0f;
	rangeMax = 32000.0f;
	source = nullptr;
	mode = 0;
	boolResult = 0;
	floatResult = 0.0f;
	intResult = 0;
	vec3Result.set(0.0f, 0.0f, 0.0f);
	matrixResult.setZero();
}

BodyPart::BodyPart() {
	name[0] = 0;
	tag = 0;
	prevLink = nullptr;
	nextLink = nullptr;
	api = nullptr;
	flags = 0;
	kindTag = 0;
	animationCount = 0;
	animationCapacity = 0;
	animationHead = nullptr;
	animationTail = nullptr;
	animationTable = nullptr;
	positionPointer = nullptr;
	matrixPointer = nullptr;
	offset.set(0.0f, 0.0f, 0.0f);
	matrix.setIdentity();
	fractionalTime = 0.0f;
	hookFunction = nullptr;
	hookData = nullptr;
	unk0090 = nullptr;
	lookAtData = nullptr;
	poseCallback = nullptr;
	currentAnimationTable = nullptr;
	object = nullptr;
	objectName = nullptr;
	parent = nullptr;
	body = nullptr;
	owner = nullptr;
}

int BodyPart::buildAnimationIndex() {
	if (animationCount) {
		if (animationCapacity < animationCount || !animationTable) {
			if (animationTable)
				free(animationTable);

			animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * animationCount));
			animationCapacity = animationCount;
		}

		PartAnimation *animation = animationHead;
		PartAnimation **entry = animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->nextLink);
			entry++;
		}
	}

	currentAnimationTable = animationTable;

	return 1;
}

int BodyPart::getAnimationInfo(int index, Animation *animation, float *scale) {
	return 0;
}

int BodyPart::copyLinks(MeshPart *source) {
	return 0;
}

int MeshPart::copyLinks(MeshPart *source) {
	object = source->object;
	matrixPointer = source->matrixPointer;
	positionPointer = source->positionPointer;
	owner = source->owner;
	objectName = source->objectName;

	return 1;
}

void *MeshPart::newAnimation() {
	MeshPartAnimation *animation = new MeshPartAnimation();

	animation->api = api;

	return animation;
}

int MeshPart::buildAnimationIndex() {
	if (animationCount) {
		if (animationCapacity < animationCount || !animationTable) {
			if (animationTable)
				free(animationTable);

			animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * animationCount));
			animationCapacity = animationCount;
		}

		PartAnimation *animation = animationHead;
		PartAnimation **entry = animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->nextLink);
			entry++;
		}
	}

	currentAnimationTable = animationTable;

	return 1;
}

int MeshPart::getAnimationInfo(int index, Animation *animation, float *scale) {
	float defaultScale[3] = { 1.0f, 1.0f, 1.0f };
	float *scaleValues = scale;
	MeshPartAnimation *partAnimation;

	if (!scaleValues)
		scaleValues = defaultScale;

	if (index >= animationCount)
		return 0;

	if (!animationCount) {
		partAnimation = nullptr;
	} else {
		int position = index % animationCount;

		if (animationTable) {
			partAnimation = static_cast<MeshPartAnimation *>(animationTable[position]);
		} else {
			partAnimation = static_cast<MeshPartAnimation *>(animationHead);

			int walked = 0;
			while (partAnimation && position != walked) {
				partAnimation = static_cast<MeshPartAnimation *>(partAnimation->nextLink);
				walked++;
			}
		}
	}

	if (!partAnimation) {
		warning("MeshPart::getAnimationInfo(): animation %d of %s not found", index, name);

		return 0;
	}

	float endPoint[3] = { 0.0f, 0.0f, 0.0f };
	float startPoint[3] = { 0.0f, 0.0f, 0.0f };

	partAnimation->position.reset();
	partAnimation->position.evaluate(startPoint, 1.0f);

	int lastFrame = animation->frameCount - 1;

	startPoint[0] = startPoint[0] * scaleValues[0];
	startPoint[1] = startPoint[1] * scaleValues[1];
	startPoint[2] = startPoint[2] * scaleValues[2];
	partAnimation->position.advance(lastFrame);
	partAnimation->position.evaluate(endPoint, 1.0f);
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

	animation->distance = distance;
	partAnimation->position.reset();
	animation->direction = partAnimation->position.direction;
	animation->startPosition = partAnimation->position.firstValue;
	animation->startPosition.x = scaleValues[0] * animation->startPosition.x;
	animation->startPosition.y = animation->startPosition.y * scaleValues[1];
	animation->startPosition.z = animation->startPosition.z * scaleValues[2];
	animation->startMatrix = partAnimation->rotation.currentMatrix;

	return 1;
}

int MeshPart::cloneInto(Scene *scene, const char *suffix) {
	Mesh *mesh = static_cast<Mesh *>(owner);
	char *cloneName = Scene::makeCloneName(api, mesh->name, suffix);
	ObjectNode *existing = scene->meshes.head;
	while (existing) {
		if (!scumm_stricmp(cloneName, existing->name))
			return 0;

		existing = existing->nextLink;
	}

	Mesh *clone = mesh->clone(scene, cloneName, const_cast<char *>(suffix), nullptr);
	if (!clone) {
		warning("MeshPart::cloneInto(): cannot clone mesh %s", mesh->name);

		return 0;
	}

	if (scene->meshes.head) {
		scene->meshes.tail->nextLink = clone;
		clone->prevLink = scene->meshes.tail;
		clone->nextLink = nullptr;
		scene->meshes.tail = clone;
		scene->meshes.count++;
	} else {
		scene->meshes.head = clone;
		scene->meshes.tail = clone;
		clone->nextLink = nullptr;
		clone->prevLink = nullptr;
		scene->meshes.count = 1;
	}

	return 1;
}

int MeshPart::copyAnimations(BodyPart *destination) {
	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(animationHead);
	while (animation) {
		MeshPartAnimation *copy = static_cast<MeshPartAnimation *>(newAnimation());

		animation->position.shareFrom(&copy->position);
		animation->scale.shareFrom(&copy->scale);
		animation->rotation.shareFrom(&copy->rotation);
		copy->visibilityState = animation->visibilityState;
		copy->visibilityCount = animation->visibilityCount;
		copy->visibilityFrames = animation->visibilityFrames;
		copy->visibilityCursor = animation->visibilityCursor;
		copy->unk0134 = animation->unk0134;
		copy->morphCount = animation->morphCount;
		copy->morphIndex = animation->morphIndex;
		copy->morphTime = animation->morphTime;
		copy->morphPreviousFrame = animation->morphPreviousFrame;
		copy->morphMesh = animation->morphMesh;
		copy->morphs = animation->morphs;
		strncpy(copy->name, animation->name, 32);

		if (destination->animationHead) {
			destination->animationTail->nextLink = copy;
			copy->prevLink = destination->animationTail;
			copy->nextLink = nullptr;
			destination->animationTail = copy;
			destination->animationCount++;
		} else {
			destination->animationHead = copy;
			destination->animationTail = copy;
			copy->nextLink = nullptr;
			copy->prevLink = nullptr;
			destination->animationCount = 1;
		}

		animation = static_cast<MeshPartAnimation *>(animation->nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int MeshPart::resetAnimation(int index, int flag) {
	Mesh *mesh = static_cast<Mesh *>(owner);

	mesh->flags2 |= 0x40;

	if (index >= animationCount)
		return 1;

	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(currentAnimationTable[index]);

	animation->position.reset();
	animation->scale.reset();
	animation->rotation.reset();

	if (animation->visibilityCount) {
		animation->unk0134 = 0;
		animation->visibilityCursor = 0;
		animation->visibilityState = 1;
		mesh->clearFlags(1);
	}

	Morph *morphs = animation->morphs;
	if (morphs) {
		animation->morphIndex = 0;
		animation->morphPreviousFrame = 0.0f;
		animation->morphTime = 0.0f;
		animation->morphMesh = mesh;

		if (!morphs->mesh) {
			Scene *scene = api->currentScene;
			MeshPartAnimation *other = static_cast<MeshPartAnimation *>(animationHead);
			while (other) {
				if (other->morphs) {
					for (int i = 0; i < other->morphCount; i++) {
						other->morphs[i].mesh = scene->findMesh(other->morphs[i].meshName);
						if (!other->morphs[i].mesh)
							api->debugLog.showMessage("Error! Mesh %s not Found in Morphing KeyFrame of %s object", other->morphs[i].meshName, name);
					}
				}

				other = static_cast<MeshPartAnimation *>(other->nextLink);
			}
		}
	}

	fractionalTime = 0.0f;

	return 1;
}

int MeshPart::update(int index, int time, int frameCount, float step) {
	Mesh *mesh = static_cast<Mesh *>(owner);
	int animationIndex = index;
	bool wrapped = false;

	if (index >= animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + fractionalTime;

		fractionalTime = sum;

		if (!(sum < 1.0f)) {
			wrapped = true;
			fractionalTime = sum - 1.0f;
		}
	} else {
		wrapped = true;
	}

	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(currentAnimationTable[animationIndex]);
	Vec3 translation;
	Vec3 rotated;

	translation.set(0.0f, 0.0f, 0.0f);
	animation->position.evaluate(&translation.x, step);
	animation->scale.evaluate(&mesh->scale.x, step);

	if (parent && parent->matrixPointer) {
		Matrix3 rotation;

		animation->rotation.evaluate(rotation.m, step);
		rotation.scaleDiagonal(&mesh->scale.x);
		reinterpret_cast<Matrix3 *>(matrixPointer)->multiply(parent->matrixPointer, rotation.m);
		translation.mulMat3To(&rotated, reinterpret_cast<Matrix3 *>(parent->matrixPointer));
		*reinterpret_cast<Vec3 *>(positionPointer) = rotated;
		reinterpret_cast<Vec3 *>(positionPointer)->addAssign(reinterpret_cast<Vec3 *>(parent->positionPointer));
	} else {
		*reinterpret_cast<Vec3 *>(positionPointer) = translation;
		animation->rotation.evaluate(matrixPointer, step);
		reinterpret_cast<Matrix3 *>(matrixPointer)->scaleDiagonal(&mesh->scale.x);
	}

	if ((flags & 0x10) != 0 && poseCallback)
		poseCallback(this, time, frameCount);

	if ((flags & 8) != 0)
		memcpy(matrixPointer, matrix.m, sizeof(matrix.m));

	if ((flags & 2) != 0)
		reinterpret_cast<Matrix3 *>(matrixPointer)->multiplyInPlace(matrix.m);

	if ((flags & 4) != 0) {
		positionPointer[0] = offset.x;
		positionPointer[1] = offset.y;
		positionPointer[2] = offset.z;
	}

	if ((flags & 1) != 0)
		reinterpret_cast<Vec3 *>(positionPointer)->addAssign(&offset);

	uint32 visibilityCount = animation->visibilityCount;
	if (visibilityCount && (wrapped || !time) && time != frameCount) {
		uint32 cursor = animation->visibilityCursor;
		if (cursor != visibilityCount && time == animation->visibilityFrames[cursor] && cursor < visibilityCount) {
			animation->visibilityState ^= 1;
			animation->visibilityCursor = cursor + 1;
		}

		if (animation->visibilityState)
			mesh->clearFlags(1);
		else
			mesh->setFlags(1);
	}

	Morph *morphs = animation->morphs;
	if (morphs) {
		int morphIndex = animation->morphIndex;
		if (morphIndex >= 0) {
			Morph *morph = &morphs[morphIndex];
			if (animation->morphTime >= morph->frame) {
				animation->morphMesh = morph->mesh;

				uint32 next = morphIndex + 1;
				if (next <(uint32)animation->morphCount) {
					animation->morphPreviousFrame = morphs[next - 1].frame;
					animation->morphIndex = next;
				} else {
					animation->morphIndex = -1;
				}
			}
		}

		if (animation->morphIndex < 0) {
			warning("MeshPart::update(): morph index out of range in %s", name);
		} else {
			float span = morphs[animation->morphIndex].frame - animation->morphPreviousFrame;
			if (span == 0.0f)
				warning("MeshPart::update(): zero morph span in %s", name);
			else
				mesh->setBlend(animation->morphMesh, morphs[animation->morphIndex].mesh, (animation->morphTime - animation->morphPreviousFrame) / span);
		}

		animation->morphTime = step + animation->morphTime;
	}

	return 1;
}

char *MeshPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(animationObject);
	Mesh *mesh = static_cast<Mesh *>(owner);
	int effectiveRebase = rebase;
	const uint8 *cursor = static_cast<const uint8 *>(data);

	if (parent)
		effectiveRebase = 0;

	animation->visibilityCount = 0;
	animation->visibilityFrames = nullptr;
	animation->morphCount = 0;
	animation->morphs = nullptr;

	int32 morphTag = readInt32(cursor);

	cursor += 4;

	if (morphTag == 120576) {
		int32 count = readInt32(cursor);

		animation->morphCount = count;
		cursor += 4;
		animation->morphs = static_cast<Morph *>(malloc(count * sizeof(Morph)));

		for (int i = 0; i < animation->morphCount; i++) {
			Morph *morph = &animation->morphs[i];

			morph->frame = readFloat32(cursor);

			float frame = morph->frame;

			memcpy(morph->meshName + 36, cursor + 4, 4);
			memcpy(morph->meshName + 32, cursor + 8, 4);
			Common::strlcpy(morph->meshName, reinterpret_cast<const char *>(cursor + 12), 32);
			cursor += 44;
			morph->mesh = nullptr;
			api->debugLog.error("%s/morph[%d] f: %f mesh: %s", mesh->name, i, frame, morph->meshName);
		}

		cursor = static_cast<const uint8 *>(data) + 4 + 4 + 44 * animation->morphCount;
	} else {
		cursor = static_cast<const uint8 *>(data);
	}

	float *track = const_cast<float *>(reinterpret_cast<const float *>(cursor));
	int32 full = readInt32(track);
	int32 count = readInt32(track + 1);

	track = animation->position.load(full, count, track + 2, effectiveRebase, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	full = readInt32(track);
	count = readInt32(track + 1);
	track = animation->scale.load(full, count, track + 2, 0, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	full = readInt32(track);
	count = readInt32(track + 1);

	uint8 *rest = static_cast<uint8 *>(animation->rotation.load(full, count, track + 2, firstFrame, lastFrame));
	if (!rest)
		return nullptr;

	int32 hasList = readInt32(rest);
	char *result = reinterpret_cast<char *>(rest + 4);

	if (hasList) {
		int32 listCount = readInt32(result);
		uint8 *listData = reinterpret_cast<uint8 *>(result) + 4;

		animation->visibilityCount = listCount;
		animation->visibilityFrames = static_cast<int *>(malloc(4 * listCount));

		for (int i = 0; i < listCount; i++)
			animation->visibilityFrames[i] = readInt32(listData + 4 * i);

		result = reinterpret_cast<char *>(listData + 4 * listCount);
		mesh->clearFlags(1);
		animation->visibilityState = 1;
	}

	return result;
}

void MeshPart::destroyAnimations() {
	MeshPartAnimation *animation = static_cast<MeshPartAnimation *>(animationHead);
	while (animation) {
		MeshPartAnimation *next = static_cast<MeshPartAnimation *>(animation->nextLink);

		animation->position.freeKeys();
		animation->scale.freeKeys();
		animation->rotation.freeKeys();

		if (animation->visibilityFrames) {
			free(animation->visibilityFrames);
			animation->visibilityFrames = nullptr;
		}

		if (animation->morphs) {
			free(animation->morphs);
			animation->morphs = nullptr;
		}

		delete animation;
		animation = next;
	}

	if (animationTable) {
		free(animationTable);
		animationTable = nullptr;
	}

	animationHead = nullptr;
	animationTail = nullptr;
	animationCount = 0;
	animationCapacity = 0;

	if (kindTag == kDummyPartTag && owner)
		delete static_cast<Mesh *>(owner);

	owner = nullptr;
}

MeshPart *MeshPart::createDummy(E3dApi *api, const char *name, float *pivotValue, float *positionOffset) {
	MeshPart *part = new MeshPart();

	part->api = api;
	part->kindTag = kDummyPartTag;

	Mesh *mesh = new Mesh();

	mesh->api = api;
	part->owner = mesh;
	part->tag = kDummyPartTag;
	Common::strlcpy(mesh->name, name, sizeof(mesh->name));
	part->matrixPointer = mesh->rotation.m;
	part->positionPointer = &mesh->position.x;
	mesh->pivot.set(pivotValue[0], pivotValue[1], pivotValue[2]);

	Vec3 offsetVector;
	Vec3 sum;

	offsetVector.set(positionOffset[0], positionOffset[1], positionOffset[2]);
	mesh->pivot.add(&sum, &offsetVector);
	mesh->position = sum;
	mesh->rotation.setIdentity();
	part->object = mesh;
	part->objectName = mesh->name;

	return part;
}

void *TargetPart::newAnimation() {
	TargetPartAnimation *animation = new TargetPartAnimation();

	animation->api = api;

	return animation;
}

int TargetPart::buildAnimationIndex() {
	if (animationCount) {
		if (animationCapacity < animationCount || !animationTable) {
			if (animationTable)
				free(animationTable);

			animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * animationCount));
			animationCapacity = animationCount;
		}

		PartAnimation *animation = animationHead;
		PartAnimation **entry = animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->nextLink);
			entry++;
		}
	}

	currentAnimationTable = animationTable;

	return 1;
}

int TargetPart::copyAnimations(BodyPart *destination) {
	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(animationHead);
	while (animation) {
		TargetPartAnimation *copy = static_cast<TargetPartAnimation *>(newAnimation());

		animation->position.shareFrom(&copy->position);
		strncpy(copy->name, animation->name, 32);

		if (destination->animationHead) {
			destination->animationTail->nextLink = copy;
			copy->prevLink = destination->animationTail;
			copy->nextLink = nullptr;
			destination->animationTail = copy;
			destination->animationCount++;
		} else {
			destination->animationHead = copy;
			destination->animationTail = copy;
			copy->nextLink = nullptr;
			copy->prevLink = nullptr;
			destination->animationCount = 1;
		}

		animation = static_cast<TargetPartAnimation *>(animation->nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int TargetPart::cloneInto(Scene *scene, const char *suffix) {
	return 0;
}

int TargetPart::resetAnimation(int index, int flag) {
	if (index < animationCount) {
		static_cast<TargetPartAnimation *>(currentAnimationTable[index])->position.reset();
		fractionalTime = 0.0f;
	}

	return 1;
}

int TargetPart::update(int index, int time, int frameCount, float step) {
	int animationIndex = index;

	if (index >= animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + fractionalTime;

		fractionalTime = sum;

		if (!(sum < 1.0f))
			fractionalTime = sum - 1.0f;
	}

	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(currentAnimationTable[animationIndex]);

	if (parent) {
		Vec3 translation;
		Vec3 transformed;

		translation.set(0.0f, 0.0f, 0.0f);
		animation->position.evaluate(&translation.x, step);

		if (parent->matrixPointer) {
			translation.mulMat3To(&transformed, reinterpret_cast<Matrix3 *>(parent->matrixPointer));
			*reinterpret_cast<Vec3 *>(positionPointer) = transformed;
			reinterpret_cast<Vec3 *>(positionPointer)->addAssign(reinterpret_cast<Vec3 *>(parent->positionPointer));
		} else {
			translation.add(&transformed, reinterpret_cast<Vec3 *>(parent->positionPointer));
			*reinterpret_cast<Vec3 *>(positionPointer) = transformed;
		}

		return 1;
	}

	animation->position.evaluate(positionPointer, step);

	return 1;
}

char *TargetPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(animationObject);
	float *track = static_cast<float *>(data);
	int effectiveRebase = rebase;

	if (parent)
		effectiveRebase = 0;

	return reinterpret_cast<char *>(animation->position.load(readInt32(track), readInt32(track + 1), track + 2, effectiveRebase, firstFrame, lastFrame));
}

void TargetPart::destroyAnimations() {
	TargetPartAnimation *animation = static_cast<TargetPartAnimation *>(animationHead);
	while (animation) {
		TargetPartAnimation *next = static_cast<TargetPartAnimation *>(animation->nextLink);

		animation->position.freeKeys();
		delete animation;
		animation = next;
	}

	if (animationTable) {
		free(animationTable);
		animationTable = nullptr;
	}

	animationHead = nullptr;
	animationTail = nullptr;
	animationCount = 0;
	animationCapacity = 0;
}

void *CameraPart::newAnimation() {
	CameraPartAnimation *animation = new CameraPartAnimation();

	animation->api = api;

	return animation;
}

int CameraPart::buildAnimationIndex() {
	if (animationCount) {
		if (animationCapacity < animationCount || !animationTable) {
			if (animationTable)
				free(animationTable);

			animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * animationCount));
			animationCapacity = animationCount;
		}

		PartAnimation *animation = animationHead;
		PartAnimation **entry = animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->nextLink);
			entry++;
		}
	}

	currentAnimationTable = animationTable;

	return 1;
}

int CameraPart::copyAnimations(BodyPart *destination) {
	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(animationHead);
	while (animation) {
		CameraPartAnimation *copy = static_cast<CameraPartAnimation *>(newAnimation());

		animation->position.shareFrom(&copy->position);
		animation->fov.shareFrom(&copy->fov);
		animation->roll.shareFrom(&copy->roll);
		strncpy(copy->name, animation->name, 32);

		if (destination->animationHead) {
			destination->animationTail->nextLink = copy;
			copy->prevLink = destination->animationTail;
			copy->nextLink = nullptr;
			destination->animationTail = copy;
			destination->animationCount++;
		} else {
			destination->animationHead = copy;
			destination->animationTail = copy;
			copy->nextLink = nullptr;
			copy->prevLink = nullptr;
			destination->animationCount = 1;
		}

		animation = static_cast<CameraPartAnimation *>(animation->nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int CameraPart::cloneInto(Scene *scene, const char *suffix) {
	Camera *camera = static_cast<Camera *>(owner);
	char *cloneName = Scene::makeCloneName(api, camera->name, suffix);
	ObjectNode *existing = scene->cameras.head;
	while (existing) {
		if (!scumm_stricmp(cloneName, existing->name))
			return 0;

		existing = existing->nextLink;
	}

	Camera *clone = camera->clone(scene, cloneName, nullptr);
	if (!clone) {
		warning("CameraPart::cloneInto(): cannot clone camera %s", camera->name);

		return 0;
	}

	if (scene->cameras.head) {
		scene->cameras.tail->nextLink = clone;
		clone->prevLink = scene->cameras.tail;
		clone->nextLink = nullptr;
		scene->cameras.tail = clone;
		scene->cameras.count++;
	} else {
		scene->cameras.head = clone;
		scene->cameras.tail = clone;
		clone->nextLink = nullptr;
		clone->prevLink = nullptr;
		scene->cameras.count = 1;
	}

	return 1;
}

int CameraPart::resetAnimation(int index, int flag) {
	if (index < animationCount) {
		CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(currentAnimationTable[index]);
		if (animation) {
			animation->position.reset();
			animation->fov.reset();
			animation->roll.reset();
			fractionalTime = 0.0f;
		}
	}

	return 1;
}

int CameraPart::update(int index, int time, int frameCount, float step) {
	Camera *camera = static_cast<Camera *>(owner);
	int animationIndex = index;

	if (index >= animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + fractionalTime;

		fractionalTime = sum;

		if (!(sum < 1.0f))
			fractionalTime = sum - 1.0f;
	}

	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(currentAnimationTable[animationIndex]);

	if (parent) {
		Vec3 translation;
		Vec3 transformed;

		translation.set(0.0f, 0.0f, 0.0f);
		animation->position.evaluate(&translation.x, step);

		if (parent->matrixPointer) {
			translation.mulMat3To(&transformed, reinterpret_cast<Matrix3 *>(parent->matrixPointer));
			*reinterpret_cast<Vec3 *>(positionPointer) = transformed;
			reinterpret_cast<Vec3 *>(positionPointer)->addAssign(reinterpret_cast<Vec3 *>(parent->positionPointer));
		} else {
			translation.add(&transformed, reinterpret_cast<Vec3 *>(parent->positionPointer));
			*reinterpret_cast<Vec3 *>(positionPointer) = transformed;
		}
	} else {
		animation->position.evaluate(positionPointer, step);
	}

	animation->fov.evaluate(&camera->fov, step);
	animation->roll.evaluate(&camera->roll, step);

	return 1;
}

char *CameraPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(animationObject);
	float *track = static_cast<float *>(data);
	int effectiveRebase = rebase;

	if (parent)
		effectiveRebase = 0;

	track = animation->position.load(readInt32(track), readInt32(track + 1), track + 2, effectiveRebase, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	track = animation->fov.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	return reinterpret_cast<char *>(animation->roll.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame));
}

void CameraPart::destroyAnimations() {
	CameraPartAnimation *animation = static_cast<CameraPartAnimation *>(animationHead);
	while (animation) {
		CameraPartAnimation *next = static_cast<CameraPartAnimation *>(animation->nextLink);

		animation->position.freeKeys();
		animation->fov.freeKeys();
		animation->roll.freeKeys();
		delete animation;
		animation = next;
	}

	if (animationTable) {
		free(animationTable);
		animationTable = nullptr;
	}

	animationHead = nullptr;
	animationTail = nullptr;
	animationCount = 0;
	animationCapacity = 0;
}

void *LightPart::newAnimation() {
	LightPartAnimation *animation = new LightPartAnimation();

	animation->api = api;

	return animation;
}

int LightPart::buildAnimationIndex() {
	if (animationCount) {
		if (animationCapacity < animationCount || !animationTable) {
			if (animationTable)
				free(animationTable);

			animationTable = static_cast<PartAnimation **>(malloc(sizeof(PartAnimation *) * animationCount));
			animationCapacity = animationCount;
		}

		PartAnimation *animation = animationHead;
		PartAnimation **entry = animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<PartAnimation *>(animation->nextLink);
			entry++;
		}
	}

	currentAnimationTable = animationTable;

	return 1;
}

int LightPart::copyAnimations(BodyPart *destination) {
	LightPartAnimation *animation = static_cast<LightPartAnimation *>(animationHead);
	while (animation) {
		LightPartAnimation *copy = static_cast<LightPartAnimation *>(newAnimation());

		animation->position.shareFrom(&copy->position);
		animation->color.shareFrom(&copy->color);
		animation->roll.shareFrom(&copy->roll);
		animation->falloff.shareFrom(&copy->falloff);
		animation->hotspot.shareFrom(&copy->hotspot);
		strncpy(copy->name, animation->name, 32);

		if (destination->animationHead) {
			destination->animationTail->nextLink = copy;
			copy->prevLink = destination->animationTail;
			copy->nextLink = nullptr;
			destination->animationTail = copy;
			destination->animationCount++;
		} else {
			destination->animationHead = copy;
			destination->animationTail = copy;
			copy->nextLink = nullptr;
			copy->prevLink = nullptr;
			destination->animationCount = 1;
		}

		animation = static_cast<LightPartAnimation *>(animation->nextLink);
	}

	destination->buildAnimationIndex();

	return 1;
}

int LightPart::cloneInto(Scene *scene, const char *suffix) {
	Light *light = static_cast<Light *>(owner);
	char *cloneName = Scene::makeCloneName(api, light->name, suffix);
	ObjectNode *existing = scene->lights.head;
	while (existing) {
		if (!scumm_stricmp(cloneName, existing->name))
			return 0;

		existing = existing->nextLink;
	}

	Light *clone = light->clone(scene, cloneName, nullptr);
	if (!clone) {
		warning("LightPart::cloneInto(): cannot clone light %s", light->name);

		return 0;
	}

	if (scene->lights.head) {
		scene->lights.tail->nextLink = clone;
		clone->prevLink = scene->lights.tail;
		clone->nextLink = nullptr;
		scene->lights.tail = clone;
		scene->lights.count++;
	} else {
		scene->lights.head = clone;
		scene->lights.tail = clone;
		clone->nextLink = nullptr;
		clone->prevLink = nullptr;
		scene->lights.count = 1;
	}

	return 1;
}

int LightPart::resetAnimation(int index, int flag) {
	if (index >= animationCount)
		return 1;

	LightPartAnimation *animation = static_cast<LightPartAnimation *>(currentAnimationTable[index]);

	animation->position.reset();
	animation->color.reset();

	if ((static_cast<Light *>(owner)->flags & 1) != 0) {
		animation->roll.reset();
		animation->falloff.reset();
		animation->hotspot.reset();
	}

	fractionalTime = 0.0f;

	return 1;
}

int LightPart::update(int index, int time, int frameCount, float step) {
	Light *light = static_cast<Light *>(owner);
	int animationIndex = index;

	if (index >= animationCount)
		animationIndex = 0;

	if (step < 1.0f) {
		float sum = step + fractionalTime;

		fractionalTime = sum;

		if (!(sum < 1.0f))
			fractionalTime = sum - 1.0f;
	}

	LightPartAnimation *animation = static_cast<LightPartAnimation *>(currentAnimationTable[animationIndex]);

	if (parent) {
		Vec3 translation;
		Vec3 transformed;

		translation.set(0.0f, 0.0f, 0.0f);
		animation->position.evaluate(&translation.x, step);

		if (parent->matrixPointer) {
			translation.mulMat3To(&transformed, reinterpret_cast<Matrix3 *>(parent->matrixPointer));
			*reinterpret_cast<Vec3 *>(positionPointer) = transformed;
			reinterpret_cast<Vec3 *>(positionPointer)->addAssign(reinterpret_cast<Vec3 *>(parent->positionPointer));
		} else {
			translation.add(&transformed, reinterpret_cast<Vec3 *>(parent->positionPointer));
			*reinterpret_cast<Vec3 *>(positionPointer) = transformed;
		}
	} else {
		animation->position.evaluate(positionPointer, step);
	}

	animation->color.evaluate(&light->color.r, step);

	float *color = &light->color.r;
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
	light->flags &= ~0x20u;

	if (light->color.b + light->color.g + light->color.r == 0.0)
		light->flags |= 0x20;

	if ((light->flags & 1) != 0) {
		animation->roll.evaluate(&light->view.roll, step);
		animation->hotspot.evaluate(&light->hotspot, step);
		animation->falloff.evaluate(&light->falloff, step);
	}

	return 1;
}

char *LightPart::load(void *animationObject, int frameCount, void *data, int rebase, int firstFrame, int lastFrame) {
	LightPartAnimation *animation = static_cast<LightPartAnimation *>(animationObject);
	float *track = static_cast<float *>(data);
	int effectiveRebase = rebase;

	if (parent)
		effectiveRebase = 0;

	track = animation->position.load(readInt32(track), readInt32(track + 1), track + 2, effectiveRebase, firstFrame, lastFrame);
	if (!track)
		return nullptr;

	track = animation->color.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);

	if (static_cast<Light *>(owner)->flags & 1) {
		if (!track)
			return nullptr;

		track = animation->roll.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);
		if (!track)
			return nullptr;

		int32 marker = readInt32(track);

		track++;

		if (marker == kRangeMarker) {
			track = animation->hotspot.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame);
			if (!track)
				return nullptr;

			return reinterpret_cast<char *>(animation->falloff.load(readInt32(track), readInt32(track + 1), track + 2, 0, firstFrame, lastFrame));
		}

		return reinterpret_cast<char *>(track - 1);
	}

	return reinterpret_cast<char *>(track);
}

void LightPart::destroyAnimations() {
	LightPartAnimation *animation = static_cast<LightPartAnimation *>(animationHead);
	while (animation) {
		LightPartAnimation *next = static_cast<LightPartAnimation *>(animation->nextLink);

		animation->position.freeKeys();
		animation->color.freeKeys();
		animation->roll.freeKeys();
		animation->falloff.freeKeys();
		animation->hotspot.freeKeys();
		delete animation;
		animation = next;
	}

	if (animationTable) {
		free(animationTable);
		animationTable = nullptr;
	}

	animationHead = nullptr;
	animationTail = nullptr;
	animationCount = 0;
	animationCapacity = 0;
}

Property *Body::findProperty(const char *propertyName) {
	if (!properties.count)
		initProperties();

	return static_cast<Property *>(properties.find(propertyName, 2));
}

void *Body::initProperties() {
	properties.append(new Property("position", 262156, &position.x), 0);
	properties.append(new Property("posX", 131076, &position.x), 0);
	properties.append(new Property("posY", 131076, &position.y), 0);
	properties.append(new Property("posZ", 131076, &position.z), 0);

	return properties.append(new Property("rotation", 327716, rotation.m), 0);
}

int Body::rebuildTables(Body *body) {
	body->buildTables();

	return 1;
}

BodyPart *Body::createPart(Scene *scene, int dummy, float *firstTriple, float *secondTriple, char *partName, char *parentName) {
	BodyPart *parentPart = nullptr;

	if (scumm_stricmp(parentName, "NULL")) {
		ObjectNode *candidate = parts.head;
		while (candidate) {
			if (!scumm_stricmp(parentName, candidate->name))
				break;

			candidate = candidate->nextLink;
		}

		if (!candidate) {
			api->debugLog.error("Can't Find Object %s as a Father for %s", parentName, partName);

			return nullptr;
		}

		parentPart = static_cast<BodyPart *>(candidate);
	}

	char objectName[32];
	char extension[32];
	BodyPart *part;

	api->paths.splitExtension(partName, objectName, extension);

	if (dummy)
		part = MeshPart::createDummy(api, objectName, firstTriple, secondTriple);
	else
		part = scene->bindObject(this, objectName, extension);

	if (!part) {
		warning("Body::createPart(): part %s of body %s not created", partName, name);

		return nullptr;
	}

	part->body = this;
	part->parent = parentPart;

	if (!parentPart)
		part->flags |= 0x20;

	if (!parts.head && dummy)
		flags |= 0x80;

	if (partName)
		strncpy(part->name, partName, 32);

	if (parts.head) {
		parts.tail->nextLink = part;
		part->prevLink = parts.tail;
		part->nextLink = nullptr;
		parts.tail = part;
		parts.count++;
	} else {
		parts.head = part;
		parts.tail = part;
		part->nextLink = nullptr;
		part->prevLink = nullptr;
		parts.count = 1;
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

	result->api = api;
	memcpy(result->name, animationName, 32);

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

	animation->endFrame = endFrame;
	animation->startFrame = startFrame;
	animation->frameCount = endFrame - startFrame + 1;
	animation->index = animationCount;

	if (animationHead) {
		animationTail->nextLink = animation;
		animation->nextLink = nullptr;
		animation->prevLink = animationTail;
		animationTail = animation;
		animationCount++;
	} else {
		animationHead = animation;
		animationTail = animation;
		animation->nextLink = nullptr;
		animation->prevLink = nullptr;
		animationCount = 1;
	}

	int32 separator = readInt32(cursor);
	char *trackName = cursor + 4;

	if (separator != kChunkEnd) {
		do {
			char *objectName = trackName;
			char *trackData = trackName + 32;
			ObjectNode *candidate = parts.head;
			while (candidate) {
				if (!scumm_stricmp(objectName, candidate->name))
					break;

				candidate = candidate->nextLink;
			}

			if (!candidate) {
				api->debugLog.error("e3d:Cant find %s in body %s", objectName, name);

				return nullptr;
			}

			BodyPart *part = static_cast<BodyPart *>(candidate);
			PartAnimation *partAnimation = static_cast<PartAnimation *>(part->newAnimation());

			if (data)
				strncpy(partAnimation->name, data, 32);

			if (part->animationHead) {
				part->animationTail->nextLink = partAnimation;
				partAnimation->prevLink = part->animationTail;
				partAnimation->nextLink = nullptr;
				part->animationTail = partAnimation;
				part->animationCount++;
			} else {
				part->animationHead = partAnimation;
				part->animationTail = partAnimation;
				partAnimation->nextLink = nullptr;
				partAnimation->prevLink = nullptr;
				part->animationCount = 1;
			}

			char *next = part->load(partAnimation, animation->frameCount, trackData, flags & 8, startFrame, rangeEnd);
			if (!next)
				return nullptr;

			trackName = next + 4;
			separator = readInt32(next);
		} while (separator != kChunkEnd);
	}

	BodyPart *firstPart = static_cast<BodyPart *>(parts.head);
	if (!firstPart) {
		warning("Body::readAnimation(): body %s has no parts", name);

		return trackName;
	}

	firstPart->getAnimationInfo(animationCount - 1, animation, nullptr);

	return trackName;
}

int Body::computeAnimationInfo(float *scaleValues) {
	BodyPart *firstPart = static_cast<BodyPart *>(parts.head);
	Animation *animation = animationHead;
	int result = 0;

	if (!firstPart)
		return result;

	for (int i = 0; animation; i++) {
		result = firstPart->getAnimationInfo(i, animation, scaleValues);
		animation = static_cast<Animation *>(animation->nextLink);
	}

	return result;
}

int Body::buildTables() {
	if (animationCount) {
		if (animationCapacity < animationCount || !animationTable) {
			if (animationTable)
				free(animationTable);

			animationTable = static_cast<Animation **>(malloc(sizeof(Animation *) * animationCount));
			animationCapacity = animationCount;
		}

		Animation *animation = animationHead;
		Animation **entry = animationTable;

		while (animation) {
			*entry = animation;
			animation = static_cast<Animation *>(animation->nextLink);
			entry++;
		}
	}

	animationCursor = animationTable;

	if (sequenceCount) {
		if (sequenceCapacity < sequenceCount || !sequenceTable) {
			if (sequenceTable)
				free(sequenceTable);

			sequenceTable = static_cast<Sequence **>(malloc(sizeof(Sequence *) * sequenceCount));
			sequenceCapacity = sequenceCount;
		}

		Sequence *sequence = sequenceHead;
		Sequence **entry = sequenceTable;

		while (sequence) {
			*entry = sequence;
			sequence = static_cast<Sequence *>(sequence->nextLink);
			entry++;
		}

		sequenceCursor = sequenceTable;

		if (!sequenceTable)
			return api->debugLog.error("e3dBody->BuildTables(): Error Building SequenceTable");
	}

	ObjectNode *node = parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);
		if (!part->buildAnimationIndex())
			return 0;

		node = node->nextLink;
	}

	playByIndex(0, -1.0f);

	return 1;
}

int Body::playByName(char *animationName, float blend) {
	if (!animationCount)
		return 0;

	Animation *animation = animationHead;
	int index = 0;

	while (animation) {
		if (!scumm_stricmp(animationName, animation->name))
			break;

		animation = static_cast<Animation *>(animation->nextLink);
		index++;
	}

	if (!animation)
		index = -1;

	return playByIndex(index, blend);
}

int Body::playByIndex(int index, float blend) {
	int slot = index;
	Animation *animation = nullptr;

	if (index < 0 || index >= animationCount)
		slot = 0;

	if (animationCount) {
		if (animationCursor)
			return startAnimation(animationCursor[slot], blend, 0);

		slot %= animationCount;

		if (animationTable)
			return startAnimation(animationTable[slot], blend, 0);

		animation = animationHead;

		int walked = 0;
		while (animation && slot != walked) {
			animation = static_cast<Animation *>(animation->nextLink);
			walked++;
		}
	}

	return startAnimation(animation, blend, 0);
}

int Body::startAnimation(Animation *animation, float blend, int keepSequence) {
	if (!keepSequence) {
		flags &= 0xFFFFFDDF;
		currentSequence = nullptr;
		sequenceState = 0;
	}

	time = 0.0f;
	unk0274 = 0;
	lastProcessedTime = 0.0f;
	currentAnimation = animation;
	currentAnimationIndex = 0;

	if (animation)
		currentAnimationIndex = animation->index;

	flags &= 0xFFFFFFF9;

	ObjectNode *node = parts.head;
	while (node) {
		if (!static_cast<BodyPart *>(node)->resetAnimation(currentAnimationIndex, -1))
			return 0;

		node = node->nextLink;
	}

	int frameCount = 0;

	if (animation)
		frameCount = animation->frameCount;

	bool first = true;

	node = parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);

		if (animation) {
			part->update(currentAnimationIndex, 0, frameCount, blend);

			if (first) {
				if (part->matrixPointer)
					reinterpret_cast<Matrix3 *>(part->matrixPointer)->scaleDiagonal(&scale.x);

				if (part->positionPointer) {
					part->positionPointer[0] = scale.x * part->positionPointer[0];
					part->positionPointer[1] = scale.y * part->positionPointer[1];
					part->positionPointer[2] = scale.z * part->positionPointer[2];
				}

				first = false;
			}
		}

		if ((part->flags & 0x20) != 0) {
			if (part->positionPointer)
				rootPreviousPosition.set(part->positionPointer[0], part->positionPointer[1], part->positionPointer[2]);

			applyRootTransform(part);
		}

		node = node->nextLink;
	}

	rootStartPosition = rootPreviousPosition;

	if (startCallback)
		startCallback(this, 0, frameCount);

	return 1;
}

int Body::applyRootTransform(BodyPart *part) {
	if (!part->parent || (part->flags & 0x20) != 0) {
		if (part->matrixPointer) {
			float product[9];

			rotation.product(product, part->matrixPointer);
			memcpy(part->matrixPointer, product, sizeof(product));
		}

		if (part->positionPointer) {
			Vec3 *partPosition = reinterpret_cast<Vec3 *>(part->positionPointer);
			Vec3 delta;
			Vec3 moved;
			Vec3 sum;

			if ((flags & 0x10) != 0) {
				if ((flags & 8) != 0 && !animationCount)
					partPosition->set(0.0f, 0.0f, 0.0f);

				partPosition->sub(&moved, &rootPreviousPosition);
				delta = moved;
				rootPreviousPosition = *partPosition;
				delta.mulMat3(&rotation);
				position.addAssign(&delta);
				position.add(&sum, &rootStartPosition);
				*partPosition = sum;
			} else {
				position.add(&sum, partPosition);
				*partPosition = sum;
			}
		}
	}

	return 0;
}

int Body::queueSequenceByName(char *sequenceName, float *blend) {
	Sequence *sequence = sequenceHead;
	int index = 0;

	while (sequence) {
		if (!scumm_stricmp(sequenceName, sequence->name))
			break;

		sequence = static_cast<Sequence *>(sequence->nextLink);
		index++;
	}

	if (!sequence)
		index = -1;

	return queueSequence(index, blend);
}

SequenceNode *Sequence::pickEndAnimation(Sequence *sequence, float time, float *blend) {
	SequenceNode *node = sequence->endList.tail;
	if (node) {
		while (node->animation->distance > time) {
			node = node->prev;
			if (!node) {
				node = sequence->endList.head;

				break;
			}
		}
	} else {
		node = sequence->endList.head;
	}

	if (!node) {
		warning("Sequence::pickEndAnimation(): sequence %s has no end animations", sequence->name);

		return nullptr;
	}

	*blend = time - node->animation->distance;

	return node;
}

int Body::runPathSequence(int index, float *points, int count) {
	if (count <= 0)
		return 0;

	if (index < 0) {
		api->debugLog.showMessage("ERROR! RunPathSequence on %s anim -1", name);

		return 0;
	}

	Sequence *previous = currentSequence;
	Sequence *sequence = nullptr;

	if (sequenceCursor) {
		sequence = sequenceCursor[index];
	} else if (sequenceCount) {
		int slot = index % sequenceCount;

		if (sequenceTable) {
			sequence = sequenceTable[slot];
		} else {
			sequence = sequenceHead;

			int walked = 0;
			while (sequence && slot != walked) {
				sequence = static_cast<Sequence *>(sequence->nextLink);
				walked++;
			}
		}
	}

	if (!sequence) {
		warning("Body::runPathSequence(): sequence %d of %s not found", index, name);

		return 0;
	}

	if (previous != sequence)
		sequenceState = 0;

	flags &= 0xFFFFFFDF;
	currentSequence = sequence;

	if (!points) {
		flags &= 0xFFFFFDFF;
		sequence->pathTraveled = 0.0f;
		sequence->pathLength = 0.0f;
		pathState = 0;

		return 0;
	}

	if ((flags & 0x200) == 0 && (sequenceState == 5 || !previous)) {
		if (!sequence->startList.head) {
			warning("Body::runPathSequence(): sequence %s has no start animations", sequence->name);

			return 0;
		}

		float *lastPoint = &points[3 * count - 3];

		pathPoints = points;
		pathEnd.set(lastPoint[0], lastPoint[1], lastPoint[2]);

		Vec3 firstPoint;

		firstPoint.set(points[0], points[1], points[2]);
		firstPoint.sub(&pathDirection, &position);

		float lengthSquared = pathDirection.x * pathDirection.x + pathDirection.y * pathDirection.y + pathDirection.z * pathDirection.z;
		float inverseLength;

		if (lengthSquared == 0.0f) {
			inverseLength = 0.0f;
		} else {
			inverseLength = (float)sqrt(lengthSquared);
			if (inverseLength != 0.0f)
				inverseLength = 1.0f / inverseLength;
		}

		pathDirection.x = inverseLength * pathDirection.x;
		pathDirection.y = inverseLength * pathDirection.y;
		pathDirection.z = inverseLength * pathDirection.z;
		sequence->pathTraveled = 0.0f;
		sequence->pathLength = 0.0f;

		Vec3 previousPoint;

		previousPoint = position;

		float *point = points;

		for (int i = count; i; i--) {
			float deltaY = point[1] - previousPoint.y;
			float deltaZ = point[2] - previousPoint.z;
			float deltaX = point[0] - previousPoint.x;
			float distanceSquared = deltaZ * deltaZ + deltaY * deltaY + deltaX * deltaX;
			float distance;

			if (distanceSquared == 0.0f)
				distance = 0.0f;
			else
				distance = (float)sqrt(distanceSquared);

			sequence->pathLength = distance + sequence->pathLength;
			previousPoint.set(point[0], point[1], point[2]);
			point += 3;
		}

		Animation *startAnimationEntry = sequence->startList.head->animation;

		pathCurrentAnimation = startAnimationEntry;

		if (sequence->pathLength > startAnimationEntry->distance) {
			if (!sequence->loopList.head) {
				warning("Body::runPathSequence(): sequence %s has no loop animations", sequence->name);

				return 0;
			}

			pathLoopCursor = sequence->loopList.head;

			Animation *loopAnimation = sequence->loopList.head->animation;
			int64 loops = 0;

			if (loopAnimation->distance == 0.0f)
				warning("Body::runPathSequence(): zero loop distance in sequence %s", sequence->name);
			else
				loops = (int64)((sequence->pathLength - startAnimationEntry->distance) / loopAnimation->distance);

			pathLoopCount = (int)loops;

			float remaining = sequence->pathLength - startAnimationEntry->distance - (float)(int)loops * loopAnimation->distance;

			pathFinalNode = Sequence::pickEndAnimation(sequence, remaining, &leftoverDistance);

			int32 frames = pathCurrentAnimation->frameCount + pathLoopCount * loopAnimation->frameCount;
			float speed = 0.0f;

			if (frames == 0)
				warning("Body::runPathSequence(): zero frame count in sequence %s", sequence->name);
			else
				speed = leftoverDistance / (float)frames;

			speedScale = speed;
			pathDirection.x = speed * pathDirection.x;
			pathDirection.y = speed * pathDirection.y;
			pathDirection.z = speed * pathDirection.z;
			pathCurrentAnimation = sequence->startList.head->animation;
			pathLoopCursor = nullptr;

			if (pathLoopCount) {
				if ((pathLoopCount & 1) != 0) {
					pathLoopCursor = sequence->loopList.head;

					SequenceNode *next = sequence->startList.head->next;
					if (next) {
						pathCurrentAnimation = next->animation;
					} else {
						SequenceNode *loopNext = sequence->loopList.head->next;
						if (loopNext)
							pathLoopCursor = loopNext;
					}
				} else {
					pathCurrentAnimation = sequence->startList.head->animation;
					pathLoopCursor = sequence->loopList.head;
				}
			}
		} else {
			pathLoopCount = 0;

			Animation *animation = sequence->startList.head->animation;

			pathLoopCursor = nullptr;
			pathCurrentAnimation = animation;
			pathFinalNode = sequence->endList.head;

			float leftover = sequence->pathLength - animation->distance;
			float speed = 0.0f;

			leftoverDistance = leftover;

			if (animation->frameCount == 0)
				warning("Body::runPathSequence(): zero frame count in sequence %s", sequence->name);
			else
				speed = leftover / (float)animation->frameCount;

			speedScale = speed;
			pathDirection.x = speed * pathDirection.x;
			pathDirection.y = speed * pathDirection.y;
			pathDirection.z = speed * pathDirection.z;
		}

		startAnimation(pathCurrentAnimation, 0.0f, 1);
		flags |= 0x200;
		pathState = 1;
	}

	if ((flags & 0x200) != 0 && pathState == 5) {
		pathState = 0;
		flags &= 0xFFFFFDFF;

		return 0;
	}

	return 1;
}

int Body::queueSequence(int index, float *blend) {
	uint32 oldFlags = flags;
	if ((oldFlags & 0x20) != 0)
		return 0;

	if (index < 0)
		return 0;

	Sequence *sequence = nullptr;

	if (sequenceCursor) {
		sequence = sequenceCursor[index];
	} else if (sequenceCount) {
		int slot = index % sequenceCount;

		if (sequenceTable) {
			sequence = sequenceTable[slot];
		} else {
			sequence = sequenceHead;

			int walked = 0;
			while (sequence && slot != walked) {
				sequence = static_cast<Sequence *>(sequence->nextLink);
				walked++;
			}
		}
	}

	if (currentSequence != sequence)
		sequenceState = 0;

	currentSequence = sequence;
	flags = oldFlags | 0x20;

	if (!sequence) {
		warning("Body::queueSequence(): sequence %d of %s not found", index, name);

		return 1;
	}

	if (blend && *blend > 0.0)
		sequence->counter = blend;
	else
		sequence->counter = nullptr;

	return 1;
}

int Body::updateSequence(Sequence *sequence, float stepTime, int tick) {
	float *counter = currentSequence->counter;
	if (counter) {
		Animation *animation = currentAnimation;
		if ((double)animation->frameCount == time)
			*counter = *counter - animation->distance;
	}

	uint32 oldFlags = flags;
	if ((oldFlags & 0x200) == 0) {
		if (!(tick & 0xFF)) {
			flags = oldFlags & 0xFFFFFDFF;

			return 1;
		}

		if ((oldFlags & 0x20) != 0) {
			Animation *animation = currentAnimation;
			bool startLoop = false;

			switch (sequenceState) {
			case 0: {
				Animation *startEntry = sequence->startList.head->animation;

				animation = currentAnimation;
				if (animation != startEntry && sequence->blendTable && sequence->blendTable[animation->index].from == animation) {
					if ((double)animation->frameCount <= time) {
						blendEntry = &sequence->blendTable[animation->index];
						startAnimation(blendEntry->to, 0.0f, 1);
						sequenceState = 2;
					}
				} else {
					startAnimation(startEntry, 0.0f, 1);
					sequenceState = 1;
				}

				break;
			}
			case 1:
				if ((double)animation->frameCount <= time) {
					loopCursor = sequence->loopList.head;
					exitCursor = sequence->exitList.head;
					startLoop = true;
				}

				break;
			case 2:
				if ((double)animation->frameCount <= time) {
					loopCursor = blendEntry->loopNode;
					exitCursor = blendEntry->exitNode;
					startLoop = true;
				}

				break;
			case 3:
				if ((double)animation->frameCount <= time) {
					loopCursor = loopCursor->next;
					exitCursor = exitCursor->next;

					if (!loopCursor) {
						loopCursor = sequence->loopList.head;
						exitCursor = sequence->exitList.head;
					}

					startLoop = true;
				}

				break;
			default:
				break;
			}

			if (startLoop) {
				startAnimation(loopCursor->animation, time - (float)animation->frameCount, 1);
				sequenceState = 3;
			}

			flags &= 0xFFFFFDDF;

			return 1;
		}

		Animation *nextAnimation = nullptr;
		bool switchAnimation = false;

		if (sequenceState == 1) {
			if ((double)currentAnimation->frameCount <= time) {
				nextAnimation = sequence->exitList.tail->animation;
				switchAnimation = true;
			}
		} else if (sequenceState == 2) {
			if ((double)currentAnimation->frameCount <= time) {
				SequenceNode *exitNode = blendEntry->exitNode->prev;
				if (!exitNode)
					exitNode = sequence->exitList.tail;

				nextAnimation = exitNode->animation;
				switchAnimation = true;
			}
		} else if (sequenceState == 3 && (double)currentAnimation->frameCount <= time) {
			nextAnimation = exitCursor->animation;
			switchAnimation = true;
		}

		if (switchAnimation) {
			sequenceState = 5;
			startAnimation(nextAnimation, 0.0f, 0);
		}

		flags &= 0xFFFFFDDF;

		return 1;
	}

	if (pathState == 1) {
		float frames = (float)currentAnimation->frameCount;
		if (time >= (double)frames) {
			if (pathLoopCount) {
				startAnimation(pathLoopCursor->animation, time - frames, 1);
				pathState = 3;
			} else {
				startAnimation(pathFinalNode->animation, 0.0f, 1);
				pathState = 4;
			}
		}
	} else if (pathState != 3) {
		if (pathState == 4 && (double)currentAnimation->frameCount <= time) {
			position = pathEnd;
			pathState = 5;
		}
	} else {
		Animation *animation = currentAnimation;
		if ((double)animation->frameCount <= time) {
			int remaining = pathLoopCount - 1;
			bool wasLast = pathLoopCount == 1;

			pathLoopCount = remaining;

			if (remaining >= 0 && !wasLast) {
				pathLoopCursor = pathLoopCursor->next;
				if (!pathLoopCursor)
					pathLoopCursor = sequence->loopList.head;

				startAnimation(pathLoopCursor->animation, time - (float)animation->frameCount, 1);
				pathState = 3;
			} else {
				startAnimation(pathFinalNode->animation, time - (float)animation->frameCount, 1);
				pathState = 4;
			}
		}
	}

	if (pathState != 4) {
		Vec3 stepVector;

		pathDirection.scale(&stepVector, stepTime);
		position.addAssign(&stepVector);
	}

	flags &= ~0x20u;

	return 1;
}

int Body::step(float stepTime, int tick) {
	int result = 2;

	if ((flags & 2) != 0)
		return result;

	if (!currentAnimation) {
		if (parts.head)
			applyRootTransform(static_cast<BodyPart *>(parts.head));
		else
			warning("Body::step(): body %s has no parts", name);

		return 0;
	}

	if (currentSequence)
		updateSequence(currentSequence, stepTime, tick);

	Animation *animation = currentAnimation;
	if (!animation)
		return 0;

	float frameTotal = (float)animation->frameCount;
	if (frameTotal < time) {
		float remaining = frameTotal - lastProcessedTime;
		bool first = true;

		if (remaining > 0.0f) {
			ObjectNode *node = parts.head;
			while (node) {
				BodyPart *part = static_cast<BodyPart *>(node);

				part->update(currentAnimationIndex, (int)(int64)time, currentAnimation->frameCount, remaining);

				if (first) {
					float scaleValues[3] = { scale.x, scale.y, scale.z };

					if (part->matrixPointer)
						reinterpret_cast<Matrix3 *>(part->matrixPointer)->scaleDiagonal(scaleValues);

					if (part->positionPointer) {
						part->positionPointer[0] = scaleValues[0] * part->positionPointer[0];
						part->positionPointer[1] = scaleValues[1] * part->positionPointer[1];
						part->positionPointer[2] = scaleValues[2] * part->positionPointer[2];
					}

					first = false;
				}

				applyRootTransform(part);
				node = node->nextLink;
			}
		}

		Animation *finished = currentAnimation;

		lastProcessedTime = (float)finished->frameCount;

		if (endCallback)
			endCallback(this, (int)(int64)time, finished->frameCount);

		uint32 oldFlags = flags;
		if ((oldFlags & 1) != 0) {
			playByIndex(currentAnimationIndex, time - (float)currentAnimation->frameCount);

			return 0;
		}

		flags = oldFlags | 4;

		return 0;
	}

	bool first = true;
	ObjectNode *node = parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);

		part->update(currentAnimationIndex, (int)(int64)time, currentAnimation->frameCount, stepTime);

		if (first) {
			if (part->matrixPointer)
				reinterpret_cast<Matrix3 *>(part->matrixPointer)->scaleDiagonal(&scale.x);

			if (part->positionPointer) {
				part->positionPointer[0] = scale.x * part->positionPointer[0];
				part->positionPointer[1] = scale.y * part->positionPointer[1];
				part->positionPointer[2] = scale.z * part->positionPointer[2];
			}

			first = false;
		}

		applyRootTransform(part);
		node = node->nextLink;
	}

	if ((tick & 0xFF) != 0 && tickCallback)
		tickCallback(this, (int)(int64)time, currentAnimation->frameCount);

	float advanced = stepTime + time;

	lastProcessedTime = time;
	time = advanced;

	return 1;
}

int Body::setFlags(int mask, int value) {
	int result;

	if (value) {
		result = mask;
		flags |= mask;
	} else {
		result = ~mask & flags;
		flags = result;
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
			tokenizer->readTypedValues(&userData, 0);
		} else if (!scumm_stricmp(token, "seq")) {
			char sequenceName[1024];
			int tokenResult = tokenizer->getToken(0, sequenceName);
			if (tokenResult < 0) {
				if (api->verboseLogging)
					api->debugLog.error("Errore nel parsing %d", tokenResult);

				return 0;
			}

			Sequence *sequence = sequenceHead;
			while (sequence) {
				if (!scumm_stricmp(sequenceName, sequence->name))
					break;

				sequence = static_cast<Sequence *>(sequence->nextLink);
			}

			if (!sequence) {
				sequence = new Sequence();
				sequence->api = api;
				strncpy(sequence->name, sequenceName, 32);

				if (sequenceHead) {
					sequenceTail->nextLink = sequence;
					sequence->prevLink = sequenceTail;
					sequence->nextLink = nullptr;
					sequenceTail = sequence;
					sequenceCount++;
				} else {
					sequenceHead = sequence;
					sequenceTail = sequence;
					sequence->nextLink = nullptr;
					sequence->prevLink = nullptr;
					sequenceCount = 1;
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
			if (tokenizer->readFloat(&position.x, 0) && tokenizer->readFloat(&position.y, 0))
				tokenizer->readFloat(&position.z, 0);
		}
	}

	return 1;
}

void Sequence::freeTransitions() {
	loopList.clear();
	exitList.clear();
	endList.clear();

	if (blendTable) {
		free(blendTable);
		blendTable = nullptr;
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
					return api->debugLog.showMessage("seq: Cant'find %s in 1>0 nella stop %s del body %s", argument, name, body->name);

				appendSequenceNode(&stopList, animation);
			}

			if (api->verboseLogging)
				api->debugLog.error("Parse error in seq [%s] 1>0 \"%s\"", name, argument);
		} else if (!scumm_stricmp(token, "0>1") || !scumm_stricmp(token, "start")) {
			while (tokenizer->getToken(1, argument) >= 0) {
				Animation *animation = findAnimation(body, argument);
				if (!animation)
					return api->debugLog.showMessage("seq: Cant'find %s in 0>1 nella start %s del body %s", argument, name, body->name);

				appendSequenceNode(&startList, animation);
			}

			if (api->verboseLogging)
				api->debugLog.error("Parse error in seq [%s] 0>1 \"%s\"", name, argument);
		} else if (!scumm_stricmp(token, "1>1") || !scumm_stricmp(token, "seq")) {
			while (tokenizer->getToken(1, argument) >= 0) {
				Animation *animation = findAnimation(body, argument);
				if (!animation)
					return api->debugLog.showMessage("seq: Cant'find %s in 1>1 nella seq %s del body %s", argument, name, body->name);

				appendSequenceNode(&loopList, animation);
			}

			if (api->verboseLogging)
				api->debugLog.error("Parse error in seq [%s] 1>1 \"%s\"", name, argument);
		} else if (!scumm_stricmp(token, "1>0") || !scumm_stricmp(token, "fromseq")) {
			while (tokenizer->getToken(1, argument) >= 0) {
				Animation *animation = findAnimation(body, argument);
				if (!animation)
					return api->debugLog.showMessage("seq: Cant'find %s in 1>0 nella seq %s del body %s", argument, name, body->name);

				appendSequenceNode(&exitList, animation);
			}

			if (api->verboseLogging)
				api->debugLog.error("Parse error in seq [%s] 1>0 \"%s\"", name, argument);
		} else if (!scumm_stricmp(token, "end_seq") || !scumm_stricmp(token, "endseq")) {
			tokenizer->skipUntil(0, "{");

			while (tokenizer->getToken(0, argument) >= 0 && scumm_stricmp(argument, "}")) {
				Animation *animation = findAnimation(body, argument);
				if (animation)
					appendSequenceNode(&endList, animation);
			}
		} else if (!scumm_stricmp(token, "table") || !scumm_stricmp(token, "blending")) {
			tokenizer->skipUntil(0, "{");
			blendTable = static_cast<BlendEntry *>(malloc(sizeof(BlendEntry) * body->animationCount));
			if (!blendTable)
				return api->debugLog.error("Cannot allocate Blend Table for Seq %s of body %s", name, body->name);

			memset(blendTable, 0, sizeof(BlendEntry) * body->animationCount);

			while (tokenizer->getToken(0, argument) >= 0 && scumm_stricmp(argument, "}")) {
				Animation *from = findAnimation(body, argument);
				if (!from) {
					api->debugLog.fatalError("Error searching ani %s in body %s", argument, body->name);

					return 0;
				}

				BlendEntry *entry = &blendTable[from->index];

				entry->from = from;

				if (tokenizer->getToken(0, argument) < 0)
					break;

				Animation *to = findAnimation(body, argument);

				entry->to = to;

				if (!to) {
					api->debugLog.fatalError("Error searching ani %s in body %s", argument, body->name);

					return 0;
				}

				if (tokenizer->getToken(0, argument) < 0)
					break;

				Animation *via = findAnimation(body, argument);
				if (!via)
					return api->debugLog.error("Error searching ani %s in body %s", argument, body->name);

				SequenceNode *loopNode = loopList.head;
				SequenceNode *exitNode = exitList.head;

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

	if (!blendTable) {
		warning("Sequence::readProperties(): sequence %s of %s has no blending table", name, body->name);

		return 1;
	}

	SequenceNode *loopNode = loopList.head;
	SequenceNode *exitNode = exitList.head;

	for (; loopNode; loopNode = loopNode->next) {
		Animation *animation = loopNode->animation;
		if (!animation)
			break;

		if (!exitNode) {
			warning("Sequence::readProperties(): sequence %s has no exit animations", name);

			break;
		}

		BlendEntry *entry = &blendTable[animation->index];

		entry->from = animation;

		SequenceNode *next = loopNode->next;
		if (!next)
			next = loopList.head;

		entry->to = next->animation;

		SequenceNode *loopAfter = loopNode->next;
		if (!loopAfter)
			loopAfter = loopList.head;

		SequenceNode *exitAfter = exitNode->next;
		if (!exitAfter) {
			exitAfter = endList.head;
			if (!exitAfter)
				exitAfter = exitNode;
		}

		SequenceNode *loopTarget = loopAfter->next;
		if (!loopTarget)
			loopTarget = loopList.head;

		entry->loopNode = loopTarget;

		SequenceNode *exitTarget = exitAfter->next;
		if (!exitTarget)
			exitTarget = loopList.head;

		entry->exitNode = exitTarget;
		exitNode = exitNode->next;
		if (!exitNode)
			exitNode = exitList.head;
	}

	for (SequenceNode *exitEntry = exitList.head; exitEntry; exitEntry = exitEntry->next) {
		Animation *animation = exitEntry->animation;
		if (!animation)
			break;

		if (!startList.head) {
			warning("Sequence::readProperties(): sequence %s has no start animations", name);

			break;
		}

		BlendEntry *entry = &blendTable[animation->index];

		entry->from = animation;
		entry->to = startList.head->animation;
		entry->loopNode = loopList.head;
		entry->exitNode = exitList.head;
	}

	for (int i = 0; i < body->animationCount; i++) {
		BlendEntry *entry = &blendTable[i];
		if (!entry->from)
			continue;

		if (!entry->to || !entry->loopNode) {
			warning("Sequence::readProperties(): incomplete blend entry %d in sequence %s", i, name);

			continue;
		}

		Animation *to = entry->to;
		BlendEntry *target = &blendTable[to->index];

		target->from = to;
		target->to = entry->loopNode->animation;

		SequenceNode *afterLoop = entry->loopNode->next;
		if (!afterLoop)
			afterLoop = loopList.head;

		Animation *afterAnimation = afterLoop->animation;
		SequenceNode *searchLoop = loopList.head;
		SequenceNode *searchExit = exitList.head;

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

	iterator.list = &properties;
	iterator.valid = false;
	iterator.init(0, 0, true, 1);

	void **entry = (iterator.*(iterator.nextFunc))();
	for (iterator.valid = entry != nullptr; entry; iterator.valid = entry != nullptr) {
		void *value = entry[1];
		if (value)
			delete static_cast<Property *>(value);

		if (entry != value && (properties.flags & 2) == 0)
			delete static_cast<ListNode *>(static_cast<void *>(entry));

		entry = (iterator.*(iterator.nextFunc))();
	}

	properties.clear(false);

	if (parts.count) {
		static_cast<BodyPart *>(parts.head)->parent = nullptr;
		flags &= ~0x40u;
	}

	if ((flags & 0x100) == 0) {
		Sequence *sequence = sequenceHead;
		while (sequence) {
			Sequence *next = static_cast<Sequence *>(sequence->nextLink);

			sequence->freeTransitions();
			sequence->endList.clear();
			sequence->exitList.clear();
			sequence->loopList.clear();
			sequence->stopList.clear();

			SequenceNode *node = sequence->startList.head;
			while (node) {
				SequenceNode *removed = node;

				node = node->next;
				sequence->startList.remove(removed);
			}

			delete sequence;
			sequence = next;
		}

		if (sequenceTable) {
			free(sequenceTable);
			sequenceTable = nullptr;
		}

		sequenceHead = nullptr;
		sequenceTail = nullptr;
		sequenceCount = 0;
		sequenceCapacity = 0;

		Animation *animation = animationHead;
		while (animation) {
			Animation *next = static_cast<Animation *>(animation->nextLink);

			delete animation;
			animation = next;
		}

		if (animationTable) {
			free(animationTable);
			animationTable = nullptr;
		}

		animationHead = nullptr;
		animationTail = nullptr;
		animationCount = 0;
		animationCapacity = 0;
	}

	ObjectNode *node = parts.head;
	while (node) {
		ObjectNode *next = node->nextLink;
		BodyPart *part = static_cast<BodyPart *>(node);

		part->destroyAnimations();
		delete part;
		node = next;
	}

	if (parts.indexTable) {
		free(parts.indexTable);
		parts.indexTable = nullptr;
	}

	parts.head = nullptr;
	parts.tail = nullptr;
	parts.count = 0;
	parts.indexCapacity = 0;

	NodeListEntry *sensorEntry = sensorSets.head;
	while (sensorEntry) {
		SensorSet *item = static_cast<SensorSet *>(sensorEntry->item);
		NodeListEntry *next = sensorEntry->next;

		item->clearSpheres();
		delete item;
		sensorEntry = next;
	}

	sensorSets.clear();

	if (sensorBound) {
		delete sensorBound;
		sensorBound = nullptr;
	}

	secondList.clear();
}

Body::Body() : properties(false, nullptr) {
	name[0] = 0;
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = nullptr;
	parts.count = 0;
	parts.tail = nullptr;
	parts.head = nullptr;
	parts.indexCapacity = 0;
	parts.indexTable = nullptr;
	animationCount = 0;
	animationTail = nullptr;
	animationHead = nullptr;
	animationCapacity = 0;
	animationTable = nullptr;
	sequenceCount = 0;
	sequenceTail = nullptr;
	sequenceHead = nullptr;
	sequenceCapacity = 0;
	sequenceTable = nullptr;
	pathEnd.set(0.0f, 0.0f, 0.0f);
	pathDirection.set(0.0f, 0.0f, 0.0f);
	scale.set(0.0f, 0.0f, 0.0f);
	position.set(0.0f, 0.0f, 0.0f);
	rootPreviousPosition.set(0.0f, 0.0f, 0.0f);
	rootStartPosition.set(0.0f, 0.0f, 0.0f);
	boundsMin.set(0.0f, 0.0f, 0.0f);
	boundsMax.set(0.0f, 0.0f, 0.0f);
	boundsCenter.set(0.0f, 0.0f, 0.0f);
	boundsRadius = 0.0f;
	boundsRadiusSquared = 0.0f;
	depthMax.set(0.0f, 0.0f, 0.0f);
	depthMin.set(0.0f, 0.0f, 0.0f);
	unk0038 = 1;
	defaultValue = 0;
	unk0040 = 0;
	unk00D4 = 0;
	unk0274 = 0;
	rotation.setIdentity();
	flags = 0;
	currentAnimationIndex = 0;
	time = 0.0f;
	currentAnimation = nullptr;
	animationCursor = nullptr;
	startCallback = nullptr;
	tickCallback = nullptr;
	endCallback = nullptr;
	userData = nullptr;
	sequenceCursor = nullptr;
	currentSequence = nullptr;
	sequenceState = 0;
	exitCursor = nullptr;
	loopCursor = nullptr;
	pathLoopCursor = nullptr;
	pathFinalNode = nullptr;
	pathCurrentAnimation = nullptr;
	pathPoints = nullptr;
	pathState = 0;
	pathLoopCount = 0;
	leftoverDistance = 0.0f;
	speedScale = 0.0f;
	blendEntry = nullptr;
	lastProcessedTime = 0.0f;
	scale.set(1.0f, 1.0f, 1.0f);

	for (int i = 0; i < 9; i++)
		unk01C4[i] = 0;

	unk01C4[4] = 2096152002;
	unk01C4[5] = 2096152002;
	unk01C4[6] = 2096152002;
	unk01C4[7] = 2096152002;
	unk01C4[8] = 0;
	sensorBound = new SensorBound();
	sensorBound->centroid.set(0.0f, 0.0f, 0.0f);
	sensorBound->radiusSquared = 0.0;
}

int Body::hasVisibleMeshPart() {
	ObjectNode *node = parts.head;
	while (node) {
		BodyPart *part = static_cast<BodyPart *>(node);
		if (part->kindTag == kMeshPartTag) {
			Mesh *mesh = static_cast<Mesh *>(part->object);
			if ((mesh->flags & 0x20000) == 0 && (int32)mesh->flags2 >= 0)
				return 1;

			if ((mesh->flags & 0x20000) != 0 && static_cast<SkinBone *>(mesh->attachment)->flesh)
				return 1;
		}

		node = node->nextLink;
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
			head = next;
			node->next->prev = nullptr;
		}

		count--;
	} else {
		SequenceNode *previous = node->prev;
		if (previous) {
			previous->next = nullptr;
			tail = node->prev;
			count--;
		} else {
			tail = nullptr;
			head = nullptr;
			count = 0;
		}
	}

	delete node;
}

void LinkedList::clear() {
	SequenceNode *node = head;
	while (node) {
		SequenceNode *current = node;

		node = node->next;
		if (node) {
			SequenceNode *previous = current->prev;
			if (previous) {
				previous->next = node;
				node->prev = current->prev;
			} else {
				head = node;
				node->prev = nullptr;
			}

			count--;
		} else {
			SequenceNode *previous = current->prev;
			if (previous) {
				previous->next = nullptr;
				tail = current->prev;
				count--;
			} else {
				tail = nullptr;
				head = nullptr;
				count = 0;
			}
		}

		delete current;
	}
}

Body *Body::cloneHeader(Scene *scene, char *cloneName, Body *target) {
	Body *result = target;
	if (!result)
		result = scene->createBody(cloneName);

	result->flags = flags | 0x100;
	result->animationCount = animationCount;
	result->animationCapacity = animationCapacity;
	result->animationHead = animationHead;
	result->animationTail = animationTail;
	result->animationTable = animationTable;
	result->animationCursor = animationCursor;
	result->sequenceCount = sequenceCount;
	result->sequenceCapacity = sequenceCapacity;
	result->sequenceHead = sequenceHead;
	result->sequenceTail = sequenceTail;
	result->sequenceTable = sequenceTable;
	result->sequenceCursor = sequenceCursor;
	result->position = position;
	result->rootPreviousPosition = rootPreviousPosition;
	result->rootStartPosition = rootStartPosition;
	result->rotation = rotation;

	return result;
}

int Body::cloneParts(Scene *scene, const char *suffix, Body *target) {
	ObjectNode *node = parts.head;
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

		if (part->kindTag == kDummyPartTag) {
			Mesh *mesh = static_cast<Mesh *>(part->object);
			Vec3 delta;

			dummy = kDummyPartTag;
			first[0] = mesh->pivot.x;
			first[1] = mesh->pivot.y;
			first[2] = mesh->pivot.z;
			mesh->position.sub(&delta, &mesh->pivot);
			second[0] = delta.x;
			second[1] = delta.y;
			second[2] = delta.z;
		}

		Common::strlcpy(partName, Scene::makeCloneName(api, part->name, suffix), sizeof(partName));

		if (part->parent)
			Common::strlcpy(parentName, Scene::makeCloneName(api, part->parent->name, suffix), sizeof(parentName));

		const char *parentText = parentName;

		if (!part->parent)
			parentText = "NULL";

		BodyPart *created = target->createPart(scene, dummy, first, second, partName, const_cast<char *>(parentText));
		if (!created) {
			api->debugLog.fatalError("Error Cloning body %s hierarchy, object %s from %s ", name, parentName, part->name);

			return 0;
		}

		part->copyAnimations(created);
		node = node->nextLink;
	}

	return 1;
}

} // End of namespace E3d
} // End of namespace ZeroComico
