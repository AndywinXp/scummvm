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
#include "common/md5.h"
#include "common/memstream.h"
#include "common/util.h"
#include "graphics/surface.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component/legacy_manager.h"

namespace QuickTimeCodec2Yvu9 {

const uint32 kTagYvu9 = MKTAG('Y', 'V', 'U', '9');
const int kBadFrameError = -8972;
const int kBadDataError = -8960;

/**
 * What PreDecompress of Indeo Raw answered in the original QuickTime engine.
 *
 * Every row is one question: a description of the size of the table, a display that asked for the
 * bitmap type, and a matrix of the given scale (1, 2, or 4 for half size). The answer is the output
 * type, the pixel size and the extends. QuickTime 1.1 has no rows of a scale other than 1: the tool
 * that collected the rows does not apply the matrix for that release.
 */
struct ExpectedRow {
	uint16 release;
	uint8 display;
	uint8 scale;
	uint8 bitmapType;
	uint8 outputType;
	uint8 wanted;
	uint8 extendWidth;
	uint8 extendHeight;
};

const ExpectedRow kRows160x120[] = {
	{1, 1, 1, 2, 1, 24, 9, 4},
	{1, 2, 1, 1, 1, 24, 9, 4},
	{1, 4, 1, 3, 1, 24, 9, 4},
	{1, 8, 1, 5, 2, 8, 0, 4},
	{1, 16, 1, 6, 2, 16, 0, 4},
	{1, 24, 1, 9, 1, 24, 9, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 1, 1, 2, 1, 24, 9, 4},
	{2, 1, 2, 2, 1, 24, 9, 4},
	{2, 1, 4, 2, 1, 24, 9, 4},
	{2, 2, 1, 1, 1, 24, 9, 4},
	{2, 2, 2, 1, 1, 24, 9, 4},
	{2, 2, 4, 1, 1, 24, 9, 4},
	{2, 4, 1, 3, 1, 24, 9, 4},
	{2, 4, 2, 3, 1, 24, 9, 4},
	{2, 4, 4, 3, 1, 24, 9, 4},
	{2, 8, 4, 5, 1, 24, 9, 4},
	{2, 16, 1, 6, 2, 16, 0, 4},
	{2, 16, 2, 6, 2, 16, 0, 8},
	{2, 16, 4, 6, 1, 24, 9, 4},
	{2, 24, 1, 9, 1, 24, 9, 4},
	{2, 24, 2, 9, 1, 24, 9, 4},
	{2, 24, 4, 9, 1, 24, 9, 4},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{2, 32, 4, 1, 1, 24, 9, 4},
};

const ExpectedRow kRows161x121[] = {
	{1, 16, 1, 6, 1, 24, 9, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 16, 1, 6, 1, 24, 9, 4},
	{2, 16, 2, 6, 1, 24, 9, 4},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
};

const ExpectedRow kRows320x240[] = {
	{1, 1, 1, 2, 1, 24, 9, 4},
	{1, 2, 1, 1, 1, 24, 9, 4},
	{1, 4, 1, 3, 1, 24, 9, 4},
	{1, 8, 1, 5, 2, 8, 0, 4},
	{1, 16, 1, 6, 2, 16, 0, 4},
	{1, 24, 1, 9, 1, 24, 9, 4},
	{1, 32, 1, 1, 1, 24, 9, 4},
	{2, 1, 1, 2, 1, 24, 9, 4},
	{2, 1, 2, 2, 1, 24, 9, 4},
	{2, 1, 4, 2, 1, 24, 9, 4},
	{2, 2, 1, 1, 1, 24, 9, 4},
	{2, 2, 2, 1, 1, 24, 9, 4},
	{2, 2, 4, 1, 1, 24, 9, 4},
	{2, 4, 1, 3, 1, 24, 9, 4},
	{2, 4, 2, 3, 1, 24, 9, 4},
	{2, 4, 4, 3, 1, 24, 9, 4},
	{2, 8, 4, 5, 1, 24, 9, 4},
	{2, 16, 1, 6, 2, 16, 0, 4},
	{2, 16, 2, 6, 2, 16, 0, 8},
	{2, 16, 4, 6, 1, 24, 9, 4},
	{2, 24, 1, 9, 1, 24, 9, 4},
	{2, 24, 2, 9, 1, 24, 9, 4},
	{2, 24, 4, 9, 1, 24, 9, 4},
	{2, 32, 1, 1, 1, 24, 9, 4},
	{2, 32, 2, 1, 1, 24, 9, 4},
	{2, 32, 4, 1, 1, 24, 9, 4},
};

QuickTime::Version versionOf(int release) {
	return release == 1 ? QuickTime::kVersion1_1 : (release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12);
}

QuickTime::Matrix scaleMatrix(int scale) {
	QuickTime::Matrix matrix;
	memset(&matrix, 0, sizeof(matrix));
	matrix.m[0][0] = matrix.m[1][1] = scale == 2 ? 0x20000 : (scale == 4 ? 0x8000 : 0x10000);
	matrix.m[2][2] = 0x40000000;
	return matrix;
}

/**
 * A release of the legacy engine with the built-in decompressors registered.
 */
struct Release {
	QuickTime::Version version;
	QuickTimeLegacy::ComponentManager manager;

