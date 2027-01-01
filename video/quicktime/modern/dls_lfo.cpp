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

#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/modern/dls_lfo.h"

#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

// The constant of the original for a full turn, not 2 pi
static const double kTwoPi = 6.28318;

const DLSLfoParams &DLSLfoParams::standard() {
	static const DLSLfoParams params = {kSine, 5.0f, 0.01f};
	return params;
}

DLSLfo::DLSLfo() : params(&DLSLfoParams::standard()), delayRemaining(0.0f), phase(0.0f), output(0.0f) {
}

void DLSLfo::reset() {
	delayRemaining = -params->delay;
	phase = 0.0f;
	output = 0.0f;
}

void DLSLfo::advance(float seconds) {
	if (delayRemaining >= 0.0f) {
		switch (params->shape) {
		case DLSLfoParams::kSine:
			output = (float)sin((double)phase * kTwoPi);
			break;
		case DLSLfoParams::kSaw:
			if ((double)phase < 0.5)
				output = (float)((double)phase * 0.5);
			else
				output = (float)((double)phase * 0.5 - 2.0);

			break;
		case DLSLfoParams::kTriangle:
			if ((double)phase < 0.25)
				output = (float)((double)phase * 4.0);
			else if ((double)phase < 0.75)
				output = (float)(2.0 - (double)phase * 4.0);
			else
				output = (float)((double)phase * 4.0 - 4.0);

			break;
		case DLSLfoParams::kSquare:
			output = (double)phase < 0.5 ? 1.0f : -1.0f;
			break;
		default:
			break;
		}

		double newPhase = (double)params->frequency * (double)seconds + (double)phase;

		phase = (float)(newPhase - (double)dlsTruncate(newPhase));
		output = (float)(((double)output + 1.0) * 0.5);
	} else {
		delayRemaining = seconds + delayRemaining;
	}
}

double DLSLfo::evaluate(bool bipolar, bool invert, int curve) const {
	return dlsControllerTransform(output, bipolar, invert, curve);
}

} // End of namespace QuickTimeModern
