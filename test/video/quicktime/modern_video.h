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

// The order in which the video handler decodes: which frames it asks of its decoder for a time, which of them are drawn, what a seek
// continues and what it starts again, and what the queue of each release decodes before its time. A decoder that writes down its calls
// stands for the ICM, so the samples are what counts here; the pictures are in modern_video_icm.h.

#include <cxxtest/TestSuite.h>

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

	// The frames of an interval of key frames

	void test_a_key_frame_is_decoded_alone() {
		Rig rig(QuickTime::kVersion3_0, standard());
		TS_ASSERT_EQUALS(rig.seekTo(100), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "10*");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 10);
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), 10);
	}

	void test_a_delta_frame_is_decoded_after_the_frames_since_its_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6 7*");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 7);
	}

	void test_only_the_last_frame_is_drawn() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(99);

		TS_ASSERT_EQUALS(rig.decoder->_calls.size(), 5u);
		for (uint i = 0; i < rig.decoder->_calls.size(); i++) {
			TS_ASSERT_EQUALS(rig.decoder->_calls[i].sample, 5 + i);
			TS_ASSERT_EQUALS(rig.decoder->_calls[i].draw, i == 4);
			TS_ASSERT_EQUALS(rig.decoder->_calls[i].size, 4u);
		}
	}

	void test_the_next_frame_of_a_play_is_decoded_alone() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();

		rig.task(80);
		TS_ASSERT_EQUALS(rig.decoder->take(), "8*");
		rig.task(90);
		TS_ASSERT_EQUALS(rig.decoder->take(), "9*");
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), 9);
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
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6*");

		rig.seekTo(90);
		TS_ASSERT_EQUALS(rig.decoder->take(), "7 8 9*");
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
		TS_ASSERT_EQUALS(rig.decoder->take(), "15*");
	}

	void test_the_frame_on_show_drawn_again_is_decoded_from_its_key_frame() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(170);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15 16 17*");

		// The picture was erased: the movie asks for it again
		rig.task(170, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15 16 17*");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
	}

	void test_a_decoder_that_can_draw_its_frame_again_is_not_asked_to_decode_it_again() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.seekTo(170);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15 16 17*");

		rig.task(170, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(rig.decoder->take(), "");
		TS_ASSERT_EQUALS(rig.decoder->takeRedrawn(), "17");
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);

		// The next frame goes on from the one that was drawn again
		rig.task(180);
		TS_ASSERT_EQUALS(rig.decoder->take(), "18*");
		TS_ASSERT_EQUALS(rig.decoder->takeRedrawn(), "");
	}

	void test_a_frame_is_drawn_again_only_while_it_is_the_last_one_decoded() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->_redraws = true;
		rig.seekTo(170);
		rig.seekTo(120);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15 16 17* 10 11 12*");
		TS_ASSERT_EQUALS(rig.decoder->takeRedrawn(), "");

		// A seek back to the sample that was left decodes it: the decoder holds the other one
		rig.seekTo(170);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15 16 17*");
		TS_ASSERT_EQUALS(rig.decoder->takeRedrawn(), "");
	}

	void test_a_media_of_key_frames_only_decodes_one_frame_for_a_time() {
		Spec spec = standard();
		spec.keys.clear();

		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(73);
		TS_ASSERT_EQUALS(rig.decoder->take(), "7*");

		rig.seekTo(30);
		TS_ASSERT_EQUALS(rig.decoder->take(), "3*");

		rig.task(40);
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
		// The key frame is in the first description and the delta frames after it are in the second: the decoder is told, and the frames follow
		Spec spec = standard();
		spec.descriptionAt.push_back(7);

		Rig rig(QuickTime::kVersion3_0, spec);
		rig.seekTo(90);
		TS_ASSERT_EQUALS(rig.decoder->take(true), "5:1 6:1 7:2 8:2 9:2*");
	}

	// The ends of the track

	void test_a_time_outside_the_track_decodes_nothing_and_the_decoder_keeps_its_place() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();

		TS_ASSERT_EQUALS(rig.task(400), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "");
		TS_ASSERT_EQUALS(rig.handler->shownSample(), -1);
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), 7);

		// Back in the track, the next frame goes on from the place of the decoder
		rig.seekTo(80);
		TS_ASSERT_EQUALS(rig.decoder->take(), "8*");
	}

	// Errors

	void test_a_frame_that_fails_stops_the_decoding_and_the_next_task_tries_it_again() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.decoder->failAt(6, QuickTimeModern::kCodecBadDataErr);

		TS_ASSERT_EQUALS(rig.seekTo(73), QuickTimeModern::kCodecBadDataErr);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6");
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), 5);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), -1);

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
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.handler->shownSample(), -1);
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), 6);
	}

	// The life of the handler

	void test_a_movie_that_is_not_active_lets_go_of_the_decoder() {
		Rig rig(QuickTime::kVersion3_0, standard());
		rig.seekTo(70);
		rig.decoder->take();

		rig.handler->setActive(false);
		TS_ASSERT_EQUALS(rig.decoder->_resets, 1);
		TS_ASSERT_EQUALS(rig.handler->decodedSample(), -1);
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

	// The queue of each release

	void test_the_queue_of_3_0_decodes_nothing_ahead() {
		Rig rig(QuickTime::kVersion3_0, standard(), true);
		rig.seekTo(30);
		TS_ASSERT_EQUALS(rig.decoder->take(), "0 1 2 3*");

		rig.handler->setRate(kOne);
		rig.task(40);
		TS_ASSERT_EQUALS(rig.decoder->take(), "4*");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 0u);

		rig.task(50);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5*");
		TS_ASSERT_EQUALS(rig.decoder->takeShown(), "");
	}

	void test_the_queue_of_4_1_2_decodes_ahead_in_order() {
		Rig rig(QuickTime::kVersion4_12, standard(), true);

		// A movie that stands looks at one picture only
		rig.seekTo(30);
		TS_ASSERT_EQUALS(rig.decoder->take(), "0 1 2 3*");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 0u);

		// An eighth of a second of the media that follows the frame is decoded without drawing, from the frame after it
		rig.handler->setRate(kOne);
		rig.task(40);
		TS_ASSERT_EQUALS(rig.decoder->take(), "4* 5 6 7 8 9 10 11");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 7u);
	}

	void test_a_frame_decoded_ahead_is_shown_when_its_time_comes_and_the_queue_goes_on() {
		Rig rig(QuickTime::kVersion4_12, standard(), true);
		rig.seekTo(30);
		rig.handler->setRate(kOne);
		rig.task(40);
		rig.decoder->take();

		rig.task(50);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.decoder->takeShown(), "5");
		TS_ASSERT_EQUALS(rig.decoder->take(), "12");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 7u);
		TS_ASSERT_EQUALS(rig.handler->shownSample(), 5);

		// A time that skips frames shows the one that is asked for and drops the ones before it
		rig.task(80);
		TS_ASSERT_EQUALS(rig.decoder->takeShown(), "8");
		TS_ASSERT_EQUALS(rig.decoder->take(), "13 14 15");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 7u);
	}

	void test_the_queue_stops_at_the_last_sample() {
		Rig rig(QuickTime::kVersion4_12, standard(), true);
		rig.seekTo(150);
		rig.handler->setRate(kOne);
		rig.task(160);
		TS_ASSERT_EQUALS(rig.decoder->take(), "15* 16* 17 18 19");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 3u);

		rig.task(170);
		TS_ASSERT_EQUALS(rig.decoder->take(), "");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 2u);
	}

	void test_a_seek_drops_the_frames_decoded_ahead() {
		Rig rig(QuickTime::kVersion4_12, standard(), true);
		rig.seekTo(30);
		rig.handler->setRate(kOne);
		rig.task(40);
		rig.decoder->take();
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 7u);

		rig.handler->timeJumped();
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 0u);

		// The frame that the decoder is at is not the one asked for: the decoding goes on from the key frame
		rig.seekTo(60);
		TS_ASSERT_EQUALS(rig.decoder->takeShown(), "");
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6* 7 8 9 10 11 12 13");
	}

	void test_a_stop_keeps_the_frames_decoded_ahead_and_a_turn_of_the_direction_drops_them() {
		Rig rig(QuickTime::kVersion4_12, standard(), true);
		rig.seekTo(30);
		rig.handler->setRate(kOne);
		rig.task(40);
		rig.decoder->take();

		rig.handler->setRate(0);
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 7u);

		rig.handler->setRate(kOne);
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 7u);

		rig.handler->setRate(-kOne);
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 0u);
	}

	void test_a_decoder_that_cannot_hold_a_frame_leaves_the_queue_of_4_1_2_empty() {
		Rig rig(QuickTime::kVersion4_12, standard(), false);
		rig.seekTo(30);
		rig.handler->setRate(kOne);
		rig.task(40);
		TS_ASSERT_EQUALS(rig.decoder->take(), "0 1 2 3* 4*");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 0u);
	}

	void test_the_queue_of_5_02_is_the_one_of_4_1_2() {
		Rig rig(QuickTime::kVersion5_02, standard(), true);
		rig.seekTo(30);
		rig.handler->setRate(kOne);
		rig.task(40);
		TS_ASSERT_EQUALS(rig.decoder->take(), "0 1 2 3* 4* 5 6 7 8 9 10 11");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 7u);
	}

	void test_nothing_is_decoded_ahead_of_a_backward_play() {
		Rig rig(QuickTime::kVersion4_12, standard(), true);
		rig.seekTo(90);
		rig.decoder->take();

		rig.handler->setRate(-kOne);
		rig.seekTo(80);
		TS_ASSERT_EQUALS(rig.decoder->take(), "5 6 7 8*");
		TS_ASSERT_EQUALS(rig.handler->queue().pending(), 0u);
	}

	void test_the_component_makes_the_queue_of_the_release() {
		static const struct {
			QuickTime::Version version;
			bool ahead;
		} releases[] = {{QuickTime::kVersion3_0, false}, {QuickTime::kVersion4_12, true}, {QuickTime::kVersion5_02, true}};

		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			Rig rig(releases[i].version, standard(), true);
			rig.seekTo(30);
			rig.handler->setRate(kOne);
			rig.task(40);
			TS_ASSERT_EQUALS(rig.handler->queue().pending() != 0, releases[i].ahead);
		}
	}
};
