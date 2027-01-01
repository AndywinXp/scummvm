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

#ifndef TEST_VIDEO_QUICKTIME_API_MC_H
#define TEST_VIDEO_QUICKTIME_API_MC_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/legacy_controller.h"
#include "test/video/quicktime/modern_controller.h"
#include "video/quicktime/api.h"
#include "video/quicktime/legacy/controller_actions.h"
#include "video/quicktime/modern/controller_actions.h"

// The calls of the standard movie controller that Runtime::api() gives, in the three modern releases and the three legacy ones.

namespace QuickTimeApiMcTest {

typedef QuickTimeModernControllerTest::ControllerWorld ModernWorld;
typedef QuickTimeLegacyControllerTest::World LegacyWorld;

static const QuickTime::Version kModern[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
static const QuickTime::Version kLegacy[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};

// The controller of a release as a game opens it from the Component Manager
static QuickTime::ComponentInstance *openController(QuickTime::Runtime &runtime) {
	QuickTime::OSType subType = MKTAG(0, 's', 't', 'd');
	if (runtime.version() == QuickTime::kVersion1_1)
		subType = 0;
	else if (QuickTime::isLegacy(runtime.version()))
		subType = MKTAG('s', 't', 'd', ' ');

	return runtime.components().openDefault(MKTAG('p', 'l', 'a', 'y'), subType);
}

} // End of namespace QuickTimeApiMcTest

class QuickTimeApiMcTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeApiMcTest::ModernWorld ModernWorld;
	typedef QuickTimeApiMcTest::LegacyWorld LegacyWorld;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The movie of the controller

