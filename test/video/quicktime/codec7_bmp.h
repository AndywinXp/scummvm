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
#include "common/endian.h"
#include "common/file.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/tokenizer.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_video_support.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/codecs/qt_codecs.h"

// The decompressor of Windows bitmaps ('WRLE'): the pixel sizes that it asks for and the depths that
// it takes in each release, the descriptions that it can go on with, and the pixel maps that it writes
// for small samples that can be worked out by hand. The pictures of movies of bitmaps against the output of the original QuickTime are
// compared by the tests of the corpus (modern_video_frames.h and modern_icm_corpus.h). The last test
// plays movies of bitmaps frame after frame, as the original QuickTime does when a movie runs, and
// compares each picture with the MD5 that the original wrote: QUICKTIME_WRLE_REFS names a folder
// with lists scan_*.tsv (movie, release, depth, frame, MD5 or "refused", width, height), the
// movies in its subfolder "movies" and known.txt (a movie pattern, the releases, the depths, the cause
// and the frame, separated by |: the differences that are understood). Without it that test passes at once.

namespace QuickTimeCodec7BmpTest {

using namespace QuickTime;

struct ScanRow {
	Common::String movie;
	int release;
	uint depth;
	uint frame;
	Common::String md5;
};

// An indexed picture shows the colours of the table of its display
inline Common::String ppmDigest(const Graphics::Surface &surface, const byte *palette) {
	Common::Array<byte> ppm;
	const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
	for (uint i = 0; i < header.size(); i++)
		ppm.push_back((byte)header[i]);

	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			byte red, green, blue;
			if (surface.format.bytesPerPixel == 1 && palette) {
				const byte *entry = palette + surface.getPixel(x, y) * 3;
				red = entry[0];
				green = entry[1];
				blue = entry[2];
			} else {
				surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
			}

			ppm.push_back(red);
			ppm.push_back(green);
			ppm.push_back(blue);
		}
	}

	Common::MemoryReadStream stream(ppm.data(), ppm.size());
	return Common::computeStreamMD5AsString(stream);
}

inline Common::StringArray dataLines(const Common::String &path) {
	Common::StringArray lines;
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return lines;

	Common::String line;
	for (uint i = 0; i <= bytes.size(); i++) {
		if (i == bytes.size() || bytes[i] == '\n') {
			if (!line.empty() && line[0] != '#')
				lines.push_back(line);

			line.clear();
		} else if (bytes[i] != '\r') {
			line += (char)bytes[i];
		}
	}

	return lines;
}

// QUICKTIME_WRLE_DUMP, "movie|release|depth|frame", writes the picture of that case as a PPM to the
// file that QUICKTIME_WRLE_DUMP_FILE names
inline bool dumpWanted(const Common::String &movie, int release, uint depth, uint frame) {
	const Common::String what = QuickTimeAtomsFiles::environmentValue("QUICKTIME_WRLE_DUMP");
	return !what.empty() && what == Common::String::format("%s|%d|%u|%u", movie.c_str(), release, depth, frame);
}

inline Common::StringArray splitOn(const Common::String &text, const char *separator) {
	Common::StringArray values;
	Common::StringTokenizer fields(text, separator);
	while (!fields.empty())
		values.push_back(fields.nextToken());

	return values;
}

inline bool listHas(const Common::String &list, int value) {
	const Common::StringArray items = splitOn(list, ",");
	for (uint i = 0; i < items.size(); i++) {
		if ((int)items[i].asUint64() == value)
			return true;
	}

	return false;
}

/**
 * The line of the list of understood differences that names a case.
 *
 * @return its number, -1 for none
 */
inline int knownLine(const Common::StringArray &known, const ScanRow &row) {
	for (uint i = 0; i < known.size(); i++) {
		const Common::StringArray values = splitOn(known[i], "|");
		if (values.size() < 4 || (!row.movie.matchString(values[0]) && row.movie != values[0]))
			continue;

		// an optional fifth field names the only frame that the line is about
		if (values.size() >= 5 && (uint)values[4].asUint64() != row.frame)
			continue;

		if ((values[1] == "*" || listHas(values[1], row.release)) && (values[2] == "*" || listHas(values[2], (int)row.depth)))
			return (int)i;
	}

	return -1;
}

