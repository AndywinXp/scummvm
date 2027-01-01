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

// The generic media handler: its task (the mapping of the movie time, when the media is served, the
// end of media, the next interesting time), the decision about composition, and the components that
// carry the handlers. The expectations are worked out by hand from the way QuickTime serves a
// media; the tests that read the output of the original engine are in modern_samples_reference.h
// and modern_media_reference.h.

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_media_support.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/video.h"

namespace QuickTimeModernMediaTest {

using namespace QuickTimeModern;

class TestHandlerComponent : public MediaHandlerComponent {
public:
	explicit TestHandlerComponent(int *deleted) : _deleted(deleted), _created(0) {}

	MediaHandler *createHandler() override {
		_created++;
		return new CountedHandler(_deleted);
	}

	class CountedHandler : public RecordingHandler {
	public:
		explicit CountedHandler(int *deleted) : _deleted(deleted) {}
		~CountedHandler() override { (*_deleted)++; }

	private:
		int *_deleted;
	};

	int *_deleted;
	int _created;
};

const uint32 kDirect = kHandlerHasSpatial | kHandlerCanClip | kHandlerCanMatte | kHandlerCanTransferMode | kHandlerCanHandleComplexMatrix;
const uint32 kBuffered = kHandlerHasSpatial | kHandlerNeedsBuffer;

} // End of namespace QuickTimeModernMediaTest

class QuickTimeModernMediaTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMediaTest::FakeHost FakeHost;
	typedef QuickTimeModernMediaTest::RecordingHandler Handler;

	bool _systemInstalled;

	static QuickTimeModern::MediaInit initFor(const FakeHost &host) {
		QuickTimeModern::MediaInit init;
		init.movieTimeScale = host._movieScale;
		init.mediaTimeScale = host._track.media.timeScale;
		init.movieDuration = host._movieDuration;
		init.trackDuration = host._track.duration;
		init.mediaDuration = host._track.media.duration;
		init.width = host._track.width;
		init.height = host._track.height;
		init.displayMatrix = host._matrix;
		return init;
	}

	static void start(Handler &handler, FakeHost &host, uint32 capabilities) {
		handler.setCaps(capabilities);
		TS_ASSERT_EQUALS(handler.initialize(host, initFor(host)), QuickTime::kNoErr);
		handler.setActive(true);
	}

	static uint32 task(Handler &handler, QuickTime::TimeValue time, uint32 flags = 0) {
		uint32 result = 0xFFFFFFFFu;
		TS_ASSERT_EQUALS(handler.task(flags, time, result), QuickTime::kNoErr);
		return result;
	}

	static QuickTime::Matrix translation(int h, int v) {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		QuickTime::matrixTranslate(matrix, h * 65536, v * 65536);
		return matrix;
	}