	explicit Release(QuickTime::Version version) : version(version), manager(version) {
		QuickTime::registerIndeoJpegCodecs(manager, version);
	}

	QuickTime::ComponentInstance *open(uint32 tag) {
		const QuickTime::ComponentDescription looking(MKTAG('d', 'c', 'm', 'p'), tag, 0);
		return manager.open(manager.findNext(0, looking));
	}
};

/**
 * The planes of a frame of Indeo Raw: luma, then V, then U at a fourth of the size each way.
 *
 * The values come from a formula, so the frame needs no data file. The md5 sums below are those of
 * the pictures that the original engine showed for the same planes.
 */
Common::Array<byte> makeFrame(uint width, uint height, int frame) {
	Common::Array<byte> data;
	for (uint y = 0; y < height; y++) {
		for (uint x = 0; x < width; x++)
			data.push_back((byte)(x * 5 + y * 3 + frame * 40));
	}

	for (uint j = 0; j < height / 4; j++) {
		for (uint i = 0; i < width / 4; i++)
			data.push_back((byte)(i * 40 + j * 13 + 20 + frame * 31));
	}

	for (uint j = 0; j < height / 4; j++) {
		for (uint i = 0; i < width / 4; i++)
			data.push_back((byte)(i * 9 + j * 70 + 90 + frame * 17));
	}

	return data;
}

/**
 * One sample description of a movie: what the player keeps between the frames.
 *
 * It negotiates the way the player does and gives the picture of the last frame as the md5 sum of
 * the red, green and blue samples.
 */
class Session {
public:
	Session(Release &release, uint16 width, uint16 height, QuickTime::OutputType outputType, uint8 bitmapType, int scale = 1) : _release(release),
			_instance(release.open(kTagYvu9)), _width(width), _height(height), _scale(scale), _result(QuickTime::kNoErr), _frames(0) {
		if (!_instance) {
			_result = QuickTime::kCodecParamErr;
			return;
		}

		_matrix = scaleMatrix(scale);
		_query.width = width;
		_query.height = height;
		_query.depth = 24;
		_query.sourceRect = Common::Rect(width, height);
		_query.destRect = Common::Rect(width * scale, height * scale);
		_query.bitmapType = bitmapType;
		_query.outputType = outputType;
		_query.matrix = scale == 1 ? nullptr : &_matrix;
		_result = QuickTime::callPreDecompress(_release.manager, _instance, _query, _capabilities);
		const Graphics::PixelFormat format = _capabilities.outputType == QuickTime::kOutputRaw ? Graphics::PixelFormat::createFormatRGB24() :
			Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
		const int factor = _capabilities.outputType == QuickTime::kOutputRaw ? 1 : scale;
		_surface.create(width * factor + _capabilities.extendWidth, height * factor + _capabilities.extendHeight, format);
	}