/**
 * An atom of the description after its fixed part: the size, the type and the
 * data.
 */
inline void addAtom(Common::Array<byte> &bytes, const char *type, const byte *data, uint size) {
	const uint32 total = 8 + size;
	bytes.push_back((byte)(total >> 24));
	bytes.push_back((byte)(total >> 16));
	bytes.push_back((byte)(total >> 8));
	bytes.push_back((byte)total);
	for (uint i = 0; i < 4; i++)
		bytes.push_back((byte)type[i]);

	for (uint i = 0; i < size; i++)
		bytes.push_back(data[i]);
}

inline void addCompression(Common::Array<byte> &bytes, uint32 value) {
	const byte data[4] = {(byte)(value >> 24), (byte)(value >> 16), (byte)(value >> 8), (byte)value};
	addAtom(bytes, "bmp ", data, 4);
}

inline void addRowOrder(Common::Array<byte> &bytes, byte value) {
	addAtom(bytes, "bmp1", &value, 1);
}

/**
 * A description of a bitmap of 8 bits with a table of two colours and the extensions that a test
 * says.
 */
inline SampleDescription describe8(int clutId, byte secondRed, const Common::Array<byte> &extensions) {
	SampleDescription description;
	description.kind = kMediaVideo;
	description.format = MKTAG('W', 'R', 'L', 'E');
	description.video.width = 4;
	description.video.height = 2;
	description.video.depth = 8;
	description.video.clutId = (int16)clutId;
	description.video.hasColorTable = clutId == 0;
	ColorTableEntry first = {0, 0, 0, 0};
	ColorTableEntry second = {1, (uint16)(secondRed * 257), 0, 0};
	description.video.colorTable.entries.push_back(first);
	description.video.colorTable.entries.push_back(second);
	for (uint32 position = 0; position + 8 <= extensions.size();) {
		const uint32 size = READ_BE_UINT32(extensions.data() + position);
		DescExtension atom;
		atom.type = READ_BE_UINT32(extensions.data() + position + 4);
		for (uint32 i = 8; i < size; i++)
			atom.data.push_back(extensions[position + i]);

		description.extensions.push_back(atom);
		position += size;
	}

	return description;
}

/**
 * A decoder of a release for a picture of a size and a depth, and what it has
 * been told.
 */
class BmpTestDecoder {
public:
	BmpTestDecoder(Version version, uint16 width, uint16 height, uint16 depth, const Common::Array<byte> &extensions, const byte *palette = nullptr,
			uint colors = 0) : _codec(nullptr) {
		const CodecProfile *profile = findBuiltinProfile(MKTAG('W', 'R', 'L', 'E'));
		if (profile)
			_codec.reset(static_cast<QtCodec *>(createBmpCodec(*profile, width, height, depth, version)));

		if (_codec) {
			if (!extensions.empty())
				_codec->setDescriptionExtensions(extensions.data(), extensions.size());

			_palette.resize(colors * 3);
			if (colors)
				memcpy(_palette.data(), palette, colors * 3);
		}
	}

	bool exists() const { return _codec != nullptr; }

	const Graphics::Surface *decode(const byte *sample, uint size) {
		_codec->setDescriptionPalette(_palette.empty() ? nullptr : _palette.data(), _palette.size() / 3);
		Common::MemoryReadStream stream(sample, size);
		return _codec->decodeFrame(stream);
	}

	/** The pixel values of a row. */
	static Common::Array<uint32> row(const Graphics::Surface &surface, int y) {
		Common::Array<uint32> values;
		for (int x = 0; x < surface.w; x++)
			values.push_back(surface.getPixel(x, y));

		return values;
	}

private:
	Common::ScopedPtr<QtCodec> _codec;
	Common::Array<byte> _palette;
};

} // End of namespace QuickTimeCodec7BmpTest

