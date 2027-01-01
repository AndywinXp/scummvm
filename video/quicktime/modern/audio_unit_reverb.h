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

#ifndef VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_REVERB_H
#define VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_REVERB_H

#include "common/array.h"

#include "video/quicktime/modern/audio_unit.h"

namespace QuickTimeModern {

/**
 * The first 3000 prime numbers, which give the lengths of the delay lines of the reverb.
 */
class PrimeTable {
public:
	enum {
		kCount = 3000,
		kSieveSize = 44100
	};

	PrimeTable();

	/**
	 * @return the prime that is nearest to the value; the lower one when the two are as near;
	 * the largest of the table for a value above it
	 */
	int32 nearestPrime(int32 value) const;

private:
	Common::Array<int32> _primes;
};

/**
 * A reverb of 4, 8 or 12 delay lines of prime lengths that feed each other through a matrix.
 * It adds its output to the block that it is given.
 */
class MatrixReverb {
public:
	enum {
		kMaxLines = 12,
		kEchoTaps = 8,
		kEchoLength = 4096
	};

	MatrixReverb(float sampleRate, int32 lineCount);

	/**
	 * Change the sample rate. Only the taps of the echo follow it; the lines keep the lengths that
	 * they were made with.
	 */
	void setSampleRate(float rate);

	/**
	 * @param input   Interleaved stereo.
	 * @param output  Interleaved stereo; what the reverb makes is added to it.
	 */
	void process(const float *input, float *output, uint32 frames);

private:
	void allocateLineBuffers(int32 lines);
	void computeEchoTaps();
	void setCoefficients();
	void computeDelayLengths();

	double decayTime() const;
	double lineGain(int32 delayLength) const;

	float _coefficients[6];
	float _sampleRate;
	int32 _delayLengths[kMaxLines];
	int32 _lineCount;
	int32 _lineLength;
	int32 _lineMask;
	Common::Array<float> _lineBuffers[kMaxLines];
	int32 _readPositions[kMaxLines];
	int32 _writePosition;
	Common::Array<float> _echoBuffer;
	int32 _echoMask;
	int32 _echoTaps[kEchoTaps];
};

/**
 * The reverb as a unit of the graph, with its input and output of two channels.
 */
class AudioMatrixReverb : public AudioEffectUnit {
public:
	AudioMatrixReverb();
	~AudioMatrixReverb() override;

protected:
	int32 convertInput(const float *input, float *output, uint32 frames, uint32 channels) override;

private:
	MatrixReverb *_reverb;
};

} // End of namespace QuickTimeModern

#endif
