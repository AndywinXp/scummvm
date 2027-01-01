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

#include "video/quicktime/modern/sound_qdm2_internal.h"

#include "common/util.h"

// The sums of the transforms are rounded after every operation, as the processor of the original did
#pragma STDC FP_CONTRACT OFF

namespace QuickTimeModern {

namespace {

// The orders of the transforms that the decoder asks for are 6 to 8 (7 to 9 points of a real signal)
enum {
	kMaxOrder = 10
};

struct FftTables {
	bool radix4Ready[kMaxOrder + 1];
	bool realPackReady[kMaxOrder + 1];
	bool ccsPackReady[kMaxOrder + 1];
	bool bitReverseReady[kMaxOrder + 1];
	float radix4[kMaxOrder + 1][2 + 2 * (1 << kMaxOrder)];
	float realPack[kMaxOrder + 1][1 << kMaxOrder];
	float ccsPack[kMaxOrder + 1][1 << kMaxOrder];
	int bitReverse[kMaxOrder + 1][1 << kMaxOrder];
};

FftTables gTables;



struct FftPoint {
	double real;
	double imaginary;
};

static FftPoint fftLoadPoint(const float *point) {
	FftPoint value;

	value.real = point[0];
	value.imaginary = point[1];

	return value;
}

static void fftStorePoint(float *point, FftPoint value) {
	point[0] = (float)value.real;
	point[1] = (float)value.imaginary;
}

static FftPoint fftMakePoint(double real, double imaginary) {
	FftPoint value;

	value.real = real;
	value.imaginary = imaginary;

	return value;
}

static FftPoint fftRotate(FftPoint value, double cosine, double sine, bool positive) {
	if (positive)
		return fftMakePoint(value.real * cosine - value.imaginary * sine, sine * value.real + cosine * value.imaginary);

	return fftMakePoint(value.real * cosine + value.imaginary * sine, cosine * value.imaginary - sine * value.real);
}

// Twiddle of 1/4 of a turn: (cos, sin) = (0, -1) of the direction +1, (0, 1) of the direction -1.
static FftPoint fftRotateQuarterTurn(FftPoint value, bool positive) {
	if (positive)
		return fftMakePoint(value.imaginary, -value.real);

	return fftMakePoint(-value.imaginary, value.real);
}

// Twiddle of 1/8 of a turn: (c, -c) of the direction +1 and (c, c) of the direction -1 with c = cos(pi /
// 4) from the table.
static FftPoint fftRotateEighthTurn(FftPoint value, double cosine, bool positive) {
	if (positive)
		return fftMakePoint(cosine * (value.real + value.imaginary), cosine * (value.imaginary - value.real));

	return fftMakePoint(cosine * (value.real - value.imaginary), cosine * (value.imaginary + value.real));
}

// Twiddle of 3/8 of a turn: (d, d) of the direction +1 and (d, -d) of the direction -1 with d = -sin(pi
// / 4) from the table.
static FftPoint fftRotateThreeEighthsTurn(FftPoint value, double sine, bool positive) {
	if (positive)
		return fftMakePoint(sine * (value.real - value.imaginary), sine * (value.real + value.imaginary));

	return fftMakePoint(sine * (value.real + value.imaginary), sine * (value.imaginary - value.real));
}

static void fftRadix4Butterfly(float *p0, float *p1, float *p2, float *p3, FftPoint a, FftPoint b, FftPoint c, FftPoint d, bool positive) {
	double sumAbReal = a.real + b.real;
	double sumCdReal = c.real + d.real;
	double differenceAbReal = a.real - b.real;
	double differenceCdReal = c.real - d.real;
	double differenceAbImaginary = a.imaginary - b.imaginary;
	double sumAbImaginary = b.imaginary + a.imaginary;
	double sumCdImaginary = c.imaginary + d.imaginary;
	double differenceCdImaginary = c.imaginary - d.imaginary;

	fftStorePoint(p0, fftMakePoint(sumAbReal + sumCdReal, sumAbImaginary + sumCdImaginary));
	fftStorePoint(p2, fftMakePoint(sumAbReal - sumCdReal, sumAbImaginary - sumCdImaginary));

	if (positive) {
		fftStorePoint(p1, fftMakePoint(differenceAbReal + differenceCdImaginary, differenceAbImaginary - differenceCdReal));
		fftStorePoint(p3, fftMakePoint(differenceAbReal - differenceCdImaginary, differenceCdReal + differenceAbImaginary));
	} else {
		fftStorePoint(p1, fftMakePoint(differenceAbReal - differenceCdImaginary, differenceAbImaginary + differenceCdReal));
		fftStorePoint(p3, fftMakePoint(differenceAbReal + differenceCdImaginary, differenceAbImaginary - differenceCdReal));
	}
}

static void fftRadix4FirstStage(float *data, int count, bool positive) {
	int groupCount = count >> 2;

	for (int group = 0; group < groupCount; group++) {
		float *p0 = data + 8 * group;
		float *p1 = p0 + 2;
		float *p2 = p0 + 4;
		float *p3 = p0 + 6;

		fftRadix4Butterfly(p0, p1, p2, p3, fftLoadPoint(p0), fftLoadPoint(p1), fftLoadPoint(p2), fftLoadPoint(p3), positive);
	}
}

// The point j of b is multiplied by the twiddle w8^j (nothing, 1/8 of a turn, 1/4, 3/8) from the entry
// `entry` of the table (the entry of the point count / 8).
static void fftRadix2Stage(float *data, int count, const float *entry, bool positive) {
	int groupCount = (count >> 2) >> 1;

	for (int group = 0; group < groupCount; group++) {
		float *blockA = data + 16 * group;
		float *blockB = blockA + 8;

		for (int j = 0; j < 4; j++) {
			float *pointA = blockA + 2 * j;
			float *pointB = blockB + 2 * j;
			FftPoint a = fftLoadPoint(pointA);
			FftPoint b = fftLoadPoint(pointB);

			if (j == 1)
				b = fftRotateEighthTurn(b, entry[0], positive);
			else if (j == 2)
				b = fftRotateQuarterTurn(b, positive);
			else if (j == 3)
				b = fftRotateThreeEighthsTurn(b, entry[1], positive);

			fftStorePoint(pointA, fftMakePoint(a.real + b.real, a.imaginary + b.imaginary));
			fftStorePoint(pointB, fftMakePoint(a.real - b.real, a.imaginary - b.imaginary));
		}
	}
}

// The point 0 of the blocks has no twiddle and the points 1 to 3 use the short forms of the rotations,
// with the
// entry of the table of the point 1 (the entry of the point count / 16).
static void fftRadix4StageOfSixteenPoints(float *data, int count, const float *entry, bool positive) {
	int groupCount = (count >> 2) >> 2;

	for (int group = 0; group < groupCount; group++) {
		float *base = data + 32 * group;

		for (int j = 0; j < 4; j++) {
			float *p0 = base + 2 * j;
			float *p1 = p0 + 8;
			float *p2 = p0 + 16;
			float *p3 = p0 + 24;
			FftPoint a = fftLoadPoint(p0);
			FftPoint b = fftLoadPoint(p1);
			FftPoint c = fftLoadPoint(p2);
			FftPoint d = fftLoadPoint(p3);

			if (j == 1) {
				b = fftRotateEighthTurn(b, entry[2], positive);
				c = fftRotate(c, entry[0], entry[1], positive);
				d = fftRotate(d, entry[4], entry[5], positive);
			} else if (j == 2) {
				b = fftRotateQuarterTurn(b, positive);
				c = fftRotateEighthTurn(c, entry[2], positive);
				d = fftRotateThreeEighthsTurn(d, entry[3], positive);
			} else if (j == 3) {
				b = fftRotateThreeEighthsTurn(b, entry[3], positive);
				c = fftRotate(c, entry[4], entry[5], positive);
				d = fftRotate(d, entry[5], entry[4], positive);
			}

			fftRadix4Butterfly(p0, p1, p2, p3, a, b, c, d, positive);
		}
	}
}

// The point j of the blocks (j >= 1) is multiplied by the entry j * entryStep of the table (b by the
// second pair, c by the first, d by the third).
static void fftRadix4Stage(float *data, int groupCount, int blockPoints, const float *twiddleTable, int entryStep, bool positive) {
	int blockFloats = 2 * blockPoints;

	for (int group = 0; group < groupCount; group++) {
		float *base = data + 4 * blockFloats * group;

		for (int j = 0; j < blockPoints; j++) {
			float *p0 = base + 2 * j;
			float *p1 = p0 + blockFloats;
			float *p2 = p1 + blockFloats;
			float *p3 = p2 + blockFloats;
			FftPoint a = fftLoadPoint(p0);
			FftPoint b = fftLoadPoint(p1);
			FftPoint c = fftLoadPoint(p2);
			FftPoint d = fftLoadPoint(p3);

			if (j > 0) {
				const float *entry = twiddleTable + j * entryStep;

				b = fftRotate(b, entry[2], entry[3], positive);
				c = fftRotate(c, entry[0], entry[1], positive);
				d = fftRotate(d, entry[4], entry[5], positive);
			}

			fftRadix4Butterfly(p0, p1, p2, p3, a, b, c, d, positive);
		}
	}
}

// 4 to 1024 points. A stage runs only if the transform has at least one group of its size:
// even orders: stage of 16 points with the short rotations, then the full stages of 64, 256, 1024; odd
// orders: radix 2 stage of 8 points, then 32, 128, 512.
// The table offsets are those of the original: 3/4 count floats for the entry of the point count / 8 and
// the shifts of it by 1 and then by 2 for each following stage.
static void radix4Positive(float *data, int count, const float *twiddleTable) {
	int tableOffset = (3 * count) >> 2;

	fftRadix4FirstStage(data, count, true);

	if ((uint)count & 0xAAAAAAAAu) {
		fftRadix2Stage(data, count, twiddleTable + tableOffset, true);

		int entryStep = tableOffset >> 2;
		int blockPoints = 8;

		for (int stage = 0; stage < 3; stage++) {
			int groupCount = count >> (5 + 2 * stage);

			if (groupCount <= 0)
				break;

			fftRadix4Stage(data, groupCount, blockPoints, twiddleTable, entryStep, true);
			blockPoints *= 4;
			entryStep >>= 2;
		}
	} else {
		int entryStep = tableOffset >> 1;
		int groupCount = count >> 4;

		if (groupCount <= 0)
			return;

		fftRadix4StageOfSixteenPoints(data, count, twiddleTable + entryStep, true);

		entryStep >>= 2;

		int blockPoints = 16;

		for (int stage = 0; stage < 3; stage++) {
			groupCount = count >> (6 + 2 * stage);

			if (groupCount <= 0)
				break;

			fftRadix4Stage(data, groupCount, blockPoints, twiddleTable, entryStep, true);
			blockPoints *= 4;
			entryStep >>= 2;
		}
	}
}

// The same stages as Qdm2ComplexFftRadix4Small_DirectionPositive with the rotations by the conjugate
// twiddles.
static void radix4Negative(float *data, int count, const float *twiddleTable) {
	int tableOffset = (3 * count) >> 2;

	fftRadix4FirstStage(data, count, false);

	if ((uint)count & 0xAAAAAAAAu) {
		fftRadix2Stage(data, count, twiddleTable + tableOffset, false);

		int entryStep = tableOffset >> 2;
		int blockPoints = 8;

		for (int stage = 0; stage < 3; stage++) {
			int groupCount = count >> (5 + 2 * stage);

			if (groupCount <= 0)
				break;

			fftRadix4Stage(data, groupCount, blockPoints, twiddleTable, entryStep, false);
			blockPoints *= 4;
			entryStep >>= 2;
		}
	} else {
		int entryStep = tableOffset >> 1;
		int groupCount = count >> 4;

		if (groupCount <= 0)
			return;

		fftRadix4StageOfSixteenPoints(data, count, twiddleTable + entryStep, false);

		entryStep >>= 2;

		int blockPoints = 16;

		for (int stage = 0; stage < 3; stage++) {
			groupCount = count >> (6 + 2 * stage);

			if (groupCount <= 0)
				break;

			fftRadix4Stage(data, groupCount, blockPoints, twiddleTable, entryStep, false);
			blockPoints *= 4;
			entryStep >>= 2;
		}
	}
}


void ccsPackPass(float *data, int order, bool forward, const float *ccsPackTwiddleTable) {
	int size = (int)(1u << ((uint)order & 31u));
	int half = size >> 1;

	if (!half)
		return;

	const double zero = 0.0;
	const double two = 2.0;
	const double minusTwo = -2.0;

	if (forward) {
		for (int point = 1; point < half; point++) {
			int mirror = size - point;
			double pointReal = data[2 * point];
			double pointImaginary = data[2 * point + 1];
			double mirrorReal = data[2 * mirror];
			double mirrorImaginary = data[2 * mirror + 1];
			double twiddleCosine = ccsPackTwiddleTable[2 * point];
			double twiddleSine = ccsPackTwiddleTable[2 * point + 1];
			double realDifference = pointReal - mirrorReal;
			double imaginarySum = pointImaginary + mirrorImaginary;
			double rotated = twiddleCosine * realDifference - twiddleSine * imaginarySum;
			double imaginaryDifference = pointImaginary - mirrorImaginary;
			double negatedDifference = zero - realDifference;
			double realSum = mirrorReal + pointReal;
			double pointImaginaryResult = imaginaryDifference + rotated;
			double imaginaryTerm = zero - imaginaryDifference;
			double mirrorImaginaryResult = rotated + imaginaryTerm;

			data[2 * point + 1] = (float)pointImaginaryResult;

			double crossFirst = negatedDifference * twiddleSine;
			double crossSecond = imaginarySum * twiddleCosine;
			double cross = crossFirst - crossSecond;

			data[2 * mirror + 1] = (float)mirrorImaginaryResult;
			data[2 * point] = (float)(realSum + cross);
			data[2 * mirror] = (float)(realSum - cross);
		}

		data[2 * half] = (float)(data[2 * half] * two);
		data[2 * half + 1] = (float)(two * data[2 * half + 1]);
	} else {
		for (int point = 1; point < half; point++) {
			int mirror = size - point;
			double pointReal = data[2 * point];
			double pointImaginary = data[2 * point + 1];
			double mirrorReal = data[2 * mirror];
			double mirrorImaginary = data[2 * mirror + 1];
			double twiddleCosine = ccsPackTwiddleTable[2 * point];
			double twiddleSine = ccsPackTwiddleTable[2 * point + 1];
			double realDifference = pointReal - mirrorReal;
			double imaginarySum = pointImaginary + mirrorImaginary;
			double rotated = twiddleCosine * realDifference + twiddleSine * imaginarySum;
			double imaginaryDifference = pointImaginary - mirrorImaginary;
			double realSum = mirrorReal + pointReal;
			double pointImaginaryResult = imaginaryDifference + rotated;
			double imaginaryTerm = zero - imaginaryDifference;
			double mirrorImaginaryResult = rotated + imaginaryTerm;

			data[2 * point + 1] = (float)pointImaginaryResult;

			double crossFirst = realDifference * twiddleSine;
			double crossSecond = imaginarySum * twiddleCosine;
			double cross = crossFirst - crossSecond;

			data[2 * mirror + 1] = (float)mirrorImaginaryResult;
			data[2 * point] = (float)(realSum + cross);
			data[2 * mirror] = (float)(realSum - cross);
		}

		double middleReal = two * data[2 * half];
		double middleImaginary = data[2 * half + 1] * minusTwo;

		data[2 * half] = (float)middleReal;
		data[2 * half + 1] = (float)middleImaginary;
	}
}

float *realPackPass(float *data, uint count, int direction, float *packTwiddleTable) {
	if (count != 1) {
		float *tail = &data[2 * count - 2];
		uint quarter = count >> 2;
		const float *twiddle;
		float *head = data;
		// The step counter is signed: a quarter of 0 runs the body once, as in the original.
		int remainingSteps;

		if (direction < 0) {
			if (count != 2) {
				double sumImag = (double)data[3] + (double)tail[1];
				double difference = (double)data[2] - (double)tail[0];
				double product0 = difference * (double)packTwiddleTable[0];
				double product1 = sumImag * (double)packTwiddleTable[1];
				double rotatedReal = sumImag * (double)packTwiddleTable[0] - difference * (double)packTwiddleTable[1];

				data[2] = (float)(rotatedReal + (double)data[2]);
				tail[0] = (float)((double)tail[0] - rotatedReal);
				data[3] = (float)((double)data[3] - (product0 + product1));
				tail[1] = (float)((double)tail[1] - (product0 + product1));

				twiddle = packTwiddleTable + 2;
				head = data + 4;
				tail = &data[2 * count - 4];

				remainingSteps = (int)quarter - 1;
				if (remainingSteps != 0) {
					do {
						double realDifference = (double)head[0] - (double)tail[0];
						double nextRealDifference = (double)head[2] - (double)tail[-2];
						double nextImagSum = (double)head[3] + (double)tail[-1];
						double imagSum = (double)head[1] + (double)tail[1];
						double nextRotatedReal = nextImagSum * (double)twiddle[2] - nextRealDifference * (double)twiddle[3];
						double rotatedRealA = imagSum * (double)twiddle[0] - realDifference * (double)twiddle[1];
						double rotatedImagA = realDifference * (double)twiddle[0] + imagSum * (double)twiddle[1];
						double nextRotatedImag = nextImagSum * (double)twiddle[3] + nextRealDifference * (double)twiddle[2];

						head[0] = (float)(rotatedRealA + (double)head[0]);
						tail[0] = (float)((double)tail[0] - rotatedRealA);
						head[2] = (float)(nextRotatedReal + (double)head[2]);
						tail[-2] = (float)((double)tail[-2] - nextRotatedReal);
						head[1] = (float)((double)head[1] - rotatedImagA);
						tail[1] = (float)((double)tail[1] - rotatedImagA);
						head[3] = (float)((double)head[3] - nextRotatedImag);
						tail[-1] = (float)((double)tail[-1] - nextRotatedImag);
						tail -= 4;
						head += 4;
						twiddle += 4;
					} while (--remainingSteps > 0);
				}

				return head;
			}

			return data;
		}

		if (count != 2) {
			double sumImag = (double)data[3] + (double)tail[1];
			double difference = (double)data[2] - (double)tail[0];
			double product0 = difference * (double)packTwiddleTable[0];
			double product1 = sumImag * (double)packTwiddleTable[1];
			double rotatedReal = sumImag * (double)packTwiddleTable[0] + difference * (double)packTwiddleTable[1];
			double headImag = product1 - product0 - (double)data[3];
			double tailImag = product1 - product0 - (double)tail[1];

			data[3] = (float)tailImag;
			tail[1] = (float)headImag;
			{
				double newTailReal = (double)data[2] - rotatedReal;
				double newHeadReal = rotatedReal + (double)tail[0];

				data[2] = (float)newHeadReal;
				tail[0] = (float)newTailReal;
			}

			twiddle = packTwiddleTable + 2;
			head = data + 4;
			tail = &data[2 * count - 4];

			remainingSteps = (int)quarter - 1;
			if (remainingSteps != 0) {
				do {
					double realDifference = (double)head[0] - (double)tail[0];
					double nextRealDifference = (double)head[2] - (double)tail[-2];
					double nextImagSum = (double)head[3] + (double)tail[-1];
					double imagSum = (double)head[1] + (double)tail[1];
					double nextRotatedReal = nextImagSum * (double)twiddle[2] + nextRealDifference * (double)twiddle[3];
					double rotatedRealA = imagSum * (double)twiddle[0] + realDifference * (double)twiddle[1];
					double rotatedImagA = imagSum * (double)twiddle[1] - realDifference * (double)twiddle[0];
					double nextRotatedImag = nextImagSum * (double)twiddle[3] - nextRealDifference * (double)twiddle[2];

					{
						double newHead0 = rotatedRealA + (double)tail[0];
						double newTail0 = (double)head[0] - rotatedRealA;
						double newHead2 = nextRotatedReal + (double)tail[-2];
						double newTail2 = (double)head[2] - nextRotatedReal;
						double newTail1 = rotatedImagA - (double)tail[1];
						double newHead1 = rotatedImagA - (double)head[1];
						double newTail3 = nextRotatedImag - (double)tail[-1];
						double newHead3 = nextRotatedImag - (double)head[3];

						head[0] = (float)newHead0;
						tail[0] = (float)newTail0;
						head[2] = (float)newHead2;
						tail[1] = (float)newHead1;
						tail[-1] = (float)newHead3;
						tail[-2] = (float)newTail2;
						head[3] = (float)newTail3;
						head[1] = (float)newTail1;
					}

					tail -= 4;
					head += 4;
					twiddle += 4;
				} while (--remainingSteps > 0);
			}
		}

		tail[1] = -tail[1];
		return head;
	}

	return data;
}

// The twiddle table of the radix 4 stages of 2^order points: for the points i = 1 to 2^order / 4 - 1,
// six floats
// (cos a, -sin a, cos 2a, -sin 2a, cos 3a, -sin 3a), a = i * 2 pi / 2^order. It starts two floats into
// its array.
const float *radix4Table(int order) {
	if (!gTables.radix4Ready[order]) {
		float *table = gTables.radix4[order] + 2;
		int point = 1;
		const int size = 1 << order;
		const double step = 6.283185307179586 / (double)size;
		if ((size >> 2) > 1) {
			const int limit = size >> 2;
			float *entry = table + 6;
			do {
				const double angle = (double)point * step;
				entry[0] = (float)cos(angle);
				const double doubled = angle * 2.0;
				entry[1] = (float)(0.0 - sin(angle));
				const double doubledCosine = cos(doubled);
				const double doubledSine = 0.0 - sin(doubled);
				const double tripled = angle * 3.0;
				entry[3] = (float)doubledSine;
				entry[2] = (float)doubledCosine;
				entry[5] = (float)(0.0 - sin(tripled));
				entry[4] = (float)cos(tripled);
				point++;
				entry += 6;
			} while (point < limit);
		}

		gTables.radix4Ready[order] = true;
	}

	return gTables.radix4[order];
}

// The pairs (cos(k pi / 2^order) / 2, (1 - sin(k pi / 2^order)) / 2) for k = 1 to 2^(order - 1)
const float *realPackTable(int order) {
	if (!gTables.realPackReady[order]) {
		float *table = gTables.realPack[order];
		const int pairCount = (1 << order) >> 1;
		const double step = 3.141592653589793 / (double)(1 << order);
		for (int index = 0; index < pairCount;) {
			const int slot = 2 * index;
			index++;
			const double angle = (double)index * step;
			table[slot] = (float)(cos(angle) * 0.5);
			table[slot + 1] = (float)(0.5 - sin(angle) * 0.5);
		}

		gTables.realPackReady[order] = true;
	}

	return gTables.realPack[order];
}

// The pairs (cos(k 2 pi / 2^order), -sin(k 2 pi / 2^order)) for k = 0 to 2^(order - 1) - 1
const float *ccsPackTable(int order) {
	if (!gTables.ccsPackReady[order]) {
		float *table = gTables.ccsPack[order];
		const int size = 1 << order;
		const int pairCount = size >> 1;
		const double step = 6.283185307179586 / (double)size;
		for (int index = 0; index < pairCount; index++) {
			const double angle = (double)index * step;
			table[2 * index] = (float)cos(angle);
			table[2 * index + 1] = (float)(0.0 - sin(angle));
		}

		gTables.ccsPackReady[order] = true;
	}

	return gTables.ccsPack[order];
}

// Over the blocks 1 to 2^(order - 2) - 1 it lists, as pairs (4 i, 4 j), the blocks i < j = i with its
// bits turned
// around, then a 0 that ends the pairs, then (at the end of the table, in descending block order) the 4
// i of the
// blocks that are their own reversal, and a last 0.
const int *bitReverseTable(int order) {
	if (!gTables.bitReverseReady[order]) {
		int *table = gTables.bitReverse[order];
		int pairSlot = 0;
		int reversed = 0;
		const int blockCount = 1 << (order - 2);
		int selfSlot = blockCount - 1;
		if (blockCount > 1) {
			int offset = 4;
			int block = 1;
			do {
				int bit;
				for (bit = blockCount >> 1; bit <= reversed; bit >>= 1) {
					reversed -= bit;
					bit >>= 1;
					if (bit > reversed)
						break;

					reversed -= bit;
				}

				reversed += bit;
				if (block < reversed) {
					table[pairSlot] = offset;
					table[pairSlot + 1] = 4 * reversed;
					pairSlot += 2;
				} else if (block == reversed) {
					table[selfSlot--] = offset;
				}

				block++;
				offset += 4;
			} while (block < blockCount);
		}

		table[pairSlot] = 0;
		table[blockCount] = 0;
		gTables.bitReverseReady[order] = true;
	}

	return gTables.bitReverse[order];
}

void swapFloats(float *a, float *b, int count) {
	for (int i = 0; i < count; i++)
		SWAP(a[i], b[i]);
}

// The points are pairs of floats, the table holds float positions and the second half starts 2^order
// floats on
void bitReversePermute(float *data, int order, const int *pairTable) {
	const int count = 1 << order;
	if (count < 4)
		return;

	float *mid = data + count;
	const int *cursor = pairTable + 2;
	int first = pairTable[0];
	int second = pairTable[1];

	while (first > 0) {
		swapFloats(data + first, data + second, 2);
		swapFloats(mid + first + 2, mid + second + 2, 2);
		swapFloats(data + first + 2, mid + second, 2);
		swapFloats(data + second + 2, mid + first, 2);
		first = cursor[0];
		second = cursor[1];
		cursor += 2;
	}

	do {
		swapFloats(data + first + 2, mid + first, 2);
		first = cursor[-1];
		cursor++;
	} while (first);
}

// The transform of `count` points of the order, data in the order of the bits turned around
void complexFft(float *data, int count, bool positive, const float *twiddleTable) {
	if (count <= 2) {
		if (count == 2) {
			const double sum = data[2] + data[0];
			data[2] = data[0] - data[2];
			data[0] = (float)sum;
			const double imaginarySum = data[3] + data[1];
			data[3] = data[1] - data[3];
			data[1] = (float)imaginarySum;
		}
	} else if (positive) {
		radix4Positive(data, count, twiddleTable + 2);
	} else {
		radix4Negative(data, count, twiddleTable + 2);
	}
}

} // End of anonymous namespace

// The forward transform of a real signal of 2^order floats, in place, which leaves 2^order + 2 floats:
// the half
// spectrum from the bin 0 to the bin 2^(order - 1) as pairs of real and imaginary parts
void qdm2RealFft(float *data, int order) {
	const int complexOrder = order - 1;
	const int complexCount = 1 << complexOrder;
	const int *bitRevPairs = nullptr;
	const float *radix4Twiddle = nullptr;
	const float *packTwiddle = nullptr;

	if (complexOrder > 0) {
		radix4Twiddle = radix4Table(complexOrder);
		packTwiddle = realPackTable(complexOrder);
		bitRevPairs = bitReverseTable(complexOrder);
		bitReversePermute(data, complexOrder, bitRevPairs);
		complexFft(data, complexCount, true, radix4Twiddle);
	}

	const double nyquist = (double)data[0] - (double)data[1];
	data[0] = data[1] + data[0];
	data[1] = 0.0f;
	realPackPass(data, (uint)complexCount, 1, const_cast<float *>(packTwiddle));
	const int count = 1 << order;
	data[count + 1] = 0.0f;
	data[count] = (float)nyquist;
}

// The inverse transform of a half spectrum of 2^order + 2 floats into 2^order real samples, in place,
// without the
// division by the number of samples
void qdm2CcsFft(float *data, int order) {
	const int complexOrder = order - 1;
	const int count = 1 << order;
	const double difference = (double)data[0] - (double)data[count];
	const double sum = (double)data[count] + (double)data[0];

	if (complexOrder > 0) {
		const float *radix4Twiddle = radix4Table(complexOrder);
		const float *ccsPackTwiddle = ccsPackTable(order);
		const int *bitRevPairs = bitReverseTable(complexOrder);
		ccsPackPass(data, complexOrder, false, ccsPackTwiddle);
		data[1] = (float)difference;
		data[0] = (float)sum;
		bitReversePermute(data, complexOrder, bitRevPairs);
		complexFft(data, 1 << complexOrder, false, radix4Twiddle);
	} else {
		data[0] = (float)sum;
		data[1] = (float)difference;
	}
}

} // End of namespace QuickTimeModern
