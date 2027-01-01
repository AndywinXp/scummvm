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
#include "common/memstream.h"
#include "common/ptr.h"

#include "test/video/quicktime/codec5_mjpeg_vectors.h"
#include "test/video/quicktime/modern_icm_support.h"
#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/common/matrix.h"

// The decoders of Motion-JPEG A and B of the modern releases, one sample at a time: how the two
// fields of a sample make a picture, what each of them does when its header is wrong or leaves
// things out, and what the releases do differently. The samples are made here from the parts of
// codec5_mjpeg_vectors.h as the movies of the original engine that were made from the same parts
// have them, and the pictures are the ones that the original engine drew for those movies.

namespace QuickTimeCodec5MjpegTest {

using namespace QuickTime;
using namespace QuickTimeCodec5MjpegVectors;

const OSType kMjpa = MKTAG('m', 'j', 'p', 'a');
const OSType kMjpb = MKTAG('m', 'j', 'p', 'b');
const OSType kDmb1 = MKTAG('d', 'm', 'b', '1');
const OSType kAvr = MKTAG('a', 'v', 'r', ' ');

/** The bytes of a field of one of the two pictures and how it is told. */
struct FieldParts {
	const byte *frame;     // The frame header segment.
	const byte *data;      // The entropy coded data, with its stuffed bytes.
	uint32 dataSize;
};

/** What a test changes in the field that it makes. */
struct FieldOptions {
	bool tables;           // The field has its quantisation and Huffman tables.
	bool huffman;          // ... the Huffman ones, when it has tables.
	bool header;           // Motion-JPEG A: the APP1 segment with the header is there.
	int32 dataShift;       // Added to the offset of the data that the header says.
	bool zeroData;         // The offset of the data is 0.
	uint32 nextOffset;     // The offset of the next field, which the builder does not know.
	bool badTag;           // Motion-JPEG B: the tag of the header is wrong.

