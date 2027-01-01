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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_H

#include "common/array.h"

#include "video/quicktime/modern/sound_mp3_frame.h"
#include "video/quicktime/modern/sound_mp3_layer.h"

namespace QuickTimeModern {

/**
 * The decoder of MPEG audio Layer III: the bytes of a stream go in, and the
 * frames come out as 16 bit samples, at the rate and with the channels of the
 * stream.
 *
 * It finds the frames in the bytes itself. Every call of decode() takes the
 * next frame that is all there; the status says what is missing when none is.
 * A frame whose main data is not there (the start of a stream cut in the middle,
 * a frame that was lost) is replaced by a made up one, a frame whose side
 * information fails its check is still decoded and says so.
 */
class Mp3Decoder {
public:
	enum {
		kInputSize = 0x2000
	};

	Mp3Decoder();

	/** Start over, as for a new stream. */
	void reset();

	/**
	 * Add bytes of the stream to what waits to be decoded.
	 *
	 * @return how many were taken, which is as many as there is room for
	 */
	int addInput(const byte *bytes, int count) { return _sync.writeBytes(bytes, count); }

	/** The bytes that addInput() can still take. */
	int freeBytes() const { return _sync.freeBytes(); }

	/** The bytes that wait to be decoded. */
	int bufferedBytes() const { return _sync.bitsAvailable() / 8; }

	/** The length of the frame decoded last, in bits. */
	int frameBits() const { return _frameBits; }

	/**
	 * Decode the next frame.
	 *
	 * @param out       Receives the samples of the frame, 576 or 1152 of every channel, the
	 *                  channels one after the other for every frame of time.
	 * @param capacity  The bytes that out can take: a frame needs two for every sample.
	 * @param produced  Receives the bytes that were written, 0 when no frame was decoded.
	 * @return a status word: kMp3FrameFound for a frame, the severity in its top bits for the others
	 */
	uint32 decode(int16 *out, int capacity, int &produced);

	/**
	 * Add the bytes of a stretch of the stream and decode every frame that is all there. The
	 * start of a frame that is not is kept for the next call.
	 *
	 * @param out  Receives the samples after what it holds.
	 */
	void decodeBytes(const byte *bytes, uint32 size, Common::Array<int16> &out);

	/**
	 * The format of the packets of a stream of fixed packets, for decodePacket().
	 */
	struct PacketFormat {
		uint32 blockBytes;        // What the decoder is fed at a time.
		uint32 framesPerBlock;    // The frames that a block of the filler stands for.
		uint32 samplesPerPacket;
		uint32 sampleRate;        // Of the sound, in Hz.
		uint16 channels;
	};

	/**
	 * Feed the bytes of one packet of a stream of fixed packets and decode the frames that they
	 * complete. A block that starts with the marker 'ACM\0crc\0' stands for empty frames of the
	 * stream, and the decoder gets that many of them.
	 *
	 * @param out  Receives the samples after what it holds.
	 */
	void decodePacket(const byte *bytes, uint32 size, const PacketFormat &format, Common::Array<int16> &out);

private:
	uint32 feedBlocks(const byte *bytes, uint32 size, uint32 consumed, const PacketFormat &format);

	Mp3FrameSync _sync;
	Mp3LayerDecoder _layer;
	byte _input[kInputSize];
	int _frameBits;
};

} // End of namespace QuickTimeModern

#endif
