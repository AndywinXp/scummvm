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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_TOOLBOX_API_H
#define TEST_VIDEO_QUICKTIME_MODERN_TOOLBOX_API_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/common/region.h"

// The questions that the original asks of a movie and of its tracks and media, through the public Movie and Track of the runtime:
// the header of the movie, the tracks by id and by type, what a track and its media say about themselves, the points that are in a movie
// and in a track, the user data, the samples of a media, the preview and the poster, and the pictures. The handlers of these movies draw
// nothing, so the pictures are looked at for their size and for what they leave of the movie as it was.

namespace QuickTimeModernToolboxApiTest {

using namespace QuickTimeTestAtoms;

static const QuickTime::Version kReleases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

// A movie of 1200 units at 600 a second with the values of the header that the tests read
struct Header {
	uint32 rate;
	uint32 volume;
	uint32 previewTime;
	uint32 previewDuration;
	uint32 posterTime;
	uint32 selectionTime;
	uint32 selectionDuration;
	Header() : rate(0x20000), volume(0x180), previewTime(300), previewDuration(600), posterTime(450), selectionTime(100), selectionDuration(200) {}
};

static Bytes file(const QuickTimeModernMovieTest::Tracks &tracks, const Header &h, const Bytes &udta = Bytes()) {
	Writer w;
	w.u32(0).u32(0xD0000000).u32(0xD0000001).u32(600).u32(1200).u32(h.rate).u16(h.volume).zeros(10);
	const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
	for (int i = 0; i < 9; i++)
		w.u32(matrix[i]);

	w.u32(h.previewTime).u32(h.previewDuration).u32(h.posterTime).u32(h.selectionTime).u32(h.selectionDuration).u32(0).u32(100);
	Bytes body = atom("mvhd", w.data());
	for (uint i = 0; i < tracks.size(); i++)
		body = join(body, trak(tracks[i]));

	if (!udta.empty())
		body = join(body, atom("udta", udta));

	return join(atom("mdat", Writer().zeros(64).data()), atom("moov", body));
}

static QuickTimeModernMovieTest::Tracks oneTrack() {
	QuickTimeModernMovieTest::Tracks tracks;
	tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
	return tracks;
}

static QuickTime::Region rect(int left, int top, int right, int bottom) {
	return QuickTime::Region(Common::Rect(left, top, right, bottom));
}

// The procedure of the preview: it stops the preview after a number of calls, or lets the clock run
struct Preview {
	QuickTimeModernMovieTest::ManualClock *ticker;
	QuickTimeModern::ModernMovie *movie;
	uint calls;
	uint stopAfter;
	bool previewing;
	QuickTime::TimeValue firstTime;

	Preview() : ticker(nullptr), movie(nullptr), calls(0), stopAfter(0), previewing(false), firstTime(-1) {}

	static bool callOut(void *refCon) {
		Preview *self = static_cast<Preview *>(refCon);
		if (!self->calls) {
			self->firstTime = self->movie->getCurrentTime();
			self->previewing = self->movie->getPreviewMode();
		}

		self->calls++;
		self->ticker->advance(500);
		return self->stopAfter && self->calls >= self->stopAfter;
	}
};

} // End of namespace QuickTimeModernToolboxApiTest

class QuickTimeModernToolboxApiTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernMovieTest::Tracks Tracks;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_header_of_the_movie_is_read_and_changed() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT_EQUALS(movie->getCreationTime(), 0xD0000000u);
			TS_ASSERT_EQUALS(movie->getModificationTime(), 0xD0000001u);
			TS_ASSERT_EQUALS(movie->getPreferredRate(), 0x20000);
			TS_ASSERT_EQUALS(movie->getPreferredVolume(), 0x180);
			TS_ASSERT_EQUALS(movie->getPosterTime(), 450);

			QuickTime::TimeValue start = -1, duration = -1;
			movie->getPreviewTime(start, duration);
			TS_ASSERT_EQUALS(start, 300);
			TS_ASSERT_EQUALS(duration, 600);

			movie->setPreferredRate(0x8000);
			movie->setPreferredVolume(0x40);
			movie->setPosterTime(90);
			movie->setPreviewTime(10, 20);
			TS_ASSERT_EQUALS(movie->getPreferredRate(), 0x8000);
			TS_ASSERT_EQUALS(movie->getPreferredVolume(), 0x40);
			TS_ASSERT_EQUALS(movie->getPosterTime(), 90);
			movie->getPreviewTime(start, duration);
			TS_ASSERT_EQUALS(start, 10);
			TS_ASSERT_EQUALS(duration, 20);

			// The preferred rate is the one that the movie starts at
			movie->start();
			TS_ASSERT_EQUALS(movie->rate(), 0x8000);
		}
	}

	void test_the_selection_of_the_header_is_read_and_kept_inside_the_movie() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::TimeValue start = -1, duration = -1;
			TS_ASSERT_EQUALS(movie->getSelection(start, duration), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(start, 100);
			TS_ASSERT_EQUALS(duration, 200);

			// A selection that runs past the end is cut to it
			TS_ASSERT_EQUALS(movie->setSelection(1100, 500), QuickTime::kNoErr);
			movie->getSelection(start, duration);
			TS_ASSERT_EQUALS(start, 1100);
			TS_ASSERT_EQUALS(duration, 100);

			TS_ASSERT_EQUALS(movie->setSelection(-1, 5), QuickTimeModern::kInvalidTime);
			TS_ASSERT_EQUALS(movie->setSelection(1201, 5), QuickTimeModern::kInvalidTime);
			TS_ASSERT_EQUALS(movie->setSelection(5, -1), QuickTimeModern::kInvalidDuration);
			movie->getSelection(start, duration);
			TS_ASSERT_EQUALS(start, 1100);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kInvalidTime);
		}
	}

	void test_the_tracks_are_found_by_id_and_by_type() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(7, 1200));
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Track *seven = movie->trackWithId(7);
			TS_ASSERT(seven != nullptr);
			TS_ASSERT_EQUALS(seven, movie->track(1));
			TS_ASSERT_EQUALS(seven->id(), 7u);
			TS_ASSERT(movie->trackWithId(5) == nullptr);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kTrackIDNotFound);

			const uint32 byType = 1;
			const uint32 enabledOnly = 4;
			const QuickTime::OSType fake = MKTAG('f', 'a', 'k', 'e');
			TS_ASSERT_EQUALS(movie->trackOfType(1, fake, byType), movie->track(0));
			TS_ASSERT_EQUALS(movie->trackOfType(2, fake, byType), movie->track(1));
			TS_ASSERT(movie->trackOfType(3, fake, byType) == nullptr);
			TS_ASSERT(movie->trackOfType(1, MKTAG('s', 'o', 'u', 'n'), byType) == nullptr);

			// The tracks that are not enabled are not counted when the flags say so
			movie->track(0)->setEnabled(false);
			TS_ASSERT_EQUALS(movie->trackOfType(1, fake, byType | enabledOnly), movie->track(1));
			TS_ASSERT_EQUALS(movie->trackOfType(1, fake, byType), movie->track(0));

			// One way of choosing at a time, and an index
			TS_ASSERT(movie->trackOfType(1, fake, 0) == nullptr);
			TS_ASSERT(movie->trackOfType(0, fake, byType) == nullptr);
			TS_ASSERT(movie->trackOfType(1, fake, byType | 2) == nullptr);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kParamErr);
		}
	}

	void test_a_track_tells_its_size_its_place_and_its_media() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTimeModernMovieTest::TrackSpec spec = QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 80, 60);
			spec.hasEdits = true;
			spec.edits.push_back(QuickTimeTestAtoms::EditSpec(240, -1, 0x10000));
			spec.edits.push_back(QuickTimeTestAtoms::EditSpec(960, 0, 0x10000));
			spec.language = 5;
			spec.quality = 0x20;
			spec.mediaDuration = 960;
			Tracks tracks;
			tracks.push_back(spec);
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Track *track = movie->track(0);
			TS_ASSERT_EQUALS(track->duration(), 1200);
			TS_ASSERT_EQUALS(track->offset(), 240);

			QuickTime::Fixed width = 0, height = 0;
			track->dimensions(width, height);
			TS_ASSERT_EQUALS(width, 80 << 16);
			TS_ASSERT_EQUALS(height, 60 << 16);

			TS_ASSERT_EQUALS(track->mediaTimeScale(), 600);
			TS_ASSERT_EQUALS(track->mediaDuration(), 960);
			TS_ASSERT_EQUALS(track->mediaLanguage(), 5);
			TS_ASSERT_EQUALS(track->mediaQuality(), 0x20);

			// The media time of the part that the track shows; the empty edit at the start shows none
			TS_ASSERT_EQUALS(track->trackTimeToMediaTime(100), -1);
			TS_ASSERT_EQUALS(track->trackTimeToMediaTime(300), 60);
			TS_ASSERT_EQUALS(track->trackTimeToMediaTime(1200), -1);
		}
	}

	void test_the_usage_of_a_track_is_read_and_set_without_the_enabled_flag() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Track *track = movie->track(0);
			TS_ASSERT_EQUALS(track->trackUsage(), (uint32)QuickTime::kTrackUsageInMovie);

			track->setTrackUsage(QuickTime::kTrackUsageInMovie | QuickTime::kTrackUsageInPreview);
			TS_ASSERT_EQUALS(track->trackUsage(), (uint32)(QuickTime::kTrackUsageInMovie | QuickTime::kTrackUsageInPreview));
			TS_ASSERT(track->enabled());

			track->setTrackUsage(QuickTime::kTrackUsageInPoster);
			TS_ASSERT_EQUALS(track->trackUsage(), (uint32)QuickTime::kTrackUsageInPoster);
			TS_ASSERT(track->enabled());
		}
	}

	void test_the_alternate_of_a_track_is_the_next_one_of_its_group() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			for (uint i = 0; i < 4; i++) {
				tracks.push_back(QuickTimeModernMovieTest::fakeTrack(i + 1, 1200));
				tracks.back().alternateGroup = i == 1 ? 2 : 1;
			}

			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(9, 1200));
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			// Tracks 1, 3 and 4 are of the group 1, track 2 is alone in its group and track 9 has none
			TS_ASSERT_EQUALS(movie->track(0)->alternate(), movie->track(2));
			TS_ASSERT_EQUALS(movie->track(2)->alternate(), movie->track(3));
			TS_ASSERT_EQUALS(movie->track(3)->alternate(), movie->track(0));
			TS_ASSERT_EQUALS(movie->track(1)->alternate(), movie->track(1));
			TS_ASSERT_EQUALS(movie->track(4)->alternate(), movie->track(4));
		}
	}

	void test_the_language_and_the_choice_of_alternates_are_the_hosts_to_make() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200));
			tracks[0].alternateGroup = tracks[1].alternateGroup = 1;
			tracks[0].language = 0;
			tracks[1].language = 5;
			tracks[1].flags = 2;
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			// Only the track that is enabled plays, the one of the language of the movie when there is one
			TS_ASSERT(movie->track(0)->enabled());
			TS_ASSERT(!movie->track(1)->enabled());

			movie->setLanguage(5);
			TS_ASSERT(!movie->track(0)->enabled());
			TS_ASSERT(movie->track(1)->enabled());

			// The host that chooses alone is not overruled by a change of the box, and is when it wants the choice made
			movie->setAutoAlternates(false);
			movie->track(0)->setEnabled(true);
			movie->track(1)->setEnabled(false);
			movie->setBox(Common::Rect(0, 0, 128, 96));
			TS_ASSERT(movie->track(0)->enabled());
			TS_ASSERT(!movie->track(1)->enabled());

			movie->setAutoAlternates(true);
			TS_ASSERT(!movie->track(0)->enabled());
			TS_ASSERT(movie->track(1)->enabled());
		}
	}

	void test_the_clip_and_the_matte_of_a_track_are_kept() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Track *track = movie->track(0);
			TS_ASSERT(track->clip() == nullptr);

			const QuickTime::Region clip = rect(4, 4, 20, 20);
			track->setClip(&clip);
			TS_ASSERT(track->clip() != nullptr);
			if (track->clip())
				TS_ASSERT(*track->clip() == clip);

			track->setClip(nullptr);
			TS_ASSERT(track->clip() == nullptr);

			Common::Rect bounds;
			Common::Array<byte> alpha;
			TS_ASSERT(!track->getTrackMatte(bounds, alpha));

			Common::Array<byte> mask;
			for (uint i = 0; i < 16; i++)
				mask.push_back(i < 8 ? 0 : 255);

			track->setTrackMatte(Common::Rect(0, 0, 4, 4), mask);
			TS_ASSERT(track->getTrackMatte(bounds, alpha));
			TS_ASSERT(bounds == Common::Rect(0, 0, 4, 4));
			TS_ASSERT_EQUALS(alpha.size(), 16u);
			TS_ASSERT_EQUALS(alpha[3], 0);
			TS_ASSERT_EQUALS(alpha[12], 255);

			mask.clear();
			track->setTrackMatte(Common::Rect(), mask);
			TS_ASSERT(!track->getTrackMatte(bounds, alpha));
		}
	}

	void test_the_clip_of_the_movie_and_the_clip_of_its_display() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT(movie->clip() == nullptr);
			TS_ASSERT(movie->displayClip() == nullptr);

			// The clip of the movie takes part of what the tracks show
			const QuickTime::Region clip = rect(0, 0, 32, 48);
			movie->setClip(&clip);
			TS_ASSERT(movie->clip() != nullptr);
			if (movie->clip())
				TS_ASSERT(*movie->clip() == clip);

			TS_ASSERT(movie->box() == Common::Rect(0, 0, 32, 48));
			movie->setClip(nullptr);
			TS_ASSERT(movie->clip() == nullptr);
			TS_ASSERT(movie->box() == Common::Rect(0, 0, 64, 48));

			const QuickTime::Region display = rect(0, 0, 10, 10);
			movie->setDisplayClip(&display);
			TS_ASSERT(movie->displayClip() != nullptr);
			movie->setDisplayClip(nullptr);
			TS_ASSERT(movie->displayClip() == nullptr);
		}
	}

	void test_a_point_is_in_the_movie_and_in_a_track_where_they_show_and_the_display_clip_lets_it() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setActive(true);
			movie->render();

			TS_ASSERT(movie->containsPoint(Common::Point(5, 5)));
			TS_ASSERT(movie->containsPoint(Common::Point(63, 47)));
			TS_ASSERT(!movie->containsPoint(Common::Point(64, 5)));
			TS_ASSERT(!movie->containsPoint(Common::Point(-1, 5)));
			TS_ASSERT(movie->track(0)->containsPoint(Common::Point(5, 5)));
			TS_ASSERT(!movie->track(0)->containsPoint(Common::Point(70, 5)));

			// The point that the display clip leaves out is in nothing
			const QuickTime::Region display = rect(0, 0, 10, 10);
			movie->setDisplayClip(&display);
			TS_ASSERT(movie->containsPoint(Common::Point(5, 5)));
			TS_ASSERT(!movie->containsPoint(Common::Point(30, 30)));
			TS_ASSERT(movie->track(0)->containsPoint(Common::Point(5, 5)));
			TS_ASSERT(!movie->track(0)->containsPoint(Common::Point(30, 30)));

			movie->setDisplayClip(nullptr);
			TS_ASSERT(movie->containsPoint(Common::Point(30, 30)));
		}
	}

	void test_the_user_data_of_the_movie_and_of_a_track_is_read_in_the_order_of_the_file() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Bytes udta = join(atom("name", Writer().tag("abcd").data()), atom("cprt", Writer().u16(3).u16(0).tag("xyz").u8(0).data()),
				atom("name", Writer().tag("efgh").data()));
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header(), udta));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			const QuickTime::OSType name = MKTAG('n', 'a', 'm', 'e');
			const QuickTime::OSType cprt = MKTAG('c', 'p', 'r', 't');
			QuickTime::UserDataView data = movie->userData();
			TS_ASSERT_EQUALS(data.countType(name), 2);
			TS_ASSERT_EQUALS(data.countType(cprt), 1);
			TS_ASSERT_EQUALS(data.countType(MKTAG('z', 'z', 'z', 'z')), 0);

			// The types come in the order in which they first appear
			TS_ASSERT_EQUALS(data.nextType(0), name);
			TS_ASSERT_EQUALS(data.nextType(name), cprt);
			TS_ASSERT_EQUALS(data.nextType(cprt), (QuickTime::OSType)0);

			Common::Array<byte> item;
			TS_ASSERT_EQUALS(data.item(name, 2, item), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(item.size(), 4u);
			TS_ASSERT_EQUALS(item[0], 'e');
			TS_ASSERT_EQUALS(data.item(name, 3, item), QuickTime::kUserDataItemNotFound);
			TS_ASSERT_EQUALS(data.item(name, 0, item), QuickTime::kUserDataItemNotFound);

			// A value of the size of the item
			char buffer[4];
			TS_ASSERT_EQUALS(data.itemValue(name, 1, buffer, 4), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(buffer[3], 'd');
			TS_ASSERT_EQUALS(data.itemValue(name, 1, buffer, 3), QuickTime::kUserDataParamErr);
			TS_ASSERT_EQUALS(data.itemValue(name, 0, buffer, 4), QuickTime::kNoErr);

			Common::String text;
			TS_ASSERT_EQUALS(data.text(cprt, 1, 0, text), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(text, "xyz");
			TS_ASSERT_EQUALS(data.text(cprt, 1, 9, text), QuickTime::kUserDataItemNotFound);
			TS_ASSERT_EQUALS(data.text(cprt, 2, 0, text), QuickTime::kUserDataItemNotFound);

			// A track without user data has the list of nothing
			TS_ASSERT_EQUALS(movie->track(0)->userData().countType(name), 0);
		}
	}

	void test_the_samples_of_a_media_are_read_by_time_and_by_number() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTimeModernMovieTest::TrackSpec spec = QuickTimeTestAtoms::videoTrack(4, 300);
			spec.id = 1;
			spec.duration = 1200;
			spec.mediaType = "fake";
			spec.width = 64;
			spec.height = 48;
			spec.hasSync = true;
			spec.sync.clear();
			spec.sync.push_back(1);
			spec.sync.push_back(3);

			// The samples are in the 'mdat' that the file begins with: four of 8 bytes from its first byte
			spec.sizes.clear();
			spec.offsets.clear();
			for (uint i = 0; i < 4; i++) {
				spec.sizes.push_back(8);
				spec.offsets.push_back(8 + 8 * i);
			}

			Tracks tracks;
			tracks.push_back(spec);
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Track *track = movie->track(0);
			QuickTime::MediaSample sample;
			TS_ASSERT_EQUALS(track->mediaSample(650, true, sample), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sample.startTime, 600);
			TS_ASSERT_EQUALS(sample.duration, 300);
			TS_ASSERT_EQUALS(sample.fileOffset, 24);
			TS_ASSERT_EQUALS(sample.dataSize, 8);
			TS_ASSERT_EQUALS(sample.data.size(), 8u);
			TS_ASSERT_EQUALS(sample.descriptionIndex, 1);
			TS_ASSERT_EQUALS(sample.sampleCount, 1);
			TS_ASSERT_EQUALS(sample.flags, 0);

			// The sample that is not a key frame says so, and the bytes are left when they are not asked for
			TS_ASSERT_EQUALS(track->mediaSample(350, false, sample), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sample.startTime, 300);
			TS_ASSERT_EQUALS(sample.flags, 1);
			TS_ASSERT(sample.data.empty());

			TS_ASSERT_EQUALS(track->mediaSample(1200, false, sample), QuickTimeModern::kInvalidTime);
			TS_ASSERT_EQUALS(track->mediaSample(-1, false, sample), QuickTimeModern::kInvalidTime);

			int32 number = 0;
			QuickTime::TimeValue start = -1, duration = -1;
			TS_ASSERT_EQUALS(track->mediaTimeToSample(650, number, &start, &duration), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(number, 3);
			TS_ASSERT_EQUALS(start, 600);
			TS_ASSERT_EQUALS(duration, 300);
			TS_ASSERT_EQUALS(track->sampleToMediaTime(4, start, duration), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(start, 900);
			TS_ASSERT_EQUALS(track->sampleToMediaTime(5, start, duration), QuickTimeModern::kInvalidSampleNum);
			TS_ASSERT_EQUALS(track->sampleToMediaTime(0, start, duration), QuickTimeModern::kInvalidSampleNum);

			TS_ASSERT_EQUALS(track->syncSampleCount(), 2);

			const QuickTime::SampleDescription *description = track->sampleDescription(1);
			TS_ASSERT(description != nullptr);
			if (description)
				TS_ASSERT_EQUALS(description->format, MKTAG('r', 'l', 'e', ' '));

			TS_ASSERT(track->sampleDescription(0) == nullptr);
			TS_ASSERT(track->sampleDescription(2) == nullptr);
		}
	}

	void test_a_media_without_a_table_of_key_frames_counts_all_its_samples() {
		using namespace QuickTimeModernToolboxApiTest;
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeModernMovieTest::TrackSpec spec = QuickTimeTestAtoms::videoTrack(5, 240);
		spec.id = 1;
		spec.duration = 1200;
		spec.mediaType = "fake";
		Tracks tracks;
		tracks.push_back(spec);
		QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
		TS_ASSERT(movie != nullptr);
		if (movie)
			TS_ASSERT_EQUALS(movie->track(0)->syncSampleCount(), 5);
	}

	void test_a_movie_that_previews_plays_the_segment_of_its_header_and_is_put_back() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setActive(true);
			movie->setCurrentTime(700);
			TS_ASSERT(!movie->getPreviewMode());

			// The mode of the preview gives the movie the segment of the header; without it the movie is whole again
			movie->setPreviewMode(true);
			TS_ASSERT(movie->getPreviewMode());
			QuickTime::TimeValue start = 0, duration = 0;
			movie->getActiveSegment(start, duration);
			TS_ASSERT_EQUALS(start, 300);
			TS_ASSERT_EQUALS(duration, 600);

			movie->setPreviewMode(false);
			movie->getActiveSegment(start, duration);
			TS_ASSERT_EQUALS(start, -1);
			TS_ASSERT_EQUALS(duration, -1);

			// The segment of the preview that is changed while it is on is the segment at once
			movie->setPreviewMode(true);
			movie->setPreviewTime(120, 360);
			movie->getActiveSegment(start, duration);
			TS_ASSERT_EQUALS(start, 120);
			TS_ASSERT_EQUALS(duration, 360);
			movie->setPreviewMode(false);

			movie->setPreviewTime(300, 600);
			movie->getActiveSegment(start, duration);
			TS_ASSERT_EQUALS(start, -1);

			// The procedure stops it
			Preview stopped;
			stopped.ticker = &rig.clock;
			stopped.movie = movie;
			stopped.stopAfter = 2;
			movie->playPreview(Preview::callOut, &stopped);
			TS_ASSERT_EQUALS(stopped.calls, 2u);
			TS_ASSERT(stopped.previewing);
			TS_ASSERT(stopped.firstTime >= 300);
			TS_ASSERT_EQUALS(movie->rate(), 0);
			TS_ASSERT(!movie->getPreviewMode());
			movie->getActiveSegment(start, duration);
			TS_ASSERT_EQUALS(start, -1);

			// Or the end of the segment does
			Preview running;
			running.ticker = &rig.clock;
			running.movie = movie;
			movie->playPreview(Preview::callOut, &running);
			TS_ASSERT(running.calls >= 1u);
			TS_ASSERT(running.calls < 50u);
			TS_ASSERT_EQUALS(movie->rate(), 0);
			TS_ASSERT(!movie->getPreviewMode());

			// A movie that plays goes on from where it was, at its rate
			movie->setCurrentTime(200);
			movie->setRate(0x10000);
			const QuickTime::TimeValue before = movie->getCurrentTime();
			Preview playing;
			playing.ticker = &rig.clock;
			playing.movie = movie;
			playing.stopAfter = 1;
			movie->playPreview(Preview::callOut, &playing);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), before);
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		}
	}

	void test_the_selection_that_the_controller_sets_is_the_one_of_the_movie() {
		using namespace QuickTimeModernToolboxApiTest;
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeModern::ControllerTime begin(200, movie->timeScale());
		QuickTimeModern::ControllerTime length(300, movie->timeScale());
		movie->doAction(QuickTimeModern::kActionSetSelectionBegin, &begin);
		movie->doAction(QuickTimeModern::kActionSetSelectionDuration, &length);

		QuickTime::TimeValue start = -1, duration = -1;
		movie->getSelection(start, duration);
		TS_ASSERT_EQUALS(start, 200);
		TS_ASSERT_EQUALS(duration, 300);
	}

	void test_the_picture_of_the_movie_has_its_size_and_leaves_the_movie_as_it_was() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setActive(true);
			movie->setCurrentTime(700);
			movie->setActiveSegment(300, 600);

			int32 error = -1;
			Graphics::Surface *picture = movie->pictureAt(200, error);
			TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
			TS_ASSERT(picture != nullptr);
			if (picture) {
				TS_ASSERT_EQUALS(picture->w, 64);
				TS_ASSERT_EQUALS(picture->h, 48);
				picture->free();
				delete picture;
			}

			TS_ASSERT_EQUALS(movie->getCurrentTime(), 700);
			TS_ASSERT_EQUALS(movie->rate(), 0);
			TS_ASSERT(movie->isActive());
			QuickTime::TimeValue start = 0, duration = 0;
			movie->getActiveSegment(start, duration);
			TS_ASSERT_EQUALS(start, 300);
			TS_ASSERT_EQUALS(duration, 600);

			// A movie that plays goes on at its rate
			movie->setRate(0x10000);
			picture = movie->pictureAt(0, error);
			TS_ASSERT(picture != nullptr);
			if (picture) {
				picture->free();
				delete picture;
			}

			TS_ASSERT_EQUALS(movie->rate(), 0x10000);

			// The movie that was not active is not either afterwards
			Rig other(kReleases[r]);
			QuickTimeModern::ModernMovie *still = other.openFile(file(oneTrack(), Header()));
			TS_ASSERT(still != nullptr);
			if (!still)
				return;

			picture = still->pictureAt(0, error);
			if (picture) {
				picture->free();
				delete picture;
			}

			TS_ASSERT(!still->isActive());
		}
	}

	void test_the_poster_is_the_picture_of_the_tracks_that_are_for_it() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 64, 48));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200, 1, 20, 10));
			tracks[0].flags = 0xB;
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setCurrentTime(100);
			int32 error = -1;
			Graphics::Surface *poster = movie->posterImage(error);
			TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
			TS_ASSERT(poster != nullptr);
			if (poster) {
				// Only the track that has the poster bit is in it
				TS_ASSERT_EQUALS(poster->w, 64);
				TS_ASSERT_EQUALS(poster->h, 48);
				poster->free();
				delete poster;
			}

			TS_ASSERT_EQUALS(movie->getCurrentTime(), 100);
			TS_ASSERT(movie->track(1)->enabled());
			TS_ASSERT_EQUALS(movie->track(0)->trackUsage(), (uint32)(QuickTime::kTrackUsageInMovie | QuickTime::kTrackUsageInPoster));

			// Showing it puts the movie back too
			movie->setActive(true);
			movie->showPoster();
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 100);
			TS_ASSERT(movie->isActive());
			TS_ASSERT_EQUALS(movie->rate(), 0);
		}
	}

	void test_the_picture_of_a_track_is_made_of_the_track_alone() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(kReleases[r]);
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 64, 48));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200, 1, 20, 10));
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			int32 error = -1;
			Graphics::Surface *picture = movie->track(1)->pictureAt(100, error);
			TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
			TS_ASSERT(picture != nullptr);
			if (picture) {
				TS_ASSERT_EQUALS(picture->w, 20);
				TS_ASSERT_EQUALS(picture->h, 10);
				picture->free();
				delete picture;
			}

			// The tracks are enabled as they were, and a time outside the track is refused
			TS_ASSERT(movie->track(0)->enabled());
			TS_ASSERT(movie->track(1)->enabled());
			picture = movie->track(1)->pictureAt(1300, error);
			TS_ASSERT(picture == nullptr);
			TS_ASSERT_EQUALS(error, QuickTimeModern::kInvalidTime);
			picture = movie->track(1)->pictureAt(-1, error);
			TS_ASSERT(picture == nullptr);

			// The track that was not enabled is not afterwards
			movie->track(1)->setEnabled(false);
			picture = movie->track(1)->pictureAt(100, error);
			if (picture) {
				picture->free();
				delete picture;
			}

			TS_ASSERT(!movie->track(1)->enabled());
			TS_ASSERT(movie->track(0)->enabled());
		}
	}
};

#endif
