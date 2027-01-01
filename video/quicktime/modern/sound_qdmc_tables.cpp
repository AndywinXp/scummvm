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

#include "video/quicktime/modern/sound_qdmc_tables.h"

namespace QuickTimeModern {

static const uint16 kWeightsBandGain[] = {
	3233, 1195, 1897, 877, 1240, 368, 364, 222, 103, 125, 18, 68,
	10, 25, 7, 13, 0, 18, 0, 20, 0, 31, 0, 28,
	0, 31, 0, 19, 0, 23, 0, 10, 0, 9, 0, 1,
};

static const uint16 kWeightsGainSpan[] = {
	7647, 1011, 380, 215, 180, 65, 33, 12, 4, 0, 0, 0,
	16, 0, 0, 0, 84,
};

static const uint16 kWeightsAmplitude[] = {
	2436, 1411, 692, 389, 316, 310, 368, 457, 651, 1359, 2563, 4732,
	8946, 17150, 29621, 44245, 50156, 45928, 33262, 20474, 9855, 3813, 1378, 514,
	154, 82, 3,
};

static const uint16 kWeightsGap[] = {
	57884, 27424, 14988, 11027, 17889, 14609, 11790, 9479, 15948, 11581, 7815, 6917,
	10486, 6603, 4897, 3983, 5120, 3479, 2949, 2626, 3443, 2984, 3725, 3593,
	3307, 3283, 2954, 2384, 1777, 2042, 1641, 798, 769, 863, 776, 239,
	162, 104, 63, 43, 49, 30, 6, 1, 0, 4, 1,
};

static const uint16 kWeightsAmplitudeDifference[] = {
	8392, 14998, 5103, 1797, 648, 237, 42, 7,
};

static const uint16 kWeightsPhaseDifference[] = {
	8860, 9620, 2138, 897, 618, 834, 1920, 6337,
};

const QdmcWeights kQdmcHuffmanWeights[kQdmcHuffmanTrees] = {
	{kWeightsBandGain, 36},
	{kWeightsGainSpan, 17},
	{kWeightsAmplitude, 27},
	{kWeightsGap, 47},
	{kWeightsAmplitudeDifference, 8},
	{kWeightsPhaseDifference, 8},
};

const int kQdmcBandCounts[kQdmcLayouts] = {19, 14, 11, 9, 4};

const int kQdmcBandEdges[kQdmcLayouts][kQdmcMaxBands + 2] = {
	{0, 1, 2, 4, 6, 8, 12, 16, 24, 32, 48, 56, 64, 80, 96, 120, 144, 176, 208, 240, 256},
	{0, 2, 4, 8, 16, 24, 32, 48, 56, 64, 80, 104, 128, 160, 208, 256},
	{0, 2, 4, 8, 16, 32, 48, 64, 80, 112, 160, 208, 256},
	{0, 4, 8, 16, 32, 48, 64, 96, 144, 208, 256},
	{0, 4, 16, 32, 64, 256}
};

const int kQdmcLayoutOfBitRateClass[7] = {4, 3, 2, 1, 0, 0, 0};

const int kQdmcExtendedBase[65] = {
	0, 1, 2, 3, 4, 6, 8, 10, 12, 16, 20,
	24, 28, 36, 44, 52, 60, 76, 92, 108, 124, 156,
	188, 220, 252, 316, 380, 444, 508, 636, 764, 892, 1020,
	1276, 1532, 1788, 2044, 2556, 3068, 3580, 4092, 5116, 6140, 7164,
	8188, 10236, 12284, 14332, 16380, 20476, 24572, 28668, 32764, 40956, 49148,
	57340, 65532, 81916, 98300, 114684, 131068, 163836, 196604, 229372, 262140,
};

static const float kGains[46] = {
	1.1875f, 1.68359375f, 2.375f, 3.3671875f, 4.75f, 6.734375f,
	9.5f, 13.46875f, 19.0f, 26.9375f, 38.0f, 53.875f,
	76.0f, 107.75f, 152.0f, 215.5f, 304.0f, 431.0f,
	608.0f, 862.0f, 1216.0f, 1724.0f, 2432.0f, 3448.0f,
	4864.0f, 6896.0f, 9728.0f, 13792.0f, 19456.0f, 27584.0f,
	38912.0f, 55168.0f, 77824.0f, 110336.0f, 155648.0f, 220672.0f,
	311296.0f, 441344.0f, 622592.0f, 882688.0f, 1245184.0f, 1765376.0f,
	2490368.0f, 3530752.0f, 4980736.0f, 7061504.0f,
};

float qdmcGain(int index) {
	index &= 0x3f;
	return index < 46 ? kGains[index] : 0.0f;
}

} // End of namespace QuickTimeModern
