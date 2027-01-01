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

void qdm2ProcessSubPacket11(Qdm2Decoder *decoder, Qdm2SubPacketNode *node, int32 bitCount) {
	Qdm2BitReader reader;
	int32 budget;

	reader.data = node ? node->packet->data : nullptr;
	reader.bytePosition = 0;
	reader.bitBuffer = 0;
	reader.bitCount = 0;
	reader.end = decoder->inputEnd;

	if (bitCount >= 32) {
		budget = qdm2BitsGetBits(&reader, 13);
		if (budget > 3)
			qdm2FillCodingMethodArray(&decoder->synthArea.coding.toneLevels[0][0][0],
			                                  &decoder->synthArea.coding.maskedLevels[0][0][0],
			                                  &decoder->work.decode.codingMethod[0][0][0], 2, decoder->codedChannels,
			                                  8 * budget, decoder->codingFlag, decoder->coefficientClass);
	}

	qdm2SynthfiltBuildSubbandSamples(decoder, &reader, bitCount, 0, 8);
}

void qdm2FillCodingMethodArray(const uint8 *toneLevels, uint8 *maskedLevels, uint8 *codingMethod, int32 count, int32 channels,
	int32 bitBudget, int32 codingFlag, int32 coefficientClass) {
	int32 slots;
	int32 channel;
	int32 band;
	int32 slot;
	int32 row;
	int32 previous;
	int32 twoBelow;
	int32 oneBelow;
	int32 oneAbove;
	int32 level;
	int32 sum;
	int32 scale;
	int32 rate;
	int32 value;
	int32 method;

	slots = 128 / count;

	if (codingFlag) {
		for (channel = 0; channel < channels; ++channel) {
			for (band = 0; band < 30; ++band) {
				for (slot = 0; slot < slots; ++slot)
					codingMethod[(band + 30 * channel) * 64 + slot] = (uint8)kQdm2DefaultCodingMethod[coefficientClass][band];
			}
		}
	} else {
		for (channel = 0; channel < channels; ++channel) {
			for (band = 0; band < 30; ++band) {
				row = (band + 30 * channel) * 64;

				for (slot = 1; slot < slots; ++slot) {
					previous = (int8)toneLevels[row + slot - 1] - 10;
					if (previous < 0)
						previous = 0;

					twoBelow = 0;
					oneBelow = 0;
					oneAbove = 0;

					if (band >= 2) {
						twoBelow = (int8)toneLevels[row - 128 + slot] + kQdm2MaskingOffsets[band][0] - 6;
						if (twoBelow < 0)
							twoBelow = 0;
					}

					if (band >= 1) {
						oneBelow = (int8)toneLevels[row - 64 + slot] + kQdm2MaskingOffsets[band][1] - 6;
						if (oneBelow < 0)
							oneBelow = 0;
					}

					if (band < 29) {
						oneAbove = (int8)toneLevels[row + 64 + slot] + kQdm2MaskingOffsets[band][3] - 6;
						if (oneAbove < 0)
							oneAbove = 0;
					}

					level = 2 * (int8)toneLevels[row + slot] - oneAbove - oneBelow - twoBelow - previous;
					if (level < 0)
						level = 0;

					maskedLevels[row + slot] = (uint8)level;
				}

				maskedLevels[row] = maskedLevels[row + 1];
			}
		}

		sum = 0;
		if (channels > 0) {
			for (channel = 0; channel < channels; ++channel) {
				for (band = 0; band < 30; ++band) {
					for (slot = 0; slot < slots; ++slot)
						sum += (int8)maskedLevels[(band + 30 * channel) * 64 + slot];
				}
			}

			if (sum)
				scale = (bitBudget * 256) / sum;
			else
				scale = 256;
		} else {
			scale = 256;
		}

		rate = 10 * scale / 20;

		for (channel = 0; channel < channels; ++channel) {
			for (band = 0; band < 30; ++band) {
				for (slot = 0; slot < slots; ++slot) {
					row = (band + 30 * channel) * 64 + slot;
					value = (int32)((uint32)(int32)(int8)maskedLevels[row] * (uint32)rate * 10u) / 256;

					switch (band) {
					case 0:
						if (value >= 30)
							value += 15;
						else
							value = 45;

						break;
					case 1:
						if (value < 24)
							value = 24;

						value += 10;
						break;
					case 2:
					case 3:
					case 4:
						if (value < 16)
							value = 16;

						break;
					default:
						break;
					}

					if (value > 5) {
						if (value > 10) {
							if (value > 16)
								value = value > 24 ? 30 : 24;
							else
								value = 16;
						} else {
							value = 10;
						}
					} else {
						value = 0;
					}

					codingMethod[row] = (uint8)value;
				}
			}
		}

		for (band = 0; band < 30; ++band)
			qdm2FixCodingMethodArray(band, channels, codingMethod, count);

		for (channel = 0; channel < channels; ++channel) {
			for (band = 0; band < 30; ++band) {
				for (slot = 0; slot < slots; ++slot) {
					row = (band + 30 * channel) * 64 + slot;
					method = (int8)codingMethod[row];

					if (band < 10) {
						if (band < 2) {
							if (method < 30)
								codingMethod[row] = 30;
						} else if (method < 16) {
							codingMethod[row] = 16;
						}
					} else if (method < 10) {
						codingMethod[row] = 10;
					}
				}
			}
		}
	}
}

void qdm2FixCodingMethodArray(int32 group, int32 channels, uint8 *codingMethod, int32 count) {
	int32 slots;
	int32 channel;
	int32 position;
	int32 method;
	int32 runLimit;
	int32 fillValue;
	int32 run;
	int32 index;
	uint8 *row;

	if (channels > 0) {
		slots = 128 / count;

		for (channel = 0; channel < channels; ++channel) {
			row = codingMethod + group * 64 + channel * 1920;
			position = 0;

			if (slots > 0) {
				do {
					method = (int8)row[position];

					switch (method) {
					case 8:
						runLimit = 10;
						fillValue = 10;
						break;
					case 10:
						runLimit = 1;
						fillValue = 16;
						break;
					case 16:
						runLimit = 5;
						fillValue = 24;
						break;
					case 24:
						runLimit = 3;
						fillValue = 30;
						break;
					case 30:
						runLimit = 1;
						fillValue = 30;
						break;
					default:
						runLimit = 1;
						fillValue = 8;
						break;
					}

					run = 0;

					while (runLimit > 0 && position + run < 128) {
						if ((int8)row[position + run] > method) {
							for (index = 0; index < run; ++index)
								row[position + index] = (uint8)fillValue;

							run = 0;
							break;
						}

						row[position + run] = (uint8)method;
						++run;
						if (run >= runLimit)
							break;
					}

					position += run;
				} while (position < slots);
			}
		}
	}
}

} // End of namespace QuickTimeModern
