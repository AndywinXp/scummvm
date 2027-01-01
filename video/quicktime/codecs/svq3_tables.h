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

#ifndef VIDEO_QUICKTIME_CODECS_SVQ3_TABLES_H
#define VIDEO_QUICKTIME_CODECS_SVQ3_TABLES_H

#include "common/scummsys.h"

namespace QuickTime {

/**
 * @name Data tables of the Sorenson Video 3 bitstream
 *
 * Every code of the stream is an interleaved Exp-Golomb number (see
 * Svq3BitReader), and these tables say what the numbers mean.
 */
//@{

enum {
	kSvq3QuantizerCount = 32,       // Quantizer indexes are 0 to 31.
	kSvq3CodedBlockPatternCount = 48,
	kSvq3Intra16x16TypeCount = 24,
	kSvq3IntraModePairCount = 25,
	kSvq3IntraNeighbourStates = 6,  // 0 unavailable, 1 plus a predicted mode 0 to 4.
	kSvq3IntraModeRanks = 5
};

/**
 * A coefficient: the value the code stands for and the zeros before it in the
 * scan.
 */
struct Svq3LevelRun {
	int8 level;
	uint8 run;
};

/** The two modes of consecutive 4x4 blocks that one code stands for. */
struct Svq3ModePair {
	uint8 first;
	uint8 second;
};

/**
 * An intra 16x16 macroblock type: the prediction, the coded chroma and whether
 * luma AC is coded.
 */
struct Svq3Intra16x16Type {
	uint8 lumaMode;   // 0 DC, 1 vertical, 2 horizontal, 3 plane.
	uint8 chromaCbp;  // 0 no chroma residual, 1 DC only, 2 DC and AC.
	uint8 lumaCoded;
};

/**
 * Marks a prediction mode that no valid stream asks for in the table of intra
 * 4x4 modes.
 */
const uint8 kSvq3NoIntraMode = 9;

/** Chroma quantizer index of a luma quantizer index. */
extern const uint8 kSvq3ChromaQuantizer[kSvq3QuantizerCount];

/** Multiplier of the levels at a quantizer index. */
extern const int32 kSvq3DequantScale[kSvq3QuantizerCount];

/** Coded block pattern of an intra macroblock, from its code number. */
extern const uint8 kSvq3IntraCodedBlockPattern[kSvq3CodedBlockPatternCount];

/** Coded block pattern of an inter macroblock, from its code number. */
extern const uint8 kSvq3InterCodedBlockPattern[kSvq3CodedBlockPatternCount];

/** The modes of two intra 4x4 blocks from one code. */
extern const Svq3ModePair kSvq3IntraModePairs[kSvq3IntraModePairCount];

/**
 * The prediction mode of an intra 4x4 block.
 *
 * It is indexed by the state of the block above, the state of the block to the
 * left and the rank the stream gives.
 */
extern const uint8 kSvq3IntraModeTable[kSvq3IntraNeighbourStates][kSvq3IntraNeighbourStates][kSvq3IntraModeRanks];

extern const Svq3Intra16x16Type kSvq3Intra16x16Types[kSvq3Intra16x16TypeCount];

/** @name Coefficient codes
 *
 * A code below the size of its table has an entry, a larger code is an escape
 * that holds the run and the level in its bits. The low bit of a code is its
 * sign: odd codes are positive.
 */
//@{

/** Codes of luma blocks coded from the zigzag scan: 31 entries. */
extern const Svq3LevelRun kSvq3ZigzagCodes[31];

/** Levels at the start of the escapes of kSvq3ZigzagCodes, by run. */
extern const uint8 kSvq3ZigzagEscapeLevel[16];

/** Codes of luma blocks of two scans: 31 entries. */
extern const Svq3LevelRun kSvq3SplitCodes[31];

/** Levels at the start of the escapes of kSvq3SplitCodes, by run. */
extern const uint8 kSvq3SplitEscapeLevel[8];

/** Codes of the chroma DC coefficients: 23 entries. */
extern const Svq3LevelRun kSvq3ChromaDcCodes[23];

/** The base of the level of an escape of the chroma DC coefficients, by run. */
extern const uint8 kSvq3ChromaDcEscapeBase[4];

/** Raster positions of the 16 coefficients of a 4x4 block, in zigzag order. */
extern const uint8 kSvq3ZigzagScan[16];

/** The same for the split scan: its two halves, 8 positions each. */
extern const uint8 kSvq3SplitScan[16];

//@}
//@}

} // End of namespace QuickTime

#endif