	FieldOptions() : tables(true), huffman(true), header(true), dataShift(0), zeroData(false), nextOffset(0), badTag(false) {}
};

inline void append(Common::Array<byte> &out, const byte *bytes, uint32 size) {
	for (uint32 i = 0; i < size; i++)
		out.push_back(bytes[i]);
}

inline void appendValue(Common::Array<byte> &out, uint32 value) {
	out.push_back((byte)(value >> 24));
	out.push_back((byte)(value >> 16));
	out.push_back((byte)(value >> 8));
	out.push_back((byte)value);
}

inline void setValue(Common::Array<byte> &out, uint32 at, uint32 value) {
	out[at] = (byte)(value >> 24);
	out[at + 1] = (byte)(value >> 16);
	out[at + 2] = (byte)(value >> 8);
	out[at + 3] = (byte)value;
}

inline void padField(Common::Array<byte> &out, uint32 start, byte fill) {
	while ((out.size() - start) % 16 != 0)
		out.push_back(fill);
}

/**
 * A field of Motion-JPEG A as the compressor of the original writes it: a JPEG image whose APP1
 * segment holds the 40 bytes of the header, the offsets of which count from the start of the image.
 */
inline void appendFieldA(Common::Array<byte> &out, const FieldParts &parts, const FieldOptions &options) {
	static const byte kStart[2] = {0xFF, 0xD8};
	static const byte kApp0[18] = {0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F', 0x00, 0x01, 0x01, 0x01, 0x00, 0x48, 0x00, 0x48, 0x00, 0x00};
	static const byte kComment[14] = {0xFF, 0xFE, 0x00, 0x0C, 'A', 'p', 'p', 'l', 'e', 'M', 'a', 'r', 'k', '\n'};
	const uint32 base = out.size();
	append(out, kStart, sizeof(kStart));
	append(out, kApp0, sizeof(kApp0));
	append(out, kComment, sizeof(kComment));
	uint32 headerAt = 0;
	if (options.header) {
		out.push_back(0xFF);
		out.push_back(0xE1);
		out.push_back(0x00);
		out.push_back(0x2A);
		headerAt = out.size();
		for (int i = 0; i < 40; i++)
			out.push_back(0);
	}

	uint32 quantAt = 0, huffmanAt = 0;
	if (options.tables) {
		quantAt = out.size() - base;
		out.push_back(0xFF);
		out.push_back(0xDB);
		append(out, kQuantSegment, sizeof(kQuantSegment));
		if (options.huffman) {
			huffmanAt = out.size() - base;
			out.push_back(0xFF);
			out.push_back(0xC4);
			append(out, kHuffmanSegment, sizeof(kHuffmanSegment));
		}
	}

	const uint32 frameAt = out.size() - base;
	out.push_back(0xFF);
	out.push_back(0xC0);
	append(out, parts.frame, 17);
	const uint32 scanAt = out.size() - base;
	out.push_back(0xFF);
	out.push_back(0xDA);
	append(out, kScan, sizeof(kScan));
	const uint32 dataAt = out.size() - base;
	append(out, parts.data, parts.dataSize);
	out.push_back(0xFF);
	out.push_back(0xD9);
	const uint32 size = out.size() - base;
	padField(out, base, 0xFF);
	if (options.header) {
		setValue(out, headerAt + 4, 0x6D6A7067);
		setValue(out, headerAt + 8, size);
		setValue(out, headerAt + 12, out.size() - base);
		setValue(out, headerAt + 16, options.nextOffset);
		setValue(out, headerAt + 20, quantAt);
		setValue(out, headerAt + 24, huffmanAt);
		setValue(out, headerAt + 28, frameAt);
		setValue(out, headerAt + 32, scanAt);
		setValue(out, headerAt + 36, options.zeroData ? 0 : dataAt + options.dataShift);
	}
}

/**
 * A field of Motion-JPEG B: the header, then the segments with no markers at the offsets that it
 * names (each of the sections that have tables padded to 16 bytes), then the data without stuffed
 * bytes.
 */
inline void appendFieldB(Common::Array<byte> &out, const FieldParts &parts, const FieldOptions &options) {
	const uint32 base = out.size();
	for (int i = 0; i < 48; i++)
		out.push_back(0);

	uint32 quantAt = 0, huffmanAt = 0;
	if (options.tables) {
		quantAt = out.size() - base;
		append(out, kQuantSegment, sizeof(kQuantSegment));
		padField(out, base, 0);
		if (options.huffman) {
			huffmanAt = out.size() - base;
			append(out, kHuffmanSegment, sizeof(kHuffmanSegment));
		}
	}

	const uint32 frameAt = out.size() - base;
	append(out, parts.frame, 17);
	const uint32 scanAt = out.size() - base;
	append(out, kScan, sizeof(kScan));
	padField(out, base, 0);
	const uint32 dataAt = out.size() - base;
	for (uint32 i = 0; i < parts.dataSize; i++) {
		out.push_back(parts.data[i]);
		if (parts.data[i] == 0xFF && i + 1 < parts.dataSize && parts.data[i + 1] == 0)
			i++;
	}

	const uint32 size = out.size() - base;
	padField(out, base, 0);
	setValue(out, base + 4, options.badTag ? 0x6D6A7078 : 0x6D6A7067);
	setValue(out, base + 8, size);
	setValue(out, base + 12, out.size() - base);
	setValue(out, base + 16, options.nextOffset);
	setValue(out, base + 20, quantAt);
	setValue(out, base + 24, huffmanAt);
	setValue(out, base + 28, frameAt);
	setValue(out, base + 32, scanAt);
	setValue(out, base + 36, options.zeroData ? 0 : dataAt + options.dataShift);
}

inline void appendField(OSType format, Common::Array<byte> &out, const FieldParts &parts, const FieldOptions &options) {
	if (format == kMjpa)
		appendFieldA(out, parts, options);
	else
		appendFieldB(out, parts, options);
}

const FieldParts kTop = {kFrameTop, kDataTop, sizeof(kDataTop)};
const FieldParts kBottom = {kFrameBottom, kDataBottom, sizeof(kDataBottom)};

/**
 * A field of the Motion-JPEG of AVI files: a JPEG image whose APP0 segment starts with the tag of
 * the format, two bytes that the decoder does not look at and the size of the field twice, which is
 * where the next field starts. A segment shorter than 14 bytes has the tag and not the sizes.
 */
inline void appendFieldOpen(Common::Array<byte> &out, const FieldParts &parts, bool tables, uint32 segmentLength = 16) {
	static const byte kStart[2] = {0xFF, 0xD8};
	static const byte kTag[4] = {'A', 'V', 'I', '1'};
	const uint32 base = out.size();
	append(out, kStart, sizeof(kStart));
	out.push_back(0xFF);
	out.push_back(0xE0);
	out.push_back(0);
	out.push_back((byte)segmentLength);
	append(out, kTag, sizeof(kTag));
	const uint32 sizeAt = out.size() + 2;
	for (uint32 i = 0; i < segmentLength - 6; i++)
		out.push_back(0);

	if (tables) {
		out.push_back(0xFF);
		out.push_back(0xDB);
		append(out, kQuantSegment, sizeof(kQuantSegment));
		out.push_back(0xFF);
		out.push_back(0xC4);
		append(out, kHuffmanSegment, sizeof(kHuffmanSegment));
	}

	out.push_back(0xFF);
	out.push_back(0xC0);
	append(out, parts.frame, 17);
	out.push_back(0xFF);
	out.push_back(0xDA);
	append(out, kScan, sizeof(kScan));
	append(out, parts.data, parts.dataSize);
	out.push_back(0xFF);
	out.push_back(0xD9);
	if (segmentLength >= 16) {
		setValue(out, sizeAt, out.size() - base);
		setValue(out, sizeAt + 4, out.size() - base);
	}
}

/**
 * A sample of the AVR format: the entropy coded data of each field and the marker that ends it, the
 * first one led by the block of 128 bytes that ends in a restart marker when it is asked to.
 */
inline void appendFieldHeaderless(Common::Array<byte> &out, const FieldParts &parts, bool leadingBlock) {
	if (leadingBlock) {
		for (int i = 0; i < 126; i++)
			out.push_back(0x55);

		out.push_back(0xFF);
		out.push_back(0xD7);
	}

	append(out, parts.data, parts.dataSize);
	out.push_back(0xFF);
	out.push_back(0xD9);
}

/**
 * A sample of two fields, the first of them with the rows of the first, upper field of a picture of
 * 24 by 21 pixels, 11 rows, and the second with the 10 rows of the other.
 */
inline Common::Array<byte> makeSample(OSType format, const FieldParts &first, const FieldParts &second, FieldOptions options = FieldOptions(),
		const FieldOptions &secondOptions = FieldOptions()) {
	Common::Array<byte> firstField;
	appendField(format, firstField, first, options);
	options.nextOffset = firstField.size();
	Common::Array<byte> sample;
	appendField(format, sample, first, options);
	appendField(format, sample, second, secondOptions);
	return sample;
}

/**
 * The atoms of a description: the field atom, and the tables that fields may
 * leave out.
 */
inline Common::Array<byte> makeExtensions(bool fields, bool bottomFirst, bool tables) {
	Common::Array<byte> out;
	if (fields) {
		appendValue(out, 10);
		appendValue(out, MKTAG('f', 'i', 'e', 'l'));
		out.push_back(2);
		out.push_back(bottomFirst ? 6 : 1);
	}

	if (tables) {
		appendValue(out, 8 + sizeof(kQuantSegment));
		appendValue(out, MKTAG('m', 'j', 'q', 't'));
		append(out, kQuantSegment, sizeof(kQuantSegment));
		appendValue(out, 8 + sizeof(kHuffmanSegment));
		appendValue(out, MKTAG('m', 'j', 'h', 't'));
		append(out, kHuffmanSegment, sizeof(kHuffmanSegment));
	}

	return out;
}

/**
 * The decoder of a format for a picture of 24 by 21 pixels, for a release and a
 * display.
 */
class Decoder {
public:
	Decoder(OSType format, Version version, const Common::Array<byte> &extensions, bool sixteenBits = false) : _version(version),
			_profile(findBuiltinProfile(format)) {
		if (!_profile)
			return;

		CodecFactory factory = createMjpbCodec;
		if (format == kMjpa)
			factory = createMjpaCodec;
		else if (format == kDmb1)
			factory = createDmb1Codec;
		else if (format == kAvr)
			factory = createAvrCodec;

		_codec.reset(factory(*_profile, kPictureWidth, kPictureHeight, 24, _version));
		QtCodec *codec = static_cast<QtCodec *>(_codec.get());
		if (!extensions.empty())
			codec->setDescriptionExtensions(extensions.data(), extensions.size());

		codec->setOutput(kOutputRaw, sixteenBits ? kBitmapRgb555 : kBitmapArgb32);
	}

	bool ready() const { return _profile && _codec; }

	const Graphics::Surface *decode(const Common::Array<byte> &sample) {
		Common::MemoryReadStream stream(sample.data(), sample.size());
		return _codec->decodeFrame(stream);
	}

private:
	Version _version;
	const CodecProfile *_profile;
	Common::ScopedPtr<Image::Codec> _codec;
};

inline void rgbOf(const Graphics::Surface &surface, int x, int y, byte &red, byte &green, byte &blue) {
	surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
}

/**
 * A display with the codecs of a release, a description of the format with the
 * atoms that a movie of it has, and the sequence that draws with it.
 */
struct Drawing {
	QuickTimeModernIcmTest::IcmEnv env;
	QuickTime::SampleDescription description;
	Common::ScopedPtr<QuickTimeModern::DecompressionSequence> sequence;
	ComponentResult error;

	Drawing(Version version, uint depth, OSType format, uint16 descriptionDepth, const Common::Array<byte> &fields, int width = kPictureWidth,
			int height = kPictureHeight) : env(version, depth, width, height),
			description(QuickTimeModernIcmTest::fakeDescription(kPictureWidth, kPictureHeight, descriptionDepth, format)), error(kNoErr) {
		QuickTimeModern::registerModernCodecs(env.components, env.version, env.capabilities);
		if (!fields.empty()) {
			DescExtension atom;
			atom.type = MKTAG('f', 'i', 'e', 'l');
			atom.data = fields;
			description.extensions.push_back(atom);
		}
	}

	bool begin() {
		sequence.reset(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		return sequence != nullptr;
	}

	/** The picture is shown in the whole destination, whatever its size. */
	ComponentResult scale() {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		QuickTime::matrixMap(matrix, Common::Rect(kPictureWidth, kPictureHeight), env.compositor.box());
		return sequence->setMatrix(matrix);
	}

	ComponentResult draw(const Common::Array<byte> &sample) {
		QuickTimeModern::FrameOutcome outcome;
		return sequence->decompressFrame(sample.data(), sample.size(), 0, outcome);
	}

	void colorAt(int x, int y, byte &red, byte &green, byte &blue) {
		const Graphics::Surface &surface = env.compositor.surface();
		surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
	}
};

/** The colour that a display of 15 bits shows for a component of 5 bits. */
inline byte expand5(uint value) {
	return (byte)((value << 3) | (value >> 2));
}

} // End of namespace QuickTimeCodec5MjpegTest

class QuickTimeCodec5MjpegTestSuite : public CxxTest::TestSuite {
public:
	void test_the_two_formats_are_registered_with_the_profiles_of_their_modules() {
		using namespace QuickTimeCodec5MjpegTest;
		static const QuickTime::OSType kProfiled[2] = {kMjpa, kMjpb};
		for (uint i = 0; i < ARRAYSIZE(kProfiled); i++) {
			const CodecProfile *profile = findBuiltinProfile(kProfiled[i]);
			TS_ASSERT(profile != nullptr);
			if (!profile)
				return;

			TS_ASSERT_EQUALS(profile->decompressionSpeed, 400);
			TS_ASSERT_EQUALS(profile->componentFlags[0], 0x28u);
			TS_ASSERT(profile->depthMask & (1ull << 24));
			TS_ASSERT(profile->depthMask & (1ull << 40));
			TS_ASSERT(!(profile->depthMask & (1ull << 16)));
		}
	}

	void test_the_first_field_is_the_even_rows_of_the_picture_and_the_second_the_odd_ones() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			for (uint v = 0; v < 3; v++) {
				QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersions[v], makeExtensions(true, false, false));
				TS_ASSERT(decoder.ready());
				if (!decoder.ready())
					return;

				const Graphics::Surface *picture = decoder.decode(makeSample(kFormats[f], kTop, kBottom));
				TS_ASSERT(picture != nullptr);
				if (picture)
					checkPicture(*picture, kPictureTop, kPictureHeight);
			}
		}
	}

	void test_the_first_field_is_the_odd_rows_when_the_description_says_that_the_bottom_field_comes_first() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			for (uint v = 0; v < 3; v++) {
				QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersions[v], makeExtensions(true, true, false));
				TS_ASSERT(decoder.ready());
				if (!decoder.ready())
					return;

				// the first field of the sample is the one of the odd rows now: the same picture
				// comes out of the fields in the other order
				const Graphics::Surface *picture = decoder.decode(makeSample(kFormats[f], kBottom, kTop));
				TS_ASSERT(picture != nullptr);
				if (picture)
					checkPicture(*picture, kPictureTop, kPictureHeight);
			}
		}
	}

	void test_a_picture_of_an_odd_height_has_one_more_row_in_its_upper_field() {
		using namespace QuickTimeCodec5MjpegTest;

		// the first field has 11 rows and the second 10, and both of the pictures that the fields
		// make have 21 rows
		TS_ASSERT_EQUALS(kPictureHeight, 21);
		TS_ASSERT_EQUALS(kFrameTop[4], 11);
		TS_ASSERT_EQUALS(kFrameBottom[4], 10);
	}

	void test_the_fields_decode_the_same_in_a_display_of_16_bits_with_the_colours_of_that_display() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersion3_0, makeExtensions(true, false, false), true);
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeSample(kFormats[f], kTop, kBottom));
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			// the components of the display have 5 bits: the picture of the decoder is the one that
			// the display cuts to them
			for (int y = 0; y < kPictureHeight; y++) {
				for (int x = 0; x < kPictureWidth; x++) {
					byte red, green, blue;
					rgbOf(*picture, x, y, red, green, blue);
					const byte *want = kPicture15 + (y * kPictureWidth + x) * 3;
					TS_ASSERT_EQUALS((uint)(red >> 3), (uint)(want[0] >> 3));
					TS_ASSERT_EQUALS((uint)(green >> 3), (uint)(want[1] >> 3));
					TS_ASSERT_EQUALS((uint)(blue >> 3), (uint)(want[2] >> 3));
				}
			}
		}
	}

	void test_the_tables_of_the_description_serve_the_fields_that_have_none() {
		using namespace QuickTimeCodec5MjpegTest;
		FieldOptions bare;
		bare.tables = false;
		for (uint f = 0; f < 2; f++) {
			for (uint v = 0; v < 3; v++) {
				QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersions[v], makeExtensions(true, false, true));
				TS_ASSERT(decoder.ready());
				if (!decoder.ready())
					return;

				const Graphics::Surface *picture = decoder.decode(makeSample(kFormats[f], kTop, kBottom, bare, bare));
				TS_ASSERT(picture != nullptr);
				if (picture)
					checkPicture(*picture, kPictureTop, kPictureHeight);
			}
		}
	}

	void test_a_field_of_motion_jpeg_b_without_huffman_tables_has_the_standard_ones() {
		using namespace QuickTimeCodec5MjpegTest;
		FieldOptions standard;
		standard.huffman = false;
		for (uint v = 0; v < 3; v++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kMjpb, kVersions[v], makeExtensions(true, false, false));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeSample(kMjpb, kTop, kBottom, standard, standard));
			TS_ASSERT(picture != nullptr);
			if (picture)
				checkPicture(*picture, kPictureTop, kPictureHeight);
		}
	}

	void test_a_field_of_motion_jpeg_b_without_quantisation_tables_is_refused() {
		using namespace QuickTimeCodec5MjpegTest;
		FieldOptions bare;
		bare.tables = false;
		QuickTimeCodec5MjpegTest::Decoder decoder(kMjpb, kVersion4_12, makeExtensions(true, false, false));
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		TS_ASSERT(decoder.decode(makeSample(kMjpb, kTop, kBottom, bare, bare)) == nullptr);
	}

	void test_a_stream_that_has_no_header_of_motion_jpeg_is_refused() {
		using namespace QuickTimeCodec5MjpegTest;

		// a plain JPEG image tagged as Motion-JPEG A
		FieldOptions plain;
		plain.header = false;
		QuickTimeCodec5MjpegTest::Decoder a(kMjpa, kVersion3_0, makeExtensions(true, false, false));
		TS_ASSERT(a.ready());
		if (a.ready())
			TS_ASSERT(a.decode(makeSample(kMjpa, kTop, kBottom, plain, plain)) == nullptr);

		// and a field of Motion-JPEG B whose header has another tag
		FieldOptions wrong;
		wrong.badTag = true;
		QuickTimeCodec5MjpegTest::Decoder b(kMjpb, kVersion3_0, makeExtensions(true, false, false));
		TS_ASSERT(b.ready());
		if (b.ready())
			TS_ASSERT(b.decode(makeSample(kMjpb, kTop, kBottom, wrong, wrong)) == nullptr);
	}

	void test_the_second_field_is_where_the_header_of_the_first_says_and_the_first_again_when_it_says_nothing() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersion4_12, makeExtensions(true, false, false));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			Common::Array<byte> sample;
			appendField(kFormats[f], sample, kTop, FieldOptions());
			appendField(kFormats[f], sample, kBottom, FieldOptions());
			const Graphics::Surface *picture = decoder.decode(sample);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			// each row of the odd ones is the row of the first field that is above it
			for (int y = 1; y < kPictureHeight - 1; y += 2) {
				for (int x = 0; x < kPictureWidth; x++) {
					byte red, green, blue, aboveRed, aboveGreen, aboveBlue;
					rgbOf(*picture, x, y, red, green, blue);
					rgbOf(*picture, x, y - 1, aboveRed, aboveGreen, aboveBlue);
					TS_ASSERT_EQUALS(red, aboveRed);
					TS_ASSERT_EQUALS(green, aboveGreen);
					TS_ASSERT_EQUALS(blue, aboveBlue);
				}
			}
		}
	}

	void test_a_sample_that_has_only_its_first_field_draws_the_rows_of_that_field_and_leaves_white_between() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersion5_02, makeExtensions(true, false, false));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			Common::Array<byte> sample;
			FieldOptions first;
			Common::Array<byte> field;
			appendField(kFormats[f], field, kTop, first);
			first.nextOffset = field.size();
			appendField(kFormats[f], sample, kTop, first);
			const Graphics::Surface *picture = decoder.decode(sample);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			for (int y = 0; y < kPictureHeight; y++) {
				for (int x = 0; x < kPictureWidth; x++) {
					byte red, green, blue;
					rgbOf(*picture, x, y, red, green, blue);
					if (y % 2 == 0) {
						const byte *want = kPictureTop + (y * kPictureWidth + x) * 3;
						TS_ASSERT_EQUALS(red, want[0]);
						TS_ASSERT_EQUALS(green, want[1]);
						TS_ASSERT_EQUALS(blue, want[2]);
					} else {
						TS_ASSERT_EQUALS(red, 255);
						TS_ASSERT_EQUALS(green, 255);
						TS_ASSERT_EQUALS(blue, 255);
					}
				}
			}
		}
	}

	void test_a_description_without_the_field_atom_has_one_field_that_has_all_the_rows() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersion3_0, Common::Array<byte>());
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeSample(kFormats[f], kTop, kBottom));
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			// the rows of the field follow each other from the top of the picture: 11 rows from the
			// field that had the even ones, and the end of its data ends the picture, which is
			// white from the third row of blocks on
			for (int y = 0; y < 11; y++) {
				for (int x = 0; x < kPictureWidth; x++) {
					byte red, green, blue;
					rgbOf(*picture, x, y, red, green, blue);
					const byte *want = kPictureTop + ((2 * y) * kPictureWidth + x) * 3;
					TS_ASSERT_EQUALS(red, want[0]);
					TS_ASSERT_EQUALS(green, want[1]);
					TS_ASSERT_EQUALS(blue, want[2]);
				}
			}

			for (int y = 16; y < kPictureHeight; y++) {
				byte red, green, blue;
				rgbOf(*picture, 0, y, red, green, blue);
				TS_ASSERT_EQUALS(red, 255);
				TS_ASSERT_EQUALS(green, 255);
				TS_ASSERT_EQUALS(blue, 255);
			}
		}
	}

	void test_3_0_reads_the_data_of_a_field_of_motion_jpeg_a_where_its_scan_header_ends_and_the_later_releases_where_the_header_says() {
		using namespace QuickTimeCodec5MjpegTest;
		FieldOptions zero;
		zero.zeroData = true;
		FieldOptions shifted;
		shifted.dataShift = 3;
		for (uint v = 0; v < 3; v++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kMjpa, kVersions[v], makeExtensions(true, false, false));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			// a header that says nothing of the data: 3.0 does not look, the others refuse the
			// field
			const Graphics::Surface *picture = decoder.decode(makeSample(kMjpa, kTop, kBottom, zero, zero));
			if (kVersions[v] == kVersion3_0) {
				TS_ASSERT(picture != nullptr);
				if (picture)
					checkPicture(*picture, kPictureTop, kPictureHeight);
			} else {
				TS_ASSERT(picture == nullptr);
			}

			// and a header that says another place: 3.0 draws the picture, the others read bytes
			// that are not data and draw nothing
			QuickTimeCodec5MjpegTest::Decoder other(kMjpa, kVersions[v], makeExtensions(true, false, false));
			picture = other.decode(makeSample(kMjpa, kTop, kBottom, shifted, shifted));
			TS_ASSERT(picture != nullptr);
			if (picture && kVersions[v] == kVersion3_0)
				checkPicture(*picture, kPictureTop, kPictureHeight);
			else if (picture)
				TS_ASSERT(isWhite(*picture));
		}
	}

	void test_a_sample_that_cannot_be_read_leaves_the_picture_as_it_was() {
		using namespace QuickTimeCodec5MjpegTest;
		QuickTimeCodec5MjpegTest::Decoder decoder(kMjpa, kVersion4_12, makeExtensions(true, false, false));
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		TS_ASSERT(decoder.decode(makeSample(kMjpa, kTop, kBottom)) != nullptr);
		static const byte kGarbage[16] = {0xFF, 0xD8, 'g', 'a', 'r', 'b', 'a', 'g', 'e', 'g', 'a', 'r', 'b', 'a', 'g', 'e'};
		TS_ASSERT(decoder.decode(Common::Array<byte>(kGarbage, sizeof(kGarbage))) == nullptr);
		TS_ASSERT(decoder.decode(Common::Array<byte>()) == nullptr);

		// the next sample that can be read draws again
		const Graphics::Surface *picture = decoder.decode(makeSample(kMjpa, kTop, kBottom));
		TS_ASSERT(picture != nullptr);
		if (picture)
			checkPicture(*picture, kPictureTop, kPictureHeight);
	}

	void test_damaged_and_cut_samples_make_no_trouble() {
		using namespace QuickTimeCodec5MjpegTest;

		// the samples of both formats with bytes changed and cut short, by a generator of numbers
		// of the test itself
		uint32 seed = 987;
		for (uint f = 0; f < 2; f++) {
			for (uint v = 0; v < 3; v++) {
				QuickTimeCodec5MjpegTest::Decoder decoder(kFormats[f], kVersions[v], makeExtensions(true, v == 1, v == 2));
				TS_ASSERT(decoder.ready());
				if (!decoder.ready())
					return;

				const Common::Array<byte> good = makeSample(kFormats[f], kTop, kBottom);
				for (uint round = 0; round < 120; round++) {
					Common::Array<byte> sample(good);
					for (uint change = 0; change < 1 + round % 5; change++) {
						seed = seed * 1103515245u + 12345u;
						sample[(seed >> 8) % sample.size()] = (byte)(seed >> 20);
					}

					seed = seed * 1103515245u + 12345u;
					if (round % 3 == 0)
						sample.resize((seed >> 8) % (sample.size() + 1));

					decoder.decode(sample);
				}
			}
		}
	}

