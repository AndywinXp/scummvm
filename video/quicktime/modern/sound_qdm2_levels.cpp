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

static inline float toneGainWithCodingFlag(int32 level) {
	if (level >= 0)
		return kQdm2LevelGainA[level & 0x3F];

	return 0.0f;
}

static inline float toneGainWithoutCodingFlag(int32 level) {
	if (level > 0)
		return kQdm2LevelGainB[level & 0x3F];

	return 0.0f;
}

int32 qdm2AverageQuantizedCoeffs(Qdm2Decoder *decoder) {
	int32 rows;
	int32 channel;
	int32 row;
	int32 index;
	int32 sum;
	int32 average;

	switch (decoder->subSampling) {
	case 0:
		rows = kQdm2CoefficientRowOfSubband[decoder->rateClass][7] + 1;
		break;
	case 1:
		rows = kQdm2CoefficientRowOfSubband[decoder->rateClass][15] + 1;
		break;
	case 2:
		rows = kQdm2CoefficientRowOfSubband[decoder->rateClass][29] + 1;
		break;
	default:
		rows = 0;
		break;
	}

	for (channel = 0; channel < decoder->codedChannels; ++channel) {
		for (row = 0; row < rows; ++row) {
			sum = 0;
			for (index = 0; index < 8; ++index)
				sum += (int8)decoder->quantizedCoefficients[channel][row][index];

			average = sum / 8;
			if (average > 0)
				--average;

			for (index = 0; index < 8; ++index)
				decoder->quantizedCoefficients[channel][row][index] = (uint8)average;
		}
	}

	return decoder->codedChannels;
}

int32 qdm2InitQuantizedCoeffsElem0(Qdm2Decoder *decoder, uint8 *coefficients, int32 count, Qdm2BitReader *reader, int32 bitCount) {
	int32 value;
	int32 position;
	int32 run;
	int32 code;
	int32 next;
	int32 end;
	int32 index;
	int32 difference;

	if (qdm2BitsBitsLeft(reader, bitCount) >= 16) {
		value = qdm2GetVlc(decoder->vlcTables[0], 0, reader);
		coefficients[0] = (uint8)value;
		position = 0;

		if (count != 1) {
			do {
				if (qdm2BitsBitsLeft(reader, bitCount) < 16)
					break;

				run = qdm2GetVlc(decoder->vlcTables[2], 0, reader) + 1;
				if (qdm2BitsBitsLeft(reader, bitCount) < 16)
					break;

				code = qdm2GetVlc(decoder->vlcTables[1], 0, reader);
				if (code & 1)
					next = value + (code + 1) / 2;
				else
					next = value - code / 2;

				end = position + run;
				difference = next - value;

				for (index = position + 1; index <= end; ++index) {
					if (index < count)
						coefficients[index] = (uint8)(value + (int8)((index * difference - position * difference) / run));
				}

				value = next;
				position = end;
			} while (position != count - 1);
		}
	}

	return 0;
}

int32 qdm2ProcessSubPacket9(Qdm2Decoder *decoder, Qdm2SubPacketNode *node) {
	Qdm2BitReader reader;
	int32 rows;
	int32 row;
	int32 channel;
	int32 index;

	reader.data = node->packet->data;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;

	switch (decoder->subSampling) {
	case 0:
		rows = kQdm2CoefficientRowOfSubband[decoder->rateClass][7] + 1;
		break;
	case 1:
		rows = kQdm2CoefficientRowOfSubband[decoder->rateClass][15] + 1;
		break;
	case 2:
		rows = kQdm2CoefficientRowOfSubband[decoder->rateClass][29] + 1;
		break;
	default:
		rows = 0;
		break;
	}

	if (rows > 1) {
		for (row = 1; row < rows; ++row) {
			for (channel = 0; channel < decoder->codedChannels; ++channel)
				qdm2InitQuantizedCoeffsElem0(decoder, decoder->quantizedCoefficients[channel][row], 8, &reader, 8 * node->packet->size + 16);
		}
	}

	for (channel = 0; channel < decoder->codedChannels; ++channel) {
		for (index = 0; index < 8; ++index)
			decoder->quantizedCoefficients[channel][0][index] = 0;
	}

	return decoder->codedChannels > 0 ? decoder->codedChannels : 0;
}

