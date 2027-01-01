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

#include "test/video/quicktime/modern_icm_support.h"
#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/modern/codec_cinepak.h"
#include "video/quicktime/modern/codec_rpza.h"
#include "video/quicktime/modern/indexed.h"

namespace QuickTimeModernIcmCodecsTest {

using namespace QuickTime;
using namespace QuickTimeModern;
using namespace QuickTimeModernIcmTest;

const OSType kRpza = MKTAG('r', 'p', 'z', 'a');
const OSType kCinepak = MKTAG('c', 'v', 'i', 'd');
const OSType kRaw = MKTAG('r', 'a', 'w', ' ');
const OSType kRle = MKTAG('r', 'l', 'e', ' ');

void icmPut16(Common::Array<byte> &data, uint value) {
	data.push_back((byte)(value >> 8));
	data.push_back((byte)value);
}

void put32(Common::Array<byte> &data, uint32 value) {
	icmPut16(data, value >> 16);
	icmPut16(data, value & 0xFFFF);
}

void put24(Common::Array<byte> &data, uint32 value) {
	data.push_back((byte)(value >> 16));
	data.push_back((byte)(value >> 8));
	data.push_back((byte)value);
}

/**
 * A Cinepak frame of one strip over a picture of 8 by 8 pixels that holds one chunk of vectors: its
 * kind, then the bytes after its header. A sample may have a block of another kind in front of the
 * frame.
 */
Common::Array<byte> cinepakFrame(uint kind, const Common::Array<byte> &chunkData, bool leadingBlock) {
	Common::Array<byte> sample;
	if (leadingBlock) {
		sample.push_back(2);
		put24(sample, 6);
		icmPut16(sample, 0);
	}

	const uint chunkSize = 4 + chunkData.size();
	const uint stripSize = 12 + chunkSize;
	sample.push_back(0);
	put24(sample, 10 + stripSize);
	icmPut16(sample, 8);
	icmPut16(sample, 8);
	icmPut16(sample, 1);
	sample.push_back(0x11);
	put24(sample, stripSize);
	icmPut16(sample, 0);
	icmPut16(sample, 0);
	icmPut16(sample, 8);
	icmPut16(sample, 8);
	sample.push_back((byte)kind);
	put24(sample, chunkSize);
	for (uint i = 0; i < chunkData.size(); i++)
		sample.push_back(chunkData[i]);

	return sample;
}

/**
 * A device of 256 colours with the default table, and a colour whose four
 * dither entries are four different ones.
 */
struct DeviceFixture {
	Version version;
	IndexedDevice device;
	byte red, green, blue;
	uint16 color555;

	explicit DeviceFixture(Version version) : version(version), device(version), red(0), green(0), blue(0), color555(0) {
		DescriptionPalette palette;
		displayPalette(8, palette);
		device.setPalette(8, palette.rgb, palette.colors);

		for (uint r = 0; r < 32; r++) {
			for (uint g = 0; g < 32; g++) {
				for (uint b = 0; b < 32; b++) {
					const uint32 word = device.ditherLookup()[IndexedDevice::cell((byte)(r << 3), (byte)(g << 3), (byte)(b << 3))];
					const uint a = word & 0xFF, c = (word >> 8) & 0xFF, d = (word >> 16) & 0xFF, e = word >> 24;
					if (a != c && a != d && a != e && c != d && c != e && d != e) {
						red = (byte)(r << 3);
						green = (byte)(g << 3);
						blue = (byte)(b << 3);
						color555 = (uint16)((r << 10) | (g << 5) | b);
						return;
					}
				}
			}
		}
	}

	/** The byte of the four dither entries of the colour in a lane. */
	byte entry(uint lane) const {
		return (byte)(device.ditherLookup()[IndexedDevice::cell(red, green, blue)] >> (8 * lane));
	}
};

/**
 * The start of a frame of the Apple Video format; the length is set by
 * finish().
 */
Common::Array<byte> rpzaFrame() {
	Common::Array<byte> data;
	data.push_back(0xE1);
	data.push_back(0);
	data.push_back(0);
	data.push_back(0);
	return data;
}

void finish(Common::Array<byte> &data) {
	data[1] = (byte)(data.size() >> 16);
	data[2] = (byte)(data.size() >> 8);
	data[3] = (byte)data.size();
}

/**
 * The 'matt' atom of a track: a 'kmat' atom with an image description of the
 * given codec and depth and the picture.
 */
Common::Array<byte> matteAtom(OSType codec, uint16 width, uint16 height, uint16 depth, int16 clutId, const Common::Array<byte> &picture, bool withKmat) {
	Common::Array<byte> atom;
	if (withKmat) {
		put32(atom, 12 + 86 + picture.size());
		put32(atom, MKTAG('k', 'm', 'a', 't'));
		put32(atom, 0);
	}

	put32(atom, 86);
	put32(atom, codec);
	for (uint i = 0; i < 6; i++)
		atom.push_back(0);

	icmPut16(atom, 1);
	icmPut16(atom, 0);
	icmPut16(atom, 0);
	put32(atom, 0);
	put32(atom, 0);
	put32(atom, 0);
	icmPut16(atom, width);
	icmPut16(atom, height);
	put32(atom, 0x480000);
	put32(atom, 0x480000);
	put32(atom, picture.size());
	icmPut16(atom, 1);
	for (uint i = 0; i < 32; i++)
		atom.push_back(0);

	icmPut16(atom, depth);
	icmPut16(atom, (uint16)clutId);
	for (uint i = 0; i < picture.size(); i++)
		atom.push_back(picture[i]);

	return atom;
}

struct CodecEnv {
	IcmEnv env;

	CodecEnv(Version version, uint depth, int width, int height) : env(version, depth, width, height) {
		registerModernCodecs(env.components, env.version, env.capabilities);
	}

	DecompressionSequence *begin(Common::ScopedPtr<DecompressionSequence> &sequence, OSType format, uint16 depth) {
		SampleDescription description = fakeDescription((uint16)env.compositor.surface().w, (uint16)env.compositor.surface().h, depth, format);
		description.extensions = extensions;
		_description = description;
		ComponentResult error = kNoErr;
		sequence.reset(env.icm.beginSequence(_description, env.destination(), env.compositor, error));
		return sequence.get();
	}