private:
	static const QuickTime::OSType kFormats[2];
	static const QuickTime::Version kVersions[3];

	// the rows of a picture of the vectors: 24 pixels of red, green and blue each
	static void checkPicture(const Graphics::Surface &picture, const byte *expected, int rows) {
		using namespace QuickTimeCodec5MjpegTest;
		TS_ASSERT_EQUALS(picture.w, kPictureWidth);
		TS_ASSERT_EQUALS(picture.h, kPictureHeight);
		for (int y = 0; y < rows; y++) {
			for (int x = 0; x < kPictureWidth; x++) {
				byte red, green, blue;
				rgbOf(picture, x, y, red, green, blue);
				const byte *want = expected + (y * kPictureWidth + x) * 3;
				TS_ASSERT_EQUALS(red, want[0]);
				TS_ASSERT_EQUALS(green, want[1]);
				TS_ASSERT_EQUALS(blue, want[2]);
			}
		}
	}

	static bool isWhite(const Graphics::Surface &picture) {
		using namespace QuickTimeCodec5MjpegTest;
		for (int y = 0; y < picture.h; y++) {
			for (int x = 0; x < picture.w; x++) {
				byte red, green, blue;
				rgbOf(picture, x, y, red, green, blue);
				if (red != 255 || green != 255 || blue != 255)
					return false;
			}
		}

		return true;
	}
};

