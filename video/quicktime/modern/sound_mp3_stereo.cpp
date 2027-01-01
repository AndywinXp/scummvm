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

#include "video/quicktime/modern/sound_mp3_layer.h"

namespace QuickTimeModern {

namespace {

// 1 / sqrt(2), the factor of the middle/side stereo
const double kInverseSqrt2 = 0.7071067811865476;

// The factors of the left and the right channel of the intensity stereo of MPEG-1, by the intensity
// position 0 to 6
const float kIntensityLeftFactor[7] = {0.0f, 0.21132487f, 0.36602542f, 0.5f, 0.6339746f, 0.7886751f, 1.0f};
const float kIntensityRightFactor[7] = {1.0f, 0.7886751f, 0.6339746f, 0.5f, 0.36602542f, 0.21132487f, 0.0f};

// The ratios of the intensity stereo of MPEG-2: 2^(-k / 4) for an intensity scale of 0 and 2^(-k / 2)
// for an intensity scale of 1
const float kIntensityRatio[2][16] = {
	{1.0f, 0.8408964f, 0.70710677f, 0.59460354f, 0.5f, 0.4204482f, 0.35355338f, 0.29730177f, 0.25f, 0.2102241f, 0.17677669f, 0.14865088f, 0.125f,
		0.10511205f, 0.088388346f, 0.07432544f},
	{1.0f, 0.70710677f, 0.5f, 0.35355338f, 0.25f, 0.17677669f, 0.125f, 0.088388346f, 0.0625f, 0.044194173f, 0.03125f, 0.022097087f, 0.015625f,
		0.011048543f, 0.0078125f, 0.005524272f}
};

} // End of anonymous namespace

// The left and the right channel of a band of lines that is coded as middle and side
void Mp3LayerDecoder::midSideBand(float *left, float *right, int firstLine, int endLine) {
	for (int line = firstLine; line < endLine; line++) {
		const double sum = (double)right[line] + left[line];
		right[line] = (float)(((double)left[line] - right[line]) * kInverseSqrt2);
		left[line] = (float)(sum * kInverseSqrt2);
	}
}

// A position that the table of the intensity stereo of MPEG-1 does not have leaves the band as it is
void Mp3LayerDecoder::intensityBand(float *left, float *right, int firstLine, int endLine, int position, int scale) {
	if (_params.isMpeg1) {
		if (position <= 6) {
			for (int line = firstLine; line < endLine; line++) {
				const double value = left[line];
				left[line] = (float)(value * kIntensityLeftFactor[position]);
				right[line] = (float)(value * kIntensityRightFactor[position]);
			}
		}
	} else if (position & 1) {
		const int ratioIndex = (position + 1) >> 1;
		for (int line = firstLine; line < endLine; line++) {
			right[line] = left[line];
			left[line] = (float)((double)kIntensityRatio[scale][ratioIndex] * left[line]);
		}
	} else {
		const int ratioIndex = position >> 1;
		for (int line = firstLine; line < endLine; line++)
			right[line] = (float)((double)left[line] * kIntensityRatio[scale][ratioIndex]);
	}
}

void Mp3LayerDecoder::applyStereoProcessing(float *left, float *right, Mp3GranuleInfo &leftGranule, Mp3GranuleInfo &rightGranule,
	const Mp3ScaleFactors &rightFactors) {
	if (_params.channelCount != 2 || _params.channelMode != 1)
		return;

	if (leftGranule.windowSwitching && leftGranule.blockType == 2) {
		if (leftGranule.mixedBlock)
			stereoMixedBlocks(left, right, leftGranule, rightGranule, rightFactors);
		else
			stereoShortBlocks(left, right, leftGranule, rightGranule, rightFactors);
	} else {
		stereoLongBlocks(left, right, leftGranule, rightGranule, rightFactors);
	}

	// Both channels go on with the larger of the two counts
	if (leftGranule.nonzeroLineCount <= rightGranule.nonzeroLineCount)
		leftGranule.nonzeroLineCount = rightGranule.nonzeroLineCount;

	if (leftGranule.longBandCount <= rightGranule.longBandCount)
		leftGranule.longBandCount = rightGranule.longBandCount;

	if (leftGranule.shortBandCount <= rightGranule.shortBandCount)
		leftGranule.shortBandCount = rightGranule.shortBandCount;

	for (int window = 0; window < 3; window++) {
		if (leftGranule.shortWindowBandCount[window] <= rightGranule.shortWindowBandCount[window])
			leftGranule.shortWindowBandCount[window] = rightGranule.shortWindowBandCount[window];
	}

	rightGranule.nonzeroLineCount = leftGranule.nonzeroLineCount;
	rightGranule.longBandCount = leftGranule.longBandCount;
	rightGranule.shortBandCount = leftGranule.shortBandCount;
	for (int window = 0; window < 3; window++)
		rightGranule.shortWindowBandCount[window] = leftGranule.shortWindowBandCount[window];
}

// The first bands are long, the others short. The intensity stereo starts at the first band of the
// right channel that has no coded line (the limit is the band 22 without intensity stereo).
void Mp3LayerDecoder::stereoMixedBlocks(float *left, float *right, const Mp3GranuleInfo &leftGranule,
	const Mp3GranuleInfo &rightGranule, const Mp3ScaleFactors &rightFactors) {
	const bool midSide = (_params.modeExtension & 2) != 0;
	const bool intensity = (_params.modeExtension & 1) != 0;
	int shortBandLimit = leftGranule.shortBandCount;
	const int *bands = bandBoundaries();

	if (shortBandLimit <= rightGranule.shortBandCount)
		shortBandLimit = rightGranule.shortBandCount;

	int intensityBandLimit = 22;
	if (intensity && rightGranule.longBandsOnly)
		intensityBandLimit = rightGranule.longBandCount;

	for (int band = 0; band < (_params.isMpeg1 ? 8 : 6); band++) {
		const int position = rightFactors.longBand[band];
		const int illegalPosition = rightFactors.longBandMax[band];
		const int firstLine = bands[band];
		const int endLine = bands[band + 1];
		bool coded = true;

		if (band >= intensityBandLimit) {
			if (!intensity)
				coded = false;
			else if (position != illegalPosition)
				coded = false;
		}

		if (coded && midSide)
			midSideBand(left, right, firstLine, endLine);

		if (intensity && band >= intensityBandLimit && position != illegalPosition)
			intensityBand(left, right, firstLine, endLine, position, rightGranule.intensityScale);
	}

	for (int window = 0; window < 3; window++) {
		int intensityShortBand = 13;
		if (intensity)
			intensityShortBand = rightGranule.longBandsOnly ? 0 : rightGranule.shortWindowBandCount[window];

		for (int band = 3; band < shortBandLimit; band++) {
			const int position = rightFactors.shortBand[window][band];
			const int illegalPosition = rightFactors.shortBandMax[band];
			const int shortStart = bands[23 + band];
			const int width = bands[24 + band] - shortStart;
			const int firstLine = 3 * shortStart + window * width;
			const int endLine = firstLine + width;

			if (band >= intensityShortBand) {
				if (intensity) {
					if (position == illegalPosition) {
						if (midSide)
							midSideBand(left, right, firstLine, endLine);
					} else {
						intensityBand(left, right, firstLine, endLine, position, rightGranule.intensityScale);
					}
				}
			} else if (midSide) {
				midSideBand(left, right, firstLine, endLine);
			}
		}
	}
}

// The intensity limit of a window is the highest band of the right channel that holds coded lines (13
// without intensity stereo)
void Mp3LayerDecoder::stereoShortBlocks(float *left, float *right, const Mp3GranuleInfo &leftGranule,
	const Mp3GranuleInfo &rightGranule, const Mp3ScaleFactors &rightFactors) {
	const bool intensity = (_params.modeExtension & 1) != 0;
	const bool midSide = (_params.modeExtension & 2) != 0;
	int bandCount = leftGranule.shortBandCount;
	const int *bands = bandBoundaries();

	if (bandCount <= rightGranule.shortBandCount)
		bandCount = rightGranule.shortBandCount;

	for (int window = 0; window < 3; window++) {
		const int intensityShortBand = intensity ? rightGranule.shortWindowBandCount[window] : 13;

		for (int band = 0; band < bandCount; band++) {
			const int position = rightFactors.shortBand[window][band];
			const int illegalPosition = rightFactors.shortBandMax[band];
			const int shortStart = bands[23 + band];
			const int width = bands[24 + band] - shortStart;
			const int firstLine = 3 * shortStart + window * width;
			const int endLine = firstLine + width;
			bool coded = true;

			if (band >= intensityShortBand) {
				if (!intensity)
					coded = false;
				else if (position != illegalPosition)
					coded = false;
			}

			if (coded && midSide)
				midSideBand(left, right, firstLine, endLine);

			if (intensity && band >= intensityShortBand && position != illegalPosition)
				intensityBand(left, right, firstLine, endLine, position, rightGranule.intensityScale);
		}
	}
}

// The intensity limit is the first band of the right channel that has no coded line (22 without
// intensity stereo)
void Mp3LayerDecoder::stereoLongBlocks(float *left, float *right, const Mp3GranuleInfo &leftGranule,
	const Mp3GranuleInfo &rightGranule, const Mp3ScaleFactors &rightFactors) {
	const bool midSide = (_params.modeExtension & 2) != 0;
	const bool intensity = (_params.modeExtension & 1) != 0;
	const int intensityBandLimit = intensity ? rightGranule.longBandCount : 22;
	int bandCount = leftGranule.longBandCount;
	const int *bands = bandBoundaries();

	if (bandCount <= rightGranule.longBandCount)
		bandCount = rightGranule.longBandCount;

	for (int band = 0; band < bandCount; band++) {
		const int position = rightFactors.longBand[band];
		const int illegalPosition = rightFactors.longBandMax[band];
		const int firstLine = bands[band];
		const int endLine = bands[band + 1];
		bool coded = true;

		if (band >= intensityBandLimit) {
			if (!intensity)
				coded = false;
			else if (position != illegalPosition)
				coded = false;
		}

		if (coded && midSide)
			midSideBand(left, right, firstLine, endLine);

		if (intensity && band >= intensityBandLimit && position != illegalPosition)
			intensityBand(left, right, firstLine, endLine, position, rightGranule.intensityScale);
	}
}

} // End of namespace QuickTimeModern
