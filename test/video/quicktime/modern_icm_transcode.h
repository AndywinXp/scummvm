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
#include "common/ptr.h"

#include "test/video/quicktime/avi_support.h"
#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/modern/codec_transcode.h"

// The transcoder of the uncompressed bitmaps of AVI files: the description of the format 'WRAW',
// which no codec decodes, becomes one of 'raw ', and the frames have their rows turned and their
// colours put in the order of QuickTime before the codec gets them.

namespace QuickTimeModernIcmTranscodeTest {

using namespace QuickTime;
using namespace QuickTimeModern;
using namespace QuickTimeModernIcmTest;

const OSType kWraw = MKTAG('W', 'R', 'A', 'W');
const OSType kRaw = MKTAG('r', 'a', 'w', ' ');

/** An environment of a release with the codecs and the transcoders that it has. */
struct TranscodeEnv {
	IcmEnv env;

	explicit TranscodeEnv(Version version, int width, int height) : env(version, 32, width, height) {
		registerModernCodecs(env.components, env.version, env.capabilities);
		registerModernTranscoders(env.components, env.version);
	}

	void colorAt(int x, int y, byte &red, byte &green, byte &blue) {
		const Graphics::Surface &surface = env.compositor.surface();
		surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
	}
};

// The 4 by 2 bitmap of 24 bits, bottom row first: the bytes of a pixel are its blue, green and red
inline Common::Array<byte> bitmap24() {
	Common::Array<byte> data;
	for (int row = 0; row < 2; row++) {
		for (int x = 0; x < 4; x++) {
			data.push_back((byte)(10 * row + x + 1));
			data.push_back((byte)(10 * row + x + 101));
			data.push_back((byte)(10 * row + x + 201 - 100 * row));
		}
	}

	return data;
}

} // End of namespace QuickTimeModernIcmTranscodeTest

class QuickTimeModernIcmTranscodeTestSuite : public CxxTest::TestSuite {
public:
	void setUp() { _world.reset(new QuickTimeModernIcmTest::IcmWorld()); }
	void tearDown() { _world.reset(); }

	void test_the_transcoder_is_registered_in_every_release_with_its_version() {
		using namespace QuickTimeModernIcmTranscodeTest;
		static const Version versions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		static const uint32 numbers[3] = {65538, 65542, 65546};
		for (uint v = 0; v < 3; v++) {
			TranscodeEnv world(versions[v], 4, 2);
			const ComponentID id = world.env.components.findNext(0, ComponentDescription(kImageTranscoderComponentType, kWraw, kRaw));
			TS_ASSERT(id != 0);
			if (!id)
				return;

			ComponentDescription description;
			ComponentInfo info;
			TS_ASSERT(world.env.components.describe(id, description, info));
			TS_ASSERT(info.name == "RGB Upside down to RGB");
			TS_ASSERT_EQUALS(info.version, numbers[v]);
		}
	}