const QuickTime::OSType QuickTimeCodec5MjpegTestSuite::kFormats[2] = {QuickTimeCodec5MjpegTest::kMjpa, QuickTimeCodec5MjpegTest::kMjpb};
const QuickTime::Version QuickTimeCodec5MjpegTestSuite::kVersions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12,
	QuickTime::kVersion5_02};

class QuickTimeCodec5MjpegIcmTestSuite : public CxxTest::TestSuite {
public:
	void setUp() { _world.reset(new QuickTimeModernIcmTest::IcmWorld()); }
	void tearDown() { _world.reset(); }

	void test_the_pictures_are_drawn_for_a_display_of_32_bits_as_the_decoder_makes_them() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			for (uint v = 0; v < 3; v++) {
				Drawing drawing(kVersions[v], 32, kFormats[f], 24, fiel(false));
				TS_ASSERT(drawing.begin());
				if (!drawing.sequence)
					return;

				// the codec writes the pixels of the display, in one band of all the rows
				TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)QuickTimeModern::kPixel32BGRA);
				TS_ASSERT_EQUALS(drawing.sequence->wants().bandMin, kPictureHeight);
				TS_ASSERT_EQUALS(drawing.draw(makeSample(kFormats[f], kTop, kBottom)), kNoErr);
				for (int y = 0; y < kPictureHeight; y++) {
					for (int x = 0; x < kPictureWidth; x++) {
						byte red, green, blue;
						drawing.colorAt(x, y, red, green, blue);
						const byte *want = kPictureTop + (y * kPictureWidth + x) * 3;
						TS_ASSERT_EQUALS(red, want[0]);
						TS_ASSERT_EQUALS(green, want[1]);
						TS_ASSERT_EQUALS(blue, want[2]);
					}
				}
			}
		}
	}

	void test_the_pictures_are_drawn_for_a_display_of_15_bits_with_the_colours_of_that_display() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			for (uint v = 0; v < 3; v++) {
				Drawing drawing(kVersions[v], 15, kFormats[f], 24, fiel(false));
				TS_ASSERT(drawing.begin());
				if (!drawing.sequence)
					return;

				TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], (OSType)QuickTimeModern::kPixel16LE555);
				TS_ASSERT_EQUALS(drawing.draw(makeSample(kFormats[f], kTop, kBottom)), kNoErr);
				for (int y = 0; y < kPictureHeight; y++) {
					for (int x = 0; x < kPictureWidth; x++) {
						byte red, green, blue;
						drawing.colorAt(x, y, red, green, blue);
						const byte *want = kPicture15 + (y * kPictureWidth + x) * 3;
						TS_ASSERT_EQUALS(red, expand5(want[0] >> 3));
						TS_ASSERT_EQUALS(green, expand5(want[1] >> 3));
						TS_ASSERT_EQUALS(blue, expand5(want[2] >> 3));
					}
				}
			}
		}
	}

	void test_3_0_makes_a_picture_shown_at_half_its_rows_of_both_fields() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			Drawing drawing(kVersion3_0, 32, kFormats[f], 24, fiel(false), kPictureWidth, kReducedHeight);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.scale(), kNoErr);
			TS_ASSERT_EQUALS(drawing.draw(makeSample(kFormats[f], kTop, kBottom)), kNoErr);
			for (int y = 0; y < kReducedHeight; y++) {
				for (int x = 0; x < kPictureWidth; x++) {
					byte red, green, blue;
					drawing.colorAt(x, y, red, green, blue);
					const byte *want = kPictureReduced3 + (y * kPictureWidth + x) * 3;
					TS_ASSERT_EQUALS(red, want[0]);
					TS_ASSERT_EQUALS(green, want[1]);
					TS_ASSERT_EQUALS(blue, want[2]);
				}
			}
		}
	}

	void test_a_picture_shown_at_half_its_size_or_less_is_the_first_field_alone_in_every_release() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			for (uint v = 0; v < 3; v++) {
				Drawing drawing(kVersions[v], 32, kFormats[f], 24, fiel(false), kSmallWidth, kSmallHeight);
				TS_ASSERT(drawing.begin());
				if (!drawing.sequence)
					return;

				TS_ASSERT_EQUALS(drawing.scale(), kNoErr);
				TS_ASSERT_EQUALS(drawing.draw(makeSample(kFormats[f], kTop, kBottom)), kNoErr);
				for (int y = 0; y < kSmallHeight; y++) {
					for (int x = 0; x < kSmallWidth; x++) {
						byte red, green, blue;
						drawing.colorAt(x, y, red, green, blue);
						const byte *want = kPictureSmall + (y * kSmallWidth + x) * 3;
						TS_ASSERT_EQUALS(red, want[0]);
						TS_ASSERT_EQUALS(green, want[1]);
						TS_ASSERT_EQUALS(blue, want[2]);
					}
				}
			}
		}
	}

	void test_a_sample_that_cannot_be_read_draws_nothing_and_the_error_is_the_one_of_a_damaged_frame() {
		using namespace QuickTimeCodec5MjpegTest;
		Drawing drawing(kVersion4_12, 32, kMjpa, 24, fiel(false));
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		TS_ASSERT_EQUALS(drawing.draw(makeSample(kMjpa, kTop, kBottom)), kNoErr);
		Common::Array<byte> garbage;
		for (int i = 0; i < 64; i++)
			garbage.push_back((byte)(i * 7));

		TS_ASSERT_EQUALS(drawing.draw(garbage), (ComponentResult)QuickTimeModern::kCodecBadDataErr);

		// the picture of the sample before stays
		byte red, green, blue;
		drawing.colorAt(5, 3, red, green, blue);
		TS_ASSERT_EQUALS(red, kPictureTop[(3 * kPictureWidth + 5) * 3]);
	}

	void test_a_description_that_is_not_24_32_or_40_bits_deep_has_no_codec() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint f = 0; f < 2; f++) {
			Drawing drawing(kVersion3_0, 32, kFormats[f], 16, fiel(false));
			TS_ASSERT(!drawing.begin());
			TS_ASSERT(drawing.error != kNoErr);
		}
	}

