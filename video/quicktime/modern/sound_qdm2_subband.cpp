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

// The index is below 3840 at the start of a group and a group takes at most 2 * 137 samples.
static float nextSubbandNoise(Qdm2Decoder *decoder, int32 group) {
	int32 index;
	float noise;

	index = decoder->noiseSampleIndex;
	if (index < 4096)
		noise = gQdm2NoiseSamples[index];
	else
		noise = gQdm2NoiseTable[index - 4096];

	decoder->noiseSampleIndex = index + 1;
	return (float)((double)noise * kQdm2SubbandNoiseGain[group]);
}

// The methods 30 and 34 can decode an index past their 8 or 9 values on a damaged stream (the original
// reads the memory behind the table, 0 here).
// The flags and decoded values stay as they were when a group or a code skips reading them, as the stack
// of the original keeps them.
void qdm2SynthfiltBuildSubbandSamples(Qdm2Decoder *decoder, Qdm2BitReader *reader, int32 bitCount, int32 firstGroup, int32 lastGroup) {
	int32 group;
	int32 channels;
	int32 channel;
	int32 target;
	int32 joint;
	int32 sparse;
	int32 position;
	int32 count;
	int32 noiseStep;
	int32 first;
	int32 index;
	int32 digit;
	int32 value;
	float previous;
	float scale;
	float magnitude;
	int32 jointFlags[16];
	float values[10];
	float pairs[10][2];

	for (index = 0; index < 16; ++index)
		jointFlags[index] = 0;

	for (index = 0; index < 10; ++index)
		values[index] = 0.0f;

	scale = 0.0f;

	if (!bitCount) {
		for (group = firstGroup; group < lastGroup; ++group)
			qdm2BuildSubbandSamplesFromNoise(decoder, group);

		return;
	}

	for (group = firstGroup; group < lastGroup; ++group) {
		if (decoder->noiseSampleIndex >= 3840)
			decoder->noiseSampleIndex -= 3840;

		joint = 0;
		channels = decoder->codedChannels;

		if (decoder->codedChannels > 1 && group >= 12) {
			if (group >= 24) {
				joint = 1;
			} else if (qdm2BitsBitsLeft(reader, bitCount) >= 1) {
				joint = qdm2BitsGetBit(reader);
			}

			if (joint) {
				if (qdm2BitsBitsLeft(reader, bitCount) >= 16) {
					for (index = 0; index < 16; ++index)
						jointFlags[index] = qdm2BitsGetBit(reader);
				}

				for (index = 0; index < 64; ++index) {
					if ((int8)decoder->work.decode.codingMethod[1][group][index] > (int8)decoder->work.decode.codingMethod[0][group][index])
						decoder->work.decode.codingMethod[0][group][index] = decoder->work.decode.codingMethod[1][group][index];
				}

				qdm2FixCodingMethodArray(group, decoder->codedChannels, &decoder->work.decode.codingMethod[0][0][0], 2);
				channels = 1;
			}
		}

		for (channel = 0; channel < channels; ++channel) {
			if (qdm2BitsBitsLeft(reader, bitCount) >= 1)
				sparse = qdm2BitsGetBit(reader);
			else
				sparse = 0;

			previous = 0.0f;
			first = 1;
			position = 0;
			noiseStep = 1 + 5 * channel;

			while (position < 128) {
				count = 1;

				switch ((int8)decoder->work.decode.codingMethod[channel][group][position / 2]) {
				case 8:
					if (qdm2BitsBitsLeft(reader, bitCount) < 10) {
						for (index = 0; index < 10; ++index)
							values[index] = nextSubbandNoise(decoder, group);
					} else {
						if (sparse) {
							for (index = 0; index < 10; index += 2) {
								if (index + position >= 128)
									break;

								if (qdm2BitsGetBit(reader))
									values[index] = kQdm2SubbandLevels[3 * joint + 2 * qdm2BitsGetBit(reader)];
								else
									values[index] = 0.0f;
							}
						} else {
							value = qdm2BitsGetBits(reader, 8);
							for (index = 0; index < 5; ++index)
								values[2 * index] = kQdm2SubbandLevels[3 * joint + gQdm2ThirdsDigits[value][index]];
						}

						for (index = 0; index < 5; ++index)
							values[2 * index + 1] = nextSubbandNoise(decoder, group);
					}

					count = 10;
					break;
				case 10:
					if (qdm2BitsBitsLeft(reader, bitCount) < 1) {
						values[0] = nextSubbandNoise(decoder, group);
					} else {
						magnitude = kQdm2SubbandMagnitude[decoder->coefficientClass];
						if (!qdm2BitsGetBit(reader))
							magnitude = -magnitude;

						values[0] = (float)((double)magnitude - (double)gQdm2NoiseTable[((group + 1) * (position + noiseStep)) & 0x7F] * (double)0.224999994f);
					}

					break;
				case 16:
					if (qdm2BitsBitsLeft(reader, bitCount) < 10) {
						for (index = 0; index < 5; ++index)
							values[index] = nextSubbandNoise(decoder, group);
					} else if (sparse) {
						for (index = 0; index < 5; ++index) {
							if (index + position >= 128)
								break;

							if (qdm2BitsGetBit(reader))
								values[index] = kQdm2SubbandLevels[3 * joint + 2 * qdm2BitsGetBit(reader)];
							else
								values[index] = 0.0f;
						}
					} else {
						value = qdm2BitsGetBits(reader, 8);
						for (index = 0; index < 5; ++index)
							values[index] = kQdm2SubbandLevels[3 * joint + gQdm2ThirdsDigits[value][index]];
					}

					count = 5;
					break;
				case 24:
					if (qdm2BitsBitsLeft(reader, bitCount) < 7) {
						for (index = 0; index < 3; ++index)
							values[index] = nextSubbandNoise(decoder, group);
					} else {
						value = qdm2BitsGetBits(reader, 7);
						for (index = 0; index < 3; ++index) {
							digit = gQdm2FifthsDigits[value][index];
							values[index] = (float)(((double)digit - 2.0) * 0.5);
						}
					}

					count = 3;
					break;
				case 30:
					if (qdm2BitsBitsLeft(reader, bitCount) < 4) {
						values[0] = nextSubbandNoise(decoder, group);
					} else {
						value = qdm2GetVlc(decoder->vlcTables[14], 0, reader);

						if (value >= 0 && value < 8)
							values[0] = kQdm2SubbandLevels30[value];
						else
							values[0] = 0.0f;
					}

					break;
				case 34:
					if (qdm2BitsBitsLeft(reader, bitCount) < 7) {
						values[0] = nextSubbandNoise(decoder, group);
					} else {
						if (first) {
							scale = (float)(1 << qdm2BitsGetBits(reader, 2));
							first = 0;
							values[0] = (float)(((double)qdm2BitsGetBits(reader, 5) - 16.0) * (double)0.0666666701f);
						} else {
							value = qdm2GetVlc(decoder->vlcTables[15], 0, reader);

							if (value >= 0 && value < 9)
								values[0] = (float)((double)kQdm2SubbandLevels34[value] / scale + previous);
							else
								values[0] = (float)((double)0.0f / scale + previous);
						}

						previous = values[0];
					}

					break;
				default:
					values[0] = nextSubbandNoise(decoder, group);
					break;
				}

				if (joint) {
					for (index = 0; index < count; ++index) {
						pairs[index][0] = values[index];

						if (index + position < 128 && jointFlags[(index + position) / 8])
							pairs[index][1] = -values[index];
						else
							pairs[index][1] = values[index];
					}

					for (target = 0; target < decoder->codedChannels; ++target) {
						for (index = 0; index < count; ++index) {
							if (index + position < 128)
								decoder->synthArea.subbandSamples[target][group][position + index] =
								    (float)((double)decoder->work.decode.toneLevel[target][group][(index + position) / 2] * pairs[index][target]);
						}
					}
				} else {
					for (index = 0; index < count; ++index) {
						if (index + position < 128)
							decoder->synthArea.subbandSamples[channel][group][position + index] =
							    (float)((double)decoder->work.decode.toneLevel[channel][group][(index + position) / 2] * values[index]);
					}
				}

				position += count;
			}
		}
	}
}

