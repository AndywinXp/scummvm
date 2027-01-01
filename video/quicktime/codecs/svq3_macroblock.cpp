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

// The macroblock types of P pictures that have motion vectors, 1 to 7: the size of the blocks that
// share a vector.
const uint8 kBlockSizes[7][2] = {
	{16, 16}, {8, 16}, {16, 8}, {8, 8}, {4, 8}, {8, 4}, {4, 4}
};

// Types of P pictures that stand for something other than a block with a vector
const uint32 kPredictedSkip = 0;
const uint32 kPredictedIntra4x4 = 8;
const uint32 kPredictedGray = 33;
const uint32 kPredictedIntra16x16 = 9;

// The same in B pictures
const uint32 kBidirectionalDirect = 0;
const uint32 kBidirectionalForward = 1;
const uint32 kBidirectionalBackward = 2;
const uint32 kBidirectionalBoth = 3;
const uint32 kBidirectionalIntra4x4 = 4;
const uint32 kBidirectionalIntra16x16 = 5;

} // End of anonymous namespace

bool Svq3Decoder::decodeMacroblocks(int first) {
	const int total = _columns * _rows;
	if (first < 0 || first >= total)
		return false;

	for (int macroblock = first; macroblock < total; macroblock++) {
		const int x = 16 * (macroblock % _columns);
		const int y = 16 * (macroblock / _columns);
		bool decoded;
		switch (_sliceType) {
		case kSvq3Predicted:
			decoded = decodePredictedMacroblock(x, y);
			break;
		case kSvq3Bidirectional:
			decoded = decodeBidirectionalMacroblock(x, y);
			break;
		default:
			decoded = decodeIntraMacroblock(x, y);
			break;
		}

		if (!decoded || _bits.overrun())
			return false;

		_lastMacroblock = macroblock;
		if (sliceFinished())
			break;
	}

	return true;
}

bool Svq3Decoder::sliceFinished() {
	// A slice ends in its last byte, when only the zero bits that fill the byte are left.
	if (_bits.position() + 7 < _bits.size())
		return false;

	const uint bitInByte = _bits.position() & 7;
	return bitInByte == 0 || _bits.peekBits(8 - bitInByte) == 0;
}

void Svq3Decoder::markDecoded(int x, int y) {
	for (int row = 0; row < 4; row++) {
		for (int column = 0; column < 4; column++) {
			_intraModes.at(x / 4 + column, y / 4 + row) = 1;
			_decoded.at(x / 4 + column, y / 4 + row) = 1;
		}
	}
}

bool Svq3Decoder::readIntra4x4Modes(uint8 *modes) {
	// Every code gives the ranks of two consecutive blocks
	for (int i = 0; i < 16; i += 2) {
		const uint32 code = _bits.readCode();
		if (code >= kSvq3IntraModePairCount)
			return false;

		modes[i] = kSvq3IntraModePairs[code].first;
		modes[i + 1] = kSvq3IntraModePairs[code].second;
	}

	return !_bits.overrun();
}

bool Svq3Decoder::predictIntra4x4Block(int x, int y, int rank) {
	const int column = x / 4;
	const int row = y / 4;
	const uint8 above = _intraModes.at(column, row - 1);
	const uint8 left = _intraModes.at(column - 1, row);
	const uint8 mode = kSvq3IntraModeTable[above][left][rank];
	if (mode == kSvq3NoIntraMode)
		return false;

	_intraModes.at(column, row) = mode + 1;
	_decoded.at(column, row) = 1;
	return svq3PredictIntra4x4(currentPlane(0) + y * _lumaStride + x, _lumaStride, mode, _decoded.at(column - 1, row) != 0, _decoded.at(column, row - 1) != 0);
}

