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

// The order in which the video handler decodes and the flags that it decodes with: which frames it
// asks of its decoder for a time, what a seek continues and what it starts again, how a preroll
// prepares a play, and what each release adds. A decoder that writes down its calls stands for the
// ICM, so the samples and the flags are what counts here; the pictures are in modern_video_icm.h.

#include <cxxtest/TestSuite.h>

#include "video/quicktime/modern/movie.h"

#include "test/video/quicktime/modern_video_support.h"

class QuickTimeModernVideoTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernVideoTest::HandlerRig Rig;
	typedef QuickTimeModernVideoTest::MediaSpec Spec;

	QuickTimeModernVideoTest::VideoWorld *_world;

	// Twenty samples of ten units, with a key frame every five of them
	static Spec standard() {
		Spec spec;
		spec.count = 20;
		spec.duration = 10;
		spec.keys.push_back(0);
		spec.keys.push_back(5);
		spec.keys.push_back(10);
		spec.keys.push_back(15);
		return spec;
	}

	static const uint32 kOne = 0x10000;

public:
	QuickTimeModernVideoTestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	// A stopped movie that is set to a time

	// The time of the clock is outside the track

	void test_a_task_with_the_clock_past_the_track_draws_from_4_1_2_on_nothing() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			// The track is 200 ticks long and the clock says 250
			Rig rig(versions[i], standard());
			rig.host.timeBase().setValue(250, 600);
			TS_ASSERT_EQUALS(rig.seekTo(199), QuickTime::kNoErr);
			TS_ASSERT_EQUALS((rig._result & QuickTimeModern::kResultDrew) != 0, versions[i] == QuickTime::kVersion3_0);
		}
	}

	void test_a_task_with_the_clock_at_the_end_of_the_track_draws_in_every_release() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			Rig rig(versions[i], standard());
			rig.host.timeBase().setValue(200, 600);
			TS_ASSERT_EQUALS(rig.seekTo(199), QuickTime::kNoErr);
			TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		}
	}

	void test_a_key_frame_is_decoded_alone() {
		Rig rig(QuickTime::kVersion3_0, standard());
		TS_ASSERT_EQUALS(rig.seekTo(100), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "10:2420");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 10);
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), 10);
	}

	void test_a_delta_frame_is_decoded_after_the_frames_since_its_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:3020 6:3020 7:2020");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 7);
	}

	void test_every_frame_of_the_chain_is_drawn_into_the_movie_and_only_the_last_is_the_target() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(99);

		TS_ASSERT_EQUALS(rig.decoder->_calls.size(), 5u);
		for (uint i = 0; i < rig.decoder->_calls.size(); i++) {
			TS_ASSERT_EQUALS(rig.decoder->_calls[i].sample, 5 + i);
			TS_ASSERT(rig.decoder->_calls[i].flags & QuickTimeModern::kFrameDontOffscreen);
			TS_ASSERT(!(rig.decoder->_calls[i].flags & QuickTimeModern::kFrameNoScreenUpdate));
			TS_ASSERT_EQUALS((rig.decoder->_calls[i].flags & QuickTimeModern::kFrameCatchUp) != 0, i != 4);
			TS_ASSERT_EQUALS(rig.decoder->_calls[i].size, 4u);
		}
	}

	void test_4_1_2_tells_the_codec_which_frames_are_not_key_frames() {
		Rig rig(QuickTime::kVersion4_12, standard());
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:3020 6:3220 7:2220");

		Rig later(QuickTime::kVersion5_02, standard());
		later.seekTo(73);
		TS_ASSERT_EQUALS(later.decoder->takeFlags(), "5:3020 6:3220 7:2220");
	}

	void test_a_time_inside_the_sample_on_show_decodes_nothing() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();

		TS_ASSERT_EQUALS(rig.task(74), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "");
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
	}

	void test_a_forward_seek_inside_the_key_interval_continues() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(60);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:3020 6:2020");

		rig.seekTo(90);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "7:3020 8:3020 9:2020");
	}

	void test_a_backward_seek_starts_again_at_the_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(90);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6 7 8 9*");

		rig.seekTo(60);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6*");
	}

	void test_a_seek_past_a_key_frame_starts_at_that_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(60);
		rig.decoder->take();

		rig.seekTo(120);
		TS_ASSERT_EQUALS(rig.decoder->take(), "10 11 12*");
	}

	void test_a_seek_to_a_key_frame_after_the_end_of_an_interval_decodes_it_alone() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(90);
		rig.decoder->take();

		rig.seekTo(150);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "15:2420");
	}

	void test_a_seek_back_to_the_key_frame_of_the_interval_on_show_draws_it_as_the_queue_does() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(90);
		rig.decoder->take();

		rig.seekTo(50);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:2020");
	}

	void test_the_frame_on_show_asked_for_again_is_decoded_from_its_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(170);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15 16 17*");

		// The picture was erased: the movie asks for it again
		rig.task(170, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15 16 17*");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
	}

	void test_a_media_of_key_frames_only_decodes_one_frame_for_a_time() {
		Spec spec = standard();
		spec.keys.clear();

		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.decoder->take(), "7*");

		rig.seekTo(30);
		TS_ASSERT_EQUALS(rig.decoder->take(), "3*");

		rig.seekTo(40);
		TS_ASSERT_EQUALS(rig.decoder->take(), "4*");
	}

	void test_the_first_key_frame_may_come_late() {
		Spec spec = standard();
		spec.keys.clear();
		spec.keys.push_back(3);
		spec.keys.push_back(10);

		// Nothing can be shown before the first key frame
		Rig rig(QuickTime::kVersion3_0, spec);
		TS_ASSERT_EQUALS(rig.seekTo(10), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "");
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));

		rig.seekTo(50);
		TS_ASSERT_EQUALS(rig.decoder->take(), "3 4 5*");
	}

	// The preroll that prepares a play

	void test_a_preroll_decodes_the_chain_without_drawing_it() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.handler->timeJumped();
		rig.handler->preroll(73, kOne);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "");

		rig.handler->prerollDone();
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:3009 6:3009 7:2409");
	}

	void test_the_preroll_of_4_1_2_tells_the_codec_which_frames_are_not_key_frames() {
		Rig rig(QuickTime::kVersion4_12, standard());
		rig.handler->timeJumped();
		rig.handler->preroll(93, kOne);
		rig.handler->prerollDone();
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:3009 6:3209 7:3609 8:3609 9:2609");
	}

	void test_a_time_jump_told_after_the_preroll_for_the_same_time_keeps_the_queue_of_the_preroll() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.host._timeBase->setValue(73, rig.host.movieTimeScale());
		rig.handler->preroll(73, kOne);
		rig.handler->prerollDone();
		rig.setRate(kOne);
		rig.decoder->takeFlags();

		// The jump that moved the time to the one of the preroll comes late, and the first task
		// draws the picture of the preroll
		rig.handler->timeJumped();
		rig.task(73);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "");
		TS_ASSERT_EQUALS(rig.decoder->takeRedrawn(), "2501");
	}

	void test_a_time_jump_that_the_queue_covers_keeps_it_from_the_key_frame_of_the_sample() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.host._timeBase->setValue(73, rig.host.movieTimeScale());
		rig.handler->preroll(73, kOne);
		rig.handler->prerollDone();
		rig.setRate(kOne);
		rig.decoder->takeFlags();

		rig.host._timeBase->setValue(93, rig.host.movieTimeScale());
		rig.handler->timeJumped();
		rig.task(93);

		// The picture of the preroll is the one that the frames go on from
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "8:3409 9:2401");
	}

	void test_a_time_jump_that_the_queue_does_not_cover_drops_it() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.host._timeBase->setValue(73, rig.host.movieTimeScale());
		rig.handler->preroll(73, kOne);
		rig.handler->prerollDone();
		rig.setRate(kOne);
		rig.decoder->takeFlags();

		rig.host._timeBase->setValue(23, rig.host.movieTimeScale());
		rig.handler->timeJumped();
		rig.task(23);

		// The queue starts later than the sample: it is made again from the key frame
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "0:3009 1:3009 2:2401");
	}

	void test_a_jump_while_playing_with_the_scrub_hint_draws_the_key_frame_first() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_sensitive = false;
		rig.handler->setPlayHints(QuickTimeModern::kHintScrubMode, QuickTimeModern::kHintScrubMode);
		rig.host._timeBase->setValue(73, rig.host.movieTimeScale());
		rig.handler->preroll(73, kOne);
		rig.handler->prerollDone();
		rig.setRate(kOne);
		rig.decoder->takeFlags();

		rig.host._timeBase->setValue(123, rig.host.movieTimeScale());
		rig.handler->timeJumped();
		rig.task(123);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "10:2020");

		rig.task(123);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "11:3020 12:2020");
	}

	void test_a_preroll_to_a_key_frame_decodes_nothing_and_the_task_decodes_the_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.handler->timeJumped();
		rig.handler->preroll(100, kOne);
		rig.handler->prerollDone();
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "");

		rig.task(100);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "10:2020");
	}

	void test_the_picture_of_the_image_buffer_is_drawn_again_by_the_first_task_after_a_preroll() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.seekPrepared(73);
		rig.decoder->takeFlags();
		TS_ASSERT_EQUALS(rig.decoder->takeRedrawn(), "2501");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 7);
		TS_ASSERT_EQUALS(rig.handler->referenceSample(), 7);
	}

	void test_a_play_that_follows_a_preroll_goes_on_in_the_image_buffer_until_a_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.seekPrepared(73);
		rig.decoder->takeFlags();
		rig.setRate(kOne);

		// The codec wants its frames in order and has gone into its image buffer: the frames that
		// are not key frames follow there
		rig.task(80);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "8:2401");
		rig.task(90);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "9:2401");

		// A key frame is drawn straight into the movie, and so are the frames after it
		rig.task(100);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "10:2020");
		rig.task(110);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "11:2020");
	}

	void test_a_codec_that_does_not_mind_the_order_goes_straight_into_the_movie_after_a_preroll() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.decoder->_sensitive = false;
		rig.seekPrepared(73);
		rig.decoder->takeFlags();
		rig.setRate(kOne);

		rig.task(80);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "8:2020");
	}

	void test_a_frame_that_cannot_go_straight_into_the_movie_is_decoded_again_through_the_image_buffer() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_refuseDirect = true;
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.decoder->takeRefused(), "5");
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:3009 6:3409 7:2401");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 7);
		TS_ASSERT_EQUALS(rig.handler->referenceSample(), 7);
	}

	// A play

	void test_the_next_frame_of_a_play_is_decoded_alone() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();
		rig.setRate(kOne);

		rig.task(80);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "8:2020");
		rig.task(90);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "9:2020");
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), 9);
	}

	void test_the_frames_of_a_play_are_decoded_in_order_whatever_the_gaps_of_the_tasks() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();
		rig.setRate(kOne);

		// The movie task came late: the frames in between are decoded, in order
		rig.task(90);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "8:2020 9:2020");
	}

	void test_a_late_task_skips_the_frames_before_the_key_frame_that_it_reaches() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();
		rig.setRate(kOne);

		TS_ASSERT_EQUALS(rig.task(120), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "10:2020 11:2020 12:2020");
	}

	void test_a_play_decodes_a_key_frame_when_the_time_reaches_it() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(40);
		rig.decoder->take();
		rig.setRate(kOne);

		rig.task(50);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:2020");
		rig.task(60);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "6:2020");
	}

	// A play backward

	void test_a_backward_play_decodes_the_chain_again_from_the_key_frame_for_every_sample() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(150);
		rig.decoder->take();
		rig.setRate(-(int32)kOne);

		rig.task(140);
		TS_ASSERT_EQUALS(rig.decoder->take(), "10 11 12 13 14*");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 14);

		rig.task(130);
		TS_ASSERT_EQUALS(rig.decoder->take(), "10 11 12 13*");
	}

	// The sample descriptions

	void test_a_sample_is_decoded_in_the_description_of_its_chunk() {
		Spec spec = standard();
		spec.descriptionAt.push_back(10);

		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(30);
		TS_ASSERT_EQUALS(rig.decoder->take(true), "0:1 1:1 2:1 3:1*");

		rig.seekTo(120);
		TS_ASSERT_EQUALS(rig.decoder->take(true), "10:2 11:2 12:2*");

		rig.seekTo(80);
		TS_ASSERT_EQUALS(rig.decoder->take(true), "5:1 6:1 7:1 8:1*");
	}

	void test_a_description_change_in_the_middle_of_an_interval_goes_on() {
		// The key frame is in the first description and the delta frames after it are in the
		// second: the decoder is told, and the frames follow
		Spec spec = standard();
		spec.descriptionAt.push_back(7);

		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(90);
		TS_ASSERT_EQUALS(rig.decoder->take(true), "5:1 6:1 7:2 8:2 9:2*");
	}

	// The ends of the track

	void test_a_time_outside_the_track_decodes_nothing() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();

		TS_ASSERT_EQUALS(rig.task(400), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), -1);
	}

	// Errors

	void test_a_frame_that_fails_stops_the_decoding_and_the_next_task_tries_it_again() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->failAt(6, QuickTimeModern::kCodecBadDataErr);

		// The key frame was drawn before the frame that fails
		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTimeModern::kCodecBadDataErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 5);

		rig.decoder->healAll();
		TS_ASSERT_EQUALS(rig.task(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "6 7*");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 7);
	}

	void test_a_frame_with_nothing_to_draw_leaves_the_picture() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->failAt(7, QuickTime::kCodecNothingToBlitErr);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6 7*");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 6);
	}

	// The life of the handler

	void test_a_movie_that_is_not_active_lets_go_of_the_decoder() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();

		rig.handler->setActive(false);
		TS_ASSERT_EQUALS(rig.decoder->_resets, 1);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), -1);

		rig.handler->setActive(true);
		rig.task(80);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6 7 8*");
	}

	void test_a_frame_that_is_due_is_reported_and_not_decoded() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();

		rig.task(80, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDue);
		TS_ASSERT_EQUALS(rig.decoder->take(), "");
	}

	void test_a_new_matrix_makes_the_next_task_draw_the_sample_again() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 7);

		QuickTime::Matrix moved;
		QuickTime::matrixIdentity(moved);
		QuickTime::matrixTranslate(moved, 5 << 16, 0);
		rig.host.setMatrix(moved);
		rig.handler->displayStateChanged(true, false);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), -1);
	}

	void test_a_scrub_draws_the_key_frame_of_the_interval_first() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.handler->setPlayHints(QuickTimeModern::kHintScrubMode, QuickTimeModern::kHintScrubMode);
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "5:2020");

		// The next jump goes on from the key frame
		rig.seekTo(93);
		TS_ASSERT_EQUALS(rig.decoder->takeFlags(), "6:3020 7:3020 8:3020 9:2020");
	}
};
