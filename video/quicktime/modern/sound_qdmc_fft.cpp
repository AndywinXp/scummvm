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

#include "common/scummsys.h"
#include "common/util.h"

#include "video/quicktime/modern/sound_qdmc_fft.h"


namespace QuickTimeModern {

namespace {

const double kPi = 3.141592653589793;
const double kSqrtHalf = (double)0.70710677f;

inline double d(float value) {
	return (double)value;
}

void transform2(float *p) {
	const double sumIm = d(p[1]) + d(p[3]);
	const double differenceRe = d(p[0]) - d(p[2]);
	const double differenceIm = d(p[1]) - d(p[3]);

	p[0] = (float)(d(p[0]) + d(p[2]));
	p[1] = (float)sumIm;
	p[2] = (float)differenceRe;
	p[3] = (float)differenceIm;
}

// A transform of four numbers, which come out in the order of their bits turned around
void transform4(float *p) {
	const double sum02Re = d(p[0]) + d(p[4]);
	const double sum02Im = d(p[1]) + d(p[5]);
	const double sum13Re = d(p[2]) + d(p[6]);
	const double sum13Im = d(p[3]) + d(p[7]);
	const double difference02Re = d(p[0]) - d(p[4]);
	const double difference02Im = d(p[1]) - d(p[5]);
	const double difference13Re = d(p[2]) - d(p[6]);
	const double difference13Im = d(p[3]) - d(p[7]);

	p[0] = (float)(sum02Re + sum13Re);
	p[1] = (float)(sum02Im + sum13Im);
	p[2] = (float)(sum02Re - sum13Re);
	p[3] = (float)(sum02Im - sum13Im);
	p[4] = (float)(difference02Re - difference13Im);
	p[5] = (float)(difference13Re + difference02Im);
	p[6] = (float)(difference13Im + difference02Re);
	p[7] = (float)(difference02Im - difference13Re);
}

} // End of anonymous namespace

void QdmcTransform::setOrder(int order) {
	_order = order;
	_points = 1 << (order - 1);

	const int half = _points / 2;
	const double angle = 2.0 * kPi / _points;
	const double cosOne = cos(angle);
	const double negSinOne = -sin(angle);
	const double cosThree = cos(angle * 3.0);
	const double negSinThree = -sin(angle * 3.0);

	// The rotations of the stages come from a recurrence, one step of the angle and one of three
	// steps at a time
	_rotations.resize(4 * ((_points - 2 + 3) / 4));
	double cosK = cosOne;
	double negSinK = negSinOne;
	double cos3K = cosThree;
	double negSin3K = negSinThree;
	for (uint i = 0; i + 3 < _rotations.size(); i += 4) {
		_rotations[i] = (float)cosK;
		_rotations[i + 1] = (float)negSinK;
		_rotations[i + 2] = (float)cos3K;
		_rotations[i + 3] = (float)negSin3K;

		const double nextCos3K = cos3K * cosThree - negSinThree * negSin3K;
		const double carry = cos3K * negSinThree;
		const double nextCosK = cosOne * cosK - negSinOne * negSinK;
		negSinK = cosOne * negSinK + negSinOne * cosK;
		cosK = nextCosK;
		negSin3K = cosThree * negSin3K + carry;
		cos3K = nextCos3K;
	}

	const double halfAngle = kPi / _points;
	_packRotations.resize(2 * half);
	for (int k = 0; k < half; k++) {
		_packRotations[2 * k] = (float)cos(k * halfAngle);
		_packRotations[2 * k + 1] = (float)-sin(k * halfAngle);
	}

	// The bins come out with the bits of their number turned around
	_reversed.resize(_points);
	for (int i = 0; i < _points; i++) {
		int reversed = 0;
		for (int bit = 0; bit < order - 1; bit++)
			reversed |= ((i >> bit) & 1) << (order - 2 - bit);

		_reversed[i] = (uint16)reversed;
	}
}

void QdmcTransform::inverse(float *data) const {
	const int samples = 1 << _order;
	const double sum = d(data[0]) + d(data[samples]);
	const double difference = d(data[0]) - d(data[samples]);

	pack(data);
	data[1] = (float)difference;
	data[0] = (float)sum;
	splitRadix(data, _points, 4);
	reorder(data);
}

// Turn the half spectrum of a real signal into the spectrum of the complex signal of half its
// length
void QdmcTransform::pack(float *data) const {
	const int half = _points / 2;
	const float *rotation = _packRotations.data();

	for (int low = 1, high = _points - 1; low < half; low++, high--) {
		const double differenceRe = d(data[2 * low]) - d(data[2 * high]);
		const double sumIm = d(data[2 * low + 1]) + d(data[2 * high + 1]);
		const double rotated = d(rotation[2 * low]) * differenceRe + d(rotation[2 * low + 1]) * sumIm;
		const double sumRe = d(data[2 * high]) + d(data[2 * low]);
		const double negDifferenceIm = -(d(data[2 * low + 1]) - d(data[2 * high + 1]));
		const double crossRe = differenceRe * d(rotation[2 * low + 1]);
		const double crossIm = sumIm * d(rotation[2 * low]);

		data[2 * low + 1] = (float)(d(data[2 * low + 1]) - d(data[2 * high + 1]) + rotated);
		data[2 * high + 1] = (float)(rotated + negDifferenceIm);
		data[2 * low] = (float)(sumRe + (crossRe - crossIm));
		data[2 * high] = (float)(sumRe - (crossRe - crossIm));
	}

	const double middleRe = 2.0 * d(data[2 * half]);
	const double middleIm = d(data[2 * half + 1]) * -2.0;
	data[2 * half] = (float)middleRe;
	data[2 * half + 1] = (float)middleIm;
}

// A block of points splits into the half that is transformed again and two quarters. The step is
// the distance in the rotations of the bins of the block.
void QdmcTransform::splitRadix(float *data, int points, int step) const {
	if (points == 2) {
		transform2(data);
		return;
	}

	if (points == 4) {
		transform4(data);
		return;
	}

	butterflies(data, points, step);
	splitRadix(data, points / 2, step * 2);
	splitRadix(data + points, points / 4, step * 4);
	splitRadix(data + points + points / 2, points / 4, step * 4);
}

// The butterflies that join the four quarters of a block. The bins j and a quarter minus j of the
// first quarter share their rotations.
void QdmcTransform::butterflies(float *data, int points, int step) const {
	const int quarter = points / 4;
	const int stride = 2 * quarter;     // From a quarter to the next, in floats
	const float *rotations = _rotations.data();

	for (int j = 0; j <= quarter / 2; j++) {
		float *p = data + 2 * j;
		float *mirror = data + 2 * (quarter - j);
		for (int pass = 0; pass < 2; pass++) {
			float *q = pass ? mirror : p;
			if (pass && (j == 0 || j == quarter / 2))
				break;

			const double sum02Im = d(q[1]) + d(q[2 * stride + 1]);
			const double sum13Re = d(q[stride]) + d(q[3 * stride]);
			const double sum13Im = d(q[stride + 1]) + d(q[3 * stride + 1]);
			const double differenceRe = d(q[0]) - d(q[2 * stride]);
			const double differenceIm = d(q[1]) - d(q[2 * stride + 1]);
			const double difference13Re = d(q[stride]) - d(q[3 * stride]);
			const double difference13Im = d(q[stride + 1]) - d(q[3 * stride + 1]);

			q[0] = (float)(d(q[0]) + d(q[2 * stride]));
			q[1] = (float)sum02Im;
			q[stride] = (float)sum13Re;
			q[stride + 1] = (float)sum13Im;

			const double e = differenceIm - difference13Re;
			const double f = difference13Im + differenceRe;
			const double u = differenceRe - difference13Im;
			const double v = difference13Re + differenceIm;

			if (j == 0) {
				q[3 * stride + 1] = (float)e;
				q[3 * stride] = (float)f;
				q[2 * stride + 1] = (float)v;
				q[2 * stride] = (float)u;
			} else if (j == quarter / 2) {
				// The rotation is an eighth of a turn
				q[3 * stride + 1] = (float)((e - f) * -kSqrtHalf);
				q[3 * stride] = (float)((f + e) * -kSqrtHalf);
				q[2 * stride] = (float)((u - v) * kSqrtHalf);
				q[2 * stride + 1] = (float)((u + v) * kSqrtHalf);
			} else {
				const float *w = rotations + (step - 2) + (j - 1) * step;
				if (!pass) {
					q[3 * stride + 1] = (float)(e * d(w[0]) - f * d(w[1]));
					q[3 * stride] = (float)(e * d(w[1]) + f * d(w[0]));
					q[2 * stride] = (float)(v * d(w[-1]) + u * d(w[-2]));
					q[2 * stride + 1] = (float)(v * d(w[-2]) - u * d(w[-1]));
				} else {
					q[3 * stride] = (float)(e * d(w[0]) + f * d(w[1]));
					q[3 * stride + 1] = (float)(e * d(w[1]) - f * d(w[0]));
					q[2 * stride + 1] = (float)(u * d(w[-2]) - v * d(w[-1]));
					q[2 * stride] = (float)(-(v * d(w[-2]) + u * d(w[-1])));
				}
			}
		}
	}
}

void QdmcTransform::reorder(float *data) const {
	for (int i = 0; i < _points; i++) {
		const int other = _reversed[i];
		if (i < other) {
			SWAP(data[2 * i], data[2 * other]);
			SWAP(data[2 * i + 1], data[2 * other + 1]);
		}
	}
}

} // End of namespace QuickTimeModern