private:
	static const QuickTime::OSType kFormats[2];
	static const QuickTime::Version kVersions[3];

	// the atom that says that a sample has two fields, and which of them comes first
	static Common::Array<byte> fiel(bool bottomFirst) {
		Common::Array<byte> data;
		data.push_back(2);
		data.push_back(bottomFirst ? 6 : 1);
		return data;
	}

	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};

const QuickTime::OSType QuickTimeCodec5MjpegIcmTestSuite::kFormats[2] = {QuickTimeCodec5MjpegTest::kMjpa, QuickTimeCodec5MjpegTest::kMjpb};
const QuickTime::Version QuickTimeCodec5MjpegIcmTestSuite::kVersions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

namespace QuickTimeCodec5MjpegTest {

inline Common::Array<byte> makeOpenSample(const FieldParts &first, const FieldParts &second, bool tables, uint32 segmentLength = 16) {
	Common::Array<byte> sample;
	appendFieldOpen(sample, first, tables, segmentLength);
	appendFieldOpen(sample, second, tables, segmentLength);
	return sample;
}

inline Common::Array<byte> makeHeaderlessSample(const FieldParts &first, const FieldParts &second, bool leadFirst, bool leadSecond) {
	Common::Array<byte> sample;
	appendFieldHeaderless(sample, first, leadFirst);
	appendFieldHeaderless(sample, second, leadSecond);
	return sample;
}

} // End of namespace QuickTimeCodec5MjpegTest

