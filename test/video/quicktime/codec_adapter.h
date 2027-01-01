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

// The first header of a runner decides what common/forbidden.h allows, and codec_corpus.h reads
// environment variables.
#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "common/array.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/random.h"
#include "common/system.h"
#include "test/system/null_osystem.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/component/negotiation.h"
#include "video/quicktime/display.h"

namespace QuickTimeCodecAdapterTest {

const uint32 kCodecTagCvid = MKTAG('c', 'v', 'i', 'd');
const uint32 kCodecTagRpza = MKTAG('r', 'p', 'z', 'a');
const uint32 kCodecTagRle = MKTAG('r', 'l', 'e', ' ');
const uint32 kCodecTagSmc = MKTAG('s', 'm', 'c', ' ');
const uint32 kCodecTagRaw = MKTAG('r', 'a', 'w', ' ');

/**
 * Reaches the graphics manager of the null OSystem of the tests.
 *
 * Cinepak asks the screen format of the system when it is created.
 */
class CodecGraphicsSlot : public ModularGraphicsBackend {
public:
	static GraphicsManager *&slot(ModularGraphicsBackend *backend) { return backend->*(&CodecGraphicsSlot::_graphicsManager); }
};

/**
 * A decoder of eight by four pixels of one byte that counts its calls.
 *
 * The pixels of row y have the value of the first byte of the sample plus y.
 */
class CodecCountingDecoder : public Image::Codec {
public:
	CodecCountingDecoder() : _calls(0) { _surface.create(8, 4, Graphics::PixelFormat::createFormatCLUT8()); }
	~CodecCountingDecoder() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override {
		_calls++;
		if (stream.size() == 0)
			return nullptr;

		const byte base = stream.readByte();
		for (int y = 0; y < 4; y++)
			memset(_surface.getBasePtr(0, y), base + y, 8);

		return &_surface;
	}

	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat::createFormatCLUT8(); }

	int calls() const { return _calls; }

private:
	Graphics::Surface _surface;
	int _calls;
};

/**
 * A release of the legacy engine.
 *
 * It has the built-in decompressors registered.
 */
struct CodecRelease {
	QuickTime::Version version;
	QuickTimeLegacy::ComponentManager manager;

	CodecRelease(QuickTime::Version version) : version(version), manager(version) {
		QuickTime::registerBuiltinCodecs(manager, version);
	}

	QuickTime::ComponentInstance *open(uint32 tag) {
		const QuickTime::ComponentDescription looking(MKTAG('d', 'c', 'm', 'p'), tag, 0);
		return manager.open(manager.findNext(0, looking));
	}
};

/**
 * One sample description opened for decoding.
 *
 * The negotiation is done for the output type asked for.
 */
struct CodecSequence {
	CodecRelease &release;
	QuickTime::ComponentInstance *instance;
	QuickTime::DecompressRequest request;
	QuickTime::CodecCapabilities capabilities;
	QuickTime::Matrix matrix;

	CodecSequence(CodecRelease &r, uint32 tag, uint16 width, uint16 height, uint16 depth, QuickTime::OutputType outputType, int scale = 1,
			uint8 bitmapType = QuickTime::kBitmapRgb555)
		: release(r), instance(r.open(tag)) {
		memset(&matrix, 0, sizeof(matrix));
		matrix.m[0][0] = matrix.m[1][1] = scale == 2 ? 0x20000 : (scale == 4 ? 0x8000 : 0x10000);
		matrix.m[2][2] = 0x40000000;
		request.width = width;
		request.height = height;
		request.depth = depth;
		request.outputType = outputType;
		request.bitmapType = bitmapType;
		request.stopRow = height;
		request.matrix = scale == 1 ? 0 : &matrix;
		QuickTime::callPreDecompress(release.manager, instance, request, capabilities);
	}

	~CodecSequence() { release.manager.close(instance); }

	QuickTime::ComponentResult decode(const Common::Array<byte> &sample, Graphics::Surface *destination, QuickTime::FrameConverter *converter = 0) {
		QuickTime::DecompressRequest call = request;
		call.compressed = sample.data();
		call.compressedSize = sample.size();
		call.destination = destination;
		call.converter = converter;
		call.dither = converter ? converter->ditherTable() : 0;
		return QuickTime::callDecompressBand(release.manager, instance, call);
	}
};

void codecPut16(Common::Array<byte> &data, uint value) {
	data.push_back((byte)(value >> 8));
	data.push_back((byte)value);
}

void codecPut24(Common::Array<byte> &data, uint value) {
	data.push_back((byte)(value >> 16));
	data.push_back((byte)(value >> 8));
	data.push_back((byte)value);
}

void codecPutBytes(Common::Array<byte> &data, const byte *bytes, uint count) {
	for (uint i = 0; i < count; i++)
		data.push_back(bytes[i]);
}

/** Sets the length that these formats start a sample with. */
void codecSetLength24(Common::Array<byte> &data, uint offset) {
	data[offset + 1] = (byte)(data.size() >> 16);
	data[offset + 2] = (byte)(data.size() >> 8);
	data[offset + 3] = (byte)data.size();
}

/**
 * Appends a Cinepak strip: the header, a codebook of one entry, and the vectors
 * of @p blocks blocks that all take that entry.
 */
void codecCinepakStrip(Common::Array<byte> &frame, byte id, uint rows, uint width, int luma, uint blocks) {
	const uint start = frame.size();
	frame.push_back(id);
	codecPut24(frame, 0);
	codecPut16(frame, 0);
	codecPut16(frame, 0);
	codecPut16(frame, rows);
	codecPut16(frame, width);
	if (luma >= 0) {
		// the codebook of the blocks that are drawn with one entry (V1), 0x22 replaces entries, one
		// entry of Y, Y, Y, Y, U, V
		frame.push_back(0x22);
		codecPut24(frame, 10);
		for (int i = 0; i < 4; i++)
			frame.push_back((byte)luma);

		frame.push_back(0);
		frame.push_back(0);
	}

	frame.push_back(0x32); // intra vectors of one codebook (V1 only): an index per block
	codecPut24(frame, 4 + blocks);
	for (uint i = 0; i < blocks; i++)
		frame.push_back(0);

	frame[start + 1] = (byte)((frame.size() - start) >> 16);
	frame[start + 2] = (byte)((frame.size() - start) >> 8);
	frame[start + 3] = (byte)(frame.size() - start);
}

/**
 * Appends a chunk of a Cinepak strip: its id, its size, which counts the
 * header, and its bytes.
 */
void codecCinepakChunk(Common::Array<byte> &chunks, byte id, const byte *bytes, uint count) {
	chunks.push_back(id);
	codecPut24(chunks, 4 + count);
	codecPutBytes(chunks, bytes, count);
}

