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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_STREAM_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_STREAM_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * What the description of a sound of MPEG audio says about its stream, in the
 * 'wave' extension: the Windows format of the stream, which the decoder needs
 * for the rate and the length of its frames.
 */
struct Mp3WaveFormat {
	uint16 channels;
	uint32 sampleRate;
	uint32 avgBytesPerSecond;
	uint16 blockSize;
	uint16 framesPerBlock;
	uint32 flags;

	Mp3WaveFormat() : channels(0), sampleRate(0), avgBytesPerSecond(0), blockSize(0), framesPerBlock(0), flags(0) {}

	/** The samples of a frame of every channel: 1152, or 576 up to 24000 Hz. */
	uint32 samplesPerFrame() const { return sampleRate > 24000 ? 1152 : 576; }
};

/**
 * The packets of a stream as the decoder works them out from its format: a packet is what the
 * sound handler hands over in one piece when the packets of a track have the same size.
 */
struct Mp3PacketInfo {
	bool variable;               // The format says variable bit rate: the packets are of any size.
	uint16 samplesPerPacket;     // The frames of a packet.
	uint16 bytesPerPacket;       // One block of the stream, which is what the decoder is fed at a time.
	uint16 bytesPerFrame;        // The bytes of a packet.
};

/**
 * Work out the packets of a stream from its format, the way the decoder does when it is asked for them.
 *
 * @return false when the format has no sample rate (the stream is not played)
 */
bool mp3PacketInfo(const Mp3WaveFormat &wave, Mp3PacketInfo &info);

/**
 * Read the format of the stream from the 'wave' extension of a description,
 * which holds a 'frma' atom with the format of the sound, an atom of that
 * format with the Windows format of the stream and the 'enda' atom that says
 * the data is big endian, which the decoder does not take.
 *
 * @param format  The format of the sound description, '.mp3' or the Windows format 0x55.
 * @return false when the extension is not one that the decoder takes: the sound is not played then
 */
bool mp3WaveFormatFromExtension(const byte *data, uint32 size, uint32 format, Mp3WaveFormat &wave);

} // End of namespace QuickTimeModern

#endif