public:
	QuickTimeModernMediaTestSuite() : _systemInstalled(false) {}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		_systemInstalled = true;
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
		_systemInstalled = false;
	}

	// The composition decision

	void test_the_decision_about_composition_by_table() {
		using namespace QuickTimeModern;
		struct Case {
			uint32 capabilities;
			bool general;
			bool matte;
			uint16 mode;
			bool layer;
		};
		const uint32 S = kHandlerHasSpatial, CM = kHandlerCanMatte, CT = kHandlerCanTransferMode, NB = kHandlerNeedsBuffer, CX = kHandlerCanHandleComplexMatrix;
		const Case cases[] = {
			// a handler with no picture is never drawn through a layer
			{0, true, true, kModeBlend, false},
			{kHandlerWantsTime, false, false, kModeSrcCopy, false},
			// an opaque track is drawn straight into the movie
			{S, false, false, kModeSrcCopy, false},
			{S, false, false, kModeSrcCopy | kModeDitherCopy, false},
			{S, false, false, kModeNotSrcCopy, false},
			// a handler that needs a buffer, or cannot draw the matrix, always has a layer
			{S | NB, false, false, kModeSrcCopy, true},
			{S, true, false, kModeSrcCopy, true},
			{S | CX, true, false, kModeSrcCopy, false},
			{S | NB | CX | CT | CM, true, true, kModeSrcCopy, true},
			// what is not opaque needs a layer unless the handler draws the mode (or the mode is a
			// copy) and honours the matte
			{S, false, false, kModeSrcOr, true},
			{S | CT, false, false, kModeSrcOr, false},
			{S, false, false, kModeBlend, true},
			{S | CT, false, false, kModeBlend, false},
			{S, false, false, kModeTransparent, true},
			{S | CT, false, false, kModeTransparent, false},
			{S, false, false, kModeStraightAlpha, false},
			{S, false, true, kModeSrcCopy, true},
			{S | CM, false, true, kModeSrcCopy, false},
			{S | CT, false, true, kModeBlend, true},
			{S | CT | CM, false, true, kModeBlend, false},
			{S | CM, false, true, kModeSrcXor, true}
		};
		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			CompositionFacts facts;
			facts.capabilities = cases[i].capabilities;
			facts.matrixIsGeneral = cases[i].general;
			facts.hasMatte = cases[i].matte;
			facts.graphicsMode = cases[i].mode;
			TS_ASSERT_EQUALS(needsOffscreenLayer(facts), cases[i].layer);
			if (needsOffscreenLayer(facts) != cases[i].layer)
				warning("composition case %u", i);
		}
	}

	void test_a_track_is_opaque_when_it_copies_and_has_no_matte() {
		using namespace QuickTimeModern;
		GraphicsMode mode;
		TS_ASSERT(isTrackOpaque(mode, false));
		TS_ASSERT(!isTrackOpaque(mode, true));
		mode.mode = kModeNotSrcCopy | kModeDitherCopy;
		TS_ASSERT(isTrackOpaque(mode, false));
		const uint16 others[] = {kModeSrcOr, kModeSrcXor, kModeSrcBic, kModeNotSrcOr, kModeBlend, kModeTransparent, kModeAdMin, kModeStraightAlpha,
			kModeComposition};
		for (uint i = 0; i < ARRAYSIZE(others); i++) {
			mode.mode = others[i];
			TS_ASSERT(!isTrackOpaque(mode, false));
		}
	}

	void test_only_a_flip_a_rotation_or_a_perspective_makes_a_matrix_general() {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		TS_ASSERT(!QuickTimeModern::matrixNeedsGeneralTransform(matrix));
		matrix = translation(30, -4);
		TS_ASSERT(!QuickTimeModern::matrixNeedsGeneralTransform(matrix));
		QuickTime::matrixScale(matrix, 0x20000, 0x8000, 0, 0);
		TS_ASSERT(!QuickTimeModern::matrixNeedsGeneralTransform(matrix));
		QuickTime::matrixScale(matrix, -0x10000, 0x10000, 0, 0);
		TS_ASSERT(QuickTimeModern::matrixNeedsGeneralTransform(matrix));
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = 0;
		matrix.m[0][1] = 0x10000;
		matrix.m[1][0] = -0x10000;
		matrix.m[1][1] = 0;
		TS_ASSERT(QuickTimeModern::matrixNeedsGeneralTransform(matrix));
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][2] = 0x1000;
		TS_ASSERT(QuickTimeModern::matrixNeedsGeneralTransform(matrix));
	}

	// The task

	void test_the_media_is_served_when_the_sample_changes_and_not_between() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);

		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._idle[0].mediaTime, 0);
		// the first service of a handler is a forced one
		TS_ASSERT(handler._idle[0].flags & QuickTimeModern::kTaskForce);

		// the same time, and times inside the sample, serve nothing
		task(handler, 0);
		task(handler, 10);
		task(handler, 19);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);

		task(handler, 20);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT_EQUALS(handler._idle[1].mediaTime, 20);
		task(handler, 39);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		task(handler, 40);
		TS_ASSERT_EQUALS(handler._idle.size(), 3u);

		// a jump over some samples serves the one it lands in
		task(handler, 150);
		TS_ASSERT_EQUALS(handler._idle.size(), 4u);
		TS_ASSERT_EQUALS(handler._idle[3].mediaTime, 150);
		// back to a sample that was on show earlier: a movie that jumps back tells its handlers
		// first
		handler.timeJumped();
		task(handler, 5);
		TS_ASSERT_EQUALS(handler._idle.size(), 5u);
		TS_ASSERT_EQUALS(handler._idle[4].mediaTime, 5);
	}

	void test_the_media_time_goes_through_the_edits_and_the_rate_of_the_edit() {
		FakeHost host;
		host.makeMedia(10, 20);
		// the first half of the media at twice the speed, then the whole of it shown from the start
		host.addEdit(50, 0, 0x20000);
		host.addEdit(100, 0);
		host.buildEdits(true);
		host.setMovieDuration(150);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);

		task(handler, 10);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._idle[0].mediaTime, 20);
		task(handler, 60);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT_EQUALS(handler._idle[1].mediaTime, 10);
	}

	void test_the_end_of_media_is_told_once_until_the_media_is_back() {
		FakeHost host;
		host.makeMedia(10, 20);
		// the track shows 100 ticks of media, then nothing for 50
		host.addEdit(100, 0);
		host.addEdit(50, -1);
		host.buildEdits(true);
		host.setMovieDuration(150);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);

		task(handler, 50);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._endOfMedia, 0);

		task(handler, 120);
		TS_ASSERT_EQUALS(handler._endOfMedia, 1);
		task(handler, 130);
		task(handler, 149);
		TS_ASSERT_EQUALS(handler._endOfMedia, 1);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);

		// the media is back: another sample is served, and the end is told again at the next gap
		task(handler, 60);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		task(handler, 120);
		TS_ASSERT_EQUALS(handler._endOfMedia, 2);
	}

	void test_the_time_at_the_end_of_the_segment_looks_one_tick_back() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);

		// the end of the movie has no media, the last tick does
		task(handler, 200, QuickTimeModern::kTaskAtEnd);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._idle[0].mediaTime, 199);
		TS_ASSERT_EQUALS(handler._endOfMedia, 0);

		// without the flag the same time is past the media
		Handler other;
		start(other, host, QuickTimeModernMediaTest::kDirect);
		task(other, 200);
		TS_ASSERT_EQUALS(other._idle.size(), 0u);
		TS_ASSERT_EQUALS(other._endOfMedia, 1);
	}

	void test_the_handler_knows_the_movie_time_of_the_task_that_it_serves() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		TS_ASSERT_EQUALS(handler.taskTime(), -1);

		task(handler, 50);
		TS_ASSERT_EQUALS(handler.taskTime(), 50);

		task(handler, 200, QuickTimeModern::kTaskAtEnd);
		TS_ASSERT_EQUALS(handler.taskTime(), 200);
	}

	void test_a_handler_with_no_scheduler_looks_for_the_end_where_the_release_does() {
		const uint32 caps = QuickTimeModernMediaTest::kDirect | QuickTimeModern::kHandlerNoScheduler;
		// the movie is longer than the track: the track ends at 200, the movie at 400
		FakeHost old(QuickTime::kVersion3_0);
		old.makeMedia(10, 20);
		old.setMovieDuration(400);
		Handler first;
		start(first, old, caps);
		task(first, 200, QuickTimeModern::kTaskAtEnd);
		TS_ASSERT_EQUALS(first._idle.size(), 1u);
		// 3.0 looks one tick before the end of the active segment of the track
		TS_ASSERT_EQUALS(first._idle[0].mediaTime, 199);

		FakeHost newer(QuickTime::kVersion4_12);
		newer.makeMedia(10, 20);
		newer.setMovieDuration(400);
		Handler second;
		start(second, newer, caps);
		task(second, 200, QuickTimeModern::kTaskAtEnd);
		TS_ASSERT_EQUALS(second._idle.size(), 1u);
		// 4.1.2 looks one tick before the end of the movie, which is past the track
		TS_ASSERT_EQUALS(second._idle[0].mediaTime, -1);
	}

	void test_a_handler_with_no_scheduler_is_served_at_every_task() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect | QuickTimeModern::kHandlerNoScheduler);
		handler._result = QuickTimeModern::kResultDrew;

		task(handler, 0);
		task(handler, 0);
		task(handler, 5);
		TS_ASSERT_EQUALS(handler._idle.size(), 3u);
		TS_ASSERT_EQUALS(handler._endOfMedia, 0);
		// no sample is looked up: a time past the media is served with no media time
		task(handler, 250);
		TS_ASSERT_EQUALS(handler._idle.size(), 4u);
		TS_ASSERT_EQUALS(handler._idle[3].mediaTime, -1);
		TS_ASSERT_EQUALS(handler._endOfMedia, 0);
	}

	void test_a_handler_that_wants_time_is_served_at_every_task() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect | QuickTimeModern::kHandlerWantsTime);

		task(handler, 0);
		task(handler, 0);
		task(handler, 5);
		TS_ASSERT_EQUALS(handler._idle.size(), 3u);
		// only the first and the one that changed the sample are forced
		TS_ASSERT(handler._idle[0].flags & QuickTimeModern::kTaskForce);
		TS_ASSERT(!(handler._idle[1].flags & QuickTimeModern::kTaskForce));
		TS_ASSERT(!(handler._idle[2].flags & QuickTimeModern::kTaskForce));
		task(handler, 25);
		TS_ASSERT_EQUALS(handler._idle.size(), 4u);
		TS_ASSERT(handler._idle[3].flags & QuickTimeModern::kTaskForce);
	}

	void test_a_report_only_task_says_that_a_frame_is_due_and_draws_nothing() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);

		uint32 result = task(handler, 0, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(result & QuickTimeModern::kResultDue);
		TS_ASSERT_EQUALS(handler._idle.size(), 0u);

		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		result = task(handler, 5, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(!(result & QuickTimeModern::kResultDue));
		result = task(handler, 25, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(result & QuickTimeModern::kResultDue);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		// it is still due: the report changed nothing
		result = task(handler, 25, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(result & QuickTimeModern::kResultDue);
	}

	void test_a_handler_that_is_not_active_is_not_served_and_is_served_when_it_becomes_active() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		handler.setCaps(QuickTimeModernMediaTest::kDirect);
		TS_ASSERT_EQUALS(handler.initialize(host, initFor(host)), QuickTime::kNoErr);

		task(handler, 0);
		task(handler, 25);
		TS_ASSERT_EQUALS(handler._idle.size(), 0u);

		handler.setActive(true);
		task(handler, 30);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._idle[0].mediaTime, 30);

		// a handler that says it has nothing to do is not served either
		Handler quiet;
		start(quiet, host, QuickTimeModernMediaTest::kDirect | QuickTimeModern::kHandlerNoIdle);
		task(quiet, 0);
		TS_ASSERT_EQUALS(quiet._idle.size(), 0u);
	}

	void test_a_seek_inside_the_sample_on_show_draws_nothing_and_a_seek_to_another_one_does() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		task(handler, 45);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);

		handler.timeJumped();
		task(handler, 41);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		handler.timeJumped();
		task(handler, 100);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT_EQUALS(handler._idle[1].mediaTime, 100);
	}

	void test_the_changes_of_the_track_make_the_next_task_serve_the_sample_again() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		task(handler, 45);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);

		// a task for the same time serves nothing...
		task(handler, 45);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		// ... until what is on show is forgotten
		handler.invalidate();
		task(handler, 46);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT(handler._idle[1].flags & QuickTimeModern::kTaskForce);

		handler.graphicsModeChanged();
		task(handler, 47);
		TS_ASSERT_EQUALS(handler._idle.size(), 3u);

		handler.displayStateChanged(false, true);
		task(handler, 48);
		TS_ASSERT_EQUALS(handler._idle.size(), 4u);

		handler.trackEdited();
		task(handler, 49);
		TS_ASSERT_EQUALS(handler._idle.size(), 5u);

		// a forced task serves the sample on show again
		task(handler, 49, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(handler._idle.size(), 6u);
	}

	void test_a_handler_that_fails_is_served_again_at_the_next_task() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		handler._error = QuickTimeModern::kCodecErr;
		uint32 result = 0;
		TS_ASSERT_EQUALS(handler.task(0, 45, result), QuickTimeModern::kCodecErr);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);

		handler._error = QuickTime::kNoErr;
		task(handler, 45);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		task(handler, 45);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
	}

	void test_a_handler_may_ask_to_be_served_a_second_time_but_no_more() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		handler._again = 1;
		uint32 result = task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT(!(result & QuickTimeModern::kResultAgain));

		handler._again = 10;
		task(handler, 40);
		TS_ASSERT_EQUALS(handler._idle.size(), 4u);
	}

	void test_a_forced_update_serves_the_media_whatever_is_on_show() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		task(handler, 45);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);

		TS_ASSERT_EQUALS(handler.forceUpdate(45, 45), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT_EQUALS(handler._idle[1].mediaTime, 45);
		TS_ASSERT(handler._idle[1].flags & QuickTimeModern::kTaskForce);

		// a handler with no picture is not asked to draw
		Handler sound;
		start(sound, host, QuickTimeModern::kHandlerNoScheduler);
		TS_ASSERT_EQUALS(sound.forceUpdate(45, 45), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(sound._idle.size(), 0u);
	}

	void test_the_next_interesting_time_that_skips_the_tasks_follows_the_direction() {
		FakeHost host;
		host.makeMedia(10, 20);
		QuickTimeModernMediaTest::RecordingHandler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		QuickTime::TimeValue duration = -7;

		// forwards: the start of the next sample; nothing after the last one
		TS_ASSERT_EQUALS(handler.nextSampleChange(0, 0x10000, &duration), 20);
		TS_ASSERT_EQUALS(duration, 0);
		TS_ASSERT_EQUALS(handler.nextSampleChange(19, 0x10000, nullptr), 20);
		TS_ASSERT_EQUALS(handler.nextSampleChange(20, 0x10000, nullptr), 40);
		TS_ASSERT_EQUALS(handler.nextSampleChange(0, 0, nullptr), 20);
		TS_ASSERT_EQUALS(handler.nextSampleChange(180, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextSampleChange(199, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextSampleChange(200, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextSampleChange(201, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextSampleChange(-1, 0x10000, nullptr), -1);

		// backwards: the start of the sample before, and how long that sample lasts
		TS_ASSERT_EQUALS(handler.nextSampleChange(100, -0x10000, &duration), 80);
		TS_ASSERT_EQUALS(duration, 20);
		TS_ASSERT_EQUALS(handler.nextSampleChange(81, -0x10000, &duration), 60);
		TS_ASSERT_EQUALS(handler.nextSampleChange(200, -0x10000, &duration), 180);
		TS_ASSERT_EQUALS(handler.nextSampleChange(30, -0x10000, &duration), 0);
		TS_ASSERT_EQUALS(handler.nextSampleChange(10, -0x10000, &duration), -1);
		TS_ASSERT_EQUALS(handler.nextSampleChange(0, -0x10000, &duration), -1);
		TS_ASSERT_EQUALS(duration, 0);
	}

	void test_the_next_interesting_time_of_the_media_for_samples_in_both_directions() {
		FakeHost host;
		host.makeMedia(5, 40);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		QuickTime::TimeValue duration = -1;
		const uint32 sample = QuickTime::kNextTimeMediaSample;
		const uint32 edge = QuickTime::kNextTimeEdgeOK;

		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 0, 0x10000, &duration), 40);
		TS_ASSERT_EQUALS(duration, 40);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 1, 0x10000, nullptr), 40);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 40, 0x10000, nullptr), 80);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 159, 0x10000, nullptr), 160);
		// there is no sample after the last one, and none after the end
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 160, 0x10000, &duration), -1);
		TS_ASSERT_EQUALS(duration, 0);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 200, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 201, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, -1, 0x10000, nullptr), -1);

		// backwards the sample the time is in does not count, the one before does
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 100, -0x10000, &duration), 40);
		TS_ASSERT_EQUALS(duration, 40);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 40, -0x10000, &duration), 0);
		TS_ASSERT_EQUALS(duration, 0);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 1, -0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample, 0, -0x10000, nullptr), -1);

		// the edge may count: the start of the sample the time is at
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample | edge, 40, 0x10000, nullptr), 40);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample | edge, 41, 0x10000, nullptr), 80);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample | edge, 40, -0x10000, nullptr), 40);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample | edge, 41, -0x10000, nullptr), 40);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sample | edge, 200, 0x10000, nullptr), -1);

		// a step is a search for the next sample, and the flags that the media does not know find
		// nothing
		TS_ASSERT_EQUALS(handler.nextInterestingTime(QuickTime::kNextTimeStep, 0, 0x10000, nullptr), 40);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(QuickTime::kNextTimeTrackEdit, 0, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(0, 0, 0x10000, nullptr), -1);
	}

	void test_the_next_interesting_time_of_the_media_for_key_frames() {
		FakeHost host;
		host.makeMedia(5, 40);
		// the samples 0 and 2 are key frames
		host._track.media.samples.syncSamples.push_back(0);
		host._track.media.samples.syncSamples.push_back(2);
		host._track.media.samples.hasStss = true;
		host._track.media.samples.finish();
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		const uint32 sync = QuickTime::kNextTimeSyncSample;
		QuickTime::TimeValue duration = -1;

		// the next key frame, from before it and from inside the sample of a key frame
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 0, 0x10000, &duration), 80);
		// nothing follows the key frame at 80, so its sample lasts to the end of the media
		TS_ASSERT_EQUALS(duration, 120);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 50, 0x10000, nullptr), 80);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 79, 0x10000, nullptr), 80);
		// there is none after the last key frame
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 80, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 150, 0x10000, nullptr), -1);
		// backwards from a frame after a key frame the search starts at that key frame and finds
		// the one before it
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 150, -0x10000, nullptr), 0);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 90, -0x10000, nullptr), 0);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 30, -0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(sync, 0, -0x10000, nullptr), -1);
	}

	void test_the_next_interesting_time_of_the_media_for_a_change_of_description() {
		FakeHost host;
		host.makeMedia(5, 40, 3);
		// the first chunk of three samples has the description 1, the second of two the description
		// 2
		QuickTime::MediaInfo &media = host._track.media;
		media.samples.descriptions.push_back(media.samples.descriptions[0]);
		media.samples.sampleToChunk.clear();
		QuickTime::SampleToChunkEntry first;
		first.firstChunk = 0;
		first.samplesPerChunk = 3;
		first.descriptionId = 1;
		QuickTime::SampleToChunkEntry second;
		second.firstChunk = 1;
		second.samplesPerChunk = 2;
		second.descriptionId = 2;
		media.samples.sampleToChunk.push_back(first);
		media.samples.sampleToChunk.push_back(second);
		media.samples.finish();
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		const uint32 edit = QuickTime::kNextTimeMediaEdit;

		// forwards: where the description changes, and nothing after the last
		TS_ASSERT_EQUALS(handler.nextInterestingTime(edit, 0, 0x10000, nullptr), 120);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(edit, 100, 0x10000, nullptr), 120);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(edit, 130, 0x10000, nullptr), -1);
		// backwards with the edge: the start of the run of the description the time is in
		TS_ASSERT_EQUALS(handler.nextInterestingTime(edit | QuickTime::kNextTimeEdgeOK, 130, -0x10000, nullptr), 120);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(edit | QuickTime::kNextTimeEdgeOK, 150, -0x10000, nullptr), 120);
		// a media with one description has no boundaries
		FakeHost plain;
		plain.makeMedia(5, 40);
		Handler other;
		start(other, plain, QuickTimeModernMediaTest::kDirect);
		TS_ASSERT_EQUALS(other.nextInterestingTime(edit, 0, 0x10000, nullptr), -1);
	}

	// Drawing through a layer

	void test_a_handler_that_needs_a_buffer_draws_into_a_layer_of_the_size_of_the_track() {
		FakeHost host;
		host.makeMedia(10, 20, 1, 16, 64, 48);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kBuffered);

		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		QuickTimeModern::Layer *layer = handler._idle[0].target;
		TS_ASSERT(layer != nullptr);
		if (!layer)
			return;

		TS_ASSERT_EQUALS(layer->bounds().width(), 64);
		TS_ASSERT_EQUALS(layer->bounds().height(), 48);
		TS_ASSERT_EQUALS(layer->surface().w, 64);
		TS_ASSERT(layer->surface().format == host.theCompositor().surface().format);
		TS_ASSERT(handler.surfaceOf(layer).getPixels() == layer->surface().getPixels());
		TS_ASSERT_EQUALS(handler.boundsOf(layer).width(), 64);

		// the layer is put into the movie where the track is, with the clip, the matte and the mode
		// of the track
		TS_ASSERT_EQUALS(handler._compose.size(), 1u);
		TS_ASSERT(handler._compose[0].layer == layer);
		TS_ASSERT(handler._compose[0].destination == nullptr);
		TS_ASSERT_EQUALS(handler._compose[0].mode, QuickTimeModern::kModeSrcCopy);
		TS_ASSERT_EQUALS(handler._compose[0].matrix.m[2][0], 0);
		TS_ASSERT_EQUALS(handler._compose[0].matrix.m[2][1], 0);
		TS_ASSERT(QuickTime::matrixEqual(handler.drawMatrix(), host._matrix));
	}

	void test_a_layer_is_drawn_again_only_when_the_sample_changes_but_always_put_into_the_movie_when_forced() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kBuffered);
		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._compose.size(), 1u);

		task(handler, 5);
		TS_ASSERT_EQUALS(handler._compose.size(), 1u);
		// the movie asks for the picture again: the layer still shows the sample, so only the
		// composition runs
		task(handler, 5, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._compose.size(), 2u);

		task(handler, 25);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT_EQUALS(handler._compose.size(), 3u);
		TS_ASSERT(handler._idle[1].target == handler._idle[0].target);

		handler.graphicsModeChanged();
		task(handler, 26);
		TS_ASSERT_EQUALS(handler._idle.size(), 3u);
		TS_ASSERT_EQUALS(handler._compose.size(), 4u);
	}

	void test_a_handler_with_no_scheduler_or_that_wants_time_draws_its_layer_every_time() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kBuffered | QuickTimeModern::kHandlerWantsTime);
		handler._result = QuickTimeModern::kResultDrew;
		task(handler, 0);
		task(handler, 5);
		task(handler, 6);
		TS_ASSERT_EQUALS(handler._idle.size(), 3u);
		// and a task that did not draw anything composes nothing
		handler._result = 0;
		task(handler, 7);
		TS_ASSERT_EQUALS(handler._idle.size(), 4u);
		TS_ASSERT_EQUALS(handler._compose.size(), 3u);
	}

	void test_the_layer_follows_the_matrix_of_the_track() {
		FakeHost host;
		host.makeMedia(10, 20, 1, 16, 64, 48);
		Handler handler;
		// the layer is the area of the movie that the track covers, at its own origin, put in place
		// by a translation
		host._matrix = translation(10, 20);
		start(handler, host, QuickTimeModernMediaTest::kBuffered);
		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT_EQUALS(handler._idle[0].target->bounds().width(), 64);
		TS_ASSERT_EQUALS(handler._compose.size(), 1u);
		TS_ASSERT_EQUALS(handler._compose[0].matrix.m[2][0], 10 << 16);
		TS_ASSERT_EQUALS(handler._compose[0].matrix.m[2][1], 20 << 16);
		// the handler draws the track with the matrix that takes the origin of the layer to the
		// track
		TS_ASSERT(QuickTime::matrixEqual(handler.drawMatrix(), translation(0, 0)));

		// scaled by two: the layer is as large as the picture on the screen
		host._matrix = translation(0, 0);
		QuickTime::matrixScale(host._matrix, 0x20000, 0x20000, 0, 0);
		handler.displayStateChanged(true, false);
		task(handler, 25);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT_EQUALS(handler._idle[1].target->bounds().width(), 128);
		TS_ASSERT_EQUALS(handler._idle[1].target->bounds().height(), 96);
		TS_ASSERT(QuickTime::matrixEqual(handler.drawMatrix(), host._matrix));
		TS_ASSERT_EQUALS(handler._compose[1].matrix.m[2][0], 0);
	}

	void test_a_matrix_that_the_handler_cannot_draw_makes_a_layer_with_the_whole_matrix_applied_on_composing() {
		FakeHost host;
		host.makeMedia(10, 20, 1, 64, 64, 48);
		Handler handler;
		// a flip
		QuickTime::matrixScale(host._matrix, -0x10000, 0x10000, 0, 0);
		start(handler, host, QuickTimeModernMediaTest::kBuffered);
		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		QuickTimeModern::Layer *layer = handler._idle[0].target;
		TS_ASSERT(layer != nullptr);
		if (!layer)
			return;

		TS_ASSERT_EQUALS(layer->bounds().width(), 64);
		TS_ASSERT(QuickTime::matrixEqual(handler.drawMatrix(), translation(0, 0)));
		TS_ASSERT_EQUALS(handler._compose.size(), 1u);
		TS_ASSERT(QuickTime::matrixEqual(handler._compose[0].matrix, host._matrix));

		// a handler that draws any matrix keeps the flip and draws directly when the track is
		// opaque
		Handler capable;
		start(capable, host, QuickTimeModernMediaTest::kDirect);
		task(capable, 0);
		TS_ASSERT_EQUALS(capable._idle.size(), 1u);
		TS_ASSERT(capable._idle[0].target == nullptr);
		TS_ASSERT_EQUALS(capable._compose.size(), 0u);
	}

	void test_a_matte_makes_a_layer_that_the_compositor_draws_with_the_mode_of_a_handler_that_draws_modes() {
		FakeHost host;
		host.makeMedia(10, 20);
		host._matte.reset(new QuickTimeModern::Matte());
		host._matte->bounds = Common::Rect(0, 0, 4, 4);
		host._matte->alpha.resize(16);
		Handler handler;
		start(handler, host, QuickTimeModern::kHandlerHasSpatial | QuickTimeModern::kHandlerCanTransferMode);
		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		TS_ASSERT(handler._idle[0].target != nullptr);
		TS_ASSERT_EQUALS(handler._compose.size(), 1u);
		// the handler drew with the mode of the track, so the compositor only dither copies
		TS_ASSERT_EQUALS(handler._compose[0].mode, QuickTimeModern::kModeDitherCopy);

		// a track with a matte is not opaque
		bool opaque = true, composite = true;
		handler.getTrackOpaque(opaque, composite);
		TS_ASSERT(!opaque);
		TS_ASSERT(!composite);
	}

	void test_a_handler_that_draws_directly_is_given_the_composite_of_the_movie_when_there_is_one() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		task(handler, 0);
		TS_ASSERT_EQUALS(handler._idle.size(), 1u);
		// no composite: the surface of the movie, which is no layer
		TS_ASSERT(handler._idle[0].target == nullptr);
		TS_ASSERT(&handler.surfaceOf(nullptr) == &host.theCompositor().surface());
		TS_ASSERT(handler.boundsOf(nullptr) == host.theCompositor().box());

		host.theCompositor().setCompositeNeeded(true);
		QuickTimeModern::Layer *composite = host.theCompositor().composite();
		TS_ASSERT(composite != nullptr);
		task(handler, 25);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT(handler._idle[1].target == composite);
		TS_ASSERT(handler.boundsOf(composite) == host.theCompositor().box());

		// a handler with no picture is given nothing to draw into
		Handler sound;
		start(sound, host, QuickTimeModern::kHandlerWantsTime);
		task(sound, 0);
		TS_ASSERT_EQUALS(sound._idle.size(), 1u);
		TS_ASSERT(sound._idle[0].target == nullptr);
	}

	void test_a_handler_that_draws_over_what_is_behind_it_finds_those_pixels_in_its_layer() {
		FakeHost host(QuickTime::kVersion3_0, 32);
		host.makeMedia(10, 20, 1, 16, 8, 4);
		Graphics::ManagedSurface &movie = host.theCompositor().surface();
		movie.fillRect(Common::Rect(0, 0, movie.w, movie.h), 0xFF102030);
		movie.fillRect(Common::Rect(5, 3, 9, 6), 0xFFA0B0C0);
		host._matrix = translation(4, 2);

		struct Peek : public Handler {
			void look(const QuickTimeModern::Layer *layer) {
				_seen.clear();
				for (int y = 0; y < layer->surface().h; y++) {
					for (int x = 0; x < layer->surface().w; x++)
						_seen.push_back(*(const uint32 *)layer->surface().getBasePtr(x, y));
				}
			}

			QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, QuickTimeModern::Layer *target, uint32 &result) override {
				look(target);
				return Handler::idle(mediaTime, flags, target, result);
			}

			Common::Array<uint32> _seen;
		} handler;
		start(handler, host, QuickTimeModern::kHandlerHasSpatial | QuickTimeModern::kHandlerNeedsBuffer | QuickTimeModern::kHandlerWantsDestinationPixels);
		task(handler, 0);
		TS_ASSERT_EQUALS(handler._seen.size(), 32u);
		if (handler._seen.size() != 32)
			return;

		// the track covers (4,2) to (12,6) of the movie: the block at (5,3)-(9,6) is its pixels
		// from (1,1) to (5,4)
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++) {
				const bool inBlock = x >= 1 && x < 5 && y >= 1 && y < 4;
				TS_ASSERT_EQUALS(handler._seen[y * 8 + x], inBlock ? 0xFFA0B0C0u : 0xFF102030u);
			}
		}
	}

	void test_the_layer_goes_when_the_handler_no_longer_needs_it() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kBuffered);
		task(handler, 0);
		TS_ASSERT(handler._idle[0].target != nullptr);

		handler.setCaps(QuickTimeModernMediaTest::kDirect);
		task(handler, 25);
		TS_ASSERT_EQUALS(handler._idle.size(), 2u);
		TS_ASSERT(handler._idle[1].target == nullptr);
	}

	// The calls of the movie and the generic answers

	void test_the_track_is_opaque_when_it_copies_and_the_handler_shows_visual_media_when_it_has_a_picture() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		bool opaque = false, composite = true;
		handler.getTrackOpaque(opaque, composite);
		TS_ASSERT(opaque);
		TS_ASSERT(!composite);
		host._mode.mode = QuickTimeModern::kModeBlend;
		handler.getTrackOpaque(opaque, composite);
		TS_ASSERT(!opaque);

		TS_ASSERT(handler.hasCharacteristic(QuickTimeModern::kVisualCharacteristic));
		TS_ASSERT(!handler.hasCharacteristic(QuickTimeModern::kAudioCharacteristic));
		Handler sound;
		start(sound, host, 0);
		TS_ASSERT(!sound.hasCharacteristic(QuickTimeModern::kVisualCharacteristic));
	}

	void test_the_active_segment_is_the_part_of_the_movie_segment_that_the_track_shows_media_in() {
		FakeHost host;
		host.makeMedia(10, 20);
		// nothing for 30, then 100 of media, then nothing for 20
		host.addEdit(30, -1);
		host.addEdit(100, 0);
		host.addEdit(20, -1);
		host.buildEdits(true);
		host.setMovieDuration(150);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);
		TS_ASSERT_EQUALS(handler.activeStart(), 30);
		TS_ASSERT_EQUALS(handler.activeEnd(), 130);

		// the active segment of the movie cuts it
		host._segmentStart = 50;
		host._segmentEnd = 100;
		handler.trackEdited();
		TS_ASSERT_EQUALS(handler.activeStart(), 50);
		TS_ASSERT_EQUALS(handler.activeEnd(), 100);
		host._segmentStart = 0;
		host._segmentEnd = 20;
		handler.trackEdited();
		TS_ASSERT_EQUALS(handler.activeStart(), -1);
		TS_ASSERT_EQUALS(handler.activeEnd(), -1);

		// the movie may also tell it
		handler.setActiveSegment(10, 70);
		TS_ASSERT_EQUALS(handler.activeStart(), 10);
		TS_ASSERT_EQUALS(handler.activeEnd(), 70);
		handler.setActiveSegment(-1, -1);
		TS_ASSERT_EQUALS(handler.activeStart(), -1);
		TS_ASSERT_EQUALS(handler.activeEnd(), -1);
	}

	void test_a_refreshed_segment_is_told_to_the_handler_unless_it_is_the_one_that_it_has() {
		FakeHost host;
		host.makeMedia(10, 20);
		host.addEdit(30, -1);
		host.addEdit(100, 0);
		host.addEdit(20, -1);
		host.buildEdits(true);
		host.setMovieDuration(150);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);

		// the track shows media from 30 to 130: the handler was told when it was made active
		TS_ASSERT_EQUALS(handler._segments.size(), 1u);
		TS_ASSERT_EQUALS(handler._segments[0].start, 30);
		TS_ASSERT_EQUALS(handler._segments[0].end, 130);

		// the same segment again is not told again
		handler.trackEdited();
		TS_ASSERT_EQUALS(handler._segments.size(), 1u);

		host._segmentStart = 50;
		host._segmentEnd = 100;
		handler.trackEdited();
		TS_ASSERT_EQUALS(handler._segments.size(), 2u);
		TS_ASSERT_EQUALS(handler._segments[1].start, 50);
		TS_ASSERT_EQUALS(handler._segments[1].end, 100);
	}

	void test_an_edit_with_a_media_time_below_minus_one_is_no_gap_for_the_active_segment() {
		FakeHost host;
		host.makeMedia(10, 20);
		host.addEdit(30, -2);
		host.addEdit(100, 0);
		host.buildEdits(true);
		host.setMovieDuration(130);
		Handler handler;
		start(handler, host, QuickTimeModernMediaTest::kDirect);

		// the first edit maps no media, but only a media time of -1 is a gap: the segment starts
		// with it
		TS_ASSERT_EQUALS(handler.activeStart(), 0);
		TS_ASSERT_EQUALS(handler.activeEnd(), 130);
	}

	void test_a_handler_that_was_never_started_answers_and_does_nothing() {
		Handler handler;
		handler.setCaps(QuickTimeModernMediaTest::kDirect);
		TS_ASSERT_EQUALS(handler.setActive(true), QuickTime::kNoErr);
		handler.trackEdited();
		handler.timeJumped();
		handler.displayStateChanged(true, true);
		TS_ASSERT_EQUALS(task(handler, 0), 0u);
		TS_ASSERT_EQUALS(handler.forceUpdate(0, 0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(handler.nextInterestingTime(QuickTime::kNextTimeMediaSample, 0, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.nextSampleChange(0, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(handler.sampleAt(0), -1);
		TS_ASSERT_EQUALS(handler._idle.size(), 0u);
		bool opaque = false, composite = true;
		handler.getTrackOpaque(opaque, composite);
		TS_ASSERT(opaque);
	}

	void test_the_play_hints_are_kept_under_their_mask() {
		FakeHost host;
		host.makeMedia(10, 20);
		Handler handler;
		start(handler, host, 0);
		handler.setPlayHints(0x0F, 0xFF);
		handler.setPlayHints(0x10, 0x03);
		TS_ASSERT_EQUALS(handler.playHints(), 0x0Cu);
	}

	// The components

	void test_a_media_handler_component_makes_a_handler_for_each_instance_and_deletes_it_with_the_instance() {
		FakeHost host;
		int deleted = 0;
		QuickTimeModernMediaTest::TestHandlerComponent *component = new QuickTimeModernMediaTest::TestHandlerComponent(&deleted);
		QuickTime::ComponentInfo info;
		info.name = "Test Media";
		const QuickTime::ComponentID id = host._manager.registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('t', 'e', 's', 't')), info, component,
			QuickTime::kRegisterOwned);
		TS_ASSERT(id != 0);

		QuickTime::ComponentInstance *first = host._manager.openDefault(QuickTimeModern::kMediaHandlerComponentType, MKTAG('t', 'e', 's', 't'));
		QuickTime::ComponentInstance *second = host._manager.openDefault(QuickTimeModern::kMediaHandlerComponentType, MKTAG('t', 'e', 's', 't'));
		TS_ASSERT(first != nullptr && second != nullptr);
		TS_ASSERT_EQUALS(component->_created, 2);
		QuickTimeModern::MediaHandler *one = QuickTimeModern::MediaHandlerComponent::handlerOf(first);
		QuickTimeModern::MediaHandler *two = QuickTimeModern::MediaHandlerComponent::handlerOf(second);
		TS_ASSERT(one != nullptr && two != nullptr && one != two);
		TS_ASSERT_EQUALS(one->mediaType(), MKTAG('t', 'e', 's', 't'));

		TS_ASSERT_EQUALS(host._manager.close(first), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(deleted, 1);
		// the raw selectors of the SDK are not decoded: the component answers that it does not know
		// them
		TS_ASSERT_EQUALS(host._manager.call(second, 0x0506, nullptr), QuickTime::kBadComponentSelector);
		TS_ASSERT(!component->canDo(0x0506));
		TS_ASSERT_EQUALS(host._manager.close(second), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(deleted, 2);
	}

	void test_a_component_that_makes_no_handler_cannot_be_opened() {
		FakeHost host;
		struct Refusing : public QuickTimeModern::MediaHandlerComponent {
			QuickTimeModern::MediaHandler *createHandler() override { return nullptr; }
		};
		QuickTime::ComponentInfo info;
		host._manager.registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('n', 'o', 'n', 'e')), info, new Refusing(), QuickTime::kRegisterOwned);
		QuickTime::ComponentInstance *instance = nullptr;
		const QuickTime::ComponentID id = host._manager.findNext(0, QuickTimeModern::describeMediaHandler(MKTAG('n', 'o', 'n', 'e')));
		TS_ASSERT_EQUALS(host._manager.openComponent(id, instance), QuickTime::kCantOpenHandler);
		TS_ASSERT(instance == nullptr);
	}

	void test_the_table_of_the_built_in_handlers_and_the_ones_that_a_release_registers() {
		uint count = 0;
		const QuickTimeModern::MediaHandlerRegistration *rows = QuickTimeModern::builtinMediaHandlers(count);
		TS_ASSERT_EQUALS(count, 15u);
		const QuickTime::OSType order[15] = {MKTAG('v', 'i', 'd', 'e'), MKTAG('s', 'o', 'u', 'n'), MKTAG('t', 'e', 'x', 't'), MKTAG('s', 'p', 'r', 't'),
			MKTAG('t', 'w', 'e', 'n'), MKTAG('t', 'm', 'c', 'd'), MKTAG('m', 'u', 's', 'i'), MKTAG('q', 't', 'v', 'r'), MKTAG('o', 'b', 'j', 'e'),
			MKTAG('p', 'a', 'n', 'o'), MKTAG('S', 'T', 'p', 'n'), MKTAG('M', 'P', 'E', 'G'), MKTAG('m', '1', 'v', ' '), MKTAG('m', '1', 'a', ' '),
			MKTAG('m', 'o', 'o', 'v')};
		for (uint i = 0; i < count && i < 15; i++)
			TS_ASSERT_EQUALS(rows[i].mediaType, order[i]);

		// only the MPEG rows and the row of movies in a track are gated by a capability
		for (uint i = 0; i < count; i++)
			TS_ASSERT_EQUALS(rows[i].capability != 0, i >= 11);

		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			FakeHost host(versions[v]);
			QuickTimeModern::MediaServices services;
			services.version = host._version;
			services.capabilities = &host._capabilities;
			// the rows that have a factory are registered when the release has the capability that
			// the row asks for, the others are slots
			uint built = 0;
			for (uint i = 0; i < count; i++) {
				if (rows[i].create && (!rows[i].capability || host._capabilities.has((QuickTimeModern::Capability)rows[i].capability)))
					built++;
			}
			TS_ASSERT_EQUALS(QuickTimeModern::registerMediaHandlers(host._manager, services), built);
			TS_ASSERT_EQUALS(host._manager.count(QuickTimeModern::describeMediaHandler(MKTAG('v', 'i', 'd', 'e'))), 1u);
			TS_ASSERT_EQUALS(host._manager.count(QuickTimeModern::describeMediaHandler(MKTAG('s', 'o', 'u', 'n'))), 1u);
			const uint mpeg = versions[v] == QuickTime::kVersion5_02 ? 1u : 0u;
			TS_ASSERT_EQUALS(host._manager.count(QuickTimeModern::describeMediaHandler(MKTAG('M', 'P', 'E', 'G'))), mpeg);
			const uint movies = versions[v] == QuickTime::kVersion3_0 ? 0u : 1u;
			TS_ASSERT_EQUALS(host._manager.count(QuickTimeModern::describeMediaHandler(MKTAG('m', 'o', 'o', 'v'))), movies);
		}
	}
};
