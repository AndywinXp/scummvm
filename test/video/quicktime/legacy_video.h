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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/legacy_video_support.h"

using namespace QuickTimeLegacyVideoTest;

/**
 * The video media against a host made here, a decompressor that records its
 * calls, and movies built in memory: which sample is shown, in which order the
 * samples are decoded, what a description change or an empty edit does, how the
 * box scales the image. Frames of the toy format hold one index of the 256
 * colour table of the Macintosh, whose colours are named below. A sample is 40
 * ticks long (the time scale is 600): frame n starts at 40 * (n - 1). The
 * expected values come from the code of the original.
 */
class QuickTimeLegacyVideoTestSuite : public CxxTest::TestSuite {
public:
	// indices of the standard table of 256 colours and the colour each shows
	enum {
		kWhite = 0, kLightYellow = 1, kLightMagenta = 6, kLightCyan = 36, kRed = 215, kGreen = 225, kBlue = 235, kGrey = 245, kBlack = 255
	};

	static uint32 colorOf(uint index) {
		switch (index) {
		case kWhite:
			return 0xFFFFFF;
		case kLightYellow:
			return 0xFFFFCC;
		case kLightMagenta:
			return 0xFFCCFF;
		case kLightCyan:
			return 0xCCFFFF;
		case kRed:
			return 0xEE0000;
		case kGreen:
			return 0x00EE00;
		case kBlue:
			return 0x0000EE;
		case kGrey:
			return 0xEEEEEE;
		default:
			return 0x000000;
		}
	}

	static const QuickTime::Version *releases() {
		static const QuickTime::Version versions[3] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		return versions;
	}

	static QuickTime::ComponentDescription toyCodec() {
		return QuickTime::ComponentDescription(QuickTime::kDecompressorComponentType, MKTAG('t', 's', 't', '1'), 0);
	}

	class Rig {
	public:
		Rig(QuickTime::Version version, uint depth, const MovieBuilder &builder, const Common::Rect &box = Common::Rect(16, 12),
				QuickTime::DisplayModel::PaletteMode paletteMode = QuickTime::DisplayModel::kPaletteSystem,
				const QuickTime::ColorTable *movieTable = nullptr) :
				movie(builder.build(), version), host(version, depth, paletteMode), video(nullptr), version(version) {
			if (movieTable)
				movie.setColorTable(*movieTable);

			host.components().registerComponent(toyCodec(), QuickTime::ComponentInfo(), &codec);
			host.setStream(movie.stream());
			host.setBox(box);
			if (movie.ok())
				video = new QuickTimeLegacy::VideoMedia(host, movie.info(), movie.track());

			if (video)
				video->setBox(box);
		}

		~Rig() {
			delete video;
		}

		void at(QuickTime::TimeValue time) {
			host.setTime(time);
			video->update();
		}

		/**
		 * The decompressors of the release: Cinepak, RPZA, RLE, SMC and raw.
		 */
		void useBuiltinCodecs() {
			QuickTime::registerBuiltinCodecs(host.components(), version);
		}

		uint32 pixel(int x, int y) { return colorAt(host.output().surface().rawSurface(), host.display(), x, y); }

		LoadedMovie movie;
		Host host;
		FakeCodec codec;
		QuickTimeLegacy::VideoMedia *video;
		QuickTime::Version version;
	};

	/**
	 * Frame i of the movie is a key frame that shows the index of the table.
	 */
	static MovieBuilder tenKeyFrames() {
		static const byte indices[10] = {kWhite, kLightYellow, kLightMagenta, kLightCyan, kRed, kGreen, kBlue, kGrey, kBlack, kWhite};
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		for (uint i = 0; i < 10; i++)
			builder.addSample('K', indices[i]);

		return builder;
	}

	/**
	 * Twelve frames: key frames 1, 6 and 11, the others add to the image of the
	 * frame before. Frame n shows the index 0, 1, 6 (+5), 36 (+30), 215 (+179),
	 * 225 (+10), key 6 (index 6), +30, +189, +10, key 36 and +180.
	 */
	static MovieBuilder deltaMovie() {
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		builder.addSample('K', kWhite);
		builder.addSample('D', 1, 1, false);
		builder.addSample('D', 5, 1, false);
		builder.addSample('D', 30, 1, false);
		builder.addSample('D', 179, 1, false);
		builder.addSample('K', kLightMagenta, 1, true);
		builder.addSample('D', 30, 1, false);
		builder.addSample('D', 179, 1, false);
		builder.addSample('D', 10, 1, false);
		builder.addSample('D', 30, 1, false);
		builder.addSample('K', kLightCyan, 1, true);
		builder.addSample('D', 179, 1, false);
		return builder;
	}