	void test_a_description_of_the_uncompressed_format_is_decoded_as_raw_video() {
		using namespace QuickTimeModernIcmTranscodeTest;
		static const Version versions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			TranscodeEnv world(versions[v], 4, 2);
			SampleDescription description = fakeDescription(4, 2, 24, kWraw);
			ComponentResult error = kNoErr;
			Common::ScopedPtr<DecompressionSequence> sequence(world.env.icm.beginSequence(description, world.env.destination(), world.env.compositor, error));
			TS_ASSERT(sequence != nullptr);
			if (!sequence)
				return;

			// the sequence goes on with the description of the codec that decodes the frames
			TS_ASSERT_EQUALS(sequence->description().format, kRaw);
			TS_ASSERT_EQUALS(sequence->description().video.width, 4);
			TS_ASSERT(sequence->isEquivalent(description));

			const Common::Array<byte> frame = bitmap24();
			FrameOutcome outcome;
			TS_ASSERT_EQUALS(sequence->decompressFrame(frame.data(), frame.size(), 0, outcome), kNoErr);

			// the last row of the bitmap is the top of the picture, and the bytes of a pixel are
			// its blue, green and red
			for (int y = 0; y < 2; y++) {
				for (int x = 0; x < 4; x++) {
					byte red, green, blue;
					world.colorAt(x, y, red, green, blue);
					const int row = 1 - y;
					TS_ASSERT_EQUALS((int)red, 10 * row + x + 201 - 100 * row);
					TS_ASSERT_EQUALS((int)green, 10 * row + x + 101);
					TS_ASSERT_EQUALS((int)blue, 10 * row + x + 1);
				}
			}
		}
	}

	void test_the_pixels_of_16_bits_are_the_words_of_the_bitmap_turned_around() {
		using namespace QuickTimeModernIcmTranscodeTest;
		TranscodeEnv world(kVersion4_12, 2, 2);
		SampleDescription description = fakeDescription(2, 2, 16, kWraw);
		ComponentResult error = kNoErr;
		Common::ScopedPtr<DecompressionSequence> sequence(world.env.icm.beginSequence(description, world.env.destination(), world.env.compositor, error));
		TS_ASSERT(sequence != nullptr);
		if (!sequence)
			return;

		// the words of a bitmap have their low byte first: blue and green at the bottom, red and white above
		static const byte kFrame[8] = {0x1F, 0x00, 0xE0, 0x03, 0x00, 0x7C, 0xFF, 0x7F};
		FrameOutcome outcome;
		TS_ASSERT_EQUALS(sequence->decompressFrame(kFrame, sizeof(kFrame), 0, outcome), kNoErr);
		byte red, green, blue;
		world.colorAt(0, 0, red, green, blue);
		TS_ASSERT(red > 240 && green < 8 && blue < 8);
		world.colorAt(1, 0, red, green, blue);
		TS_ASSERT(red > 240 && green > 240 && blue > 240);
		world.colorAt(0, 1, red, green, blue);
		TS_ASSERT(red < 8 && green < 8 && blue > 240);
		world.colorAt(1, 1, red, green, blue);
		TS_ASSERT(red < 8 && green > 240 && blue < 8);
	}

	void test_the_frames_of_32_bits_turn_their_rows_and_the_bytes_of_every_pixel() {
		using namespace QuickTimeModernIcmTranscodeTest;
		TranscodeEnv world(kVersion5_02, 2, 2);
		const ComponentID id = world.env.components.findNext(0, ComponentDescription(kImageTranscoderComponentType, kWraw, kRaw));
		ComponentInstance *transcoder = world.env.components.open(id);
		TS_ASSERT(transcoder != nullptr);
		if (!transcoder)
			return;

		SampleDescription source = fakeDescription(2, 2, 32, kWraw);
		SampleDescription converted;
		ImageTranscoderDescriptionParams description;
		description.source = &source;
		description.destination = &converted;
		TS_ASSERT_EQUALS(world.env.components.call(transcoder, kImageTranscoderConvertDescription, &description), kNoErr);
		TS_ASSERT_EQUALS(converted.format, kRaw);
		TS_ASSERT_EQUALS(converted.video.depth, 32);

		static const byte kFrame[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
		ImageTranscoderFrameParams frame;
		frame.data = kFrame;
		frame.size = sizeof(kFrame);
		TS_ASSERT_EQUALS(world.env.components.call(transcoder, kImageTranscoderTranscodeFrame, &frame), kNoErr);
		TS_ASSERT_EQUALS(frame.resultSize, 16u);
		static const byte kExpected[16] = {16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
		TS_ASSERT(frame.result != nullptr);
		if (frame.result) {
			// the rows come in the reverse order, and the four bytes of every pixel in their reverse order
			static const byte kTurned[16] = {12, 11, 10, 9, 16, 15, 14, 13, 4, 3, 2, 1, 8, 7, 6, 5};
			TS_ASSERT_EQUALS(memcmp(frame.result, kTurned, sizeof(kTurned)), 0);
			TS_ASSERT(memcmp(frame.result, kExpected, sizeof(kExpected)) != 0);
			world.env.components.call(transcoder, kImageTranscoderDisposeFrame, frame.result);
		}

		// after a flush the picture has no size and the frames are refused
		world.env.components.call(transcoder, kImageTranscoderFlush, nullptr);
		ImageTranscoderFrameParams again;
		again.data = kFrame;
		again.size = sizeof(kFrame);
		TS_ASSERT_EQUALS(world.env.components.call(transcoder, kImageTranscoderTranscodeFrame, &again), (ComponentResult)kCodecBadDataErr);
		world.env.components.close(transcoder);
	}

	void test_a_frame_that_is_smaller_than_its_rows_is_refused() {
		using namespace QuickTimeModernIcmTranscodeTest;
		TranscodeEnv world(kVersion4_12, 4, 2);
		SampleDescription description = fakeDescription(4, 2, 24, kWraw);
		ComponentResult error = kNoErr;
		Common::ScopedPtr<DecompressionSequence> sequence(world.env.icm.beginSequence(description, world.env.destination(), world.env.compositor, error));
		TS_ASSERT(sequence != nullptr);
		if (!sequence)
			return;

		static const byte kFrame[1] = {1};
		FrameOutcome outcome;
		TS_ASSERT_EQUALS(sequence->decompressFrame(kFrame, sizeof(kFrame), 0, outcome), (ComponentResult)kCodecBadDataErr);
	}

	void test_a_format_that_no_codec_and_no_transcoder_has_is_refused_as_before() {
		using namespace QuickTimeModernIcmTranscodeTest;
		TranscodeEnv world(kVersion4_12, 4, 2);
		SampleDescription description = fakeDescription(4, 2, 24, MKTAG('z', 'z', 'z', 'z'));
		ComponentResult error = kNoErr;
		Common::ScopedPtr<DecompressionSequence> sequence(world.env.icm.beginSequence(description, world.env.destination(), world.env.compositor, error));
		TS_ASSERT(sequence == nullptr);
		TS_ASSERT_EQUALS(error, (ComponentResult)kNoCodecErr);
	}

	void test_a_frame_cannot_be_scheduled_through_a_transcoder() {
		using namespace QuickTimeModernIcmTranscodeTest;
		TranscodeEnv world(kVersion4_12, 4, 2);
		SampleDescription description = fakeDescription(4, 2, 24, kWraw);
		ComponentResult error = kNoErr;
		Common::ScopedPtr<DecompressionSequence> sequence(world.env.icm.beginSequence(description, world.env.destination(), world.env.compositor, error));
		TS_ASSERT(sequence != nullptr);
		if (!sequence)
			return;

		const Common::Array<byte> frame = bitmap24();
		FrameOutcome outcome;
		FrameTime when;
		TS_ASSERT_EQUALS(sequence->decompressFrame(frame.data(), frame.size(), 0, when, outcome), (ComponentResult)kCodecCantWhenErr);
	}

	void test_an_avi_file_of_uncompressed_bitmaps_shows_its_pictures() {
		using namespace QuickTimeModernIcmTranscodeTest;
		typedef QuickTimeAviTest::StreamSpec StreamSpec;
		typedef QuickTimeAviTest::DataChunk DataChunk;

		static const Version versions[2] = {kVersion4_12, kVersion5_02};
		for (uint v = 0; v < 2; v++) {
			Common::Array<StreamSpec> streams;
			StreamSpec video = StreamSpec::videoStream("DIB ", 4, 2, 24);
			video.compression = nullptr;
			video.compressionNumber = 0;
			streams.push_back(video);

			Common::Array<DataChunk> chunks;
			for (int i = 0; i < 2; i++) {
				DataChunk chunk;
				chunk.kind = "db";
				chunk.data = bitmap24();
				chunks.push_back(chunk);
			}

			QuickTimeAviTest::Layout layout;
			layout.totalFrames = 2;
			layout.mainWidth = 4;
			layout.mainHeight = 2;

			QuickTimeModernMovieTest::Rig rig(versions[v], false, 32);
			QuickTimeModern::ModernMovie *movie = rig.openFile(QuickTimeAviTest::buildFile(streams, chunks, layout));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setCurrentTime(0);
			const Graphics::Surface *surface = movie->render();
			TS_ASSERT(surface != nullptr);
			if (!surface)
				return;

			TS_ASSERT_EQUALS(surface->w, 4);
			TS_ASSERT_EQUALS(surface->h, 2);
			for (int y = 0; y < 2; y++) {
				for (int x = 0; x < 4; x++) {
					byte red, green, blue;
					surface->format.colorToRGB(surface->getPixel(x, y), red, green, blue);
					const int row = 1 - y;
					TS_ASSERT_EQUALS((int)red, 10 * row + x + 201 - 100 * row);
					TS_ASSERT_EQUALS((int)green, 10 * row + x + 101);
					TS_ASSERT_EQUALS((int)blue, 10 * row + x + 1);
				}
			}

			rig.runtime().closeMovie(movie);
		}
	}

private:
	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};
