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

// The expression the original evaluates inline; not a function of the original.
static inline float fftToneGain(int32 codingFlag, int32 exponent) {
	if (exponent < 0)
		return 0.0f;

	if (codingFlag)
		return kQdm2LevelGainA[exponent & 0x3F];

	return kQdm2LevelGainB[exponent & 0x3F];
}

int32 qdm2FftAddNoiseSpectrum(Qdm2Decoder *decoder, int32 groupIndex, float *samplesIm, float *samplesRe) {
	int32 band;
	int32 channel;
	int32 result;

	band = groupIndex >> 1;
	result = band;

	if (groupIndex % 2 == 0) {
		if (decoder->outputChannels == decoder->codedChannels) {
			for (channel = 0; channel < decoder->codedChannels; ++channel) {
				qdm2SynthesizeNoise(decoder, channel, decoder->bandLevels[channel][band], nullptr, samplesIm + 256 * channel, samplesRe + 256 * channel);
				result = decoder->codedChannels;
			}
		} else {
			return qdm2SynthesizeNoise(decoder, 0, decoder->bandLevels[0][band], decoder->bandLevels[1][band], samplesIm, samplesRe);
		}
	}

	return result;
}

int32 qdm2FftStartTone(Qdm2Decoder *decoder, int32 offset, int32 toneClass, int32 channel, int32 exponent, int32 phase) {
	Qdm2FftTone tone;
	int32 channelIndex;
	int32 shift;
	int32 bin;
	int32 subBin;
	float level;

	if (decoder->outputChannels == 1)
		channelIndex = 0;
	else
		channelIndex = channel;

	shift = 4 - toneClass;
	bin = offset >> shift;
	if (bin >= decoder->toneLimit)
		return bin;

	if (bin >= 2)
		tone.cutoff = (int16)((bin >= 60) + 2);
	else
		tone.cutoff = (int16)bin;

	subBin = offset - (bin << shift);
	level = fftToneGain(decoder->codingFlag, exponent);
	if (decoder->hasNoise)
		level = level + level;

	tone.level = level;
	tone.samplesIm = &decoder->work.fft.samplesIm[channelIndex * 256 + bin];
	tone.samplesRe = &decoder->work.fft.samplesRe[channelIndex * 256 + bin];
	tone.table = kQdm2ToneTable[toneClass][subBin];
	tone.phase = (phase << 6) - (bin << 8) - 128;
	tone.phaseShift = (2 * offset + 1) << (7 - shift);
	tone.toneClass = toneClass;
	tone.timeIndex = 0;

	return qdm2FftGenerateTone(decoder, &tone);
}

int32 qdm2FftGenerateTone(Qdm2Decoder *decoder, Qdm2FftTone *tone) {
	int32 timeIndex;
	int32 cutoff;
	int32 offsetFirst;
	int32 offsetSecond;
	float signFirst;
	float signSecond;
	double amplitude;
	float a;
	float b;
	double a0;
	double a1;
	double a3;
	float a2;
	float a4;
	float b0;
	float b1;
	float b2;
	float b3;
	float b4;
	const float *coefficients;
	float *im;
	float *re;

	timeIndex = tone->timeIndex;
	tone->phase += tone->phaseShift;
	cutoff = tone->cutoff;
	signFirst = kQdm2ToneSigns[cutoff][0];
	signSecond = kQdm2ToneSigns[cutoff][1];
	offsetFirst = kQdm2ToneOffsets[cutoff][0];
	offsetSecond = kQdm2ToneOffsets[cutoff][1];

	amplitude = (double)gQdm2FftEnvelope[tone->toneClass][timeIndex] * tone->level;
	a = (float)(amplitude * gQdm2SineTable[tone->phase & 0x1FF]);
	b = (float)(amplitude * gQdm2SineTable[(tone->phase + 128) & 0x1FF]);
	im = tone->samplesIm;
	re = tone->samplesRe;

	if (tone->toneClass >= 3 || tone->cutoff >= 3) {
		im[0] = (float)((double)a + im[0]);
		im[1] = (float)((double)im[1] - a);
		re[0] = (float)((double)b + re[0]);
		re[1] = (float)((double)re[1] - b);
	} else {
		coefficients = tone->table;
		a0 = (double)a * coefficients[0];
		b0 = (float)((double)b * coefficients[0]);
		a1 = (double)a * coefficients[1];
		b1 = (float)((double)b * coefficients[1]);
		a2 = (float)((double)a * coefficients[2]);
		b2 = (float)((double)b * coefficients[2]);
		a3 = (double)a * coefficients[3];
		b3 = (float)((double)b * coefficients[3]);
		a4 = (float)((double)a * coefficients[4]);
		b4 = (float)((double)b * coefficients[4]);

		im[offsetSecond] = (float)((double)im[offsetSecond] - (double)signSecond * a4);
		re[offsetSecond] = (float)((double)re[offsetSecond] - b4);
		im[offsetFirst] = (float)((a3 - a0) * signFirst + im[offsetFirst]);
		re[offsetFirst] = (float)((double)b3 - b0 + re[offsetFirst]);
		im[0] = (float)((double)a - a2 - a3 + im[0]);
		re[0] = (float)((double)b - b2 - b3 + re[0]);
		im[1] = (float)((double)a4 + a1 - a + im[1]);
		re[1] = (float)((double)b4 + b1 - b + re[1]);
		im[2] = (float)(a0 - a1 + im[2]);
		re[2] = (float)((double)b0 - b1 + re[2]);
		im[3] = (float)(a2 + im[3]);
		re[3] = (float)(b2 + re[3]);
	}

	++tone->timeIndex;

	if (tone->timeIndex < (1 << (5 - tone->toneClass)) - 1) {
		decoder->fftTones[decoder->fftToneWriteIndex] = *tone;
		decoder->fftToneWriteIndex = (decoder->fftToneWriteIndex + 1) % kQdm2FftToneCapacity;
	}

	return 0;
}

