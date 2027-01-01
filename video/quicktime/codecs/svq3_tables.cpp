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

#include "video/quicktime/codecs/svq3_tables.h"

namespace QuickTime {

const uint8 kSvq3ChromaQuantizer[kSvq3QuantizerCount] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
	16, 17, 17, 18, 19, 20, 20, 21, 22, 22, 23, 23, 24, 24, 25, 25
};

const int32 kSvq3DequantScale[kSvq3QuantizerCount] = {
	3881, 4351, 4890, 5481, 6154, 6914, 7761, 8718, 9781, 10987, 12339, 13828, 15523, 17435, 19561, 21873,
	24552, 27656, 30847, 34870, 38807, 43747, 49103, 54683, 61694, 68745, 77615, 89113, 100253, 109366, 126635, 141533
};

const uint8 kSvq3IntraCodedBlockPattern[kSvq3CodedBlockPatternCount] = {
	47, 31, 15, 0, 23, 27, 29, 30, 7, 11, 13, 14, 39, 43, 45, 46,
	16, 3, 5, 10, 12, 19, 21, 26, 28, 35, 37, 42, 44, 1, 2, 4,
	8, 17, 18, 20, 24, 6, 9, 22, 25, 32, 33, 34, 36, 40, 38, 41
};

const uint8 kSvq3InterCodedBlockPattern[kSvq3CodedBlockPatternCount] = {
	0, 16, 1, 2, 4, 8, 32, 3, 5, 10, 12, 15, 47, 7, 11, 13,
	14, 6, 9, 31, 35, 37, 42, 44, 33, 34, 36, 40, 39, 43, 45, 46,
	17, 18, 20, 24, 19, 21, 26, 28, 23, 27, 29, 30, 22, 25, 38, 41
};

const Svq3ModePair kSvq3IntraModePairs[kSvq3IntraModePairCount] = {
	{0, 0}, {1, 0}, {0, 1}, {0, 2}, {1, 1}, {2, 0}, {3, 0}, {2, 1},
	{1, 2}, {0, 3}, {0, 4}, {1, 3}, {2, 2}, {3, 1}, {4, 0}, {4, 1},
	{3, 2}, {2, 3}, {1, 4}, {2, 4}, {3, 3}, {4, 2}, {4, 3}, {3, 4},
	{4, 4}
};

const uint8 kSvq3IntraModeTable[kSvq3IntraNeighbourStates][kSvq3IntraNeighbourStates][kSvq3IntraModeRanks] = {
	{{0, 9, 9, 9, 9}, {0, 2, 9, 9, 9}, {0, 2, 9, 9, 9}, {2, 0, 9, 9, 9}, {2, 0, 9, 9, 9}, {2, 0, 9, 9, 9}},
	{{0, 1, 9, 9, 9}, {0, 2, 1, 3, 4}, {0, 1, 2, 3, 4}, {2, 0, 1, 3, 4}, {0, 3, 2, 1, 4}, {0, 2, 4, 3, 1}},
	{{1, 0, 9, 9, 9}, {1, 0, 2, 3, 4}, {1, 0, 2, 3, 4}, {1, 2, 0, 3, 4}, {1, 3, 0, 2, 4}, {0, 1, 2, 4, 3}},
	{{0, 1, 9, 9, 9}, {0, 2, 1, 3, 4}, {0, 2, 1, 3, 4}, {2, 0, 3, 1, 4}, {2, 0, 3, 1, 4}, {0, 2, 3, 4, 1}},
	{{1, 0, 9, 9, 9}, {3, 0, 1, 2, 4}, {1, 0, 3, 2, 4}, {2, 3, 0, 1, 4}, {3, 0, 2, 1, 4}, {0, 1, 2, 3, 4}},
	{{1, 0, 9, 9, 9}, {0, 1, 2, 4, 3}, {1, 0, 2, 4, 3}, {2, 0, 4, 1, 3}, {0, 1, 3, 4, 2}, {0, 2, 4, 1, 3}}
};

const Svq3Intra16x16Type kSvq3Intra16x16Types[kSvq3Intra16x16TypeCount] = {
	{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {3, 0, 0}, {0, 1, 0}, {1, 1, 0}, {2, 1, 0}, {3, 1, 0},
	{0, 2, 0}, {1, 2, 0}, {2, 2, 0}, {3, 2, 0}, {0, 0, 1}, {1, 0, 1}, {2, 0, 1}, {3, 0, 1},
	{0, 1, 1}, {1, 1, 1}, {2, 1, 1}, {3, 1, 1}, {0, 2, 1}, {1, 2, 1}, {2, 2, 1}, {3, 2, 1}
};

const Svq3LevelRun kSvq3ZigzagCodes[31] = {
	{0, 0}, {1, 0}, {-1, 0}, {1, 1}, {-1, 1}, {1, 2}, {-1, 2}, {2, 0},
	{-2, 0}, {1, 3}, {-1, 3}, {1, 4}, {-1, 4}, {1, 5}, {-1, 5}, {3, 0},
	{-3, 0}, {2, 1}, {-2, 1}, {2, 2}, {-2, 2}, {1, 6}, {-1, 6}, {1, 7},
	{-1, 7}, {1, 8}, {-1, 8}, {1, 9}, {-1, 9}, {4, 0}, {-4, 0}
};

const uint8 kSvq3ZigzagEscapeLevel[16] = {
	5, 3, 3, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1
};

const Svq3LevelRun kSvq3SplitCodes[31] = {
	{0, 0}, {1, 0}, {-1, 0}, {1, 1}, {-1, 1}, {2, 0}, {-2, 0}, {1, 2},
	{-1, 2}, {3, 0}, {-3, 0}, {4, 0}, {-4, 0}, {5, 0}, {-5, 0}, {1, 3},
	{-1, 3}, {1, 4}, {-1, 4}, {2, 1}, {-2, 1}, {3, 1}, {-3, 1}, {6, 0},
	{-6, 0}, {7, 0}, {-7, 0}, {8, 0}, {-8, 0}, {9, 0}, {-9, 0}
};

const uint8 kSvq3SplitEscapeLevel[8] = {
	10, 4, 2, 2, 2, 1, 1, 1
};

const Svq3LevelRun kSvq3ChromaDcCodes[23] = {
	{0, 0}, {1, 0}, {-1, 0}, {2, 0}, {-2, 0}, {1, 1}, {-1, 1}, {3, 0},
	{-3, 0}, {2, 1}, {-2, 1}, {1, 2}, {-1, 2}, {1, 3}, {-1, 3}, {4, 0},
	{-4, 0}, {3, 1}, {-3, 1}, {2, 2}, {-2, 2}, {2, 3}, {-2, 3}
};

const uint8 kSvq3ChromaDcEscapeBase[4] = {
	7, 17, 27, 29
};

const uint8 kSvq3ZigzagScan[16] = {
	0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15
};

const uint8 kSvq3SplitScan[16] = {
	0, 1, 2, 6, 10, 3, 7, 11,
	4, 8, 5, 9, 12, 13, 14, 15
};

} // End of namespace QuickTime
