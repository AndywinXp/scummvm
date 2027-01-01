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

#include <cxxtest/TestSuite.h>

#include "common/endian.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component/legacy_manager.h"

namespace QuickTimeCodecNegotiation {

const uint32 kCodecTagCvid = MKTAG('c', 'v', 'i', 'd');
const uint32 kCodecTagRpza = MKTAG('r', 'p', 'z', 'a');
const uint32 kCodecTagRle = MKTAG('r', 'l', 'e', ' ');
const uint32 kCodecTagSmc = MKTAG('s', 'm', 'c', ' ');
const uint32 kCodecTagRaw = MKTAG('r', 'a', 'w', ' ');

/**
 * What PreDecompress of a built-in decompressor answered in the original engine.
 *
 * Every row is one question: a description of 160x120 pixels of the given depth,
 * a display that asked for the bitmap type, and a matrix of the given scale
 * (1, 2, or 4 for half size). The answer is the output type, the pixel size and
 * the extends. The rows were collected with the dump tool of the original for
 * corpus movies at every display depth. The tool does not apply the matrix for
 * release 1.1, so only 2.01 and 2.12 have rows of a scale other than 1.
 */
struct ExpectedCodecRow {
	uint32 tag;
	uint16 depth;
	uint16 release;
	uint8 display;
	uint8 scale;
	uint8 bitmapType;
	uint8 outputType;
	uint8 wanted;
	uint8 extendWidth;
	uint8 extendHeight;
};

const ExpectedCodecRow kExpectedCodecRows[] = {
	{kCodecTagCvid, 24, 1, 1, 1, 2, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 1, 2, 1, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 1, 4, 1, 3, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 1, 8, 1, 5, 2, 24, 4, 4},
	{kCodecTagCvid, 24, 1, 16, 1, 6, 2, 24, 8, 4},
	{kCodecTagCvid, 24, 1, 24, 1, 9, 2, 24, 12, 4},
	{kCodecTagCvid, 24, 1, 32, 1, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 1, 1, 2, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 1, 2, 2, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 1, 4, 2, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 2, 1, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 2, 2, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 2, 4, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 4, 1, 3, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 4, 2, 3, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 4, 4, 3, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 8, 4, 5, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 16, 1, 6, 2, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 16, 2, 6, 2, 24, 12, 8},
	{kCodecTagCvid, 24, 2, 16, 4, 6, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 24, 1, 9, 2, 24, 12, 4},
	{kCodecTagCvid, 24, 2, 24, 2, 9, 2, 24, 20, 8},
	{kCodecTagCvid, 24, 2, 24, 4, 9, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 32, 1, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 32, 2, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 2, 32, 4, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 1, 1, 2, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 1, 2, 2, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 1, 4, 2, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 2, 1, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 2, 2, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 2, 4, 1, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 4, 1, 3, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 4, 2, 3, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 4, 4, 3, 1, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 8, 1, 5, 2, 24, 4, 4},
	{kCodecTagCvid, 24, 212, 8, 2, 5, 2, 24, 8, 8},
	{kCodecTagCvid, 24, 212, 8, 4, 5, 2, 24, 0, 2},
	{kCodecTagCvid, 24, 212, 16, 1, 6, 2, 24, 8, 4},
	{kCodecTagCvid, 24, 212, 16, 2, 6, 2, 24, 12, 8},
	{kCodecTagCvid, 24, 212, 16, 4, 6, 2, 24, 4, 2},
	{kCodecTagCvid, 24, 212, 24, 1, 9, 2, 24, 12, 4},
	{kCodecTagCvid, 24, 212, 24, 2, 9, 2, 24, 20, 8},
	{kCodecTagCvid, 24, 212, 24, 4, 9, 2, 24, 4, 2},
	{kCodecTagCvid, 24, 212, 32, 1, 16, 2, 24, 12, 4},
	{kCodecTagCvid, 24, 212, 32, 2, 16, 2, 24, 24, 8},
	{kCodecTagCvid, 24, 212, 32, 4, 16, 1, 24, 8, 4},
	{kCodecTagRpza, 16, 1, 1, 1, 2, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 1, 2, 1, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 1, 4, 1, 3, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 1, 8, 1, 5, 2, 16, 4, 4},
	{kCodecTagRpza, 16, 1, 16, 1, 6, 2, 16, 8, 4},
	{kCodecTagRpza, 16, 1, 24, 1, 9, 2, 16, 12, 4},
	{kCodecTagRpza, 16, 1, 32, 1, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 1, 1, 2, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 1, 2, 2, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 1, 4, 2, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 2, 1, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 2, 2, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 2, 4, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 4, 1, 3, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 4, 2, 3, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 4, 4, 3, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 8, 4, 5, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 16, 1, 6, 2, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 16, 2, 6, 2, 16, 12, 8},
	{kCodecTagRpza, 16, 2, 16, 4, 6, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 24, 1, 9, 2, 16, 12, 4},
	{kCodecTagRpza, 16, 2, 24, 2, 9, 2, 16, 20, 8},
	{kCodecTagRpza, 16, 2, 24, 4, 9, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 32, 1, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 32, 2, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 2, 32, 4, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 1, 1, 2, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 1, 2, 2, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 1, 4, 2, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 2, 1, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 2, 2, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 2, 4, 1, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 4, 1, 3, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 4, 2, 3, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 4, 4, 3, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 8, 1, 5, 2, 16, 4, 4},
	{kCodecTagRpza, 16, 212, 8, 2, 5, 2, 16, 8, 8},
	{kCodecTagRpza, 16, 212, 8, 4, 5, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 16, 1, 6, 2, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 16, 2, 6, 2, 16, 12, 8},
	{kCodecTagRpza, 16, 212, 16, 4, 6, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 24, 1, 9, 2, 16, 12, 4},
	{kCodecTagRpza, 16, 212, 24, 2, 9, 2, 16, 20, 8},
	{kCodecTagRpza, 16, 212, 24, 4, 9, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 32, 1, 16, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 32, 2, 16, 1, 16, 8, 4},
	{kCodecTagRpza, 16, 212, 32, 4, 16, 1, 16, 8, 4},
	{kCodecTagSmc, 8, 1, 1, 1, 2, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 1, 2, 1, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 1, 4, 1, 3, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 1, 8, 1, 5, 2, 8, 4, 4},
	{kCodecTagSmc, 8, 1, 16, 1, 6, 2, 8, 8, 4},
	{kCodecTagSmc, 8, 1, 24, 1, 9, 2, 8, 12, 4},
	{kCodecTagSmc, 8, 1, 32, 1, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 1, 1, 2, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 1, 2, 2, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 1, 4, 2, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 2, 1, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 2, 2, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 2, 4, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 4, 1, 3, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 4, 2, 3, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 4, 4, 3, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 16, 1, 6, 2, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 16, 2, 6, 2, 8, 12, 8},
	{kCodecTagSmc, 8, 2, 16, 4, 6, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 24, 1, 9, 2, 8, 12, 4},
	{kCodecTagSmc, 8, 2, 24, 2, 9, 2, 8, 20, 8},
	{kCodecTagSmc, 8, 2, 24, 4, 9, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 32, 1, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 32, 2, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 2, 32, 4, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 1, 1, 2, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 1, 2, 2, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 1, 4, 2, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 2, 1, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 2, 2, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 2, 4, 1, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 4, 1, 3, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 4, 2, 3, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 4, 4, 3, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 8, 1, 5, 2, 8, 4, 4},
	{kCodecTagSmc, 8, 212, 8, 2, 5, 2, 8, 8, 8},
	{kCodecTagSmc, 8, 212, 8, 4, 5, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 16, 1, 6, 2, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 16, 2, 6, 2, 8, 12, 8},
	{kCodecTagSmc, 8, 212, 16, 4, 6, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 24, 1, 9, 2, 8, 12, 4},
	{kCodecTagSmc, 8, 212, 24, 2, 9, 2, 8, 20, 8},
	{kCodecTagSmc, 8, 212, 24, 4, 9, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 32, 1, 16, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 32, 2, 16, 1, 8, 8, 4},
	{kCodecTagSmc, 8, 212, 32, 4, 16, 1, 8, 8, 4},
	{kCodecTagRle, 1, 1, 1, 1, 2, 1, 1, 8, 1},
	{kCodecTagRle, 1, 1, 2, 1, 1, 1, 1, 8, 1},
	{kCodecTagRle, 1, 1, 4, 1, 3, 1, 1, 8, 1},
	{kCodecTagRle, 1, 1, 8, 1, 5, 1, 1, 8, 1},
	{kCodecTagRle, 1, 1, 16, 1, 6, 1, 1, 8, 1},
	{kCodecTagRle, 1, 1, 24, 1, 9, 1, 1, 8, 1},
	{kCodecTagRle, 1, 1, 32, 1, 1, 1, 1, 8, 1},
	{kCodecTagRle, 1, 2, 1, 1, 2, 1, 1, 8, 1},
	{kCodecTagRle, 1, 2, 2, 1, 1, 1, 1, 8, 1},
	{kCodecTagRle, 1, 2, 4, 1, 3, 1, 1, 8, 1},
	{kCodecTagRle, 1, 2, 8, 1, 5, 1, 1, 8, 1},
	{kCodecTagRle, 1, 2, 16, 1, 6, 1, 1, 8, 1},
	{kCodecTagRle, 1, 2, 24, 1, 9, 1, 1, 8, 1},
	{kCodecTagRle, 1, 2, 32, 1, 1, 1, 1, 8, 1},
	{kCodecTagRle, 1, 212, 1, 1, 2, 1, 1, 8, 1},
	{kCodecTagRle, 1, 212, 2, 1, 1, 1, 1, 8, 1},
	{kCodecTagRle, 1, 212, 4, 1, 3, 1, 1, 8, 1},
	{kCodecTagRle, 1, 212, 8, 1, 5, 1, 1, 8, 1},
	{kCodecTagRle, 1, 212, 16, 1, 6, 1, 1, 8, 1},
	{kCodecTagRle, 1, 212, 24, 1, 9, 1, 1, 8, 1},
	{kCodecTagRle, 1, 212, 32, 1, 16, 1, 1, 8, 1},
	{kCodecTagRaw, 1, 1, 1, 1, 2, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 1, 2, 1, 1, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 1, 4, 1, 3, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 1, 8, 1, 5, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 1, 16, 1, 6, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 1, 24, 1, 9, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 1, 32, 1, 1, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 2, 1, 1, 2, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 2, 2, 1, 1, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 2, 4, 1, 3, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 2, 8, 1, 5, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 2, 16, 1, 6, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 2, 24, 1, 9, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 2, 32, 1, 1, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 212, 1, 1, 2, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 212, 2, 1, 1, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 212, 4, 1, 3, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 212, 8, 1, 5, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 212, 16, 1, 6, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 212, 24, 1, 9, 1, 1, 3, 1},
	{kCodecTagRaw, 1, 212, 32, 1, 16, 1, 1, 3, 1},
	{kCodecTagRle, 2, 1, 1, 1, 2, 1, 2, 8, 1},
	{kCodecTagRle, 2, 1, 2, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 2, 1, 4, 1, 3, 1, 2, 8, 1},
	{kCodecTagRle, 2, 1, 8, 1, 5, 1, 2, 8, 1},
	{kCodecTagRle, 2, 1, 16, 1, 6, 1, 2, 8, 1},
	{kCodecTagRle, 2, 1, 24, 1, 9, 1, 2, 8, 1},
	{kCodecTagRle, 2, 1, 32, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 2, 2, 1, 1, 2, 1, 2, 8, 1},
	{kCodecTagRle, 2, 2, 2, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 2, 2, 4, 1, 3, 1, 2, 8, 1},
	{kCodecTagRle, 2, 2, 16, 1, 6, 1, 2, 8, 1},
	{kCodecTagRle, 2, 2, 24, 1, 9, 1, 2, 8, 1},
	{kCodecTagRle, 2, 2, 32, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 2, 212, 1, 1, 2, 1, 2, 8, 1},
	{kCodecTagRle, 2, 212, 2, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 2, 212, 4, 1, 3, 1, 2, 8, 1},
	{kCodecTagRle, 2, 212, 8, 1, 5, 1, 2, 8, 1},
	{kCodecTagRle, 2, 212, 16, 1, 6, 1, 2, 8, 1},
	{kCodecTagRle, 2, 212, 24, 1, 9, 1, 2, 8, 1},
	{kCodecTagRle, 2, 212, 32, 1, 16, 1, 2, 8, 1},
	{kCodecTagRaw, 2, 1, 1, 1, 2, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 1, 2, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 1, 4, 1, 3, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 1, 8, 1, 5, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 1, 16, 1, 6, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 1, 24, 1, 9, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 1, 32, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 2, 1, 1, 2, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 2, 2, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 2, 4, 1, 3, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 2, 16, 1, 6, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 2, 24, 1, 9, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 2, 32, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 212, 1, 1, 2, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 212, 2, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 212, 4, 1, 3, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 212, 8, 1, 5, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 212, 16, 1, 6, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 212, 24, 1, 9, 1, 2, 3, 1},
	{kCodecTagRaw, 2, 212, 32, 1, 16, 1, 2, 3, 1},
	{kCodecTagRle, 4, 1, 1, 1, 2, 1, 4, 8, 1},
	{kCodecTagRle, 4, 1, 2, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 4, 1, 4, 1, 3, 1, 4, 8, 1},
	{kCodecTagRle, 4, 1, 8, 1, 5, 1, 4, 8, 1},
	{kCodecTagRle, 4, 1, 16, 1, 6, 1, 4, 8, 1},
	{kCodecTagRle, 4, 1, 24, 1, 9, 1, 4, 8, 1},
	{kCodecTagRle, 4, 1, 32, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 4, 2, 1, 1, 2, 1, 4, 8, 1},
	{kCodecTagRle, 4, 2, 2, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 4, 2, 4, 1, 3, 1, 4, 8, 1},
	{kCodecTagRle, 4, 2, 16, 1, 6, 1, 4, 8, 1},
	{kCodecTagRle, 4, 2, 24, 1, 9, 1, 4, 8, 1},
	{kCodecTagRle, 4, 2, 32, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 4, 212, 1, 1, 2, 1, 4, 8, 1},
	{kCodecTagRle, 4, 212, 2, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 4, 212, 4, 1, 3, 1, 4, 8, 1},
	{kCodecTagRle, 4, 212, 8, 1, 5, 1, 4, 8, 1},
	{kCodecTagRle, 4, 212, 16, 1, 6, 1, 4, 8, 1},
	{kCodecTagRle, 4, 212, 24, 1, 9, 1, 4, 8, 1},
	{kCodecTagRle, 4, 212, 32, 1, 16, 1, 4, 8, 1},
	{kCodecTagRaw, 4, 1, 1, 1, 2, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 1, 2, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 1, 4, 1, 3, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 1, 8, 1, 5, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 1, 16, 1, 6, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 1, 24, 1, 9, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 1, 32, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 2, 1, 1, 2, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 2, 2, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 2, 4, 1, 3, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 2, 16, 1, 6, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 2, 24, 1, 9, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 2, 32, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 212, 1, 1, 2, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 212, 2, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 212, 4, 1, 3, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 212, 8, 1, 5, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 212, 16, 1, 6, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 212, 24, 1, 9, 1, 4, 3, 1},
	{kCodecTagRaw, 4, 212, 32, 1, 16, 1, 4, 3, 1},
	{kCodecTagRle, 8, 1, 1, 1, 2, 1, 8, 2, 1},
	{kCodecTagRle, 8, 1, 2, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 1, 4, 1, 3, 1, 8, 2, 1},
	{kCodecTagRle, 8, 1, 8, 1, 5, 2, 8, 4, 1},
	{kCodecTagRle, 8, 1, 16, 1, 6, 2, 8, 8, 1},
	{kCodecTagRle, 8, 1, 24, 1, 9, 2, 8, 12, 1},
	{kCodecTagRle, 8, 1, 32, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 1, 1, 2, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 1, 2, 2, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 1, 4, 2, 1, 8, 8, 4},
	{kCodecTagRle, 8, 2, 2, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 2, 2, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 2, 4, 1, 1, 8, 8, 4},
	{kCodecTagRle, 8, 2, 4, 1, 3, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 4, 2, 3, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 4, 4, 3, 1, 8, 8, 4},
	{kCodecTagRle, 8, 2, 16, 1, 6, 2, 8, 8, 1},
	{kCodecTagRle, 8, 2, 16, 2, 6, 2, 8, 12, 2},
	{kCodecTagRle, 8, 2, 16, 4, 6, 1, 8, 8, 4},
	{kCodecTagRle, 8, 2, 24, 1, 9, 2, 8, 12, 1},
	{kCodecTagRle, 8, 2, 24, 2, 9, 2, 8, 20, 2},
	{kCodecTagRle, 8, 2, 24, 4, 9, 1, 8, 8, 4},
	{kCodecTagRle, 8, 2, 32, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 32, 2, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 2, 32, 4, 1, 1, 8, 8, 4},
	{kCodecTagRle, 8, 212, 1, 1, 2, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 1, 2, 2, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 1, 4, 2, 1, 8, 8, 4},
	{kCodecTagRle, 8, 212, 2, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 2, 2, 1, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 2, 4, 1, 1, 8, 8, 4},
	{kCodecTagRle, 8, 212, 4, 1, 3, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 4, 2, 3, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 4, 4, 3, 1, 8, 8, 4},
	{kCodecTagRle, 8, 212, 8, 1, 5, 2, 8, 4, 1},
	{kCodecTagRle, 8, 212, 8, 2, 5, 2, 8, 8, 2},
	{kCodecTagRle, 8, 212, 8, 4, 5, 1, 8, 8, 4},
	{kCodecTagRle, 8, 212, 16, 1, 6, 2, 8, 8, 1},
	{kCodecTagRle, 8, 212, 16, 2, 6, 2, 8, 12, 2},
	{kCodecTagRle, 8, 212, 16, 4, 6, 1, 8, 8, 4},
	{kCodecTagRle, 8, 212, 24, 1, 9, 2, 8, 12, 1},
	{kCodecTagRle, 8, 212, 24, 2, 9, 2, 8, 20, 2},
	{kCodecTagRle, 8, 212, 24, 4, 9, 1, 8, 8, 4},
	{kCodecTagRle, 8, 212, 32, 1, 16, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 32, 2, 16, 1, 8, 2, 1},
	{kCodecTagRle, 8, 212, 32, 4, 16, 1, 8, 8, 4},
	{kCodecTagRaw, 8, 1, 1, 1, 2, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 1, 2, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 1, 4, 1, 3, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 1, 8, 1, 5, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 1, 16, 1, 6, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 1, 24, 1, 9, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 1, 32, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 2, 1, 1, 2, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 2, 2, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 2, 4, 1, 3, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 2, 16, 1, 6, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 2, 24, 1, 9, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 2, 32, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 212, 1, 1, 2, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 212, 2, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 212, 4, 1, 3, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 212, 8, 1, 5, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 212, 16, 1, 6, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 212, 24, 1, 9, 1, 8, 3, 1},
	{kCodecTagRaw, 8, 212, 32, 1, 16, 1, 8, 3, 1},
	{kCodecTagRle, 16, 1, 1, 1, 2, 1, 16, 2, 1},
	{kCodecTagRle, 16, 1, 2, 1, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 1, 4, 1, 3, 1, 16, 2, 1},
	{kCodecTagRle, 16, 1, 8, 1, 5, 2, 16, 4, 1},
	{kCodecTagRle, 16, 1, 16, 1, 6, 2, 16, 8, 1},
	{kCodecTagRle, 16, 1, 24, 1, 9, 2, 16, 12, 1},
	{kCodecTagRle, 16, 1, 32, 1, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 1, 1, 2, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 1, 2, 2, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 1, 4, 2, 1, 16, 8, 4},
	{kCodecTagRle, 16, 2, 2, 1, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 2, 2, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 2, 4, 1, 1, 16, 8, 4},
	{kCodecTagRle, 16, 2, 4, 1, 3, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 4, 2, 3, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 4, 4, 3, 1, 16, 8, 4},
	{kCodecTagRle, 16, 2, 8, 4, 5, 1, 16, 8, 4},
	{kCodecTagRle, 16, 2, 16, 1, 6, 2, 16, 8, 1},
	{kCodecTagRle, 16, 2, 16, 2, 6, 2, 16, 12, 2},
	{kCodecTagRle, 16, 2, 16, 4, 6, 1, 16, 8, 4},
	{kCodecTagRle, 16, 2, 24, 1, 9, 2, 16, 12, 1},
	{kCodecTagRle, 16, 2, 24, 2, 9, 2, 16, 20, 2},
	{kCodecTagRle, 16, 2, 24, 4, 9, 1, 16, 8, 4},
	{kCodecTagRle, 16, 2, 32, 1, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 32, 2, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 2, 32, 4, 1, 1, 16, 8, 4},
	{kCodecTagRle, 16, 212, 1, 1, 2, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 1, 2, 2, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 1, 4, 2, 1, 16, 8, 4},
	{kCodecTagRle, 16, 212, 2, 1, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 2, 2, 1, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 2, 4, 1, 1, 16, 8, 4},
	{kCodecTagRle, 16, 212, 4, 1, 3, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 4, 2, 3, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 4, 4, 3, 1, 16, 8, 4},
	{kCodecTagRle, 16, 212, 8, 1, 5, 2, 16, 4, 1},
	{kCodecTagRle, 16, 212, 8, 2, 5, 2, 16, 8, 2},
	{kCodecTagRle, 16, 212, 8, 4, 5, 1, 16, 8, 4},
	{kCodecTagRle, 16, 212, 16, 1, 6, 2, 16, 8, 1},
	{kCodecTagRle, 16, 212, 16, 2, 6, 2, 16, 12, 2},
	{kCodecTagRle, 16, 212, 16, 4, 6, 1, 16, 8, 4},
	{kCodecTagRle, 16, 212, 24, 1, 9, 2, 16, 12, 1},
	{kCodecTagRle, 16, 212, 24, 2, 9, 2, 16, 20, 2},
	{kCodecTagRle, 16, 212, 24, 4, 9, 1, 16, 8, 4},
	{kCodecTagRle, 16, 212, 32, 1, 16, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 32, 2, 16, 1, 16, 2, 1},
	{kCodecTagRle, 16, 212, 32, 4, 16, 1, 16, 8, 4},
	{kCodecTagRaw, 16, 1, 1, 1, 2, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 1, 2, 1, 1, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 1, 4, 1, 3, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 1, 8, 1, 5, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 1, 16, 1, 6, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 1, 24, 1, 9, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 1, 32, 1, 1, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 2, 1, 1, 2, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 2, 2, 1, 1, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 2, 4, 1, 3, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 2, 8, 1, 5, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 2, 16, 1, 6, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 2, 24, 1, 9, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 2, 32, 1, 1, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 212, 1, 1, 2, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 212, 2, 1, 1, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 212, 4, 1, 3, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 212, 8, 1, 5, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 212, 16, 1, 6, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 212, 24, 1, 9, 1, 16, 3, 1},
	{kCodecTagRaw, 16, 212, 32, 1, 16, 1, 16, 3, 1},
	{kCodecTagRle, 24, 1, 1, 1, 2, 1, 24, 2, 1},
	{kCodecTagRle, 24, 1, 2, 1, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 1, 4, 1, 3, 1, 24, 2, 1},
	{kCodecTagRle, 24, 1, 8, 1, 5, 2, 24, 4, 1},
	{kCodecTagRle, 24, 1, 16, 1, 6, 2, 24, 8, 1},
	{kCodecTagRle, 24, 1, 24, 1, 9, 2, 24, 12, 1},
	{kCodecTagRle, 24, 1, 32, 1, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 1, 1, 2, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 1, 2, 2, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 1, 4, 2, 1, 24, 8, 4},
	{kCodecTagRle, 24, 2, 2, 1, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 2, 2, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 2, 4, 1, 1, 24, 8, 4},
	{kCodecTagRle, 24, 2, 4, 1, 3, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 4, 2, 3, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 4, 4, 3, 1, 24, 8, 4},
	{kCodecTagRle, 24, 2, 8, 4, 5, 1, 24, 8, 4},
	{kCodecTagRle, 24, 2, 16, 1, 6, 2, 24, 8, 1},
	{kCodecTagRle, 24, 2, 16, 2, 6, 2, 24, 12, 2},
	{kCodecTagRle, 24, 2, 16, 4, 6, 1, 24, 8, 4},
	{kCodecTagRle, 24, 2, 24, 1, 9, 2, 24, 12, 1},
	{kCodecTagRle, 24, 2, 24, 2, 9, 2, 24, 20, 2},
	{kCodecTagRle, 24, 2, 24, 4, 9, 1, 24, 8, 4},
	{kCodecTagRle, 24, 2, 32, 1, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 32, 2, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 2, 32, 4, 1, 1, 24, 8, 4},
	{kCodecTagRle, 24, 212, 1, 1, 2, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 1, 2, 2, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 1, 4, 2, 1, 24, 8, 4},
	{kCodecTagRle, 24, 212, 2, 1, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 2, 2, 1, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 2, 4, 1, 1, 24, 8, 4},
	{kCodecTagRle, 24, 212, 4, 1, 3, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 4, 2, 3, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 4, 4, 3, 1, 24, 8, 4},
	{kCodecTagRle, 24, 212, 8, 1, 5, 2, 24, 4, 1},
	{kCodecTagRle, 24, 212, 8, 2, 5, 2, 24, 8, 2},
	{kCodecTagRle, 24, 212, 8, 4, 5, 1, 24, 8, 4},
	{kCodecTagRle, 24, 212, 16, 1, 6, 2, 24, 8, 1},
	{kCodecTagRle, 24, 212, 16, 2, 6, 2, 24, 12, 2},
	{kCodecTagRle, 24, 212, 16, 4, 6, 1, 24, 8, 4},
	{kCodecTagRle, 24, 212, 24, 1, 9, 2, 24, 12, 1},
	{kCodecTagRle, 24, 212, 24, 2, 9, 2, 24, 20, 2},
	{kCodecTagRle, 24, 212, 24, 4, 9, 1, 24, 8, 4},
	{kCodecTagRle, 24, 212, 32, 1, 16, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 32, 2, 16, 1, 24, 2, 1},
	{kCodecTagRle, 24, 212, 32, 4, 16, 1, 24, 8, 4},
	{kCodecTagRaw, 24, 1, 1, 1, 2, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 1, 2, 1, 1, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 1, 4, 1, 3, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 1, 8, 1, 5, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 1, 16, 1, 6, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 1, 24, 1, 9, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 1, 32, 1, 1, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 2, 1, 1, 2, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 2, 2, 1, 1, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 2, 4, 1, 3, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 2, 8, 1, 5, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 2, 16, 1, 6, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 2, 24, 1, 9, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 2, 32, 1, 1, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 212, 1, 1, 2, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 212, 2, 1, 1, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 212, 4, 1, 3, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 212, 8, 1, 5, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 212, 16, 1, 6, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 212, 24, 1, 9, 1, 24, 3, 1},
	{kCodecTagRaw, 24, 212, 32, 1, 16, 1, 24, 3, 1},
	{kCodecTagRle, 32, 1, 1, 1, 2, 1, 32, 8, 1},
	{kCodecTagRle, 32, 1, 2, 1, 1, 1, 32, 8, 1},
	{kCodecTagRle, 32, 1, 4, 1, 3, 1, 32, 8, 1},
	{kCodecTagRle, 32, 1, 8, 1, 5, 1, 32, 8, 1},
	{kCodecTagRle, 32, 1, 16, 1, 6, 1, 32, 8, 1},
	{kCodecTagRle, 32, 1, 24, 1, 9, 1, 32, 8, 1},
	{kCodecTagRle, 32, 1, 32, 1, 1, 1, 32, 8, 1},
	{kCodecTagRle, 32, 2, 1, 1, 2, 1, 32, 8, 1},
	{kCodecTagRle, 32, 2, 2, 1, 1, 1, 32, 8, 1},
	{kCodecTagRle, 32, 2, 4, 1, 3, 1, 32, 8, 1},
	{kCodecTagRle, 32, 2, 8, 1, 5, 1, 32, 8, 1},
	{kCodecTagRle, 32, 2, 16, 1, 6, 1, 32, 8, 1},
	{kCodecTagRle, 32, 2, 24, 1, 9, 1, 32, 8, 1},
	{kCodecTagRle, 32, 2, 32, 1, 1, 1, 32, 8, 1},
	{kCodecTagRle, 32, 212, 1, 1, 2, 1, 32, 8, 1},
	{kCodecTagRle, 32, 212, 2, 1, 1, 1, 32, 8, 1},
	{kCodecTagRle, 32, 212, 4, 1, 3, 1, 32, 8, 1},
	{kCodecTagRle, 32, 212, 8, 1, 5, 1, 32, 8, 1},
	{kCodecTagRle, 32, 212, 16, 1, 6, 1, 32, 8, 1},
	{kCodecTagRle, 32, 212, 24, 1, 9, 1, 32, 8, 1},
	{kCodecTagRle, 32, 212, 32, 1, 16, 1, 32, 8, 1},
	{kCodecTagRaw, 32, 1, 1, 1, 2, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 1, 2, 1, 1, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 1, 4, 1, 3, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 1, 8, 1, 5, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 1, 16, 1, 6, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 1, 24, 1, 9, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 1, 32, 1, 1, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 2, 1, 1, 2, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 2, 2, 1, 1, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 2, 4, 1, 3, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 2, 8, 1, 5, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 2, 16, 1, 6, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 2, 24, 1, 9, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 2, 32, 1, 1, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 212, 1, 1, 2, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 212, 2, 1, 1, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 212, 4, 1, 3, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 212, 8, 1, 5, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 212, 16, 1, 6, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 212, 24, 1, 9, 1, 32, 3, 1},
	{kCodecTagRaw, 32, 212, 32, 1, 16, 1, 32, 3, 1},
	{kCodecTagRle, 34, 1, 1, 1, 2, 1, 2, 8, 1},
	{kCodecTagRle, 34, 1, 2, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 34, 1, 4, 1, 3, 1, 2, 8, 1},
	{kCodecTagRle, 34, 1, 8, 1, 5, 1, 2, 8, 1},
	{kCodecTagRle, 34, 1, 16, 1, 6, 1, 2, 8, 1},
	{kCodecTagRle, 34, 1, 24, 1, 9, 1, 2, 8, 1},
	{kCodecTagRle, 34, 1, 32, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 34, 2, 1, 1, 2, 1, 2, 8, 1},
	{kCodecTagRle, 34, 2, 2, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 34, 2, 4, 1, 3, 1, 2, 8, 1},
	{kCodecTagRle, 34, 2, 16, 1, 6, 1, 2, 8, 1},
	{kCodecTagRle, 34, 2, 24, 1, 9, 1, 2, 8, 1},
	{kCodecTagRle, 34, 2, 32, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 34, 212, 1, 1, 2, 1, 2, 8, 1},
	{kCodecTagRle, 34, 212, 2, 1, 1, 1, 2, 8, 1},
	{kCodecTagRle, 34, 212, 4, 1, 3, 1, 2, 8, 1},
	{kCodecTagRle, 34, 212, 8, 1, 5, 1, 2, 8, 1},
	{kCodecTagRle, 34, 212, 16, 1, 6, 1, 2, 8, 1},
	{kCodecTagRle, 34, 212, 24, 1, 9, 1, 2, 8, 1},
	{kCodecTagRle, 34, 212, 32, 1, 16, 1, 2, 8, 1},
	{kCodecTagRaw, 34, 1, 1, 1, 2, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 1, 2, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 1, 4, 1, 3, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 1, 8, 1, 5, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 1, 16, 1, 6, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 1, 24, 1, 9, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 1, 32, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 2, 1, 1, 2, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 2, 2, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 2, 4, 1, 3, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 2, 16, 1, 6, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 2, 24, 1, 9, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 2, 32, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 212, 1, 1, 2, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 212, 2, 1, 1, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 212, 4, 1, 3, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 212, 8, 1, 5, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 212, 16, 1, 6, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 212, 24, 1, 9, 1, 2, 3, 1},
	{kCodecTagRaw, 34, 212, 32, 1, 16, 1, 2, 3, 1},
	{kCodecTagRle, 36, 1, 1, 1, 2, 1, 4, 8, 1},
	{kCodecTagRle, 36, 1, 2, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 36, 1, 4, 1, 3, 1, 4, 8, 1},
	{kCodecTagRle, 36, 1, 8, 1, 5, 1, 4, 8, 1},
	{kCodecTagRle, 36, 1, 16, 1, 6, 1, 4, 8, 1},
	{kCodecTagRle, 36, 1, 24, 1, 9, 1, 4, 8, 1},
	{kCodecTagRle, 36, 1, 32, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 36, 2, 1, 1, 2, 1, 4, 8, 1},
	{kCodecTagRle, 36, 2, 2, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 36, 2, 4, 1, 3, 1, 4, 8, 1},
	{kCodecTagRle, 36, 2, 16, 1, 6, 1, 4, 8, 1},
	{kCodecTagRle, 36, 2, 24, 1, 9, 1, 4, 8, 1},
	{kCodecTagRle, 36, 2, 32, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 36, 212, 1, 1, 2, 1, 4, 8, 1},
	{kCodecTagRle, 36, 212, 2, 1, 1, 1, 4, 8, 1},
	{kCodecTagRle, 36, 212, 4, 1, 3, 1, 4, 8, 1},
	{kCodecTagRle, 36, 212, 8, 1, 5, 1, 4, 8, 1},
	{kCodecTagRle, 36, 212, 16, 1, 6, 1, 4, 8, 1},
	{kCodecTagRle, 36, 212, 24, 1, 9, 1, 4, 8, 1},
	{kCodecTagRle, 36, 212, 32, 1, 16, 1, 4, 8, 1},
	{kCodecTagRaw, 36, 1, 1, 1, 2, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 1, 2, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 1, 4, 1, 3, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 1, 8, 1, 5, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 1, 16, 1, 6, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 1, 24, 1, 9, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 1, 32, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 2, 1, 1, 2, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 2, 2, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 2, 4, 1, 3, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 2, 16, 1, 6, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 2, 24, 1, 9, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 2, 32, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 212, 1, 1, 2, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 212, 2, 1, 1, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 212, 4, 1, 3, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 212, 8, 1, 5, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 212, 16, 1, 6, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 212, 24, 1, 9, 1, 4, 3, 1},
	{kCodecTagRaw, 36, 212, 32, 1, 16, 1, 4, 3, 1},
	{kCodecTagRle, 40, 1, 1, 1, 2, 1, 8, 2, 1},
	{kCodecTagRle, 40, 1, 2, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 40, 1, 4, 1, 3, 1, 8, 2, 1},
	{kCodecTagRle, 40, 1, 8, 1, 5, 2, 8, 4, 1},
	{kCodecTagRle, 40, 1, 16, 1, 6, 2, 8, 8, 1},
	{kCodecTagRle, 40, 1, 24, 1, 9, 2, 8, 12, 1},
	{kCodecTagRle, 40, 1, 32, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 40, 2, 1, 1, 2, 1, 8, 2, 1},
	{kCodecTagRle, 40, 2, 2, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 40, 2, 4, 1, 3, 1, 8, 2, 1},
	{kCodecTagRle, 40, 2, 16, 1, 6, 2, 8, 8, 1},
	{kCodecTagRle, 40, 2, 24, 1, 9, 2, 8, 12, 1},
	{kCodecTagRle, 40, 2, 32, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 40, 212, 1, 1, 2, 1, 8, 2, 1},
	{kCodecTagRle, 40, 212, 2, 1, 1, 1, 8, 2, 1},
	{kCodecTagRle, 40, 212, 4, 1, 3, 1, 8, 2, 1},
	{kCodecTagRle, 40, 212, 8, 1, 5, 2, 8, 4, 1},
	{kCodecTagRle, 40, 212, 16, 1, 6, 2, 8, 8, 1},
	{kCodecTagRle, 40, 212, 24, 1, 9, 2, 8, 12, 1},
	{kCodecTagRle, 40, 212, 32, 1, 16, 1, 8, 2, 1},
	{kCodecTagRaw, 40, 1, 1, 1, 2, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 1, 2, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 1, 4, 1, 3, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 1, 8, 1, 5, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 1, 16, 1, 6, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 1, 24, 1, 9, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 1, 32, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 2, 1, 1, 2, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 2, 2, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 2, 4, 1, 3, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 2, 16, 1, 6, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 2, 24, 1, 9, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 2, 32, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 212, 1, 1, 2, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 212, 2, 1, 1, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 212, 4, 1, 3, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 212, 8, 1, 5, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 212, 16, 1, 6, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 212, 24, 1, 9, 1, 8, 3, 1},
	{kCodecTagRaw, 40, 212, 32, 1, 16, 1, 8, 3, 1},
};

QuickTime::Version codecVersionOf(int release) {
	return release == 1 ? QuickTime::kVersion1_1 : (release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12);
}

QuickTime::Matrix codecScaleMatrix(int scale) {
	QuickTime::Matrix matrix;
	memset(&matrix, 0, sizeof(matrix));
	matrix.m[0][0] = matrix.m[1][1] = scale == 2 ? 0x20000 : (scale == 4 ? 0x8000 : 0x10000);
	matrix.m[2][2] = 0x40000000;
	return matrix;
}

/**
 * A release of the legacy engine.
 *
 * It has the built-in decompressors registered.
 */
struct CodecRelease {
	QuickTime::Version version;
	QuickTimeLegacy::ComponentManager manager;

