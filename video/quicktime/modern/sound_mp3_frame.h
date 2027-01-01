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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_FRAME_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_FRAME_H

#include "video/quicktime/modern/sound_mp3_bits.h"

namespace QuickTimeModern {

/**
 * The fields of the header of a frame of a Layer III stream that the decoder
 * looks at.
 */
struct Mp3FrameHeader {
	int layer;
	bool crcPresent;
	int bitrateIndex;
	int samplingFrequencyIndex;
	bool padding;
	int channelMode;       // 3 is mono, 1 joint stereo
	int modeExtension;     // Bit 0 intensity stereo, bit 1 middle/side stereo
	int versionClass;      // 0 MPEG-1, 1 MPEG-2, 2 MPEG-2.5
	int channelCount;
	int sampleRate;
	int frameBits;         // The length of the frame, header included

	Mp3FrameHeader() { clear(); }

	void clear();

	/**
	 * Split a header word. A word that is not the header of a Layer III frame
	 * clears every field.
	 *
	 * @return whether the word is the header of a frame
	 */
	bool parse(uint32 headerWord);

	/** The samples of a frame of every channel. */
	int samplesPerFrame() const;

private:
	void computeFrameBits(int versionIdLow, int versionIdHigh);
};

/**
 * The status words that finding and decoding a frame answer. The top two bits
 * tell the severity: 00 and 01 are successes, 10 means that the caller has to
 * wait for bytes or to resynchronise, 11 is an error.
 */
enum Mp3Status : uint32 {
	kMp3FrameFound = 0,
	kMp3Searching = 0x81010001u,
	kMp3LostSync = 0x81010002u,
	kMp3WaitingForFrame = 0x81010003u,
	kMp3EndOfStream = 0x81010004u,
	kMp3FrameBufferTooSmall = 0xC1010003u,
	kMp3NotLayerIII = 0xC1010002u,
	kMp3SideInfoCrcError = 0x41010001u,   // Decoded, but the side information failed its check
	kMp3FrameConcealed = 0x41010002u,
	kMp3SeverityMask = 0xC0000000u,
	kMp3SeverityWarning = 0x40000000u,
	kMp3SeverityError = 0xC0000000u
};

/**
 * The ring of the bytes of the stream, and the search for the frames in it.
 *
 * The search goes one bit at a time for a pattern that parses as the header of
 * a frame and is repeated right behind the frame. The fixed bits of the first
 * header found are remembered, and from then on every header has to repeat them
 * at the end of the previous frame; for the first ten frames the header behind
 * the frame is looked at too.
 */
class Mp3FrameSync : public Mp3BitRing {
public:
	Mp3FrameSync() { _state = kMp3Searching; _headerPattern = 0; _recheckCount = 0; }

	/** Start over: drop the bytes and forget the header of the stream. */
	void resetSync();

	/** The header of the frame found last. */
	const Mp3FrameHeader &header() const { return _header; }

	/**
	 * Look for the frame that comes next.
	 *
	 * @return kMp3FrameFound, or what is missing
	 */
	uint32 findNextFrame();

private:
	Mp3FrameHeader _header;
	uint32 _headerPattern;
	uint32 _recheckCount;
	uint32 _state;

	uint32 searchFirstHeader();
	uint32 checkExpectedHeader();
};

} // End of namespace QuickTimeModern

#endif