/**
 * A Cinepak frame of an image of 8 by 8 pixels, with one strip that holds the
 * chunks.
 */
Common::Array<byte> codecCinepakSmallFrame(bool key, const Common::Array<byte> &chunks) {
	Common::Array<byte> frame;
	frame.push_back(key ? 0 : 1);
	codecPut24(frame, 0);
	codecPut16(frame, 8);
	codecPut16(frame, 8);
	codecPut16(frame, 1);
	frame.push_back(key ? 0x10 : 0x11);
	codecPut24(frame, 12 + chunks.size());
	codecPut16(frame, 0);
	codecPut16(frame, 0);
	codecPut16(frame, 8);
	codecPut16(frame, 8);
	codecPutBytes(frame, chunks.data(), chunks.size());
	codecSetLength24(frame, 0);
	return frame;
}

} // End of namespace QuickTimeCodecAdapterTest

class QuickTimeCodecAdapterTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
		_graphics = new NullGraphicsManager();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		_graphics->initSize(16, 16, &format);
		QuickTimeCodecAdapterTest::CodecGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = _graphics;
	}

	void tearDown() {
		QuickTimeCodecAdapterTest::CodecGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = nullptr;
		delete _graphics;
		Common::uninstall_null_g_system();
	}

	void test_bands_are_served_from_one_decode() {
		using namespace QuickTimeCodecAdapterTest;
		CodecCountingDecoder *codec = new CodecCountingDecoder();
		QuickTime::CodecProfile profile = QuickTime::CodecProfile();
		profile.fourcc = MKTAG('t', 'e', 's', 't');
		profile.name = "Test";
		profile.alwaysRaw = true;

		const QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::CodecAdapter adapter(profile, codec, version);

		Graphics::Surface destination;
		destination.create(8, 4, Graphics::PixelFormat::createFormatCLUT8());
		memset(destination.getPixels(), 0xEE, 8 * 4);

		const byte bytes[] = {10};
		Common::MemoryReadStream unused(bytes, 1);
		QuickTime::DecompressRequest request;
		request.compressed = bytes;
		request.compressedSize = 1;
		request.width = 8;
		request.height = 4;
		request.depth = 8;
		request.destination = &destination;

		request.startRow = 0;
		request.stopRow = 2;
		TS_ASSERT_EQUALS(adapter.decompressBand(request), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(codec->calls(), 1);
		TS_ASSERT_EQUALS(*(const byte *)destination.getBasePtr(0, 0), 10);
		TS_ASSERT_EQUALS(*(const byte *)destination.getBasePtr(7, 1), 11);
		TS_ASSERT_EQUALS(*(const byte *)destination.getBasePtr(0, 2), 0xEE);

		// the later bands of the frame do not decode it again
		request.firstBand = false;
		request.startRow = 2;
		request.stopRow = 4;
		TS_ASSERT_EQUALS(adapter.decompressBand(request), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(codec->calls(), 1);
		TS_ASSERT_EQUALS(*(const byte *)destination.getBasePtr(0, 2), 12);
		TS_ASSERT_EQUALS(*(const byte *)destination.getBasePtr(7, 3), 13);

		// a new frame does, and a call without a destination only decodes
		request.firstBand = true;
		request.startRow = 0;
		request.stopRow = 4;
		request.destination = 0;
		TS_ASSERT_EQUALS(adapter.decompressBand(request), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(codec->calls(), 2);
		TS_ASSERT_EQUALS(*(const byte *)destination.getBasePtr(0, 2), 12);
		destination.free();
	}

	void test_invalid_media_keeps_the_frame() {
		using namespace QuickTimeCodecAdapterTest;
		CodecCountingDecoder *codec = new CodecCountingDecoder();
		QuickTime::CodecProfile profile = QuickTime::CodecProfile();
		profile.alwaysRaw = true;
		const QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::CodecAdapter adapter(profile, codec, version);

		Graphics::Surface destination;
		destination.create(8, 4, Graphics::PixelFormat::createFormatCLUT8());

		const byte good[] = {20};
		QuickTime::DecompressRequest request;
		request.compressed = good;
		request.compressedSize = 1;
		request.width = 8;
		request.height = 4;
		request.depth = 8;
		request.stopRow = 4;
		request.destination = &destination;
		TS_ASSERT_EQUALS(adapter.decompressBand(request), QuickTime::kNoErr);

		request.compressedSize = 0;
		TS_ASSERT_EQUALS(adapter.decompressBand(request), QuickTime::kCodecInvalidMedia);
		TS_ASSERT_EQUALS(*(const byte *)destination.getBasePtr(0, 0), 20);

		request.compressed = 0;
		TS_ASSERT_EQUALS(adapter.decompressBand(request), QuickTime::kCodecParamErr);
		destination.free();
	}

	void test_raw_output_in_the_layout_of_the_destination() {
		using namespace QuickTimeCodecAdapterTest;
		CodecRelease release(QuickTime::kVersion2_12);

		// a 2x1 image of red, green, blue: the three bytes of a pixel are in that order
		Common::Array<byte> sample;
		static const byte pixels[] = {255, 128, 0, 1, 2, 3};
		codecPutBytes(sample, pixels, sizeof(pixels));

		CodecSequence sequence(release, kCodecTagRaw, 2, 1, 24, QuickTime::kOutputRaw);
		TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputRaw);
		TS_ASSERT_EQUALS(sequence.capabilities.wantedPixelSize, 24);

		Graphics::Surface rgb;
		rgb.create(2, 1, Graphics::PixelFormat::createFormatRGB24());
		TS_ASSERT_EQUALS(sequence.decode(sample, &rgb), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(memcmp(rgb.getPixels(), pixels, 6), 0);
		rgb.free();

		Graphics::Surface argb;
		argb.create(2, 1, Graphics::PixelFormat::createFormatARGB32());
		TS_ASSERT_EQUALS(sequence.decode(sample, &argb), QuickTime::kNoErr);
		byte a, r, g, b;
		argb.format.colorToARGB(argb.getPixel(0, 0), a, r, g, b);
		TS_ASSERT_EQUALS(a, 255);
		TS_ASSERT_EQUALS(r, 255);
		TS_ASSERT_EQUALS(g, 128);
		TS_ASSERT_EQUALS(b, 0);
		argb.free();

		// the bits that a narrower layout cannot hold are dropped, not rounded
		Graphics::Surface rgb555;
		const Graphics::PixelFormat format555(2, 5, 5, 5, 0, 10, 5, 0, 0);
		rgb555.create(2, 1, format555);
		TS_ASSERT_EQUALS(sequence.decode(sample, &rgb555), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rgb555.getPixel(0, 0), (31u << 10) | (16u << 5));
		rgb555.free();
	}

	// a depth that QuickTime has no layout of rows for draws nothing
	void test_raw_video_of_a_depth_that_does_not_exist_draws_nothing() {
		using namespace QuickTimeCodecAdapterTest;
		CodecRelease release(QuickTime::kVersion2_12);
		CodecSequence sequence(release, kCodecTagRaw, 4, 2, 13, QuickTime::kOutputRaw);

		Graphics::Surface image;
		image.create(4, 2, Graphics::PixelFormat::createFormatCLUT8());
		Common::Array<byte> sample;
		for (int i = 0; i < 16; i++)
			sample.push_back((byte)(i + 1));

		TS_ASSERT_DIFFERS(sequence.decode(sample, &image), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(0, 0), 0);
		image.free();
	}

	// the raw codec takes the words of 16 bit video big endian, copies what fits in the image and
	// keeps the rest of the picture
	void test_raw_sample_that_is_too_long_or_too_short() {
		using namespace QuickTimeCodecAdapterTest;
		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			CodecRelease release(versions[v]);
			CodecSequence sequence(release, kCodecTagRaw, 4, 2, 8, QuickTime::kOutputRaw);

			Graphics::Surface image;
			image.create(4, 2, Graphics::PixelFormat::createFormatCLUT8());

			// rows of 8 bit data are four bytes (four byte aligned); the bytes past the image are
			// not kept
			Common::Array<byte> sample;
			for (int i = 0; i < 8 + 10; i++)
				sample.push_back((byte)(i + 1));

			TS_ASSERT_EQUALS(sequence.decode(sample, &image), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(0, 0), 1);
			TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(3, 1), 8);

			// a short sample leaves the rows that it does not reach as they were
			Common::Array<byte> shortSample;
			for (int i = 0; i < 4; i++)
				shortSample.push_back(0x40);

			TS_ASSERT_EQUALS(sequence.decode(shortSample, &image), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(0, 0), 0x40);
			TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(0, 1), 5);
			image.free();
		}

		CodecRelease release(QuickTime::kVersion2_12);
		CodecSequence sequence(release, kCodecTagRaw, 2, 1, 16, QuickTime::kOutputRaw);
		Graphics::Surface words;
		words.create(2, 1, Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0));
		static const byte data[] = {0x12, 0x34, 0x56, 0x78};
		Common::Array<byte> sample;
		codecPutBytes(sample, data, sizeof(data));
		TS_ASSERT_EQUALS(sequence.decode(sample, &words), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(words.getPixel(0, 0), 0x1234u);
		TS_ASSERT_EQUALS(words.getPixel(1, 0), 0x5678u);
		words.free();
	}

	void test_cinepak_strip_count_changes() {
		using namespace QuickTimeCodecAdapterTest;
		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			CodecRelease release(versions[v]);
			CodecSequence sequence(release, kCodecTagCvid, 8, 8, 24, QuickTime::kOutputRaw);
			TS_ASSERT_EQUALS(sequence.capabilities.wantedPixelSize, 24);

			Graphics::Surface image;
			image.create(8, 8, Graphics::PixelFormat::createFormatRGB24());

			// a key frame of one strip: every block of the image takes the entry of luminance 100
			Common::Array<byte> key;
			key.push_back(0);
			codecPut24(key, 0);
			codecPut16(key, 8);
			codecPut16(key, 8);
			codecPut16(key, 1);
			codecCinepakStrip(key, 0x10, 8, 8, 100, 4);
			codecSetLength24(key, 0);
			TS_ASSERT_EQUALS(sequence.decode(key, &image), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(((const byte *)image.getBasePtr(3, 7))[0], 100);

			// the frame after it has two strips: the first keeps its codebook, the second brings
			// its own
			Common::Array<byte> delta;
			delta.push_back(1);
			codecPut24(delta, 0);
			codecPut16(delta, 8);
			codecPut16(delta, 8);
			codecPut16(delta, 2);
			codecCinepakStrip(delta, 0x11, 4, 8, -1, 2);
			codecCinepakStrip(delta, 0x11, 4, 8, 200, 2);
			codecSetLength24(delta, 0);
			TS_ASSERT_EQUALS(sequence.decode(delta, &image), QuickTime::kNoErr);
			const byte *top = (const byte *)image.getBasePtr(0, 0);
			const byte *bottom = (const byte *)image.getBasePtr(0, 7);
			TS_ASSERT_EQUALS(top[0], 100);
			TS_ASSERT_EQUALS(top[1], 100);
			TS_ASSERT_EQUALS(top[2], 100);
			TS_ASSERT_EQUALS(bottom[0], 200);
			TS_ASSERT_EQUALS(bottom[1], 200);
			TS_ASSERT_EQUALS(bottom[2], 200);

			// four strips are one more than the module takes
			Common::Array<byte> many;
			many.push_back(1);
			codecPut24(many, 0);
			codecPut16(many, 8);
			codecPut16(many, 8);
			codecPut16(many, 4);
			for (int i = 0; i < 4; i++)
				codecCinepakStrip(many, 0x11, 2, 8, -1, 2);

			codecSetLength24(many, 0);
			TS_ASSERT_EQUALS(sequence.decode(many, &image), QuickTime::kCodecInvalidMedia);
			image.free();
		}
	}

	// Apple Video: the four colour blocks are blended the way the module does it, and the raw
	// decoder of 2.12 runs on
	void test_rpza_four_colour_run_defect_of_2_12() {
		using namespace QuickTimeCodecAdapterTest;
		// 8x4: two blocks of a four colour run, white and black only. The last index of the first
		// row of the second block is not 0.
		Common::Array<byte> sample;
		sample.push_back(0xE1);
		codecPut24(sample, 0);
		sample.push_back(0xC1);
		codecPut16(sample, 0x7FFF);
		codecPut16(sample, 0x0000);
		static const byte first[] = {0xC3, 0xFF, 0xFF, 0xFF};
		static const byte second[] = {0x3F, 0xFF, 0xFF, 0xFF};
		codecPutBytes(sample, first, 4);
		codecPutBytes(sample, second, 4);
		codecSetLength24(sample, 0);

		const Graphics::PixelFormat format555(2, 5, 5, 5, 0, 10, 5, 0, 0);
		const uint white = 0x7FFF, black = 0;

		for (int release = 0; release < 3; release++) {
			CodecRelease engine(release == 0 ? QuickTime::kVersion1_1 : (release == 1 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12));
			CodecSequence sequence(engine, kCodecTagRpza, 8, 4, 16, QuickTime::kOutputRaw);
			Graphics::Surface image;
			image.create(8, 4, format555);
			TS_ASSERT_EQUALS(sequence.decode(sample, &image), QuickTime::kNoErr);

			// the picture that the data describes
			TS_ASSERT_EQUALS(image.getPixel(0, 0), white);
			TS_ASSERT_EQUALS(image.getPixel(1, 0), black);
			TS_ASSERT_EQUALS(image.getPixel(3, 0), white);
			TS_ASSERT_EQUALS(image.getPixel(4, 0), black);
			TS_ASSERT_EQUALS(image.getPixel(7, 0), white);
			TS_ASSERT_EQUALS(image.getPixel(7, 3), white);

			// the module of 2.12 goes on with a third block after the run, which lands on the left
			// of the rows below
			for (int y = 1; y < 4; y++)
				TS_ASSERT_EQUALS(image.getPixel(0, y), release == 2 ? black : white);

			image.free();
		}

		// the bitmap of a display is decoded without the defect
		CodecRelease engine(QuickTime::kVersion2_12);
		CodecSequence sequence(engine, kCodecTagRpza, 8, 4, 16, QuickTime::kOutputBitmap);
		TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputBitmap);
		const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(15);
		QuickTime::FrameConverter converter(display, engine.version);
		sequence.request.outputType = QuickTime::kOutputBitmap;
		Graphics::Surface shown;
		shown.create(8, 4, display.format);
		TS_ASSERT_EQUALS(sequence.decode(sample, &shown, &converter), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(shown.getPixel(0, 1), white);
		shown.free();
	}

	// Animation of one bit: a repeated word is written through 32 bit stores in 2.12, so every
	// second word of a run is 0
	void test_rle_one_bit_repeated_words() {
		using namespace QuickTimeCodecAdapterTest;
		// 64x2: the row starts, a run of four words of 0xAA55, the end of the data
		Common::Array<byte> sample;
		codecPut24(sample, 0);
		sample.push_back(0);
		codecPut16(sample, 0);
		static const byte data[] = {0x80, 0xFC, 0xAA, 0x55, 0x80, 0x00};
		codecPutBytes(sample, data, sizeof(data));
		sample[3] = (byte)(sample.size());

		for (int release = 0; release < 3; release++) {
			CodecRelease engine(release == 0 ? QuickTime::kVersion1_1 : (release == 1 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12));
			CodecSequence sequence(engine, kCodecTagRle, 64, 2, 1, QuickTime::kOutputRaw);
			TS_ASSERT_EQUALS(sequence.capabilities.wantedPixelSize, 1);
			TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputRaw);
			TS_ASSERT_EQUALS(sequence.capabilities.flags, 0u);

			Graphics::Surface image;
			image.create(64, 2, Graphics::PixelFormat::createFormatCLUT8());
			TS_ASSERT_EQUALS(sequence.decode(sample, &image), QuickTime::kNoErr);

			// the pixels are the bits of the bytes, the first one of each byte on the left
			for (int x = 0; x < 64; x++) {
				const int byteIndex = x / 8;
				const bool zeroWord = release == 2 && (byteIndex / 2) % 2 == 1;
				const byte value = zeroWord ? 0 : ((byteIndex & 1) ? 0x55 : 0xAA);
				const Common::String what = Common::String::format("release %d, pixel %d", release, x);
				TSM_ASSERT_EQUALS(what.c_str(), *(const byte *)image.getBasePtr(x, 0), (value >> (7 - (x & 7))) & 1);
				TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(x, 1), 0);
			}

			image.free();
		}
	}

	// Animation of two bits: the units are four bytes of sixteen pixels, a repeated unit is written
	// out
	void test_rle_two_bit_runs() {
		using namespace QuickTimeCodecAdapterTest;
		CodecRelease release(QuickTime::kVersion2_12);
		CodecSequence sequence(release, kCodecTagRle, 32, 2, 2, QuickTime::kOutputRaw);

		Common::Array<byte> sample;
		codecPut24(sample, 0);
		sample.push_back(0);
		codecPut16(sample, 0);
		// row 0: a unit repeated twice; row 1: two units of data
		static const byte row0[] = {0x01, 0xFE, 0x1B, 0xE4, 0x1B, 0xE4, 0xFF};
		static const byte row1[] = {0x01, 0x02, 0x00, 0x55, 0xAA, 0xFF, 0xFF, 0xAA, 0x55, 0x00, 0xFF};
		codecPutBytes(sample, row0, sizeof(row0));
		codecPutBytes(sample, row1, sizeof(row1));
		sample[3] = (byte)sample.size();

		Graphics::Surface image;
		image.create(32, 2, Graphics::PixelFormat::createFormatCLUT8());
		TS_ASSERT_EQUALS(sequence.decode(sample, &image), QuickTime::kNoErr);

		// 0x1B is the pixels 0, 1, 2, 3 and 0xE4 the pixels 3, 2, 1, 0
		static const byte unit[] = {0, 1, 2, 3, 3, 2, 1, 0, 0, 1, 2, 3, 3, 2, 1, 0};
		static const byte data[] = {0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0};
		for (int x = 0; x < 32; x++) {
			TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(x, 0), unit[x % 16]);
			TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(x, 1), data[x]);
		}

		image.free();
	}

	// Graphics: the blocks of an image that is not a multiple of four wide do not wrap into the
	// rows below
	void test_smc_blocks_at_the_edge() {
		using namespace QuickTimeCodecAdapterTest;
		CodecRelease release(QuickTime::kVersion2_12);
		CodecSequence sequence(release, kCodecTagSmc, 5, 4, 8, QuickTime::kOutputRaw);

		// two blocks of one colour: 1 and 2
		Common::Array<byte> sample;
		static const byte data[] = {0x00, 0x00, 0x00, 0x08, 0x60, 0x01, 0x60, 0x02};
		codecPutBytes(sample, data, sizeof(data));

		Graphics::Surface image;
		image.create(5, 4, Graphics::PixelFormat::createFormatCLUT8());
		TS_ASSERT_EQUALS(sequence.decode(sample, &image), QuickTime::kNoErr);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(x, y), 1);

			TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(4, y), 2);
		}

		image.free();
	}

	// Graphics of 2.12 refuses raw output of a scaled size, the 16-bit releases decode it
	void test_smc_raw_output_of_a_scaled_size() {
		using namespace QuickTimeCodecAdapterTest;
		static const byte data[] = {0x00, 0x00, 0x00, 0x06, 0x61, 0x07};
		Common::Array<byte> sample;
		codecPutBytes(sample, data, sizeof(data));

		for (int release = 0; release < 3; release++) {
			CodecRelease engine(release == 0 ? QuickTime::kVersion1_1 : (release == 1 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12));
			CodecSequence sequence(engine, kCodecTagSmc, 8, 4, 8, QuickTime::kOutputRaw, 2);
			TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputRaw);

			Graphics::Surface image;
			image.create(8, 4, Graphics::PixelFormat::createFormatCLUT8());
			const QuickTime::ComponentResult result = sequence.decode(sample, &image);
			if (release == 2) {
				TS_ASSERT_EQUALS(result, QuickTime::kCodecConditionErr);
			} else {
				TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
				TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(7, 3), 7);
			}

			image.free();
		}
	}

	void test_bitmap_output_through_the_colour_table() {
		using namespace QuickTimeCodecAdapterTest;
		CodecRelease release(QuickTime::kVersion2_12);
		CodecSequence sequence(release, kCodecTagSmc, 8, 4, 8, QuickTime::kOutputBitmap, 1, QuickTime::kBitmapRgb888);
		TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputBitmap);
		TS_ASSERT_EQUALS(sequence.capabilities.extendWidth, 12);
		TS_ASSERT_EQUALS(sequence.capabilities.extendHeight, 4);

		byte palette[256 * 3];
		memset(palette, 0, sizeof(palette));
		palette[7 * 3] = 200;
		palette[7 * 3 + 1] = 100;
		palette[7 * 3 + 2] = 50;
		sequence.request.palette = palette;
		sequence.request.paletteSize = 256;

		static const byte data[] = {0x00, 0x00, 0x00, 0x06, 0x61, 0x07};
		Common::Array<byte> sample;
		codecPutBytes(sample, data, sizeof(data));

		const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(24);
		QuickTime::FrameConverter converter(display, release.version);
		Graphics::Surface shown;
		shown.create(8, 4, display.format);
		TS_ASSERT_EQUALS(sequence.decode(sample, &shown, &converter), QuickTime::kNoErr);
		byte r, g, b;
		display.format.colorToRGB(shown.getPixel(5, 2), r, g, b);
		TS_ASSERT_EQUALS(r, 200);
		TS_ASSERT_EQUALS(g, 100);
		TS_ASSERT_EQUALS(b, 50);

		// without a converter the display pixels cannot be made
		TS_ASSERT_EQUALS(sequence.decode(sample, &shown, 0), QuickTime::kCodecParamErr);
		shown.free();
	}

	// the codec of a game registered with one call takes part in the negotiation like a built-in
	// one
	void test_registered_codec_of_a_game() {
		using namespace QuickTimeCodecAdapterTest;
		const QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTimeLegacy::ComponentManager manager(version);
		QuickTime::registerBuiltinCodecs(manager, QuickTime::kVersion2_12);

		QuickTime::CodecProfile profile = QuickTime::CodecProfile();
		profile.fourcc = kCodecTagSmc;
		profile.name = "Game Graphics";
		profile.decompressionSpeed = 10;
		profile.alwaysRaw = true;
		profile.wantedPixelSize = 8;
		profile.extendWidth = 8;
		profile.extendHeight = 4;
		profile.componentFlags[1] = 0x2C5C;
		CodecCountingDecoder *codec = new CodecCountingDecoder();
		const QuickTime::ComponentID id = QuickTime::registerImageCodec(manager, version, profile, codec, MKTAG('g', 'a', 'm', 'e'));
		TS_ASSERT(id != 0);

		// two components of the same format: the faster one wins
		TS_ASSERT_EQUALS(manager.count(QuickTime::ComponentDescription(MKTAG('d', 'c', 'm', 'p'), kCodecTagSmc, 0)), 2u);
		QuickTime::DecompressRequest request;
		request.width = 8;
		request.height = 4;
		request.depth = 8;
		request.outputType = QuickTime::kOutputRaw;
		QuickTime::DecompressorChoice choice;
		TS_ASSERT_EQUALS(QuickTime::findBestDecompressor(manager, version, kCodecTagSmc, QuickTime::kBitmapDib, request, choice), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(choice.info.decompressionSpeed, 10);
		TS_ASSERT_EQUALS(choice.component, id);

		const byte bytes[] = {5};
		request.compressed = bytes;
		request.compressedSize = 1;
		request.stopRow = 4;
		Graphics::Surface image;
		image.create(8, 4, Graphics::PixelFormat::createFormatCLUT8());
		request.destination = &image;
		TS_ASSERT_EQUALS(QuickTime::callDecompressBand(manager, choice.instance, request), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(codec->calls(), 1);
		TS_ASSERT_EQUALS(*(const byte *)image.getBasePtr(0, 3), 8);
		manager.close(choice.instance);
		image.free();
	}

	// Animation of 8 bit data on a 24 bit display: 2.12 keeps the first pixel's third byte in the
	// third pixel of a repeated unit
	void test_rle_repeated_unit_on_a_24_bit_display() {
		using namespace QuickTimeCodecAdapterTest;
		byte palette[256 * 3];
		memset(palette, 0, sizeof(palette));
		for (int i = 0; i < 4; i++) {
			palette[(i + 1) * 3] = (byte)(10 * (i + 1));
			palette[(i + 1) * 3 + 1] = (byte)(10 * (i + 1) + 1);
			palette[(i + 1) * 3 + 2] = (byte)(10 * (i + 1) + 2);
		}

		// row 0: a unit of four pixels repeated twice, row 1: two literal units
		Common::Array<byte> sample;
		static const byte header[] = {0, 0, 0, 0, 0, 0};
		static const byte row0[] = {0x01, 0xFE, 1, 2, 3, 4, 0xFF};
		static const byte row1[] = {0x01, 0x02, 1, 2, 3, 4, 4, 3, 2, 1, 0xFF};
		codecPutBytes(sample, header, sizeof(header));
		codecPutBytes(sample, row0, sizeof(row0));
		codecPutBytes(sample, row1, sizeof(row1));
		sample[3] = (byte)sample.size();

		for (int release = 0; release < 3; release++) {
			CodecRelease engine(release == 0 ? QuickTime::kVersion1_1 : (release == 1 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12));
			CodecSequence sequence(engine, kCodecTagRle, 8, 2, 8, QuickTime::kOutputBitmap, 1, QuickTime::kBitmapRgb888);
			TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputBitmap);
			sequence.request.palette = palette;
			sequence.request.paletteSize = 256;

			const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(24);
			QuickTime::FrameConverter converter(display, engine.version);
			Graphics::Surface shown;
			shown.create(8, 2, display.format);
			TS_ASSERT_EQUALS(sequence.decode(sample, &shown, &converter), QuickTime::kNoErr);

			for (int row = 0; row < 2; row++) {
				for (int x = 0; x < 8; x++) {
					byte expected[3];
					const int index = row == 0 ? x % 4 : (x < 4 ? x : 7 - x);
					for (int c = 0; c < 3; c++)
						expected[c] = palette[(index + 1) * 3 + c];

					// the third pixel of every repeated unit: the byte of pixel 0 in place of its
					// own
					if (release == 2 && row == 0 && x % 4 == 2)
						expected[2] = palette[1 * 3 + 2];

					byte r, g, b;
					display.format.colorToRGB(shown.getPixel(x, row), r, g, b);
					const Common::String what = Common::String::format("release %d, row %d, pixel %d", release, row, x);
					TSM_ASSERT_EQUALS(what.c_str(), r, expected[0]);
					TSM_ASSERT_EQUALS(what.c_str(), g, expected[1]);
					TSM_ASSERT_EQUALS(what.c_str(), b, expected[2]);
				}
			}

			shown.free();
		}
	}

	// Apple Video: the blended colours of a four colour block are computed in the pixel format of
	// the display
	void test_rpza_blend_in_the_format_of_the_display() {
		using namespace QuickTimeCodecAdapterTest;
		// one block, white and black: the colours of the block are B, a quarter of the way to A,
		// three quarters, A
		Common::Array<byte> sample;
		static const byte data[] = {0xE1, 0, 0, 12, 0x7F, 0xFF, 0x80, 0x00, 0x1B, 0x1B, 0x1B, 0x1B};
		codecPutBytes(sample, data, sizeof(data));

		CodecRelease engine(QuickTime::kVersion2_12);
		const int expected555[4] = {0, 57, 189, 255};
		const int expected888[4] = {0, 60, 188, 255};

		for (int depth = 0; depth < 2; depth++) {
			const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(depth == 0 ? 15 : 24);
			QuickTime::FrameConverter converter(display, engine.version);
			CodecSequence sequence(engine, kCodecTagRpza, 4, 4, 16, QuickTime::kOutputBitmap, 1,
				depth == 0 ? QuickTime::kBitmapRgb555 : QuickTime::kBitmapRgb888);
			TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputBitmap);

			Graphics::Surface shown;
			shown.create(4, 4, display.format);
			TS_ASSERT_EQUALS(sequence.decode(sample, &shown, &converter), QuickTime::kNoErr);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					byte r, g, b;
					display.format.colorToRGB(shown.getPixel(x, y), r, g, b);
					// 15 bits cannot hold the 8 bit result: compare what the pixel holds
					const int expected = depth == 0 ? ((expected555[x] >> 3) << 3) | ((expected555[x] >> 3) >> 2) : expected888[x];
					const Common::String what = Common::String::format("display of %d bits, pixel %d, %d", depth == 0 ? 15 : 24, x, y);
					TSM_ASSERT_EQUALS(what.c_str(), r, expected);
					TSM_ASSERT_EQUALS(what.c_str(), g, expected);
					TSM_ASSERT_EQUALS(what.c_str(), b, expected);
				}
			}

			shown.free();
		}
	}

	// Apple Video: a colour word of a block or a fill loses its top bit for a display of 256
	// colours, the raw output keeps it
	void test_rpza_top_bit_of_a_colour_word() {
		using namespace QuickTimeCodecAdapterTest;
		CodecRelease engine(QuickTime::kVersion2_12);
		const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(8);
		QuickTime::FrameConverter converter(display, engine.version);
		const QuickTime::DitherTable *table = converter.ditherTable();

		// a colour whose entry is not the same in all four phases
		uint colour = 0;
		for (uint word = 0x0421; word < 0x7FFF; word += 0x0111) {
			if (table->lookup(0, word >> 1) != table->lookup(1, word >> 1) && table->lookup(1, word >> 1) != table->lookup(2, word >> 1) &&
					table->lookup(2, word >> 1) != table->lookup(3, word >> 1)) {
				colour = word;
				break;
			}
		}

		TS_ASSERT(colour != 0);

		// one block of sixteen colours, the sixth with the top bit set
		Common::Array<byte> sample;
		sample.push_back(0xE1);
		codecPut24(sample, 0);
		for (uint i = 0; i < 16; i++)
			codecPut16(sample, i == 5 ? colour | 0x8000 : colour);

		codecSetLength24(sample, 0);

		const Graphics::PixelFormat format555(2, 5, 5, 5, 0, 10, 5, 0, 0);
		CodecSequence raw(engine, kCodecTagRpza, 4, 4, 16, QuickTime::kOutputRaw);
		Graphics::Surface image;
		image.create(4, 4, format555);
		TS_ASSERT_EQUALS(raw.decode(sample, &image), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(image.getPixel(1, 1), colour | 0x8000);
		TS_ASSERT_EQUALS(image.getPixel(0, 0), colour);
		image.free();

		CodecSequence bitmap(engine, kCodecTagRpza, 4, 4, 16, QuickTime::kOutputBitmap, 1, QuickTime::kBitmapIndex8);
		TS_ASSERT_EQUALS((int)bitmap.capabilities.outputType, (int)QuickTime::kOutputBitmap);
		Graphics::Surface shown;
		shown.create(4, 4, display.frameFormat());
		TS_ASSERT_EQUALS(bitmap.decode(sample, &shown, &converter), QuickTime::kNoErr);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(shown.getPixel(x, y), table->lookup(QuickTime::DitherTable::plane(y, x), colour >> 1));
		}

		shown.free();
	}

	// Cinepak of 2.12 writes the picture at half size itself, from the entries of the codebooks: a
	// vector of the smaller codebook is one pixel of the average of the four luminance values of
	// its entry, a vector of the larger codebook one pixel for each
	void test_cinepak_half_size_pictures_come_from_the_codebooks() {
		using namespace QuickTimeCodecAdapterTest;
		// an image of 8 by 8 pixels of four blocks: the first and the last are of the smaller
		// codebook, which has an entry of the luminance 0, 40, 80, 120 (average 60) and one of 200,
		// the others of the larger codebook, which has an entry of 10, 20, 30, 40
		static const byte small[] = {0, 40, 80, 120, 0, 0, 200, 200, 200, 200, 0, 0};
		static const byte large[] = {10, 20, 30, 40, 0, 0};
		static const byte vectors[] = {0x90, 0, 0, 0, 0, 1, 0, 1, 0, 0, 1, 1, 1, 1};
		Common::Array<byte> chunks;
		codecCinepakChunk(chunks, 0x20, small, sizeof(small));
		codecCinepakChunk(chunks, 0x22, large, sizeof(large));
		codecCinepakChunk(chunks, 0x30, vectors, sizeof(vectors));
		const Common::Array<byte> key = codecCinepakSmallFrame(true, chunks);

		// the second frame skips all the blocks but the second, which takes four vectors of the
		// smaller codebook
		static const byte update[] = {0x60, 0, 0, 0, 1, 0, 1, 0};
		Common::Array<byte> changes;
		codecCinepakChunk(changes, 0x31, update, sizeof(update));
		const Common::Array<byte> delta = codecCinepakSmallFrame(false, changes);

		// the luminance of the pixel at x, y of the picture of 4 by 4 pixels, which has no colour
		static const byte grey[4][4] = {{60, 200, 10, 20}, {60, 200, 30, 40}, {10, 20, 200, 200}, {30, 40, 200, 200}};

		CodecRelease engine(QuickTime::kVersion2_12);
		for (int display = 0; display < 3; display++) {
			const QuickTime::DisplayModel model = QuickTime::DisplayModel::forDepth(display == 0 ? 15 : (display == 1 ? 24 : 8));
			const uint8 bitmapType = display == 0 ? QuickTime::kBitmapRgb555 : (display == 1 ? QuickTime::kBitmapRgb888 : QuickTime::kBitmapIndex8);
			QuickTime::FrameConverter converter(model, engine.version);
			CodecSequence sequence(engine, kCodecTagCvid, 8, 8, 24, QuickTime::kOutputBitmap, 4, bitmapType);
			TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputBitmap);

			Graphics::Surface shown;
			shown.create(4, 4, model.frameFormat());
			TS_ASSERT_EQUALS(sequence.decode(key, &shown, &converter), QuickTime::kNoErr);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					const byte level = grey[y][x];
					uint32 expected;
					if (display == 0) {
						expected = (uint32)(level >> 3) * 0x421;
					} else if (display == 1) {
						// the writer of red, green and blue makes the blue of the first pixel of a
						// block of the larger codebook from its second luminance value
						const bool first = (x == 2 && y == 0) || (x == 0 && y == 2);
						expected = model.format.RGBToColor(level, level, first ? 20 : level);
					} else {
						expected = converter.ditherTable()->lookup(QuickTime::DitherTable::plane(y, x), QuickTime::DitherTable::cell(level, level, level));
					}

					const Common::String what = Common::String::format("display %d, pixel %d, %d", display, x, y);
					TSM_ASSERT_EQUALS(what.c_str(), shown.getPixel(x, y), expected);
				}
			}

			if (display == 0) {
				// the blocks that a frame skips stay as they were
				TS_ASSERT_EQUALS(sequence.decode(delta, &shown, &converter), QuickTime::kNoErr);
				static const byte after[4] = {200, 60, 200, 60};
				for (int y = 0; y < 4; y++) {
					for (int x = 0; x < 4; x++) {
						const byte level = x >= 2 && y < 2 ? after[(y << 1) | (x & 1)] : grey[y][x];
						const Common::String what = Common::String::format("second frame, pixel %d, %d", x, y);
						TSM_ASSERT_EQUALS(what.c_str(), shown.getPixel(x, y), (uint32)(level >> 3) * 0x421);
					}
				}
			}

			shown.free();
		}

		// the other releases leave the half size to the display
		for (int release = 0; release < 2; release++) {
			CodecRelease older(release == 0 ? QuickTime::kVersion1_1 : QuickTime::kVersion2_01);
			CodecSequence sequence(older, kCodecTagCvid, 8, 8, 24, QuickTime::kOutputBitmap, 4, QuickTime::kBitmapRgb555);
			TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputRaw);
		}
	}

	// The pictures of half size, which have a decoder of their own, are made from damaged samples
	// or refused as well
	void test_damaged_cinepak_samples_at_half_size() {
		using namespace QuickTimeCodecAdapterTest;
		static const byte small[] = {0, 40, 80, 120, 0, 0, 200, 200, 200, 200, 0, 0};
		static const byte large[] = {10, 20, 30, 40, 0, 0};
		static const byte vectors[] = {0x90, 0, 0, 0, 0, 1, 0, 1, 0, 0, 1, 1, 1, 1};
		static const byte update[] = {0x60, 0, 0, 0, 1, 0, 1, 0};
		Common::Array<byte> chunks, changes;
		codecCinepakChunk(chunks, 0x20, small, sizeof(small));
		codecCinepakChunk(chunks, 0x22, large, sizeof(large));
		codecCinepakChunk(chunks, 0x30, vectors, sizeof(vectors));
		codecCinepakChunk(changes, 0x31, update, sizeof(update));
		const Common::Array<byte> key = codecCinepakSmallFrame(true, chunks);
		const Common::Array<byte> delta = codecCinepakSmallFrame(false, changes);

		Common::RandomSource source("halfdamage");
		CodecRelease engine(QuickTime::kVersion2_12);
		for (int variant = 0; variant < 2; variant++) {
			// an image of a width that is not a multiple of four has blocks that cross the end of a
			// row
			const uint16 width = variant == 0 ? 8 : 5;
			const uint16 height = variant == 0 ? 8 : 7;
			for (int mode = 0; mode < 3; mode++) {
				const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(mode == 0 ? 15 : (mode == 1 ? 24 : 8));
				const uint8 bitmapType = mode == 0 ? QuickTime::kBitmapRgb555 : (mode == 1 ? QuickTime::kBitmapRgb888 : QuickTime::kBitmapIndex8);
				QuickTime::FrameConverter converter(display, engine.version);
				CodecSequence sequence(engine, kCodecTagCvid, width, height, 24, QuickTime::kOutputBitmap, 4, bitmapType);
				TS_ASSERT_EQUALS((int)sequence.capabilities.outputType, (int)QuickTime::kOutputBitmap);

				Graphics::Surface destination;
				destination.create(width + sequence.capabilities.extendWidth, height + sequence.capabilities.extendHeight, display.frameFormat());
				for (int round = 0; round < 600; round++) {
					Common::Array<byte> sample = round % 3 == 0 ? delta : key;
					damage(source, sample);
					const QuickTime::ComponentResult result = sequence.decode(sample, &destination, &converter);
					const Common::String what = Common::String::format("size %dx%d, display %d, round %d", width, height, mode, round);
					TSM_ASSERT(what.c_str(), result == QuickTime::kNoErr || result == QuickTime::kCodecInvalidMedia);
				}

				destination.free();
			}
		}
	}

	// Samples that are damaged in every way the source source finds are decoded or refused, and
	// never take the program down
	void test_damaged_samples() {
		using namespace QuickTimeCodecAdapterTest;
		static const struct {
			uint32 tag;
			uint16 depth;
		} kCodecs[] = {{kCodecTagCvid, 24}, {kCodecTagRpza, 16}, {kCodecTagRle, 8}, {kCodecTagRle, 16}, {kCodecTagRle, 24},
			{kCodecTagRle, 1}, {kCodecTagRle, 4}, {kCodecTagSmc, 8}, {kCodecTagRaw, 8}, {kCodecTagRaw, 24}};

		Common::RandomSource source("codecdamage");
		for (uint c = 0; c < ARRAYSIZE(kCodecs); c++) {
			Common::Array<byte> seed;
			damagedSeed(kCodecs[c].tag, kCodecs[c].depth, seed);

			for (int variant = 0; variant < 4; variant++) {
				// the images of a width that is not a multiple of four have blocks that cross the
				// end of a row
				const int release = variant & 1;
				const uint16 width = variant < 2 ? 16 : 13;
				const uint16 height = variant < 2 ? 8 : 7;
				CodecRelease engine(release == 0 ? QuickTime::kVersion1_1 : QuickTime::kVersion2_12);
				for (int mode = 0; mode < 3; mode++) {
					const QuickTime::OutputType type = mode == 0 ? QuickTime::kOutputRaw : QuickTime::kOutputBitmap;
					const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(mode == 2 ? 24 : 15);
					QuickTime::FrameConverter converter(display, engine.version);
					CodecSequence sequence(engine, kCodecs[c].tag, width, height, kCodecs[c].depth, type, 1,
						mode == 2 ? QuickTime::kBitmapRgb888 : QuickTime::kBitmapRgb555);
					byte palette[256 * 3];
					for (uint i = 0; i < sizeof(palette); i++)
						palette[i] = (byte)(i * 7);

					sequence.request.palette = palette;
					sequence.request.paletteSize = 256;

					Graphics::Surface destination;
					if (sequence.capabilities.outputType == QuickTime::kOutputRaw) {
						Graphics::PixelFormat format = Graphics::PixelFormat::createFormatCLUT8();
						if (sequence.capabilities.wantedPixelSize == 16)
							format = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
						else if (sequence.capabilities.wantedPixelSize == 24)
							format = Graphics::PixelFormat::createFormatRGB24();
						else if (sequence.capabilities.wantedPixelSize == 32)
							format = Graphics::PixelFormat::createFormatARGB32();

						destination.create(width + sequence.capabilities.extendWidth, height + sequence.capabilities.extendHeight, format);
					} else {
						destination.create(width, height, display.format);
					}

					sequence.request.outputType = sequence.capabilities.outputType;
					for (int round = 0; round < 400; round++) {
						Common::Array<byte> sample = seed;
						damage(source, sample);
						const QuickTime::ComponentResult result = sequence.decode(sample, &destination, &converter);
						const Common::String what = Common::String::format("codec %s depth %d, release %d, size %dx%d, mode %d, round %d",
							tag2str(kCodecs[c].tag), kCodecs[c].depth, release, width, height, mode, round);
						TSM_ASSERT(what.c_str(), result == QuickTime::kNoErr || result == QuickTime::kCodecInvalidMedia ||
							result == QuickTime::kCodecParamErr || result == QuickTime::kCodecConditionErr);
					}

					destination.free();
				}
			}
		}
	}