bool Svq3Decoder::decodeIntra4x4(int x, int y, const uint8 *modes, int codedBlocks) {
	// Four 8x8 blocks, each with the modes of its four 4x4 blocks, which are predicted one after
	// the other because a block predicts from the pixels of the ones before it.
	for (int group = 0; group < 4; group++) {
		const int groupX = x + 8 * (group & 1);
		const int groupY = y + 8 * (group >> 1);
		for (int block = 0; block < 4; block++) {
			const int blockX = groupX + 4 * (block & 1);
			const int blockY = groupY + 4 * (block >> 1);
			if (!predictIntra4x4Block(blockX, blockY, modes[4 * group + block]))
				return false;

			if (codedBlocks & (1 << group)) {
				int32 coefficients[16];
				int scanned = 16;
				if (_quantizer < 24)
					readSplitBlock(_quantizer, coefficients);
				else
					scanned = readZigzagBlock(0, _quantizer, coefficients);

				addLumaBlock(blockX, blockY, coefficients, scanned);
			}
		}
	}

	svq3PredictChromaDc(currentPlane(1) + (y / 2) * _chromaStride + x / 2, _chromaStride, x != 0, y != 0);
	svq3PredictChromaDc(currentPlane(2) + (y / 2) * _chromaStride + x / 2, _chromaStride, x != 0, y != 0);
	if (codedBlocks & 0x30)
		return decodeChromaResidual(x / 2, y / 2, (codedBlocks & 0x20) != 0);

	return !_bits.overrun();
}

bool Svq3Decoder::decodeIntra16x16(int x, int y, const Svq3Intra16x16Type &type) {
	markDecoded(x, y);
	if (!readQuantizerDelta())
		return false;

	if (!svq3PredictIntra16x16(currentPlane(0) + y * _lumaStride + x, _lumaStride, type.lumaMode, x != 0, y != 0))
		return false;

	if (!decodeIntraResidual(x, y, type.lumaCoded != 0))
		return false;

	svq3PredictChromaDc(currentPlane(1) + (y / 2) * _chromaStride + x / 2, _chromaStride, x != 0, y != 0);
	svq3PredictChromaDc(currentPlane(2) + (y / 2) * _chromaStride + x / 2, _chromaStride, x != 0, y != 0);
	if (type.chromaCbp)
		return decodeChromaResidual(x / 2, y / 2, type.chromaCbp == 2);

	return !_bits.overrun();
}

bool Svq3Decoder::decodeGray(int x, int y, int codedBlocks) {
	// The macroblock starts from grey, whatever the picture held
	for (int row = 0; row < 16; row++)
		memset(currentPlane(0) + (y + row) * _lumaStride + x, 128, 16);

	for (int plane = 1; plane < 3; plane++) {
		for (int row = 0; row < 8; row++)
			memset(currentPlane(plane) + (y / 2 + row) * _chromaStride + x / 2, 128, 8);
	}

	for (int group = 0; group < 4; group++) {
		if (codedBlocks & (1 << group))
			decodeLumaGroup(x + 8 * (group & 1), y + 8 * (group >> 1), true);
	}

	if (codedBlocks & 0x30)
		return decodeChromaResidual(x / 2, y / 2, (codedBlocks & 0x20) != 0);

	return !_bits.overrun();
}

bool Svq3Decoder::decodeIntraMacroblock(int x, int y) {
	const uint32 type = _bits.readCode();
	if (type != 0) {
		if (type > kSvq3Intra16x16TypeCount)
			return false;

		return decodeIntra16x16(x, y, kSvq3Intra16x16Types[type - 1]);
	}

	uint8 modes[16];
	if (!readIntra4x4Modes(modes))
		return false;

	const uint32 pattern = _bits.readCode();
	if (pattern >= kSvq3CodedBlockPatternCount)
		return false;

	return decodeIntra4x4(x, y, modes, kSvq3IntraCodedBlockPattern[pattern]);
}

bool Svq3Decoder::readPrecision(int &precision) {
	if (_precisionCount <= 1) {
		precision = kFullPixel;
	} else if (_precisionCount > 2) {
		// Both half and third pixel vectors are allowed: a 0 is third pixel, 10 is half pixel and
		// 11 is whole pixels.
		if (!_bits.readBit())
			precision = kThirdPixel;
		else
			precision = _bits.readBit() ? kFullPixel : kHalfPixel;
	} else {
		precision = _precisionCodes[_bits.readBit()];
	}

	return !_bits.overrun();
}

