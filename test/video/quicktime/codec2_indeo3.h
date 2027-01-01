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

#include "common/array.h"
#include "common/endian.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/util.h"
#include "graphics/surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/display.h"

namespace QuickTimeCodec2Indeo3 {

const uint32 kTagIv31 = MKTAG('I', 'V', '3', '1');
const uint32 kTagIv31Small = MKTAG('i', 'v', '3', '1');
const uint32 kTagIv32 = MKTAG('I', 'V', '3', '2');
const uint32 kTagIv32Small = MKTAG('i', 'v', '3', '2');
const int kBadFrameError = -8972;
const int kBadDataError = -8960;

/**
 * What PreDecompress of Indeo 3 answered in the original QuickTime engine.
 *
 * Every row is one question: a description of the size of the table, a display that asked for the
 * bitmap type, and a matrix of the given scale (1, 2, or 4 for half size). The answer is the output
 * type, the pixel size and the extends. QuickTime 1.1 has no rows of a scale other than 1: the tool
 * that collected the rows does not apply the matrix for that release. QuickTime 2.01 has no rows
 * for the display of 8 bits, which the tool cannot run in that release.
 */
struct ExpectedRow {
	uint16 release;
	uint8 display;
	uint8 scale;
	uint8 bitmapType;
	uint8 outputType;
	uint8 wanted;
	uint8 extendWidth;
	uint8 extendHeight;
};

const ExpectedRow kRows160x120[] = {
	{1, 1, 1, 2, 1, 24, 9, 4},
	{1, 2, 1, 1, 1, 24, 9, 4},
	{1, 4, 1, 3, 1, 24, 9, 4},
	{1, 8, 1, 5, 2, 8, 0, 4},
	{1, 16, 1, 6, 2, 16, 0, 4},
	{1, 24, 1, 9, 1, 24, 9, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 1, 1, 2, 1, 24, 9, 4},
	{2, 1, 2, 2, 1, 24, 9, 4},
	{2, 1, 4, 2, 1, 24, 9, 4},
	{2, 2, 1, 1, 1, 24, 9, 4},
	{2, 2, 2, 1, 1, 24, 9, 4},
	{2, 2, 4, 1, 1, 24, 9, 4},
	{2, 4, 1, 3, 1, 24, 9, 4},
	{2, 4, 2, 3, 1, 24, 9, 4},
	{2, 4, 4, 3, 1, 24, 9, 4},
	{2, 8, 4, 5, 1, 24, 9, 4},
	{2, 16, 1, 6, 2, 16, 0, 4},
	{2, 16, 2, 6, 2, 16, 0, 8},
	{2, 16, 4, 6, 1, 24, 9, 4},
	{2, 24, 1, 9, 1, 24, 9, 4},
	{2, 24, 2, 9, 1, 24, 9, 4},
	{2, 24, 4, 9, 1, 24, 9, 4},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{2, 32, 4, 1, 1, 24, 9, 4},
	{212, 1, 1, 2, 1, 24, 9, 4},
	{212, 1, 2, 2, 1, 24, 9, 4},
	{212, 1, 4, 2, 1, 24, 9, 4},
	{212, 2, 1, 1, 1, 24, 9, 4},
	{212, 2, 2, 1, 1, 24, 9, 4},
	{212, 2, 4, 1, 1, 24, 9, 4},
	{212, 4, 1, 3, 1, 24, 9, 4},
	{212, 4, 2, 3, 1, 24, 9, 4},
	{212, 4, 4, 3, 1, 24, 9, 4},
	{212, 8, 1, 5, 2, 8, 0, 4},
	{212, 8, 2, 5, 2, 8, 0, 8},
	{212, 8, 4, 5, 1, 24, 9, 4},
	{212, 16, 1, 6, 2, 16, 0, 4},
	{212, 16, 2, 6, 2, 16, 0, 8},
	{212, 16, 4, 6, 1, 24, 9, 4},
	{212, 24, 1, 9, 1, 24, 9, 4},
	{212, 24, 2, 9, 1, 24, 9, 4},
	{212, 24, 4, 9, 1, 24, 9, 4},
	{212, 32, 1, 16, 1, 24, 9, 4},
	{212, 32, 2, 16, 1, 24, 9, 4},
	{212, 32, 4, 16, 1, 24, 9, 4},
};

const ExpectedRow kRows161x121[] = {
	{1, 16, 1, 6, 1, 24, 9, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 16, 1, 6, 1, 24, 9, 4},
	{2, 16, 2, 6, 1, 24, 9, 4},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{212, 16, 1, 6, 1, 24, 9, 4},
	{212, 16, 2, 6, 1, 24, 9, 4},
	{212, 32, 1, 16, 1, 24, 9, 4},
	{212, 32, 2, 16, 1, 24, 9, 4},
};

const ExpectedRow kRows20x100[] = {
	{1, 16, 1, 6, 2, 16, 0, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 16, 1, 6, 2, 16, 0, 4},
	{2, 16, 2, 6, 2, 16, 0, 8},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{212, 16, 1, 6, 2, 16, 0, 4},
	{212, 16, 2, 6, 2, 16, 0, 8},
	{212, 32, 1, 16, 1, 24, 9, 4},
	{212, 32, 2, 16, 1, 24, 9, 4},
};

const ExpectedRow kRows162x120[] = {
	{1, 16, 1, 6, 1, 24, 9, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 16, 1, 6, 1, 24, 9, 4},
	{2, 16, 2, 6, 1, 24, 9, 4},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{212, 16, 1, 6, 1, 24, 9, 4},
	{212, 16, 2, 6, 1, 24, 9, 4},
	{212, 32, 1, 16, 1, 24, 9, 4},
	{212, 32, 2, 16, 1, 24, 9, 4},
};

const ExpectedRow kRows400x48[] = {
	{1, 16, 1, 6, 2, 16, 0, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 16, 1, 6, 2, 16, 0, 4},
	{2, 16, 2, 6, 2, 16, 0, 8},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{212, 16, 1, 6, 2, 16, 0, 4},
	{212, 16, 2, 6, 2, 16, 0, 8},
	{212, 32, 1, 16, 1, 24, 9, 4},
	{212, 32, 2, 16, 1, 24, 9, 4},
};

const ExpectedRow kRows640x480[] = {
	{1, 16, 1, 6, 2, 16, 0, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 16, 1, 6, 2, 16, 0, 4},
	{2, 16, 2, 6, 2, 16, 0, 8},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{212, 16, 1, 6, 2, 16, 0, 4},
	{212, 16, 2, 6, 2, 16, 0, 8},
	{212, 32, 1, 16, 1, 24, 9, 4},
	{212, 32, 2, 16, 1, 24, 9, 4},
};

/**
 * Five frames of 32 by 32 pixels that were made for the tests (they come from no movie). The first
 * is a key frame of blocks of one value. The second uses the other set of planes with vectors,
 * skipped blocks, runs and a null cell. The third has blocks of 4 by 8 samples with coded lines and
 * a cell of the 4 by 8 family that is predicted from the second frame. The fourth has blocks of 8
 * by 8 samples and blocks that serve in pairs, and the fifth is intra again, with pairs of blocks,
 * a run and a null cell.
 */
const byte kFrame1[226] = {
	0x01, 0x00, 0x01, 0x00, 0x07, 0x00, 0x00, 0x00, 0x4F, 0x4D, 0x09, 0x1C, 0x01, 0x00, 0x5A, 0x5A,
	0x20, 0x00, 0x00, 0x00, 0x01, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x4C, 0x00, 0x00, 0x00, 0x3E, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0xB0, 0x00, 0xF8, 0x50, 0xF8, 0x28, 0xF8, 0x3C, 0xF8, 0x60, 0x00, 0x00,
	0x00, 0x00, 0xB0, 0x00, 0xF8, 0x30, 0xF8, 0x58, 0xF8, 0x44, 0xF8, 0x20, 0x00, 0x00, 0x00, 0x00,
	0xB0, 0x00, 0xF8, 0x10, 0xF8, 0x19, 0xF8, 0x22, 0xF8, 0x2B, 0xF8, 0x34, 0xF8, 0x3D, 0xF8, 0x46,
	0xF8, 0x4F, 0xF8, 0x69, 0xF8, 0x72, 0xF8, 0x7B, 0xF8, 0x04, 0xF8, 0x0D, 0xF8, 0x16, 0xF8, 0x1F,
	0xF8, 0x28, 0xF8, 0x42, 0xF8, 0x4B, 0xF8, 0x54, 0xF8, 0x5D, 0xF8, 0x66, 0xF8, 0x6F, 0xF8, 0x78,
	0xF8, 0x01, 0xF8, 0x1B, 0xF8, 0x24, 0xF8, 0x2D, 0xF8, 0x36, 0xF8, 0x3F, 0xF8, 0x48, 0xF8, 0x51,
	0xF8, 0x5A, 0xF8, 0x74, 0xF8, 0x7D, 0xF8, 0x06, 0xF8, 0x0F, 0xF8, 0x18, 0xF8, 0x21, 0xF8, 0x2A,
	0xF8, 0x33, 0xF8, 0x4D, 0xF8, 0x56, 0xF8, 0x5F, 0xF8, 0x68, 0xF8, 0x71, 0xF8, 0x7A, 0xF8, 0x03,
	0xF8, 0x0C, 0xF8, 0x26, 0xF8, 0x2F, 0xF8, 0x38, 0xF8, 0x41, 0xF8, 0x4A, 0xF8, 0x53, 0xF8, 0x5C,
	0xF8, 0x65, 0xF8, 0x7F, 0xF8, 0x08, 0xF8, 0x11, 0xF8, 0x1A, 0xF8, 0x23, 0xF8, 0x2C, 0xF8, 0x35,
	0xF8, 0x3E
};

const byte kFrame2[127] = {
	0x02, 0x00, 0x01, 0x00, 0x0E, 0x00, 0x00, 0x00, 0x46, 0x4D, 0x09, 0x1C, 0x02, 0x00, 0x5A, 0x5A,
	0x20, 0x00, 0x00, 0x02, 0x02, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x49, 0x00, 0x00, 0x00, 0x3B, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x00, 0x00, 0xFB, 0x24, 0x00, 0x00, 0x00, 0x00, 0xB0,
	0x00, 0xF8, 0x34, 0xF8, 0x4C, 0xF8, 0x2C, 0xF8, 0x5C, 0x02, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00,
	0x00, 0x3F, 0x00, 0x00, 0xFA, 0xF8, 0x40, 0xF9, 0xFB, 0x23, 0xFB, 0x05, 0xF8, 0x10, 0xFA, 0xF8,
	0x70, 0xF9, 0xFB, 0x2A, 0xFA, 0xF8, 0x22, 0xFB, 0x01, 0xF8, 0x33, 0xF8, 0x44, 0x01, 0x80
};

const byte kFrame3[215] = {
	0x03, 0x00, 0x01, 0x00, 0x15, 0x00, 0x00, 0x00, 0x5D, 0x4D, 0x09, 0x1C, 0x03, 0x00, 0x5A, 0x5A,
	0x20, 0x00, 0x00, 0x00, 0x03, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x4B, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x00, 0xB0, 0xF8, 0x50, 0xF8, 0x20, 0x00, 0x00, 0x00,
	0x00, 0xB0, 0x00, 0xF8, 0x28, 0xF8, 0x38, 0xF8, 0x48, 0xF8, 0x58, 0x00, 0x00, 0x00, 0x00, 0xB0,
	0x30, 0xEA, 0xD3, 0xF2, 0xD9, 0xEF, 0xF2, 0xEC, 0xE4, 0xC4, 0xE0, 0xD2, 0xEC, 0xF8, 0x23, 0xC6,
	0xCD, 0xCA, 0xDA, 0xE1, 0xD2, 0xDB, 0xE5, 0xC9, 0xE7, 0xD2, 0xC3, 0xF1, 0xD0, 0xDD, 0xD4, 0xCE,
	0xDB, 0xCD, 0xF3, 0xC7, 0xCB, 0xEA, 0xEA, 0xF8, 0x2A, 0xDF, 0xCB, 0xCB, 0xC3, 0xC3, 0xD0, 0xD0,
	0xCD, 0xCD, 0xD5, 0xD7, 0xCF, 0xE5, 0xEE, 0xEB, 0xD0, 0xCE, 0xEF, 0xCF, 0xDB, 0xD6, 0xC4, 0xDA,
	0xDD, 0xF8, 0x31, 0xCD, 0xCC, 0xD3, 0xC7, 0xD8, 0xD6, 0xE9, 0xE8, 0xC3, 0xE9, 0xEE, 0xF0, 0xD8,
	0xC7, 0xD6, 0xD9, 0xD6, 0xE1, 0xEF, 0xD7, 0xCE, 0xE1, 0xE1, 0xF0, 0xF8, 0x38, 0xCE, 0xC6, 0xD3,
	0xC4, 0xF2, 0xD9, 0xDC, 0xC4, 0xE6, 0xDD, 0xDA, 0xDB, 0xE8, 0xC3, 0xDF, 0xC5, 0xF0, 0xCE, 0xEA,
	0xCF, 0xCA, 0xF3, 0xD2, 0xE0, 0xF8, 0x3F
};

const byte kFrame4[125] = {
	0x04, 0x00, 0x01, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x54, 0x4D, 0x09, 0x1C, 0x04, 0x00, 0x5A, 0x5A,
	0x20, 0x00, 0x00, 0x02, 0x04, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x4C, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x00, 0xC3, 0xF8, 0x22, 0xF8, 0x20, 0x01, 0x00, 0x00,
	0x00, 0x00, 0x00, 0xF0, 0x00, 0x00, 0xF8, 0xB5, 0xF8, 0x44, 0xF8, 0x4A, 0x01, 0x00, 0x00, 0x00,
	0x00, 0x00, 0xF0, 0x00, 0xA0, 0xF8, 0xA2, 0xF8, 0xC0, 0xF8, 0x94, 0xF8, 0xA6, 0xF8, 0x10, 0xF8,
	0x30, 0xF8, 0x50, 0xF8, 0x60, 0xF8, 0x1C, 0xF8, 0x2C, 0xF8, 0x3C, 0xF8, 0x4C
};

const byte kFrame5[145] = {
	0x05, 0x00, 0x01, 0x00, 0x23, 0x00, 0x00, 0x00, 0x6B, 0x4D, 0x09, 0x1C, 0x05, 0x00, 0x5A, 0x5A,
	0x20, 0x00, 0x00, 0x00, 0x05, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x3D, 0x00, 0x00, 0x00, 0x35, 0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0xA0, 0x00, 0x00, 0x00, 0x00, 0xB0, 0x30, 0xF8, 0xA5, 0x00, 0x00, 0x00,
	0x00, 0xB0, 0x00, 0xF8, 0x88, 0xF8, 0x8F, 0xF8, 0x96, 0xF8, 0x9D, 0xF8, 0xA4, 0xF8, 0xAB, 0xF8,
	0xB2, 0xF8, 0xB9, 0xF8, 0xC0, 0xF8, 0xC7, 0xFB, 0x04, 0xF8, 0xE0, 0xF8, 0xDB, 0xF8, 0xD6, 0xF8,
	0xD1, 0xF8, 0xCC, 0xF8, 0xC7, 0xF8, 0xC2, 0xF8, 0xBD, 0xF8, 0xB8, 0xF8, 0xB3, 0xF8, 0xA0, 0xF8,
	0xA4, 0xF8, 0xA8, 0xF8, 0xAC, 0xF8, 0xB0, 0xF8, 0xB4, 0xF8, 0xB8, 0xF8, 0xBC, 0xF8, 0xC0, 0xF8,
	0xC4
};

QuickTime::Version versionOf(int release) {
	return release == 1 ? QuickTime::kVersion1_1 : (release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12);
}

QuickTime::Matrix scaleMatrix(int scale) {
	QuickTime::Matrix matrix;
	memset(&matrix, 0, sizeof(matrix));
	matrix.m[0][0] = matrix.m[1][1] = scale == 2 ? 0x20000 : (scale == 4 ? 0x8000 : 0x10000);
	matrix.m[2][2] = 0x40000000;
	return matrix;
}

/**
 * A release of the legacy engine with the built-in decompressors registered.
 */
struct Release {
	QuickTime::Version version;
	QuickTimeLegacy::ComponentManager manager;

