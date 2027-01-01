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

#ifndef TEST_VIDEO_QUICKTIME_AVI_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_AVI_SUPPORT_H

// Builds small AVI files in memory for the tests of the AVI reader and of the importers of the two
// engines.

#include "common/array.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/str.h"

namespace QuickTimeAviTest {

typedef Common::Array<byte> Bytes;

class Out {
public:
	Out &u8(uint32 value) {
		_data.push_back((byte)value);
		return *this;
	}

	Out &u16(uint32 value) {
		u8(value);
		return u8(value >> 8);
	}

	Out &u32(uint32 value) {
		u16(value);
		return u16(value >> 16);
	}

	Out &tag(const char *four) {
		for (int i = 0; i < 4; i++)
			u8((byte)four[i]);
		return *this;
	}

	Out &bytes(const Bytes &other) {
		for (uint i = 0; i < other.size(); i++)
			_data.push_back(other[i]);
		return *this;
	}

	Out &zeros(uint32 count) {
		for (uint32 i = 0; i < count; i++)
			u8(0);
		return *this;
	}

	const Bytes &data() const { return _data; }
	uint32 size() const { return _data.size(); }

private:
	Bytes _data;
};

// A chunk: its tag, its size and its data, with the pad byte of an odd size.
inline Bytes chunk(const char *tag, const Bytes &content) {
	Out out;
	out.tag(tag).u32(content.size()).bytes(content);
	if (content.size() & 1)
		out.u8(0);

	return out.data();
}

// A list: LIST, its size, the form type and the chunks.
inline Bytes list(const char *form, const Bytes &content) {
	Out out;
	out.tag("LIST").u32(content.size() + 4).tag(form).bytes(content);
	return out.data();
}

inline Bytes join(const Bytes &a, const Bytes &b) {
	Bytes out = a;
	for (uint i = 0; i < b.size(); i++)
		out.push_back(b[i]);

	return out;
}

inline Bytes filled(uint32 size, byte value) {
	Bytes out;
	out.resize(size);
	for (uint32 i = 0; i < size; i++)
		out[i] = value;

	return out;
}

// One stream of the file as the headers tell it.
struct StreamSpec {
	bool video;
	const char *handler;      // the four characters of the handler of the header
	uint32 scale, rate, length;
	// video: the bitmap header
	int32 width, height;
	uint16 bits;
	const char *compression;  // four characters, or 0 for the number in compressionNumber
	uint32 compressionNumber;
	uint32 colorsUsed;
	Bytes palette;            // after the bitmap header
	// audio: the wave format
	uint16 formatTag, channels;
	uint32 samplesPerSecond, averageBytesPerSecond;
	uint16 blockAlign, bitsPerSample;
	Bytes extra;              // after the wave format

	StreamSpec() : video(true), handler("cvid"), scale(1), rate(15), length(0), width(160), height(120), bits(24), compression("cvid"),
		compressionNumber(0), colorsUsed(0), formatTag(1), channels(1), samplesPerSecond(22050), averageBytesPerSecond(44100), blockAlign(2),
		bitsPerSample(16) {}

	static StreamSpec videoStream(const char *codec, int32 w, int32 h, uint16 depth) {
		StreamSpec s;
		s.handler = codec;
		s.compression = codec;
		s.width = w;
		s.height = h;
		s.bits = depth;
		return s;
	}

	static StreamSpec pcmStream(uint32 rate, uint16 channels, uint16 bits) {
		StreamSpec s;
		s.video = false;
		s.handler = "\1\0\0\0";
		s.scale = 1;
		s.rate = rate;
		s.channels = channels;
		s.samplesPerSecond = rate;
		s.bitsPerSample = bits;
		s.blockAlign = channels * (bits / 8);
		s.averageBytesPerSecond = rate * s.blockAlign;
		return s;
	}
};

// One chunk of data of the movie list.
struct DataChunk {
	uint32 stream;            // the number of the stream in the characters of the tag
	const char *kind;         // 'dc', 'wb', 'pc'...
	Bytes data;
	bool key;
	bool inIndex;

