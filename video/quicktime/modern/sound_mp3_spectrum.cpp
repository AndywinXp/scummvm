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

#include "video/quicktime/modern/sound_mp3_layer.h"

namespace QuickTimeModern {

namespace {

// The exponent of the requantisation of the values from 128 on
const double kRequantizeExponent = 1.3333333333333333;

} // End of anonymous namespace

// The symbol of the code that comes next: the tree of the table is walked two bits at a time, and
// the bits that were read beyond the code are given back
int Mp3LayerDecoder::decodeSymbol() {
	const int startBitsRead = _reservoir.bitsRead();
	const Mp3HuffmanNode *nodes = kMp3HuffmanTables[_huffmanTable].nodes;
	int group = 0;
	const Mp3HuffmanNode *node;

	for (;;) {
		const int pair = _reservoir.readBits(2);
		node = &nodes[pair + 4 * group];
		if (node->codeLength)
			break;

		group = node->value;
	}

	_reservoir.skipBits(startBitsRead + node->codeLength - _reservoir.bitsRead());
	return node->value;
}

// A value of a pair has its sign in the bit after the code, and a value of 15 has extra bits before
void Mp3LayerDecoder::decodePairWithLinbits(int *pair) {
	const int symbol = decodeSymbol();
	int x = (symbol >> 4) & 0xF;
	int y = symbol & 0xF;

	if (x == 15)
		x = _reservoir.readBits((uint)_linbits) + 15;

	if (x > 0 && _reservoir.readBits(1) == 1)
		x = -x;

	if (y == 15)
		y = _reservoir.readBits((uint)_linbits) + 15;

	if (y > 0 && _reservoir.readBits(1) == 1)
		y = -y;

	pair[0] = x;
	pair[1] = y;
}

// The four values are the bits of the symbol, the highest first
void Mp3LayerDecoder::decodeQuad(int *quad) {
	const int symbol = decodeSymbol();
	int v = (symbol >> 3) & 1;
	int w = (symbol >> 2) & 1;
	int x = (symbol >> 1) & 1;
	int y = symbol & 1;

	if (v > 0 && _reservoir.readBits(1) == 1)
		v = -v;

	if (w > 0 && _reservoir.readBits(1) == 1)
		w = -w;

	if (x > 0 && _reservoir.readBits(1) == 1)
		x = -x;

	if (y > 0 && _reservoir.readBits(1) == 1)
		y = -y;

	quad[0] = v;
	quad[2] = x;
	quad[1] = w;
	quad[3] = y;
}

// Fills the lines up to the end of the third region and returns it; a region whose table codes
// nothing is filled with zeros
int Mp3LayerDecoder::decodeBigValues(int *spectrum, const int *tableSelect, const int *regionEnds) {
	int line = 0;
	for (int region = 0; region < 3; region++) {
		const int tableIndex = tableSelect[region];
		_huffmanTable = tableIndex;

		if (kMp3HuffmanTables[tableIndex].nodes) {
			_linbits = kMp3HuffmanTables[tableIndex].linbits;
			if (_linbits == 0) {
				while (line < regionEnds[region]) {
					const int symbol = decodeSymbol();
					int x = (symbol >> 4) & 0xF;
					int y = symbol & 0xF;
					if (x > 0 && _reservoir.readBits(1) == 1)
						x = -x;

					if (y > 0 && _reservoir.readBits(1) == 1)
						y = -y;

					spectrum[line] = x;
					spectrum[line + 1] = y;
					line += 2;
				}
			} else {
				while (line < regionEnds[region]) {
					decodePairWithLinbits(spectrum + line);
					line += 2;
				}
			}
		} else {
			while (line < regionEnds[region]) {
				spectrum[line] = 0;
				line++;
			}
		}
	}

	return regionEnds[2];
}

// The bits read so far are counted by the reservoir since the scale factors; a group of four that
// goes past the length of the granule is dropped
int Mp3LayerDecoder::decodeCount1(int *spectrum, int count1Table, int firstLine, int part23Length) {
	int line = firstLine;
	_huffmanTable = count1Table;

	if (_reservoir.bitsRead() < part23Length) {
		int *quad = spectrum + firstLine;
		do {
			if (line > 572)
				break;

			decodeQuad(quad);
			quad += 4;
			line += 4;
		} while (_reservoir.bitsRead() < part23Length);
	}

	const int difference = part23Length - _reservoir.bitsRead();
	if (difference < 0)
		line -= 4;

	if (difference)
		_reservoir.skipBits(difference);

	int last = line - 1;
	while (last > 0 && !spectrum[last])
		last--;

	if (last + 1 < 576)
		memset(spectrum + last + 1, 0, sizeof(int) * (uint)(576 - (last + 1)));

	return last + 1;
}

void Mp3LayerDecoder::decodeHuffmanSpectrum(int *spectrum, Mp3GranuleInfo &granule) {
	const int *bands = bandBoundaries();
	int secondRegionEnd;
	int firstRegionEnd;
	int regionEnds[3];

	if (granule.windowSwitching && granule.blockType == 2) {
		secondRegionEnd = 576;
		if (granule.mixedBlock) {
			if (_params.isMpeg1)
				firstRegionEnd = bands[granule.region0Count + 1];
			else
				firstRegionEnd = bands[6] + 2 * (bands[27] - bands[26]);
		} else {
			firstRegionEnd = 3 * bands[23 + (granule.region0Count + 1) / 3];
		}
	} else {
		secondRegionEnd = bands[granule.region0Count + granule.region1Count + 2];
		firstRegionEnd = bands[granule.region0Count + 1];
	}

	regionEnds[0] = 2 * granule.bigValues;
	if (regionEnds[0] >= firstRegionEnd)
		regionEnds[0] = firstRegionEnd;

	regionEnds[1] = 2 * granule.bigValues;
	if (regionEnds[1] >= secondRegionEnd)
		regionEnds[1] = secondRegionEnd;

	regionEnds[2] = 2 * granule.bigValues;

	const int bigValuesEnd = decodeBigValues(spectrum, granule.tableSelect, regionEnds);
	const int codedLines = decodeCount1(spectrum, granule.count1TableSelect + 32, bigValuesEnd, granule.part23Length);
	granule.nonzeroLineCount = codedLines;

	if (!granule.windowSwitching || granule.blockType != 2)
		granule.longBandsOnly = 1;
	else if (granule.mixedBlock && codedLines <= bands[_params.isMpeg1 ? 7 : 5])
		granule.longBandsOnly = 1;
	else
		granule.longBandsOnly = 0;

	if (granule.longBandsOnly) {
		int band = 0;
		do {
			if (codedLines <= bands[band])
				break;

			band++;
		} while (band < 22);

		granule.longBandCount = band;
	} else {
		int band = 0;
		do {
			if (codedLines <= 3 * bands[23 + band])
				break;

			band++;
		} while (band < 13);

		granule.shortBandCount = band;
		granule.shortWindowBandCount[0] = band;
		granule.shortWindowBandCount[1] = band;
		granule.shortWindowBandCount[2] = band;

		// The last band of a window that holds a coded line
		for (int window = 0; window < 3; window++) {
			for (int lastBand = granule.shortBandCount - 1; lastBand >= 0; lastBand--) {
				const int start = bands[23 + lastBand];
				const int width = bands[24 + lastBand] - start;
				const int firstLine = 3 * start + window * width;
				const int endLine = firstLine + width;
				bool found = false;
				for (int line = firstLine; line < endLine; line++) {
					if (spectrum[line]) {
						found = true;
						break;
					}
				}

				if (found) {
					granule.shortWindowBandCount[window] = lastBand + 1;
					break;
				}
			}
		}
	}
}

// sign(q) * |q|^(4/3) * scale[exponent]; |q|^(4/3) comes from a table for |q| below 128. An exponent
// of 128 or more (a negative one) clears the lines.
void Mp3LayerDecoder::requantizeBand(const int *quantized, float *spectrum, int firstLine, int endLine, uint exponent) {
	if (exponent >= 0x80) {
		if (firstLine < endLine)
			memset(spectrum + firstLine, 0, sizeof(float) * (uint)(endLine - firstLine));

		return;
	}

	const double scale = kMp3RequantizeScale[exponent];
	for (int line = firstLine; line < endLine; line++) {
		const int magnitude = ABS(quantized[line]);
		if (magnitude) {
			double value;
			if (magnitude >= 128)
				value = pow((double)magnitude, kRequantizeExponent);
			else
				value = kMp3Pow43[magnitude];

			value = value * scale;
			if (quantized[line] <= 0)
				value = -value;

			spectrum[line] = (float)value;
		} else {
			spectrum[line] = 0.0f;
		}
	}
}

void Mp3LayerDecoder::requantizeSpectrum(const int *quantized, float *spectrum, const Mp3GranuleInfo &granule, const Mp3ScaleFactors &factors) {
	const int *bands = bandBoundaries();

	if (granule.windowSwitching && granule.blockType == 2) {
		int band = 0;
		if (granule.mixedBlock) {
			for (band = 0; band < (_params.isMpeg1 ? 8 : 6); band++) {
				requantizeBand(quantized, spectrum, bands[band], bands[band + 1],
					(uint)(2 * (granule.scalefacScale + 1) * (factors.longBand[band] + granule.preflag * kMp3Pretab[band]) + 210 - granule.globalGain));
			}

			band = 3;
		}

		if (!granule.mixedBlock || !granule.longBandsOnly) {
			for (; band < granule.shortBandCount; band++) {
				const int width = bands[24 + band] - bands[23 + band];
				int offset = 0;
				for (int window = 0; window < 3; window++) {
					const int firstLine = offset + 3 * bands[23 + band];
					const int gain = 2 * (factors.shortBand[window][band] * (granule.scalefacScale + 1) + 4 * granule.subblockGain[window]);
					requantizeBand(quantized, spectrum, firstLine, firstLine + width, (uint)(gain + 210 - granule.globalGain));
					offset += width;
				}
			}
		}
	} else {
		for (int band = 0; band < granule.longBandCount; band++) {
			requantizeBand(quantized, spectrum, bands[band], bands[band + 1],
				(uint)(2 * (granule.scalefacScale + 1) * (factors.longBand[band] + granule.preflag * kMp3Pretab[band]) + 210 - granule.globalGain));
		}
	}

	if (granule.nonzeroLineCount < 576)
		memset(spectrum + granule.nonzeroLineCount, 0, sizeof(float) * (uint)(576 - granule.nonzeroLineCount));
}

// The lines come window by window inside every short band (from band 3 on for a mixed block) and are
// written again as interleaved triples
void Mp3LayerDecoder::reorderShortBlockSpectrum(float *spectrum, const Mp3GranuleInfo &granule) {
	if (!granule.windowSwitching || granule.blockType != 2)
		return;

	const int *bands = bandBoundaries();
	for (int band = granule.mixedBlock ? 3 : 0; band < 13; band++) {
		const int firstLine = 3 * bands[23 + band];
		const int width = (3 * bands[24 + band] - firstLine) / 3;
		float reordered[768];

		for (int line = 0; line < width; line++) {
			reordered[3 * line] = spectrum[firstLine + line];
			reordered[3 * line + 1] = spectrum[firstLine + width + line];
			reordered[3 * line + 2] = spectrum[firstLine + 2 * width + line];
		}

		if (3 * width > 0)
			memcpy(&spectrum[firstLine], reordered, sizeof(float) * (uint)(3 * width));
	}
}

// Also sets the number of subbands that hold lines. A mixed block reduces the aliasing at the first
// boundary only (the first three for 8 kHz), a block of short windows at none.
void Mp3LayerDecoder::applyAliasReduction(float *spectrum, Mp3GranuleInfo &granule) {
	const int windowSwitching = granule.windowSwitching;
	if (windowSwitching && granule.blockType == 2) {
		const int lines = 3 * bandBoundaries()[23 + granule.shortBandCount];
		granule.subbandCount = lines / 18 + (lines % 18 != 0);
	} else {
		granule.subbandCount = granule.nonzeroLineCount / 18 + (granule.nonzeroLineCount % 18 != 0);
	}

	if (windowSwitching && granule.blockType == 2 && !granule.mixedBlock)
		return;

	int boundaryCount;
	if (windowSwitching && granule.mixedBlock && granule.blockType == 2) {
		if (_params.bandTableGroup == 2 && _params.samplingFrequencyIndex == 2)
			boundaryCount = 3;
		else
			boundaryCount = 1;
	} else {
		boundaryCount = granule.subbandCount;
		if (31 < boundaryCount)
			boundaryCount = 31;
	}

	float *boundary = spectrum + 18;
	for (; boundaryCount > 0; boundaryCount--, boundary += 18) {
		for (int i = 0; i < 8; i++) {
			const double low = boundary[-1 - i];
			const double high = boundary[i];
			boundary[-1 - i] = (float)(kMp3AliasReductionCs[i] * low - kMp3AliasReductionCa[i] * high);
			boundary[i] = (float)(kMp3AliasReductionCa[i] * low + kMp3AliasReductionCs[i] * high);
		}
	}
}

} // End of namespace QuickTimeModern
