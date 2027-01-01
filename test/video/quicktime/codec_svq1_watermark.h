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


// The watermark of Sorenson Video 1. The sample description of a movie made with the free version
// of the codec carries a small picture that the original blends into the luma of the pictures it
// shows. The library reads and checks it, keeps the rules about the frames that may carry it, and
// does not draw it. The pictures of the movie below are checked against those that the original
// QuickTime drew for it at the releases 3.0, 4.1.2 and 5.02 (the MD5 of the picture written as red,
// green and blue bytes behind the header of a PPM, on a display of 32 bits), with the rectangle of
// the watermark set to black in both.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/endian.h"
#include "common/md5.h"
#include "common/memstream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/codecs/svq1_decoder.h"
#include "video/quicktime/codecs/svq1_watermark.h"

namespace QuickTimeCodecSvq1WatermarkTest {

struct Reference {
	QuickTime::Version version;
	int time;
	const char *md5;
};

const Reference kReferences[] = {
	{QuickTime::kVersion3_0, 0, "118972fea3e15e303f2cc56de5cc965b"},
	{QuickTime::kVersion3_0, 300, "f82ac2f750880ff9ce30546ca59cfae5"},
	{QuickTime::kVersion3_0, 2000, "a81def04d926eb31905c3d0086c6d9a2"},
	{QuickTime::kVersion3_0, 10000, "351d181d1574d102f68d54c423c06415"},
	{QuickTime::kVersion4_12, 0, "65e0b9581c00c3a4db175f98781d0081"},
	{QuickTime::kVersion4_12, 300, "c2e4e458617a5106a23d595fae60591c"},
	{QuickTime::kVersion4_12, 2000, "bbea6dd4956accb11262924b5b2756dd"},
	{QuickTime::kVersion4_12, 10000, "e7c3c21b6a9ffeae837ab4f1046d9f53"},
	{QuickTime::kVersion5_02, 0, "65e0b9581c00c3a4db175f98781d0081"},
	{QuickTime::kVersion5_02, 300, "c2e4e458617a5106a23d595fae60591c"},
	{QuickTime::kVersion5_02, 2000, "bbea6dd4956accb11262924b5b2756dd"},
	{QuickTime::kVersion5_02, 10000, "e7c3c21b6a9ffeae837ab4f1046d9f53"}};

// The rectangle of the watermark of the movie: 75 columns rounded up to an even number.
const int kMarkX = 196;
const int kMarkY = 126;
const int kMarkWidth = 76;
const int kMarkHeight = 25;

// The digest of the picture as a PPM, with the rectangle of the watermark set to black.
Common::String ppmDigest(const Graphics::Surface &surface) {
	Common::Array<byte> ppm;
	const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
	for (uint i = 0; i < header.size(); i++)
		ppm.push_back((byte)header[i]);

	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			uint8 red = 0, green = 0, blue = 0;
			const bool inMark = x >= kMarkX && x < kMarkX + kMarkWidth && y >= kMarkY && y < kMarkY + kMarkHeight;
			if (!inMark)
				surface.format.colorToRGB(*(const uint32 *)surface.getBasePtr(x, y), red, green, blue);

			ppm.push_back(red);
			ppm.push_back(green);
			ppm.push_back(blue);
		}
	}

	Common::MemoryReadStream stream(ppm.data(), ppm.size());
	return Common::computeStreamMD5AsString(stream);
}

// The payload of a watermark of 3 by 2 pixels: the opacity, the transparent colour, the size and the
// position, then the pixels
void makePayload(Common::Array<byte> &payload, uint32 opacity, uint32 transparent, int x, int y) {
	static const byte pixels[6] = {200, 0, 77, 0, 50, 255};
	payload.resize(24 + 6);
	WRITE_LE_UINT32(&payload[0], opacity);
	WRITE_LE_UINT32(&payload[4], transparent);
	WRITE_LE_UINT32(&payload[8], 3);
	WRITE_LE_UINT32(&payload[12], 2);
	WRITE_LE_UINT32(&payload[16], (uint32)x);
	WRITE_LE_UINT32(&payload[20], (uint32)y);
	memcpy(&payload[24], pixels, 6);
}

// The frames with the watermark code are made from a plain frame: the code and the type of frame
// come first, a key frame repeats the checksum of the watermark, and the words of the header are
// scrambled.
const byte kPlainKeyFrame[20] = {
	0x00, 0x00, 0x80, 0x00, 0x17, 0x01, 0x00, 0x10, 0x11, 0x8B, 0x49, 0x49, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00
};

