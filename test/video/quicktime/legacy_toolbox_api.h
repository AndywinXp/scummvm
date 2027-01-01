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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_TOOLBOX_API_H
#define TEST_VIDEO_QUICKTIME_LEGACY_TOOLBOX_API_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_controller.h"
#include "video/quicktime/legacy/errors.h"

// What the toolbox of the earlier releases answers about a movie, a track and its media through the public Movie and Track: the
// values of the header, the tracks by type, the points of the box, the user data, the time scale and the language of a media, the
// samples of a video and of a sound track and the picture of a track. The movie of the tests is 160 by 120 pixels, 1200 units at 600 a second, with a picture every 40 units (100 bytes
// and more at 1000 and on, 200 apart) and a second of sound at 22050 frames a second.

namespace QuickTimeLegacyToolboxApiTest {

typedef QuickTimeLegacyControllerTest::World World;
using namespace QuickTimeTestAtoms;

static const QuickTime::Version kReleases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};

// A file of one video track and the user data of the movie
static Bytes fileWithUserData(const Bytes &udta) {
	TrackSpec video = videoTrack(30, 40);
	video.width = 160;
	video.height = 120;
	video.duration = 1200;
	video.descriptions[0] = videoDescription("rle ", 160, 120, 24);
	Bytes body = join(mvhd(600, 1200), trak(video));
	body = join(body, atom("udta", udta));
	return join(atom("mdat", Writer().zeros(20000).data()), atom("moov", body));
}

} // End of namespace QuickTimeLegacyToolboxApiTest

class QuickTimeLegacyToolboxApiTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacyToolboxApiTest::World World;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_header_values_are_the_ones_of_the_file_with_the_times_moved() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Movie &movie = world.movie();
			TS_ASSERT_EQUALS(movie.getCreationTime(), (uint32)(0xD0000000u - 3600u + 126230400u));
			TS_ASSERT_EQUALS(movie.getModificationTime(), (uint32)(0xD0000001u - 3600u + 126230400u));
			TS_ASSERT_EQUALS(movie.getPreferredRate(), 0x10000);
			TS_ASSERT_EQUALS(movie.getPreferredVolume(), 0x100);
			TS_ASSERT_EQUALS(movie.getPosterTime(), 33);
		}
	}

	void test_a_point_is_in_the_movie_when_it_is_in_its_box() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Movie &movie = world.movie();
			TS_ASSERT(movie.containsPoint(Common::Point(0, 0)));
			TS_ASSERT(movie.containsPoint(Common::Point(159, 119)));
			TS_ASSERT(!movie.containsPoint(Common::Point(160, 10)));
			TS_ASSERT(!movie.containsPoint(Common::Point(10, 120)));
			TS_ASSERT(!movie.containsPoint(Common::Point(-1, 10)));
		}
	}

	void test_the_tracks_are_found_by_the_type_of_their_media_in_the_releases_that_have_the_call() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Movie &movie = world.movie();
			const uint32 byType = 1;
			const uint32 enabledOnly = 4;
			QuickTime::Track *video = movie.trackOfType(1, MKTAG('v', 'i', 'd', 'e'), byType);
			QuickTime::Track *sound = movie.trackOfType(1, MKTAG('s', 'o', 'u', 'n'), byType);
			if (kReleases[r] < QuickTime::kVersion2_01) {
				TS_ASSERT(video == nullptr);
				continue;
			}

			TS_ASSERT(video != nullptr);
			TS_ASSERT(sound != nullptr);
			TS_ASSERT(video != sound);
			if (video)
				TS_ASSERT_EQUALS(video->mediaType(), MKTAG('v', 'i', 'd', 'e'));

			if (sound)
				TS_ASSERT_EQUALS(sound->mediaType(), MKTAG('s', 'o', 'u', 'n'));

			TS_ASSERT(movie.trackOfType(2, MKTAG('s', 'o', 'u', 'n'), byType) == nullptr);
			TS_ASSERT(movie.trackOfType(1, MKTAG('t', 'e', 'x', 't'), byType) == nullptr);
			TS_ASSERT(movie.trackOfType(1, MKTAG('v', 'i', 'd', 'e'), byType | enabledOnly) == video);

			// A track that is not enabled is left out when the flags say so
			if (video)
				video->setEnabled(false);

			TS_ASSERT(movie.trackOfType(1, MKTAG('v', 'i', 'd', 'e'), byType | enabledOnly) == nullptr);

			// A second video track is not a choice, the choice by characteristic is not there and the index counts from 1
			TS_ASSERT(movie.trackOfType(2, MKTAG('v', 'i', 'd', 'e'), byType) == nullptr);
			TS_ASSERT(movie.trackOfType(1, MKTAG('v', 'i', 'd', 'e'), 2) == nullptr);
			TS_ASSERT(movie.trackOfType(0, MKTAG('v', 'i', 'd', 'e'), byType) == nullptr);
		}
	}

	void test_the_media_of_a_track_says_its_time_scale_and_language_and_maps_the_movie_time() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Track *video = world.movie().track(0);
			QuickTime::Track *sound = world.movie().track(1);
			TS_ASSERT(video != nullptr);
			TS_ASSERT(sound != nullptr);
			if (!video || !sound)
				return;

			TS_ASSERT_EQUALS(video->id(), 1u);
			TS_ASSERT_EQUALS(sound->id(), 2u);

			if (kReleases[r] < QuickTime::kVersion2_01) {
				TS_ASSERT_EQUALS(video->mediaTimeScale(), 0);
				continue;
			}

			TS_ASSERT_EQUALS(video->mediaTimeScale(), 600);
			TS_ASSERT_EQUALS(sound->mediaTimeScale(), 22050);
			TS_ASSERT_EQUALS(video->mediaLanguage(), 0);
			TS_ASSERT_EQUALS(sound->trackTimeToMediaTime(600), 22050);
			TS_ASSERT_EQUALS(video->trackTimeToMediaTime(240), 240);

			// The releases answer nothing of the size of a track and never find a point in it
			QuickTime::Fixed width = 1, height = 1;
			video->dimensions(width, height);
			TS_ASSERT_EQUALS(width, 0);
			TS_ASSERT_EQUALS(height, 0);
			TS_ASSERT(!video->containsPoint(Common::Point(10, 10)));
		}
	}

	void test_the_samples_of_the_video_track_are_the_ones_of_the_table_in_the_media_time_scale() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Track *video = world.movie().track(0);
			QuickTime::MediaSample sample;
			if (kReleases[r] < QuickTime::kVersion2_01) {
				TS_ASSERT_EQUALS(video->mediaSample(0, false, sample), QuickTime::kBadComponentSelector);
				continue;
			}

			TS_ASSERT_EQUALS(video->mediaSample(0, true, sample), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sample.startTime, 0);
			TS_ASSERT_EQUALS(sample.duration, 40);
			TS_ASSERT_EQUALS(sample.dataSize, 100);
			TS_ASSERT_EQUALS(sample.fileOffset, 1000);
			TS_ASSERT_EQUALS(sample.data.size(), 100u);
			TS_ASSERT_EQUALS(sample.descriptionIndex, 1);
			TS_ASSERT_EQUALS(sample.sampleCount, 1);
			TS_ASSERT_EQUALS(sample.flags, 0);

			// A time in the second sample
			TS_ASSERT_EQUALS(video->mediaSample(55, false, sample), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sample.startTime, 40);
			TS_ASSERT_EQUALS(sample.dataSize, 101);
			TS_ASSERT_EQUALS(sample.fileOffset, 1200);
			TS_ASSERT(sample.data.empty());

			// The end of the movie and what is before it are no time of a sample
			TS_ASSERT_EQUALS(video->mediaSample(1200, false, sample), QuickTimeLegacy::kInvalidTime);
			TS_ASSERT_EQUALS(video->mediaSample(-1, false, sample), QuickTimeLegacy::kInvalidTime);

			const QuickTime::SampleDescription *description = video->sampleDescription(1);
			TS_ASSERT(description != nullptr);
			if (description)
				TS_ASSERT_EQUALS(description->format, MKTAG('r', 'l', 'e', ' '));

			TS_ASSERT(video->sampleDescription(0) == nullptr);
		}
	}

	void test_the_samples_of_the_sound_track_are_the_frames_of_its_piece_from_the_time_on() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 1; r < 3; r++) {
			// A fifth of a second: its frames are in the data of the file
			World world(kReleases[r], true, true, 120, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Track *sound = world.movie().track(1);
			QuickTime::MediaSample first;
			QuickTime::MediaSample later;
			TS_ASSERT_EQUALS(sound->mediaSample(0, false, first), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sound->mediaSample(100, true, later), QuickTime::kNoErr);

			TS_ASSERT_EQUALS(first.startTime, 0);
			TS_ASSERT_EQUALS(later.startTime, 100);
			TS_ASSERT_EQUALS(later.duration, 1);
			TS_ASSERT_EQUALS(later.descriptionIndex, 1);
			TS_ASSERT_EQUALS(later.sampleCount, first.sampleCount - 100);

			// The frames are 16 bit mono: two bytes each, and the place is 100 frames later
			TS_ASSERT_EQUALS(later.dataSize, later.sampleCount * 2);
			TS_ASSERT_EQUALS(later.fileOffset, first.fileOffset + 200);
			TS_ASSERT_EQUALS(later.data.size(), (uint)later.dataSize);

			// A time past the movie has no sample
			TS_ASSERT_EQUALS(sound->mediaSample(22050 * 3, false, later), QuickTimeLegacy::kInvalidTime);

			const QuickTime::SampleDescription *description = sound->sampleDescription(1);
			TS_ASSERT(description != nullptr);
			TS_ASSERT(sound->sampleDescription(2) == nullptr);
		}
	}

	void test_the_picture_of_a_track_is_that_of_the_movie_for_video_and_an_error_for_the_others() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Track *video = world.movie().track(0);
			QuickTime::Track *sound = world.movie().track(1);

			int32 soundError = 0;
			Graphics::Surface *none = sound->pictureAt(0, soundError);
			TS_ASSERT(none == nullptr);
			TS_ASSERT_EQUALS(soundError, QuickTimeLegacy::kInvalidTrack);

			// The video track makes what the movie makes
			int32 trackError = -1;
			int32 movieError = -1;
			Graphics::Surface *fromTrack = video->pictureAt(0, trackError);
			Graphics::Surface *fromMovie = world.movie().pictureAt(0, movieError);
			TS_ASSERT_EQUALS(trackError, movieError);
			TS_ASSERT_EQUALS(fromTrack != nullptr, fromMovie != nullptr);
			if (fromTrack) {
				fromTrack->free();
				delete fromTrack;
			}

			if (fromMovie) {
				fromMovie->free();
				delete fromMovie;
			}

			// A time outside the movie is no time for a picture
			int32 error = 0;
			Graphics::Surface *late = world.movie().pictureAt(5000, error);
			TS_ASSERT(late == nullptr);
			TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidTime);
		}
	}

	void test_the_user_data_is_sorted_by_the_type_read_backwards_and_counted_from_one() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Bytes udta = join(atom("name", Writer().tag("abcd").data()), atom("zzzz", Writer().tag("1234").data()),
				atom("name", Writer().tag("efgh").data()), atom("aaab", Writer().tag("5678").data()));
			Bytes bytes = fileWithUserData(udta);

			QuickTimeLegacyTest::ManualClock clock;
			QuickTime::Options options;
			options.timeSource = &clock;
			options.display = QuickTime::DisplayModel::forDepth(32);
			Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(kReleases[r], options));
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				return;

			QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(bytes.data(), bytes.size()), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			const QuickTime::OSType name = MKTAG('n', 'a', 'm', 'e');
			const QuickTime::OSType zzzz = MKTAG('z', 'z', 'z', 'z');
			const QuickTime::OSType aaab = MKTAG('a', 'a', 'a', 'b');
			QuickTime::UserDataView data = movie->userData();

			TS_ASSERT_EQUALS(data.countType(name), 2);
			QuickTime::ComponentResult error = 0;
			TS_ASSERT_EQUALS(data.countType(MKTAG('n', 'o', 'n', 'e'), &error), 0);
			TS_ASSERT_EQUALS(error, QuickTime::kUserDataItemNotFound);

			// The order is that of the type with its letters reversed, as a signed number: 'baaa' < 'eman' < 'zzzz' is the order
			// of 'aaab', 'name' and 'zzzz'
			TS_ASSERT_EQUALS(data.nextType(0), aaab);
			TS_ASSERT_EQUALS(data.nextType(aaab), name);
			TS_ASSERT_EQUALS(data.nextType(name), zzzz);
			TS_ASSERT_EQUALS(data.nextType(zzzz, &error), (QuickTime::OSType)0);
			TS_ASSERT_EQUALS(error, QuickTime::kUserDataItemNotFound);

			Common::Array<byte> item;
			TS_ASSERT_EQUALS(data.item(name, 1, item), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(item[0], 'a');
			TS_ASSERT_EQUALS(data.item(name, 2, item), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(item[0], 'e');
			TS_ASSERT_EQUALS(data.item(name, 3, item), QuickTime::kUserDataItemNotFound);
			TS_ASSERT_EQUALS(data.item(name, 0, item), QuickTime::kUserDataItemNotFound);

			// There is no call that reads a value of the exact size of an item
			char buffer[4];
			TS_ASSERT_EQUALS(data.itemValue(name, 1, buffer, 4), QuickTime::kUserDataParamErr);
			runtime->closeMovie(movie);
		}
	}

	void test_the_text_of_the_user_data_is_read_record_by_record() {
		using namespace QuickTimeLegacyToolboxApiTest;
		Bytes first = Writer().u16(3).u16(0).u8('a').u8('b').u8('c').u16(2).u16(7).u8('x').u8('y').data();
		Bytes second = Writer().u16(50).u16(1).u8('z').data();
		Bytes bytes = fileWithUserData(join(atom("cprt", first), atom("cprt", second)));

		QuickTimeLegacyTest::ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		options.display = QuickTime::DisplayModel::forDepth(32);
		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
		QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(bytes.data(), bytes.size()), DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		const QuickTime::OSType cprt = MKTAG('c', 'p', 'r', 't');
		QuickTime::UserDataView data = movie->userData();
		Common::String text;
		TS_ASSERT_EQUALS(data.text(cprt, 1, 0, text), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(text, "abc");

		// The records follow each other, and the tag that no record has is not found
		TS_ASSERT_EQUALS(data.text(cprt, 1, 7, text), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(text, "xy");
		TS_ASSERT_EQUALS(data.text(cprt, 1, 9, text), QuickTime::kUserDataItemNotFound);

		// A record that does not fit its item is no record
		TS_ASSERT_EQUALS(data.text(cprt, 2, 9, text), QuickTime::kUserDataBadMovie);
		TS_ASSERT_EQUALS(data.text(cprt, 3, 0, text), QuickTime::kUserDataItemNotFound);
		runtime->closeMovie(movie);
	}
};

#endif
