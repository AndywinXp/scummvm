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

float gQdm2SineTable[512];
float gQdm2NoiseSamples[4096];
float gQdm2NoiseTable[128];
float gQdm2FftEnvelope[5][31];
uint8 gQdm2ThirdsDigits[256][5];
uint8 gQdm2FifthsDigits[128][3];

static int16 gSoftClipTable[kQdm2SoftClipEntries];

void qdm2InitSineTable(void) {
	int32 index;

	for (index = 0; index < 512; ++index)
		gQdm2SineTable[index] = (float)sin((double)index * 0.012271846644580364);
}

void qdm2InitNoiseTable(void) {
	uint32 seed;
	int32 index;

	seed = 0;
	for (index = 0; index < 128; ++index) {
		seed = 214013u * seed + 2531011u;
		gQdm2NoiseTable[index] = (float)((double)((seed >> 16) & 0x7FFF) * 6.103515625e-05 - 1.0);
	}
}

// The step is a 32 bit float (bit pattern 0x394AEFE6, the float nearest to 0.0001935359), widened to
// double by the multiplication.
void qdm2BuildSoftClipTable(void) {
	static const float kSoftClipStep = 0.00019353590323589742f;
	int32 index;
	int64 value;

	for (index = 0; index < kQdm2SoftClipEntries; ++index) {
		value = (int64)(sin((double)index * (double)kSoftClipStep) * -5167.0);
		gSoftClipTable[index] = (int16)(27600 - value);
	}
}

// The original stored the sample as the floating point unit does: to nearest, a tie to the even one;
// nearbyintf does the same.
// A value that does not fit gives the least number, which the clip makes -32767.
void qdm2ConvertFloatsToPcm16(const float *samples, int16 *output, int32 count) {
	int32 index;
	int32 value;
	float rounded;

	for (index = 0; index < count; ++index) {
		rounded = nearbyintf(samples[index]);
		if (rounded >= -2147483648.0f && rounded < 2147483648.0f)
			value = (int32)rounded;
		else
			value = (int32)0x80000000u;

		if (value <= 27600) {
			if (value < -27600) {
				if (value >= -35716)
					value = -gSoftClipTable[-value - 27600];
				else
					value = -32767;
			}
		} else if (value <= 35716) {
			value = gSoftClipTable[value - 27600];
		} else {
			value = 0x7FFF;
		}

		output[index] = (int16)value;
	}
}

int32 qdm2InitNoiseSamplesAndRandomDequantTables(Qdm2Decoder *decoder) {
	uint32 seed;
	int32 index;
	int32 digit;
	int32 value;
	int32 divisor;

	seed = 0;
	for (index = 0; index < 4096; ++index) {
		seed = 214013u * seed + 2531011u;
		gQdm2NoiseSamples[index] = (float)(((double)((seed >> 16) & 0x7FFF) * 6.103515625e-05 - 1.0) * kQdm2NoiseScale[decoder->coefficientClass]);
	}

	decoder->noiseSampleIndex = 0;

	for (index = 0; index < 256; ++index) {
		value = index;
		divisor = 81;
		for (digit = 0; digit < 5; ++digit) {
			gQdm2ThirdsDigits[index][digit] = (uint8)(value / divisor);
			value %= divisor;
			divisor /= 3;
		}
	}

	for (index = 0; index < 128; ++index) {
		value = index;
		divisor = 25;
		for (digit = 0; digit < 3; ++digit) {
			gQdm2FifthsDigits[index][digit] = (uint8)(value / divisor);
			value %= divisor;
			divisor /= 5;
		}
	}

	return 0;
}

// When an allocation fails the rest is still done, and -1 is returned.
int32 qdm2Create(Qdm2Decoder **decoder) {
	int32 result;
	Qdm2Decoder *context;

	result = 0;
	context = static_cast<Qdm2Decoder *>(malloc(sizeof(Qdm2Decoder)));
	*decoder = context;

	if (!context)
		return -1;

	memset(context, 0, sizeof(Qdm2Decoder));
	context->subSampling = 2;
	context->codedChannels = 2;
	context->bandLayout = kQdm2BandLayoutByRateIndex[3];
	context->outputChannels = 2;
	context->fftOrderCopy = 13;
	context->groupSize = 256;
	context->groupSizeCopy = 256;
	context->groupOrder = 9;
	context->bandOrder = 9;
	context->bandOrderCopy = 9;
	context->fftSize = 4096;
	context->fftSizeCopy = 4096;
	context->fftFrameSize = 512;
	context->bandBlocks = 8;
	context->bandResolution = 512;
	context->toneLimit = 255;

	if (qdm2BuildHuffmanTables(context->huffmanTrees, &context->vlcTables[0][0], &kQdm2HuffmanWeights[0][0]))
		result = -1;

	context->binAmplitude = static_cast<float *>(malloc(4 * (size_t)context->groupSizeCopy));
	if (!context->binAmplitude)
		result = -1;

	qdm2InitSineTable();
	qdm2InitNoiseTable();
	qdm2BuildSoftClipTable();
	qdm2InitNoiseSamplesAndRandomDequantTables(context);

	if (qdm2SynthCreate(&context->synth))
		return -1;

	return result;
}