int32 qdm2FftBuildFrameSpectrum(Qdm2Decoder *decoder, int32 groupIndex) {
	int32 channel;
	int32 position;
	int32 bin;
	double mean;
	const Qdm2FftCoefficient *coefficient;
	float *re;

	for (channel = 0; channel < decoder->outputChannels; ++channel) {
		memset(&decoder->work.fft.samplesIm[channel * 256], 0, 4 * (size_t)decoder->groupSizeCopy);
		memset(&decoder->work.fft.samplesRe[channel * 256], 0, 4 * (size_t)decoder->groupSizeCopy);
	}

	if (decoder->hasNoise)
		qdm2FftAddNoiseSpectrum(decoder, groupIndex, decoder->work.fft.samplesIm, decoder->work.fft.samplesRe);

	position = decoder->fftCoefficientFirst[4];

	if (position >= 0 && position < decoder->fftCoefficientLimit[4]) {
		do {
			coefficient = &decoder->fftCoefficients[position];
			if (coefficient->subPacket != groupIndex)
				break;

			qdm2FftAddToneCoefficient(decoder, coefficient->offset, coefficient->channel, coefficient->exponent,
			                                  coefficient->phase, decoder->work.fft.samplesIm,
			                                  decoder->work.fft.samplesRe);
			++position;
		} while (position < decoder->fftCoefficientLimit[4]);
	}

	decoder->fftCoefficientFirst[4] = position;

	if (decoder->hasNoise) {
		for (channel = 0; channel < decoder->outputChannels; ++channel) {
			re = &decoder->work.fft.samplesRe[channel * 256];

			for (bin = 0; bin < decoder->toneLimit; bin += 8) {
				mean = (double)re[bin + 5];
				mean += re[bin + 2];
				mean += re[bin + 4];
				mean += re[bin];
				mean += re[bin + 7];
				mean += re[bin + 3];
				mean += re[bin + 6];
				mean += re[bin + 1];
				mean *= 0.125;

				re[bin] = (float)((double)re[bin] - mean);
				re[bin + 1] = (float)((double)re[bin + 1] - mean);
				re[bin + 2] = (float)((double)re[bin + 2] - mean);
				re[bin + 3] = (float)((double)re[bin + 3] - mean);
				re[bin + 4] = (float)((double)re[bin + 4] - mean);
				re[bin + 5] = (float)((double)re[bin + 5] - mean);
				re[bin + 6] = (float)((double)re[bin + 6] - mean);
				re[bin + 7] = (float)((double)re[bin + 7] - mean);
			}
		}

		return decoder->outputChannels;
	}

	return 0;
}

int32 qdm2FftAddToneCoefficient(Qdm2Decoder *decoder, int32 offset, int32 channel, int32 exponent, int32 phase, float *samplesIm, float *samplesRe) {
	int32 channelIndex;
	int32 angle;
	int32 index;
	double level;
	float sine;
	double cosine;

	if (decoder->outputChannels == 1)
		channelIndex = 0;
	else
		channelIndex = channel;

	angle = phase << 6;
	level = fftToneGain(decoder->codingFlag, exponent);
	if (decoder->hasNoise)
		level = level + level;

	sine = (float)(level * gQdm2SineTable[angle & 0x1FF]);
	cosine = level * gQdm2SineTable[(angle + 128) & 0x1FF];
	index = offset + (channelIndex << 8);

	samplesIm[index] = (float)((double)sine + samplesIm[index]);
	samplesIm[index + 1] = (float)((double)samplesIm[index + 1] - sine);
	samplesRe[index] = (float)(cosine + samplesRe[index]);
	samplesRe[index + 1] = (float)((double)samplesRe[index + 1] - cosine);

	return index;
}

