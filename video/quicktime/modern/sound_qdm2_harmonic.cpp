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

int32 qdm2MixHarmonicTones(Qdm2Decoder *decoder, int32 channel, int32 groupIndex) {
	int32 block;
	int32 index;
	const float *samples;

	block = groupIndex % 4;

	if (!block && !channel) {
		memset(decoder->harmonicSamples, 0, ((size_t)1 << decoder->subSampling) << 10);
		qdm2SynthesizeHarmonicFrame(&decoder->harmonic, decoder->harmonicSamples, &decoder->harmonicParameters[groupIndex / 4],
			(int8)decoder->subSampling, groupIndex == 0, 1);
	}

	samples = &decoder->harmonicSamples[block * decoder->groupSize];

	if (decoder->outputChannels == 1) {
		for (index = 0; index < decoder->groupSize; ++index)
			decoder->pcmBuffer[channel + index] = (float)(((double)samples[index] + samples[index]) + decoder->pcmBuffer[channel + index]);
	} else {
		for (index = 0; index < decoder->groupSize; ++index)
			decoder->pcmBuffer[channel + decoder->outputChannels * index] =
			    (float)(((double)samples[index] + samples[index]) + decoder->pcmBuffer[channel + decoder->outputChannels * index]);
	}

	return 0;
}

// The extra partial is overwritten later or unused; that write is dropped. The mode is 0 in this build.
int32 qdm2ReadHarmonicParameters(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	Qdm2BitReader reader;
	Qdm2HarmonicParameters parameters[4];
	Qdm2HarmonicParameters *block;
	int32 omit;
	int32 limit;
	int32 mode;
	int32 partial;
	int32 blockIndex;
	int32 count;
	int32 index;

	if (decoder->harmonicWide)
		omit = 0;
	else
		omit = 4;

	memset(parameters, 0, sizeof(parameters));
	reader.data = list->packet->data;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;
	mode = decoder->harmonicMode;
	limit = 12 - omit;

	parameters[0].phaseOffset = qdm2BitsGetBits(&reader, 8);

	if (qdm2BitsGetBits(&reader, 1)) {
		if (decoder->harmonicPartialBits > 0)
			parameters[0].level = qdm2BitsGetBits(&reader, decoder->harmonicPartialBits);
		else
			parameters[0].level = 0;

		if (decoder->harmonicPhaseEnabled)
			parameters[0].partial[0].phase = qdm2BitsGetBits(&reader, 3);
		else
			parameters[0].partial[0].phase = 0;

		parameters[0].partial[0].level = qdm2GetVlc(decoder->vlcTables[5], 0, &reader);

		if (mode) {
			parameters[0].partial[1].phase = 0;
			parameters[0].partial[1].level = 0;
		}

		for (partial = mode + 4; partial < limit; partial += mode + 1) {
			if (decoder->harmonicPhaseEnabled)
				parameters[0].partial[partial - 3].phase = qdm2BitsGetBits(&reader, 3);
			else
				parameters[0].partial[partial - 3].phase = 0;

			parameters[0].partial[partial - 3].level = qdm2GetVlc(decoder->vlcTables[10], 0, &reader);

			if (mode && partial - 2 < 9) {
				parameters[0].partial[partial - 2].level = 0;
				parameters[0].partial[partial - 2].phase = 0;
			}
		}
	} else {
		parameters[0].level = 0;
	}

	for (blockIndex = 1; blockIndex < 4; ++blockIndex) {
		block = &parameters[blockIndex];

		if (qdm2BitsGetBits(&reader, 1)) {
			block->level = qdm2BitsGetBits(&reader, decoder->harmonicPartialBits);
			block->partial[0].level = qdm2GetVlc(decoder->vlcTables[5], 0, &reader);

			if (mode) {
				count = 12 - omit;
				block->partial[0].level = 0;

				if (count > 5) {
					for (index = 0; index < (count - 4) >> 1; ++index) {
						block->partial[2 + 2 * index].level = qdm2GetVlc(decoder->vlcTables[10], 0, &reader);

						if (3 + 2 * index < 9)
							block->partial[3 + 2 * index].level = 0;
					}
				}

				block->partial[0].phase = 0;

				if (count > 4) {
					for (index = 0; index < (count - 3) >> 1; ++index) {
						if (decoder->harmonicPhaseEnabled)
							block->partial[1 + 2 * index].phase = qdm2GetVlc(decoder->vlcTables[9], 0, &reader);
						else
							block->partial[1 + 2 * index].phase = 0;

						block->partial[2 + 2 * index].phase = 0;
					}
				}
			} else {
				count = 12 - omit;

				if (count > 4) {
					for (index = 0; index < count - 4; ++index)
						block->partial[1 + index].level = qdm2GetVlc(decoder->vlcTables[10], 0, &reader);
				}

				if (count > 3) {
					for (index = 0; index < count - 3; ++index) {
						if (decoder->harmonicPhaseEnabled)
							block->partial[index].phase = qdm2GetVlc(decoder->vlcTables[9], 0, &reader);
						else
							block->partial[index].phase = 0;
					}
				}
			}
		} else {
			block->level = 0;
		}
	}

	for (blockIndex = 0; blockIndex < 4; ++blockIndex)
		decoder->harmonicParameters[blockIndex] = parameters[blockIndex];

	return 0;
}

