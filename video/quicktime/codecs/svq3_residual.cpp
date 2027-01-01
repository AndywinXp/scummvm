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

#include "video/quicktime/codecs/svq3_decoder.h"

namespace QuickTime {

namespace {

// The levels are multiplied by the scale of the quantizer as unsigned numbers, so that damaged data
// wraps around.
int32 scaledLevel(int32 scale, int level) {
	return (int32)((uint32)scale * (uint32)level);
}

// The level of an escape code is its bits above the ones that hold the run, plus a base that
// depends on the run. Odd codes are positive.
int escapedLevel(uint32 code, uint base, uint shift) {
	const int magnitude = (int)(base + ((code - 31) >> shift));
	return (code & 1) ? magnitude : -magnitude;
}

// A code of the zigzag scan, with a table up to 30
void zigzagCode(uint32 code, int &level, int &run) {
	if (code < ARRAYSIZE(kSvq3ZigzagCodes)) {
		level = kSvq3ZigzagCodes[code].level;
		run = kSvq3ZigzagCodes[code].run;
		return;
	}

	run = ((code + 1) >> 1) & 15;
	level = escapedLevel(code, kSvq3ZigzagEscapeLevel[run], 5);
}

void splitCode(uint32 code, int &level, int &run) {
	if (code < ARRAYSIZE(kSvq3SplitCodes)) {
		level = kSvq3SplitCodes[code].level;
		run = kSvq3SplitCodes[code].run;
		return;
	}

	run = ((code + 1) >> 1) & 7;
	level = escapedLevel(code, kSvq3SplitEscapeLevel[run], 4);
}

void chromaDcCode(uint32 code, int &level, int &run) {
	if (code < ARRAYSIZE(kSvq3ChromaDcCodes)) {
		level = kSvq3ChromaDcCodes[code].level;
		run = kSvq3ChromaDcCodes[code].run;
		return;
	}

	run = ((code + 1) >> 1) & 3;
	const int magnitude = (int)(((code - kSvq3ChromaDcEscapeBase[run]) >> 3) + 3);
	level = (code & 1) ? magnitude : -magnitude;
}

} // End of anonymous namespace

bool Svq3Decoder::readQuantizerDelta() {
	const uint32 code = _bits.readCode();
	if (code == 0)
		return true;

	// The change is the number of the code halved, positive for odd codes and negative for even
	// ones.
	const int delta = (code & 1) ? (int)((code + 1) >> 1) : -(int)(code >> 1);
	const int next = _quantizer + delta;
	if (next < 0 || next >= kSvq3QuantizerCount)
		return false;

	_quantizer = next;
	_chromaQuantizer = kSvq3ChromaQuantizer[next];
	return true;
}

int Svq3Decoder::readZigzagBlock(int start, int quantizer, int32 *block) {
	memset(block, 0, 16 * sizeof(int32));
	const int32 scale = kSvq3DequantScale[quantizer];
	int index = start;
	for (;;) {
		const uint32 code = _bits.readCode();
		if (code == 0 || _bits.overrun())
			break;

		int level, run;
		zigzagCode(code, level, run);
		index += run;
		if (index < 16)
			block[kSvq3ZigzagScan[index]] = scaledLevel(scale, level);

		index++;
	}

	return index;
}

void Svq3Decoder::readSplitBlock(int quantizer, int32 *block) {
	memset(block, 0, 16 * sizeof(int32));
	const int32 scale = kSvq3DequantScale[quantizer];

	// Two lists of coefficients, each ended by a code of 0: they are the first eight positions
	// of the scan and the last eight, though a list that is long goes on into the next.
	int index = 0;
	for (int list = 0; list < 2; list++) {
		if (list == 1)
			index = 8;

		for (;;) {
			const uint32 code = _bits.readCode();
			if (code == 0 || _bits.overrun())
				break;

			int level, run;
			splitCode(code, level, run);
			index += run;
			if (index < 16)
				block[kSvq3SplitScan[index]] = scaledLevel(scale, level);

			index++;
		}
	}
}

void Svq3Decoder::readChromaDc(int32 *dc) {
	memset(dc, 0, 4 * sizeof(int32));
	const int32 scale = kSvq3DequantScale[_chromaQuantizer];
	int index = 0;
	for (;;) {
		const uint32 code = _bits.readCode();
		if (code == 0 || _bits.overrun())
			break;

		int level, run;
		chromaDcCode(code, level, run);
		index += run;
		if (index < 4)
			dc[index] = scaledLevel(scale, level);

		index++;
	}
}

void Svq3Decoder::addLumaBlock(int x, int y, int32 *block, int scanned) {
	if (scanned == 0)
		return;

	// A block that stopped after its DC coefficient has the same residual everywhere.
	if (scanned == 1)
		svq3InverseTransformDc(block);
	else
		svq3InverseTransform(block);

	svq3AddResidual(currentPlane(0) + y * _lumaStride + x, _lumaStride, block);
}

bool Svq3Decoder::decodeChromaResidual(int x, int y, bool withAc) {
	int32 dc[2][4];
	int32 blocks[2][4][16];
	readChromaDc(dc[0]);
	readChromaDc(dc[1]);

	memset(blocks, 0, sizeof(blocks));
	if (withAc) {
		for (int plane = 0; plane < 2; plane++) {
			for (int block = 0; block < 4; block++)
				readZigzagBlock(1, _chromaQuantizer, blocks[plane][block]);
		}
	}

	for (int plane = 0; plane < 2; plane++) {
		int32 (*quarters)[16] = blocks[plane];
		svq3InverseChromaDc(dc[plane], quarters);
		for (int block = 0; block < 4; block++) {
			if (withAc)
				svq3InverseTransform(quarters[block]);
			else
				svq3InverseTransformDc(quarters[block]);

			svq3AddResidual(currentPlane(1 + plane) + (y + 4 * (block >> 1)) * _chromaStride + x + 4 * (block & 1), _chromaStride, quarters[block]);
		}
	}

	return !_bits.overrun();
}

void Svq3Decoder::decodeLumaGroup(int x, int y, bool splitScan) {
	// The four 4x4 blocks of an 8x8 block, top left first
	for (int block = 0; block < 4; block++) {
		int32 coefficients[16];
		int scanned = 16;
		if (splitScan && _quantizer < 24)
			readSplitBlock(_quantizer, coefficients);
		else
			scanned = readZigzagBlock(0, _quantizer, coefficients);

		addLumaBlock(x + 4 * (block & 1), y + 4 * (block >> 1), coefficients, scanned);
	}
}

bool Svq3Decoder::decodeInterResidual(int x, int y) {
	const uint32 code = _bits.readCode();
	if (code >= kSvq3CodedBlockPatternCount)
		return false;

	const int coded = kSvq3InterCodedBlockPattern[code];
	if (coded && _adaptiveQuantizer && !readQuantizerDelta())
		return false;

	for (int group = 0; group < 4; group++) {
		if (coded & (1 << group))
			decodeLumaGroup(x + 8 * (group & 1), y + 8 * (group >> 1), false);
	}

	if (coded & 0x30)
		return decodeChromaResidual(x / 2, y / 2, (coded & 0x20) != 0);

	return !_bits.overrun();
}

bool Svq3Decoder::decodeIntraResidual(int x, int y, bool coded) {
	// The DC coefficients of the 16 blocks are a block of their own, transformed and scaled before
	// they go into the blocks.
	int32 dc[16];
	readZigzagBlock(0, _quantizer, dc);
	svq3InverseTransform(dc);
	for (int i = 0; i < 16; i++)
		dc[i] = (int32)((uint32)dc[i] * 1538u);

	for (int row = 0; row < 4; row++) {
		for (int column = 0; column < 4; column++) {
			int32 coefficients[16];
			int scanned = 1;
			if (coded)
				scanned = readZigzagBlock(1, _quantizer, coefficients);
			else
				memset(coefficients, 0, sizeof(coefficients));

			coefficients[0] = dc[4 * row + column];
			addLumaBlock(x + 4 * column, y + 4 * row, coefficients, scanned);
		}
	}

	return !_bits.overrun();
}

} // End of namespace QuickTime
