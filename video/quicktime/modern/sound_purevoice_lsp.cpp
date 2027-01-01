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

// The line spectrum of a voice is ten numbers between 0 and 1 that rise; with no voice they are at
// even steps of this size
const float kLspStep = 0.0909090936f;
const float kLspGap = 0.0199999996f;

// A rate that has a codebook for its line spectrum (the eighth rate only says if every number is
// above or below its place)
const bool kLspHasCodebook[5] = {true, false, true, true, true};

float cosineOf(float lsp) {
	const int index = (int)(int64)(d(lsp) * d(256.0f)) % 512;
	return kPureVoiceCosine[index < 0 ? -index : index];
}

// Multiply a polynomial whose coefficients read the same both ways by a polynomial of three terms
// that does so too. Only the first half of the product is worked out; the rest is the same turned
// around. The polynomial of an odd length keeps its middle term.
int multiplySymmetric(const float *factor, float *poly, int length, bool middle) {
	float product[16];
	const int total = length + 3;
	const int half = total / 2;

	for (int n = 0; n < 3 && n < length; n++) {
		product[n] = 0.0f;
		for (int k = 0; k <= n; k++)
			product[n] = (float)(d(factor[k]) * d(poly[n - k]) + d(product[n]));
	}

	for (int n = 3; n < half; n++) {
		product[n] = 0.0f;
		for (int k = 0; k < 3; k++)
			product[n] = (float)(d(factor[k]) * d(poly[n - k]) + d(product[n]));
	}

	const int pairs = (total - 1) / 2;
	for (int n = 0; n < pairs; n++) {
		poly[n] = product[n];
		poly[total - 2 - n] = product[n];
	}

	if (middle)
		poly[pairs] = product[pairs];

	return total - 1;
}

// The polynomials of the even and of the odd numbers of a line spectrum of ten numbers
void buildPolynomials(const float *lsp, float *evenPoly, float *oddPoly) {
	float factor[3] = {1.0f, 0.0f, 1.0f};
	float poly[16];
	int length = 2;
	poly[0] = 1.0f;
	poly[1] = 1.0f;

	for (int i = 0; i < 5; i++) {
		factor[1] = (float)(d(cosineOf(lsp[2 * i])) * -2.0);
		length = multiplySymmetric(factor, poly, length, false);
	}

	for (int k = 0; k < 5; k++)
		evenPoly[1 + k] = poly[1 + k];

	length = 3;
	poly[0] = 1.0f;
	poly[2] = 1.0f;
	poly[1] = (float)(d(cosineOf(lsp[1])) * -2.0);

	for (int i = 0; i < 4; i++) {
		factor[1] = (float)(d(cosineOf(lsp[3 + 2 * i])) * -2.0);
		length = multiplySymmetric(factor, poly, length, true);
	}

	for (int k = 0; k < 5; k++)
		oddPoly[1 + k] = (float)(d(poly[1 + k]) - d(poly[k]));
}

} // End of anonymous namespace

// The coefficients of the synthesis filter for a line spectrum of ten numbers
void PureVoiceDecoder::lspToLpc(const float *lsp, float *lpc) {
	float evenPoly[12];
	float oddPoly[12];
	buildPolynomials(lsp, evenPoly, oddPoly);

	for (int k = 0; k < 5; k++) {
		lpc[k] = (float)((d(oddPoly[k + 1]) + d(evenPoly[k + 1])) * -0.5);
		lpc[9 - k] = (float)((d(evenPoly[k + 1]) - d(oddPoly[k + 1])) * -0.5);
	}
}