void qdm2FftInitCoefficient(Qdm2Decoder *decoder, int32 subPacket, int32 offset, int32 index, int32 channel, int32 exponent, int32 phase) {
	Qdm2FftCoefficient *coefficient;

	if (decoder->fftCoefficientCount >= kQdm2FftCoefficientCapacity)
		return;

	if (decoder->fftCoefficientFirst[index] < 0)
		decoder->fftCoefficientFirst[index] = decoder->fftCoefficientCount;

	if (subPacket >= 16)
		subPacket -= 16;

	coefficient = &decoder->fftCoefficients[decoder->fftCoefficientCount];
	coefficient->subPacket = (int16)subPacket;
	coefficient->channel = (uint8)channel;
	coefficient->offset = (int16)offset;
	coefficient->exponent = (int16)exponent;
	coefficient->phase = (uint8)phase;
	++decoder->fftCoefficientCount;
}

int32 qdm2CalculateFft(Qdm2Decoder *decoder, int32 channel) {
	float *buffer;
	float scale;
	int32 index;
	int32 stride;

	buffer = decoder->work.fft.complexBuffer;

	if (decoder->outputChannels == 1 && decoder->codedChannels == 2)
		scale = 0.25f;
	else
		scale = 0.5f;

	for (index = 0; index < decoder->groupSizeCopy; ++index) {
		buffer[2 * index] = (float)((double)decoder->work.fft.samplesRe[256 * channel + index] * scale);
		buffer[2 * index + 1] = (float)((double)decoder->work.fft.samplesIm[256 * channel + index] * scale);
	}

	buffer[0] = (float)((double)buffer[0] + buffer[0]);
	buffer[2 * index] = 0.0f;
	buffer[2 * index + 1] = 0.0f;
	qdm2CcsFft(buffer, decoder->groupOrder);

	if (decoder->outputChannels == 1)
		stride = 1;
	else
		stride = 2;

	for (index = 0; index < decoder->fftFrameSize; ++index)
		decoder->pcmBuffer[channel + stride * index] = (float)((double)buffer[index] + decoder->pcmBuffer[channel + stride * index]);

	return 0;
}

int32 qdm2FftToneSynthesizer(Qdm2Decoder *decoder, int32 groupIndex) {
	int32 writeIndex;
	int32 toneClass;
	int32 position;
	const Qdm2FftCoefficient *coefficient;

	writeIndex = decoder->fftToneWriteIndex;

	if (decoder->fftToneReadIndex != writeIndex) {
		do {
			qdm2FftGenerateTone(decoder, &decoder->fftTones[decoder->fftToneReadIndex]);
			decoder->fftToneReadIndex = (decoder->fftToneReadIndex + 1) % kQdm2FftToneCapacity;
		} while (decoder->fftToneReadIndex != writeIndex);
	}

	for (toneClass = 0; toneClass < 4; ++toneClass) {
		position = decoder->fftCoefficientFirst[toneClass];

		if (position >= 0 && position < decoder->fftCoefficientLimit[toneClass]) {
			do {
				coefficient = &decoder->fftCoefficients[position];
				if (coefficient->subPacket != groupIndex)
					break;

				qdm2FftStartTone(decoder, coefficient->offset, toneClass, coefficient->channel, coefficient->exponent, coefficient->phase);
				++position;
			} while (position < decoder->fftCoefficientLimit[toneClass]);
		}

		decoder->fftCoefficientFirst[toneClass] = position;
	}

	return toneClass;
}