int32 qdm2InitToneLevelDequantization(Qdm2Decoder *decoder, Qdm2BitReader *reader, int32 bitCount) {
	int32 channel;
	int32 rows;
	int32 row;
	int32 group;
	int32 index;
	int32 value;

	for (channel = 0; channel < decoder->codedChannels; ++channel) {
		qdm2InitQuantizedCoeffsElem0(decoder, decoder->quantizedCoefficients[channel][0], 8, reader, bitCount);

		if (qdm2BitsBitsLeft(reader, bitCount) < 16) {
			for (index = 0; index < 8; ++index)
				decoder->quantizedCoefficients[channel][0][index] = 0;

			break;
		}
	}

	switch (decoder->subSampling) {
	case 0:
		rows = kQdm2LevelHigh1RowOfSubband[7] + 1;
		break;
	case 1:
		rows = kQdm2LevelHigh1RowOfSubband[15] + 1;
		break;
	case 2:
		rows = kQdm2LevelHigh1RowOfSubband[29] + 1;
		break;
	default:
		rows = 0;
		break;
	}

	for (row = 0; row < rows; ++row) {
		for (channel = 0; channel < decoder->codedChannels; ++channel) {
			for (group = 0; group < 8; ++group) {
				if (qdm2BitsBitsLeft(reader, bitCount) < 1)
					break;

				if (qdm2BitsGetBit(reader)) {
					for (index = 0; index < 8; ++index) {
						if (qdm2BitsBitsLeft(reader, bitCount) < 16)
							break;

						value = qdm2GetVlc(decoder->vlcTables[11], 0, reader);
						decoder->work.decode.levels.levelHi1[channel][row][group][index] = (uint8)value;
					}
				} else {
					for (index = 0; index < 8; ++index)
						decoder->work.decode.levels.levelHi1[channel][row][group][index] = 0;
				}
			}
		}
	}

	switch (decoder->subSampling) {
	case 0:
		rows = kQdm2LevelHigh2IndexOfSubband[7] + 1;
		break;
	case 1:
		rows = kQdm2LevelHigh2IndexOfSubband[15] + 1;
		break;
	case 2:
		rows = kQdm2LevelHigh2IndexOfSubband[29] + 1;
		break;
	default:
		rows = 0;
		break;
	}

	for (row = 0; row < rows; ++row) {
		for (channel = 0; channel < decoder->codedChannels; ++channel) {
			if (qdm2BitsBitsLeft(reader, bitCount) < 16)
				break;

			value = qdm2GetVlc(decoder->vlcTables[13], 0, reader);
			decoder->work.decode.levels.levelHi2[channel][row] = (uint8)value;

			if (row <= kQdm2LevelMidSubband[25] - kQdm2LevelMidSubband[0] - 6) {
				for (index = 0; index < 8; ++index)
					decoder->work.decode.levels.levelMid[channel][row][index] = 0xF0;
			} else {
				decoder->work.decode.levels.levelHi2[channel][row] = (uint8)(value - 16);
			}
		}
	}

	switch (decoder->subSampling) {
	case 0:
		rows = kQdm2LevelHigh2IndexOfSubband[7] + 1;
		break;
	case 1:
		rows = kQdm2LevelHigh2IndexOfSubband[15] + 1;
		break;
	case 2:
		rows = kQdm2LevelHigh2IndexOfSubband[23] + 1;
		break;
	default:
		rows = 0;
		break;
	}

	for (row = 0; row < rows; ++row) {
		for (channel = 0; channel < decoder->codedChannels; ++channel) {
			for (index = 0; index < 8; ++index) {
				if (qdm2BitsBitsLeft(reader, bitCount) < 16)
					break;

				decoder->work.decode.levels.levelMid[channel][row][index] = (uint8)(qdm2GetVlc(decoder->vlcTables[12], 0, reader) - 32);
			}
		}
	}

	return 0;
}

int32 qdm2FillToneLevelArray(Qdm2Decoder *decoder, int32 hasLevels) {
	int32 channel;
	int32 band;
	int32 bands;
	int32 index;
	int32 slot;
	int32 row;
	int32 sum;
	int32 level;
	int32 corrections;

	for (channel = 0; channel < decoder->codedChannels; ++channel) {
		for (band = 0; band < 30; ++band) {
			for (index = 0; index < 8; ++index) {
				row = kQdm2LevelRowOfSubband[decoder->rateClass][band];

				if (row >= kQdm2LevelRowCount[decoder->rateClass] - 1) {
					sum = (int8)decoder->quantizedCoefficients[channel][row][index] * kQdm2LevelRowWeight[decoder->rateClass][row][band];
				} else {
					sum = kQdm2LevelRowWeight[decoder->rateClass][row][band] * (int8)decoder->quantizedCoefficients[channel][row][index] +
					      kQdm2LevelRowWeight[decoder->rateClass][row + 1][band] * (int8)decoder->quantizedCoefficients[channel][row + 1][index];
				}

				decoder->work.decode.levels.levelBase[channel][band][index] = (uint8)(sum / 256);
			}
		}
	}

	bands = 8 << decoder->subSampling;
	if (bands > 30)
		bands = 30;

	// corrections: 0 none, 1 the coarse one, 2 the coarse and the fine one, 3 the coarse, middle and
	// fine ones
	for (band = 0; band < bands; ++band) {
		if (decoder->codingFlag && !hasLevels) {
			corrections = 0;
		} else if (band < 4 || band > 23) {
			if (band < kQdm2LevelMidSubband[0]) {
				if (band < kQdm2LevelSplitThreshold[0])
					corrections = 0;
				else
					corrections = 1;
			} else {
				corrections = 2;
			}
		} else {
			corrections = 3;
		}

		for (channel = 0; channel < decoder->codedChannels; ++channel) {
			for (slot = 0; slot < 64; ++slot) {
				level = (int8)decoder->work.decode.levels.levelBase[channel][band][slot / 8];

				if (corrections >= 1)
					level -= (int8)decoder->work.decode.levels.levelHi1[channel][kQdm2LevelHigh1RowOfSubband[band]][slot / 8][slot % 8];

				if (corrections == 3)
					level -= (int8)decoder->work.decode.levels.levelMid[channel][kQdm2LevelHigh2IndexOfSubband[band]][slot / 8];

				if (corrections >= 2)
					level -= (int8)decoder->work.decode.levels.levelHi2[channel][kQdm2LevelHigh2IndexOfSubband[band]];

				decoder->synthArea.coding.toneLevels[channel][band][slot] = (uint8)level;

				if (decoder->codingFlag)
					decoder->work.decode.toneLevel[channel][band][slot] = toneGainWithCodingFlag(level);
				else
					decoder->work.decode.toneLevel[channel][band][slot] = toneGainWithoutCodingFlag(level);
			}
		}
	}

	return bands;
}

} // End of namespace QuickTimeModern