class QuickTimeCodec7BmpTestSuite : public CxxTest::TestSuite {
	QuickTimeModernVideoTest::VideoWorld *_world;

public:
	QuickTimeCodec7BmpTestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pixel_sizes_that_a_release_asks_for() {
		using namespace QuickTime;
		// the grey colour tables 33, 36 and 40 name the grey pixel sizes, and a bitmap of 24 bits is
		// drawn at 32
		TS_ASSERT_EQUALS(bmpWantedPixelSize(1, -1, kVersion3_0), 1);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(1, 33, kVersion3_0), 33);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(4, 36, kVersion3_0), 36);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(4, 33, kVersion3_0), 4);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(8, 40, kVersion4_12), 40);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(8, 0, kVersion4_12), 8);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(24, -1, kVersion3_0), 32);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(24, 0, kVersion5_02), 32);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(32, -1, kVersion5_02), 32);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(16, -1, kVersion5_02), 16);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(36, -1, kVersion4_12), 36);
		TS_ASSERT_EQUALS(bmpWantedPixelSize(40, -1, kVersion5_02), 40);
	}

	void test_each_release_takes_the_depths_that_it_knows() {
		using namespace QuickTime;
		static const uint16 kAll[] = {1, 2, 4, 8, 16, 24, 32, 33, 34, 36, 40};
		static const bool kThree[ARRAYSIZE(kAll)] = {true, false, true, true, false, true, false, false, false, false, false};
		static const bool kFour[ARRAYSIZE(kAll)] = {true, false, true, true, false, true, false, false, false, true, true};
		static const bool kFive[ARRAYSIZE(kAll)] = {true, false, true, true, true, true, true, false, false, true, true};
		for (uint i = 0; i < ARRAYSIZE(kAll); i++) {
			TS_ASSERT_EQUALS(bmpAcceptsDepth(kAll[i], kVersion3_0), kThree[i]);
			TS_ASSERT_EQUALS(bmpAcceptsDepth(kAll[i], kVersion4_12), kFour[i]);
			TS_ASSERT_EQUALS(bmpAcceptsDepth(kAll[i], kVersion5_02), kFive[i]);
		}
	}

	void test_a_depth_that_a_release_does_not_take_has_no_decoder() {
		using namespace QuickTimeCodec7BmpTest;
		const Common::Array<byte> none;
		TS_ASSERT(!BmpTestDecoder(kVersion3_0, 4, 2, 16, none).exists());
		TS_ASSERT(!BmpTestDecoder(kVersion4_12, 4, 2, 32, none).exists());
		TS_ASSERT(BmpTestDecoder(kVersion5_02, 4, 2, 32, none).exists());
	}

	void test_the_rows_of_8_bits_come_from_the_bottom_up() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> extensions;
		addCompression(extensions, 0);
		static const byte kSample[] = {1, 2, 3, 0, 4, 5, 6, 0};
		BmpTestDecoder decoder(kVersion3_0, 3, 2, 8, extensions);
		const Graphics::Surface *picture = decoder.decode(kSample, sizeof(kSample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT_EQUALS(BmpTestDecoder::row(*picture, 0)[0], 4u);
		TS_ASSERT_EQUALS(BmpTestDecoder::row(*picture, 0)[2], 6u);
		TS_ASSERT_EQUALS(BmpTestDecoder::row(*picture, 1)[0], 1u);
		TS_ASSERT_EQUALS(BmpTestDecoder::row(*picture, 1)[2], 3u);
	}

	void test_the_row_order_atom_is_read_from_4_1_2_on() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> extensions;
		addCompression(extensions, 0);
		addRowOrder(extensions, 0);
		static const byte kSample[] = {1, 2, 3, 0, 4, 5, 6, 0};

		BmpTestDecoder old(kVersion3_0, 3, 2, 8, extensions);
		const Graphics::Surface *bottomUp = old.decode(kSample, sizeof(kSample));
		TS_ASSERT(bottomUp != nullptr);
		if (bottomUp)
			TS_ASSERT_EQUALS(bottomUp->getPixel(0, 0), 4u);

		BmpTestDecoder later(kVersion4_12, 3, 2, 8, extensions);
		const Graphics::Surface *topDown = later.decode(kSample, sizeof(kSample));
		TS_ASSERT(topDown != nullptr);
		if (topDown) {
			TS_ASSERT_EQUALS(topDown->getPixel(0, 0), 1u);
			TS_ASSERT_EQUALS(topDown->getPixel(0, 1), 4u);
		}
	}

	void test_the_pixels_of_1_and_4_bits_are_unpacked_to_one_to_a_byte() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> extensions;
		addCompression(extensions, 0);
		static const byte kBits[] = {0xA0, 0, 0, 0};
		BmpTestDecoder mono(kVersion3_0, 3, 1, 1, extensions);
		const Graphics::Surface *bits = mono.decode(kBits, sizeof(kBits));
		TS_ASSERT(bits != nullptr);
		if (bits) {
			TS_ASSERT_EQUALS(bits->getPixel(0, 0), 1u);
			TS_ASSERT_EQUALS(bits->getPixel(1, 0), 0u);
			TS_ASSERT_EQUALS(bits->getPixel(2, 0), 1u);
		}

		static const byte kNibbles[] = {0x12, 0x30, 0, 0};
		BmpTestDecoder nibbleDecoder(kVersion3_0, 3, 1, 4, extensions);
		const Graphics::Surface *nibbles = nibbleDecoder.decode(kNibbles, sizeof(kNibbles));
		TS_ASSERT(nibbles != nullptr);
		if (nibbles) {
			TS_ASSERT_EQUALS(nibbles->getPixel(0, 0), 1u);
			TS_ASSERT_EQUALS(nibbles->getPixel(1, 0), 2u);
			TS_ASSERT_EQUALS(nibbles->getPixel(2, 0), 3u);
		}
	}

	void test_24_bits_become_pixels_of_32_bits_with_no_alpha() {
		using namespace QuickTimeCodec7BmpTest;
		const Common::Array<byte> none;
		// blue, green and red of one pixel, the row padded to four bytes
		static const byte kSample[] = {10, 20, 30, 0};
		BmpTestDecoder decoder(kVersion3_0, 1, 1, 24, none);
		const Graphics::Surface *picture = decoder.decode(kSample, sizeof(kSample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		byte alpha, red, green, blue;
		picture->format.colorToARGB(picture->getPixel(0, 0), alpha, red, green, blue);
		TS_ASSERT_EQUALS(alpha, 0);
		TS_ASSERT_EQUALS(red, 30);
		TS_ASSERT_EQUALS(green, 20);
		TS_ASSERT_EQUALS(blue, 10);
	}

	void test_a_run_length_sample_of_8_bits() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> extensions;
		addCompression(extensions, 1);

		// the bottom row: a run of 2 sevens, a move of 1 to the right, a literal run of 3 bytes with
		// its padding, and the end of the line; the row above: a run of 4 and the end of the bitmap
		static const byte kSample[] = {2, 7, 0, 2, 1, 0, 0, 3, 5, 6, 8, 0, 0, 0, 4, 9, 0, 1};
		BmpTestDecoder decoder(kVersion3_0, 6, 2, 8, extensions);
		const Graphics::Surface *picture = decoder.decode(kSample, sizeof(kSample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		static const uint32 kBottom[6] = {7, 7, 0, 5, 6, 8};
		static const uint32 kTop[6] = {9, 9, 9, 9, 0, 0};
		const Common::Array<uint32> bottom = BmpTestDecoder::row(*picture, 1);
		const Common::Array<uint32> top = BmpTestDecoder::row(*picture, 0);
		for (uint x = 0; x < 6; x++) {
			TS_ASSERT_EQUALS(bottom[x], kBottom[x]);
			TS_ASSERT_EQUALS(top[x], kTop[x]);
		}
	}

	void test_a_run_length_sample_of_8_bits_leaves_what_it_does_not_reach() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> extensions;
		addCompression(extensions, 1);
		static const byte kPalette[] = {0, 0, 0, 255, 255, 255, 255, 255, 255};
		static const byte kSample[] = {2, 4, 0, 1};
		BmpTestDecoder decoder(kVersion3_0, 4, 1, 8, extensions, kPalette, 3);
		const Graphics::Surface *picture = decoder.decode(kSample, sizeof(kSample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		// the pixel map is white to start with, which is the first color nearest to white
		TS_ASSERT_EQUALS(picture->getPixel(0, 0), 4u);
		TS_ASSERT_EQUALS(picture->getPixel(1, 0), 4u);
		TS_ASSERT_EQUALS(picture->getPixel(2, 0), 1u);
		TS_ASSERT_EQUALS(picture->getPixel(3, 0), 1u);

		// a second sample skips pixels and leaves them as they were, white is not put back
		static const byte kSecond[] = {0, 2, 2, 0, 2, 3, 0, 1};
		picture = decoder.decode(kSecond, sizeof(kSecond));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT_EQUALS(picture->getPixel(0, 0), 4u);
		TS_ASSERT_EQUALS(picture->getPixel(1, 0), 4u);
		TS_ASSERT_EQUALS(picture->getPixel(2, 0), 3u);
		TS_ASSERT_EQUALS(picture->getPixel(3, 0), 3u);
	}

	void test_the_pixel_map_starts_as_the_color_nearest_to_white() {
		using namespace QuickTimeCodec7BmpTest;
		const Common::Array<byte> none;
		static const byte kPalette[] = {0, 0, 0, 250, 250, 250, 254, 255, 255};
		static const byte kSample[] = {0, 2, 2, 0, 2, 4, 0, 1};
		BmpTestDecoder decoder(kVersion3_0, 4, 1, 8, none, kPalette, 3);
		const Graphics::Surface *picture = decoder.decode(kSample, sizeof(kSample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		// the two pixels that the move skips are the third entry; the run is drawn over the rest
		TS_ASSERT_EQUALS(picture->getPixel(0, 0), 2u);
		TS_ASSERT_EQUALS(picture->getPixel(1, 0), 2u);
		TS_ASSERT_EQUALS(picture->getPixel(2, 0), 4u);
		TS_ASSERT_EQUALS(picture->getPixel(3, 0), 4u);
	}

	void test_the_pixels_that_a_run_length_sample_of_4_bits_skips_lose_their_high_nibble() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> extensions;
		addCompression(extensions, 2);

		// a run of 4 pixels of the colours 1 and 2, then a sample that moves 4 to the right and
		// ends: the row is unpacked and packed again, and the first pixel of every byte comes
		// back as 0
		static const byte kFirst[] = {4, 0x12, 0, 1};
		static const byte kSecond[] = {0, 2, 4, 0, 0, 1};
		BmpTestDecoder decoder(kVersion3_0, 4, 1, 4, extensions);
		const Graphics::Surface *first = decoder.decode(kFirst, sizeof(kFirst));
		TS_ASSERT(first != nullptr);
		if (first) {
			TS_ASSERT_EQUALS(first->getPixel(0, 0), 1u);
			TS_ASSERT_EQUALS(first->getPixel(1, 0), 2u);
			TS_ASSERT_EQUALS(first->getPixel(2, 0), 1u);
			TS_ASSERT_EQUALS(first->getPixel(3, 0), 2u);
		}

		const Graphics::Surface *second = decoder.decode(kSecond, sizeof(kSecond));
		TS_ASSERT(second != nullptr);
		if (second) {
			TS_ASSERT_EQUALS(second->getPixel(0, 0), 0u);
			TS_ASSERT_EQUALS(second->getPixel(1, 0), 2u);
			TS_ASSERT_EQUALS(second->getPixel(2, 0), 0u);
			TS_ASSERT_EQUALS(second->getPixel(3, 0), 2u);
		}
	}

	void test_16_bit_words_of_5_6_5_become_words_of_5_5_5() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> extensions;
		addCompression(extensions, 3);
		static const byte kMasks[16] = {0, 0, 0xF8, 0, 0, 0, 0x07, 0xE0, 0, 0, 0, 0x1F, 0, 0, 0, 0};
		addAtom(extensions, "bmp2", kMasks, sizeof(kMasks));

		// red and blue at full, green at none: the 5-5-5 word keeps them and the green stays 0
		static const byte kSample[] = {0x1F, 0xF8, 0, 0};
		BmpTestDecoder decoder(kVersion5_02, 1, 1, 16, extensions);
		const Graphics::Surface *picture = decoder.decode(kSample, sizeof(kSample));
		TS_ASSERT(picture != nullptr);
		if (picture)
			TS_ASSERT_EQUALS(picture->getPixel(0, 0), 0x7C1Fu);

		// the other layouts are words with their bytes exchanged, whatever the bits mean
		static const byte kOther[] = {0x34, 0x12, 0, 0};
		Common::Array<byte> plain;
		addCompression(plain, 0);
		BmpTestDecoder swapped(kVersion5_02, 1, 1, 16, plain);
		const Graphics::Surface *words = swapped.decode(kOther, sizeof(kOther));
		TS_ASSERT(words != nullptr);
		if (words)
			TS_ASSERT_EQUALS(words->getPixel(0, 0), 0x1234u);
	}

	void test_32_bits_keep_the_alpha_of_the_first_pixel_of_the_row() {
		using namespace QuickTimeCodec7BmpTest;
		const Common::Array<byte> none;
		static const byte kSample[] = {1, 2, 3, 200, 4, 5, 6, 100};
		BmpTestDecoder decoder(kVersion5_02, 2, 1, 32, none);
		const Graphics::Surface *picture = decoder.decode(kSample, sizeof(kSample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		byte alpha, red, green, blue;
		picture->format.colorToARGB(picture->getPixel(1, 0), alpha, red, green, blue);
		TS_ASSERT_EQUALS(alpha, 200);
		TS_ASSERT_EQUALS(red, 6);
		TS_ASSERT_EQUALS(green, 5);
		TS_ASSERT_EQUALS(blue, 4);
	}

	void test_release_5_02_tells_when_a_description_is_one_that_it_can_go_on_with() {
		using namespace QuickTimeCodec7BmpTest;
		Common::Array<byte> raw, rle, rawTopDown;
		addCompression(raw, 0);
		addCompression(rle, 1);
		addCompression(rawTopDown, 0);
		addRowOrder(rawTopDown, 0);

		const SampleDescription base = describe8(0, 255, raw);
		TS_ASSERT(bmpDescriptionsEquivalent(base, describe8(0, 255, raw), kVersion5_02));
		TS_ASSERT(!bmpDescriptionsEquivalent(base, describe8(0, 255, rle), kVersion5_02));
		TS_ASSERT(!bmpDescriptionsEquivalent(base, describe8(0, 255, rawTopDown), kVersion5_02));
		TS_ASSERT(!bmpDescriptionsEquivalent(base, describe8(0, 200, raw), kVersion5_02));
		TS_ASSERT(!bmpDescriptionsEquivalent(base, describe8(40, 255, raw), kVersion5_02));

		// the earlier releases do not ask the decompressor: they compare the descriptions, which
		// say nothing of the way of coding
		TS_ASSERT(bmpDescriptionsEquivalent(base, describe8(0, 255, rle), kVersion4_12));
		TS_ASSERT(bmpDescriptionsEquivalent(base, describe8(0, 255, rawTopDown), kVersion3_0));
		TS_ASSERT(!bmpDescriptionsEquivalent(base, describe8(0, 200, raw), kVersion3_0));
		TS_ASSERT(!bmpDescriptionsEquivalent(base, describe8(40, 255, raw), kVersion4_12));

		SampleDescription other = describe8(0, 255, raw);
		other.video.spatialQuality = 1;
		TS_ASSERT(!bmpDescriptionsEquivalent(base, other, kVersion4_12));
		TS_ASSERT(bmpDescriptionsEquivalent(base, other, kVersion5_02));
		other = describe8(0, 255, raw);
		other.video.hRes = 0x480000;
		TS_ASSERT(!bmpDescriptionsEquivalent(base, other, kVersion5_02));
	}
};

class QuickTimeCodec7BmpScanTestSuite : public CxxTest::TestSuite {
public:
	void test_the_frames_of_movies_of_bitmaps_are_the_ones_of_the_original() {
		using namespace QuickTimeCodec7BmpTest;
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_WRLE_REFS");
		if (folder.empty())
			return;

		QuickTimeModernVideoTest::VideoWorld world;
		Common::Array<ScanRow> rows;
		Common::FSNode directory(Common::Path(folder, '/'));
		Common::FSList files;
		directory.getChildren(files, Common::FSNode::kListFilesOnly);
		for (uint f = 0; f < files.size(); f++) {
			const Common::String name = files[f].getName();
			if (!name.hasPrefix("scan_") || !name.hasSuffix(".tsv"))
				continue;

			const Common::StringArray lines = dataLines(folder + "/" + name);
			for (uint i = 0; i < lines.size(); i++) {
				const Common::StringArray values = splitOn(lines[i], "\t");
				if (values.size() < 5)
					continue;

				ScanRow row;
				row.movie = values[0];
				const uint release = (uint)values[1].asUint64();
				row.release = release == 300 ? 3 : release == 412 ? 4 : 5;
				row.depth = (uint)values[2].asUint64();
				row.frame = (uint)values[3].asUint64();
				row.md5 = values[4];
				rows.push_back(row);
			}
		}

		TS_ASSERT(!rows.empty());
		const Common::StringArray known = dataLines(folder + "/known.txt");
		Common::Array<uint> understoodBy(known.size());
		for (uint i = 0; i < understoodBy.size(); i++)
			understoodBy[i] = 0;

		uint compared = 0, different = 0, understood = 0;
		Common::String report;
		for (uint i = 0; i < rows.size(); i++) {
			const ScanRow &row = rows[i];
			if (row.frame != 0)
				continue;

			// the two frames of a case are played one after the other in one movie
			const ScanRow &next = rows[i + 1 < rows.size() ? i + 1 : i];
			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(folder + "/movies/" + row.movie, file)) {
				TS_FAIL(("cannot read " + row.movie).c_str());
				continue;
			}

			Common::String digests[2];
			{
				QuickTime::Options options;
				QuickTimeModernVideoTest::ManualClock clock;
				options.timeSource = &clock;
				options.display = QuickTime::DisplayModel::forDepth(row.depth == 16 ? 15 : row.depth);
				QuickTime::Version version = row.release == 3 ? QuickTime::kVersion3_0 : row.release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
				Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
				Common::MemoryReadStream stream(file.data(), file.size());
				QuickTime::Movie *movie = runtime->openMovie(&stream, DisposeAfterUse::NO);
				runtime->getMoviesError();
				for (uint frame = 0; movie && frame < 2; frame++) {
					if (movie->box().left != 0 || movie->box().top != 0)
						movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

					movie->setCurrentTime(frame ? 300 : 0);
					const Graphics::Surface *surface = movie->render();
					digests[frame] = surface ? ppmDigest(*surface, movie->palette()) : Common::String("refused");
					if (surface && dumpWanted(row.movie, row.release, row.depth, frame)) {
						Common::DumpFile out;
						if (out.open(Common::Path(QuickTimeAtomsFiles::environmentValue("QUICKTIME_WRLE_DUMP_FILE"), '/'))) {
							out.writeString(Common::String::format("P6\n%d %d\n255\n", surface->w, surface->h));
							for (int y = 0; y < surface->h; y++) {
								for (int x = 0; x < surface->w; x++) {
									byte r, g, b;
									surface->format.colorToRGB(surface->getPixel(x, y), r, g, b);
									out.writeByte(r);
									out.writeByte(g);
									out.writeByte(b);
								}
							}
						}
					}
				}

				if (movie)
					runtime->closeMovie(movie);
				else
					digests[0] = digests[1] = "refused";
			}

			const Common::String expected[2] = {row.md5, next.movie == row.movie && next.frame == 1 ? next.md5 : Common::String()};
			for (uint frame = 0; frame < 2; frame++) {
				compared++;
				if (digests[frame] == expected[frame])
					continue;

				different++;
				ScanRow here = row;
				here.frame = frame;
				const int line = knownLine(known, here);
				if (line >= 0) {
					understood++;
					understoodBy[line]++;
				} else {
					report += Common::String::format("\n  %s release %d depth %u frame %u: %s, the original gives %s", row.movie.c_str(),
						row.release, row.depth, frame, digests[frame].c_str(), expected[frame].c_str());
				}
			}
		}

		const Common::String summary = Common::String::format("%u frames compared: %u different (%u understood)%s", compared, different,
			understood, report.c_str());
		if (different != understood)
			TS_FAIL(summary.c_str());
		else
			TS_WARN(summary.c_str());
	}
};