bool Svq3Decoder::decodePredictedMacroblock(int x, int y) {
	const uint32 type = _bits.readCode();
	const int index = (y / 16) * _columns + x / 16;
	if (type >= kPredictedIntra16x16) {
		_partitions[index] = 8;
		if (type == kPredictedGray) {
			// Residuals on grey: the pattern is the one of intra macroblocks
			const uint32 pattern = _bits.readCode();
			if (pattern >= kSvq3CodedBlockPatternCount)
				return false;

			const int coded = kSvq3IntraCodedBlockPattern[pattern];
			if (coded && _adaptiveQuantizer && !readQuantizerDelta())
				return false;

			if (!decodeGray(x, y, coded))
				return false;

			fillMotion(_motion, _refs, x, y, 16, 16, 0, 0, 2);
			markDecoded(x, y);
			return true;
		}

		if (type - kPredictedIntra16x16 >= kSvq3Intra16x16TypeCount)
			return false;

		if (!decodeIntra16x16(x, y, kSvq3Intra16x16Types[type - kPredictedIntra16x16]))
			return false;

		fillMotion(_motion, _refs, x, y, 16, 16, 0, 0, 2);
		return true;
	}

	// The kinds that follow have a precision in the stream, except the two that do not move.
	int precision = kFullPixel;
	if (type != kPredictedSkip && type != kPredictedIntra4x4 && !readPrecision(precision))
		return false;

	if (type == kPredictedSkip) {
		_partitions[index] = 0;
		copyMacroblock(x, y, *_past);
		markDecoded(x, y);
		fillMotion(_motion, _refs, x, y, 16, 16, 0, 0, precision + 1);
		return true;
	}

	if (type < kPredictedIntra4x4) {
		_partitions[index] = (uint8)type;
		const uint8 *size = kBlockSizes[type - 1];
		if (!decodeMotionBlocks(x, y, size[0], size[1], precision) || !decodeInterResidual(x, y))
			return false;

		markDecoded(x, y);
		return true;
	}

	_partitions[index] = 8;
	uint8 modes[16];
	if (!readIntra4x4Modes(modes))
		return false;

	const uint32 pattern = _bits.readCode();
	if (pattern >= kSvq3CodedBlockPatternCount)
		return false;

	const int coded = kSvq3IntraCodedBlockPattern[pattern];
	if (coded && _adaptiveQuantizer && !readQuantizerDelta())
		return false;

	if (!decodeIntra4x4(x, y, modes, coded))
		return false;

	fillMotion(_motion, _refs, x, y, 16, 16, 0, 0, precision + 1);
	return true;
}

bool Svq3Decoder::decodeBidirectionalMacroblock(int x, int y) {
	const uint32 type = _bits.readCode();
	if (type >= kBidirectionalIntra16x16) {
		if (type - kBidirectionalIntra16x16 >= kSvq3Intra16x16TypeCount)
			return false;

		if (!decodeIntra16x16(x, y, kSvq3Intra16x16Types[type - kBidirectionalIntra16x16]))
			return false;

		fillBlock(x, y, 16, 16, 2);
		return true;
	}

	int precision = kFullPixel;
	if (type != kBidirectionalDirect && type != kBidirectionalIntra4x4 && !readPrecision(precision))
		return false;

	if (type == kBidirectionalIntra4x4) {
		uint8 modes[16];
		if (!readIntra4x4Modes(modes))
			return false;

		const uint32 pattern = _bits.readCode();
		if (pattern >= kSvq3CodedBlockPatternCount)
			return false;

		const int coded = kSvq3IntraCodedBlockPattern[pattern];
		if (coded && _adaptiveQuantizer && !readQuantizerDelta())
			return false;

		if (!decodeIntra4x4(x, y, modes, coded))
			return false;

		fillBlock(x, y, 16, 16, 2);
		return true;
	}

	// The vectors of a macroblock give the vertical change before the horizontal one
	switch (type) {
	case kBidirectionalDirect:
		predictDirect(x, y);
		break;
	case kBidirectionalForward:
	case kBidirectionalBackward: {
		const int deltaY = _bits.readSignedCode();
		const int deltaX = _bits.readSignedCode();
		predictSingle(x, y, deltaX, deltaY, precision, type == kBidirectionalBackward);
		break;
	}
	case kBidirectionalBoth: {
		const int forwardY = _bits.readSignedCode();
		const int forwardX = _bits.readSignedCode();
		const int backwardY = _bits.readSignedCode();
		const int backwardX = _bits.readSignedCode();
		predictBoth(x, y, forwardX, forwardY, backwardX, backwardY, precision);
		break;
	}
	default:
		return false;
	}

	if (_bits.overrun() || !decodeInterResidual(x, y))
		return false;

	markDecoded(x, y);
	return true;
}

} // End of namespace QuickTime