const byte kPlainPredictedFrame[15] = {
	0x00, 0x00, 0x80, 0x01, 0x1C, 0x82, 0xD8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

uint32 rotate16(uint32 value) {
	return (value << 16) | (value >> 16);
}

void makeWatermarkFrame(Common::Array<byte> &frame, const byte *plain, uint plainSize, bool key, uint16 checksum) {
	byte words[32];
	memset(words, 0, sizeof(words));
	uint used = 0;
	if (key) {
		words[0] = (byte)(checksum >> 8);
		words[1] = (byte)(checksum & 0xFF);
		used = 2;
	}

	memcpy(words + used, plain + 4, plainSize - 4);
	for (int i = 0; i < 4; i++) {
		const uint32 value = READ_LE_UINT32(words + 4 * i);
		const uint32 mirror = READ_LE_UINT32(words + 4 * (7 - i));
		WRITE_LE_UINT32(words + 4 * i, rotate16(value ^ mirror));
	}

	frame.resize(4 + sizeof(words));
	frame[0] = 0x00;
	frame[1] = 0x01;
	frame[2] = 0x40;
	frame[3] = plain[3];
	memcpy(&frame[4], words, sizeof(words));
}

uint16 checksumOf(const Common::Array<byte> &payload) {
	QuickTime::Svq1Watermark watermark;
	watermark.load(payload.data(), payload.size(), 16, 16);
	return watermark.checksum();
}

} // End of namespace QuickTimeCodecSvq1WatermarkTest

class QuickTimeCodecSvq1WatermarkTestSuite : public CxxTest::TestSuite {
	QuickTimeModernIcmTest::IcmWorld *_world;

public:
	void setUp() {
		_world = new QuickTimeModernIcmTest::IcmWorld();
	}

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_a_watermark_that_fits_the_plane_is_usable() {
		Common::Array<byte> payload;
		QuickTime::Svq1Watermark watermark;
		TS_ASSERT(!watermark.isLoaded());
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 0, 4, 2);
		TS_ASSERT(watermark.load(payload.data(), payload.size(), 16, 8));
		TS_ASSERT(watermark.isLoaded());