	explicit Release(QuickTime::Version version) : version(version), manager(version) {
		QuickTime::registerIndeoJpegCodecs(manager, version);
	}

	QuickTime::ComponentInstance *open(uint32 tag) {
		const QuickTime::ComponentDescription looking(MKTAG('d', 'c', 'm', 'p'), tag, 0);
		return manager.open(manager.findNext(0, looking));
	}
};

Common::Array<byte> frameOf(int number) {
	static const byte *const kFrames[] = {kFrame1, kFrame2, kFrame3, kFrame4, kFrame5};
	static const uint kSizes[] = {sizeof(kFrame1), sizeof(kFrame2), sizeof(kFrame3), sizeof(kFrame4), sizeof(kFrame5)};
	Common::Array<byte> data;
	for (uint i = 0; i < kSizes[number - 1]; i++)
		data.push_back(kFrames[number - 1][i]);

	return data;
}

/**
 * One sample description of a movie: what the player keeps between the frames.
 *
 * It negotiates the way the player does and gives the picture of the last frame as the red, green
 * and blue samples (or as their md5 sum).
 */
class Session {
public:
	Session(Release &release, uint32 tag, uint16 width, uint16 height, QuickTime::OutputType outputType, uint8 bitmapType, int scale = 1) :
			_release(release), _instance(release.open(tag)), _width(width), _height(height), _bitmapType(bitmapType), _scale(scale),
			_result(QuickTime::kNoErr), _frames(0) {
		if (!_instance) {
			_result = QuickTime::kCodecParamErr;
			return;
		}

		_matrix = scaleMatrix(scale);
		_query.width = width;
		_query.height = height;
		_query.depth = 24;
		_query.sourceRect = Common::Rect(width, height);
		_query.destRect = Common::Rect(width * scale, height * scale);
		_query.bitmapType = bitmapType;
		_query.outputType = outputType;
		_query.matrix = scale == 1 ? nullptr : &_matrix;
		if (bitmapType == QuickTime::kBitmapIndex8) {
			// the display of 8 bits gives the module its table of the dithering
			_converter.reset(new QuickTime::FrameConverter(QuickTime::DisplayModel::forDepth(8), release.version));
			_query.converter = _converter.get();
			_query.dither = _converter->ditherTable();
		}

		_result = QuickTime::callPreDecompress(_release.manager, _instance, _query, _capabilities);
		const bool raw = _capabilities.outputType == QuickTime::kOutputRaw;
		const bool sixteen = !raw && bitmapType != QuickTime::kBitmapBgr888 && bitmapType != QuickTime::kBitmapIndex8;
		Graphics::PixelFormat format = sixteen ? Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0) : Graphics::PixelFormat::createFormatRGB24();
		if (!raw && bitmapType == QuickTime::kBitmapIndex8)
			format = Graphics::PixelFormat::createFormatCLUT8();

