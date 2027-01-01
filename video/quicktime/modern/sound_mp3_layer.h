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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_LAYER_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_LAYER_H

#include "video/quicktime/modern/sound_mp3_bits.h"
#include "video/quicktime/modern/sound_mp3_conceal.h"
#include "video/quicktime/modern/sound_mp3_frame.h"
#include "video/quicktime/modern/sound_mp3_hybrid.h"
#include "video/quicktime/modern/sound_mp3_synth.h"
#include "video/quicktime/modern/sound_mp3_tables.h"

namespace QuickTimeModern {

/**
 * The decoder of the frames of Layer III: the side information, the scale
 * factors and the Huffman coded lines of the two granules of a frame (one for
 * MPEG-2 and MPEG-2.5), then the stereo processing, the hybrid synthesis and
 * the polyphase filter, which give 16 bit samples.
 *
 * The bytes of the main data of a frame can start in an earlier frame: the bit
 * reservoir keeps them. A frame whose bytes are not there is replaced by
 * noise that has the energy of the last ones (see Mp3Concealment).
 */
class Mp3LayerDecoder {
public:
	Mp3LayerDecoder();

	/**
	 * Forget what the frames before left in the reservoir and in the filters.
	 */
	void reset();

	/**
	 * Decode the frame that the synchroniser found, which reads its bytes.
	 *
	 * @param out        Receives the samples, the channels one after the other
	 *                   for every time slot.
	 * @param capacity   The bytes that the output can take.
	 * @param produced   Receives the bytes of the frame that were written.
	 * @return a status word: a success, or the severity of what failed
	 */
	uint32 decodeFrame(Mp3FrameSync &sync, int16 *out, int capacity, int &produced);

private:
	enum {
		kLinesPerGranule = 576
	};

	Mp3FrameParameters _params;
	Mp3Hybrid _hybrid;
	Mp3Synthesis _synthesis;
	Mp3Concealment _concealment;
	Mp3BitRing _reservoir;
	Mp3SideInfo _sideInfo;
	Mp3ScaleFactors _scaleFactors[2];
	int _quantized[2][kLinesPerGranule];
	float _spectrum[2][kLinesPerGranule];
	float _synthesisInput[2][kLinesPerGranule];
	int _huffmanTable;
	int _linbits;
	byte _reservoirData[2048];

	void loadFrameParameters(const Mp3FrameHeader &header);
	int sideInformationBytes() const;
	bool readSideInformation(Mp3BitRing &frame);
	bool fillBitReservoir(Mp3BitRing &frame);
	uint computeCrc16(Mp3BitRing &bits, int bitCount, uint crc);

	void decodeGranules(int16 *out, bool sideInfoValid);
	void concealGranules(int16 *out);
	void prepareSynthesisInput(int channelCount);

	void readScaleFactors(Mp3GranuleInfo &granule, Mp3ScaleFactors &factors, int granuleIndex, int channelIndex);
	void decodeHuffmanSpectrum(int *spectrum, Mp3GranuleInfo &granule);
	int decodeBigValues(int *spectrum, const int *tableSelect, const int *regionEnds);
	int decodeCount1(int *spectrum, int count1Table, int firstLine, int part23Length);
	void decodePairWithLinbits(int *pair);
	int decodeSymbol();
	void decodeQuad(int *quad);
	void requantizeSpectrum(const int *quantized, float *spectrum, const Mp3GranuleInfo &granule, const Mp3ScaleFactors &factors);
	static void requantizeBand(const int *quantized, float *spectrum, int firstLine, int endLine, uint exponent);

	void applyStereoProcessing(float *left, float *right, Mp3GranuleInfo &leftGranule, Mp3GranuleInfo &rightGranule,
		const Mp3ScaleFactors &rightFactors);
	void stereoShortBlocks(float *left, float *right, const Mp3GranuleInfo &leftGranule, const Mp3GranuleInfo &rightGranule,
		const Mp3ScaleFactors &rightFactors);
	void stereoLongBlocks(float *left, float *right, const Mp3GranuleInfo &leftGranule, const Mp3GranuleInfo &rightGranule,
		const Mp3ScaleFactors &rightFactors);
	void stereoMixedBlocks(float *left, float *right, const Mp3GranuleInfo &leftGranule, const Mp3GranuleInfo &rightGranule,
		const Mp3ScaleFactors &rightFactors);
	void midSideBand(float *left, float *right, int firstLine, int endLine);
	void intensityBand(float *left, float *right, int firstLine, int endLine, int position, int scale);

	void reorderShortBlockSpectrum(float *spectrum, const Mp3GranuleInfo &granule);
	void applyAliasReduction(float *spectrum, Mp3GranuleInfo &granule);

	const int *bandBoundaries() const;
};

} // End of namespace QuickTimeModern

#endif
