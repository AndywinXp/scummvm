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

#ifndef TEST_VIDEO_QUICKTIME_MPEG_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MPEG_SUPPORT_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

// The pieces of MPEG streams that the tests put together: start codes, headers and packets with the
// fields that the scan reads and filler where the pictures and the frames of sound have their data.
namespace QuickTimeMpegTest {

typedef Common::Array<byte> Bytes;

inline void put(Bytes &out, uint32 value, uint count) {
	for (uint i = 0; i < count; i++)
		out.push_back((byte)(value >> (8 * (count - 1 - i))));
}

inline void append(Bytes &out, const Bytes &more) {
	for (uint i = 0; i < more.size(); i++)
		out.push_back(more[i]);
}

inline void fill(Bytes &out, uint count, byte value) {
	for (uint i = 0; i < count; i++)
		out.push_back(value);
}

inline Bytes fromHex(const char *text) {
	Bytes bytes;
	for (const char *p = text; p[0] && p[1]; p += 2) {
		uint value = 0;
		for (int i = 0; i < 2; i++) {
			const char c = p[i];
			value = value * 16 + (uint)(c >= 'a' ? c - 'a' + 10 : (c >= 'A' ? c - 'A' + 10 : c - '0'));
		}

		bytes.push_back((byte)value);
	}

	return bytes;
}

/** A sequence header of 12 bytes. */
inline Bytes sequenceHeader(uint width, uint height, uint aspect, uint rate, uint bitRate = 0x3FFFF) {
	Bytes out;
	put(out, 0x1B3, 4);
	out.push_back((byte)(width >> 4));
	out.push_back((byte)(((width & 15) << 4) | (height >> 8)));
	out.push_back((byte)height);
	out.push_back((byte)((aspect << 4) | rate));
	out.push_back((byte)(bitRate >> 10));
	out.push_back((byte)(bitRate >> 2));
	out.push_back((byte)(((bitRate & 3) << 6) | 0x20 | 0));
	out.push_back(0x08);
	return out;
}

inline Bytes groupHeader() {
	Bytes out;
	put(out, 0x1B8, 4);
	put(out, 0x00080040, 4);
	return out;
}

/** A picture: its header, and a slice of filler. */
inline Bytes picture(uint temporalReference, uint type, uint filler = 8) {
	Bytes out;
	put(out, 0x100, 4);
	out.push_back((byte)(temporalReference >> 2));
	out.push_back((byte)(((temporalReference & 3) << 6) | (type << 3)));
	out.push_back(0xFF);
	out.push_back(0xF8);
	put(out, 0x101, 4);
	fill(out, filler, 0xAA);
	return out;
}

inline Bytes sequenceEnd() {
	Bytes out;
	put(out, 0x1B7, 4);
	return out;
}

/**
 * A frame of audio of layer II without a checksum, filled with silence.
 *
 * @param bitRateIndex  The index of the bit rate in the table of layer II.
 * @param rateIndex     0 for 44100, 1 for 48000, 2 for 32000.
 * @param mono          Whether the frame has one channel.
 * @param padding       Whether the frame has the padding byte.
 * @param bytes         The size of the frame that these fields give.
 */
inline Bytes audioFrame(uint bitRateIndex, uint rateIndex, bool mono, bool padding, uint bytes) {
	Bytes out;
	out.push_back(0xFF);
	out.push_back(0xFD);
	out.push_back((byte)((bitRateIndex << 4) | (rateIndex << 2) | (padding ? 2 : 0)));
	out.push_back(mono ? 0xC0 : 0x00);
	fill(out, bytes - 4, 0);
	return out;
}

inline Bytes timestamp(int64 value, byte flags) {
	Bytes out;
	out.push_back((byte)(flags | ((value >> 29) & 0x0E) | 1));
	out.push_back((byte)(value >> 22));
	out.push_back((byte)(((value >> 14) & 0xFE) | 1));
	out.push_back((byte)(value >> 7));
	out.push_back((byte)(((value << 1) & 0xFE) | 1));
	return out;
}

/** A system stream of MPEG-1 made of packs and packets. */
class SystemBuilder {
public:
	/** A pack header: the time of the clock and the rate. */
	void pack() {
		put(_bytes, 0x1BA, 4);
		put(_bytes, 0x21000100, 4);
		put(_bytes, 0x01800001, 4);
	}

	/**
	 * A packet.
	 *
	 * @param streamId  The last byte of its start code: 0xE0 for video, 0xC0 for audio.
	 * @param payload   Its data.
	 * @param pts       The time of the first picture or frame that starts in it, on the clock of 90
	 *                  kHz; -1 for none.
	 */
	void packet(byte streamId, const Bytes &payload, int64 pts = -1) {
		Bytes header;
		if (pts >= 0)
			append(header, timestamp(pts, 0x20));
		else
			header.push_back(0x0F);

		put(_bytes, 0x100 | streamId, 4);
		put(_bytes, header.size() + payload.size(), 2);
		append(_bytes, header);
		append(_bytes, payload);
	}

	void end() { put(_bytes, 0x1B9, 4); }

	const Bytes &bytes() const { return _bytes; }

private:
	Bytes _bytes;
};

} // End of namespace QuickTimeMpegTest

#endif