		// the opacity and the colour may be at the ends of their ranges, and the picture may touch
		// the border; its width counts rounded up to an even number
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 0, 255, 12, 6);
		TS_ASSERT(watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 100, 0, 12, 6);
		TS_ASSERT(watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 100, 0, 13, 6);
		TS_ASSERT(!watermark.load(payload.data(), payload.size(), 16, 8));
		TS_ASSERT(!watermark.isLoaded());
	}

	void test_a_watermark_that_does_not_fit_or_makes_no_sense_is_refused() {
		Common::Array<byte> payload;
		QuickTime::Svq1Watermark watermark;
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 0, 14, 2);
		TS_ASSERT(!watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 0, 4, 7);
		TS_ASSERT(!watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 0, 4, 2);
		WRITE_LE_UINT32(&payload[16], (uint32)-1);
		TS_ASSERT(!watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 101, 0, 4, 2);
		TS_ASSERT(!watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 256, 4, 2);
		TS_ASSERT(!watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 0, 4, 2);
		WRITE_LE_UINT32(&payload[12], 0);
		TS_ASSERT(!watermark.load(payload.data(), payload.size(), 16, 8));
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 0, 4, 2);
		TS_ASSERT(!watermark.load(payload.data(), payload.size() - 1, 16, 8));
		TS_ASSERT(!watermark.load(payload.data(), 23, 16, 8));
		TS_ASSERT(!watermark.load(nullptr, 0, 16, 8));
		TS_ASSERT(!watermark.isLoaded());
	}

	void test_the_checksum_follows_the_payload() {
		Common::Array<byte> payload;
		QuickTimeCodecSvq1WatermarkTest::makePayload(payload, 50, 0, 4, 2);
		QuickTime::Svq1Watermark one, two, three;
		TS_ASSERT(one.load(payload.data(), payload.size(), 16, 8));
		TS_ASSERT(three.load(payload.data(), payload.size(), 16, 8));
		payload[29] ^= 1;
		TS_ASSERT(two.load(payload.data(), payload.size(), 16, 8));
		TS_ASSERT(one.checksum() != two.checksum());
		TS_ASSERT_EQUALS(one.checksum(), three.checksum());
	}

	void test_a_key_frame_with_the_checksum_of_the_watermark_decodes_without_drawing_it() {
		using namespace QuickTimeCodecSvq1WatermarkTest;
		Common::Array<byte> payload, frame;
		makePayload(payload, 100, 0, 4, 2);
		const uint16 checksum = checksumOf(payload);
		makeWatermarkFrame(frame, kPlainKeyFrame, sizeof(kPlainKeyFrame), true, checksum);

		for (int everyFrame = 0; everyFrame < 2; everyFrame++) {
			QuickTime::Svq1Decoder decoder(16, 16);
			TS_ASSERT(decoder.setWatermark(payload.data(), payload.size(), everyFrame != 0));
			TS_ASSERT(decoder.decodeFrame(frame.data(), frame.size()));

			// the luma of the frame is 200 everywhere, the watermark is not in it
			const QuickTime::Svq1Picture picture = decoder.picture();
			for (int y = 0; y < 16; y++) {
				for (int x = 0; x < 16; x++)
					TS_ASSERT_EQUALS(picture.y[y * picture.lumaPitch + x], 200);
			}
		}
	}

	void test_a_key_frame_with_another_checksum_is_refused() {
		using namespace QuickTimeCodecSvq1WatermarkTest;
		Common::Array<byte> payload, good, bad;
		makePayload(payload, 100, 0, 4, 2);
		const uint16 checksum = checksumOf(payload);
		makeWatermarkFrame(good, kPlainKeyFrame, sizeof(kPlainKeyFrame), true, checksum);
		makeWatermarkFrame(bad, kPlainKeyFrame, sizeof(kPlainKeyFrame), true, (uint16)(checksum ^ 1));

		// after 4.1.2 the wrong checksum makes the watermark unusable for the rest of the stream
		QuickTime::Svq1Decoder later(16, 16);
		TS_ASSERT(later.setWatermark(payload.data(), payload.size(), false));
		TS_ASSERT(!later.decodeFrame(bad.data(), bad.size()));
		TS_ASSERT(!later.hasPicture());
		TS_ASSERT(!later.decodeFrame(good.data(), good.size()));

		// 3.0 refuses the frame and goes on with the watermark
		QuickTime::Svq1Decoder first(16, 16);
		TS_ASSERT(first.setWatermark(payload.data(), payload.size(), true));
		TS_ASSERT(!first.decodeFrame(bad.data(), bad.size()));
		TS_ASSERT(first.decodeFrame(good.data(), good.size()));

		// a stream without a usable watermark has no frames with the code
		QuickTime::Svq1Decoder none(16, 16);
		TS_ASSERT(!none.decodeFrame(good.data(), good.size()));
		QuickTime::Svq1Decoder unusable(16, 16);
		Common::Array<byte> outside;
		makePayload(outside, 100, 0, 15, 2);
		TS_ASSERT(!unusable.setWatermark(outside.data(), outside.size(), true));
		TS_ASSERT(!unusable.decodeFrame(good.data(), good.size()));
	}

	void test_a_predicted_frame_with_the_watermark_code_needs_the_watermark_after_3_0() {
		using namespace QuickTimeCodecSvq1WatermarkTest;
		Common::Array<byte> payload, key, predicted;
		makePayload(payload, 100, 0, 4, 2);
		makeWatermarkFrame(key, kPlainKeyFrame, sizeof(kPlainKeyFrame), true, checksumOf(payload));
		makeWatermarkFrame(predicted, kPlainPredictedFrame, sizeof(kPlainPredictedFrame), false, 0);

		QuickTime::Svq1Decoder later(16, 16);
		TS_ASSERT(later.setWatermark(payload.data(), payload.size(), false));
		TS_ASSERT(later.decodeFrame(key.data(), key.size()));
		TS_ASSERT(later.decodeFrame(predicted.data(), predicted.size()));
		TS_ASSERT_EQUALS(later.picture().y[0], 220);

		QuickTime::Svq1Decoder without(16, 16);
		TS_ASSERT(!without.decodeFrame(predicted.data(), predicted.size()));
		TS_ASSERT(without.setWatermark(nullptr, 0, false) == false);
		TS_ASSERT(!without.decodeFrame(predicted.data(), predicted.size()));

		// 3.0 does not look at the code of a predicted frame
		QuickTime::Svq1Decoder first(16, 16);
		TS_ASSERT(first.decodeFrame(kPlainKeyFrame, sizeof(kPlainKeyFrame)));
		first.setWatermark(nullptr, 0, true);
		TS_ASSERT(first.decodeFrame(predicted.data(), predicted.size()));
		TS_ASSERT_EQUALS(first.picture().y[0], 220);
	}

	void test_the_pictures_of_a_movie_with_a_watermark_are_those_of_the_original_but_for_the_watermark() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SVQ1_MOVIES");
		Common::Array<byte> file;
		if (folder.empty() || !QuickTimeAtomsFiles::readWholeFile(folder + "/Watermarked_profile.mov", file))
			return;

		for (uint i = 0; i < ARRAYSIZE(QuickTimeCodecSvq1WatermarkTest::kReferences); i++) {
			const QuickTimeCodecSvq1WatermarkTest::Reference &reference = QuickTimeCodecSvq1WatermarkTest::kReferences[i];
			QuickTimeModernMovieTest::Rig rig(reference.version, false, 32);
			QuickTimeModern::ModernMovie *movie = rig.openFile(file);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			movie->setCurrentTime(reference.time);
			const Graphics::Surface *surface = movie->render();
			TS_ASSERT(surface != nullptr);
			if (surface) {
				TS_ASSERT_EQUALS(surface->w, 276);
				TS_ASSERT_EQUALS(surface->h, 156);
				TSM_ASSERT_EQUALS(Common::String::format("release %d time %d", (int)reference.version, reference.time).c_str(),
					QuickTimeCodecSvq1WatermarkTest::ppmDigest(*surface), Common::String(reference.md5));
			}

			rig.runtime().closeMovie(movie);
		}
	}
};