// The Motion-JPEG of AVI files ('dmb1') and the AVR format ('avr '), which the decoder of Motion-JPEG
// serves too: a field of an AVI file gives its size in an APP0 segment and the next field starts
// there, a field of the AVR format has the data only. The pictures are those that the fields of
// Motion-JPEG A make, as the same data is decoded.
class QuickTimeCodec5MjpegAviTestSuite : public CxxTest::TestSuite {
public:
	void setUp() { _world.reset(new QuickTimeModernIcmTest::IcmWorld()); }
	void tearDown() { _world.reset(); }

	void test_the_two_formats_are_registered_with_the_profile_of_the_other_motion_jpeg_formats() {
		using namespace QuickTimeCodec5MjpegTest;
		static const QuickTime::OSType kProfiled[2] = {kDmb1, kAvr};
		for (uint i = 0; i < ARRAYSIZE(kProfiled); i++) {
			const CodecProfile *profile = findBuiltinProfile(kProfiled[i]);
			TS_ASSERT(profile != nullptr);
			if (!profile)
				return;

			TS_ASSERT_EQUALS(profile->decompressionSpeed, 400);
			TS_ASSERT_EQUALS(profile->componentFlags[0], 0x28u);
			TS_ASSERT(profile->depthMask & (1ull << 24));
			TS_ASSERT(!(profile->depthMask & (1ull << 16)));
		}

		for (uint v = 0; v < 3; v++) {
			QuickTimeModernIcmTest::IcmEnv env(kVersions[v], 32, kPictureWidth, kPictureHeight);
			QuickTimeModern::registerModernCodecs(env.components, env.version, env.capabilities);
			for (uint i = 0; i < ARRAYSIZE(kProfiled); i++)
				TS_ASSERT(env.components.exists(ComponentDescription(QuickTimeModern::kImageCodecComponentType, kProfiled[i], 0)));
		}
	}