		const int factor = raw ? 1 : scale;
		_surface.create(width * factor + _capabilities.extendWidth, height * factor + _capabilities.extendHeight, format);
	}

	~Session() {
		_surface.free();
		if (_instance)
			_release.manager.close(_instance);
	}

	bool opened() const { return _instance != nullptr; }
	QuickTime::ComponentResult negotiated() const { return _result; }
	const QuickTime::CodecCapabilities &capabilities() const { return _capabilities; }

	QuickTime::ComponentResult decode(const byte *data, uint32 size, bool show = true) {
		QuickTime::DecompressRequest request = _query;
		request.compressed = data;
		request.compressedSize = size;
		request.frameNumber = ++_frames;
		request.stopRow = _height;
		request.outputType = _capabilities.outputType;
		request.destination = show ? &_surface : nullptr;
		return QuickTime::callDecompressBand(_release.manager, _instance, request);
	}

	QuickTime::ComponentResult decode(const Common::Array<byte> &frame, bool show = true) { return decode(frame.data(), frame.size(), show); }

	/**
	 * The red, green and blue samples of the image (twice the size for a bitmap
	 * of the double scale).
	 */
	Common::Array<byte> samples() const {
		const bool raw = _capabilities.outputType == QuickTime::kOutputRaw;
		const uint factor = raw ? 1 : _scale;
		Common::Array<byte> rgb;
		for (uint y = 0; y < _height * factor; y++) {
			for (uint x = 0; x < _width * factor; x++) {
				byte r, g, b;
				const byte *p = (const byte *)_surface.getBasePtr(x, y);
				if (raw) {
					r = p[0];
					g = p[1];
					b = p[2];
				} else if (_bitmapType == QuickTime::kBitmapIndex8) {
					r = g = b = p[0];
				} else if (_bitmapType == QuickTime::kBitmapBgr888) {
					b = p[0];
					g = p[1];
					r = p[2];
				} else {
					_surface.format.colorToRGB(*(const uint16 *)p, r, g, b);
				}

				rgb.push_back(r);
				rgb.push_back(g);
				rgb.push_back(b);
			}
		}

		return rgb;
	}