void qdm2DecodeFftPacketList(Qdm2Decoder *decoder, Qdm2SubPacketNode *list) {
	Qdm2BitReader reader;
	Qdm2SubPacketNode *node;
	int32 type;
	int32 secondTable;
	int32 toneClass;
	int32 index;
	int32 *previousLimit;

	decoder->fftCoefficientCount = 0;
	for (index = 0; index < 5; ++index)
		decoder->fftCoefficientFirst[index] = -1;

	node = list;

	while (node->packet) {
		reader.data = node->packet->data;
		reader.bytePosition = 0;
		reader.bitBuffer = 0;
		reader.bitCount = 0;
		reader.end = decoder->inputEnd;
		type = node->packet->type;

		switch (type) {
		case 32:
		case 33:
		case 34:
		case 35:
		case 36:
		case 37:
		case 38:
		case 39:
		case 46:
		case 47:
			secondTable = 1;
			break;
		default:
			secondTable = 0;
			break;
		}

		switch (type) {
		case 17:
		case 18:
		case 19:
		case 20:
		case 21:
		case 22:
		case 23:
		case 33:
		case 34:
		case 35:
		case 36:
		case 37:
		case 38:
		case 39:
			if (type >= 33)
				toneClass = decoder->subSampling + 37 - type;
			else
				toneClass = decoder->subSampling + 21 - type;

			if (toneClass >= 0 && toneClass <= 4)
				qdm2FftDecodeTones(decoder, toneClass, &reader, secondTable);

			break;
		case 31:
			for (index = 0; index <= 4; ++index)
				qdm2FftDecodeTones(decoder, index, &reader, secondTable);

			break;
		case 46:
			for (index = 0; index < 6; ++index)
				decoder->fftLevelExp[index] = (int32)qdm2BitsGetBits(&reader, 6);

			for (index = 0; index <= 4; ++index)
				qdm2FftDecodeTones(decoder, index, &reader, secondTable);

			break;
		case 47:
			for (index = 0; index < 6; ++index)
				decoder->fftLevelExp[index] = qdm2GetVlc(decoder->vlcTables[6], 0, &reader);

			for (index = 0; index <= 4; ++index)
				qdm2FftDecodeTones(decoder, index, &reader, secondTable);

			break;
		default:
			break;
		}

		if (!node->next)
			break;

		node = node->next;
	}

	previousLimit = nullptr;

	for (index = 0; index < 5; ++index) {
		if (decoder->fftCoefficientFirst[index] >= 0) {
			if (previousLimit)
				*previousLimit = decoder->fftCoefficientFirst[index];

			previousLimit = &decoder->fftCoefficientLimit[index];
		}
	}

	if (previousLimit)
		*previousLimit = decoder->fftCoefficientCount;
}

// A tone past the tone limit is not appended, so its exponent is not used.
int32 qdm2FftDecodeTones(Qdm2Decoder *decoder, int32 level, Qdm2BitReader *reader, int32 secondTable) {
	int32 position;
	int32 run;
	int32 tones;
	int32 coefficientBase;
	int32 shift;
	int32 stride;
	int32 code;
	int32 limit;
	int32 tree;
	int32 channelBits;
	int32 exponent;
	int32 phase;
	int32 secondExponent;
	int32 secondPhase;

	position = 0;
	run = 1;
	tones = 0;
	coefficientBase = decoder->hasNoise ? 0 : 2;
	shift = 4 - level;
	stride = 1 << (decoder->fftOrderCopy - level - 1);

	for (;;) {
		if (decoder->codingFlag) {
			do {
				code = qdm2GetVlc(decoder->vlcTables[16 + shift], 1, reader);
				if (code > 1)
					break;

				run = 1;

				if (code) {
					position += 8 * stride;
					tones += 8 << shift;
				} else {
					position += stride;
					tones += 1 << shift;
				}
			} while (position < decoder->fftSizeCopy);

			run = run + code - 2;
		} else {
			run += qdm2GetVlc(decoder->vlcTables[7], 1, reader);
			limit = stride - 1;

			if (run >= limit) {
				do {
					run += 1 - limit;
					position += stride;
					tones += 1 << shift;
				} while (run >= limit);
			}
		}

		if (position >= decoder->fftSizeCopy)
			return 0;

		tree = run >> shift;

		if (decoder->codedChannels > 1)
			channelBits = qdm2BitsGetBits(reader, 2);
		else
			channelBits = 0;

		if (secondTable)
			exponent = qdm2GetVlc(decoder->vlcTables[6], 0, reader);
		else
			exponent = qdm2GetVlc(decoder->vlcTables[5], 0, reader);

		if (tree >= 0 && tree < 256)
			exponent += decoder->fftLevelExp[kQdm2LevelGroupOfTone[tree]];

		if (exponent < 0)
			exponent = 0;

		phase = qdm2BitsGetBits(reader, 3);
		secondExponent = 0;
		secondPhase = 0;

		if (channelBits > 1) {
			secondExponent = exponent - qdm2GetVlc(decoder->vlcTables[8], 0, reader);
			secondPhase = phase - qdm2GetVlc(decoder->vlcTables[9], 0, reader);
			if (secondPhase < 0)
				secondPhase += 8;
		}

		if (tree + 1 <= decoder->toneLimit) {
			if (!decoder->fftSplit || level < 2) {
				qdm2FftInitCoefficient(decoder, tones + coefficientBase, run, level, channelBits & 1, exponent, phase);

				if (channelBits > 1)
					qdm2FftInitCoefficient(decoder, tones + coefficientBase, run, level, 1 - (channelBits & 1), secondExponent, secondPhase);
			}
		}

		++run;
	}
}

} // End of namespace QuickTimeModern
