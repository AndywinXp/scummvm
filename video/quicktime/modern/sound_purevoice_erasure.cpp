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

#include "common/util.h"

#include "video/quicktime/modern/sound_purevoice.h"
#include "video/quicktime/modern/sound_purevoice_tables.h"

namespace QuickTimeModern {

namespace {

inline double d(float value) {
	return (double)value;
}

const float kLspStep = 0.0909090936f;
const float kLspGap = 0.0199999996f;

} // End of anonymous namespace

// A frame that is lost is made up from the ones before it: the line spectrum goes back towards even
// steps, the pitch goes on with a gain that is held lower at every frame lost in a row, and the
// codebook gives pulses of the gain that comes from the last one, which fades
void PureVoiceDecoder::concealFrame(float *output, float *lsp, float lpc[][10], Pitch &pitch, Excitation *excitations) {
	for (int i = 0; i < 10; i++) {
		const double smoothed = d(kPureVoiceErasureLspDecay[_erasures]) * d(_lspSmoothing[0]);
		lsp[i] = (float)smoothed;
		const double scaled = d(lsp[i]) * 0.90625;
		_lspSmoothing[0] = (float)smoothed;
		lsp[i] = (float)(scaled - (double)(i + 1) * d(-kLspStep));
	}

	if (d(lsp[0]) < d(kLspGap))
		lsp[0] = kLspGap;

	// The position moves to the next gap only after a correction, so a gap that is fine is tested
	// again
	int position = 1;
	for (int test = 0; test < 9; test++) {
		if (d(lsp[position]) - d(lsp[position - 1]) < d(kLspGap)) {
			lsp[position] = (float)(d(lsp[position - 1]) - d(-kLspGap));
			position++;
		}
	}

	if (d(lsp[9]) > 0.9800000004470348)
		lsp[9] = 0.980000019f;

	position = 9;
	for (int test = 0; test < 9; test++) {
		if (d(lsp[position]) - d(lsp[position - 1]) < d(kLspGap)) {
			lsp[position - 1] = (float)(d(lsp[position]) - d(kLspGap));
			position--;
		}
	}

	for (int i = 0; i < 10; i++)
		lsp[i] = (float)(d(lsp[i]) * 0.125 - d(_lastLsp[i]) * -0.875);

	lspToLpc(lsp, lpc[0]);
	double expansion = d(1.0f);
	for (int i = 0; i < 10; i++) {
		expansion = expansion * d(0.98830003f);
		lpc[0][i] = (float)(expansion * d(lpc[0][i]));
	}

	pitch.mode = _lastPitchMode;
	pitch.gain = _lastPitchGain;
	pitch.lag = _lastPitchLag;
	// The pulses start from a place that the generator of the noise gives, which starts over at
	// every frame that is lost
	excitations[0].index = 259 & 0x7f;

	const float gainLimit = kPureVoiceErasurePitchGain[_erasures];
	if (d(_lastPitchGain) > d(gainLimit))
		pitch.gain = gainLimit;

	if (_previousRate != kRateEighth || _gainIndexHistory[0] >= 14) {
		if (_erasures >= 3)
			_gainIndexHistory[0] = _gainIndexHistory[0] - 2 * _erasures;
		else
			_gainIndexHistory[0] = _gainIndexHistory[0] - _erasures;
	}

	if (_gainIndexHistory[0] < 0)
		_gainIndexHistory[0] = 0;

	excitations[0].gain = kPureVoiceGainOfDecibel[_gainIndexHistory[0]];
	const float average = (float)((d(kPureVoiceGainOfDecibel[_gainIndexHistory[0]]) + d(_lastGain)) * 0.5);

	for (int block = 0; block < 4; block++) {
		excitations[block].gain = (float)(((double)(3 - block) * d(_lastGain) + ((double)block - -1.0) * d(average)) * 0.25);
		synthesize(kRateFull, lpc[0], pitch, excitations, output + 40 * block, 40, 1, 1);
		excitations[0].index = (excitations[0].index - 40) & 0x7f;
	}

	_lastGain = excitations[0].gain;
	_erasures = MIN(_erasures + 1, 3);
}

} // End of namespace QuickTimeModern