	~Session() {
		_surface.free();
		if (_instance)
			_release.manager.close(_instance);
	}

	QuickTime::ComponentResult negotiated() const { return _result; }
	const QuickTime::CodecCapabilities &capabilities() const { return _capabilities; }

	QuickTime::ComponentResult decode(const byte *data, uint32 size) {
		QuickTime::DecompressRequest request = _query;
		request.compressed = data;
		request.compressedSize = size;
		request.frameNumber = ++_frames;
		request.stopRow = _height;
		request.outputType = _capabilities.outputType;
		request.destination = &_surface;
		return QuickTime::callDecompressBand(_release.manager, _instance, request);
	}

	/**
	 * The red, green and blue samples of the image as the codec wrote it (twice
	 * the size for a bitmap of the double scale).
	 */
	Common::Array<byte> samples() const {
		const uint factor = _capabilities.outputType == QuickTime::kOutputRaw ? 1 : _scale;
		Common::Array<byte> rgb;
		for (uint y = 0; y < _height * factor; y++) {
			for (uint x = 0; x < _width * factor; x++) {
				byte r, g, b;
				if (_capabilities.outputType == QuickTime::kOutputRaw) {
					const byte *p = (const byte *)_surface.getBasePtr(x, y);
					r = p[0];
					g = p[1];
					b = p[2];
				} else {
					_surface.format.colorToRGB(*(const uint16 *)_surface.getBasePtr(x, y), r, g, b);
				}

				rgb.push_back(r);
				rgb.push_back(g);
				rgb.push_back(b);
			}
		}

		return rgb;
	}

	Common::String picture() const {
		const Common::Array<byte> rgb = samples();
		Common::MemoryReadStream stream(rgb.data(), rgb.size());
		return Common::computeStreamMD5AsString(stream);
	}

private:
	Release &_release;
	QuickTime::ComponentInstance *_instance;
	uint16 _width;
	uint16 _height;
	int _scale;
	QuickTime::ComponentResult _result;
	QuickTime::Matrix _matrix;
	QuickTime::DecompressRequest _query;
	QuickTime::CodecCapabilities _capabilities;
	Graphics::Surface _surface;
	int _frames;
};

} // End of namespace QuickTimeCodec2Yvu9

