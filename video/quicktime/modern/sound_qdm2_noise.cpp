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

namespace QuickTimeModern {

int32 qdm2InitHarmonicTables(Qdm2HarmonicState *state) {
	int32 index;

	for (index = 0; index < 16384; ++index)
		state->cosine16384[index] = (float)cos((double)index * 0.0003834952076431364);

	memset(state->previousAmplitudes, 0, sizeof(state->previousAmplitudes));
	memset(state->previousPhases, 0, sizeof(state->previousPhases));
	state->previousLevel = 0;
	state->phaseOffset = 0;

	return 0;
}

// The shift count of the level divisor 2^(partialBits - 8) is taken modulo 32 by the processor.
void qdm2InitState(Qdm2HarmonicState *state, int32 partialBits, int32 mode, int32 wide) {
	int32 multiple;
	int32 index;

	memset(state, 0, sizeof(*state));

	for (multiple = 1; multiple <= 12; ++multiple) {
		for (index = 0; index < 256; ++index) {
			double angle = ((double)index * (double)multiple) * 0.02454369328916073;

			state->sinTable[multiple - 1][index] = (float)sin(angle);
			state->cosTable[multiple - 1][index] = (float)cos(angle);
		}

	}

	state->mode = mode;
	state->wide = wide;
	state->scale = (float)(1 << ((partialBits - 8) & 31));
	qdm2InitHarmonicTables(state);
}

void qdm2GenerateNoiseSpectra(Qdm2Decoder *decoder) {
	float scale;
	int32 spectrum;
	int32 index;
	uint32 seed;
	float *row;

	scale = (float)(43.0 / (double)(1 << (2 - (uint8)decoder->subSampling)));

	for (spectrum = 0; spectrum < 64; ++spectrum) {
		row = decoder->noiseSpectra[spectrum];

		for (index = 0; index < decoder->bandResolution; ++index) {
			seed = 214013u * decoder->noiseSeed + 2531011u;
			decoder->noiseSeed = seed;
			row[index] = (float)(((double)((seed >> 16) & 0x7FFF) - 16384.0) * 3.0517578125e-05 * scale);
		}

		qdm2RealFft(row, decoder->bandOrderCopy);
	}

	decoder->noiseSpectrumIndex = 0;
}

int32 qdm2BuildBandWindows(Qdm2Decoder *decoder) {
	int32 band;
	int32 layout;
	const int32 *edges;
	int32 first;
	int32 middle;
	int32 last;
	int32 bin;
	int32 remaining;
	float *window;

	layout = decoder->bandLayout;
	decoder->noiseSeed = 0;

	for (band = 0; band < kQdm2BandCount[layout]; ++band) {
		edges = &kQdm2BandEdges[layout][band];
		first = edges[0];
		middle = edges[1];
		last = edges[2];
		window = decoder->bandWindows[band];

		for (bin = first; bin < middle; ++bin)
			window[bin - first] = (float)((double)(bin - first) / (double)(middle - first));

		if (middle < last) {
			remaining = last - middle;
			for (bin = 0; bin < last - middle; ++bin) {
				window[middle - first + bin] = (float)((double)remaining / (double)(last - middle));
				--remaining;
			}
		}

		layout = decoder->bandLayout;
	}

	qdm2GenerateNoiseSpectra(decoder);
	return 0;
}

int32 qdm2AddBandEnvelope(Qdm2Decoder *decoder, float level, int32 first, int32 last, int32 band) {
	float scale;
	int32 end;
	int32 count;
	int32 index;
	const float *window;

	scale = (float)((double)level / (double)decoder->bandResolution);
	end = last;
	if (end > decoder->toneLimit + 1)
		end = decoder->toneLimit + 1;

	count = end - first;
	window = decoder->bandWindows[band];

	for (index = 0; index < count; ++index)
		decoder->binAmplitude[first + index] = (float)((double)scale * window[index] + decoder->binAmplitude[first + index]);

	return 0;
}

int32 qdm2SynthesizeNoise(Qdm2Decoder *decoder, int32 unused, const uint8 *levels, const uint8 *secondLevels, float *samplesIm, float *samplesRe) {
	int32 band;
	int32 layout;
	int32 bin;
	int32 index;
	const int32 *edges;
	double amplitude;
	float level;
	uint8 secondLevel;
	const float *spectrum;

	memset(decoder->binAmplitude, 0, 4 * (size_t)decoder->groupSizeCopy);
	layout = decoder->bandLayout;

	for (band = 0; band < kQdm2BandCount[layout]; ++band) {
		edges = &kQdm2BandEdges[layout][band];
		if (edges[0] > decoder->toneLimit)
			break;

		if (!secondLevels) {
			if (levels[band])
				amplitude = (double)kQdm2LevelGainB[levels[band] & 0x3F] + (double)kQdm2LevelGainB[levels[band] & 0x3F];
			else
				amplitude = 0.0;

			level = (float)amplitude;
		} else {
			if (levels[band])
				amplitude = (double)kQdm2LevelGainB[levels[band] & 0x3F] + (double)kQdm2LevelGainB[levels[band] & 0x3F];
			else
				amplitude = 0.0;

			secondLevel = secondLevels[band];
			if (secondLevel)
				amplitude = amplitude + (double)kQdm2LevelGainB[secondLevel & 0x3F] + (double)kQdm2LevelGainB[secondLevel & 0x3F];

			level = (float)(amplitude * 0.75);
		}

		qdm2AddBandEnvelope(decoder, level, edges[0], edges[2], band);
		layout = decoder->bandLayout;
	}

	spectrum = &decoder->noiseSpectra[decoder->noiseSpectrumIndex][2];
	for (bin = 1; bin < decoder->toneLimit; ++bin) {
		index = bin;
		samplesRe[index] = (float)((double)decoder->binAmplitude[index] * spectrum[0]);
		samplesIm[index] = (float)((double)decoder->binAmplitude[index] * spectrum[1]);
		spectrum += 2;
	}

	decoder->noiseSpectrumIndex = (decoder->noiseSpectrumIndex + 1) % 64;
	return decoder->noiseSpectrumIndex;
}

} // End of namespace QuickTimeModern
