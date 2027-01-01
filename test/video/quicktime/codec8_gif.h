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

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/hashmap.h"
#include "common/memstream.h"

#include "video/quicktime/codecs/qt_codecs.h"

// The decompressor of GIF pictures ('gif '): files and frames of files made by a small encoder that
// the test holds (the codes of the standard algorithm, the clear code when the string table is full),
// and three pictures that a movie of QuickTime 5.0.2 holds as they are. The pictures of movies with GIF
// images against the output of the original are compared by the corpus of the video tests.

class QuickTimeCodec8GifTest : public CxxTest::TestSuite {
	typedef Common::Array<byte> Bytes;

	struct Color {
		byte red, green, blue;
	};

	// The codes of a run of indices, packed as the file holds them, in sub-blocks of 255 bytes
	static Bytes encodeData(const Bytes &indices, uint minimumSize) {
		Bytes bits;
		uint accumulator = 0;
		uint count = 0;
		const uint clear = 1u << minimumSize;
		const uint end = clear + 1;
		uint codeSize = minimumSize + 1;
		uint next = end + 1;

		Common::HashMap<uint32, uint> table;
		bits.clear();

		#define PUT(code) \
			accumulator |= (uint)(code) << count; \
			count += codeSize; \
			while (count >= 8) { \
				bits.push_back((byte)(accumulator & 0xFF)); \
				accumulator >>= 8; \
				count -= 8; \
			}

		PUT(clear);
		uint prefix = indices.empty() ? 0 : indices[0];
		for (uint i = 1; i < indices.size(); i++) {
			const byte pixel = indices[i];
			const uint32 key = ((uint32)prefix << 8) | pixel;
			if (table.contains(key)) {
				prefix = table[key];
				continue;
			}

			PUT(prefix);
			table[key] = next++;
			if (next - 1 == (1u << codeSize) && codeSize < 12)
				codeSize++;

			if (next >= 4096) {
				PUT(clear);
				table.clear();
				codeSize = minimumSize + 1;
				next = end + 1;
			}

			prefix = pixel;
		}

		if (!indices.empty()) {
			PUT(prefix);
		}

		PUT(end);
		#undef PUT
		if (count > 0)
			bits.push_back((byte)(accumulator & 0xFF));

		Bytes out;
		out.push_back((byte)minimumSize);
		for (uint offset = 0; offset < bits.size(); offset += 255) {
			const uint length = MIN<uint>(255, bits.size() - offset);
			out.push_back((byte)length);
			for (uint i = 0; i < length; i++)
				out.push_back(bits[offset + i]);
		}

		out.push_back(0);
		return out;
	}

	static void put16(Bytes &out, uint value) {
		out.push_back((byte)(value & 0xFF));
		out.push_back((byte)(value >> 8));
	}

	struct FrameSpec {
		uint left, top, width, height;
		bool interlaced;
		bool transparent;
		byte transparentIndex;
		int disposal;
		bool header;              // start with the signature and the screen
		bool localTable;
		Common::Array<Color> table;
		Bytes indices;            // in the order of the rows of the picture: the encoder interlaces them

		FrameSpec() : left(0), top(0), width(0), height(0), interlaced(false), transparent(false), transparentIndex(0), disposal(0), header(true),
				localTable(false) {}
	};

	// The rows in the order that the file stores them
	static Bytes storedOrder(const FrameSpec &frame) {
		if (!frame.interlaced)
			return frame.indices;

		Bytes out;
		const uint starts[4] = {0, 4, 2, 1};
		const uint steps[4] = {8, 8, 4, 2};
		for (int group = 0; group < 4; group++) {
			for (uint row = starts[group]; row < frame.height; row += steps[group]) {
				for (uint x = 0; x < frame.width; x++)
					out.push_back(frame.indices[row * frame.width + x]);
			}
		}

		return out;
	}