class QuickTimeCodec2Yvu9TestSuite : public CxxTest::TestSuite {
public:
	void test_registered_in_the_first_two_releases() {
		using namespace QuickTimeCodec2Yvu9;
		static const int kReleases[] = {1, 2, 212};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			QuickTime::ComponentInstance *instance = engine.open(kTagYvu9);
			TSM_ASSERT_EQUALS("component of the release", instance != nullptr, kReleases[r] != 212);
			if (instance)
				engine.manager.close(instance);
		}
	}

	void test_the_decompressors_of_a_release_are_counted() {
		using namespace QuickTimeCodec2Yvu9;
		// Photo-JPEG, the four spellings of Indeo 3, and the raw Indeo of the first two releases
		static const struct {
			QuickTime::Version version;
			uint registered;
		} kCounts[] = {
			{QuickTime::kVersion1_1, 6}, {QuickTime::kVersion2_01, 6}, {QuickTime::kVersion2_12, 5}, {QuickTime::kVersion3_0, 0}
		};

		for (uint i = 0; i < ARRAYSIZE(kCounts); i++) {
			const QuickTime::Version version = kCounts[i].version;
			QuickTimeLegacy::ComponentManager manager(version);
			TS_ASSERT_EQUALS(QuickTime::registerIndeoJpegCodecs(manager, kCounts[i].version), kCounts[i].registered);
		}
	}

	void test_codec_information() {
		using namespace QuickTime;
		using namespace QuickTimeCodec2Yvu9;
		static const int kReleases[] = {1, 2};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			ComponentInstance *instance = engine.open(kTagYvu9);
			TS_ASSERT(instance != nullptr);
			if (!instance)
				continue;

			CodecInfo info;
			TS_ASSERT_EQUALS(callGetCodecInfo(engine.manager, instance, info), kNoErr);
			TS_ASSERT_EQUALS(info.typeName, "Intel Indeo(TM) Video Raw R1.1");
			TS_ASSERT_EQUALS(info.version, 1);
			TS_ASSERT_EQUALS(info.vendor, MKTAG('i', 'n', 't', 'l'));
			TS_ASSERT_EQUALS(info.revisionLevel, 0x100A);
			TS_ASSERT_EQUALS(info.decompressFlags, 0x0C5Cu);
			TS_ASSERT_EQUALS(info.formatFlags, 0x2038u);
			TS_ASSERT_EQUALS(info.decompressionSpeed, 124);
			engine.manager.close(instance);
		}
	}

	void test_negotiation_of_the_original() {
		using namespace QuickTimeCodec2Yvu9;
		checkRows(kRows160x120, ARRAYSIZE(kRows160x120), 160, 120);
		checkRows(kRows161x121, ARRAYSIZE(kRows161x121), 161, 121);
		checkRows(kRows320x240, ARRAYSIZE(kRows320x240), 320, 240);
	}

	void test_a_band_is_the_whole_image() {
		using namespace QuickTimeCodec2Yvu9;
		Release engine(versionOf(1));
		Session session(engine, 160, 120, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
		TS_ASSERT_EQUALS(session.negotiated(), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.capabilities().bandMinimum, 120);
		TS_ASSERT_EQUALS(session.capabilities().bandIncrement, 120);
		TS_ASSERT_EQUALS(session.capabilities().flags, 0u);
	}

	void test_sizes_that_the_module_cannot_do() {
		using namespace QuickTimeCodec2Yvu9;
		static const uint16 kSizes[][2] = {{12, 12}, {16, 12}, {12, 16}, {644, 480}, {640, 484}, {1000, 100}, {100, 1000}, {0, 0}};
		for (uint i = 0; i < ARRAYSIZE(kSizes); i++) {
			Release engine(versionOf(1));
			QuickTime::ComponentInstance *instance = engine.open(kTagYvu9);
			QuickTime::DecompressRequest request;
			request.width = kSizes[i][0];
			request.height = kSizes[i][1];
			request.depth = 24;
			request.sourceRect = Common::Rect(request.width, request.height);
			request.bitmapType = QuickTime::kBitmapRgb555;
			request.outputType = QuickTime::kOutputBitmap;
			QuickTime::CodecCapabilities capabilities;
			TSM_ASSERT_EQUALS("size", QuickTime::callPreDecompress(engine.manager, instance, request, capabilities), kBadFrameError);
			engine.manager.close(instance);
		}

		// the smallest and the largest sizes that it does
		static const uint16 kEdges[][2] = {{16, 16}, {640, 480}, {16, 480}, {640, 16}};
		for (uint i = 0; i < ARRAYSIZE(kEdges); i++) {
			Release engine(versionOf(1));
			Session session(engine, kEdges[i][0], kEdges[i][1], QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555);
			TSM_ASSERT_EQUALS("edge", session.negotiated(), QuickTime::kNoErr);
		}
	}

	void test_pictures_of_the_original() {
		using namespace QuickTimeCodec2Yvu9;
		static const struct {
			uint16 width;
			uint16 height;
			uint16 paddedWidth;
			uint16 paddedHeight;
			const char *first;
			const char *second;
			const char *bitmap;
		} kPictures[] = {
			{32, 32, 32, 32, "850b8ec147b30f734186307280a34363", "d238910947c854499f5ce5db3c8f2ac3", "94777011f339de967a72e3aaed1e8527"},
			{48, 36, 48, 36, "38f3dabc6296f8438c96730bf4ed9523", "87fd41a2d047d63e70e5b7421469a86c", "4e930518b7f1f1ad94083045ec13238b"},
			{200, 40, 200, 40, "2f9c2dfcf68c8823173d0a99ea00d8c0", "d88e1816d3c681c2988bf327e9784c5c", "45a5ef4e926f43ad3d4a54817a593abd"},
			{34, 30, 36, 32, "2bb968e2d290d9d406aadef35e769bc2", "fffd71103c1512bf3aac42da486ef53a", nullptr},
		};

		static const int kReleases[] = {1, 2};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			for (uint i = 0; i < ARRAYSIZE(kPictures); i++) {
				Release engine(versionOf(kReleases[r]));
				Session session(engine, kPictures[i].width, kPictures[i].height, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
				TS_ASSERT_EQUALS(session.negotiated(), QuickTime::kNoErr);
				const Common::Array<byte> first = makeFrame(kPictures[i].paddedWidth, kPictures[i].paddedHeight, 0);
				const Common::Array<byte> second = makeFrame(kPictures[i].paddedWidth, kPictures[i].paddedHeight, 1);
				TS_ASSERT_EQUALS(session.decode(first.data(), first.size()), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(session.picture(), kPictures[i].first);
				TS_ASSERT_EQUALS(session.decode(second.data(), second.size()), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(session.picture(), kPictures[i].second);

				// a display of 15 bits: the module writes the pixels of the display itself
				if (kPictures[i].bitmap) {
					Session bitmap(engine, kPictures[i].width, kPictures[i].height, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555);
					TS_ASSERT_EQUALS(bitmap.negotiated(), QuickTime::kNoErr);
					TS_ASSERT_EQUALS(bitmap.capabilities().outputType, QuickTime::kOutputBitmap);
					TS_ASSERT_EQUALS(bitmap.decode(first.data(), first.size()), QuickTime::kNoErr);
					TS_ASSERT_EQUALS(bitmap.picture(), kPictures[i].bitmap);
				}
			}
		}
	}

	void test_the_output_at_twice_the_size_is_the_picture_twice() {
		using namespace QuickTimeCodec2Yvu9;
		static const int kReleases[] = {1, 2};
		for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
			Release engine(versionOf(kReleases[r]));
			Session single(engine, 48, 36, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555);
			Session doubled(engine, 48, 36, QuickTime::kOutputBitmap, QuickTime::kBitmapRgb555, 2);
			TS_ASSERT_EQUALS(single.negotiated(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(doubled.negotiated(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(doubled.capabilities().extendHeight, 8);
			const Common::Array<byte> frame = makeFrame(48, 36, 1);
			TS_ASSERT_EQUALS(single.decode(frame.data(), frame.size()), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(doubled.decode(frame.data(), frame.size()), QuickTime::kNoErr);

			const Common::Array<byte> small = single.samples();
			const Common::Array<byte> large = doubled.samples();
			TS_ASSERT_EQUALS(large.size(), 4 * small.size());
			uint differing = 0;
			for (uint y = 0; y < 72 && large.size() == 4 * small.size(); y++) {
				for (uint x = 0; x < 96; x++) {
					for (uint c = 0; c < 3; c++)
						differing += small[((y / 2) * 48 + x / 2) * 3 + c] != large[(y * 96 + x) * 3 + c];
				}
			}

			TS_ASSERT_EQUALS(differing, 0u);
		}
	}

	void test_short_frames_are_refused() {
		using namespace QuickTimeCodec2Yvu9;
		Release engine(versionOf(2));
		Session session(engine, 32, 32, QuickTime::kOutputRaw, QuickTime::kBitmapRgb888);
		const Common::Array<byte> frame = makeFrame(32, 32, 0);
		TS_ASSERT_EQUALS(session.decode(frame.data(), frame.size()), QuickTime::kNoErr);
		const Common::String before = session.picture();
		for (uint size = 1; size < frame.size(); size += 17) {
			TS_ASSERT_EQUALS(session.decode(frame.data(), size), kBadDataError);
			TS_ASSERT_EQUALS(session.picture(), before);
		}

		// a sample of no bytes is a frame that did not change
		TS_ASSERT_EQUALS(session.decode(frame.data(), 0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.picture(), before);

		TS_ASSERT_EQUALS(session.decode(frame.data(), frame.size() - 1), kBadDataError);
		TS_ASSERT_EQUALS(session.decode(frame.data(), frame.size()), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.picture(), before);

		// bytes behind the planes are not looked at
		Common::Array<byte> longer = frame;
		longer.push_back(0x55);
		longer.push_back(0xAA);
		TS_ASSERT_EQUALS(session.decode(longer.data(), longer.size()), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(session.picture(), before);
	}

	void test_any_data_is_a_picture() {
		using namespace QuickTimeCodec2Yvu9;
		// raw planes have no codes that can be wrong: every sample of every size and kind of output
		// decodes
		static const uint16 kSizes[][2] = {{16, 16}, {20, 24}, {36, 32}, {160, 120}, {164, 124}, {320, 16}, {16, 480}, {640, 480}};
		uint32 seed = 1;
		for (uint i = 0; i < ARRAYSIZE(kSizes); i++) {
			for (int kind = 0; kind < 2; kind++) {
				Release engine(versionOf(i % 2 ? 1 : 2));
				const QuickTime::OutputType outputType = kind == 0 ? QuickTime::kOutputRaw : QuickTime::kOutputBitmap;
				Session session(engine, kSizes[i][0], kSizes[i][1], outputType, QuickTime::kBitmapRgb555);

				const uint paddedWidth = (kSizes[i][0] + 3u) & ~3u;
				const uint paddedHeight = (kSizes[i][1] + 3u) & ~3u;
				Common::Array<byte> data;
				data.resize(paddedWidth * paddedHeight + 2 * (paddedWidth / 4) * (paddedHeight / 4));
				for (uint k = 0; k < data.size(); k++) {
					seed = seed * 1664525u + 1013904223u;
					data[k] = (byte)(seed >> 24);
				}

				TS_ASSERT_EQUALS(session.decode(data.data(), data.size()), QuickTime::kNoErr);
			}
		}
	}

private:
	void checkRows(const QuickTimeCodec2Yvu9::ExpectedRow *rows, uint count, uint16 width, uint16 height) {
		using namespace QuickTimeCodec2Yvu9;
		for (uint i = 0; i < count; i++) {
			const ExpectedRow &row = rows[i];
			Release engine(versionOf(row.release));
			QuickTime::ComponentInstance *instance = engine.open(kTagYvu9);
			TS_ASSERT(instance != nullptr);
			if (!instance)
				continue;

			// the identity matrix and no matrix at all are the same request
			for (int variant = 0; variant < (row.scale == 1 ? 2 : 1); variant++) {
				QuickTime::DecompressRequest request;
				request.width = width;
				request.height = height;
				request.depth = 24;
				request.sourceRect = Common::Rect(width, height);
				request.bitmapType = row.bitmapType;
				request.outputType = QuickTime::kOutputBitmap;
				const QuickTime::Matrix matrix = scaleMatrix(row.scale);
				request.matrix = variant == 0 ? &matrix : nullptr;

				QuickTime::CodecCapabilities caps;
				const QuickTime::ComponentResult result = QuickTime::callPreDecompress(engine.manager, instance, request, caps);
				const Common::String what = Common::String::format("%dx%d, release %d, display %d bits (bitmap type %d), scale %d", width, height,
					row.release, row.display, row.bitmapType, row.scale);
				TSM_ASSERT_EQUALS(what.c_str(), (int)caps.outputType, (int)row.outputType);
				TSM_ASSERT_EQUALS(what.c_str(), caps.wantedPixelSize, row.wanted);
				TSM_ASSERT_EQUALS(what.c_str(), caps.extendWidth, row.extendWidth);
				TSM_ASSERT_EQUALS(what.c_str(), caps.extendHeight, row.extendHeight);
				// the codec answers codecConditionErr when it settled on another output type than
				// the one asked for
				TSM_ASSERT_EQUALS(what.c_str(), result, row.outputType == QuickTime::kOutputBitmap ? QuickTime::kNoErr : (int)QuickTime::kCodecConditionErr);
			}

			engine.manager.close(instance);
		}
	}
};