void qdm2Destroy(Qdm2Decoder **decoder) {
	Qdm2Decoder *context;

	context = *decoder;
	if (context) {
		if (context->synth)
			qdm2SynthDestroy(&context->synth);

		if (context->binAmplitude)
			free(context->binAmplitude);

		qdm2FreeHuffmanTables(context->huffmanTrees);
		free(*decoder);
		*decoder = NULL;
	}
}

int32 qdm2SelectBitRateIndex(Qdm2Decoder *decoder, uint32 sampleRate, int32 bitRate, int32 channels) {
	int32 nominalRate;
	int64 rateIndex;

	if (sampleRate >= 16000u)
		nominalRate = sampleRate < 32000u ? 20000 : 28000;
	else
		nominalRate = 16000;

	if (channels == 2)
		nominalRate = 3 * nominalRate / 2;

	rateIndex = (int64)((double)bitRate * 3.0 / (double)nominalRate + 0.5);
	if ((int32)rateIndex > 6)
		rateIndex = 6;

	decoder->bandLayout = kQdm2BandLayoutBySelection[(int32)rateIndex];
	return 0;
}

int32 qdm2SelectCoeffPerSubband(int32 sampleRate, int32 channels, int32 bitRate, int32 *subSampling, int32 *coefficientClass) {
	int32 coefficientCount;
	int32 result;

	if (sampleRate >= 16000)
		*subSampling = (sampleRate >= 32000) + 1;
	else
		*subSampling = 0;

	switch (channels + 2 * *subSampling) {
	case 1:
		coefficientCount = 40;
		break;
	case 2:
		coefficientCount = 48;
		break;
	case 3:
		coefficientCount = 56;
		break;
	case 4:
		coefficientCount = 72;
		break;
	case 5:
		coefficientCount = 80;
		break;
	case 6:
		coefficientCount = 100;
		break;
	default:
		coefficientCount = 0;
		break;
	}

	if (bitRate < 2240 * coefficientCount) {
		if (bitRate < 1760 * coefficientCount) {
			if (bitRate < 1440 * coefficientCount)
				result = bitRate >= 1000 * coefficientCount;
			else
				result = 2;
		} else {
			result = 3;
		}
	} else {
		result = 4;
	}

	if (coefficientClass)
		*coefficientClass = result;

	return result;
}