	static Bytes makeFrame(const FrameSpec &frame, uint globalColors, const Common::Array<Color> &global) {
		Bytes out;
		if (frame.header) {
			const char *signature = "GIF89a";
			for (int i = 0; i < 6; i++)
				out.push_back((byte)signature[i]);

			put16(out, 100);
			put16(out, 100);
			uint size = 1;
			while ((1u << size) < globalColors)
				size++;

			out.push_back((byte)(0x80 | ((size - 1) << 4) | (size - 1)));
			out.push_back(0);
			out.push_back(0);
			for (uint i = 0; i < (1u << size); i++) {
				const Color color = i < global.size() ? global[i] : Color();
				out.push_back(color.red);
				out.push_back(color.green);
				out.push_back(color.blue);
			}
		}

		if (frame.transparent || frame.disposal) {
			out.push_back('!');
			out.push_back(0xF9);
			out.push_back(4);
			out.push_back((byte)((frame.disposal << 2) | (frame.transparent ? 1 : 0)));
			put16(out, 0);
			out.push_back(frame.transparentIndex);
			out.push_back(0);
		}

		out.push_back(',');
		put16(out, frame.left);
		put16(out, frame.top);
		put16(out, frame.width);
		put16(out, frame.height);
		uint localSize = 1;
		while (frame.localTable && (1u << localSize) < frame.table.size())
			localSize++;

		out.push_back((byte)((frame.localTable ? (0x80 | (localSize - 1)) : 0) | (frame.interlaced ? 0x40 : 0)));
		if (frame.localTable) {
			for (uint i = 0; i < (1u << localSize); i++) {
				const Color color = i < frame.table.size() ? frame.table[i] : Color();
				out.push_back(color.red);
				out.push_back(color.green);
				out.push_back(color.blue);
			}
		}

		uint minimum = frame.localTable ? localSize : 1;
		if (!frame.localTable) {
			while ((1u << minimum) < globalColors)
				minimum++;
		}

		if (minimum < 2)
			minimum = 2;

		const Bytes data = encodeData(storedOrder(frame), minimum);
		for (uint i = 0; i < data.size(); i++)
			out.push_back(data[i]);

		if (frame.header)
			out.push_back(0x3B);

		return out;
	}

	static Bytes paletteBytes(const Common::Array<Color> &colors) {
		Bytes out;
		for (uint i = 0; i < colors.size(); i++) {
			out.push_back(colors[i].red);
			out.push_back(colors[i].green);
			out.push_back(colors[i].blue);
		}

		return out;
	}

	static Common::Array<Color> palette(uint count) {
		Common::Array<Color> colors;
		for (uint i = 0; i < count; i++) {
			Color color;
			color.red = (byte)(i * 37 + 11);
			color.green = (byte)(i * 91 + 5);
			color.blue = (byte)(255 - i * 13);
			colors.push_back(color);
		}

		return colors;
	}

	static QuickTime::QtCodec *make(uint16 width, uint16 height, uint16 wanted, const Bytes &table, QuickTime::Version version) {
		const QuickTime::CodecProfile *profile = QuickTime::findBuiltinProfile(MKTAG('g', 'i', 'f', ' '));
		TS_ASSERT(profile != nullptr);
		QuickTime::QtCodec *codec = static_cast<QuickTime::QtCodec *>(QuickTime::createGifCodec(*profile, width, height, 8, version));
		codec->setDescriptionPalette(table.data(), table.size() / 3);
		codec->setWantedPixelSize(wanted);
		return codec;
	}

	static Bytes noise(uint count, uint colors, uint32 seed) {
		Bytes out;
		for (uint i = 0; i < count; i++) {
			seed = seed * 1664525u + 1013904223u;
			out.push_back((byte)((seed >> 16) % colors));
		}

		return out;
	}

	// The four components of a pixel, alpha first
	static uint32 pixelAt(const Graphics::Surface *surface, int x, int y) {
		byte a, r, g, b;
		surface->format.colorToARGB(surface->getPixel(x, y), a, r, g, b);
		return ((uint32)a << 24) | ((uint32)r << 16) | ((uint32)g << 8) | b;
	}