// The line spectrum of a frame. The rates that have a codebook take the pairs of numbers of five
// stages, each a step from the number before; the eighth rate only knows whether every number is
// above or below the place that it would have at even steps, and moves from where it was.
void PureVoiceDecoder::decodeLsp(int rate, float *lsp) {
	const float *stages[5] = {kPureVoiceLspStage0, kPureVoiceLspStage1, kPureVoiceLspStage2, kPureVoiceLspStage3, kPureVoiceLspStage4};
	const int *indices = _frame.lsp;
	double spacing = d(kLspStep);

	if (kLspHasCodebook[rate]) {
		for (int i = 0; i < 5; i++) {
			const float *table = stages[i];
			if (i)
				lsp[2 * i] = (float)(d(table[2 * indices[i]]) + d(lsp[2 * i - 1]));
			else
				lsp[0] = table[2 * indices[0]];

			lsp[2 * i + 1] = (float)(d(lsp[2 * i]) + d(table[2 * indices[i] + 1]));
		}

		for (int j = 0; j < 10; j++) {
			_lspSmoothing[j] = (float)(d(lsp[j]) - spacing);
			spacing = spacing - d(-kLspStep);
		}
	} else {
		for (int j = 0; j < 10; j++) {
			const double fixed = indices[j] == 1 ? d(kLspGap) : d(-kLspGap);
			const double weight = fixed + d(_lspSmoothing[j]) * d(0.90625f);
			lsp[j] = (float)weight;
			_lspSmoothing[j] = (float)weight;
			lsp[j] = (float)(d(lsp[j]) + spacing);
			spacing = spacing - d(-kLspStep);
		}
	}

	if (rate != kRateEighth)
		return;

	// Keep the numbers apart and inside the range, and move only part of the way from the numbers
	// of the frame before
	if (d(lsp[0]) < d(kLspGap))
		lsp[0] = kLspGap;

	for (int j = 1; j < 10; j++) {
		if (d(lsp[j]) - d(lsp[j - 1]) < d(kLspGap))
			lsp[j] = (float)(d(lsp[j - 1]) - d(-kLspGap));
	}

	if (d(lsp[9]) > 0.9800000004470348)
		lsp[9] = 0.980000019f;

	for (int j = 8; j >= 0; j--) {
		if (d(lsp[j + 1]) - d(lsp[j]) < d(kLspGap))
			lsp[j] = (float)(d(lsp[j + 1]) - d(kLspGap));
	}

	const double weight = _eighthRates >= 10 ? d(0.899999976f) : d(0.125f);
	for (int j = 0; j < 10; j++) {
		const double previousPart = d(_lastLsp[j]) * weight;
		const double currentPart = d(lsp[j]) * (1.0 - weight);
		lsp[j] = (float)(previousPart + currentPart);
	}
}

// Whether the codebook numbers of a frame cannot be a voice: the top number out of its range, or
// two numbers four (three at the quarter rate) places apart too near each other.
bool PureVoiceDecoder::lspIsLost(int rate) const {
	if (rate != kRateQuarter && rate != kRateHalf && rate != kRateFull)
		return false;

	const float *stages[5] = {kPureVoiceLspStage0, kPureVoiceLspStage1, kPureVoiceLspStage2, kPureVoiceLspStage3, kPureVoiceLspStage4};
	float lsp[10];
	for (int i = 0; i < 5; i++) {
		const float *table = stages[i];
		if (i)
			lsp[2 * i] = (float)(d(table[2 * _frame.lsp[i]]) + d(lsp[2 * i - 1]));
		else
			lsp[0] = table[2 * _frame.lsp[0]];

		lsp[2 * i + 1] = (float)(d(table[2 * _frame.lsp[i] + 1]) + d(lsp[2 * i]));
	}

	const bool quarter = rate == kRateQuarter;
	const double low = quarter ? 0.7 : 0.66;
	const double high = quarter ? 0.97 : 0.985;
	const int distance = quarter ? 3 : 4;
	const double closest = quarter ? 0.08 : 0.0931;
	if (d(lsp[9]) > low && d(lsp[9]) < high) {
		for (int k = distance; k < 10; k++) {
			if (fabs(d(lsp[k]) - d(lsp[k - distance])) < closest)
				return true;
		}

		return false;
	}

	return true;
}

// The sets of coefficients for the pitch subframes of a frame, from the line spectrum that came
// before and the one of the frame: the spectrum moves from one to the other in as many steps as the
// frame has subframes
void PureVoiceDecoder::interpolateLsp(int rate, const float *lsp, float lpc[][10]) const {
	static const int kSteps[5] = {2, 1, 4, 4, 4};
	const int steps = kSteps[rate];
	const double stepWeight = 1.0 / (double)steps;
	const float stepWeightFloat = (float)stepWeight;
	float weight = (float)(0.125 - stepWeight * -0.5);

	for (int step = 0; step < steps; step++) {
		if (d(weight) > 1.0)
			weight = 1.0f;

		float interpolated[10];
		for (int j = 0; j < 10; j++)
			interpolated[j] = (float)(d(lsp[j]) * d(weight) + d(_lastLsp[j]) * (d(1.0f) - d(weight)));

		lspToLpc(interpolated, lpc[step]);
		double expansion = d(1.0f);
		for (int j = 0; j < 10; j++) {
			expansion = expansion * d(0.98830003f);
			lpc[step][j] = (float)(d(lpc[step][j]) * expansion);
		}

		weight = (float)(d(stepWeightFloat) + d(weight));
	}
}

} // End of namespace QuickTimeModern