int32 qdm2SynthesizeHarmonicFrame(Qdm2HarmonicState *state, float *output, const Qdm2HarmonicParameters *parameters, int8 subSampling,
	int32 first, int32 gain) {
	int32 omit;
	int32 count;
	int32 index;
	int32 level;
	int32 code;
	int32 delta;
	int32 value;
	int32 phaseAdvance;
	int32 result;

	for (index = 0; index < 3; ++index) {
		state->phases[index] = 0;
		state->amplitudes[index] = 0.0f;
	}

	if (state->wide) {
		omit = 0;
	} else {
		for (index = 8; index < 12; ++index) {
			state->phases[index] = 0;
			state->amplitudes[index] = 0.0f;
		}

		omit = 4;
	}

	if (first) {
		state->phaseOffset = parameters->phaseOffset;
		state->phases[3] = 32 * parameters->partial[0].phase;
		level = parameters->partial[0].level;

		if (level >= 0)
			state->amplitudes[3] = kQdm2LevelGainA[level & 0x3F];
		else
			state->amplitudes[3] = 0.0f;

		count = 12 - omit;

		if (count > 4) {
			for (index = 0; index < count - 4; ++index) {
				state->phases[4 + index] = 32 * parameters->partial[1 + index].phase;
				code = parameters->partial[1 + index].level;

				if (code & 1)
					delta = (code + 1) / 2;
				else
					delta = code / -2;

				level -= delta;

				if (level >= 0)
					state->amplitudes[4 + index] = kQdm2LevelGainA[level & 0x3F];
				else
					state->amplitudes[4 + index] = 0.0f;
			}
		}
	} else {
		level = parameters->partial[0].level;

		if (level >= 0)
			state->amplitudes[3] = kQdm2LevelGainA[level & 0x3F];
		else
			state->amplitudes[3] = 0.0f;

		count = 12 - omit;

		if (count > 4) {
			for (index = 0; index < count - 4; ++index) {
				code = parameters->partial[1 + index].level;

				if (code & 1)
					delta = (code + 1) / 2;
				else
					delta = code / -2;

				level -= delta;

				if (level >= 0)
					state->amplitudes[4 + index] = kQdm2LevelGainA[level & 0x3F];
				else
					state->amplitudes[4 + index] = 0.0f;
			}
		}

		if (count > 3) {
			for (index = 0; index < count - 3; ++index) {
				value = 32 * parameters->partial[index].phase + state->previousPhases[3 + index];
				state->phases[3 + index] = value;

				if (value > 256)
					state->phases[3 + index] = value - 256;
			}
		}
	}

	if (state->mode) {
		count = 11 - omit;

		if (count > 3) {
			for (index = 0; index < (count - 2) >> 1; ++index)
				state->amplitudes[3 + 2 * index] = (float)(((double)state->amplitudes[2 + 2 * index] + state->amplitudes[4 + 2 * index]) * 0.5);
		}

		state->amplitudes[11 - omit] = (float)((double)state->amplitudes[10 - omit] * 0.5);
	}

	state->level = (float)((double)parameters->level / state->scale);
	phaseAdvance = qdm2ComputeHarmonicPhaseAdvance(state, state->level);
	qdm2RenderHarmonicPartials(state, output, state->phaseOffset, phaseAdvance, ((1 << subSampling) << 9) / 2,
	                                   state->previousAmplitudes, state->previousPhases, state->amplitudes,
	                                   state->phases, state->previousLevel, state->level, gain);

	for (index = 0; index < 12; ++index)
		state->previousAmplitudes[index] = state->amplitudes[index];

	for (index = 0; index < 12; ++index)
		state->previousPhases[index] = state->phases[index];

	result = (state->phaseOffset + phaseAdvance) & 0xFF;
	state->previousLevel = state->level;
	state->phaseOffset = result;

	return result;
}