	Common::String picture() const {
		const Common::Array<byte> rgb = samples();
		Common::MemoryReadStream stream(rgb.data(), rgb.size());
		return Common::computeStreamMD5AsString(stream);
	}

private:
	Release &_release;
	QuickTime::ComponentInstance *_instance;
	uint16 _width;
	uint16 _height;
	uint8 _bitmapType;
	int _scale;
	QuickTime::ComponentResult _result;
	QuickTime::Matrix _matrix;
	Common::ScopedPtr<QuickTime::FrameConverter> _converter;
	QuickTime::DecompressRequest _query;
	QuickTime::CodecCapabilities _capabilities;
	Graphics::Surface _surface;
	int _frames;
};

/**
 * A small generator of numbers, so that the damage to the frames is the same in
 * every run.
 */
class NumberSource {
public:
	explicit NumberSource(uint32 seed) : _state(seed) {}

	uint32 next() {
		_state = _state * 1664525u + 1013904223u;
		return _state >> 8;
	}

private:
	uint32 _state;
};

} // End of namespace QuickTimeCodec2Indeo3

class QuickTimeCodec2Indeo3TestSuite : public CxxTest::TestSuite {
public:
	void test_registered_for_the_four_names_in_every_release() {
		using namespace QuickTimeCodec2Indeo3;
		static const uint32 kTags[] = {kTagIv31, kTagIv31Small, kTagIv32, kTagIv32Small};
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			for (uint t = 0; t < ARRAYSIZE(kTags); t++) {
				QuickTime::ComponentInstance *instance = engine.open(kTags[t]);
				TSM_ASSERT("component of the name", instance != nullptr);
				if (instance)
					engine.manager.close(instance);
			}
		}
	}

	void test_codec_information() {
		using namespace QuickTime;
		using namespace QuickTimeCodec2Indeo3;
		static const int kReleases[] = {1, 2, 212};
		static const uint32 kTags[] = {kTagIv31, kTagIv31Small, kTagIv32, kTagIv32Small};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			for (uint t = 0; t < ARRAYSIZE(kTags); t++) {
				ComponentInstance *instance = engine.open(kTags[t]);
				TS_ASSERT(instance != nullptr);
				if (!instance)
					continue;

				CodecInfo info;
				TS_ASSERT_EQUALS(callGetCodecInfo(engine.manager, instance, info), kNoErr);
				TS_ASSERT_EQUALS(info.typeName, "Intel Indeo(TM) Video R3.2");
				TS_ASSERT_EQUALS(info.version, 1);
				TS_ASSERT_EQUALS(info.vendor, MKTAG('i', 'n', 't', 'l'));
				TS_ASSERT_EQUALS(info.revisionLevel, 0x3016);
				TS_ASSERT_EQUALS(info.decompressFlags, 0x0C5Cu);
				TS_ASSERT_EQUALS(info.formatFlags, 0x2038u);
				// the later release ranks the module a little faster
				TS_ASSERT_EQUALS(info.decompressionSpeed, kReleases[r] == 212 ? 60 : 62);
				engine.manager.close(instance);
			}
		}
	}

	void test_negotiation_of_the_original() {
		using namespace QuickTimeCodec2Indeo3;
		checkRows(kRows160x120, ARRAYSIZE(kRows160x120), 160, 120);
		checkRows(kRows161x121, ARRAYSIZE(kRows161x121), 161, 121);
		checkRows(kRows20x100, ARRAYSIZE(kRows20x100), 20, 100);
		checkRows(kRows162x120, ARRAYSIZE(kRows162x120), 162, 120);
		checkRows(kRows400x48, ARRAYSIZE(kRows400x48), 400, 48);
		checkRows(kRows640x480, ARRAYSIZE(kRows640x480), 640, 480);
	}

	void test_the_other_names_negotiate_like_the_first() {
		using namespace QuickTimeCodec2Indeo3;
		static const uint32 kTags[] = {kTagIv31, kTagIv31Small, kTagIv32Small};
		for (uint t = 0; t < ARRAYSIZE(kTags); t++)
			checkRows(kRows160x120, ARRAYSIZE(kRows160x120), 160, 120, kTags[t]);
	}

	void test_a_band_is_the_whole_image() {
		using namespace QuickTimeCodec2Indeo3;
		Release engine(versionOf(212));
		Session session(engine, kTagIv32, 160, 122, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
		TS_ASSERT_EQUALS(session.negotiated(), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.capabilities().bandMinimum, 124);
		TS_ASSERT_EQUALS(session.capabilities().bandIncrement, 124);
		TS_ASSERT_EQUALS(session.capabilities().flags, 0u);
	}

	void test_the_bitmap_of_24_bits_is_the_one_of_the_older_releases() {
		using namespace QuickTimeCodec2Indeo3;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session session(engine, kTagIv32, 160, 120, QuickTime::kOutputBitmap, QuickTime::kBitmapBgr888);
			if (kReleases[r] == 212) {
				// the output type of 2.12 is raw, so the call answers that it settled on another
				// one
				TS_ASSERT_EQUALS(session.negotiated(), QuickTime::kCodecConditionErr);
				TS_ASSERT_EQUALS(session.capabilities().outputType, QuickTime::kOutputRaw);
			} else {
				TS_ASSERT_EQUALS(session.negotiated(), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(session.capabilities().outputType, QuickTime::kOutputBitmap);
				TS_ASSERT_EQUALS(session.capabilities().wantedPixelSize, 24);
				TS_ASSERT_EQUALS(session.capabilities().extendWidth, 0);
				TS_ASSERT_EQUALS(session.capabilities().extendHeight, 4);
			}
		}
	}

	void test_sizes_that_the_module_cannot_do() {
		using namespace QuickTimeCodec2Indeo3;
		static const uint16 kSizes[][2] = {{12, 12}, {16, 12}, {12, 16}, {644, 480}, {640, 484}, {1000, 100}, {100, 1000}, {0, 0}};
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			for (uint i = 0; i < ARRAYSIZE(kSizes); i++) {
				Release engine(versionOf(kReleases[r]));
				QuickTime::ComponentInstance *instance = engine.open(kTagIv32);
				QuickTime::DecompressRequest request;
				request.width = kSizes[i][0];
				request.height = kSizes[i][1];
				request.depth = 24;
				request.sourceRect = Common::Rect(request.width, request.height);
				request.bitmapType = QuickTime::kBitmapRgb555;
				request.outputType = QuickTime::kOutputBitmap;
				QuickTime::CodecCapabilities capabilities;
				TSM_ASSERT_EQUALS("size", QuickTime::callPreDecompress(engine.manager, instance, request, capabilities), kBadFrameError);
				engine.manager.close(instance);
			}

			// the smallest and the largest sizes that it does
			static const uint16 kEdges[][2] = {{16, 16}, {640, 480}, {16, 480}, {640, 16}};
			for (uint i = 0; i < ARRAYSIZE(kEdges); i++) {
				Release engine(versionOf(kReleases[r]));
				Session session(engine, kTagIv32, kEdges[i][0], kEdges[i][1], QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555);
				TSM_ASSERT_EQUALS("edge", session.negotiated(), QuickTime::kNoErr);
			}
		}
	}

	void test_frames_made_for_the_tests_show_what_the_original_showed() {
		using namespace QuickTimeCodec2Indeo3;
		static const struct {
			const char *raw;
			const char *bitmap;
			const char *doubled;
		} kPictures[] = {
			{"89ddb23029f31d215c1bf789a1990c2a", "d5e3f2960c4c1cb418b05d183b917c1f", "e81e32d4e1998ea33dbb385a4439a4e4"},
			{"2a8b98b7fced1a0b4b100f2f34d74de8", "c0446b59d7ddb47a99cf00c35447f4cb", "8d2627937981a8a94d7a0a8665083aab"},
			{"418f60af332a579afc4eae4883320add", "525200a2cbb110e1db5512adf5846aa2", "6e1e5de76f359d57ec8e87f693011c0d"},
			{"a3701b6d254880da5c16eae2aa7a608a", "0a4019f371f52db1924757d65ae7add7", "a52ec5c8c31d1d613fddc732beab5c93"},
			{"953454dabbb575544a250269ac36bd6b", "7a6b5e904366166564bd69f5a7858231", "d54e82ff31ee88119021cf1a38d50d87"},
		};

		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session raw(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
			Session bitmap(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555);
			Session doubled(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555, 2);
			TS_ASSERT_EQUALS(raw.negotiated(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(bitmap.negotiated(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(doubled.negotiated(), QuickTime::kNoErr);
			for (int number = 1; number <= 5; number++) {
				const Common::Array<byte> frame = frameOf(number);
				TS_ASSERT_EQUALS(raw.decode(frame), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(raw.picture(), kPictures[number - 1].raw);
				TS_ASSERT_EQUALS(bitmap.decode(frame), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(bitmap.picture(), kPictures[number - 1].bitmap);

				// the first release does not write at twice the size (the tool of the original does
				// not ask for it)
				if (kReleases[r] != 1) {
					TS_ASSERT_EQUALS(doubled.decode(frame), QuickTime::kNoErr);
					TS_ASSERT_EQUALS(doubled.picture(), kPictures[number - 1].doubled);
				}
			}
		}
	}

	void test_a_frame_that_shows_nothing_changes_nothing() {
		using namespace QuickTimeCodec2Indeo3;
		Release engine(versionOf(2));
		Session session(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
		const Common::Array<byte> first = frameOf(1);
		TS_ASSERT_EQUALS(session.decode(first), QuickTime::kNoErr);
		const Common::String before = session.picture();

		// a header that says that the frame has no data (the size that it keeps for it is 128)
		Common::Array<byte> empty;
		empty.resize(128);
		WRITE_LE_UINT32(&empty[20], 128);
		TS_ASSERT_EQUALS(session.decode(empty), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.picture(), before);

		// and a sample of no bytes
		TS_ASSERT_EQUALS(session.decode(first.data(), 0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.picture(), before);
	}

	void test_decoding_without_a_destination_builds_the_same_state() {
		using namespace QuickTimeCodec2Indeo3;
		Release engine(versionOf(212));
		Session shown(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
		Session hidden(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
		TS_ASSERT_EQUALS(shown.decode(frameOf(1)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(shown.decode(frameOf(2)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(shown.decode(frameOf(3)), QuickTime::kNoErr);

		// the state that a seek rebuilds: the frames are decoded without showing them
		TS_ASSERT_EQUALS(hidden.decode(frameOf(1), false), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(hidden.decode(frameOf(2), false), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(hidden.decode(frameOf(3)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(hidden.picture(), shown.picture());
	}

	void test_the_bitmap_of_24_bits_is_close_to_the_raw_output() {
		using namespace QuickTimeCodec2Indeo3;
		// the bitmap of the older releases has the colours of the raw output, blue first, rounded a
		// little differently; the display of the original engine never asks for it, so there is no
		// picture of it to compare with
		static const int kReleases[] = {1, 2};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session raw(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
			Session bgr(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapBgr888);
			for (int number = 1; number <= 5; number++) {
				TS_ASSERT_EQUALS(raw.decode(frameOf(number)), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(bgr.decode(frameOf(number)), QuickTime::kNoErr);
				const Common::Array<byte> a = raw.samples();
				const Common::Array<byte> b = bgr.samples();
				TS_ASSERT_EQUALS(a.size(), b.size());
				int worst = 0;
				for (uint i = 0; i < a.size() && i < b.size(); i++) {
					const int d = (int)a[i] - (int)b[i];
					worst = MAX(worst, d < 0 ? -d : d);
				}

				TSM_ASSERT_LESS_THAN_EQUALS("rounding of the sums", worst, 1);
			}
		}
	}

	void test_every_kind_of_output_decodes_the_frames() {
		using namespace QuickTimeCodec2Indeo3;
		static const struct {
			QuickTime::OutputType type;
			uint8 bitmap;
			int scale;
			bool olderOnly;
		} kOutputs[] = {
			{QuickTime::kOutputRaw, QuickTime::kBitmapRgb888, 1, false},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapIndex8, 1, false},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555, 1, false},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapRgb565, 1, false},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapBgr888, 1, true},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapIndex8, 2, false},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555, 2, false},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapRgb565, 2, false},
			{QuickTime::kOutputBitmap, QuickTime::kBitmapBgr888, 2, true}
		};

		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			for (uint k = 0; k < ARRAYSIZE(kOutputs); k++) {
				if (kOutputs[k].olderOnly && kReleases[r] == 212)
					continue;

				Release engine(versionOf(kReleases[r]));
				Session session(engine, kTagIv32, 32, 32, kOutputs[k].type, kOutputs[k].bitmap, kOutputs[k].scale);
				TSM_ASSERT("negotiated", session.negotiated() == QuickTime::kNoErr);
				for (int number = 1; number <= 5; number++)
					TSM_ASSERT_EQUALS("frame", session.decode(frameOf(number)), QuickTime::kNoErr);
			}
		}
	}

	void test_headers_that_the_decoder_refuses() {
		using namespace QuickTimeCodec2Indeo3;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session session(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
			TS_ASSERT_EQUALS(session.decode(frameOf(1)), QuickTime::kNoErr);
			const Common::String before = session.picture();

			// what the header holds: the version (word at 16), the flags (18), the checksum (the
			// words at 0, 4, 8 and 12)
			static const struct {
				uint offset;
				byte change;
				const char *what;
			} kHeaders[] = {
				{16, 0x01, "version"}, {18, 0x02, "flag of half pixel vectors"}, {18, 0x10, "flag 16"}, {18, 0x20, "flag 32"},
				{8, 0x01, "checksum"}, {0, 0x80, "checksum of the first word"}, {12, 0x40, "checksum of the last word"}
			};
			for (uint i = 0; i < ARRAYSIZE(kHeaders); i++) {
				Common::Array<byte> frame = frameOf(2);
				frame[kHeaders[i].offset] ^= kHeaders[i].change;
				TSM_ASSERT_EQUALS(kHeaders[i].what, session.decode(frame), kBadFrameError);
				TSM_ASSERT_EQUALS(kHeaders[i].what, session.picture(), before);
			}
		}
	}

	void test_data_that_makes_no_sense_is_refused() {
		using namespace QuickTimeCodec2Indeo3;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session session(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
			TS_ASSERT_EQUALS(session.decode(frameOf(1)), QuickTime::kNoErr);
			const Common::String before = session.picture();

			// a plane that starts far behind the frame, more vectors than a plane can have, a mode
			// that no cell has
			Common::Array<byte> offset = frameOf(1);
			WRITE_LE_UINT32(&offset[32], 0x7000);
			TS_ASSERT_EQUALS(session.decode(offset), kBadDataError);
			Common::Array<byte> vectors = frameOf(1);
			WRITE_LE_UINT32(&vectors[64], 300);
			TS_ASSERT_EQUALS(session.decode(vectors), kBadDataError);
			Common::Array<byte> mode = frameOf(1);
			mode[64 + 4 + 1] = 0x20;
			TS_ASSERT_EQUALS(session.decode(mode), kBadDataError);
			Common::Array<byte> tiny = frameOf(1);
			tiny.resize(40);
			TS_ASSERT_EQUALS(session.decode(tiny), kBadDataError);
			TS_ASSERT_EQUALS(session.picture(), before);
		}
	}

	void test_the_codebook_that_the_frame_names() {
		using namespace QuickTimeCodec2Indeo3;
		// the frames name the first of sixteen tables out of the 24 of the module and the 24 of the
		// blocks of 8 by 8; a codebook that leaves the 48 tables is refused
		Release engine(versionOf(2));
		Session session(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
		for (int offset = -128; offset < 128; offset++) {
			Common::Array<byte> frame = frameOf(1);
			frame[24] = (byte)offset;
			const QuickTime::ComponentResult result = session.decode(frame);
			TSM_ASSERT_EQUALS("codebook offset", result == QuickTime::kNoErr, offset >= 0 && offset <= 32);
		}
	}

	void test_damaged_frames_never_crash() {
		using namespace QuickTimeCodec2Indeo3;
		static const int kReleases[] = {1, 2, 212};
		static const byte kChanges[] = {0x00, 0xFF, 0x80, 0xF8, 0xFB, 0x55};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session raw(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
			Session bitmap(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555);
			for (int number = 1; number <= 5; number++) {
				const Common::Array<byte> good = frameOf(number);
				for (int previous = 1; previous < number; previous++) {
					raw.decode(frameOf(previous));
					bitmap.decode(frameOf(previous));
				}

				for (uint i = 0; i < good.size(); i++) {
					for (uint c = 0; c < ARRAYSIZE(kChanges); c++) {
						Common::Array<byte> frame = good;
						frame[i] = kChanges[c];
						raw.decode(frame);
						bitmap.decode(frame);
					}
				}

				for (uint size = 0; size <= good.size(); size++) {
					raw.decode(good.data(), size);
					bitmap.decode(good.data(), size);
				}
			}
		}
	}

	void test_frames_with_random_damage_never_crash() {
		using namespace QuickTimeCodec2Indeo3;
		NumberSource numbers(7);
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session raw(engine, kTagIv32, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
			Session bitmap(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555, kReleases[r] == 1 ? 1 : 2);
			Session indexed(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapIndex8, kReleases[r] == 2 ? 1 : 2);
			Session high(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb565);
			Session blueFirst(engine, kTagIv32, 32, 32, QuickTime::kOutputBitmap, QuickTime::kBitmapBgr888, kReleases[r] == 1 ? 2 : 1);
			for (int round = 0; round < 1500; round++) {
				Common::Array<byte> frame = frameOf(1 + round % 5);
				const uint changes = 1 + numbers.next() % 6;
				for (uint i = 0; i < changes; i++)
					frame[numbers.next() % frame.size()] = (byte)numbers.next();

				// the header keeps its checksum often, so that the planes are reached
				if (round % 2)
					WRITE_LE_UINT32(&frame[8], READ_LE_UINT32(&frame[0]) ^ READ_LE_UINT32(&frame[12]) ^ READ_LE_UINT32(&frame[4]) ^ MKTAG('F', 'R', 'M', 'H'));

				raw.decode(frame);
				bitmap.decode(frame);
				indexed.decode(frame);
				high.decode(frame);
				blueFirst.decode(frame);
			}
		}
	}

	void test_images_of_every_shape_take_the_same_frames() {
		using namespace QuickTimeCodec2Indeo3;
		// the frames are the data of an image of 32 by 32, so the planes of the other sizes are not
		// the ones that they describe: the decoder has to cope with cells that do not fit, and with
		// strips of every width
		static const uint16 kSizes[][2] = {{16, 16}, {20, 28}, {32, 32}, {36, 32}, {161, 121}, {160, 120}, {164, 124}, {200, 36}, {320, 240},
			{321, 32}, {400, 48}, {480, 48}, {484, 48}, {640, 480}, {640, 16}, {16, 480}};
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			for (uint i = 0; i < ARRAYSIZE(kSizes); i++) {
				Release engine(versionOf(kReleases[r]));
				for (int kind = 0; kind < 2; kind++) {
					Session session(engine, kTagIv32, kSizes[i][0], kSizes[i][1], kind == 0 ? QuickTime::kOutputRaw : QuickTime::kOutputBitmap,
						QuickTime::kBitmapRgb555);
					for (int number = 1; number <= 5; number++)
						session.decode(frameOf(number));
				}
			}
		}
	}

private:
	void checkRows(const QuickTimeCodec2Indeo3::ExpectedRow *rows, uint count, uint16 width, uint16 height, uint32 tag = QuickTimeCodec2Indeo3::kTagIv32) {
		using namespace QuickTimeCodec2Indeo3;
		for (uint i = 0; i < count; i++) {
			const ExpectedRow &row = rows[i];
			Release engine(versionOf(row.release));
			QuickTime::ComponentInstance *instance = engine.open(tag);
			TS_ASSERT(instance != nullptr);
			if (!instance)
				continue;

			// the identity matrix and no matrix at all are the same request
			for (int variant = 0; variant < (row.scale == 1 ? 2 : 1); variant++) {
				QuickTime::DecompressRequest request;
				request.width = width;
				request.height = height;
				request.depth = 24;
				request.sourceRect = Common::Rect(width, height);
				request.bitmapType = row.bitmapType;
				request.outputType = QuickTime::kOutputBitmap;
				const QuickTime::Matrix matrix = scaleMatrix(row.scale);
				request.matrix = variant == 0 ? &matrix : nullptr;

				QuickTime::CodecCapabilities caps;
				const QuickTime::ComponentResult result = QuickTime::callPreDecompress(engine.manager, instance, request, caps);
				const Common::String what = Common::String::format("%dx%d, release %d, display %d bits (bitmap type %d), scale %d", width, height,
					row.release, row.display, row.bitmapType, row.scale);
				TSM_ASSERT_EQUALS(what.c_str(), (int)caps.outputType, (int)row.outputType);
				TSM_ASSERT_EQUALS(what.c_str(), caps.wantedPixelSize, row.wanted);
				TSM_ASSERT_EQUALS(what.c_str(), caps.extendWidth, row.extendWidth);
				TSM_ASSERT_EQUALS(what.c_str(), caps.extendHeight, row.extendHeight);
				// the codec answers codecConditionErr when it settled on another output type than
				// the one asked for
				TSM_ASSERT_EQUALS(what.c_str(), result, row.outputType == QuickTime::kOutputBitmap ? QuickTime::kNoErr : (int)QuickTime::kCodecConditionErr);
			}

			engine.manager.close(instance);
		}
	}
};
