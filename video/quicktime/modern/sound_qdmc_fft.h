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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_QDMC_FFT_H
#define VIDEO_QUICKTIME_MODERN_SOUND_QDMC_FFT_H

#include "common/array.h"

namespace QuickTimeModern {

/**
 * The transform from the spectrum of a real signal back to its samples that
 * the QDMC blocks go through, without scaling.
 *
 * The spectrum is given as a half spectrum of complex numbers, a real and an
 * imaginary float each, from the bin 0 to the bin of the sample count over
 * two; the imaginary parts of those two bins are not used. The samples come out
 * in the first floats, and the two floats after them are left alone.
 *
 * The transform is a split radix decimation in frequency, with every product
 * and sum worked out in double precision and rounded to a float when it is
 * stored, as the decoder of the format did. That rounding is part of the sound.
 */
class QdmcTransform {
public:
	QdmcTransform() : _order(0), _points(0) {}

	/**
	 * @param order  The base 2 logarithm of the number of samples, 4 and above.
	 */
	void setOrder(int order);

	int order() const { return _order; }

	/** Transform sampleCount + 2 floats. */
	void inverse(float *data) const;

private:
	int _order;
	int _points;                          // Complex numbers of the transform, half of the samples
	Common::Array<float> _rotations;      // For the bin k: cos and -sin of k and then of 3k of the angle of the transform, from k = 1
	Common::Array<float> _packRotations;  // cos and -sin of k half of the angle, from k = 0
	Common::Array<uint16> _reversed;

	void pack(float *data) const;
	void splitRadix(float *data, int points, int step) const;
	void butterflies(float *data, int points, int step) const;
	void reorder(float *data) const;
};

} // End of namespace QuickTimeModern

#endif
