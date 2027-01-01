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

#include "video/quicktime/modern/edits.h"

// The edit lists of the modern engine, worked out by hand for the edit test movies of the corpus:
// every one has a video track whose media runs at 600 ticks a second, like the movie, and a sound
// track at 22050 a second, and 600 ticks of movie time are one second. The answers of the original
// QuickTime engine to many more edit lists are checked in modern_edits_reference.h.
class QuickTimeModernEditsTestSuite : public CxxTest::TestSuite {
public:
	void test_a_movie_that_starts_with_an_empty_edit_shows_nothing_for_the_first_second() {
		QuickTimeModern::EditMap video;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(600, -1, 0x10000));
		list.push_back(entry(1800, 0, 0x10000));
		video.build(list, true, 2400, 600, 600, 2400);
		TS_ASSERT_EQUALS(video.count(), 2u);
		TS_ASSERT_EQUALS(video.duration(), 2400);
		TS_ASSERT(video.edit(0).isEmpty());
		TS_ASSERT(!video.edit(1).isEmpty());
		TS_ASSERT_EQUALS(video.edit(1).movieStart, 600);
		TS_ASSERT_EQUALS(video.editIndexAt(0), 0);
		TS_ASSERT_EQUALS(video.editIndexAt(599), 0);
		TS_ASSERT_EQUALS(video.editIndexAt(600), 1);
		TS_ASSERT_EQUALS(video.editIndexAt(2399), 1);
		TS_ASSERT_EQUALS(video.editIndexAt(2400), -1);
		TS_ASSERT_EQUALS(video.editIndexAt(-1), -1);
		TS_ASSERT_EQUALS(video.mediaTimeAt(0), -1);
		TS_ASSERT_EQUALS(video.mediaTimeAt(599), -1);
		TS_ASSERT_EQUALS(video.mediaTimeAt(600), 0);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1200), 600);
		TS_ASSERT_EQUALS(video.mediaTimeAt(2399), 1799);
		TS_ASSERT_EQUALS(video.mediaTimeAt(2400), -1);
		TS_ASSERT_EQUALS(video.rateAt(0), 0x10000);
		TS_ASSERT_EQUALS(video.rateAt(2400), 0);

		// The sound track has the same edits in a media of 22050 a second: 600 ticks are 22050
		// samples, and a tick in between is a sample and three quarters, rounded up because the
		// scale grows
		QuickTimeModern::EditMap sound;
		sound.build(list, true, 2400, 600, 22050, 88200);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(599), -1);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(600), 0);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(1200), 22050);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(2399), 66114);
	}

	void test_a_gap_in_the_middle_of_a_movie_shows_nothing_and_the_media_goes_on_after_it() {
		QuickTimeModern::EditMap video;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(900, 0, 0x10000));
		list.push_back(entry(600, -1, 0x10000));
		list.push_back(entry(900, 900, 0x10000));
		video.build(list, true, 2400, 600, 600, 2400);
		TS_ASSERT_EQUALS(video.editIndexAt(899), 0);
		TS_ASSERT_EQUALS(video.editIndexAt(900), 1);
		TS_ASSERT_EQUALS(video.editIndexAt(1499), 1);
		TS_ASSERT_EQUALS(video.editIndexAt(1500), 2);
		TS_ASSERT_EQUALS(video.mediaTimeAt(899), 899);
		TS_ASSERT_EQUALS(video.mediaTimeAt(900), -1);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1499), -1);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1500), 900);
		TS_ASSERT_EQUALS(video.mediaTimeAt(2399), 1799);

		QuickTimeModern::EditMap sound;
		Common::Array<QuickTime::EditEntry> soundList;
		soundList.push_back(entry(900, 0, 0x10000));
		soundList.push_back(entry(600, -1, 0x10000));
		soundList.push_back(entry(900, 33075, 0x10000));
		sound.build(soundList, true, 2400, 600, 22050, 88200);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(899), 33039);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(900), -1);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(1500), 33075);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(2399), 66114);
	}

	void test_the_second_half_played_first_gives_the_media_time_of_the_other_half() {
		QuickTimeModern::EditMap video;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(1200, 1200, 0x10000));
		list.push_back(entry(1200, 0, 0x10000));
		video.build(list, true, 2400, 600, 600, 2400);
		TS_ASSERT_EQUALS(video.mediaTimeAt(0), 1200);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1199), 2399);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1200), 0);
		TS_ASSERT_EQUALS(video.mediaTimeAt(2399), 1199);

		QuickTimeModern::EditMap sound;
		Common::Array<QuickTime::EditEntry> soundList;
		soundList.push_back(entry(1200, 44100, 0x10000));
		soundList.push_back(entry(1200, 0, 0x10000));
		sound.build(soundList, true, 2400, 600, 22050, 88200);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(0), 44100);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(1199), 88164);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(1200), 0);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(2399), 44064);
	}

	void test_an_edit_at_twice_the_rate_takes_half_the_time_and_goes_twice_as_fast_through_the_media() {
		// Four seconds of media at rate 2: the edit and the track last two seconds
		QuickTimeModern::EditMap video;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(1200, 0, 0x20000));
		video.build(list, true, 1200, 600, 600, 2400);
		TS_ASSERT_EQUALS(video.duration(), 1200);
		TS_ASSERT_EQUALS(video.rateAt(0), 0x20000);
		TS_ASSERT_EQUALS(video.mediaTimeAt(0), 0);
		TS_ASSERT_EQUALS(video.mediaTimeAt(300), 600);
		TS_ASSERT_EQUALS(video.mediaTimeAt(599), 1198);
		TS_ASSERT_EQUALS(video.mediaTimeAt(600), 1200);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1199), 2398);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1200), -1);

		// the sound converts first and doubles after: 599 ticks are 22014 samples, twice that
		QuickTimeModern::EditMap sound;
		sound.build(list, true, 1200, 600, 22050, 88200);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(300), 22050);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(599), 44028);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(1199), 88128);
	}

	void test_an_edit_at_half_the_rate_takes_twice_the_time() {
		// Two seconds of media at rate 0.5 last four seconds
		QuickTimeModern::EditMap video;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(2400, 0, 0x8000));
		video.build(list, true, 2400, 600, 600, 1200);
		TS_ASSERT_EQUALS(video.duration(), 2400);
		TS_ASSERT_EQUALS(video.rateAt(100), 0x8000);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1000), 500);
		TS_ASSERT_EQUALS(video.mediaTimeAt(2399), 1199);
		TS_ASSERT_EQUALS(video.mediaTimeAt(2400), -1);
	}

	void test_an_edit_shorter_than_the_media_leaves_the_tail_out() {
		QuickTimeModern::EditMap video;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(1200, 0, 0x10000));
		video.build(list, true, 1200, 600, 600, 2400);
		TS_ASSERT_EQUALS(video.duration(), 1200);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1199), 1199);
		TS_ASSERT_EQUALS(video.mediaTimeAt(1200), -1);
	}

	void test_sixteen_short_edits_jump_round_the_media() {
		// Sixteen times a quarter of a second, each from a whole second of the media in turn from 0
		// to 3
		QuickTimeModern::EditMap video;
		Common::Array<QuickTime::EditEntry> list;
		for (int i = 0; i < 16; i++)
			list.push_back(entry(150, (i % 4) * 600, 0x10000));

		video.build(list, true, 2400, 600, 600, 2400);
		TS_ASSERT_EQUALS(video.count(), 16u);
		TS_ASSERT_EQUALS(video.edit(7).movieStart, 1050);
		TS_ASSERT_EQUALS(video.mediaTimeAt(10), 10);
		TS_ASSERT_EQUALS(video.mediaTimeAt(160), 610);
		TS_ASSERT_EQUALS(video.mediaTimeAt(310), 1210);
		TS_ASSERT_EQUALS(video.mediaTimeAt(460), 1810);
		TS_ASSERT_EQUALS(video.mediaTimeAt(610), 10);
		TS_ASSERT_EQUALS(video.mediaTimeAt(2399), 1949);
		TS_ASSERT_EQUALS(video.editIndexAt(2399), 15);

		QuickTimeModern::EditMap sound;
		Common::Array<QuickTime::EditEntry> soundList;
		for (int i = 0; i < 16; i++)
			soundList.push_back(entry(150, (i % 4) * 22050, 0x10000));

		sound.build(soundList, true, 2400, 600, 22050, 88200);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(10), 368);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(160), 22418);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(310), 44468);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(460), 66518);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(610), 368);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(2399), 71626);
	}

	void test_the_time_after_the_last_edit_and_before_the_end_of_the_header_is_in_the_last_edit() {
		// The edits add up to 300 and the header says 500: the last edit goes on
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(100, 0, 0x10000));
		list.push_back(entry(200, 1000, 0x10000));
		edits.build(list, true, 500, 600, 600, 5000);
		TS_ASSERT_EQUALS(edits.duration(), 500);
		TS_ASSERT_EQUALS(edits.editIndexAt(299), 1);
		TS_ASSERT_EQUALS(edits.editIndexAt(300), 1);
		TS_ASSERT_EQUALS(edits.editIndexAt(499), 1);
		TS_ASSERT_EQUALS(edits.editIndexAt(500), -1);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(450), 1350);

		// a header that is shorter than the edits cuts the track
		QuickTimeModern::EditMap cut;
		cut.build(list, true, 250, 600, 600, 5000);
		TS_ASSERT_EQUALS(cut.duration(), 250);
		TS_ASSERT_EQUALS(cut.editIndexAt(249), 1);
		TS_ASSERT_EQUALS(cut.editIndexAt(250), -1);
		TS_ASSERT_EQUALS(cut.mediaTimeAt(250), -1);
	}

	void test_a_media_time_that_reaches_the_end_of_the_media_gives_its_last_tick() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(1000, 0, 0x10000));
		edits.build(list, true, 1000, 600, 600, 400);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(399), 399);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(400), 399);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(999), 399);
	}

	void test_an_edit_whose_rate_is_zero_plays_at_the_normal_rate_and_reports_zero() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(600, 100, 0));
		edits.build(list, true, 600, 600, 600, 5000);
		TS_ASSERT_EQUALS(edits.rateAt(10), 0);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(10), 110);
	}

	// A track that has no edits plays its whole media in the time of the track

	void test_a_track_without_a_list_plays_all_its_media_in_one_edit() {
		// Four seconds of sound in a movie of 600 a second: the track lasts 2400 and the rate is 1
		QuickTimeModern::EditMap sound;
		Common::Array<QuickTime::EditEntry> none;
		sound.build(none, false, 2400, 600, 22050, 88200);
		TS_ASSERT_EQUALS(sound.count(), 1u);
		TS_ASSERT_EQUALS(sound.duration(), 2400);
		TS_ASSERT_EQUALS(sound.edit(0).movieStart, 0);
		TS_ASSERT_EQUALS(sound.edit(0).mediaTime, 0);
		TS_ASSERT_EQUALS(sound.edit(0).rate, 0x10000);
		TS_ASSERT_EQUALS(sound.mediaTimeAt(1200), 44100);
	}

	void test_a_media_longer_than_its_header_is_played_a_little_faster() {
		// 3000 ticks at 1000 a second are 1800 in a movie of 600 a second, and the header says
		// 1500: the edit covers 2500 ticks of the media, so the rate is 3000 / 2500 = 1.2, which is
		// 78643 in 16.16
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> none;
		edits.build(none, false, 1500, 600, 1000, 3000);
		TS_ASSERT_EQUALS(edits.count(), 1u);
		TS_ASSERT_EQUALS(edits.edit(0).rate, 78643);
		TS_ASSERT_EQUALS(edits.duration(), 1500);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(600), 1199);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(1499), 2998);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(1500), -1);
	}

	void test_a_media_shorter_than_its_header_ends_the_track() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> none;
		edits.build(none, false, 1500, 600, 1000, 1000);
		TS_ASSERT_EQUALS(edits.count(), 1u);
		TS_ASSERT_EQUALS(edits.duration(), 600);
		TS_ASSERT_EQUALS(edits.edit(0).rate, 0x10000);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(300), 500);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(600), -1);
	}

	void test_a_list_with_no_edit_counts_as_no_list_and_a_media_with_no_duration_has_no_edit() {
		QuickTimeModern::EditMap listed;
		QuickTimeModern::EditMap plain;
		Common::Array<QuickTime::EditEntry> none;
		listed.build(none, true, 1500, 600, 1000, 3000);
		plain.build(none, false, 1500, 600, 1000, 3000);
		TS_ASSERT_EQUALS(listed.count(), plain.count());
		TS_ASSERT_EQUALS(listed.edit(0).rate, plain.edit(0).rate);

		QuickTimeModern::EditMap empty;
		empty.build(none, false, 1500, 600, 1000, 0);
		TS_ASSERT_EQUALS(empty.count(), 0u);
		TS_ASSERT_EQUALS(empty.duration(), 1500);
		TS_ASSERT_EQUALS(empty.mediaTimeAt(10), -1);
		TS_ASSERT_EQUALS(empty.editIndexAt(10), -1);
	}

	// Stretches of time

	void test_a_stretch_of_movie_time_converts_to_media_time_and_back_at_a_rate() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> none;
		edits.build(none, false, 2400, 600, 22050, 88200);
		TS_ASSERT_EQUALS(edits.movieToMediaDuration(600, 0x10000), 22050);
		TS_ASSERT_EQUALS(edits.movieToMediaDuration(600, 0), 22050);
		TS_ASSERT_EQUALS(edits.movieToMediaDuration(600, 0x20000), 44100);
		TS_ASSERT_EQUALS(edits.movieToMediaDuration(1, 0x10000), 37);
		TS_ASSERT_EQUALS(edits.mediaToMovieDuration(22050, 0x10000), 600);
		TS_ASSERT_EQUALS(edits.mediaToMovieDuration(22050, 0x20000), 300);
		TS_ASSERT_EQUALS(edits.mediaToMovieDuration(22050, 0x8000), 1200);
		TS_ASSERT_EQUALS(edits.mediaToMovieDuration(0, 0x20000), 0);
	}

	// The next time that a track starts or stops showing media

	void test_the_next_change_of_a_track_is_where_an_edit_of_the_other_kind_starts() {
		// Shows [0, 900), nothing [900, 1500), shows [1500, 2400)
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(900, 0, 0x10000));
		list.push_back(entry(600, -1, 0x10000));
		list.push_back(entry(900, 900, 0x10000));
		edits.build(list, true, 2400, 600, 600, 2400);

		TS_ASSERT_EQUALS(edits.nextActivityChange(0, true), 900);
		TS_ASSERT_EQUALS(edits.nextActivityChange(450, true), 900);
		TS_ASSERT_EQUALS(edits.nextActivityChange(900, true), 1500);
		TS_ASSERT_EQUALS(edits.nextActivityChange(1499, true), 1500);

		// from the last edit it is the end of the track, unless the movie ends there
		TS_ASSERT_EQUALS(edits.nextActivityChange(1500, true), 2400);
		TS_ASSERT_EQUALS(edits.nextChange(1500, true, 3000), 2400);
		TS_ASSERT_EQUALS(edits.nextChange(1500, true, 2400), -1);

		// outside the track there is no change ahead
		TS_ASSERT_EQUALS(edits.nextActivityChange(2400, true), -1);
		TS_ASSERT_EQUALS(edits.nextActivityChange(-5, true), -1);
	}

	void test_the_previous_change_of_a_track_is_where_its_run_of_edits_starts() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(900, 0, 0x10000));
		list.push_back(entry(600, -1, 0x10000));
		list.push_back(entry(900, 900, 0x10000));
		edits.build(list, true, 2400, 600, 600, 2400);

		TS_ASSERT_EQUALS(edits.nextActivityChange(2000, false), 1500);
		TS_ASSERT_EQUALS(edits.nextActivityChange(1500, false), 1500);
		TS_ASSERT_EQUALS(edits.nextActivityChange(1000, false), 900);
		TS_ASSERT_EQUALS(edits.nextActivityChange(300, false), -1);

		// from past the end of the track, going back, the track ended at its duration after its
		// last edit that shows media
		TS_ASSERT_EQUALS(edits.nextActivityChange(2400, false), 2400);
	}

	// Where a media time is shown

	void test_a_media_time_is_shown_where_an_edit_that_has_it_plays_it() {
		// The second half first: movie [0, 1200) shows the media from 1200, [1200, 2400) shows it
		// from 0
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(1200, 1200, 0x10000));
		list.push_back(entry(1200, 0, 0x10000));
		edits.build(list, true, 2400, 600, 600, 2400);

		TS_ASSERT_EQUALS(edits.movieTimeOfMediaTime(1500, 0, true), 300);
		TS_ASSERT_EQUALS(edits.movieTimeOfMediaTime(100, 0, true), 1300);

		// going back from the end it is the first edit that shows it on the way
		TS_ASSERT_EQUALS(edits.movieTimeOfMediaTime(1500, 2000, false), 300);
		TS_ASSERT_EQUALS(edits.movieTimeOfMediaTime(100, 2000, false), 1300);

		// an edit that is past the time is not looked at, and a media time that nothing shows has
		// no movie time
		TS_ASSERT_EQUALS(edits.movieTimeOfMediaTime(1500, 1000, true), -1);
		TS_ASSERT_EQUALS(edits.movieTimeOfMediaTime(5000, 0, true), -1);
	}

	void test_an_edit_with_a_media_time_below_minus_one_maps_no_time_and_is_no_gap() {
		QuickTimeModern::EditMap edits;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(600, -2, 0x10000));
		list.push_back(entry(600, -1, 0x10000));
		list.push_back(entry(600, 0, 0x10000));
		edits.build(list, true, 1800, 600, 600, 1800);
		TS_ASSERT(edits.edit(0).isEmpty());
		TS_ASSERT(!edits.edit(0).isGap());
		TS_ASSERT(edits.edit(1).isEmpty());
		TS_ASSERT(edits.edit(1).isGap());
		TS_ASSERT(!edits.edit(2).isEmpty());
		TS_ASSERT(!edits.edit(2).isGap());
		TS_ASSERT_EQUALS(edits.mediaTimeAt(300), -1);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(900), -1);
		TS_ASSERT_EQUALS(edits.mediaTimeAt(1200), 0);
	}

	void test_the_movie_time_of_a_media_time_follows_the_rate_of_the_edit_and_skips_the_empty_ones() {
		QuickTimeModern::EditMap fast;
		Common::Array<QuickTime::EditEntry> list;
		list.push_back(entry(1200, 0, 0x20000));
		fast.build(list, true, 1200, 600, 600, 2400);
		TS_ASSERT_EQUALS(fast.movieTimeOfMediaTime(1200, 0, true), 600);

		QuickTimeModern::EditMap gap;
		Common::Array<QuickTime::EditEntry> withGap;
		withGap.push_back(entry(600, -1, 0x10000));
		withGap.push_back(entry(1800, 0, 0x10000));
		gap.build(withGap, true, 2400, 600, 600, 2400);
		TS_ASSERT_EQUALS(gap.movieTimeOfMediaTime(0, 0, true), 600);
		TS_ASSERT_EQUALS(gap.movieTimeOfMediaTime(300, 0, true), 900);
	}

private:
	static QuickTime::EditEntry entry(uint32 duration, int32 mediaTime, QuickTime::Fixed rate) {
		QuickTime::EditEntry result;
		result.duration = duration;
		result.mediaTime = mediaTime;
		result.rate = rate;
		return result;
	}
};