int32 qdm2BuildSubbandSamplesFromNoise(Qdm2Decoder *decoder, int32 group) {
	int32 channel;
	int32 pair;
	int32 sample;
	double noiseValue;
	double tone;

	if (decoder->noiseSampleIndex >= 3840)
		decoder->noiseSampleIndex -= 3840;

	for (channel = 0; channel < decoder->codedChannels; ++channel) {
		for (pair = 0; pair < 32; ++pair) {
			for (sample = 0; sample < 4; ++sample) {
				tone = decoder->work.decode.toneLevel[channel][group][2 * pair + sample / 2];
				noiseValue = (double)gQdm2NoiseSamples[decoder->noiseSampleIndex] * kQdm2SubbandNoiseGain[group];
				++decoder->noiseSampleIndex;
				decoder->synthArea.subbandSamples[channel][group][4 * pair + sample] = (float)(noiseValue * tone);
			}
		}
	}

	return 0;
}

int32 qdm2SynthesisFilter(Qdm2Decoder *decoder, int32 groupIndex) {
	int32 bands;
	int32 channel;
	int32 band;
	int32 block;
	int32 stride;
	int32 sample;

	bands = 8 << decoder->subSampling;
	if (bands > 30)
		bands = 30;

	decoder->work.synth.input.channels = decoder->codedChannels;
	decoder->work.synth.input.blocks = 8;

	for (channel = 0; channel < decoder->outputChannels; ++channel) {
		for (band = 0; band < bands; ++band) {
			for (block = 0; block < decoder->work.synth.input.blocks; ++block) {
				const int32 source = decoder->work.synth.input.blocks * groupIndex + block;
				decoder->work.synth.input.samples[channel][block * 32 + band] = decoder->synthArea.subbandSamples[channel][band][source];
			}
		}

		for (band = bands; band < 32; ++band) {
			for (block = 0; block < decoder->work.synth.input.blocks; ++block)
				decoder->work.synth.input.samples[channel][block * 32 + band] = 0.0f;
		}
	}

	qdm2SynthFilter(&decoder->work.synth.output, &decoder->work.synth.input, decoder->synth);

	stride = 4 >> decoder->subSampling;

	for (channel = 0; channel < decoder->outputChannels; ++channel) {
		for (sample = 0; sample < decoder->groupSize; ++sample)
			decoder->pcmBuffer[channel + decoder->outputChannels * sample] =
			    (float)((double)decoder->work.synth.output.samples[channel][sample * stride] +
			            (double)decoder->pcmBuffer[channel + decoder->outputChannels * sample]);
	}

	return decoder->outputChannels;
}

} // End of namespace QuickTimeModern