	CodecRelease(QuickTime::Version version) : version(version), manager(version) {
		QuickTime::registerBuiltinCodecs(manager, version);
	}

	QuickTime::ComponentInstance *open(uint32 tag) {
		const QuickTime::ComponentDescription looking(MKTAG('d', 'c', 'm', 'p'), tag, 0);
		return manager.open(manager.findNext(0, looking));
	}
};

} // End of namespace QuickTimeCodecNegotiation

class QuickTimeCodecNegotiationTestSuite : public CxxTest::TestSuite {
public:
	void test_negotiation_of_the_original() {
		using namespace QuickTimeCodecNegotiation;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			const int release = kReleases[r];
			CodecRelease engine(codecVersionOf(release));
			for (uint i = 0; i < ARRAYSIZE(kExpectedCodecRows); i++) {
				const ExpectedCodecRow &row = kExpectedCodecRows[i];
				if (row.release != release)
					continue;

				// the identity matrix and no matrix at all are the same request
				for (int variant = 0; variant < (row.scale == 1 ? 2 : 1); variant++) {
					QuickTime::ComponentInstance *instance = engine.open(row.tag);
					QuickTime::DecompressRequest request;
					request.width = 160;
					request.height = 120;
					request.depth = row.depth;
					request.bitmapType = row.bitmapType;
					request.outputType = QuickTime::kOutputBitmap;
					const QuickTime::Matrix matrix = codecScaleMatrix(row.scale);
					request.matrix = variant == 0 ? &matrix : 0;

					QuickTime::CodecCapabilities caps;
					const QuickTime::ComponentResult result = QuickTime::callPreDecompress(engine.manager, instance, request, caps);
					const Common::String what = Common::String::format("%s depth %d, release %d, display %d bits (bitmap type %d), scale %d",
						tag2str(row.tag), row.depth, row.release, row.display, row.bitmapType, row.scale);
					TSM_ASSERT_EQUALS(what.c_str(), (int)caps.outputType, (int)row.outputType);
					TSM_ASSERT_EQUALS(what.c_str(), caps.wantedPixelSize, row.wanted);
					TSM_ASSERT_EQUALS(what.c_str(), caps.extendWidth, row.extendWidth);
					TSM_ASSERT_EQUALS(what.c_str(), caps.extendHeight, row.extendHeight);
					// the codec answers codecConditionErr when it settled on another output type
					// than the one asked for
					TSM_ASSERT_EQUALS(what.c_str(), result,
						row.outputType == QuickTime::kOutputBitmap ? QuickTime::kNoErr : (int)QuickTime::kCodecConditionErr);
					engine.manager.close(instance);
				}
			}
		}
	}

	void test_flags_bands_and_pixel_sizes() {
		using namespace QuickTimeCodecNegotiation;
		// what the modules write before they look at the display: scaling is offered but for the
		// depths that only have raw output
		static const struct {
			uint32 tag;
			uint16 depth;
			uint32 flags;
			uint16 wanted;
		} cases[] = {
			{kCodecTagCvid, 24, 1, 24}, {kCodecTagCvid, 40, 1, 24}, {kCodecTagRpza, 16, 1, 16}, {kCodecTagSmc, 8, 1, 8}, {kCodecTagSmc, 40, 1, 8},
			{kCodecTagRle, 1, 0, 1}, {kCodecTagRle, 2, 0, 2}, {kCodecTagRle, 4, 0, 4}, {kCodecTagRle, 8, 1, 8}, {kCodecTagRle, 16, 1, 16},
			{kCodecTagRle, 24, 1, 24}, {kCodecTagRle, 32, 0, 32},
			{kCodecTagRle, 34, 0, 2}, {kCodecTagRle, 36, 0, 4}, {kCodecTagRle, 40, 1, 8},
			{kCodecTagRaw, 1, 0, 1}, {kCodecTagRaw, 8, 0, 8}, {kCodecTagRaw, 16, 0, 16}, {kCodecTagRaw, 24, 0, 24}, {kCodecTagRaw, 32, 0, 32},
			{kCodecTagRaw, 40, 0, 8}
		};

		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			CodecRelease engine(versions[v]);
			for (uint i = 0; i < ARRAYSIZE(cases); i++) {
				QuickTime::ComponentInstance *instance = engine.open(cases[i].tag);
				QuickTime::DecompressRequest request;
				request.width = 160;
				request.height = 120;
				request.depth = cases[i].depth;
				request.bitmapType = QuickTime::kBitmapRgb555;
				request.outputType = QuickTime::kOutputBitmap;

				QuickTime::CodecCapabilities caps;
				QuickTime::callPreDecompress(engine.manager, instance, request, caps);
				const Common::String what = Common::String::format("%s depth %d, release %d", tag2str(cases[i].tag), cases[i].depth, (int)versions[v]);
				TSM_ASSERT_EQUALS(what.c_str(), caps.flags, cases[i].flags);
				TSM_ASSERT_EQUALS(what.c_str(), caps.wantedPixelSize, cases[i].wanted);
				// every frame is decoded in one band
				TSM_ASSERT_EQUALS(what.c_str(), caps.bandMinimum, 120);
				TSM_ASSERT_EQUALS(what.c_str(), caps.bandIncrement, 120);
				engine.manager.close(instance);
			}
		}
	}

	void test_output_type_and_answer() {
		using namespace QuickTimeCodecNegotiation;
		CodecRelease oldest(QuickTime::kVersion1_1);
		CodecRelease newest(QuickTime::kVersion2_12);
		QuickTime::CodecCapabilities caps;
		QuickTime::DecompressRequest request;
		request.width = 160;
		request.height = 120;
		request.depth = 24;
		request.outputType = QuickTime::kOutputBitmap;

		// a bitmap type that the release has a writer for: the answer is 0
		request.bitmapType = QuickTime::kBitmapBgra32;
		QuickTime::ComponentInstance *instance = newest.open(kCodecTagCvid);
		TS_ASSERT_EQUALS(QuickTime::callPreDecompress(newest.manager, instance, request, caps), QuickTime::kNoErr);
		TS_ASSERT_EQUALS((int)caps.outputType, (int)QuickTime::kOutputBitmap);
		newest.manager.close(instance);

		// the 16-bit module has none for it: raw output, and the answer says that it is not what
		// was asked for
		instance = oldest.open(kCodecTagCvid);
		TS_ASSERT_EQUALS(QuickTime::callPreDecompress(oldest.manager, instance, request, caps), QuickTime::kCodecConditionErr);
		TS_ASSERT_EQUALS((int)caps.outputType, (int)QuickTime::kOutputRaw);
		oldest.manager.close(instance);

		// raw output asked for is raw output answered, whatever the display
		request.outputType = QuickTime::kOutputRaw;
		request.bitmapType = QuickTime::kBitmapRgb555;
		instance = newest.open(kCodecTagCvid);
		TS_ASSERT_EQUALS(QuickTime::callPreDecompress(newest.manager, instance, request, caps), QuickTime::kNoErr);
		TS_ASSERT_EQUALS((int)caps.outputType, (int)QuickTime::kOutputRaw);
		TS_ASSERT_EQUALS(caps.extendWidth, 8);
		TS_ASSERT_EQUALS(caps.extendHeight, 4);
		newest.manager.close(instance);

		// there is no hardware output: it is answered as the original answers it without a hardware
		// dispatcher
		request.outputType = QuickTime::kOutputHardware;
		instance = newest.open(kCodecTagCvid);
		TS_ASSERT_EQUALS(QuickTime::callPreDecompress(newest.manager, instance, request, caps), QuickTime::kCodecConditionErr);
		TS_ASSERT_EQUALS((int)caps.outputType, (int)QuickTime::kOutputBitmap);
		newest.manager.close(instance);

		// the Graphics codec takes 8 bit samples only and says so before it writes anything
		request.outputType = QuickTime::kOutputBitmap;
		request.depth = 16;
		caps = QuickTime::CodecCapabilities();
		caps.wantedPixelSize = 77;
		instance = newest.open(kCodecTagSmc);
		TS_ASSERT_EQUALS(QuickTime::callPreDecompress(newest.manager, instance, request, caps), QuickTime::kCodecParamErr);
		TS_ASSERT_EQUALS(caps.wantedPixelSize, 77);
		newest.manager.close(instance);
	}

	void test_codec_info_of_the_modules() {
		using namespace QuickTimeCodecNegotiation;
		static const struct {
			uint32 tag;
			uint16 speed;
			uint32 formatFlags;
			uint32 flags16Bit;
			uint32 flags32Bit;
		} modules[] = {
			{kCodecTagCvid, 186, 0x2420, 0x0C5C, 0x2C5C},
			{kCodecTagRpza, 117, 16, 0x0C5C, 0x0C5C},
			{kCodecTagRle, 269, 6015, 0x0C5C, 0x0C5C},
			{kCodecTagSmc, 72, 0x1408, 0x0C5C, 0x0C5C},
			{kCodecTagRaw, 392, 6015, 0, 0x1C}
		};

		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			CodecRelease engine(versions[v]);
			for (uint i = 0; i < ARRAYSIZE(modules); i++) {
				QuickTime::ComponentInstance *instance = engine.open(modules[i].tag);
				QuickTime::CodecInfo info;
				TS_ASSERT_EQUALS(QuickTime::callGetCodecInfo(engine.manager, instance, info), QuickTime::kNoErr);
				const Common::String what = Common::String::format("%s, release %d", tag2str(modules[i].tag), (int)versions[v]);
				// the legacy modules fill nothing else of the record
				TSM_ASSERT(what.c_str(), info.typeName.empty());
				TSM_ASSERT_EQUALS(what.c_str(), info.version, 0);
				TSM_ASSERT_EQUALS(what.c_str(), info.vendor, 0u);
				TSM_ASSERT_EQUALS(what.c_str(), info.decompressionSpeed, modules[i].speed);
				TSM_ASSERT_EQUALS(what.c_str(), info.formatFlags, modules[i].formatFlags);
				TSM_ASSERT_EQUALS(what.c_str(), info.decompressFlags, versions[v] == QuickTime::kVersion2_12 ? modules[i].flags32Bit : modules[i].flags16Bit);
				engine.manager.close(instance);
			}
		}
	}

	void test_registered_set_of_a_release() {
		using namespace QuickTimeCodecNegotiation;
		static const struct {
			uint32 tag;
			const char *name;
		} codecs[] = {{kCodecTagCvid, "Apple Cinepak"}, {kCodecTagRpza, "Apple RPZA"}, {kCodecTagRle, "Apple RLE"}, {kCodecTagSmc, "Apple SMC"},
			{kCodecTagRaw, "Apple Raw"}};

		// the versions that GetComponentVersion answered: 1.1 modules 0x0110, 2.01 modules
		// 2.0.1.41, 2.12 modules 2.1.2.59
		static const struct {
			QuickTime::Version version;
			uint32 componentVersion;
		} releases[] = {{QuickTime::kVersion1_1, 0x0110}, {QuickTime::kVersion2_01, 0x2001}, {QuickTime::kVersion2_12, 0x2102}};

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			CodecRelease engine(releases[r].version);
			TS_ASSERT_EQUALS(engine.manager.count(QuickTime::ComponentDescription(MKTAG('d', 'c', 'm', 'p'), 0, 0)), 5u);
			for (uint i = 0; i < ARRAYSIZE(codecs); i++) {
				const QuickTime::ComponentDescription looking(MKTAG('d', 'c', 'm', 'p'), codecs[i].tag, 0);
				TS_ASSERT_EQUALS(engine.manager.count(looking), 1u);

				QuickTime::ComponentDescription description;
				QuickTime::ComponentInfo info;
				TS_ASSERT(engine.manager.describe(engine.manager.findNext(0, looking), description, info));
				TS_ASSERT_EQUALS(description.manufacturer, MKTAG('a', 'p', 'p', 'l'));
				TS_ASSERT_EQUALS(info.name, codecs[i].name);
				TS_ASSERT_EQUALS(info.version, releases[r].componentVersion);
			}
		}

		// the modern releases decode through 'imdc' components
		const QuickTime::Version version = QuickTime::kVersion3_0;
		QuickTimeLegacy::ComponentManager manager(version);
		TS_ASSERT_EQUALS(QuickTime::registerBuiltinCodecs(manager, QuickTime::kVersion3_0), 0u);
	}

	void test_selectors_of_the_component_type() {
		using namespace QuickTimeCodecNegotiation;
		const QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::CodecAdapter adapter(*QuickTime::findBuiltinProfile(kCodecTagRpza), (Image::Codec *)0, version);

		// the standard selectors, GetCodecInfo, PreDecompress, DecompressBand and Busy
		for (int selector = -8; selector <= 9; selector++) {
			const bool implemented = (selector >= -6 && selector <= 0) || (selector >= 5 && selector <= 7);
			TSM_ASSERT_EQUALS(Common::String::format("selector %d", selector).c_str(), adapter.canDo(selector), implemented);
		}

		QuickTime::CodecInfo info;
		TS_ASSERT_EQUALS(adapter.dispatch(0, QuickTime::kSelectorGetCodecInfo, &info), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(info.decompressionSpeed, 117);
		TS_ASSERT_EQUALS(adapter.dispatch(0, QuickTime::kSelectorBusy, 0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(adapter.dispatch(0, 3, 0), QuickTime::kBadComponentSelector);
	}
};