	static uint32 argb(const Graphics::Surface *surface, const Color &color) {
		return 0xFF000000u | ((uint32)color.red << 16) | ((uint32)color.green << 8) | color.blue;
	}

public:
	void test_a_file_is_drawn_with_the_colours_of_the_description() {
		FrameSpec frame;
		frame.width = 13;
		frame.height = 9;
		frame.indices = noise(13 * 9, 8, 1);
		const Common::Array<Color> colors = palette(8);
		const Bytes file = makeFrame(frame, 8, colors);
		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 3; v++) {
			Common::ScopedPtr<QuickTime::QtCodec> codec(make(13, 9, 32, paletteBytes(colors), versions[v]));
			Common::MemoryReadStream stream(file.data(), file.size());
			const Graphics::Surface *picture = codec->decodeFrame(stream);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				continue;

			for (int y = 0; y < 9; y++) {
				for (int x = 0; x < 13; x++)
					TS_ASSERT_EQUALS(pixelAt(picture, x, y), argb(picture, colors[frame.indices[y * 13 + x]]));
			}
		}
	}

	void test_an_interlaced_picture_has_its_rows_in_place() {
		const uint heights[5] = {1, 2, 3, 5, 17};
		for (int h = 0; h < 5; h++) {
			FrameSpec frame;
			frame.width = 7;
			frame.height = heights[h];
			frame.interlaced = true;
			frame.indices = noise(7 * heights[h], 4, 2 + h);
			const Common::Array<Color> colors = palette(4);
			const Bytes file = makeFrame(frame, 4, colors);
			Common::ScopedPtr<QuickTime::QtCodec> codec(make(7, (uint16)heights[h], 32, paletteBytes(colors), QuickTime::kVersion5_02));
			Common::MemoryReadStream stream(file.data(), file.size());
			const Graphics::Surface *picture = codec->decodeFrame(stream);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				continue;

			for (uint y = 0; y < heights[h]; y++) {
				for (uint x = 0; x < 7; x++)
					TS_ASSERT_EQUALS(pixelAt(picture, x, y), argb(picture, colors[frame.indices[y * 7 + x]]));
			}
		}
	}

	void test_a_big_picture_goes_through_the_full_string_table() {
		FrameSpec frame;
		frame.width = 120;
		frame.height = 90;
		frame.indices = noise(120 * 90, 16, 5);
		const Common::Array<Color> colors = palette(16);
		const Bytes file = makeFrame(frame, 16, colors);
		Common::ScopedPtr<QuickTime::QtCodec> codec(make(120, 90, 32, paletteBytes(colors), QuickTime::kVersion4_12));
		Common::MemoryReadStream stream(file.data(), file.size());
		const Graphics::Surface *picture = codec->decodeFrame(stream);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		for (int y = 0; y < 90; y++) {
			for (int x = 0; x < 120; x++)
				TS_ASSERT_EQUALS(pixelAt(picture, x, y), argb(picture, colors[frame.indices[y * 120 + x]]));
		}
	}

	void test_the_pixels_of_a_destination_of_8_bits_are_entries_of_the_table() {
		FrameSpec frame;
		frame.width = 9;
		frame.height = 4;
		frame.indices = noise(36, 8, 7);
		const Common::Array<Color> colors = palette(8);
		const Bytes file = makeFrame(frame, 8, colors);
		Common::ScopedPtr<QuickTime::QtCodec> codec(make(9, 4, 8, paletteBytes(colors), QuickTime::kVersion5_02));
		Common::MemoryReadStream stream(file.data(), file.size());
		const Graphics::Surface *picture = codec->decodeFrame(stream);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 1);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 9; x++)
				TS_ASSERT_EQUALS(picture->getPixel(x, y), (uint32)frame.indices[y * 9 + x]);
		}
	}

	void test_the_table_of_a_frame_replaces_the_one_of_the_description() {
		FrameSpec frame;
		frame.width = 6;
		frame.height = 3;
		frame.localTable = true;
		frame.table = palette(4);
		frame.table[0].red = 200;
		frame.table[0].green = 1;
		frame.table[0].blue = 2;
		frame.indices = noise(18, 4, 9);
		const Common::Array<Color> global = palette(4);
		const Bytes file = makeFrame(frame, 4, global);
		Common::ScopedPtr<QuickTime::QtCodec> codec(make(6, 3, 32, paletteBytes(global), QuickTime::kVersion5_02));
		Common::MemoryReadStream stream(file.data(), file.size());
		const Graphics::Surface *picture = codec->decodeFrame(stream);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		for (int y = 0; y < 3; y++) {
			for (int x = 0; x < 6; x++)
				TS_ASSERT_EQUALS(pixelAt(picture, x, y), argb(picture, frame.table[frame.indices[y * 6 + x]]));
		}
	}

	void test_the_transparent_index_is_not_drawn() {
		FrameSpec frame;
		frame.width = 5;
		frame.height = 2;
		frame.transparent = true;
		frame.transparentIndex = 1;
		frame.indices = noise(10, 3, 11);
		const Common::Array<Color> colors = palette(4);
		const Bytes file = makeFrame(frame, 4, colors);
		Common::ScopedPtr<QuickTime::QtCodec> codec(make(5, 2, 32, paletteBytes(colors), QuickTime::kVersion4_12));
		Common::MemoryReadStream stream(file.data(), file.size());
		const Graphics::Surface *picture = codec->decodeFrame(stream);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 5; x++) {
				const byte index = frame.indices[y * 5 + x];
				if (index == 1) {
					TS_ASSERT_EQUALS(pixelAt(picture, x, y) >> 24, 0u);
				} else {
					TS_ASSERT_EQUALS(pixelAt(picture, x, y), argb(picture, colors[index]));
				}
			}
		}
	}

	void test_a_frame_that_follows_the_first_is_drawn_where_its_descriptor_says() {
		FrameSpec first;
		first.width = 8;
		first.height = 6;
		first.disposal = 1;
		first.transparent = true;
		first.transparentIndex = 0;
		first.indices = noise(48, 4, 13);
		const Common::Array<Color> colors = palette(4);
		FrameSpec next;
		next.header = false;
		next.left = 3;
		next.top = 2;
		next.width = 3;
		next.height = 2;
		next.disposal = 1;
		next.transparent = true;
		next.transparentIndex = 0;
		next.indices = noise(6, 4, 15);
		Common::ScopedPtr<QuickTime::QtCodec> codec(make(8, 6, 32, paletteBytes(colors), QuickTime::kVersion5_02));
		const Bytes one = makeFrame(first, 4, colors);
		Common::MemoryReadStream stream(one.data(), one.size());
		TS_ASSERT(codec->decodeFrame(stream) != nullptr);
		const Bytes two = makeFrame(next, 4, colors);
		Common::MemoryReadStream second(two.data(), two.size());
		const Graphics::Surface *picture = codec->decodeFrame(second);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		for (int y = 0; y < 6; y++) {
			for (int x = 0; x < 8; x++) {
				int index = first.indices[y * 8 + x];
				if (x >= 3 && x < 6 && y >= 2 && y < 4 && next.indices[(y - 2) * 3 + (x - 3)] != 0)
					index = next.indices[(y - 2) * 3 + (x - 3)];

				if (index == 0)
					continue;

				TS_ASSERT_EQUALS(pixelAt(picture, x, y), argb(picture, colors[(uint)index]));
			}
		}
	}

	void test_5_02_puts_back_what_a_frame_of_the_third_disposal_covered() {
		FrameSpec first;
		first.width = 6;
		first.height = 4;
		first.indices = noise(24, 4, 17);
		const Common::Array<Color> colors = palette(4);
		FrameSpec covering;
		covering.header = false;
		covering.left = 1;
		covering.top = 1;
		covering.width = 3;
		covering.height = 2;
		covering.disposal = 3;
		covering.indices.resize(6);
		for (uint i = 0; i < 6; i++)
			covering.indices[i] = 3;

		// the frame after the covering one shows what was under it
		FrameSpec after;
		after.header = false;
		after.left = 5;
		after.top = 3;
		after.width = 1;
		after.height = 1;
		after.indices.push_back(2);

		const QuickTime::Version versions[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 2; v++) {
			Common::ScopedPtr<QuickTime::QtCodec> codec(make(6, 4, 32, paletteBytes(colors), versions[v]));
			const Bytes a = makeFrame(first, 4, colors);
			Common::MemoryReadStream sa(a.data(), a.size());
			TS_ASSERT(codec->decodeFrame(sa) != nullptr);
			const Bytes b = makeFrame(covering, 4, colors);
			Common::MemoryReadStream sb(b.data(), b.size());
			const Graphics::Surface *covered = codec->decodeFrame(sb);
			TS_ASSERT(covered != nullptr);
			TS_ASSERT_EQUALS(pixelAt(covered, 2, 2), argb(covered, colors[3]));
			const Bytes c = makeFrame(after, 4, colors);
			Common::MemoryReadStream sc(c.data(), c.size());
			const Graphics::Surface *restored = codec->decodeFrame(sc);
			TS_ASSERT(restored != nullptr);
			if (!restored)
				continue;

			// 4.1.2 leaves the frame where it was drawn, 5.02 puts the pixels back
			const Color expected = v == 0 ? colors[3] : colors[first.indices[2 * 6 + 2]];
			TS_ASSERT_EQUALS(pixelAt(restored, 2, 2) & 0x00FFFFFFu, argb(restored, expected) & 0x00FFFFFFu);
		}
	}

	void test_a_sample_that_is_not_a_picture_is_refused() {
		const Common::Array<Color> colors = palette(4);
		Common::ScopedPtr<QuickTime::QtCodec> codec(make(4, 4, 32, paletteBytes(colors), QuickTime::kVersion5_02));
		const byte junk[12] = {'N', 'O', 'T', 'A', 'G', 'I', 'F', 1, 2, 3, 4, 5};
		Common::MemoryReadStream stream(junk, sizeof(junk));
		TS_ASSERT(codec->decodeFrame(stream) == nullptr);
	}

	void test_the_pictures_that_a_movie_of_5_0_2_holds() {
		// a 361 by 2 picture of one colour, as the sprite strip of a movie of QuickTime 5.0.2 stores it
		static const byte file[66] = {0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x69, 0x01, 0x02, 0x00, 0x80, 0x00, 0x00, 0x9b, 0x78, 0x2e, 0x00, 0x00, 0x00, 0x21,
			0xf9, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2c, 0x00, 0x00, 0x00, 0x00, 0x69, 0x01, 0x02, 0x00, 0x00, 0x02, 0x19, 0x84, 0x8f, 0xa9, 0xcb, 0xed,
			0x0f, 0xa3, 0x9c, 0xb4, 0xda, 0x8b, 0xb3, 0xde, 0xbc, 0xfb, 0x0f, 0x86, 0xe2, 0x48, 0x96, 0xe6, 0x89, 0xa6, 0x57, 0x01, 0x00, 0x3b};
		Bytes table;
		table.push_back(0x9b);
		table.push_back(0x78);
		table.push_back(0x2e);
		table.push_back(0);
		table.push_back(0);
		table.push_back(0);
		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 3; v++) {
			Common::ScopedPtr<QuickTime::QtCodec> codec(make(361, 2, 32, table, versions[v]));
			Common::MemoryReadStream stream(file, sizeof(file));
			const Graphics::Surface *picture = codec->decodeFrame(stream);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				continue;

			for (int y = 0; y < 2; y++) {
				for (int x = 0; x < 361; x++)
					TS_ASSERT_EQUALS(pixelAt(picture, x, y), 0xFF9B782Eu);
			}
		}
	}
};