void qdm2RenderHarmonicPartials(Qdm2HarmonicState *state, float *output, int32 phase, int32 phaseAdvance, int32 sampleCount,
	float *previousAmplitudes, int32 *previousPhases, float *amplitudes, int32 *phases, float previousLevel, float level, int32 gain) {
	int32 adjustedPreviousPhases[12];
	int32 adjustedPhases[12];
	int32 partial;
	int32 difference;
	int32 sample;
	int32 chirp;
	int32 phaseStep;
	int32 accumulator;
	int32 secondIndex;
	int32 phaseBase;
	int32 advance;
	float steps;
	float delta;
	double threshold;
	double levelSum;
	double chirpFactor;
	double amplitude;

	if (previousLevel == 0.0f && level == 0.0f)
		return;

	for (partial = 0; partial < 12; ++partial) {
		threshold = (double)(2 * partial);

		if (previousLevel < threshold && previousLevel != 0.0f)
			previousAmplitudes[partial] = 0.0f;

		if (level < threshold && level != 0.0f)
			amplitudes[partial] = 0.0f;

		if (level == 0.0f) {
			if (previousLevel == 0.0f)
				previousAmplitudes[partial] = 0.0f;

			amplitudes[partial] = 0.0f;
		} else if (previousLevel == 0.0f) {
			previousAmplitudes[partial] = 0.0f;
		}

		adjustedPhases[partial] = phases[partial];
		adjustedPreviousPhases[partial] = previousPhases[partial];
		difference = phases[partial] - previousPhases[partial];

		if (difference < 0)
			difference = -difference;

		if (difference > 128) {
			if (previousPhases[partial] >= phases[partial])
				adjustedPhases[partial] = phases[partial] + 256;
			else
				adjustedPreviousPhases[partial] = previousPhases[partial] + 256;
		}
	}

	steps = (float)(sampleCount / 256);
	levelSum = (double)previousLevel + level;
	chirpFactor = ((double)level - previousLevel) / (levelSum * levelSum * 0.25) * 65536.0 / steps / steps;

	for (partial = 0; partial < 12; ++partial) {
		phaseBase = (partial + 1) * phase;
		advance = (partial + 1) * phaseAdvance;

		if (previousAmplitudes[partial] != 0.0f || amplitudes[partial] != 0.0f) {
			accumulator = (int32)((uint32)(adjustedPreviousPhases[partial] - phaseBase) << 16);
			amplitude = (double)gain * previousAmplitudes[partial] / steps;
			delta = (float)((((double)amplitudes[partial] - previousAmplitudes[partial]) * (float)gain) / sampleCount / steps);

			if (previousLevel != 0.0f && level != 0.0f)
				chirp = (int32)(int64)((double)(partial + 1) * chirpFactor);
			else
				chirp = 0;

			phaseStep = (int32)((uint32)(adjustedPhases[partial] - adjustedPreviousPhases[partial] - advance) << 16) / sampleCount -
			            (int32)((uint32)chirp * (uint32)(sampleCount / 2));

			for (sample = 0; sample < sampleCount; sample += 2) {
				output[sample] = (float)(amplitude * state->cosine16384[(accumulator >> 10) & 0x3FFF] + output[sample]);
				accumulator = (int32)((uint32)accumulator + (uint32)phaseStep);
				secondIndex = (accumulator >> 10) & 0x3FFF;
				phaseStep = (int32)((uint32)phaseStep + (uint32)chirp);
				accumulator = (int32)((uint32)accumulator + (uint32)phaseStep);
				amplitude += delta;
				phaseStep = (int32)((uint32)phaseStep + (uint32)chirp);
				output[sample + 1] = (float)(amplitude * state->cosine16384[secondIndex] + output[sample + 1]);
				amplitude += delta;
			}
		}
	}
}

int32 qdm2ComputeHarmonicPhaseAdvance(Qdm2HarmonicState *state, float level) {
	double original;
	double current;
	float reference;

	original = level;
	if (state->phaseReferenceLevel == 0.0f)
		state->phaseReferenceLevel = level;

	current = level;
	if (level == 0.0f) {
		current = state->phaseReferenceLevel;
		if (current == 0.0) {
			state->phaseReferenceLevel = 128.0f;
			current = 128.0;
		}
	}

	reference = state->phaseReferenceLevel;
	state->phaseReferenceLevel = (float)original;

	return (int32)(int64)(512.0 / (current + (double)reference) * 256.0);
}

} // End of namespace QuickTimeModern