private:
	static void damage(Common::RandomSource &source, Common::Array<byte> &sample) {
		switch (source.getRandomNumber(3)) {
		case 0:
			sample.resize(source.getRandomNumber(sample.size()));
			break;
		case 1:
			for (uint i = source.getRandomNumber(6) + 1; i > 0 && !sample.empty(); i--)
				sample[source.getRandomNumber(sample.size() - 1)] = (byte)source.getRandomNumber(255);

			break;
		case 2: {
			const uint at = sample.empty() ? 0 : source.getRandomNumber(sample.size() - 1);
			for (uint i = source.getRandomNumber(8) + 1; i > 0; i--)
				sample.insert_at(at, (byte)source.getRandomNumber(255));

			break;
		}
		default:
			for (uint i = 0; i < 4 && !sample.empty(); i++)
				sample[source.getRandomNumber(sample.size() - 1)] ^= (byte)(1 << source.getRandomNumber(7));

			break;
		}

		// the first bytes decide most: change them more often
		if (!sample.empty() && source.getRandomNumber(3) == 0)
			sample[source.getRandomNumber(MIN<uint>(sample.size() - 1, 7))] = (byte)source.getRandomNumber(255);
	}

	/** A valid sample of a 16x8 image: the starting point of the damage. */
	static void damagedSeed(uint32 tag, uint16 depth, Common::Array<byte> &seed) {
		using namespace QuickTimeCodecAdapterTest;
		seed.clear();
		if (tag == kCodecTagRpza) {
			static const byte data[] = {
				0xE1, 0, 0, 0,
				0x81, 0xA1, 0x7C, 0x00,                         // two blocks skipped, two of one colour
				0x00, 0x1F, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x1F, // a block of 16 colours
				0x03, 0xE0, 0x03, 0xE0, 0x03, 0xE0, 0x03, 0xE0,
				0x7C, 0x00, 0x7C, 0x00, 0x7C, 0x00, 0x7C, 0x00,
				0x00, 0x1F, 0x03, 0xE0, 0x7C, 0x00, 0x7F, 0xFF,
				0x7F, 0xFF, 0x80, 0x1F, 0x1B, 0xE4, 0x1B, 0xE4, // a block of four colours
				0xC1, 0x7F, 0xFF, 0x00, 0x1F, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B, 0x1B
			};
			codecPutBytes(seed, data, sizeof(data));
			codecSetLength24(seed, 0);
		} else if (tag == kCodecTagRle) {
			static const byte data[] = {0, 0, 0, 0, 0, 0, 0x01, 0xFE, 1, 2, 3, 4, 0x02, 0x03, 0xFF, 0x01, 0x04, 9, 8, 7, 6, 5, 4, 3, 2, 0xFF, 0xFF};
			codecPutBytes(seed, data, sizeof(data));
			seed[3] = (byte)seed.size();
		} else if (tag == kCodecTagSmc) {
			static const byte data[] = {0x00, 0x00, 0x00, 0x20, 0x60, 0x01, 0x61, 0x02, 0x03, 0xA0, 0x00, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
				0xC0, 0x00, 0x11, 0x22, 0x80, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD};
			codecPutBytes(seed, data, sizeof(data));
		} else if (tag == kCodecTagCvid) {
			seed.push_back(0);
			codecPut24(seed, 0);
			codecPut16(seed, 16);
			codecPut16(seed, 8);
			codecPut16(seed, 1);
			codecCinepakStrip(seed, 0x10, 8, 16, 100, 8);
			codecSetLength24(seed, 0);
		} else {
			for (int i = 0; i < 16 * 8 * (depth == 24 ? 3 : 1); i++)
				seed.push_back((byte)(i * 5));
		}
	}

	NullGraphicsManager *_graphics;
};
