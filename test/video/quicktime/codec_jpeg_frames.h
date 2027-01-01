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
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"

#include "video/quicktime/codecs/qt_codecs.h"

// Photo-JPEG pictures made by hand: a grey image of one block with an empty block, as a baseline
// frame, as an extended sequential frame (which the releases from 4.1.2 on read as a baseline one)
// and as a progressive frame of two scans. All three have the same pixels.

namespace QuickTimeCodecJpegFramesTest {

const QuickTime::OSType kJpeg = MKTAG('j', 'p', 'e', 'g');

void append(Common::Array<byte> &stream, const byte *bytes, uint size) {
	for (uint i = 0; i < size; i++)
		stream.push_back(bytes[i]);
}

// The tables and the frame header of a grey picture of 8 by 8 pixels, with the type of the frame
void header(Common::Array<byte> &stream, byte frameMarker) {
	static const byte kStart[] = {0xFF, 0xD8, 0xFF, 0xDB, 0x00, 0x43, 0x00};
	append(stream, kStart, sizeof(kStart));
	for (int i = 0; i < 64; i++)
		stream.push_back(1);

	const byte kFrame[] = {0xFF, frameMarker, 0x00, 0x0B, 0x08, 0x00, 0x08, 0x00, 0x08, 0x01, 0x01, 0x11, 0x00};
	append(stream, kFrame, sizeof(kFrame));

	// a table of Huffman codes with one code of one bit, for the DC coefficients and for the AC ones
	for (byte table = 0x00; table <= 0x10; table += 0x10) {
		static const byte kTable[] = {0xFF, 0xC4, 0x00, 0x14};
		append(stream, kTable, sizeof(kTable));
		stream.push_back(table);
		stream.push_back(1);
		for (int i = 1; i < 16; i++)
			stream.push_back(0);

		stream.push_back(0);
	}
}

Common::Array<byte> baseline(byte frameMarker) {
	Common::Array<byte> stream;
	header(stream, frameMarker);
	static const byte kScan[] = {0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3F, 0x00, 0x3F, 0xFF, 0xD9};
	append(stream, kScan, sizeof(kScan));
	return stream;
}

// The scan of the DC coefficient and the scan of the others, each with the code of no change or of the end
Common::Array<byte> progressive() {
	Common::Array<byte> stream;
	header(stream, 0xC2);
	static const byte kScans[] = {0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x7F,
		0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x01, 0x3F, 0x00, 0x7F, 0xFF, 0xD9};
	append(stream, kScans, sizeof(kScans));
	return stream;
}

// The MD5 of the pixels that the codec of a release draws, or "none" for a stream that it refuses
Common::String decode(QuickTime::Version version, const Common::Array<byte> &stream) {
	const QuickTime::CodecProfile *profile = QuickTime::findBuiltinProfile(kJpeg);
	Common::ScopedPtr<Image::Codec> codec(QuickTime::createJpegCodec(*profile, 8, 8, 24, version));
	Common::MemoryReadStream input(stream.data(), stream.size());
	const Graphics::Surface *surface = codec->decodeFrame(input);
	if (!surface)
		return "none";

	Common::Array<byte> pixels;
	for (int y = 0; y < surface->h; y++) {
		const byte *row = (const byte *)surface->getBasePtr(0, y);
		for (int x = 0; x < surface->w * (int)surface->format.bytesPerPixel; x++)
			pixels.push_back(row[x]);
	}

	Common::MemoryReadStream bytes(pixels.data(), pixels.size());
	return Common::computeStreamMD5AsString(bytes);
}

} // End of namespace QuickTimeCodecJpegFramesTest

class QuickTimeCodecJpegFramesTestSuite : public CxxTest::TestSuite {
public:
	void test_the_baseline_frame_is_drawn_by_every_release_that_has_the_codec() {
		using namespace QuickTimeCodecJpegFramesTest;
		const Common::Array<byte> stream = baseline(0xC0);
		const Common::String expected = decode(QuickTime::kVersion3_0, stream);
		TS_ASSERT(expected != "none");
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion4_12, stream), expected);
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion5_02, stream), expected);
	}

	void test_the_extended_sequential_frame_is_a_baseline_frame_from_4_1_2_on() {
		using namespace QuickTimeCodecJpegFramesTest;
		const Common::String expected = decode(QuickTime::kVersion4_12, baseline(0xC0));
		const Common::Array<byte> stream = baseline(0xC1);
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion3_0, stream), "none");
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion4_12, stream), expected);
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion5_02, stream), expected);
	}

	void test_the_progressive_frame_is_drawn_from_3_0_on() {
		using namespace QuickTimeCodecJpegFramesTest;
		const Common::String expected = decode(QuickTime::kVersion3_0, baseline(0xC0));
		const Common::Array<byte> stream = progressive();
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion2_12, stream), "none");
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion3_0, stream), expected);
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion4_12, stream), expected);
		TS_ASSERT_EQUALS(decode(QuickTime::kVersion5_02, stream), expected);
	}
};
