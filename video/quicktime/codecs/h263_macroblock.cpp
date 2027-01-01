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

#include "video/quicktime/codecs/h263_decoder.h"

#include "common/util.h"

#include "video/quicktime/codecs/h263_idct.h"

namespace QuickTime {

namespace {

// The codes that fill a row where the macroblock types and the patterns are looked for
const int kInterFiller = 20;
const int kIntraFiller = 8;

// The change of the quantizer that the two bits of a macroblock with a new quantizer stand for
const int kQuantizerChange[4] = {-1, -2, 1, 2};

int median(int a, int b, int c) {
	const int low = MIN(a, b);
	const int high = MAX(a, b);
	return MAX(low, MIN(high, c));
}

int signed6(int value) {
	return (value & 0x20) ? (int)((uint32)value | 0xFFFFFFC0u) : value;
}

} // End of anonymous namespace

void H263Decoder::clearVectors(int row, int column) {
	for (int which = 0; which < 5; which++) {
		_motion[which][row + 1][column + 1].x = 0;
		_motion[which][row + 1][column + 1].y = 0;
	}
}

void H263Decoder::copyMacroblock(int row, int column, bool luma) {
	H263Frame &work = _frames[_work];
	const H263Frame &reference = _frames[_work ^ 1];

	for (int plane = luma ? 0 : 1; plane < 3; plane++) {
		const int size = plane ? 8 : 16;
		for (int y = 0; y < size; y++) {
			memcpy(work.plane[plane].at(size * column, size * row + y), reference.plane[plane].at(size * column, size * row + y), size);
		}
	}
}

int H263Decoder::predictVector(int component, int which, int row, int column) const {
	const bool noneAbove = _groupHeader || row == 0;
	const int lastColumn = _columns - 1;
	int left, above, aboveRight;

	// The neighbours are the vector at the left, the one above and the one above and at the right.
	// The grids hold the vectors of the macroblock (0) and of its blocks in reading order: 1 is the
	// upper left one, 2 the upper right one, 3 the lower left one and 4 the lower right one. A
	// block that has a neighbour in its own macroblock takes it from there; the others take the
	// nearest block of the macroblock beside them.
	#define VECTOR(grid, r, c) (component ? _motion[grid][r][c].y : _motion[grid][r][c].x)
	switch (which) {
	case 0:
	case 1:
		left = column ? VECTOR(2, row + 1, column) : 0;
		above = noneAbove ? left : VECTOR(3, row, column + 1);
		aboveRight = column == lastColumn ? 0 : (noneAbove ? left : VECTOR(3, row, column + 2));
		break;
	case 2:
		left = VECTOR(1, row + 1, column + 1);
		above = noneAbove ? left : VECTOR(4, row, column + 1);
		aboveRight = column == lastColumn ? 0 : (noneAbove ? left : VECTOR(3, row, column + 2));
		break;
	case 3:
		left = column ? VECTOR(4, row + 1, column) : 0;
		above = VECTOR(1, row + 1, column + 1);
		aboveRight = VECTOR(2, row + 1, column + 1);
		break;
	default:
		left = VECTOR(3, row + 1, column + 1);
		above = VECTOR(1, row + 1, column + 1);
		aboveRight = VECTOR(2, row + 1, column + 1);
		break;
	}
	#undef VECTOR

	return median(left, above, aboveRight);
}

int H263Decoder::predictWholeVector(int component, int row, int column) const {
	const bool noneAbove = _groupHeader || row == 0;
	const int lastColumn = _columns - 1;

	#define VECTOR(r, c) (component ? _motion[0][r][c].y : _motion[0][r][c].x)
	const int left = column ? VECTOR(row + 1, column) : 0;
	const int above = noneAbove ? left : VECTOR(row, column + 1);
	const int aboveRight = column == lastColumn ? 0 : (noneAbove ? left : VECTOR(row, column + 2));
	#undef VECTOR

	return median(left, above, aboveRight);
}

int H263Decoder::combineVector(int predicted, int difference) const {
	const int sum = predicted + signed6(difference);

	if (!_header.unrestrictedVectors) {
		// a vector is kept between -32 and 31 half samples: the difference is the number of that
		// range that the code means
		if (sum < -32)
			return sum + 64;

		return sum > 31 ? sum - 64 : sum;
	}

	if (_behaviour.wideVectorWrap) {
		if (predicted < -31 || predicted > 32) {
			int vector = signed6(sum & 0x3F);
			if (predicted < -31 && vector > 0)
				vector -= 64;
			else if (predicted > 32 && vector < 0)
				vector += 64;

			return vector;
		}

		return sum;
	}

	if (predicted < -31 && sum < -63)
		return sum + 64;

	if (predicted > 32 && sum > 63)
		return sum - 64;

	return sum;
}

int H263Decoder::limitVector(int component, int index, int count) const {
	const int limit = _behaviour.edgeVectorLimit;
	if (!limit)
		return component;

	// the macroblocks at the left and at the top may not point farther out of the picture than the
	// limit; the ones at the right and at the bottom neither
	if (index) {
		if (index >= count - 1 && component > limit)
			return limit;
	} else if (component < -limit) {
		return -limit;
	}

	return component;
}

void H263Decoder::markMacroblock(int row, int slot, uint8 mark) {
	// The flags of the macroblock that is decoded go where the count of the codes of the row has
	// come to; the marks that fall behind the flags of the rows are lost.
	for (int i = 0; i < 2; i++) {
		const int first = row * kFlagsPerRow + 2 * slot + i;
		const int second = first + kFlagsPerHalfRow;
		if (first < kMaxRows * kFlagsPerRow)
			_flags[first] = mark;

		if (second < kMaxRows * kFlagsPerRow)
			_flags[second] = mark;
	}
}

int H263Decoder::decodeRow(int row, bool advanced) {
	// A code that only fills the row stands before the macroblock that follows it, but it takes a
	// place of the flags of the row, so that the flags of the macroblocks behind it are one place
	// further on.
	int slot = 0;
	for (int column = 0; column < _columns; slot++) {
		bool stuffing = false;
		const int status = decodeMacroblock(row, column, slot, advanced, stuffing);
		if (status != kOk)
			return status;

		if (!stuffing)
			column++;
	}

	return kOk;
}

int H263Decoder::readMacroblockFields(Macroblock &mb, bool &intra) {
	int code = _header.predicted ? _tables.interMacroblock.read(_bits) : _tables.intraMacroblock.read(_bits);
	if (code == H263Vlc::kInvalid)
		return kBadType;

	// the code that fills the row stands for no macroblock
	if (code == (_header.predicted ? kInterFiller : kIntraFiller)) {
		mb.type = -1;
		return kOk;
	}

	mb.type = _header.predicted ? ((code >> 2) & 7) : (code >> 2) + kH263Intra;
	const int chroma = code & 3;
	mb.coded[4] = ((chroma >> 1) & 1) != 0;
	mb.coded[5] = (chroma & 1) != 0;
	intra = mb.type >= kH263Intra;
	return kOk;
}

int H263Decoder::readBlock(bool intra, bool coded, int quantizer, int32 *samples) {
	int16 *levels = _mb.levels;
	memset(levels, 0, 64 * sizeof(int16));
	int position = 0;
	int highestRow = 0;
	int highestColumn = 0;

	// a block that is not predicted starts with its DC level in eight bits; 255 stands for 128, and
	// 0 is not a level
	if (intra) {
		int dc = (int)_bits.get(8);
		if (dc == 255)
			dc = 128;

		if (dc < 1 || dc > 254)
			return kBadIntraDc;

		levels[0] = (int16)dc;
		position = 1;
	}

	if (coded) {
		bool last;
		do {
			H263Coefficient coefficient;
			if (!_tables.coefficient.read(_bits, coefficient))
				return kBadCoefficient;

			position += coefficient.run;
			if (position > 63)
				return kBadCoefficient;

			const int place = kH263Zigzag[position];
			levels[place] = (int16)coefficient.level;
			highestRow = MAX(highestRow, place >> 3);
			highestColumn = MAX(highestColumn, place & 7);
			position++;
			last = coefficient.last;
		} while (!last);
	}

	if (!samples)
		return kOk;

	// a block that has only its first coefficient has the same sample everywhere, which is rounded
	// on the size of the level and not on its sign
	if (position == 1) {
		H263Transform::dcOnly(levels[0], quantizer, intra, samples);
	} else {
		// the later releases run over the columns first when the coefficients go farther down than
		// across
		const bool columnsFirst = _behaviour.transposedTransform && highestRow >= 4 && (highestColumn < 4 || highestRow < highestColumn);
		H263Transform::inverse(_tables, levels, quantizer, intra, samples, columnsFirst);
	}

	if (_behaviour.sixteenBitBlocks) {
		for (int i = 0; i < 64; i++)
			samples[i] = (int16)samples[i];
	}

	return kOk;
}

int H263Decoder::readBlocks(Macroblock &mb, bool pairPart) {
	const bool intra = !pairPart && mb.type >= kH263Intra;
	for (int block = 0; block < 6; block++) {
		const bool coded = pairPart ? mb.codedPair[block] : mb.coded[block];
		// the blocks of the second picture of a pair are read to be left out
		const bool transform = !pairPart && (coded || intra);
		const int status = readBlock(intra, coded, _quantizer, transform ? mb.samples[block] : nullptr);
		if (status != kOk)
			return status;
	}

	return kOk;
}

int H263Decoder::readVectors(Macroblock &mb, int row, int column, bool advanced) {
	const bool intra = mb.type >= kH263Intra;
	const bool fourVectors = mb.type == kH263Inter4V;
	const int gridRow = row + 1;
	const int gridColumn = column + 1;

	for (int i = 0; i < 5; i++)
		mb.vectorX[i] = mb.vectorY[i] = 0;

	if (intra && !_header.pairedPictures) {
		clearVectors(row, column);
		return kOk;
	}

	if (fourVectors && !advanced && !_behaviour.fourVectorsAlways)
		return kBadMacroblockType;

	const int first = fourVectors ? 1 : 0;
	const int last = fourVectors ? 4 : 0;
	for (int which = first; which <= last; which++) {
		const int differenceX = _tables.motionVector.read(_bits);
		const int differenceY = _tables.motionVector.read(_bits);
		if (differenceX == H263Vlc::kInvalid || differenceY == H263Vlc::kInvalid)
			return kBadVector;

		int predictedX, predictedY;
		if (_behaviour.wholeMacroblockPrediction && !advanced && !fourVectors) {
			predictedX = predictWholeVector(0, row, column);
			predictedY = predictWholeVector(1, row, column);
		} else {
			predictedX = predictVector(0, which, row, column);
			predictedY = predictVector(1, which, row, column);
		}

		const int vectorX = combineVector(predictedX, differenceX);
		const int vectorY = combineVector(predictedY, differenceY);
		mb.vectorX[which] = vectorX;
		mb.vectorY[which] = vectorY;

		if (fourVectors) {
			_motion[which][gridRow][gridColumn].x = (int8)vectorX;
			_motion[which][gridRow][gridColumn].y = (int8)vectorY;
		} else {
			for (int grid = 0; grid < 5; grid++) {
				_motion[grid][gridRow][gridColumn].x = (int8)vectorX;
				_motion[grid][gridRow][gridColumn].y = (int8)vectorY;
			}
		}
	}

	// the vector that tells where the picture in between a pair of pictures goes is read and left
	// out
	if (_header.pairedPictures && (mb.pairMode == 2 || mb.pairMode == 3)) {
		const int differenceX = _tables.motionVector.read(_bits);
		const int differenceY = _tables.motionVector.read(_bits);
		if (differenceX == H263Vlc::kInvalid || differenceY == H263Vlc::kInvalid)
			return kBadVector;
	}

	return kOk;
}

int H263Decoder::decodeMacroblock(int row, int column, int slot, bool advanced, bool &stuffing) {
	Macroblock &mb = _mb;
	bool skipped = false;
	stuffing = false;

	// a predicted picture says for each macroblock whether anything is coded; the four blocks of a
	// macroblock that is not are marked
	uint8 mark = 0;
	if (_header.predicted) {
		mark = (uint8)_bits.getBit();
		skipped = mark != 0;
	}

	markMacroblock(row, slot, mark);

	if (skipped) {
		clearVectors(row, column);
		_types[row + 1][column + 1] = kH263Inter;

		// with advanced prediction the luma of the macroblock comes from the prediction that the
		// neighbouring vectors add up
		copyMacroblock(row, column, !advanced);
		return kOk;
	}

	bool intra = false;
	int status = readMacroblockFields(mb, intra);
	if (status != kOk)
		return status;

	if (mb.type < 0) {
		stuffing = true;
		return kOk;
	}

	_types[row + 1][column + 1] = (int8)mb.type;

	// the second picture of a pair: how its blocks are coded
	mb.pairMode = 0;
	for (int i = 0; i < 6; i++)
		mb.codedPair[i] = false;

	if (_header.pairedPictures) {
		mb.pairMode = (int)_bits.getBit();
		if (mb.pairMode) {
			_bits.unget(1);
			mb.pairMode = (int)_bits.get(2);
			if (mb.pairMode == 3) {
				const uint32 pattern = _bits.get(6);
				for (int i = 0; i < 6; i++)
					mb.codedPair[i] = ((pattern >> (5 - i)) & 1) != 0;
			}
		}
	}

	// the luma blocks that have coefficients: the code is the pattern for a macroblock that is not
	// predicted and its complement for the others
	const int pattern = _tables.lumaPattern.read(_bits);
	if (pattern == H263Vlc::kInvalid)
		return kBadPattern;

	const int luma = intra ? pattern : (~pattern & 15);
	for (int i = 0; i < 4; i++)
		mb.coded[i] = ((luma >> (3 - i)) & 1) != 0;

	if (mb.type == kH263InterQuant || mb.type == kH263IntraQuant) {
		_quantizer += kQuantizerChange[_bits.get(2)];
		if (_quantizer <= 0 || _quantizer >= 32)
			return kBadQuantizer;
	}

	if (!advanced && _behaviour.keepsQuantizers)
		_quantizers[22 * row + column] = (uint8)_quantizer;

	if (_header.predicted) {
		status = readVectors(mb, row, column, advanced);
		if (status != kOk)
			return status;
	}

	status = readBlocks(mb, false);
	if (status != kOk)
		return status;

	if (intra)
		reconstructIntra(mb, row, column);
	else if (advanced)
		reconstructAdvanced(mb, row, column);
	else
		reconstructPlain(mb, row, column);

	if (_header.pairedPictures && mb.pairMode == 3)
		return readBlocks(mb, true);

	return kOk;
}

} // End of namespace QuickTime
