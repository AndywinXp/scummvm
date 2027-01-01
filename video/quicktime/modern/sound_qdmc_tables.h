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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_QDMC_TABLES_H
#define VIDEO_QUICKTIME_MODERN_SOUND_QDMC_TABLES_H

#include "common/scummsys.h"

namespace QuickTimeModern {

enum {
	kQdmcMaxBands = 19,         // the most bands of a layout
	kQdmcMaxBlockBins = 256,    // the bins of the widest block
	kQdmcLayouts = 5,
	kQdmcHuffmanTrees = 6
};

/**
 * The weights of the symbols of one Huffman tree: the weight of the symbol 1
 * comes first, the escape symbol 0 weighs 1.
 */
struct QdmcWeights {
	const uint16 *weights;
	uint count;
};

extern const QdmcWeights kQdmcHuffmanWeights[kQdmcHuffmanTrees];

/**
 * The bands of every layout: how many, and the bin edges (a band runs from its
 * edge to the edge after the next).
 */
extern const int kQdmcBandCounts[kQdmcLayouts];
extern const int kQdmcBandEdges[kQdmcLayouts][kQdmcMaxBands + 2];

/**
 * The layout of the bands that a bit rate class (the rate over a limit of the
 * sample rate, up to 6) is coded with.
 */
extern const int kQdmcLayoutOfBitRateClass[7];

/** The first value of the extended numbers of every length class. */
extern const int kQdmcExtendedBase[65];

/**
 * The gain of a band or a tone by its index; the index counts in half octaves of
 * the amplitude, and the ones past the table are silent.
 */
float qdmcGain(int index);

} // End of namespace QuickTimeModern

#endif