	void test_a_key_frame_is_drawn_into_the_box_in_every_release() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, tenKeyFrames());
			TS_ASSERT(rig.movie.ok());
			TS_ASSERT(rig.video != nullptr);
			if (!rig.video)
				continue;

			TS_ASSERT(rig.video->isValid());
			rig.at(0);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kWhite));

			rig.at(40 * 4);
			TS_ASSERT_EQUALS(rig.pixel(5, 5), colorOf(kRed));
			TS_ASSERT_EQUALS(rig.pixel(15, 11), colorOf(kRed));
		}
	}

	void test_the_sample_follows_the_movie_time() {
		const uint32 expected[10] = {kWhite, kLightYellow, kLightMagenta, kLightCyan, kRed, kGreen, kBlue, kGrey, kBlack, kWhite};
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, tenKeyFrames());
			// the last tick of a sample, the first of the next, and a time past the end
			const int32 times[] = {0, 39, 40, 41, 79, 80, 119, 120, 159, 160, 199, 200, 239, 240, 279, 280, 319, 320, 359, 360, 399, 5000};
			for (uint i = 0; i < ARRAYSIZE(times); i++) {
				rig.at(times[i]);
				const uint frame = MIN<uint>(times[i] / 40, 9);
				TS_ASSERT_EQUALS(rig.pixel(3, 3), colorOf(expected[frame]));
			}
		}
	}

	void test_every_row_of_the_image_is_drawn() {
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		builder.addSample('R', 0);
		Rig rig(QuickTime::kVersion2_12, 32, builder);
		rig.at(0);
		// row y holds the index y: white, light yellow, then the rows 2 to 5 of the cube
		const uint32 rows[12] = {0xFFFFFF, 0xFFFFCC, 0xFFFF99, 0xFFFF66, 0xFFFF33, 0xFFFF00, 0xFFCCFF, 0xFFCCCC, 0xFFCC99, 0xFFCC66, 0xFFCC33, 0xFFCC00};
		for (int y = 0; y < 12; y++) {
			TS_ASSERT_EQUALS(rig.pixel(0, y), rows[y]);
			TS_ASSERT_EQUALS(rig.pixel(15, y), rows[y]);
		}
	}

	void test_the_box_places_the_image_in_the_output() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, tenKeyFrames(), Common::Rect(40, 30));
			rig.video->setBox(Common::Rect(10, 8, 26, 20));
			const uint32 outside = rig.pixel(9, 8);
			rig.at(40);
			TS_ASSERT_EQUALS(rig.pixel(10, 8), colorOf(kLightYellow));
			TS_ASSERT_EQUALS(rig.pixel(25, 19), colorOf(kLightYellow));
			TS_ASSERT_EQUALS(rig.pixel(9, 8), outside);
			TS_ASSERT_EQUALS(rig.pixel(26, 19), outside);
			TS_ASSERT_EQUALS(rig.pixel(10, 20), outside);
		}
	}

	void test_the_damage_of_a_new_frame_is_noted() {
		Rig rig(QuickTime::kVersion2_12, 32, tenKeyFrames());
		rig.host.output().clearDamage();
		rig.at(0);
		TS_ASSERT(rig.host.output().needsRender());
		// the second update of 2.12 draws the sample once more
		rig.at(0);
		rig.host.output().clearDamage();
		rig.at(10);
		TS_ASSERT(!rig.host.output().needsRender());
		rig.at(40);
		TS_ASSERT(rig.host.output().needsRender());
	}

	void test_the_second_update_of_2_12_draws_the_sample_again_without_decoding_it() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, deltaMovie());
			rig.at(80);
			const uint calls = rig.codec.calls.size();
			rig.host.output().clearDamage();
			rig.host.output().surface().fillRect(Common::Rect(16, 12), 0x00123456);
			rig.at(90);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), calls);
			if (releases()[v] == QuickTime::kVersion2_12) {
				TS_ASSERT(rig.host.output().needsRender());
				TS_ASSERT_EQUALS(rig.pixel(3, 3), colorOf(kLightMagenta));
			} else {
				TS_ASSERT(!rig.host.output().needsRender());
				TS_ASSERT_EQUALS(rig.pixel(3, 3), 0x123456u);
			}

			// only the second one
			rig.host.output().clearDamage();
			rig.at(100);
			TS_ASSERT(!rig.host.output().needsRender());
		}
	}

	void test_the_decoding_starts_at_the_key_frame_after_a_seek() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, deltaMovie());
			// frame 5 is the fifth sample: 0 + 1 + 5 + 30 + 179 = 215
			rig.at(40 * 4);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2 3 4 5*");
			TS_ASSERT_EQUALS(rig.pixel(2, 2), colorOf(kRed));
		}
	}

	void test_playing_on_decodes_only_the_new_samples() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, deltaMovie());
			rig.at(40);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2*");
			rig.at(80);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2* 3*");
			// two samples at once: the one in between is only decoded
			rig.at(160);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2* 3* 4 5*");
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kRed));
		}
	}

	void test_a_key_frame_in_between_is_where_the_decoding_starts() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, deltaMovie());
			rig.at(40);
			rig.codec.calls.clear();
			// from frame 2 to frame 8: the key frame 6 comes first
			rig.at(40 * 7);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "6 7 8*");
			// 6 + 30 + 179 = 215
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kRed));
		}
	}

	void test_a_seek_back_decodes_from_the_previous_key_frame_again() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, deltaMovie());
			rig.at(40 * 9);
			rig.codec.calls.clear();
			// frame 7: the key frame 6 (index 6) plus 30
			rig.at(40 * 6);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "6 7*");
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightCyan));
		}
	}

	void test_the_sample_that_is_shown_is_not_decoded_again() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, deltaMovie());
			rig.at(80);
			const uint calls = rig.codec.calls.size();
			rig.at(90);
			rig.at(110);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), calls);
		}
	}

	void test_update_movie_draws_the_sample_again_without_decoding_it() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, deltaMovie());
			rig.at(80);
			const uint calls = rig.codec.calls.size();
			rig.host.output().surface().fillRect(Common::Rect(16, 12), 0x00123456);
			TS_ASSERT_DIFFERS(rig.pixel(3, 3), colorOf(kLightMagenta));
			rig.video->invalidate();
			rig.at(80);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), calls);
			TS_ASSERT_EQUALS(rig.pixel(3, 3), colorOf(kLightMagenta));
		}
	}

	void test_flush_forgets_what_was_shown() {
		Rig rig(QuickTime::kVersion2_12, 32, deltaMovie());
		rig.at(80);
		rig.host.output().surface().fillRect(Common::Rect(16, 12), 0x00123456);
		rig.video->flush();
		rig.at(80);
		TS_ASSERT_EQUALS(rig.pixel(3, 3), colorOf(kLightMagenta));
	}

	void test_the_boundary_of_the_next_sample_is_reported_for_the_alarm() {
		Rig rig(QuickTime::kVersion2_12, 32, tenKeyFrames());
		QuickTime::TimeValue boundary = -1;
		TS_ASSERT(!rig.video->nextBoundary(boundary, true));
		rig.at(100);
		TS_ASSERT(rig.video->nextBoundary(boundary, true));
		TS_ASSERT_EQUALS(boundary, 120);
		TS_ASSERT(rig.video->nextBoundary(boundary, false));
		TS_ASSERT_EQUALS(boundary, 80);
		// the last sample runs up to the end of the movie
		rig.at(399);
		TS_ASSERT(rig.video->nextBoundary(boundary, true));
		TS_ASSERT_EQUALS(boundary, 400);
	}

	void test_the_data_size_adds_the_samples_of_a_range() {
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		for (uint i = 0; i < 5; i++) {
			MovieBuilder::Bytes data;
			for (uint k = 0; k < 10 + i; k++)
				data.push_back(k ? 0 : 'K');

			builder.addSampleData(data);
		}

		Rig rig(QuickTime::kVersion2_12, 32, builder);
		// the samples 2 and 3 of sizes 11 and 12
		TS_ASSERT_EQUALS(rig.video->dataSize(40, 119), 23);
		// the whole movie: 10 + 11 + 12 + 13 + 14
		TS_ASSERT_EQUALS(rig.video->dataSize(0, 199), 60);
		// a range that starts inside a sample starts with the next one
		TS_ASSERT_EQUALS(rig.video->dataSize(50, 119), 12);
	}

	void test_the_description_in_force_at_a_time_is_reported() {
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		builder.addDescription("cvid", 32);
		builder.addSample('K', 1, 1);
		builder.addSample('K', 2, 2);
		Rig rig(QuickTime::kVersion2_12, 32, builder);
		QuickTimeLegacy::VideoImageInfo info;
		TS_ASSERT(rig.video->imageInfo(0, info));
		TS_ASSERT_EQUALS(info.codec, MKTAG('t', 's', 't', '1'));
		TS_ASSERT_EQUALS(info.width, 16);
		TS_ASSERT_EQUALS(info.height, 12);
		TS_ASSERT_EQUALS(info.depth, 8);
		TS_ASSERT_EQUALS(info.name, "Test codec");
		TS_ASSERT(rig.video->imageInfo(40, info));
		TS_ASSERT_EQUALS(info.codec, MKTAG('c', 'v', 'i', 'd'));
		// the codec decodes 32 bit data to 24 bit pixels
		TS_ASSERT_EQUALS(info.depth, 24);
	}

	void test_a_track_with_an_unknown_depth_cannot_be_played() {
		MovieBuilder builder;
		builder.addDescription("tst1", 13);
		builder.addSample('K', 1);
		LoadedMovie movie(builder.build());
		Host host(QuickTime::kVersion2_12, 32);
		host.setBox(Common::Rect(16, 12));
		TS_ASSERT(QuickTimeLegacy::createVideoMedia(host, movie.info(), movie.track()) == nullptr);
	}

	void test_a_track_without_a_colour_table_cannot_be_played() {
		MovieBuilder builder;
		// 8 bit data, the table should be in the description, but the description ends where it
		// would start
		builder.addDescription("tst1", 8, 0);
		builder.addSample('K', 1);
		LoadedMovie movie(builder.build());
		Host host(QuickTime::kVersion2_12, 32);
		host.setBox(Common::Rect(16, 12));
		TS_ASSERT(QuickTimeLegacy::createVideoMedia(host, movie.info(), movie.track()) == nullptr);
	}

	// descriptions

	void test_a_change_of_description_closes_the_decompressor_and_opens_another() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addDescription("tst1", 8);
			for (uint i = 0; i < 3; i++)
				builder.addSample('K', kRed, 1);

			for (uint i = 0; i < 3; i++)
				builder.addSample('K', kBlue, 2);

			Rig rig(releases()[v], 32, builder);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.opened, 1);
			TS_ASSERT_EQUALS(rig.codec.closed, 0);
			rig.at(40);
			rig.at(80);
			TS_ASSERT_EQUALS(rig.codec.opened, 1);
			rig.at(120);
			TS_ASSERT_EQUALS(rig.codec.opened, 2);
			TS_ASSERT_EQUALS(rig.codec.closed, 1);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 2u);
			TS_ASSERT_EQUALS(rig.pixel(1, 1), colorOf(kBlue));
		}
	}

	void test_a_decompressor_that_cannot_be_found_is_reported_once_for_a_key_frame() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("zzzz", 8);
			// the key frames are 1 and 4
			builder.addSample('K', 1);
			builder.addSample('D', 1, 1, false);
			builder.addSample('D', 1, 1, false);
			builder.addSample('K', 1);
			builder.addSample('D', 1, 1, false);
			Rig rig(releases()[v], 32, builder);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
			TS_ASSERT_EQUALS(rig.host.reported[0], QuickTime::kCantOpenHandler);
			// the frames that depend on the key frame that failed are not tried
			rig.at(40);
			rig.at(80);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
			// the next key frame is
			rig.at(120);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 2u);
			rig.at(160);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 2u);
			// and so is the first one when the movie is back at its start
			rig.at(0);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 3u);
		}
	}

	void test_a_sample_that_fails_to_decode_is_reported_and_its_key_frame_is_given_up() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('K', kWhite);
			builder.addSample('D', 1, 1, false);
			builder.addSample('E', 0, 1, false);
			builder.addSample('D', 1, 1, false);
			builder.addSample('K', kGreen);
			Rig rig(releases()[v], 32, builder);
			rig.at(40);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			rig.at(80);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
			TS_ASSERT_EQUALS(rig.host.reported[0], QuickTime::kCodecInvalidMedia);
			const uint calls = rig.codec.calls.size();
			rig.at(120);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), calls);
			rig.at(160);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kGreen));
		}
	}

	// the movie of one sample whose data starts at offset 8 of the file, in a stream that holds
	// only the first bytes of it
	void sampleInShortStream(QuickTime::Version version, uint32 streamSize, Common::Array<int32> &reported, uint32 &pixel) {
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		builder.addSample('K', kBlue);
		MovieBuilder::Bytes bytes = builder.build();
		LoadedMovie movie(bytes, version);
		Host host(version, 32);
		FakeCodec codec;
		host.components().registerComponent(toyCodec(), QuickTime::ComponentInfo(), &codec);
		host.setBox(Common::Rect(16, 12));
		Common::MemoryReadStream shortStream(bytes.data(), streamSize);
		host.setStream(&shortStream);
		QuickTimeLegacy::VideoMedia video(host, movie.info(), movie.track());
		video.setBox(Common::Rect(16, 12));
		video.update();
		reported = host.reported;
		pixel = colorAt(host.output().surface().rawSurface(), host.display(), 3, 3);
	}

	void test_the_end_of_the_data_is_an_error() {
		for (uint v = 0; v < 3; v++) {
			// the file ends before the data of the only sample
			Common::Array<int32> reported;
			uint32 pixel = 0;
			sampleInShortStream(releases()[v], 7, reported, pixel);
			if (releases()[v] == QuickTime::kVersion1_1) {
				TS_ASSERT_EQUALS(reported.size(), 1u);
			} else {
				// the data handler reports its own error first
				TS_ASSERT_EQUALS(reported.size(), 2u);
				TS_ASSERT_EQUALS(reported[0], -2034);
			}

			TS_ASSERT_EQUALS(reported[reported.size() - 1], -2046);
		}
	}

	void test_a_sample_that_ends_past_the_data_is_read_whole_with_zeros_after_the_end() {
		for (uint v = 0; v < 3; v++) {
			// the data of the sample starts at offset 8, the file ends after its first byte: the
			// mode is there, the value is not
			Common::Array<int32> reported;
			uint32 pixel = 0xFFFFFFu;
			sampleInShortStream(releases()[v], 9, reported, pixel);
			TS_ASSERT_EQUALS(reported.size(), 0u);
			TS_ASSERT_EQUALS(pixel, colorOf(kWhite));
		}
	}

	void test_a_sample_after_one_of_no_bytes_is_decoded_from_the_bytes_that_were_read_before() {
		for (uint v = 0; v < 3; v++) {
			// the sample of no bytes ends where the next one starts, and the data of that offset is
			// thought to be in the buffer
			MovieBuilder builder;
			builder.addDescription("raw ", 24);
			builder.addSampleData(rawImage(16, 12, 0));
			builder.addSampleData(rawImage(16, 12, 40));
			builder.addSampleData(MovieBuilder::Bytes());
			builder.addSampleData(rawImage(16, 12, 80));
			Rig rig(releases()[v], 32, builder);
			rig.useBuiltinCodecs();
			rig.at(40);
			const uint32 second = rig.pixel(15, 11);
			rig.at(80);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			rig.at(120);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			TS_ASSERT_EQUALS(rig.pixel(15, 11), second);

			// seen alone, the fourth sample is another picture
			Rig alone(releases()[v], 32, builder);
			alone.useBuiltinCodecs();
			alone.at(120);
			TS_ASSERT_DIFFERS(alone.pixel(15, 11), second);
		}
	}

	// colour tables

	static MovieBuilder::Bytes tableDescription(uint depth, const uint16 *entries, uint count, uint flags = 0) {
		MovieBuilder::Bytes description = QuickTimeTestAtoms::videoDescription("tst1", 16, 12, depth, 0);
		QuickTimeTestAtoms::Writer table;
		table.u32(0).u16(flags).u16(count - 1);
		for (uint i = 0; i < count; i++)
			table.u16(entries[i * 4]).u16(entries[i * 4 + 1]).u16(entries[i * 4 + 2]).u16(entries[i * 4 + 3]);

		for (uint i = 0; i < table.size(); i++)
			description.push_back(table.data()[i]);

		const uint32 size = description.size();
		description[0] = size >> 24;
		description[1] = size >> 16;
		description[2] = size >> 8;
		description[3] = size;
		return description;
	}

	uint32 shownIndex(QuickTime::Version version, uint depth, int clutId, byte index) {
		MovieBuilder builder;
		builder.addDescription("tst1", depth, clutId);
		builder.addSample('K', index);
		Rig rig(version, 32, builder);
		rig.at(0);
		return rig.pixel(4, 4);
	}

	void test_the_standard_tables_serve_the_descriptions_that_name_them() {
		for (uint v = 0; v < 3; v++) {
			const QuickTime::Version version = releases()[v];
			// the default table of the depth (-1) and the grey ones
			TS_ASSERT_EQUALS(shownIndex(version, 2, -1, 1), 0xACACACu);
			TS_ASSERT_EQUALS(shownIndex(version, 2, -1, 3), 0x000000u);
			TS_ASSERT_EQUALS(shownIndex(version, 4, -1, 1), 0xFCF305u);
			TS_ASSERT_EQUALS(shownIndex(version, 4, -1, 12), 0xC0C0C0u);
			TS_ASSERT_EQUALS(shownIndex(version, 8, -1, 36), 0xCCFFFFu);
			TS_ASSERT_EQUALS(shownIndex(version, 8, -1, 215), 0xEE0000u);
			TS_ASSERT_EQUALS(shownIndex(version, 34, 0, 1), 0xAAAAAAu);
			TS_ASSERT_EQUALS(shownIndex(version, 36, 0, 1), 0xEEEEEEu);
			TS_ASSERT_EQUALS(shownIndex(version, 40, 0, 3), 0xFCFCFCu);
			// a table named by its id: the 4 colours for 8 bit data
			TS_ASSERT_EQUALS(shownIndex(version, 8, 2, 2), 0x555555u);
		}
	}

	void test_one_bit_data_is_black_and_white() {
		TS_ASSERT_EQUALS(shownIndex(QuickTime::kVersion2_12, 1, -1, 0), 0xFFFFFFu);
		TS_ASSERT_EQUALS(shownIndex(QuickTime::kVersion2_12, 1, -1, 1), 0x000000u);
	}

	void test_a_table_in_the_description_places_each_colour_at_its_value() {
		// not indexed: the entries say where they go, whatever their order; the colours are given
		// in 16 bits
		const uint16 entries[4 * 4] = {3, 0x1200, 0x3400, 0x5600, 1, 0xAB00, 0xCD00, 0xEF00, 0, 0xFFFF, 0x0000, 0x8000, 2, 0x0102, 0x0304, 0x0506};
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addRawDescription(tableDescription(8, entries, 4));
			for (uint i = 0; i < 6; i++)
				builder.addSample('K', i);

			Rig rig(releases()[v], 32, builder);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0xFF0080u);
			rig.at(40);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0xABCDEFu);
			rig.at(80);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0x010305u);
			// the converters of the releases before 2.12 leave out the last colour of the table
			rig.at(120);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), releases()[v] == QuickTime::kVersion2_12 ? 0x123456u : 0x000000u);
			// an index that no entry has is black
			rig.at(160);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0x000000u);
		}
	}

	void test_an_indexed_table_takes_its_entries_in_order() {
		const uint16 entries[3 * 4] = {9, 0x1100, 0x2200, 0x3300, 9, 0x4400, 0x5500, 0x6600, 9, 0x7700, 0x8800, 0x9900};
		MovieBuilder builder;
		builder.addRawDescription(tableDescription(4, entries, 3, 0x8000));
		builder.addSample('K', 0);
		builder.addSample('K', 2);
		Rig rig(QuickTime::kVersion2_12, 32, builder);
		rig.at(0);
		TS_ASSERT_EQUALS(rig.pixel(0, 0), 0x112233u);
		rig.at(40);
		TS_ASSERT_EQUALS(rig.pixel(0, 0), 0x778899u);
	}

	// scaling

	void test_a_box_of_twice_the_size_asks_for_the_double_scale() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('R', 0);
			Rig rig(releases()[v], 32, builder, Common::Rect(32, 24));
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
			TS_ASSERT_EQUALS(rig.codec.probes[0].asked, QuickTime::kOutputBitmap);
			TS_ASSERT(rig.codec.probes[0].matrix);
			TS_ASSERT_EQUALS(rig.codec.probes[0].scale, 0x20000);
			// the decompressor wanted raw output: the image is stretched to the box, every pixel
			// twice in each direction
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0xFFFFFFu);
			TS_ASSERT_EQUALS(rig.pixel(31, 1), 0xFFFFFFu);
			TS_ASSERT_EQUALS(rig.pixel(0, 2), 0xFFFFCCu);
			TS_ASSERT_EQUALS(rig.pixel(1, 3), 0xFFFFCCu);
			TS_ASSERT_EQUALS(rig.pixel(5, 20), 0xFFCC33u);
			TS_ASSERT_EQUALS(rig.pixel(5, 22), 0xFFCC00u);
			TS_ASSERT_EQUALS(rig.pixel(31, 23), 0xFFCC00u);
		}
	}

	void test_a_box_of_half_the_size_is_a_scaling_of_its_own_in_2_12_only() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('R', 0);
			Rig rig(releases()[v], 32, builder, Common::Rect(8, 6));
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
			if (releases()[v] == QuickTime::kVersion2_12) {
				TS_ASSERT_EQUALS(rig.codec.probes[0].asked, QuickTime::kOutputBitmap);
				TS_ASSERT_EQUALS(rig.codec.probes[0].scale, 0x8000);
			} else {
				// any other size: raw output and no scale for the releases that have no half
				TS_ASSERT_EQUALS(rig.codec.probes[0].asked, QuickTime::kOutputRaw);
				TS_ASSERT(!rig.codec.probes[0].matrix);
			}

			// the stretch takes every other row of the image
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0xFFFFFFu);
			TS_ASSERT_EQUALS(rig.pixel(7, 1), 0xFFFF99u);
			TS_ASSERT_EQUALS(rig.pixel(3, 5), 0xFFCC33u);
		}
	}

	void test_another_size_is_raw_output_and_the_matrix_depends_on_the_release() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('R', 0);
			Rig rig(releases()[v], 32, builder, Common::Rect(24, 18));
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
			TS_ASSERT_EQUALS(rig.codec.probes[0].asked, QuickTime::kOutputRaw);
			// 2.12 gives the scale matrix of every type, the 16 bit releases only the one of twice
			// the size
			TS_ASSERT_EQUALS(rig.codec.probes[0].matrix, releases()[v] == QuickTime::kVersion2_12);
			if (rig.codec.probes[0].matrix) {
				TS_ASSERT_EQUALS(rig.codec.probes[0].scale, 0x10000);
			}

			// 16.16 steps of 16 / 24: the destination rows 0, 2, 4 and 17 show the rows 0, 1, 2 and
			// 11 of the image
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0xFFFFFFu);
			TS_ASSERT_EQUALS(rig.pixel(0, 2), 0xFFFFCCu);
			TS_ASSERT_EQUALS(rig.pixel(0, 4), 0xFFFF99u);
			TS_ASSERT_EQUALS(rig.pixel(23, 17), 0xFFCC00u);
		}
	}

	void test_a_new_box_size_sets_the_decompressor_up_again_and_draws_again() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('K', kRed);
			builder.addSample('K', kBlue);
			Rig rig(releases()[v], 32, builder, Common::Rect(32, 24));
			rig.video->setBox(Common::Rect(16, 12));
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
			TS_ASSERT_EQUALS(rig.codec.probes[0].scale, releases()[v] == QuickTime::kVersion2_12 ? 0x10000 : 0);
			rig.video->setBox(Common::Rect(32, 24));
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 2u);
			TS_ASSERT_EQUALS(rig.codec.probes[1].scale, 0x20000);
			TS_ASSERT_EQUALS(rig.pixel(31, 23), colorOf(kRed));
		}
	}

	void test_a_display_writing_decompressor_fills_the_box_with_what_it_wrote() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('K', 7);
			// the 8 bit display: the decompressor writes the indices of its palette, which are
			// shown as they are
			Rig rig(releases()[v], 8, builder, Common::Rect(16, 12));
			rig.codec.answer = QuickTime::kOutputBitmap;
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
			TS_ASSERT_EQUALS(rig.codec.probes[0].asked, QuickTime::kOutputBitmap);
			TS_ASSERT_EQUALS(rig.codec.probes[0].bitmapType, QuickTime::kBitmapIndex8);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), 1u);
			TS_ASSERT_EQUALS(rig.codec.calls[0].outputType, QuickTime::kOutputBitmap);
			const byte *row = (const byte *)rig.host.output().surface().rawSurface().getBasePtr(0, 5);
			TS_ASSERT_EQUALS(row[3], 7);
			TS_ASSERT_EQUALS(rig.pixel(3, 5), 0xC0C0C0u);
		}
	}

	void test_the_display_depth_decides_the_type_of_the_bitmap_that_is_asked_for() {
		const struct {
			uint depth;
			uint8 type;
		} cases[] = {
			{1, QuickTime::kBitmapMono}, {2, QuickTime::kBitmapDib}, {4, QuickTime::kBitmapPacked4}, {8, QuickTime::kBitmapIndex8},
			{15, QuickTime::kBitmapRgb555}, {16, QuickTime::kBitmapRgb565}, {24, QuickTime::kBitmapRgb888}
		};
		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('K', 1);
			Rig rig(QuickTime::kVersion2_12, cases[i].depth, builder);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
			TS_ASSERT_EQUALS(rig.codec.probes[0].bitmapType, cases[i].type);
		}

		// 32 bits: the converters of 2.12 write BGRA, the 16 bit releases fall back to the DIB
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		builder.addSample('K', 1);
		Rig rig212(QuickTime::kVersion2_12, 32, builder);
		rig212.at(0);
		TS_ASSERT_EQUALS(rig212.codec.probes[0].bitmapType, QuickTime::kBitmapBgra32);
		Rig rig1(QuickTime::kVersion1_1, 32, builder);
		rig1.at(0);
		TS_ASSERT_EQUALS(rig1.codec.probes[0].bitmapType, QuickTime::kBitmapDib);
	}

	// empty edits and edits

	void test_an_empty_edit_fills_the_box_with_the_background() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			for (uint i = 0; i < 5; i++)
				builder.addSample('K', kGreen);

			builder.addEdit(80, -1);
			builder.addEdit(200, 0);
			Rig rig(releases()[v], 32, builder);
			const uint32 background = rig.host.display().format.RGBToColor(0x10, 0x20, 0x30);
			rig.host.output().setBackground(background);
			rig.host.output().surface().fillRect(Common::Rect(16, 12), 0x00FFFFFF);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), 0x102030u);
			TS_ASSERT_EQUALS(rig.pixel(15, 11), 0x102030u);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), 0u);
			rig.at(79);
			TS_ASSERT_EQUALS(rig.pixel(8, 6), 0x102030u);
			// the media starts when the edit does
			rig.at(80);
			TS_ASSERT_EQUALS(rig.pixel(8, 6), colorOf(kGreen));
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1*");
			// back in the gap: the box is cleared again
			rig.at(10);
			TS_ASSERT_EQUALS(rig.pixel(8, 6), 0x102030u);
		}
	}

	void test_after_an_empty_edit_the_releases_differ_in_what_they_set_up_again() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			for (uint i = 0; i < 5; i++)
				builder.addSample('K', kGreen);

			builder.addEdit(80, -1);
			builder.addEdit(200, 0);
			Rig rig(releases()[v], 32, builder);
			rig.at(80);
			rig.at(10);
			rig.at(120);
			if (releases()[v] == QuickTime::kVersion1_1) {
				// 1.1 keeps the description of the last sample that had one
				TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
				TS_ASSERT_EQUALS(rig.codec.closed, 0);
			} else {
				TS_ASSERT_EQUALS(rig.codec.probes.size(), 2u);
				TS_ASSERT_EQUALS(rig.codec.closed, 1);
			}
		}
	}

	void test_an_empty_stretch_is_cleared_once_from_2_01_on_and_once_for_each_empty_record_in_1_1() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			for (uint i = 0; i < 5; i++)
				builder.addSample('K', kGreen);

			builder.addEdit(40, -1);
			builder.addEdit(40, -1);
			builder.addEdit(200, 0);
			Rig rig(releases()[v], 32, builder);
			rig.at(0);
			rig.host.output().clearDamage();
			rig.at(10);
			TS_ASSERT(!rig.host.output().needsRender());
			// the second empty record
			rig.at(50);
			if (releases()[v] == QuickTime::kVersion1_1) {
				TS_ASSERT(rig.host.output().needsRender());
			} else {
				TS_ASSERT(!rig.host.output().needsRender());
			}

			// UpdateMovie draws it again
			rig.host.output().clearDamage();
			rig.video->invalidate();
			rig.at(50);
			TS_ASSERT(rig.host.output().needsRender());
		}
	}

	void test_an_empty_stretch_at_the_end_is_cleared_at_every_update_from_2_01_on() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			for (uint i = 0; i < 5; i++)
				builder.addSample('K', kGreen);

			builder.addEdit(200, 0);
			builder.addEdit(80, -1);
			Rig rig(releases()[v], 32, builder);
			rig.at(210);
			rig.host.output().clearDamage();
			rig.at(220);
			if (releases()[v] == QuickTime::kVersion1_1) {
				TS_ASSERT(!rig.host.output().needsRender());
			} else {
				TS_ASSERT(rig.host.output().needsRender());
			}
		}
	}

	void test_an_edit_that_starts_inside_a_run_of_delta_frames_decodes_from_its_key_frame() {
		for (uint v = 0; v < 3; v++) {
			// frames 1 to 12 as above; the movie plays the media from the start of frame 3 for 160
			// ticks
			MovieBuilder builder = deltaMovie();
			builder.addEdit(160, 80);
			Rig rig(releases()[v], 32, builder);
			rig.at(0);
			// the key frame and the frame 2 are decoded for frame 3, and none of them is shown
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2 3*");
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightMagenta));
			rig.at(120);
			// frame 6 is a key frame
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2 3* 6*");
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightMagenta));
			rig.at(40);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightCyan));
		}
	}

	void test_the_closing_record_shows_nothing() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, tenKeyFrames());
			rig.at(40);
			rig.host.output().surface().fillRect(Common::Rect(16, 12), 0x00123456);
			// a movie time that is the duration is past the last sample
			rig.at(400);
			TS_ASSERT_EQUALS(rig.pixel(3, 3), colorOf(kWhite));
		}
	}

	void test_nothing_is_drawn_outside_the_active_segment() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, tenKeyFrames());
			rig.host.setSegment(80, 240, 400);
			rig.at(40);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), 0u);
			rig.at(100);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), 1u);
			rig.at(240);
			TS_ASSERT_EQUALS(rig.codec.calls.size(), 1u);
			// a segment that reaches the end of the movie includes its last sample
			rig.host.setSegment(80, 400, 400);
			rig.at(399);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kWhite));
			TS_ASSERT_EQUALS(rig.codec.calls.size(), 2u);
		}
	}

	// scrub mode

	void test_scrub_mode_shows_key_frames_instead_of_decoding_the_ones_in_between() {
		// 2.12 takes the scrub bit as 1, the other releases as 2; 1.1 follows the key frames from
		// the first sample on
		const struct {
			QuickTime::Version version;
			uint32 hint;
			bool waits;
		} cases[] = {{QuickTime::kVersion1_1, 2, false}, {QuickTime::kVersion2_01, 2, true}, {QuickTime::kVersion2_12, 1, true}};
		for (uint c = 0; c < ARRAYSIZE(cases); c++) {
			Rig rig(cases[c].version, 32, deltaMovie());
			rig.video->setPlayHints(cases[c].hint, cases[c].hint);
			// frame 4: the first sample shown is the key frame before it in 1.1
			rig.at(40 * 3);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(cases[c].waits ? kLightCyan : kWhite));
			// frame 5: the key frame before it is not beyond what was shown
			rig.at(40 * 4);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kRed));
			// frame 8 is far from what was shown: the key frame 6 is shown instead
			rig.at(40 * 7);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightMagenta));
			// going back to frame 3: the next key frame at or after it, when that is before the one
			// shown last
			rig.at(40 * 7);
			rig.at(40 * 2);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightMagenta));
		}
	}

	void test_the_scrub_hint_is_a_bit_that_depends_on_the_release() {
		const struct {
			QuickTime::Version version;
			uint32 scrub;
			uint32 other;
		} cases[] = {{QuickTime::kVersion1_1, 2, 1}, {QuickTime::kVersion2_01, 2, 1}, {QuickTime::kVersion2_12, 1, 2}};
		for (uint c = 0; c < ARRAYSIZE(cases); c++) {
			// the bit that is not the scrub bit does nothing: frame 4 is decoded in full
			Rig rig(cases[c].version, 32, deltaMovie());
			rig.video->setPlayHints(cases[c].other, cases[c].other);
			rig.at(40 * 3);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightCyan));
			rig.at(40 * 10);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kLightCyan));

			// the mask decides what is changed; a flag outside it is not
			Rig second(cases[c].version, 32, deltaMovie());
			second.video->setPlayHints(cases[c].scrub, 0);
			second.at(40 * 3);
			second.at(40 * 10);
			TS_ASSERT_EQUALS(second.pixel(0, 0), colorOf(kLightCyan));
		}
	}

	void test_a_moved_box_is_drawn_again_in_2_12_only() {
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, tenKeyFrames(), Common::Rect(40, 30));
			rig.video->setBox(Common::Rect(0, 0, 16, 12));
			rig.at(40);
			const uint32 before = rig.pixel(24, 14);
			rig.video->setBox(Common::Rect(20, 10, 36, 22));
			rig.at(40);
			if (releases()[v] == QuickTime::kVersion2_12) {
				TS_ASSERT_EQUALS(rig.pixel(24, 14), colorOf(kLightYellow));
			} else {
				TS_ASSERT_EQUALS(rig.pixel(24, 14), before);
			}
		}
	}

	// bands

	void test_a_decompressor_that_decodes_in_bands_is_called_band_by_band() {
		MovieBuilder builder(512, 320);
		builder.addDescription("tst1", 8);
		builder.addSample('R', 0);
		builder.addSample('R', 0);
		Rig rig(QuickTime::kVersion2_12, 32, builder, Common::Rect(512, 320));
		rig.codec.bandMinimum = 64;
		rig.codec.bandIncrement = 8;
		rig.at(0);
		// the buffer of the original holds 256 rows of this image: two bands
		TS_ASSERT_EQUALS(rig.codec.calls.size(), 2u);
		if (rig.codec.calls.size() == 2) {
			TS_ASSERT_EQUALS(rig.codec.calls[0].startRow, 0);
			TS_ASSERT_EQUALS(rig.codec.calls[0].stopRow, 256);
			TS_ASSERT(rig.codec.calls[0].firstBand);
			TS_ASSERT_EQUALS(rig.codec.calls[1].startRow, 256);
			TS_ASSERT_EQUALS(rig.codec.calls[1].stopRow, 320);
			TS_ASSERT(!rig.codec.calls[1].firstBand);
		}

		// the whole image was shown: row y holds the index y, modulo 256
		TS_ASSERT_EQUALS(rig.pixel(0, 0), 0xFFFFFFu);
		TS_ASSERT_EQUALS(rig.pixel(511, 255), 0x000000u);
		TS_ASSERT_EQUALS(rig.pixel(0, 256), 0xFFFFFFu);
		TS_ASSERT_EQUALS(rig.pixel(7, 300), 0xCCCC99u);
		TS_ASSERT_EQUALS(rig.pixel(511, 319), 0xCC3366u);

		// the image of a banded frame is not kept: drawing it again decodes it again
		rig.video->invalidate();
		rig.at(0);
		TS_ASSERT_EQUALS(rig.codec.calls.size(), 4u);
	}

	void test_a_scaled_image_in_bands_is_stretched_band_by_band() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder(512, 320);
			builder.addDescription("tst1", 8);
			builder.addSample('R', 0);

			// the picture at the size of the image: row y shows the colour of the index y
			Rig plain(releases()[v], 32, builder, Common::Rect(512, 320));
			plain.codec.bandMinimum = 64;
			plain.codec.bandIncrement = 8;
			plain.at(0);

			// in a box of 224 rows the player stretches the raw pixels; the buffer holds 256 rows:
			// two bands
			Rig scaled(releases()[v], 32, builder, Common::Rect(512, 224));
			scaled.codec.bandMinimum = 64;
			scaled.codec.bandIncrement = 8;
			scaled.at(0);
			TS_ASSERT_EQUALS(scaled.codec.calls.size(), 2u);

			// the rows of the box that each band takes are rounded on their own
			const int split = (int)(((((uint32)224 << 16) / 320) * 256 + 0x8000) >> 16);
			uint differing = 0;
			for (int y = 0; y < 224; y++) {
				uint32 source;
				if (y < split)
					source = ((((uint32)256 << 16) / split) * (uint32)y) >> 16;
				else
					source = 256 + ((((uint32)64 << 16) / (224 - split)) * (uint32)(y - split) >> 16);

				if (scaled.pixel(0, y) != plain.pixel(0, source))
					differing++;
			}

			TS_ASSERT_EQUALS(differing, 0u);
			// a stretch of the whole image would take another row at y = 100
			TS_ASSERT_DIFFERS(plain.pixel(0, 142), plain.pixel(0, 143));
		}
	}

	void test_after_a_frame_drawn_in_bands_1_1_goes_on_only_for_a_codec_that_does_not_depend_on_the_frame_before() {
		for (uint depends = 0; depends < 2; depends++) {
			for (uint v = 0; v < 3; v++) {
				Rig rig(releases()[v], 32, deltaMovie());
				rig.codec.bandMinimum = 4;
				rig.codec.bandIncrement = 4;
				rig.codec.formatFlags = depends ? 0x2000 : 0;
				rig.at(0);
				rig.at(40);
				rig.at(80);
				// a frame in bands leaves no image to go on from: the others decode from the key
				// frame again, 1.1 does so for the codecs that say their frames depend on the one
				// before and goes on from the sample decoded before the last one for the others
				if (releases()[v] == QuickTime::kVersion1_1 && !depends) {
					TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1* 1 2* 2 3*");
				} else {
					TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1* 1 2* 1 2 3*");
				}
			}
		}
	}

	void test_an_image_that_fits_the_buffer_is_decoded_in_one_call_whatever_the_decompressor_says() {
		MovieBuilder builder;
		builder.addDescription("tst1", 8);
		builder.addSample('R', 0);
		Rig rig(QuickTime::kVersion2_12, 32, builder);
		rig.codec.bandMinimum = 4;
		rig.codec.bandIncrement = 4;
		rig.at(0);
		TS_ASSERT_EQUALS(rig.codec.calls.size(), 1u);
		TS_ASSERT_EQUALS(rig.codec.calls[0].stopRow, 12);
		TS_ASSERT_EQUALS(rig.pixel(3, 11), 0xFFCC00u);
	}

	void test_a_new_palette_sets_the_decoder_up_again_and_draws_again() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('K', kRed);
			builder.addSample('K', kRed);
			Rig rig(releases()[v], 8, builder);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);
			// red in the colours of the system: the red and the green differ
			const uint32 before = rig.pixel(3, 3);
			TS_ASSERT_DIFFERS((before >> 16) & 0xFF, (before >> 8) & 0xFF);

			// the display now has a ramp of greys; the output hears of it through its palette
			byte greys[256 * 3];
			for (uint i = 0; i < 256; i++)
				greys[i * 3] = greys[i * 3 + 1] = greys[i * 3 + 2] = (byte)i;

			memcpy(rig.host.mutableOptions().display.palette, greys, sizeof(greys));
			rig.host.output().setPalette(greys, 0, 256);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 2u);
			const uint32 after = rig.pixel(3, 3);
			TS_ASSERT_EQUALS((after >> 16) & 0xFF, (after >> 8) & 0xFF);
			TS_ASSERT_EQUALS((after >> 8) & 0xFF, after & 0xFF);

			// the same palette again is not a change
			rig.host.output().setPalette(greys, 0, 256);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 2u);
		}
	}

	// late frames

	// The original gives up the catching up as soon as the clock is at the time when the next key
	// frame is due, whatever the host: with Options::dropLateFrames the clock that it reads is the
	// live one, otherwise the one of the task (a CPU that decodes at no cost)
	void test_the_catching_up_stops_when_the_next_key_frame_is_due() {
		for (uint v = 1; v < 3; v++) {
			for (uint live = 0; live < 2; live++) {
				Rig rig(releases()[v], 32, deltaMovie());
				rig.host.mutableOptions().dropLateFrames = live != 0;
				rig.host.mutableTimeBase().init(600, 480, 0x10000);
				rig.host.mutableTimeBase().setRate(0x10000);
				rig.host.mutableTimeBase().restart(0, 0);
				rig.host.setRate(0x10000);
				rig.at(40);
				TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2*");
				// frame 5 is wanted while the key frame 6 is due at 333 ms: the clock is past it
				rig.host.manualClock().set(400);
				rig.at(160);
				TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2* 3");
				// every call goes on from the sample that was decoded last
				rig.at(160);
				TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2* 3 4");
				rig.at(160);
				TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2* 3 4 5*");
				TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(kRed));
			}
		}
	}

	void test_1_1_catches_up_to_the_sample_whatever_the_clock_says() {
		for (uint live = 0; live < 2; live++) {
			Rig rig(QuickTime::kVersion1_1, 32, deltaMovie());
			rig.host.mutableOptions().dropLateFrames = live != 0;
			rig.host.mutableTimeBase().init(600, 480, 0x10000);
			rig.host.mutableTimeBase().setRate(0x10000);
			rig.host.mutableTimeBase().restart(0, 0);
			rig.host.setRate(0x10000);
			rig.host.manualClock().set(400);
			rig.at(160);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2 3 4 5*");
		}
	}

	void test_a_clock_before_the_next_key_frame_does_not_stop_the_catching_up() {
		for (uint live = 0; live < 2; live++) {
			Rig rig(QuickTime::kVersion2_12, 32, deltaMovie());
			rig.host.mutableOptions().dropLateFrames = live != 0;
			rig.host.mutableTimeBase().init(600, 480, 0x10000);
			rig.host.mutableTimeBase().setRate(0x10000);
			rig.host.mutableTimeBase().restart(0, 0);
			rig.host.setRate(0x10000);
			rig.host.manualClock().set(332);
			rig.at(160);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), "1 2 3 4 5*");
		}
	}

	void test_the_catching_up_reads_the_live_clock_only_when_the_host_asks_for_it() {
		// the task started at 0 and the live clock is at 400, past the key frame that is due at 333
		for (uint live = 0; live < 2; live++) {
			Rig rig(QuickTime::kVersion2_12, 32, deltaMovie());
			rig.host.mutableOptions().dropLateFrames = live != 0;
			rig.host.mutableTimeBase().init(600, 480, 0x10000);
			rig.host.mutableTimeBase().setRate(0x10000);
			rig.host.mutableTimeBase().restart(0, 0);
			rig.host.setRate(0x10000);
			rig.host.manualClock().set(400);
			rig.host.setTaskClock(0);
			rig.at(160);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), (live ? "1" : "1 2 3 4 5*"));
		}

		// the task started late and the live clock stands still
		for (uint live = 0; live < 2; live++) {
			Rig rig(QuickTime::kVersion2_12, 32, deltaMovie());
			rig.host.mutableOptions().dropLateFrames = live != 0;
			rig.host.mutableTimeBase().init(600, 480, 0x10000);
			rig.host.mutableTimeBase().setRate(0x10000);
			rig.host.mutableTimeBase().restart(0, 0);
			rig.host.setRate(0x10000);
			rig.host.manualClock().set(0);
			rig.host.setTaskClock(400);
			rig.at(160);
			TS_ASSERT_EQUALS(describeCalls(rig.codec.calls), (live ? "1 2 3 4 5*" : "1"));
		}
	}

	void test_frames_are_never_dropped_when_the_movie_is_stopped() {
		for (uint live = 0; live < 2; live++) {
			Rig stopped(QuickTime::kVersion2_12, 32, deltaMovie());
			stopped.host.mutableOptions().dropLateFrames = live != 0;
			stopped.host.manualClock().set(100000);
			stopped.at(160);
			TS_ASSERT_EQUALS(describeCalls(stopped.codec.calls), "1 2 3 4 5*");
		}
	}

	// sizes that cannot be drawn

	void test_an_image_of_no_size_is_an_error() {
		MovieBuilder builder(0, 0);
		builder.addDescription("tst1", 8);
		builder.addSample('K', 1);
		Rig rig(QuickTime::kVersion2_12, 32, builder);
		rig.at(0);
		TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
		TS_ASSERT_EQUALS(rig.host.reported[0], -2034);
	}

	void test_an_image_that_is_too_large_is_an_error_and_is_not_allocated() {
		MovieBuilder builder(60000, 60000);
		builder.addDescription("tst1", 8);
		builder.addSample('K', 1);
		Rig rig(QuickTime::kVersion2_12, 32, builder);
		rig.at(0);
		TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
		TS_ASSERT_EQUALS(rig.host.reported[0], -108);
	}

	void test_a_movie_that_plays_shows_the_sample_of_the_clock() {
		const byte expected[10] = {kWhite, kLightYellow, kLightMagenta, kLightCyan, kRed, kGreen, kBlue, kGrey, kBlack, kWhite};
		for (uint v = 0; v < 3; v++) {
			Rig rig(releases()[v], 32, tenKeyFrames());
			rig.host.followClock(true);
			rig.host.setSegment(0, 400, 400);
			rig.host.mutableTimeBase().init(600, 400, 0x10000);
			rig.host.mutableTimeBase().setRate(0x10000);
			rig.host.mutableTimeBase().restart(0, 0);
			// SetMovieRate comes first, the player then looks for the sample close to the one it
			// has
			rig.video->setRate(0x10000);
			uint last = 0;
			for (uint32 ms = 0; ms < 700; ms++) {
				rig.host.manualClock().set(ms);
				rig.video->update();
				const uint frame = MIN<int32>(rig.host.playState().movieTime / 40, 9);
				TS_ASSERT_EQUALS(rig.pixel(2, 2), colorOf(expected[frame]));
				if (frame != last) {
					// the alarm is where the next sample starts
					QuickTime::TimeValue boundary = 0;
					TS_ASSERT(rig.video->nextBoundary(boundary, true));
					TS_ASSERT_EQUALS(boundary, (QuickTime::TimeValue)MIN<uint>(frame + 1, 10) * 40);
					last = frame;
				}
			}

			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			// every sample was decoded once
			TS_ASSERT_EQUALS(rig.codec.calls.size(), 10u);
		}
	}

	// samples of the codecs of the original

	static QuickTimeTestAtoms::Bytes rawImage(uint width, uint height, byte base) {
		QuickTimeTestAtoms::Bytes data;
		for (uint y = 0; y < height; y++) {
			for (uint x = 0; x < width; x++) {
				data.push_back((byte)(base + x * 16));
				data.push_back((byte)(y * 20));
				data.push_back((byte)(base + 7 * (x + y)));
			}
		}

		return data;
	}

	void test_raw_frames_are_shown_pixel_for_pixel() {
		const uint depths[] = {24, 32};
		for (uint v = 0; v < 3; v++) {
			for (uint d = 0; d < ARRAYSIZE(depths); d++) {
				MovieBuilder builder;
				builder.addDescription("raw ", 24);
				builder.addSampleData(rawImage(16, 12, 0));
				builder.addSampleData(rawImage(16, 12, 40));
				Rig rig(releases()[v], depths[d], builder);
				rig.useBuiltinCodecs();
				rig.at(0);
				TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
				for (int y = 0; y < 12; y++) {
					for (int x = 0; x < 16; x++)
						TS_ASSERT_EQUALS(rig.pixel(x, y), ((uint32)(byte)(x * 16) << 16) | ((uint32)(byte)(y * 20) << 8) | (byte)(7 * (x + y)));
				}

				rig.at(40);
				TS_ASSERT_EQUALS(rig.pixel(15, 11), ((uint32)(byte)(40 + 15 * 16) << 16) | ((uint32)(byte)(11 * 20) << 8) | (byte)(40 + 7 * 26));
			}
		}
	}

	void test_raw_frames_at_a_display_of_15_bits_keep_five_bits_of_each_colour() {
		MovieBuilder builder;
		builder.addDescription("raw ", 24);
		builder.addSampleData(rawImage(16, 12, 0));
		Rig rig(QuickTime::kVersion2_12, 15, builder);
		rig.useBuiltinCodecs();
		rig.at(0);
		for (int y = 0; y < 12; y++) {
			for (int x = 0; x < 16; x++) {
				byte red, green, blue;
				const QuickTime::DisplayModel &display = rig.host.display();
				display.format.colorToRGB(display.format.RGBToColor((byte)(x * 16), (byte)(y * 20), (byte)(7 * (x + y))), red, green, blue);
				TS_ASSERT_EQUALS(rig.pixel(x, y), ((uint32)red << 16) | ((uint32)green << 8) | blue);
			}
		}
	}

	void test_a_sample_of_no_bytes_leaves_the_image_as_it_was() {
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("raw ", 24);
			builder.addSampleData(rawImage(16, 12, 0));
			builder.addSampleData(MovieBuilder::Bytes());
			Rig rig(releases()[v], 32, builder);
			rig.useBuiltinCodecs();
			rig.at(0);
			const uint32 first = rig.pixel(5, 5);
			rig.at(40);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			TS_ASSERT_EQUALS(rig.pixel(5, 5), first);
		}
	}

	// Cinepak writes the bitmap of the display

	static MovieBuilder cinepakMovie() {
		MovieBuilder builder;
		builder.addDescription("cvid", 24);
		builder.addSampleData(cinepakFrame(true));
		builder.addSampleData(cinepakFrame(false), 1, false);
		return builder;
	}

	void test_cinepak_frames_are_drawn_through_the_bitmap_of_the_display() {
		const uint depths[] = {24, 32};
		for (uint v = 0; v < 3; v++) {
			for (uint d = 0; d < ARRAYSIZE(depths); d++) {
				World world;
				Rig rig(releases()[v], depths[d], cinepakMovie());
				rig.useBuiltinCodecs();
				rig.at(0);
				TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
				TS_ASSERT_EQUALS(rig.pixel(3, 2), 0x646464u);
				TS_ASSERT_EQUALS(rig.pixel(15, 11), 0x646464u);
				// the frame after it is decoded on top of the key frame
				rig.at(40);
				TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
				TS_ASSERT_EQUALS(rig.pixel(0, 0), 0x646464u);
				TS_ASSERT_EQUALS(rig.pixel(15, 7), 0x646464u);
				TS_ASSERT_EQUALS(rig.pixel(0, 8), 0xC8C8C8u);
				TS_ASSERT_EQUALS(rig.pixel(15, 11), 0xC8C8C8u);
				// and a seek to it does the same
				Rig seek(releases()[v], depths[d], cinepakMovie());
				seek.useBuiltinCodecs();
				seek.at(40);
				TS_ASSERT_EQUALS(seek.pixel(0, 0), 0x646464u);
				TS_ASSERT_EQUALS(seek.pixel(15, 11), 0xC8C8C8u);
			}
		}
	}

	void test_cinepak_frames_are_scaled_by_the_decompressor_or_by_the_display() {
		for (uint v = 0; v < 3; v++) {
			World world;
			// twice the size: all the releases have a decompressor that writes it
			Rig doubled(releases()[v], 32, cinepakMovie(), Common::Rect(32, 24));
			doubled.useBuiltinCodecs();
			doubled.at(40);
			TS_ASSERT_EQUALS(doubled.host.reported.size(), 0u);
			TS_ASSERT_EQUALS(doubled.pixel(0, 0), 0x646464u);
			TS_ASSERT_EQUALS(doubled.pixel(31, 15), 0x646464u);
			TS_ASSERT_EQUALS(doubled.pixel(0, 16), 0xC8C8C8u);
			TS_ASSERT_EQUALS(doubled.pixel(31, 23), 0xC8C8C8u);

			// half the size: the decompressor of 2.12 writes it, the others leave it to the
			// display; a display of 24 bits has a writer in 2.12, a display of 32 bits has none
			for (uint depth = 24; depth <= 32; depth += 8) {
				Rig halved(releases()[v], depth, cinepakMovie(), Common::Rect(8, 6));
				halved.useBuiltinCodecs();
				halved.at(40);
				TS_ASSERT_EQUALS(halved.host.reported.size(), 0u);
				TS_ASSERT_EQUALS(halved.pixel(0, 0), 0x646464u);
				TS_ASSERT_EQUALS(halved.pixel(7, 3), 0x646464u);
				TS_ASSERT_EQUALS(halved.pixel(0, 4), 0xC8C8C8u);
				TS_ASSERT_EQUALS(halved.pixel(7, 5), 0xC8C8C8u);
			}
		}
	}

	void test_after_an_error_1_1_forgets_what_it_showed_and_the_other_releases_do_not() {
		const struct {
			QuickTime::Version version;
			uint32 hint;
			uint32 expected;
		} cases[] = {{QuickTime::kVersion1_1, 2, kWhite}, {QuickTime::kVersion2_01, 2, kLightCyan}, {QuickTime::kVersion2_12, 1, kLightCyan}};
		for (uint c = 0; c < ARRAYSIZE(cases); c++) {
			// frames 1 to 12 as above, the key frames 1, 6 and 11, but frame 8 cannot be decoded
			MovieBuilder builder;
			builder.addDescription("tst1", 8);
			builder.addSample('K', kWhite);
			builder.addSample('D', 1, 1, false);
			builder.addSample('D', 5, 1, false);
			builder.addSample('D', 30, 1, false);
			builder.addSample('D', 179, 1, false);
			builder.addSample('K', kLightMagenta);
			builder.addSample('D', 30, 1, false);
			builder.addSample('E', 0, 1, false);
			builder.addSample('D', 10, 1, false);
			builder.addSample('D', 30, 1, false);
			builder.addSample('K', kLightCyan);
			builder.addSample('D', 179, 1, false);
			Rig rig(cases[c].version, 32, builder);
			rig.video->setPlayHints(cases[c].hint, cases[c].hint);
			rig.at(40 * 6);
			// the second update of 2.12 shows the sample again and forgets what was shown
			rig.at(40 * 6);
			rig.at(40 * 7);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
			// scrubbing back to frame 3: 1.1 starts again at the key frame 1, the others go to the
			// key frame 6, which failed
			rig.at(40 * 2);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 1u);
			TS_ASSERT_EQUALS(rig.pixel(0, 0), colorOf(cases[c].expected));
		}
	}

	void test_a_display_whose_palette_follows_the_movie_takes_the_table_of_the_track() {
		const uint16 first[2 * 4] = {0, 0xFF00, 0x0000, 0x8000, 1, 0xAB00, 0xCD00, 0xEF00};
		const uint16 second[2 * 4] = {0, 0x1100, 0x2200, 0x3300, 1, 0x4400, 0x5500, 0x6600};
		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addRawDescription(tableDescription(8, first, 2));
			builder.addRawDescription(tableDescription(8, second, 2));
			builder.addSample('K', 1, 1);
			builder.addSample('K', 0, 1);
			builder.addSample('K', 0, 2);
			Rig rig(releases()[v], 8, builder, Common::Rect(16, 12), QuickTime::DisplayModel::kPaletteMovie);
			const uint16 seed = rig.host.output().paletteSeed();
			rig.at(0);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			// the indices go through and the palette is the table of the track
			TS_ASSERT_EQUALS(rig.host.output().surface().getPixel(3, 3), 1u);
			const byte *palette = rig.host.output().palette();
			TS_ASSERT_EQUALS(palette[0], 0xFF);
			TS_ASSERT_EQUALS(palette[1], 0x00);
			TS_ASSERT_EQUALS(palette[2], 0x80);
			TS_ASSERT_EQUALS(palette[3], 0xAB);
			TS_ASSERT_EQUALS(palette[4], 0xCD);
			TS_ASSERT_EQUALS(palette[5], 0xEF);
			TS_ASSERT_EQUALS(rig.host.output().paletteSeed(), (uint16)(seed + 1));

			// the same table again changes nothing, and the player does not set the decoder up for
			// its own change
			rig.at(40);
			TS_ASSERT_EQUALS(rig.host.output().surface().getPixel(3, 3), 0u);
			TS_ASSERT_EQUALS(rig.host.output().paletteSeed(), (uint16)(seed + 1));
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 1u);

			// another description has another table
			rig.at(80);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			palette = rig.host.output().palette();
			TS_ASSERT_EQUALS(palette[0], 0x11);
			TS_ASSERT_EQUALS(palette[3], 0x44);
			TS_ASSERT_EQUALS(palette[5], 0x66);
			TS_ASSERT_EQUALS(rig.host.output().paletteSeed(), (uint16)(seed + 2));
			TS_ASSERT_EQUALS(rig.codec.probes.size(), 2u);
		}
	}

	// The releases from 2.01 realize the table of the movie in place of the standard table that a description names
	void test_a_display_whose_palette_follows_the_movie_takes_the_color_table_of_the_movie_for_a_standard_table() {
		QuickTime::ColorTable table;
		for (uint i = 0; i < 2; i++) {
			QuickTime::ColorTableEntry entry;
			entry.value = (uint16)i;
			entry.red = i ? 0xAB00 : 0xFF00;
			entry.green = i ? 0xCD00 : 0x0000;
			entry.blue = i ? 0xEF00 : 0x8000;
			table.entries.push_back(entry);
		}

		for (uint v = 0; v < 3; v++) {
			MovieBuilder builder;
			builder.addDescription("tst1", 8, -1);
			builder.addSample('K', 1);
			Rig rig(releases()[v], 8, builder, Common::Rect(16, 12), QuickTime::DisplayModel::kPaletteMovie, &table);
			rig.at(0);
			TS_ASSERT_EQUALS(rig.host.reported.size(), 0u);
			const byte *palette = rig.host.output().palette();
			const bool taken = palette[3] == 0xAB && palette[4] == 0xCD && palette[5] == 0xEF;
			TS_ASSERT_EQUALS(taken, v > 0);
		}

		// A display with a palette of its own does not take it, whatever the release
		MovieBuilder builder;
		builder.addDescription("tst1", 8, -1);
		builder.addSample('K', 1);
		Rig other(QuickTime::kVersion2_12, 8, builder, Common::Rect(16, 12), QuickTime::DisplayModel::kPaletteSystem, &table);
		other.at(0);
		TS_ASSERT(memcmp(other.host.output().palette(), other.host.display().palette, 256 * 3) == 0);
	}

	void test_a_display_with_its_own_palette_keeps_it() {
		const uint16 entries[2 * 4] = {0, 0xFF00, 0x0000, 0x8000, 1, 0xAB00, 0xCD00, 0xEF00};
		MovieBuilder builder;
		builder.addRawDescription(tableDescription(8, entries, 2));
		builder.addSample('K', 1);
		Rig rig(QuickTime::kVersion2_12, 8, builder);
		const uint16 seed = rig.host.output().paletteSeed();
		rig.at(0);
		TS_ASSERT_EQUALS(rig.host.output().paletteSeed(), seed);
		TS_ASSERT(memcmp(rig.host.output().palette(), rig.host.display().palette, 256 * 3) == 0);
	}
};