	void test_a_controller_takes_gives_and_drops_its_movie_in_every_release() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *movie = legacy ? static_cast<QuickTime::Movie *>(&old->movie()) : static_cast<QuickTime::Movie *>(&modern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				TS_ASSERT(api.mcGetMovie(mc) == nullptr);
				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
				TS_ASSERT(api.mcGetMovie(mc) == movie);

				// The index does not choose: a controller has one movie
				TS_ASSERT(api.mcGetIndMovie(mc, 0) == movie);
				TS_ASSERT(api.mcGetIndMovie(mc, 3) == movie);

				TS_ASSERT_EQUALS(api.mcRemoveMovie(mc), QuickTime::kNoErr);
				TS_ASSERT(api.mcGetMovie(mc) == nullptr);

				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.mcRemoveAllMovies(mc), QuickTime::kNoErr);
				TS_ASSERT(api.mcGetMovie(mc) == nullptr);

				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.mcRemoveAMovie(mc, movie), QuickTime::kNoErr);
				TS_ASSERT(api.mcGetMovie(mc) == nullptr);

				runtime.components().close(mc);
			}

			delete modern;
			delete old;
		}
	}

	void test_a_movie_that_the_runtime_does_not_hold_is_refused_and_an_instance_that_is_not_open_is_a_bad_instance() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			ModernWorld *otherModern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			LegacyWorld *otherOld = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *stranger = legacy ? static_cast<QuickTime::Movie *>(&otherOld->movie()) : static_cast<QuickTime::Movie *>(&otherModern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				TS_ASSERT_EQUALS(api.mcSetMovie(mc, stranger), QuickTime::kBadComponentInstance);
				TS_ASSERT(api.mcGetMovie(mc) == nullptr);
				runtime.components().close(mc);
			}

			TS_ASSERT_EQUALS(api.mcIdle(nullptr), QuickTime::kBadComponentInstance);
			TS_ASSERT_EQUALS(api.mcGetVisible(nullptr), QuickTime::kBadComponentInstance);

			delete modern;
			delete otherModern;
			delete old;
			delete otherOld;
		}
	}

	// The actions

	void test_an_action_reaches_the_controller_of_the_movie_and_its_answer_comes_back() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *movie = legacy ? static_cast<QuickTime::Movie *>(&old->movie()) : static_cast<QuickTime::Movie *>(&modern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				// Without a movie there is nothing to act on
				int16 volume = 0;
				TS_ASSERT_EQUALS(api.mcDoAction(mc, QuickTime::Api::kMcActionGetVolume, &volume), QuickTime::kBadComponentInstance);

				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.mcDoAction(mc, QuickTime::Api::kMcActionGetVolume, &volume), 0);

				// The first release reads the volume from a sound track, which this movie has not
				const bool noSound = runtime.version() == QuickTime::kVersion1_1;
				TS_ASSERT_EQUALS(volume, noSound ? 0 : 256);

				api.mcDoAction(mc, QuickTime::Api::kMcActionSetVolume, (void *)(intptr)100);
				TS_ASSERT_EQUALS(movie->volume(), 100);
				TS_ASSERT_EQUALS(api.mcDoAction(mc, QuickTime::Api::kMcActionGetVolume, &volume), 0);
				TS_ASSERT_EQUALS(volume, noSound ? 0 : 100);

				api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
				TS_ASSERT_EQUALS(movie->rate(), 0x10000);
				api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0);
				TS_ASSERT_EQUALS(movie->rate(), 0);

				runtime.components().close(mc);
			}

			delete modern;
			delete old;
		}
	}

	void test_the_numbers_of_the_actions_are_those_of_the_controllers() {
		typedef QuickTime::Api Api;
		TS_ASSERT_EQUALS((int)Api::kMcActionIdle, (int)QuickTimeModern::kActionIdle);
		TS_ASSERT_EQUALS((int)Api::kMcActionDraw, (int)QuickTimeModern::kActionDraw);
		TS_ASSERT_EQUALS((int)Api::kMcActionActivate, (int)QuickTimeModern::kActionActivate);
		TS_ASSERT_EQUALS((int)Api::kMcActionDeactivate, (int)QuickTimeModern::kActionDeactivate);
		TS_ASSERT_EQUALS((int)Api::kMcActionMouseDown, (int)QuickTimeModern::kActionMouseDown);
		TS_ASSERT_EQUALS((int)Api::kMcActionKey, (int)QuickTimeModern::kActionKey);
		TS_ASSERT_EQUALS((int)Api::kMcActionPlay, (int)QuickTimeModern::kActionPlay);
		TS_ASSERT_EQUALS((int)Api::kMcActionGoToTime, (int)QuickTimeModern::kActionGoToTime);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetVolume, (int)QuickTimeModern::kActionSetVolume);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetVolume, (int)QuickTimeModern::kActionGetVolume);
		TS_ASSERT_EQUALS((int)Api::kMcActionStep, (int)QuickTimeModern::kActionStep);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetLooping, (int)QuickTimeModern::kActionSetLooping);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetLooping, (int)QuickTimeModern::kActionGetLooping);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetLoopIsPalindrome, (int)QuickTimeModern::kActionSetLoopIsPalindrome);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetLoopIsPalindrome, (int)QuickTimeModern::kActionGetLoopIsPalindrome);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetGrowBoxBounds, (int)QuickTimeModern::kActionSetGrowBoxBounds);
		TS_ASSERT_EQUALS((int)Api::kMcActionControllerSizeChanged, (int)QuickTimeModern::kActionControllerSizeChanged);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetSelectionBegin, (int)QuickTimeModern::kActionSetSelectionBegin);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetSelectionDuration, (int)QuickTimeModern::kActionSetSelectionDuration);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetKeysEnabled, (int)QuickTimeModern::kActionSetKeysEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetKeysEnabled, (int)QuickTimeModern::kActionGetKeysEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetPlaySelection, (int)QuickTimeModern::kActionSetPlaySelection);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetPlaySelection, (int)QuickTimeModern::kActionGetPlaySelection);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetUseBadge, (int)QuickTimeModern::kActionSetUseBadge);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetUseBadge, (int)QuickTimeModern::kActionGetUseBadge);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetFlags, (int)QuickTimeModern::kActionSetFlags);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetFlags, (int)QuickTimeModern::kActionGetFlags);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetPlayEveryFrame, (int)QuickTimeModern::kActionSetPlayEveryFrame);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetPlayEveryFrame, (int)QuickTimeModern::kActionGetPlayEveryFrame);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetPlayRate, (int)QuickTimeModern::kActionGetPlayRate);
		TS_ASSERT_EQUALS((int)Api::kMcActionShowBalloon, (int)QuickTimeModern::kActionShowBalloon);
		TS_ASSERT_EQUALS((int)Api::kMcActionBadgeClick, (int)QuickTimeModern::kActionBadgeClick);
		TS_ASSERT_EQUALS((int)Api::kMcActionMovieClick, (int)QuickTimeModern::kActionMovieClick);
		TS_ASSERT_EQUALS((int)Api::kMcActionSuspend, (int)QuickTimeModern::kActionSuspend);
		TS_ASSERT_EQUALS((int)Api::kMcActionResume, (int)QuickTimeModern::kActionResume);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetControllerKeysEnabled, (int)QuickTimeModern::kActionSetControllerKeysEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetTimeSliderRect, (int)QuickTimeModern::kActionGetTimeSliderRect);
		TS_ASSERT_EQUALS((int)Api::kMcActionMovieEdited, (int)QuickTimeModern::kActionMovieEdited);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetDragEnabled, (int)QuickTimeModern::kActionGetDragEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetDragEnabled, (int)QuickTimeModern::kActionSetDragEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetSelectionBegin, (int)QuickTimeModern::kActionGetSelectionBegin);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetSelectionDuration, (int)QuickTimeModern::kActionGetSelectionDuration);
		TS_ASSERT_EQUALS((int)Api::kMcActionPrerollAndPlay, (int)QuickTimeModern::kActionPrerollAndPlay);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetCursorSettingEnabled, (int)QuickTimeModern::kActionGetCursorSettingEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetCursorSettingEnabled, (int)QuickTimeModern::kActionSetCursorSettingEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetColorTable, (int)QuickTimeModern::kActionSetColorTable);
		TS_ASSERT_EQUALS((int)Api::kMcActionLinkToURL, (int)QuickTimeModern::kActionLinkToURL);
		TS_ASSERT_EQUALS((int)Api::kMcActionCustomButtonClick, (int)QuickTimeModern::kActionCustomButtonClick);
		TS_ASSERT_EQUALS((int)Api::kMcActionForceTimeTableUpdate, (int)QuickTimeModern::kActionForceTimeTableUpdate);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetControllerTimeLimits, (int)QuickTimeModern::kActionSetControllerTimeLimits);
		TS_ASSERT_EQUALS((int)Api::kMcActionExecuteAllActionsForQTEvent, (int)QuickTimeModern::kActionExecuteAllActionsForQTEvent);
		TS_ASSERT_EQUALS((int)Api::kMcActionExecuteOneActionForQTEvent, (int)QuickTimeModern::kActionExecuteOneActionForQTEvent);
		TS_ASSERT_EQUALS((int)Api::kMcActionAdjustCursor, (int)QuickTimeModern::kActionAdjustCursor);
		TS_ASSERT_EQUALS((int)Api::kMcActionUseTrackForTimeTable, (int)QuickTimeModern::kActionUseTrackForTimeTable);
		TS_ASSERT_EQUALS((int)Api::kMcActionClickAndHoldPoint, (int)QuickTimeModern::kActionClickAndHoldPoint);
		TS_ASSERT_EQUALS((int)Api::kMcActionShowMessageString, (int)QuickTimeModern::kActionShowMessageString);
		TS_ASSERT_EQUALS((int)Api::kMcActionShowStatusString, (int)QuickTimeModern::kActionShowStatusString);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetChapterTime, (int)QuickTimeModern::kActionGetChapterTime);
		TS_ASSERT_EQUALS((int)Api::kMcActionPerformActionList, (int)QuickTimeModern::kActionPerformActionList);
		TS_ASSERT_EQUALS((int)Api::kMcActionEvaluateExpression, (int)QuickTimeModern::kActionEvaluateExpression);
		TS_ASSERT_EQUALS((int)Api::kMcActionFetchParameterAs, (int)QuickTimeModern::kActionFetchParameterAs);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetNextURL, (int)QuickTimeModern::kActionGetNextURL);
		TS_ASSERT_EQUALS((int)Api::kMcActionRestartAtTime, (int)QuickTimeModern::kActionRestartAtTime);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetIndChapter, (int)QuickTimeModern::kActionGetIndChapter);
		TS_ASSERT_EQUALS((int)Api::kMcActionLinkToURLExtended, (int)QuickTimeModern::kActionLinkToURLExtended);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetVolumeStep, (int)QuickTimeModern::kActionSetVolumeStep);
		TS_ASSERT_EQUALS((int)Api::kMcActionEvaluateExpressionWithType, (int)QuickTimeModern::kActionEvaluateExpressionWithType);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetMovieActive, (int)QuickTimeModern::kActionGetMovieActive);

		// The actions of the legacy controller that the older releases of the SDK name
		TS_ASSERT_EQUALS((int)Api::kMcActionPlay, (int)QuickTimeLegacy::kActionPlay);
		TS_ASSERT_EQUALS((int)Api::kMcActionGoToTime, (int)QuickTimeLegacy::kActionGoToTime);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetVolume, (int)QuickTimeLegacy::kActionSetVolume);
		TS_ASSERT_EQUALS((int)Api::kMcActionStep, (int)QuickTimeLegacy::kActionStep);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetKeysEnabled, (int)QuickTimeLegacy::kActionSetKeysEnabled);
		TS_ASSERT_EQUALS((int)Api::kMcActionSetPlaySelection, (int)QuickTimeLegacy::kActionSetPlaySelection);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetTimeSliderRect, (int)QuickTimeLegacy::kActionGetTimeSliderRect);
		TS_ASSERT_EQUALS((int)Api::kMcActionMouseDown, (int)QuickTimeLegacy::kActionMouseDown);
		TS_ASSERT_EQUALS((int)Api::kMcActionGetPlayRate, (int)QuickTimeLegacy::kActionGetPlayRate);
	}

	// The bar

	void test_the_bar_is_shown_and_hidden_through_the_controller() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *movie = legacy ? static_cast<QuickTime::Movie *>(&old->movie()) : static_cast<QuickTime::Movie *>(&modern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.mcGetVisible(mc), 1);
				TS_ASSERT(movie->controllerVisible());

				TS_ASSERT_EQUALS(api.mcSetVisible(mc, false), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.mcGetVisible(mc), 0);
				TS_ASSERT(!movie->controllerVisible());

				TS_ASSERT_EQUALS(api.mcSetVisible(mc, true), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.mcGetVisible(mc), 1);
				TS_ASSERT(movie->controllerVisible());

				runtime.components().close(mc);
			}

			delete modern;
			delete old;
		}
	}

	void test_the_point_in_the_controller_is_a_point_of_the_bar_from_the_third_release() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *movie = legacy ? static_cast<QuickTime::Movie *>(&old->movie()) : static_cast<QuickTime::Movie *>(&modern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				bool inside = true;
				if (legacy) {
					TS_ASSERT_EQUALS(api.mcPtInController(mc, Common::Point(10, 125), &inside), QuickTime::kBadComponentSelector);
				} else {
					// Without a movie the point is not in the controller
					TS_ASSERT_EQUALS(api.mcPtInController(mc, Common::Point(10, 125), &inside), QuickTime::kBadComponentInstance);
					TS_ASSERT(!inside);

					TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
					TS_ASSERT_EQUALS(api.mcPtInController(mc, Common::Point(10, 125), &inside), QuickTime::kNoErr);
					TS_ASSERT(inside);
					TS_ASSERT_EQUALS(api.mcPtInController(mc, Common::Point(10, 50), &inside), QuickTime::kNoErr);
					TS_ASSERT(!inside);

					api.mcSetVisible(mc, false);
					TS_ASSERT_EQUALS(api.mcPtInController(mc, Common::Point(10, 125), &inside), QuickTime::kNoErr);
					TS_ASSERT(!inside);
				}

				runtime.components().close(mc);
			}

			delete modern;
			delete old;
		}
	}

	// Time, activity and state

	void test_the_current_time_comes_with_the_time_scale_and_the_info_tells_what_the_movie_does() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *movie = legacy ? static_cast<QuickTime::Movie *>(&old->movie()) : static_cast<QuickTime::Movie *>(&modern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);

				QuickTime::TimeScale scale = 0;
				movie->setCurrentTime(400);
				TS_ASSERT_EQUALS(api.mcGetCurrentTime(mc, &scale), 400);
				TS_ASSERT_EQUALS(scale, 600);
				TS_ASSERT_EQUALS(api.mcGetCurrentTime(mc, nullptr), 400);

				int32 info = -1;
				TS_ASSERT_EQUALS(api.mcGetControllerInfo(mc, &info), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(info & 0x40, 0);

				api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
				TS_ASSERT_EQUALS(api.mcGetControllerInfo(mc, &info), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(info & 0x40, 0x40);

				api.mcDoAction(mc, QuickTime::Api::kMcActionSetLooping, (void *)(intptr)1);
				TS_ASSERT_EQUALS(api.mcGetControllerInfo(mc, &info), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(info & 0x80, 0x80);

				runtime.components().close(mc);
			}

			delete modern;
			delete old;
		}
	}

	void test_the_controller_idles_and_a_movie_that_changed_is_told_to_it_unless_it_is_another_one() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			ModernWorld *otherModern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			LegacyWorld *otherOld = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *movie = legacy ? static_cast<QuickTime::Movie *>(&old->movie()) : static_cast<QuickTime::Movie *>(&modern->movie());
			QuickTime::Movie *stranger = legacy ? static_cast<QuickTime::Movie *>(&otherOld->movie()) : static_cast<QuickTime::Movie *>(&otherModern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				if (!legacy) {
					// A controller without a movie has nothing that changed; an instance that is not open is a bad instance
					TS_ASSERT_EQUALS(api.mcMovieChanged(mc, nullptr), QuickTime::kNoErr);
					TS_ASSERT_EQUALS(api.mcMovieChanged(nullptr, movie), QuickTime::kBadComponentInstance);
				}

				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.mcIdle(mc), QuickTime::kNoErr);

				const QuickTime::ComponentResult expected = runtime.version() == QuickTime::kVersion1_1 ? QuickTime::kBadComponentSelector : QuickTime::kNoErr;
				TS_ASSERT_EQUALS(api.mcMovieChanged(mc, movie), expected);
				TS_ASSERT_EQUALS(api.mcMovieChanged(mc, nullptr), expected);
				if (!legacy)
					TS_ASSERT_EQUALS(api.mcMovieChanged(mc, stranger), QuickTime::kNoErr);

				runtime.components().close(mc);
			}

			delete modern;
			delete otherModern;
			delete old;
			delete otherOld;
		}
	}

	// The keys and the mouse

	void test_a_key_of_the_host_starts_the_movie_when_keys_are_enabled_and_the_controller_is_active() {
		for (int r = 0; r < 3; r++) {
			ModernWorld world(QuickTimeApiMcTest::kModern[r]);
			QuickTime::Api &api = world.runtime().api();
			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(world.runtime());
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcSetMovie(mc, &world.movie()), QuickTime::kNoErr);

			api.mcDoAction(mc, QuickTime::Api::kMcActionSetKeysEnabled, (void *)(intptr)0);
			TS_ASSERT_EQUALS(api.mcKey(mc, ' ', 0), 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);

			api.mcDoAction(mc, QuickTime::Api::kMcActionSetKeysEnabled, (void *)(intptr)1);
			api.mcActivate(mc, false);
			TS_ASSERT_EQUALS(api.mcKey(mc, ' ', 0), 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);

			api.mcActivate(mc, true);
			TS_ASSERT_EQUALS(api.mcKey(mc, ' ', 0), 1);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
			TS_ASSERT_EQUALS(api.mcKey(mc, ' ', 0), 1);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			world.runtime().components().close(mc);
		}
	}

	void test_a_key_message_of_the_host_goes_to_the_controller_of_the_older_releases() {
		for (int r = 0; r < 3; r++) {
			LegacyWorld world(QuickTimeApiMcTest::kLegacy[r]);
			QuickTime::Api &api = world.runtime().api();
			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(world.runtime());
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcSetMovie(mc, &world.movie()), QuickTime::kNoErr);
			api.mcDoAction(mc, QuickTime::Api::kMcActionSetKeysEnabled, (void *)(intptr)1);

			// A key of the player: the space key starts the movie
			api.mcKey(mc, QuickTimeLegacy::kVkSpace, 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
			api.mcKey(mc, QuickTimeLegacy::kVkSpace, 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);

			// The right arrow as a message: the first release wants the controller to be active
			world.goTo(300);
			api.mcActivate(mc, false);
			api.mcIsPlayerMessage(mc, 0x100, QuickTimeLegacy::kVkRight, 0);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), r == 0 ? 300 : 320);

			world.runtime().components().close(mc);
		}
	}

	void test_a_message_of_the_older_releases_and_an_event_of_the_newer_ones_are_not_taken_by_the_other_controllers() {
		for (int r = 0; r < 6; r++) {
			const bool legacy = r >= 3;
			ModernWorld *modern = legacy ? nullptr : new ModernWorld(QuickTimeApiMcTest::kModern[r]);
			LegacyWorld *old = legacy ? new LegacyWorld(QuickTimeApiMcTest::kLegacy[r - 3]) : nullptr;
			QuickTime::Runtime &runtime = legacy ? static_cast<QuickTime::Runtime &>(old->runtime()) : static_cast<QuickTime::Runtime &>(modern->runtime());
			QuickTime::Movie *movie = legacy ? static_cast<QuickTime::Movie *>(&old->movie()) : static_cast<QuickTime::Movie *>(&modern->movie());
			QuickTime::Api &api = runtime.api();

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(runtime);
			TS_ASSERT(mc != nullptr);
			if (mc) {
				TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);

				Common::Event event;
				event.type = Common::EVENT_KEYDOWN;
				event.kbd.keycode = Common::KEYCODE_SPACE;
				event.kbd.ascii = ' ';
				if (legacy) {
					TS_ASSERT_EQUALS(api.mcIsPlayerEvent(mc, event), QuickTime::kBadComponentSelector);
				} else {
					TS_ASSERT_EQUALS(api.mcIsPlayerMessage(mc, 0x100, 0x20, 0), QuickTime::kBadComponentSelector);
				}

				runtime.components().close(mc);
			}

			delete modern;
			delete old;
		}
	}

	void test_an_event_of_the_host_is_taken_by_the_controller_when_it_uses_it() {
		for (int r = 0; r < 3; r++) {
			ModernWorld world(QuickTimeApiMcTest::kModern[r]);
			QuickTime::Api &api = world.runtime().api();
			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(world.runtime());
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcSetMovie(mc, &world.movie()), QuickTime::kNoErr);

			Common::Event key;
			key.type = Common::EVENT_KEYDOWN;
			key.kbd.keycode = Common::KEYCODE_SPACE;
			key.kbd.ascii = ' ';
			api.mcDoAction(mc, QuickTime::Api::kMcActionSetKeysEnabled, (void *)(intptr)0);
			TS_ASSERT_EQUALS(api.mcIsPlayerEvent(mc, key), 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);

			api.mcDoAction(mc, QuickTime::Api::kMcActionSetKeysEnabled, (void *)(intptr)1);
			TS_ASSERT_EQUALS(api.mcIsPlayerEvent(mc, key), 1);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);

			// A press on the play button stops the movie that the key started
			Common::Event press;
			press.type = Common::EVENT_LBUTTONDOWN;
			press.mouse = Common::Point(8, 128);
			TS_ASSERT_EQUALS(api.mcIsPlayerEvent(mc, press), 1);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			world.runtime().components().close(mc);
		}
	}

	void test_a_press_of_the_host_on_the_picture_stops_a_movie_that_plays() {
		for (int r = 0; r < 3; r++) {
			ModernWorld world(QuickTimeApiMcTest::kModern[r]);
			QuickTime::Api &api = world.runtime().api();
			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(world.runtime());
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcSetMovie(mc, &world.movie()), QuickTime::kNoErr);
			world.ticks(60);
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);

			api.mcClick(mc, Common::Point(50, 50), 1000, 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			world.runtime().components().close(mc);
		}
	}

	void test_two_presses_of_the_host_on_the_picture_of_a_standing_movie_play_it_in_the_second_release_and_later() {
		for (int r = 0; r < 3; r++) {
			LegacyWorld world(QuickTimeApiMcTest::kLegacy[r]);
			QuickTime::Api &api = world.runtime().api();
			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(world.runtime());
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcSetMovie(mc, &world.movie()), QuickTime::kNoErr);

			// The first release has no such call
			if (r == 0) {
				TS_ASSERT_EQUALS(api.mcClick(mc, Common::Point(40, 30), 2000, 0), QuickTime::kBadComponentSelector);
				world.runtime().components().close(mc);
				continue;
			}

			api.mcClick(mc, Common::Point(40, 30), 2000, 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			api.mcClick(mc, Common::Point(41, 30), 2100, 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
			world.runtime().components().close(mc);
		}
	}
};

#endif