	void test_the_second_field_of_a_sample_of_an_avi_file_starts_where_the_first_says() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint v = 0; v < 3; v++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kDmb1, kVersions[v], makeExtensions(true, false, false));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeOpenSample(kTop, kBottom, true));
			TS_ASSERT(picture != nullptr);
			if (picture)
				checkPicture(*picture, kPictureTop, kPictureHeight);
		}
	}

	void test_the_bottom_field_first_of_the_description_applies_to_the_fields_of_an_avi_file() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint v = 0; v < 3; v++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kDmb1, kVersions[v], makeExtensions(true, true, false));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeOpenSample(kBottom, kTop, true));
			TS_ASSERT(picture != nullptr);
			if (picture)
				checkPicture(*picture, kPictureTop, kPictureHeight);
		}
	}

	void test_the_fields_of_an_avi_file_take_the_tables_of_the_description_that_they_leave_out() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint v = 0; v < 3; v++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kDmb1, kVersions[v], makeExtensions(true, false, true));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeOpenSample(kTop, kBottom, false));
			TS_ASSERT(picture != nullptr);
			if (picture)
				checkPicture(*picture, kPictureTop, kPictureHeight);
		}
	}

	void test_a_field_that_does_not_give_its_size_is_refused() {
		using namespace QuickTimeCodec5MjpegTest;

		// a plain image has no segment of the format
		FieldOptions plain;
		plain.header = false;
		QuickTimeCodec5MjpegTest::Decoder decoder(kDmb1, kVersion4_12, makeExtensions(true, false, false));
		TS_ASSERT(decoder.ready());
		if (decoder.ready())
			TS_ASSERT(decoder.decode(makeSample(kMjpa, kTop, kBottom, plain, plain)) == nullptr);
	}

	void test_only_5_02_takes_a_segment_of_less_than_14_bytes_for_a_field_that_has_no_end() {
		using namespace QuickTimeCodec5MjpegTest;

		// one field with all the rows of the picture: the same whether its segment is short or long
		Common::Array<byte> shortSample;
		appendFieldOpen(shortSample, kTop, true, 12);
		Common::Array<byte> longSample;
		appendFieldOpen(longSample, kTop, true, 16);

		QuickTimeCodec5MjpegTest::Decoder whole(kDmb1, kVersion5_02, Common::Array<byte>());
		QuickTimeCodec5MjpegTest::Decoder other(kDmb1, kVersion5_02, Common::Array<byte>());
		TS_ASSERT(whole.ready() && other.ready());
		if (!whole.ready() || !other.ready())
			return;

		const Graphics::Surface *expected = whole.decode(longSample);
		const Graphics::Surface *picture = other.decode(shortSample);
		TS_ASSERT(expected != nullptr);
		TS_ASSERT(picture != nullptr);
		if (expected && picture) {
			for (int y = 0; y < kPictureHeight; y++)
				TS_ASSERT_EQUALS(memcmp(picture->getBasePtr(0, y), expected->getBasePtr(0, y), kPictureWidth * 3), 0);
		}

		// 4.1.2 has no size for it, and a sample of two fields has none in any release
		QuickTimeCodec5MjpegTest::Decoder older(kDmb1, kVersion4_12, Common::Array<byte>());
		TS_ASSERT(older.ready());
		if (older.ready())
			TS_ASSERT(older.decode(shortSample) == nullptr);

		QuickTimeCodec5MjpegTest::Decoder twoFields(kDmb1, kVersion5_02, makeExtensions(true, false, false));
		TS_ASSERT(twoFields.ready());
		if (twoFields.ready())
			TS_ASSERT(twoFields.decode(makeOpenSample(kTop, kBottom, true, 12)) == nullptr);
	}

	void test_the_fields_of_the_avr_format_have_the_tables_of_the_description_and_no_markers() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint v = 0; v < 3; v++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kAvr, kVersions[v], makeExtensions(true, false, true));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeHeaderlessSample(kTop, kBottom, false, false));
			TS_ASSERT(picture != nullptr);
			if (picture)
				checkPicture(*picture, kPictureTop, kPictureHeight);
		}
	}

	void test_a_block_of_128_bytes_that_ends_in_a_restart_marker_leads_a_field_of_the_avr_format() {
		using namespace QuickTimeCodec5MjpegTest;
		static const bool kLeading[3][2] = {{true, false}, {false, true}, {true, true}};
		for (uint i = 0; i < 3; i++) {
			QuickTimeCodec5MjpegTest::Decoder decoder(kAvr, kVersion4_12, makeExtensions(true, false, true));
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			const Graphics::Surface *picture = decoder.decode(makeHeaderlessSample(kTop, kBottom, kLeading[i][0], kLeading[i][1]));
			TS_ASSERT(picture != nullptr);
			if (picture)
				checkPicture(*picture, kPictureTop, kPictureHeight);
		}
	}

	void test_the_avr_format_needs_the_tables_of_the_description() {
		using namespace QuickTimeCodec5MjpegTest;
		QuickTimeCodec5MjpegTest::Decoder none(kAvr, kVersion5_02, makeExtensions(true, false, false));
		TS_ASSERT(none.ready());
		if (none.ready())
			TS_ASSERT(none.decode(makeHeaderlessSample(kTop, kBottom, false, false)) == nullptr);
	}

	void test_the_bottom_field_first_of_the_description_applies_to_the_avr_format() {
		using namespace QuickTimeCodec5MjpegTest;
		QuickTimeCodec5MjpegTest::Decoder decoder(kAvr, kVersion5_02, makeExtensions(true, true, true));
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		const Graphics::Surface *picture = decoder.decode(makeHeaderlessSample(kBottom, kTop, false, false));
		TS_ASSERT(picture != nullptr);
		if (picture)
			checkPicture(*picture, kPictureTop, kPictureHeight);
	}

	void test_the_pictures_of_the_two_formats_are_drawn_through_a_sequence() {
		using namespace QuickTimeCodec5MjpegTest;
		for (uint v = 0; v < 3; v++) {
			for (uint f = 0; f < 2; f++) {
				const OSType format = f == 0 ? kDmb1 : kAvr;
				Drawing drawing(kVersions[v], 32, format, 24, fiel());
				if (f == 1) {
					// the AVR format has its tables in the description
					DescExtension quant;
					quant.type = MKTAG('m', 'j', 'q', 't');
					quant.data.resize(sizeof(kQuantSegment));
					memcpy(quant.data.data(), kQuantSegment, sizeof(kQuantSegment));
					drawing.description.extensions.push_back(quant);
					DescExtension huffman;
					huffman.type = MKTAG('m', 'j', 'h', 't');
					huffman.data.resize(sizeof(kHuffmanSegment));
					memcpy(huffman.data.data(), kHuffmanSegment, sizeof(kHuffmanSegment));
					drawing.description.extensions.push_back(huffman);
				}

				TS_ASSERT(drawing.begin());
				if (!drawing.sequence)
					return;

				TS_ASSERT_EQUALS(drawing.draw(f == 0 ? makeOpenSample(kTop, kBottom, true) : makeHeaderlessSample(kTop, kBottom, false, false)), kNoErr);
				for (int y = 0; y < kPictureHeight; y++) {
					for (int x = 0; x < kPictureWidth; x++) {
						byte red, green, blue;
						drawing.colorAt(x, y, red, green, blue);
						const byte *want = kPictureTop + (y * kPictureWidth + x) * 3;
						TS_ASSERT_EQUALS(red, want[0]);
						TS_ASSERT_EQUALS(green, want[1]);
						TS_ASSERT_EQUALS(blue, want[2]);
					}
				}
			}
		}
	}

private:
	static const QuickTime::Version kVersions[3];

	// the atom that says that a sample has two fields, and which of them comes first
	static Common::Array<byte> fiel() {
		Common::Array<byte> data;
		data.push_back(2);
		data.push_back(1);
		return data;
	}

	static void checkPicture(const Graphics::Surface &picture, const byte *expected, int rows) {
		using namespace QuickTimeCodec5MjpegTest;
		TS_ASSERT_EQUALS(picture.w, kPictureWidth);
		TS_ASSERT_EQUALS(picture.h, kPictureHeight);
		for (int y = 0; y < rows; y++) {
			for (int x = 0; x < kPictureWidth; x++) {
				byte red, green, blue;
				rgbOf(picture, x, y, red, green, blue);
				const byte *want = expected + (y * kPictureWidth + x) * 3;
				TS_ASSERT_EQUALS(red, want[0]);
				TS_ASSERT_EQUALS(green, want[1]);
				TS_ASSERT_EQUALS(blue, want[2]);
			}
		}
	}

	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};

const QuickTime::Version QuickTimeCodec5MjpegAviTestSuite::kVersions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