	DataChunk() : stream(0), kind("dc"), key(true), inIndex(true) {}
};

// What the writer is told about the layout of the file.
struct Layout {
	uint32 microSecondsPerFrame;
	uint32 mainFlags;
	uint32 totalFrames;
	uint32 mainWidth, mainHeight;
	bool withIndex;
	bool absoluteOffsets;
	Bytes infoChunks;         // the chunks of a list INFO, none when empty
	uint32 junkAfterHeaders;

	Layout() : microSecondsPerFrame(66666), mainFlags(0x910), totalFrames(0), mainWidth(160), mainHeight(120), withIndex(true), absoluteOffsets(false),
		junkAfterHeaders(0) {}
};

inline Bytes streamHeaderChunk(const StreamSpec &s) {
	Out out;
	out.tag(s.video ? "vids" : "auds").tag(s.handler).u32(0).u32(0).u32(0).u32(s.scale).u32(s.rate).u32(0).u32(s.length).u32(0).u32(0xFFFFFFFF);
	out.u32(s.video ? 0 : s.blockAlign).u32(0).u32(0);
	return chunk("strh", out.data());
}

inline Bytes streamFormatChunk(const StreamSpec &s) {
	Out out;
	if (s.video) {
		out.u32(40).u32((uint32)s.width).u32((uint32)s.height).u16(1).u16(s.bits);
		if (s.compression)
			out.tag(s.compression);
		else
			out.u32(s.compressionNumber);

		out.u32(0).u32(0).u32(0).u32(s.colorsUsed).u32(0).bytes(s.palette);
	} else {
		out.u16(s.formatTag).u16(s.channels).u32(s.samplesPerSecond).u32(s.averageBytesPerSecond).u16(s.blockAlign).u16(s.bitsPerSample).bytes(s.extra);
	}

	return chunk("strf", out.data());
}

// The file: the headers, the chunks of data in the order given, and the index.
inline Bytes buildFile(const Common::Array<StreamSpec> &streams, const Common::Array<DataChunk> &chunks, const Layout &layout) {
	Out main;
	main.u32(layout.microSecondsPerFrame).u32(0).u32(0).u32(layout.mainFlags).u32(layout.totalFrames).u32(0).u32(streams.size()).u32(0)
		.u32(layout.mainWidth).u32(layout.mainHeight).u32(0).u32(0).u32(0).u32(0);

	Bytes headers = chunk("avih", main.data());
	for (uint i = 0; i < streams.size(); i++)
		headers = join(headers, list("strl", join(streamHeaderChunk(streams[i]), streamFormatChunk(streams[i]))));

	if (layout.junkAfterHeaders)
		headers = join(headers, chunk("JUNK", filled(layout.junkAfterHeaders, 0)));

	Bytes body = list("hdrl", headers);
	if (!layout.infoChunks.empty())
		body = join(body, list("INFO", layout.infoChunks));

	// the movie list: its form type 'movi' is at the position that the offsets of the index count
	// from
	Bytes moviContent;
	Out index;
	for (uint i = 0; i < chunks.size(); i++) {
		const DataChunk &c = chunks[i];
		char tag[5] = {(char)('0' + c.stream / 10), (char)('0' + c.stream % 10), c.kind[0], c.kind[1], 0};
		const uint32 offsetInList = 4 + moviContent.size();
		moviContent = join(moviContent, chunk(tag, c.data));
		if (c.inIndex)
			index.tag(tag).u32(c.key ? 0x10 : 0).u32(offsetInList).u32(c.data.size());
	}

	const uint32 moviListPosition = 12 + body.size();
	const uint32 moviFormPosition = moviListPosition + 8;
	if (layout.absoluteOffsets) {
		Out absolute;
		for (uint i = 0; i < index.size(); i += 16) {
			for (uint k = 0; k < 8; k++)
				absolute.u8(index.data()[i + k]);

			absolute.u32(READ_LE_UINT32(index.data().data() + i + 8) + moviFormPosition);
			absolute.u32(READ_LE_UINT32(index.data().data() + i + 12));
		}

		index = absolute;
	}

	body = join(body, list("movi", moviContent));
	if (layout.withIndex)
		body = join(body, chunk("idx1", index.data()));

	Out file;
	file.tag("RIFF").u32(body.size() + 4).tag("AVI ").bytes(body);
	return file.data();
}

} // End of namespace QuickTimeAviTest

#endif
