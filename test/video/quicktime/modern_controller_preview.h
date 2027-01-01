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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_PREVIEW_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_PREVIEW_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_wired_world.h"
#include "video/quicktime/modern/controller.h"

// The controller follows what the host does to the movie: the mode of the loop that the host sets is the one that the controller
// answers and that it plays the other way at the turn of a palindrome, and a movie that previews plays and shows on its slider the
// interval of its header. The expected values are the times of the movie: 1200 units, a preview of 600 from 300.

namespace QuickTimeModernControllerPreviewTest {

typedef QuickTimeModernWiredWorld::World World;
typedef QuickTimeModernWiredWorld::Bytes Bytes;

static const QuickTime::Version kReleases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

// The header of a movie of 1200 units with a preview
static Bytes header(uint32 previewTime, uint32 previewDuration) {
	using namespace QuickTimeTestAtoms;
	Writer w;
	w.u32(0).u32(0xD0000000).u32(0xD0000001).u32(600).u32(1200).u32(0x10000).u16(0x100).zeros(10);
	const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
	for (int i = 0; i < 9; i++)
		w.u32(matrix[i]);

	w.u32(previewTime).u32(previewDuration).u32(0).u32(0).u32(0).u32(0).u32(100);
	return atom("mvhd", w.data());
}

static QuickTimeModern::ModernMovie *open(World &world, uint32 previewTime, uint32 previewDuration) {
	using namespace QuickTimeTestAtoms;
	QuickTimeModernMovieTest::Tracks tracks;
	tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 160, 120));
	Bytes body = header(previewTime, previewDuration);
	for (uint i = 0; i < tracks.size(); i++)
		body = join(body, trak(tracks[i]));

	QuickTimeModern::ModernMovie *movie = world.openFile(join(atom("mdat", Writer().zeros(64).data()), atom("moov", body)));
	if (movie) {
		movie->setActive(true);
		movie->taskMovie(0);
		world.clock.advance(2000);
	}

	return movie;
}

} // End of namespace QuickTimeModernControllerPreviewTest

class QuickTimeModernControllerPreviewTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernControllerPreviewTest::World World;
	typedef QuickTimeModern::StandardController StandardController;

	static byte getByte(StandardController &controller, int16 action) {
		byte value = 0xFF;
		controller.doAction(action, &value);
		return value;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_mode_of_the_loop_that_the_host_sets_is_the_one_that_the_controller_answers() {
		for (uint r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerPreviewTest::kReleases[r]);
			QuickTimeModern::ModernMovie *movie = QuickTimeModernControllerPreviewTest::open(world, 0, 0);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			StandardController &controller = *movie->wiredController();
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLooping), 0);
			TS_ASSERT(!(controller.info() & QuickTimeModern::kInfoIsLooping));

			movie->setLoop(QuickTime::kLoopNormal);
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLooping), 1);
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLoopIsPalindrome), 0);
			TS_ASSERT(controller.info() & QuickTimeModern::kInfoIsLooping);
			TS_ASSERT(!(controller.info() & QuickTimeModern::kInfoIsInPalindrome));

			movie->setLoop(QuickTime::kLoopPalindrome);
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLooping), 1);
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLoopIsPalindrome), 1);
			TS_ASSERT(controller.info() & QuickTimeModern::kInfoIsInPalindrome);

			// No loop leaves the flag of the palindrome where it is, as the action that sets the loop does
			movie->setLoop(QuickTime::kLoopNone);
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLooping), 0);
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLoopIsPalindrome), 1);

			movie->setLoop(QuickTime::kLoopNormal);
			TS_ASSERT_EQUALS(getByte(controller, QuickTimeModern::kActionGetLoopIsPalindrome), 0);
		}
	}

	void test_a_palindrome_that_turns_around_plays_the_other_way_for_the_controller_too() {
		for (uint r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerPreviewTest::kReleases[r]);
			QuickTimeModern::ModernMovie *movie = QuickTimeModernControllerPreviewTest::open(world, 0, 0);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			StandardController &controller = *movie->wiredController();
			movie->setLoop(QuickTime::kLoopPalindrome);
			controller.doAction(QuickTimeModern::kActionPlay, (intptr)0x10000);
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);

			// The movie runs to its end and turns around
			for (uint i = 0; i < 40 && movie->rate() > 0; i++) {
				world.clock.advance(100);
				movie->taskMovie(0);
			}

			TS_ASSERT_EQUALS(movie->rate(), -0x10000);
			QuickTime::Fixed rate = 0;
			controller.doAction(QuickTimeModern::kActionGetPlayRate, &rate);
			TS_ASSERT_EQUALS(rate, -0x10000);
		}
	}

	void test_a_movie_that_previews_plays_and_shows_the_interval_of_its_header() {
		for (uint r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerPreviewTest::kReleases[r]);
			QuickTimeModern::ModernMovie *movie = QuickTimeModernControllerPreviewTest::open(world, 300, 600);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			StandardController &controller = *movie->wiredController();
			QuickTime::TimeValue start = -1, duration = -1;
			controller.sliderRange(start, duration);
			TS_ASSERT_EQUALS(start, 0);
			TS_ASSERT_EQUALS(duration, 1200);

			// The interval is the movie only while the movie previews
			movie->setPreviewMode(true);
			controller.sliderRange(start, duration);
			TS_ASSERT_EQUALS(start, 300);
			TS_ASSERT_EQUALS(duration, 600);

			// A movie that is at the end of the interval and plays starts again at its start
			QuickTimeModern::ControllerTime end(900, movie->timeScale());
			controller.doAction(QuickTimeModern::kActionGoToTime, &end);
			controller.doAction(QuickTimeModern::kActionPlay, (intptr)0x10000);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);

			// The movie that stands has the interval as its segment
			controller.doAction(QuickTimeModern::kActionPlay, (intptr)0);
			QuickTime::TimeValue segmentStart, segmentEnd;
			movie->activeSegment(segmentStart, segmentEnd);
			TS_ASSERT_EQUALS(segmentStart, 300);

			movie->setPreviewMode(false);
			controller.sliderRange(start, duration);
			TS_ASSERT_EQUALS(start, 0);
			TS_ASSERT_EQUALS(duration, 1200);
		}
	}
};

#endif