int32 qdm2Configure(Qdm2Decoder *decoder, Qdm2StreamParams *params, const Qdm2DecoderOptions *options) {
	int32 subSampling;
	int32 nominalRate;
	int32 order;
	int64 rateIndex;
	int32 envelopeRow;
	int32 entry;
	int32 count;
	float *cursor;
	int32 packetBytes;

	memset(decoder->pcmBuffer, 0, sizeof(decoder->pcmBuffer));
	decoder->fftToneReadIndex = decoder->fftToneWriteIndex;
	decoder->harmonicPhaseEnabled = params->bitRate >= 8000;
	decoder->harmonicMode = 0;
	decoder->harmonicWide = params->bitRate > 12000;

	if (params->bitRate >= 8000) {
		if (params->bitRate > 10000)
			decoder->harmonicPartialBits = 14;
		else
			decoder->harmonicPartialBits = 11;
	} else {
		decoder->harmonicPartialBits = 9;
	}

	// The state is given the bits of a partial, the harmonic mode and the wide flag
	qdm2InitState(&decoder->harmonic, decoder->harmonicPartialBits, decoder->harmonicMode, decoder->harmonicWide);
	qdm2SelectCoeffPerSubband(params->sampleRate, params->channels, params->bitRate, &decoder->subSampling, &decoder->coefficientClass);
	subSampling = decoder->subSampling;

	if (subSampling)
		nominalRate = subSampling != 1 ? 28000 : 20000;
	else
		nominalRate = 16000;

	if (params->channels == 2)
		nominalRate = 3 * nominalRate / 2;

	rateIndex = (int64)((double)params->bitRate * 3.0 / (double)nominalRate + 0.5);
	if ((int32)rateIndex > 6)
		rateIndex = 6;

	if (params->bitRate > 8000) {
		if (params->bitRate >= 16000)
			decoder->rateClass = 2;
		else
			decoder->rateClass = 1;
	} else {
		decoder->rateClass = 0;
	}

	decoder->fftMode = 0;
	decoder->fftSplit = 0;
	decoder->inputSize = 0;
	decoder->noiseSeed = 0;
	decoder->hasErrors = 0;
	decoder->blockCounter = 0;
	decoder->codedChannels = params->channels;
	decoder->bandLayout = kQdm2BandLayoutByRateIndex[(int32)rateIndex];
	decoder->outputChannels = params->channels;

	if (options->singleChannel)
		decoder->outputChannels = 1;

	order = subSampling + 7;
	decoder->fftOrderCopy = subSampling + 11;
	decoder->fftSizeCopy = 1 << (subSampling + 10);
	decoder->fftSize = decoder->fftSizeCopy;
	decoder->groupSize = 1 << (subSampling + 6);
	decoder->groupSizeCopy = decoder->groupSize;
	decoder->groupOrder = order;
	decoder->fftFrameSize = 1 << order;
	decoder->bandOrder = order;
	decoder->bandBlocks = decoder->fftSizeCopy >> order;
	decoder->bandOrderCopy = order;
	decoder->bandResolution = 1 << order;
	decoder->toneLimit = decoder->groupSize - 1;

	if (qdm2BuildBandWindows(decoder))
		return -1;

	memset(decoder->fftLevelExp, 0, sizeof(decoder->fftLevelExp));

	// Envelope of a tone: row r holds 2^(5 - r) - 1 values (1 - sin) / 2 of the multiples of 2^(r + 4)
	// of the sine table (a quarter turn offset).
	cursor = &gQdm2FftEnvelope[0][0];
	count = 5;
	for (envelopeRow = 0; envelopeRow < 5; ++envelopeRow) {
		for (entry = 1; entry <= (1 << count) - 1; ++entry)
			*cursor++ = (float)((1.0 - gQdm2SineTable[((uint16)(entry << (envelopeRow + 4)) + 128) & 0x1FF]) * 0.5);

		--count;
		cursor = &gQdm2FftEnvelope[envelopeRow + 1][0];
	}

	qdm2SynthReset(decoder->synth);

	params->samplesPerFrame = decoder->fftSize;
	params->samplesPerBlock = decoder->groupSize;
	packetBytes = (int32)(int64)((double)params->bitRate * (double)params->samplesPerFrame / (double)params->sampleRate) >> 3;
	packetBytes = packetBytes - packetBytes % 2;
	params->packetSize = packetBytes;
	decoder->frameBytes = packetBytes;

	return 0;
}

float *qdm2DecodeBlock(Qdm2Decoder *decoder) {
	int32 blockSamples;
	int32 channel;

	blockSamples = decoder->outputChannels * decoder->groupSize;
	memcpy(decoder->pcmBuffer, &decoder->pcmBuffer[blockSamples], 4 * (size_t)blockSamples);
	blockSamples = decoder->outputChannels * decoder->groupSize;
	memset(&decoder->pcmBuffer[blockSamples], 0, 4 * (size_t)blockSamples);

	if (!decoder->blockCounter)
		qdm2DecodeSuperBlock(decoder);

	if (decoder->blockCounter == 2) {
		if (!decoder->hasErrors) {
			qdm2SortChunksAndDecodeFftPackets(decoder);
			if (!decoder->hasErrors) {
				qdm2FftBuildFrameSpectrum(decoder, decoder->blockCounter);
				qdm2FftToneSynthesizer(decoder, decoder->blockCounter);
			}
		}
	} else if (!decoder->hasErrors) {
		qdm2FftBuildFrameSpectrum(decoder, decoder->blockCounter);
		qdm2FftToneSynthesizer(decoder, decoder->blockCounter);
	}

	for (channel = 0; channel < decoder->outputChannels; ++channel) {
		qdm2CalculateFft(decoder, channel);
		if (!decoder->hasErrors && decoder->harmonicPackets[0].packet)
			qdm2MixHarmonicTones(decoder, channel, decoder->blockCounter);
	}

	if (!decoder->hasErrors && decoder->hasSynthesis)
		qdm2SynthesisFilter(decoder, decoder->blockCounter);

	decoder->blockCounter = (int32)((uint8)decoder->blockCounter + 1) & 0xF;

	return decoder->pcmBuffer;
}

} // End of namespace QuickTimeModern
