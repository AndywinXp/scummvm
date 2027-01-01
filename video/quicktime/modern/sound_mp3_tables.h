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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_TABLES_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_TABLES_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/** What a frame says about itself, as the decoder of the granules needs it. */
struct Mp3FrameParameters {
	int channelCount;
	int samplingFrequencyIndex;
	int frameBits;
	int channelMode;
	int modeExtension;
	int headerBits;           // 32, or 48 when the frame has a check value
	int bandTableGroup;       // The rows of the band tables: 1 for MPEG-1, 0 for MPEG-2, 2 for MPEG-2.5
	bool crcPresent;
	bool isMpeg1;
};

/**
 * The side information of a granule of a channel, and what the decoding works
 * out about its lines.
 */
struct Mp3GranuleInfo {
	int part23Length;
	int bigValues;
	int globalGain;
	int scalefacCompress;
	int windowSwitching;
	int blockType;
	int mixedBlock;
	int tableSelect[3];
	int subblockGain[3];
	int region0Count;
	int region1Count;
	int preflag;
	int scalefacScale;
	int count1TableSelect;
	int intensityScale;
	int nonzeroLineCount;       // The lines that are coded
	int longBandsOnly;          // The coded lines are all in long bands
	int longBandCount;
	int shortBandCount;
	int shortWindowBandCount[3];
	int subbandCount;           // The subbands of 18 lines that hold coded lines
};

struct Mp3SideInfoChannel {
	int scfsi[4];
	Mp3GranuleInfo granule[2];
};

struct Mp3SideInfo {
	int mainDataBegin;
	int privateBits;
	Mp3SideInfoChannel channel[2];
};

/**
 * The scale factors of a channel; the maximum arrays hold the value that marks
 * an illegal intensity position.
 */
struct Mp3ScaleFactors {
	int longBand[23];
	int shortBand[3][13];
	int longBandMax[23];
	int shortBandMax[13];
};

/**
 * The boundaries of the scale factor bands: 23 for the long blocks, then 14 for
 * the short blocks (in the lines of one window). The row is the sampling
 * frequency index plus 3 times the band table group.
 */
extern const int kMp3BandBoundaries[9][37];

extern const float kMp3AliasReductionCs[8];
extern const float kMp3AliasReductionCa[8];
extern const int kMp3Pretab[22];
extern const float kMp3RequantizeScale[128];
extern const float kMp3Pow43[128];
extern const uint16 kMp3Crc16Table[256];

/**
 * The windows of the long block transform by block type, and the window of the
 * short one.
 */
extern const float kMp3LongWindows[4][36];
extern const float kMp3ShortWindow[12];

/** The 512 coefficients of the window of the synthesis filter. */
extern const float kMp3SynthesisWindow[512];

/** The cosines of the 32 point transform of the synthesis filter. */
extern const float kMp3DctCoefficients[32];

/**
 * A code table of the Huffman coded lines: the nodes are grouped by four (the
 * four values of two bits); a node of length 0 leads to the group of its value,
 * any other node is a leaf whose value is the symbol and whose length is the
 * length of the code in bits.
 */
struct Mp3HuffmanNode {
	byte value;
	byte codeLength;
};

/**
 * Tables 0 to 31 are the ones of the pairs, 32 and 33 the two of the groups of
 * four lines. The nodes are null for a table that codes nothing.
 */
struct Mp3HuffmanTable {
	int linbits;
	const Mp3HuffmanNode *nodes;
};

extern const Mp3HuffmanTable kMp3HuffmanTables[34];

} // End of namespace QuickTimeModern

#endif
