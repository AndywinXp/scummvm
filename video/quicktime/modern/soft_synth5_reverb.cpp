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

#include "video/quicktime/modern/audio_unit_reverb.h"

#include "video/quicktime/modern/soft_synth5_reverb.h"

namespace QuickTimeModern {

namespace {

const int32 kReverbLineCount = 8;

class MatrixReverbEffect : public DLSEffectProcessor {
public:
	explicit MatrixReverbEffect(float sampleRate) : _reverb(sampleRate, kReverbLineCount) {}

	void setSampleRate(float rate) override { _reverb.setSampleRate(rate); }

	void process(const float *input, float *output, uint32 frames) override { _reverb.process(input, output, frames); }

private:
	MatrixReverb _reverb;
};

} // End of anonymous namespace

DLSEffectProcessor *makeMatrixReverbEffect(float sampleRate) {
	return new MatrixReverbEffect(sampleRate);
}

} // End of namespace QuickTimeModern