	SampleDescription _description;
	Common::Array<DescExtension> extensions;   // The atoms that the description of the next sequence carries after its fixed part.
};

/**
 * A decoder that writes one colour of 32 bit pixels, and remembers what it was told about the
 * description. It stands in for the decoder of a format whose stream needs the atoms of the
 * description, which reach it through the adapter.
 */
class RecordingDecoder : public QtCodec {
public:
	RecordingDecoder(uint16 width, uint16 height) {
		_picture.create(width, height, Graphics::PixelFormat::createFormatARGB32());
		for (int y = 0; y < height; y++) {
			for (int x = 0; x < width; x++)
				_picture.setPixel(x, y, _picture.format.ARGBToColor(0xFF, 10, 20, 30));
		}

		made()++;
	}

	~RecordingDecoder() override { _picture.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override {
		frames()++;
		return &_picture;
	}

	Graphics::PixelFormat getPixelFormat() const override { return _picture.format; }

	void setDescriptionExtensions(const byte *extensions, uint32 size) override {
		told().clear();
		for (uint32 i = 0; i < size; i++)
			told().push_back(extensions[i]);

		tellings()++;
		framesWhenTold() = frames();
	}

	static Image::Codec *make(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
		return new RecordingDecoder(width, height);
	}

	// what the decoders that were made so far saw
	static Common::Array<byte> &told() {
		static Common::Array<byte> bytes;
		return bytes;
	}

	static uint &tellings() { return counter(0); }
	static uint &frames() { return counter(1); }
	static uint &framesWhenTold() { return counter(2); }
	static uint &made() { return counter(3); }

	static void forget() {
		told().clear();
		for (uint i = 0; i < 4; i++)
			counter(i) = 0;
	}

private:
	static uint &counter(uint index) {
		static uint counters[4];
		return counters[index];
	}

	Graphics::Surface _picture;
};

} // End of namespace QuickTimeModernIcmCodecsTest

class QuickTimeModernIcmCodecsTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		_world.reset(new QuickTimeModernIcmTest::IcmWorld());
	}

	void tearDown() {
		_world.reset();
	}

	void test_a_raw_picture_of_24_bits_reaches_a_destination_of_32_bits_as_it_is() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion3_0, 32, 4, 2);
		Common::ScopedPtr<DecompressionSequence> sequence;
		DecompressionSequence *raw = codecs.begin(sequence, kRaw, 24);
		TS_ASSERT(raw);
		if (!raw)
			return;

		TS_ASSERT_EQUALS(raw->wants().pixelFormats.size(), 2u);
		TS_ASSERT_EQUALS(raw->wants().pixelFormats[0], (OSType)kPixel24RGB);
		TS_ASSERT_EQUALS(raw->wants().pixelFormats[1], (OSType)kPixel32BGRA);
		TS_ASSERT_EQUALS(raw->path(), DecompressionSequence::kPathDirect);

		byte data[4 * 2 * 3];
		for (uint i = 0; i < sizeof(data); i++)
			data[i] = (byte)(i * 7 + 3);

		FrameOutcome outcome;
		TS_ASSERT_EQUALS(raw->decompressFrame(data, sizeof(data), 0, outcome), kNoErr);
		TS_ASSERT(outcome.drew);
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 4; x++) {
				const byte *pixel = data + (y * 4 + x) * 3;
				TS_ASSERT_EQUALS(pixelAt(codecs.env, x, y), 0xFF000000u | ((uint32)pixel[0] << 16) | ((uint32)pixel[1] << 8) | pixel[2]);
			}
		}
	}

	void test_a_raw_sample_that_is_shorter_than_its_picture_leaves_the_rows_below_as_they_were() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion3_0, 32, 4, 2);
		Common::ScopedPtr<DecompressionSequence> sequence;
		DecompressionSequence *raw = codecs.begin(sequence, kRaw, 24);
		TS_ASSERT(raw);
		if (!raw)
			return;

		byte whole[4 * 2 * 3];
		for (uint i = 0; i < sizeof(whole); i++)
			whole[i] = (byte)(i + 1);

		FrameOutcome outcome;
		TS_ASSERT_EQUALS(raw->decompressFrame(whole, sizeof(whole), 0, outcome), kNoErr);

		// one row of grey: the second row keeps the pixels of the first sample
		byte oneRow[4 * 3];
		memset(oneRow, 0x80, sizeof(oneRow));
		TS_ASSERT_EQUALS(raw->decompressFrame(oneRow, sizeof(oneRow), 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 0), 0xFF808080u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 1), 0xFF000000u | ((uint32)whole[12] << 16) | ((uint32)whole[13] << 8) | whole[14]);
	}

	void test_a_run_of_the_animation_codec_that_passes_the_end_of_its_row_goes_on_in_the_next_row() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion3_0, 32, 4, 2);
		Common::ScopedPtr<DecompressionSequence> sequence;
		DecompressionSequence *rle = codecs.begin(sequence, kRle, 24);
		TS_ASSERT(rle);
		if (!rle)
			return;

		// row 0: leave nothing, repeat one pixel six times (four of the row and two of the next),
		// end of row; row 1: leave two pixels behind (the run of the first row took them), repeat
		// another pixel twice, end of row
		static const byte sample[] = {0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x01, 0xFA, 0x0A, 0x14, 0x1E, 0xFF, 0x03, 0xFE, 0x32, 0x3C, 0x46, 0xFF};
		FrameOutcome outcome;
		TS_ASSERT_EQUALS(rle->decompressFrame(sample, sizeof(sample), 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 3, 0), 0xFF0A141Eu);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 1), 0xFF0A141Eu);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 1, 1), 0xFF0A141Eu);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 2, 1), 0xFF323C46u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 3, 1), 0xFF323C46u);
	}

	void test_a_run_of_the_animation_codec_is_scaled_from_the_whole_pixel_sizes_of_the_rectangles() {
		using namespace QuickTimeModernIcmCodecsTest;
		static const Version versions[] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			IcmEnv env(versions[v], 32, 64, 64);
			registerModernCodecs(env.components, env.version, env.capabilities);

			// a picture of 24 by 24 pixels of 24 bits, the red of a row is the number of the row
			Common::Array<byte> sample;
			sample.push_back(0);
			sample.push_back(0);
			sample.push_back(0);
			sample.push_back(150);
			sample.push_back(0);
			sample.push_back(0);
			for (int row = 0; row < 24; row++) {
				sample.push_back(1);
				sample.push_back(0xE8);
				sample.push_back((byte)(row + 1));
				sample.push_back(10);
				sample.push_back(20);
				sample.push_back(0xFF);
			}

			SampleDescription description = fakeDescription(24, 24, 24, kRle);
			ComponentResult error = kNoErr;
			Common::ScopedPtr<DecompressionSequence> sequence(env.icm.beginSequence(description, env.destination(), env.compositor, error));
			TS_ASSERT(sequence.get() != nullptr);
			if (!sequence)
				continue;

			// the picture is made 1.6105 times as large (the scale of five steps of 1.1) and lands in 39 by 39 pixels: the copy
			// from the picture to the destination goes by the two sizes, 39 over 24 rows of the picture for a step of
			// 40330 of 65536, and not by the scale, which steps by 40691
			QuickTime::Matrix matrix;
			QuickTime::matrixIdentity(matrix);
			matrix.m[0][0] = 105548;
			matrix.m[1][1] = 105548;
			matrix.m[2][0] = 4 << 16;
			matrix.m[2][1] = 4 << 16;
			sequence->setMatrix(matrix);

			FrameOutcome outcome;
			TS_ASSERT_EQUALS(sequence->decompressFrame(sample.data(), sample.size(), 0, outcome), kNoErr);

			static const int expected[39] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 6, 6, 7, 8, 8, 9, 9, 10, 11, 11, 12, 12, 13, 14, 14, 15, 16, 16, 17, 17, 18, 19, 19, 20, 20, 21, 22, 22, 23};
			for (int row = 0; row < 39; row++)
				TS_ASSERT_EQUALS((pixelAt(env, 10, 4 + row) >> 16) & 0xFF, (uint32)(expected[row] + 1));
		}
	}

	void test_a_raw_picture_reaches_a_destination_of_16_bits_through_the_picture_of_the_codec() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion4_12, 15, 4, 2);
		Common::ScopedPtr<DecompressionSequence> sequence;
		DecompressionSequence *raw = codecs.begin(sequence, kRaw, 24);
		TS_ASSERT(raw);
		if (!raw)
			return;

		TS_ASSERT_EQUALS(raw->path(), DecompressionSequence::kPathIntermediate);
		TS_ASSERT_EQUALS(raw->decodeFormat(), (OSType)kPixel24RGB);

		byte data[4 * 2 * 3];
		for (uint i = 0; i < sizeof(data); i++)
			data[i] = (byte)(i * 11 + 5);

		FrameOutcome outcome;
		TS_ASSERT_EQUALS(raw->decompressFrame(data, sizeof(data), 0, outcome), kNoErr);
		TS_ASSERT(outcome.usedImageBuffer);
		const byte *first = data;
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 0), ((uint32)(first[0] >> 3) << 10) | ((uint32)(first[1] >> 3) << 5) | (uint32)(first[2] >> 3));
	}

	void test_apple_video_makes_the_blends_of_a_32_bit_destination_on_eight_bit_channels() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion3_0, 32, 8, 4);
		Common::ScopedPtr<DecompressionSequence> sequence;
		DecompressionSequence *video = codecs.begin(sequence, kRpza, 16);
		TS_ASSERT(video);
		if (!video)
			return;

		TS_ASSERT_EQUALS(video->path(), DecompressionSequence::kPathDirect);
		TS_ASSERT_EQUALS(video->decodeFormat(), (OSType)kPixel32BGRA);

		// a block of one colour, then a block of four with red and green as its ends and the
		// selectors 0 1 2 3 on every row
		Common::Array<byte> data = rpzaFrame();
		data.push_back(0xA0);
		icmPut16(data, 0x7FFF);
		icmPut16(data, 0x7C00);
		icmPut16(data, 0x83E0);
		put32(data, 0x1B1B1B1B);
		finish(data);

		FrameOutcome outcome;
		TS_ASSERT_EQUALS(video->decompressFrame(data.data(), data.size(), 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 0), 0xFFF8F8F8u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 3, 3), 0xFFF8F8F8u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 4, 0), 0xFF00F800u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 5, 0), 0xFF3EBA00u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 6, 1), 0xFFBA3E00u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 7, 3), 0xFFF80000u);
	}

	void test_apple_video_shifts_its_colours_for_a_destination_of_24_bits_and_keeps_them_for_one_of_16() {
		using namespace QuickTimeModernIcmCodecsTest;
		Common::Array<byte> data = rpzaFrame();
		data.push_back(0xA0);
		icmPut16(data, 0x4A52);
		finish(data);

		CodecEnv wide(kVersion4_12, 24, 4, 4);
		Common::ScopedPtr<DecompressionSequence> first;
		DecompressionSequence *video = wide.begin(first, kRpza, 16);
		TS_ASSERT(video);
		if (!video)
			return;

		FrameOutcome outcome;
		TS_ASSERT_EQUALS(video->decompressFrame(data.data(), data.size(), 0, outcome), kNoErr);
		// 0x4A52 is red 18, green 18 and blue 18
		byte red, green, blue;
		const Graphics::Surface &surface = *wide.env.compositor.surface().surfacePtr();
		surface.format.colorToRGB(surface.getPixel(1, 1), red, green, blue);
		TS_ASSERT_EQUALS((uint)red, 144u);
		TS_ASSERT_EQUALS((uint)green, 144u);
		TS_ASSERT_EQUALS((uint)blue, 144u);

		CodecEnv narrow(kVersion4_12, 15, 4, 4);
		Common::ScopedPtr<DecompressionSequence> second;
		video = narrow.begin(second, kRpza, 16);
		TS_ASSERT(video);
		if (!video)
			return;

		TS_ASSERT_EQUALS(video->decompressFrame(data.data(), data.size(), 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(narrow.env, 2, 2), 0x4A52u);
	}

	void test_apple_video_keeps_the_blocks_that_a_sample_skips() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion3_0, 32, 8, 4);
		Common::ScopedPtr<DecompressionSequence> sequence;
		DecompressionSequence *video = codecs.begin(sequence, kRpza, 16);
		TS_ASSERT(video);
		if (!video)
			return;

		Common::Array<byte> first = rpzaFrame();
		first.push_back(0xA1);
		icmPut16(first, 0x03E0);
		finish(first);

		Common::Array<byte> second = rpzaFrame();
		second.push_back(0x80);
		second.push_back(0xA0);
		icmPut16(second, 0x001F);
		finish(second);

		FrameOutcome outcome;
		TS_ASSERT_EQUALS(video->decompressFrame(first.data(), first.size(), 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 0), 0xFF00F800u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 7, 3), 0xFF00F800u);
		TS_ASSERT_EQUALS(video->decompressFrame(second.data(), second.size(), 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 0), 0xFF00F800u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 4, 0), 0xFF0000F8u);
	}

	void test_a_damaged_sample_of_apple_video_is_refused_and_leaves_the_picture() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion3_0, 32, 8, 4);
		Common::ScopedPtr<DecompressionSequence> sequence;
		DecompressionSequence *video = codecs.begin(sequence, kRpza, 16);
		TS_ASSERT(video);
		if (!video)
			return;

		Common::Array<byte> good = rpzaFrame();
		good.push_back(0xA1);
		icmPut16(good, 0x03E0);
		finish(good);
		FrameOutcome outcome;
		TS_ASSERT_EQUALS(video->decompressFrame(good.data(), good.size(), 0, outcome), kNoErr);

		// the second block is missing from this sample, and a short sample has no header
		Common::Array<byte> truncated = rpzaFrame();
		truncated.push_back(0xA0);
		icmPut16(truncated, 0x7FFF);
		finish(truncated);
		TS_ASSERT_EQUALS(video->decompressFrame(truncated.data(), truncated.size(), 0, outcome), kCodecBadDataErr);
		const byte tiny[2] = {0xE1, 0};
		TS_ASSERT_EQUALS(video->decompressFrame(tiny, 2, 0, outcome), kCodecBadDataErr);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 0, 0), 0xFF00F800u);
		TS_ASSERT_EQUALS(pixelAt(codecs.env, 7, 3), 0xFF00F800u);
	}

	void test_the_colours_of_16_bits_are_cut_or_rounded_and_widened_as_cinepak_does() {
		using namespace QuickTimeModern;
		TS_ASSERT_EQUALS(rgb555Truncated(255, 255, 255), 0x7FFFu);
		TS_ASSERT_EQUALS(rgb555Truncated(7, 8, 15), 0x0021u);
		// rounded: the nearest of the 32 levels, with 252 and above reaching 31
		TS_ASSERT_EQUALS(rgb555Rounded(0, 0, 0), 0u);
		TS_ASSERT_EQUALS(rgb555Rounded(3, 4, 12), (0u << 10) | (1u << 5) | 2u);
		TS_ASSERT_EQUALS(rgb555Rounded(251, 252, 255), (31u << 10) | (31u << 5) | 31u);
		TS_ASSERT_EQUALS(rgb555Rounded(250, 244, 100), (31u << 10) | (31u << 5) | 13u);
		// 5-6-5: the red and the blue stay and the green gets its lowest bit again
		TS_ASSERT_EQUALS(rgb565From555(0x7FFF), 0xFFFFu);
		TS_ASSERT_EQUALS(rgb565From555(1u << 5), 0x60u);
		TS_ASSERT_EQUALS(rgb565From555(2u << 5), 4u << 5);
	}

	void test_cinepak_blocks_of_the_delta_kind_with_one_vector_are_found() {
		using namespace QuickTimeModernIcmCodecsTest;
		// four blocks: one vector, not coded, four vectors, one vector; the flags are 10 0 11 10
		// and their indexes follow them
		Common::Array<byte> chunk;
		put32(chunk, 0x9C000000);
		chunk.push_back(7);
		for (uint i = 0; i < 4; i++)
			chunk.push_back((byte)(10 + i));
		chunk.push_back(9);

		for (uint leading = 0; leading < 2; leading++) {
			Common::Array<byte> sample = cinepakFrame(0x31, chunk, leading != 0);
			CinepakBlocks blocks(8, 8);
			blocks.update(sample.data(), sample.size());
			// the left pair of the third row of the first block and of the last one
			TS_ASSERT(blocks.swapsRounding(0, 2));
			TS_ASSERT(blocks.swapsRounding(1, 2));
			TS_ASSERT(blocks.swapsRounding(4, 6));
			TS_ASSERT(blocks.swapsRounding(5, 6));
			// the right pair, the other rows, the block that is not coded and the one of four
			// vectors
			TS_ASSERT(!blocks.swapsRounding(2, 2));
			TS_ASSERT(!blocks.swapsRounding(0, 3));
			TS_ASSERT(!blocks.swapsRounding(0, 1));
			TS_ASSERT(!blocks.swapsRounding(4, 2));
			TS_ASSERT(!blocks.swapsRounding(0, 6));
			TS_ASSERT(!blocks.swapsRounding(-1, 2));
			TS_ASSERT(!blocks.swapsRounding(100, 2));
		}

		// a chunk that every block of draws from the one vector codebook, and one that is not of
		// the delta kind, mark nothing
		Common::Array<byte> intra;
		put32(intra, 0x40000000);
		for (uint i = 0; i < 4; i++)
			intra.push_back(1);

		const uint kinds[2] = {0x30, 0x32};
		for (uint i = 0; i < 2; i++) {
			Common::Array<byte> sample = cinepakFrame(kinds[i], i == 0 ? intra : chunk, false);
			CinepakBlocks blocks(8, 8);
			blocks.update(sample.data(), sample.size());
			for (int y = 0; y < 8; y++) {
				for (int x = 0; x < 8; x++)
					TS_ASSERT(!blocks.swapsRounding(x, y));
			}
		}

		// a sample that ends before the frame does, and one that is too short for a header, mark
		// nothing
		Common::Array<byte> sample = cinepakFrame(0x31, chunk, false);
		sample.resize(sample.size() - 3);
		CinepakBlocks cut(8, 8);
		cut.update(sample.data(), sample.size());
		TS_ASSERT(!cut.swapsRounding(0, 2));
		TS_ASSERT(!cut.swapsRounding(4, 6));
		CinepakBlocks empty(8, 8);
		empty.update(sample.data(), 3);
		TS_ASSERT(!empty.swapsRounding(0, 2));
	}

	void test_the_marks_of_cinepak_blocks_stay_until_a_later_frame_draws_the_block_again() {
		using namespace QuickTimeModernIcmCodecsTest;
		Common::Array<byte> first;
		put32(first, 0x9C000000);
		first.push_back(7);
		for (uint i = 0; i < 4; i++)
			first.push_back((byte)(10 + i));
		first.push_back(9);

		// block 0 is not coded, block 1 is one vector (flags 0 10), block 2 is not coded, block 3
		// is four vectors (11)
		Common::Array<byte> second;
		put32(second, 0x4C000000);
		second.push_back(5);
		for (uint i = 0; i < 4; i++)
			second.push_back((byte)(20 + i));

		CinepakBlocks blocks(8, 8);
		Common::Array<byte> sample = cinepakFrame(0x31, first, false);
		blocks.update(sample.data(), sample.size());
		TS_ASSERT(blocks.swapsRounding(0, 2));
		TS_ASSERT(!blocks.swapsRounding(4, 2));
		TS_ASSERT(blocks.swapsRounding(4, 6));

		sample = cinepakFrame(0x31, second, false);
		blocks.update(sample.data(), sample.size());
		// the first block was left alone, the second now is one vector, the last one was drawn
		// again with four
		TS_ASSERT(blocks.swapsRounding(0, 2));
		TS_ASSERT(blocks.swapsRounding(4, 2));
		TS_ASSERT(!blocks.swapsRounding(4, 6));
	}

	void test_cinepak_offers_the_destination_or_15_bit_words() {
		using namespace QuickTimeModernIcmCodecsTest;
		const uint depths[5] = {32, 24, 15, 4, 8};
		for (uint i = 0; i < 5; i++) {
			CodecEnv codecs(kVersion3_0, depths[i], 8, 8);
			Common::ScopedPtr<DecompressionSequence> sequence;
			DecompressionSequence *video = codecs.begin(sequence, kCinepak, 24);
			TS_ASSERT(video);
			if (!video)
				continue;

			// a frame that is not one: the negotiation happens before the codec reads it
			FrameOutcome outcome;
			const byte data[2] = {0, 0};
			video->decompressFrame(data, 2, 0, outcome);
			const Common::Array<OSType> &formats = video->wants().pixelFormats;
			if (depths[i] == 32 || depths[i] == 24 || depths[i] == 15) {
				// it writes what the destination has
				TS_ASSERT_EQUALS(formats.size(), 1u);
				TS_ASSERT_EQUALS(video->path(), DecompressionSequence::kPathDirect);
			} else {
				// everything else it asks to be given as 15 bit words, then as 32 bit ones
				TS_ASSERT_EQUALS(formats.size(), 2u);
				if (formats.size() == 2) {
					TS_ASSERT_EQUALS(formats[0], (OSType)kPixel16LE555);
					TS_ASSERT_EQUALS(formats[1], (OSType)kPixel32BGRA);
				}

				TS_ASSERT_EQUALS(video->path(), DecompressionSequence::kPathIntermediate);
				TS_ASSERT_EQUALS(video->decodeFormat(), (OSType)kPixel16LE555);
			}
		}
	}

	void test_cinepak_writes_a_device_of_256_colours_itself_only_for_a_dithering_copy_at_normal_accuracy() {
		using namespace QuickTimeModernIcmCodecsTest;
		const byte data[2] = {0, 0};
		FrameOutcome outcome;

		for (uint variant = 0; variant < 3; variant++) {
			CodecEnv codecs(kVersion4_12, 8, 8, 8);
			Common::ScopedPtr<DecompressionSequence> sequence;
			DecompressionSequence *video = codecs.begin(sequence, kCinepak, 24);
			TS_ASSERT(video);
			if (!video)
				continue;

			GraphicsMode mode;
			mode.mode = variant == 1 ? (uint16)kModeSrcCopy : (uint16)kModeDitherCopy;
			video->setTransferMode(mode);
			if (variant == 2)
				video->setAccuracy(768);

			video->decompressFrame(data, 2, 0, outcome);
			const Common::Array<OSType> &formats = video->wants().pixelFormats;
			if (variant == 0) {
				TS_ASSERT_EQUALS(formats.size(), 1u);
				TS_ASSERT_EQUALS(video->path(), DecompressionSequence::kPathDirect);
				TS_ASSERT_EQUALS(video->decodeFormat(), (OSType)kPixel8Indexed);
			} else {
				TS_ASSERT_EQUALS(formats.size(), 2u);
				TS_ASSERT_EQUALS(video->path(), DecompressionSequence::kPathIntermediate);
			}
		}
	}

	void test_apple_video_lists_full_colour_before_8_bits_and_goes_through_a_picture_for_a_size_of_odd_rows() {
		using namespace QuickTimeModernIcmCodecsTest;
		const byte data[2] = {0, 0};
		FrameOutcome outcome;

		CodecEnv indexed(kVersion3_0, 8, 8, 8);
		Common::ScopedPtr<DecompressionSequence> first;
		DecompressionSequence *video = indexed.begin(first, kRpza, 16);
		TS_ASSERT(video);
		if (video) {
			video->decompressFrame(data, 2, 0, outcome);
			const Common::Array<OSType> &formats = video->wants().pixelFormats;
			TS_ASSERT_EQUALS(formats.size(), 4u);
			if (formats.size() == 4) {
				TS_ASSERT_EQUALS(formats[0], (OSType)kPixel32BGRA);
				TS_ASSERT_EQUALS(formats[1], (OSType)kPixel16LE555);
				TS_ASSERT_EQUALS(formats[3], (OSType)kPixel8Indexed);
			}

			// the device is its own format: a frame that goes through the picture of the codec
			// takes full colour
			TS_ASSERT_EQUALS(video->path(), DecompressionSequence::kPathDirect);
			video->decompressFrame(data, 2, kFrameNoScreenUpdate, outcome);
			TS_ASSERT_EQUALS(video->decodeFormat(), (OSType)kPixel8Indexed);
		}

		// the blocks of four pixels stick out of a picture of 9 by 5 pixels: the codec asks for the
		// room, and has no direct path
		CodecEnv odd(kVersion3_0, 32, 9, 5);
		Common::ScopedPtr<DecompressionSequence> second;
		video = odd.begin(second, kRpza, 16);
		TS_ASSERT(video);
		if (video) {
			video->decompressFrame(data, 2, 0, outcome);
			TS_ASSERT_EQUALS(video->wants().extendWidth, 3u);
			TS_ASSERT_EQUALS(video->wants().extendHeight, 3u);
			TS_ASSERT_EQUALS(video->path(), DecompressionSequence::kPathIntermediate);
		}
	}

	void test_apple_video_dithers_the_blocks_for_a_device_of_256_colours_by_their_place() {
		using namespace QuickTimeModernIcmCodecsTest;
		DeviceFixture fixture(kVersion3_0);
		TS_ASSERT(fixture.color555 != 0);

		Graphics::Surface destination;
		destination.create(12, 4, Graphics::PixelFormat::createFormatCLUT8());
		memset(destination.getPixels(), 0xEE, (size_t)destination.pitch * destination.h);

		// three blocks: sixteen colours of the same colour, a block of four colours that are all
		// that colour, and a run of two blocks of it
		Common::Array<byte> sample = rpzaFrame();
		for (uint row = 0; row < 4; row++) {
			icmPut16(sample, fixture.color555);
			icmPut16(sample, fixture.color555);
			icmPut16(sample, fixture.color555);
			icmPut16(sample, fixture.color555);
		}

		icmPut16(sample, fixture.color555);
		icmPut16(sample, fixture.color555 | 0x8000);
		put32(sample, 0xE4E4E4E4);
		sample.push_back(0xA0);
		icmPut16(sample, fixture.color555);
		finish(sample);

		TS_ASSERT(decodeRpzaIndexed(sample.data(), sample.size(), 12, 4, destination, fixture.device));

		// the sixteen colours: every row has the entry of its own, the last row the first one
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS((uint)*(byte *)destination.getBasePtr(x, y), (uint)fixture.entry(3 - y));
		}

		// the four colours: a cycle of sixteen places that goes on from row to row, and starts
		// where the block does in memory
		const byte cycle[16] = {1, 0, 2, 3, 2, 3, 1, 0, 3, 0, 2, 1, 0, 1, 3, 2};
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS((uint)*(byte *)destination.getBasePtr(4 + x, y), (uint)fixture.entry(cycle[(4 + 4 * y + x) & 15]));
		}

		destination.free();
	}

	void test_a_damaged_sample_of_apple_video_leaves_a_device_of_256_colours_as_it_was() {
		using namespace QuickTimeModernIcmCodecsTest;
		DeviceFixture fixture(kVersion3_0);

		Graphics::Surface destination;
		destination.create(8, 4, Graphics::PixelFormat::createFormatCLUT8());
		memset(destination.getPixels(), 0xEE, (size_t)destination.pitch * destination.h);

		// the first block is of one colour, the second one is cut short
		Common::Array<byte> sample = rpzaFrame();
		sample.push_back(0xA0);
		icmPut16(sample, fixture.color555);
		icmPut16(sample, fixture.color555);
		icmPut16(sample, fixture.color555 | 0x8000);
		finish(sample);

		TS_ASSERT(!decodeRpzaIndexed(sample.data(), sample.size(), 8, 4, destination, fixture.device));
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS((uint)*(byte *)destination.getBasePtr(x, y), 0xEEu);
		}

		destination.free();
	}

	void test_cinepak_blocks_write_a_device_of_256_colours_with_the_entries_of_their_kind() {
		using namespace QuickTimeModernIcmCodecsTest;
		DeviceFixture fixture(kVersion3_0);
		TS_ASSERT(fixture.color555 != 0);

		// four blocks of an intra chunk: one vector, four vectors, four vectors, one vector (flags
		// 0 1 1 0)
		Common::Array<byte> chunk;
		put32(chunk, 0x60000000);
		chunk.push_back(1);
		for (uint i = 0; i < 8; i++)
			chunk.push_back((byte)(i + 2));

		chunk.push_back(3);
		Common::Array<byte> sample = cinepakFrame(0x30, chunk, false);
		CinepakBlocks blocks(8, 8);
		blocks.update(sample.data(), sample.size());
		TS_ASSERT_EQUALS(blocks.kindAt(0, 0), CinepakBlocks::kBlockOneVector);
		TS_ASSERT_EQUALS(blocks.kindAt(4, 0), CinepakBlocks::kBlockFourVectors);
		TS_ASSERT_EQUALS(blocks.kindAt(0, 4), CinepakBlocks::kBlockFourVectors);
		TS_ASSERT_EQUALS(blocks.kindAt(7, 7), CinepakBlocks::kBlockOneVector);
		TS_ASSERT_EQUALS(blocks.kindAt(8, 0), CinepakBlocks::kBlockNone);

		Graphics::Surface image;
		image.create(8, 8, Graphics::PixelFormat::createFormatRGB24());
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++)
				image.setPixel(x, y, image.format.RGBToColor(fixture.red, fixture.green, fixture.blue));
		}

		Graphics::Surface destination;
		destination.create(8, 8, Graphics::PixelFormat::createFormatCLUT8());
		blocks.writeIndexed(image, destination, 0, 8, fixture.device);

		const byte oneVector[4][4] = {{3, 2, 1, 0}, {0, 3, 2, 1}, {2, 1, 0, 3}, {1, 0, 3, 2}};
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++) {
				const bool one = (x >> 2) == (y >> 2);
				const uint lane = one ? oneVector[y & 3][x & 3] : (uint)(((y & 1) << 1) | (x & 1));
				TS_ASSERT_EQUALS((uint)*(byte *)destination.getBasePtr(x, y), (uint)fixture.entry(lane));
			}
		}

		image.free();
		destination.free();
	}

	void test_a_matte_is_the_light_of_the_picture_that_it_holds() {
		using namespace QuickTimeModernIcmCodecsTest;
		CodecEnv codecs(kVersion3_0, 32, 4, 2);

		// 8 bit gray raw data: index 0 is white, which is opaque, and 255 is black
		Common::Array<byte> picture;
		const byte indexes[8] = {0, 255, 128, 1, 64, 192, 254, 3};
		for (uint i = 0; i < 8; i++)
			picture.push_back(indexes[i]);

		for (uint kmat = 0; kmat < 2; kmat++) {
			Common::Array<byte> atom = matteAtom(kRaw, 4, 2, 8, 40, picture, kmat != 0);
			Matte matte;
			TS_ASSERT_EQUALS(codecs.env.icm.decodeMatte(atom, matte), kNoErr);
			TS_ASSERT(matte.bounds == Common::Rect(4, 2));
			TS_ASSERT_EQUALS(matte.alpha.size(), 8u);
			if (matte.alpha.size() != 8)
				continue;

			for (uint i = 0; i < 8; i++)
				TS_ASSERT_EQUALS((uint)matte.alpha[i], 255u - indexes[i]);
		}

		// a picture of a codec that does not exist, and a description that is cut short
		Common::Array<byte> unknown = matteAtom(MKTAG('n', 'o', 'n', 'e'), 4, 2, 8, 40, picture, true);
		Matte matte;
		TS_ASSERT_EQUALS(codecs.env.icm.decodeMatte(unknown, matte), kNoCodecErr);
		Common::Array<byte> cut = matteAtom(kRaw, 4, 2, 8, 40, picture, true);
		cut.resize(40);
		TS_ASSERT_EQUALS(codecs.env.icm.decodeMatte(cut, matte), kBadImageDescription);
	}

	void test_sorenson_video_3_is_registered_for_the_release_that_has_it() {
		using namespace QuickTimeModernIcmCodecsTest;
		const OSType svq3 = MKTAG('S', 'V', 'Q', '3');
		const Version versions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			IcmEnv env(versions[i]);
			const uint registered = registerModernCodecs(env.components, env.version, env.capabilities);
			Common::Array<CodecCandidate> list;
			const ComponentResult found = env.icm.buildCandidates(svq3, list);

			if (versions[i] == kVersion5_02) {
				TS_ASSERT_EQUALS(registered, 20u);
				TS_ASSERT_EQUALS(found, kNoErr);
				TS_ASSERT_EQUALS(list.size(), 1u);
			} else {
				// the four spellings of Indeo 3 are there from 4.1.2 on
				TS_ASSERT_EQUALS(registered, versions[i] == kVersion4_12 ? 19u : 15u);
				TS_ASSERT_EQUALS(found, kNoCodecErr);
			}
		}

		// without the capabilities of the release there are the fifteen codecs that every release
		// has
		IcmEnv env(kVersion5_02);
		TS_ASSERT_EQUALS(registerModernCodecs(env.components, env.version), 15u);
	}

	void test_sorenson_video_3_writes_32_bit_pixels_and_is_told_the_atoms_of_the_description() {
		using namespace QuickTimeModernIcmCodecsTest;
		RecordingDecoder::forget();

		const OSType svq3 = MKTAG('S', 'V', 'Q', '3');
		const CodecProfile *profile = findBuiltinProfile(svq3);
		TS_ASSERT(profile);
		if (!profile)
			return;

		IcmEnv env(kVersion5_02, 32, 4, 4);
		TS_ASSERT(registerModernCodec(env.components, env.version, *profile, RecordingDecoder::make, MKTAG('S', 'M', 'I', ' ')));

		SampleDescription description = fakeDescription(4, 4, 24, svq3);
		DescExtension first;
		first.type = MKTAG('S', 'M', 'I', ' ');
		for (uint i = 1; i <= 5; i++)
			first.data.push_back((byte)i);

		DescExtension second;
		second.type = MKTAG('a', 'b', 'c', 'd');
		description.extensions.push_back(first);
		description.extensions.push_back(second);

		ComponentResult error = kNoErr;
		Common::ScopedPtr<DecompressionSequence> sequence(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		// the 32 bit format of the display is the only one the decoder offers, so it draws into the
		// destination
		TS_ASSERT_EQUALS(sequence->wants().pixelFormats.size(), 1u);
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathDirect);

		FrameOutcome outcome;
		const byte data[4] = {1, 2, 3, 4};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 4, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 4, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(env, 2, 1), 0xFF0A141Eu);

		// told once, before the first frame, the atoms as the file has them
		TS_ASSERT_EQUALS(RecordingDecoder::made(), 1u);
		TS_ASSERT_EQUALS(RecordingDecoder::tellings(), 1u);
		TS_ASSERT_EQUALS(RecordingDecoder::framesWhenTold(), 0u);
		TS_ASSERT_EQUALS(RecordingDecoder::frames(), 2u);
		const byte atoms[21] = {0, 0, 0, 13, 'S', 'M', 'I', ' ', 1, 2, 3, 4, 5, 0, 0, 0, 8, 'a', 'b', 'c', 'd'};
		TS_ASSERT_EQUALS(RecordingDecoder::told().size(), 21u);
		if (RecordingDecoder::told().size() == 21)
			TS_ASSERT_EQUALS(memcmp(RecordingDecoder::told().data(), atoms, 21), 0);
	}

	void test_sorenson_video_3_reaches_a_destination_that_is_not_the_32_bit_one_through_its_own_picture() {
		using namespace QuickTimeModernIcmCodecsTest;
		RecordingDecoder::forget();

		const OSType svq3 = MKTAG('S', 'V', 'Q', '3');
		const CodecProfile *profile = findBuiltinProfile(svq3);
		TS_ASSERT(profile);
		if (!profile)
			return;

		IcmEnv env(kVersion5_02, 15, 4, 4);
		TS_ASSERT(registerModernCodec(env.components, env.version, *profile, RecordingDecoder::make, MKTAG('S', 'M', 'I', ' ')));

		SampleDescription description = fakeDescription(4, 4, 24, svq3);
		ComponentResult error = kNoErr;
		Common::ScopedPtr<DecompressionSequence> sequence(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathIntermediate);
		TS_ASSERT_EQUALS(sequence->decodeFormat(), (OSType)kPixel32BGRA);

		FrameOutcome outcome;
		const byte data[4] = {1, 2, 3, 4};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 4, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(env, 1, 1), ((uint32)(10 >> 3) << 10) | ((uint32)(20 >> 3) << 5) | (uint32)(30 >> 3));
		// no atoms: nothing to tell
		TS_ASSERT_EQUALS(RecordingDecoder::tellings(), 0u);
	}

	void test_the_display_colour_tables_are_the_default_ones_with_white_first() {
		using namespace QuickTimeModernIcmCodecsTest;
		DescriptionPalette table;
		TS_ASSERT(displayPalette(1, table));
		TS_ASSERT_EQUALS(table.colors, 2u);
		TS_ASSERT_EQUALS((uint)table.rgb[0], 255u);
		TS_ASSERT_EQUALS((uint)table.rgb[3], 0u);

		// four greys: the second one is 172 and not 170, the way the default table of two bits has
		// it
		TS_ASSERT(displayPalette(2, table));
		TS_ASSERT_EQUALS(table.colors, 4u);
		TS_ASSERT_EQUALS((uint)table.rgb[3], 172u);
		TS_ASSERT_EQUALS((uint)table.rgb[6], 85u);

		// sixteen colours: white, then the yellow of the Macintosh, and black last
		TS_ASSERT(displayPalette(4, table));
		TS_ASSERT_EQUALS(table.colors, 16u);
		TS_ASSERT_EQUALS((uint)table.rgb[3], 0xFCu);
		TS_ASSERT_EQUALS((uint)table.rgb[4], 0xF3u);
		TS_ASSERT_EQUALS((uint)table.rgb[15 * 3], 0u);

		TS_ASSERT(displayPalette(8, table));
		TS_ASSERT_EQUALS(table.colors, 256u);
		TS_ASSERT_EQUALS((uint)table.rgb[0], 255u);
		TS_ASSERT_EQUALS((uint)table.rgb[255 * 3 + 1], 0u);

		TS_ASSERT(!displayPalette(16, table));
		TS_ASSERT(!displayPalette(3, table));
	}

	void test_the_format_lists_of_a_depth_start_with_the_preferred_format() {
		using namespace QuickTimeModernIcmCodecsTest;
		Common::Array<OSType> list;
		buildRgbFormatList(32, 0, list);
		TS_ASSERT_EQUALS(list.size(), 4u);
		TS_ASSERT_EQUALS(list[0], (OSType)kPixel32BGRA);

		list.clear();
		buildRgbFormatList(32, kPixel32RGBA, list);
		TS_ASSERT_EQUALS(list.size(), 4u);
		TS_ASSERT_EQUALS(list[0], (OSType)kPixel32RGBA);
		TS_ASSERT_EQUALS(list[1], (OSType)kPixel32BGRA);

		list.clear();
		buildRgbFormatList(16, kPixel16LE565, list);
		TS_ASSERT_EQUALS(list.size(), 3u);
		TS_ASSERT_EQUALS(list[0], (OSType)kPixel16LE565);
		TS_ASSERT_EQUALS(list[1], (OSType)kPixel16LE555);

		list.clear();
		buildRgbFormatList(24, kPixel24BGR, list);
		TS_ASSERT_EQUALS(list.size(), 2u);
		TS_ASSERT_EQUALS(list[1], (OSType)kPixel24RGB);

		list.clear();
		buildRgbFormatList(8, 0, list);
		TS_ASSERT_EQUALS(list.size(), 1u);
		TS_ASSERT_EQUALS(list[0], (OSType)kPixel8Indexed);
	}

	void test_the_colour_table_of_the_data_follows_the_format_the_codec_writes() {
		using namespace QuickTimeModernIcmCodecsTest;
		SampleDescription grey = fakeDescription(4, 4, 34, kRaw);
		DescriptionPalette plain;
		DescriptionPalette greyscale;
		// the plain two bit format has the table of two bits: light grey is 172 there and 170 in
		// the grey table
		TS_ASSERT(layerPalette(grey, kPixel2Indexed, plain));
		TS_ASSERT(layerPalette(grey, kPixel2Gray, greyscale));
		TS_ASSERT_EQUALS((uint)plain.rgb[3], 172u);
		TS_ASSERT_EQUALS((uint)greyscale.rgb[3], 170u);

		// a table of its own is the table in whatever format the data is
		SampleDescription own = fakeDescription(4, 4, 2, kRaw);
		own.video.clutId = 0;
		own.video.hasColorTable = true;
		for (uint i = 0; i < 4; i++) {
			ColorTableEntry entry;
			entry.value = (uint16)i;
			entry.red = (uint16)(i * 0x1100);
			entry.green = (uint16)(i * 0x2200);
			entry.blue = (uint16)(i * 0x3300);
			own.video.colorTable.entries.push_back(entry);
		}

		DescriptionPalette table;
		TS_ASSERT(layerPalette(own, kPixel2Indexed, table));
		TS_ASSERT_EQUALS(table.colors, 4u);
		TS_ASSERT_EQUALS((uint)table.rgb[3 * 2], 0x22u);
		TS_ASSERT_EQUALS((uint)table.rgb[3 * 3 + 2], 0x99u);
	}

private:
	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};
