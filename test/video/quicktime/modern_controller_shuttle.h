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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_SHUTTLE_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_SHUTTLE_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_controller.h"
#include "test/video/quicktime/modern_controller_events.h"
#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/controller.h"

// The step buttons as a slider of rates: a press with the control key on one of them lets the pointer choose the rate of the
// movie, from the limit backward to the limit forward, until the button is let go. The expected rates are worked out from the
// rectangle of the two buttons: the middle is 0, the ends are the limit, 2.5 times the preferred rate (3 times in 5.02).

namespace QuickTimeModernControllerShuttleTest {

typedef QuickTimeModernControllerTest::ControllerWorld World;
typedef QuickTimeModern::StandardController StandardController;

static const QuickTime::Version kReleases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

static QuickTime::Fixed limitOf(QuickTime::Version version) {
	return version >= QuickTime::kVersion5_02 ? 0x30000 : 0x28000;
}

// A point at the height of the buttons, at a distance from the middle of the slider
static Common::Point pointOf(World &world, int fromMiddle) {
	const QuickTime::Version version = world.movie().runtime().version();
	const Common::Rect area = QuickTimeModern::ControllerShuttle::area(version, world.controller().layout());
	const Common::Rect span = QuickTimeModern::ControllerShuttle::span(version, area);
	return Common::Point(((span.left + span.right + 1) >> 1) + fromMiddle, (area.top + area.bottom) / 2);
}

static Common::String digest(const Graphics::Surface &surface, const Common::Rect &area) {
	Common::String text;
	for (int y = area.top; y < area.bottom; y++) {
		for (int x = area.left; x < area.right; x++) {
			const uint32 pixel = surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : *(const uint16 *)surface.getBasePtr(x, y);
			text += Common::String::format("%08x", pixel);
		}
	}

	return text;
}

} // End of namespace QuickTimeModernControllerShuttleTest

class QuickTimeModernControllerShuttleTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernControllerTest::ControllerWorld World;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_rate_goes_from_the_limit_backward_to_the_limit_forward_through_zero_in_the_middle() {
		for (uint r = 0; r < 3; r++) {
			const QuickTime::Version version = QuickTimeModernControllerShuttleTest::kReleases[r];
			World world(version);
			TS_ASSERT(world.opened());
			const Common::Rect area = QuickTimeModern::ControllerShuttle::area(version, world.controller().layout());
			const Common::Rect span = QuickTimeModern::ControllerShuttle::span(version, area);
			const QuickTime::Fixed limit = QuickTimeModernControllerShuttleTest::limitOf(version);

			TS_ASSERT_EQUALS(QuickTimeModern::ControllerShuttle::rateAt(version, span, (span.left + span.right + 1) / 2), 0);
			TS_ASSERT_EQUALS(QuickTimeModern::ControllerShuttle::rateAt(version, span, span.left), -limit);
			TS_ASSERT_EQUALS(QuickTimeModern::ControllerShuttle::rateAt(version, span, span.right), limit);

			// A position is the inverse of the rate that it gives, to a pixel
			for (int x = span.left + 3; x < span.right - 3; x += 5) {
				const QuickTime::Fixed rate = QuickTimeModern::ControllerShuttle::rateAt(version, span, x);
				const int back = QuickTimeModern::ControllerShuttle::positionOf(version, span, rate);
				TS_ASSERT(back >= x - 2 && back <= x + 2);
			}
		}
	}

	void test_the_pointer_gives_the_rate_while_the_button_is_held_and_the_movie_keeps_the_last_one() {
		for (uint r = 0; r < 3; r++) {
			const QuickTime::Version version = QuickTimeModernControllerShuttleTest::kReleases[r];
			World world(version);
			world.ticks(60);
			world.goTo(600);
			const Common::Rect area = QuickTimeModern::ControllerShuttle::area(version, world.controller().layout());
			const Common::Rect span = QuickTimeModern::ControllerShuttle::span(version, area);

			// At the right end the movie plays forward at the rate that the position gives
			Common::Point right = QuickTimeModernControllerShuttleTest::pointOf(world, span.width() / 2 - 1);
			world.mouse(Common::EVENT_LBUTTONDOWN, right.x, right.y, Common::KBD_META);
			const QuickTime::Fixed forward = QuickTime::fixMul(QuickTimeModern::ControllerShuttle::rateAt(version, span, right.x), 0x10000);
			TS_ASSERT(forward > 0);
			TS_ASSERT_EQUALS(world.movie().rate(), forward);
			TS_ASSERT_EQUALS(world.get<QuickTime::Fixed>(QuickTimeModern::kActionGetPlayRate), forward);

			// To the left of the middle it plays backward
			Common::Point left = QuickTimeModernControllerShuttleTest::pointOf(world, -span.width() / 2);
			world.mouse(Common::EVENT_MOUSEMOVE, left.x, left.y, Common::KBD_META);
			const QuickTime::Fixed backward = QuickTime::fixMul(QuickTimeModern::ControllerShuttle::rateAt(version, span, left.x), 0x10000);
			TS_ASSERT(backward < 0);
			TS_ASSERT_EQUALS(world.movie().rate(), backward);

			// The same way at another speed goes on at the new one
			Common::Point nearLeft = QuickTimeModernControllerShuttleTest::pointOf(world, -4);
			world.mouse(Common::EVENT_MOUSEMOVE, nearLeft.x, nearLeft.y, Common::KBD_META);
			const QuickTime::Fixed slower = QuickTime::fixMul(QuickTimeModern::ControllerShuttle::rateAt(version, span, nearLeft.x), 0x10000);
			TS_ASSERT_LESS_THAN(slower, 0);
			TS_ASSERT_LESS_THAN(backward, slower);
			TS_ASSERT_EQUALS(world.movie().rate(), slower);

			// Far from the buttons it is the rate that the movie had, which is none
			world.mouse(Common::EVENT_MOUSEMOVE, nearLeft.x, nearLeft.y - 40, Common::KBD_META);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);

			// Let go over the buttons the movie plays on at the last rate
			world.mouse(Common::EVENT_MOUSEMOVE, right.x, right.y, Common::KBD_META);
			world.mouse(Common::EVENT_LBUTTONUP, right.x, right.y, Common::KBD_META);
			TS_ASSERT_EQUALS(world.movie().rate(), forward);
			TS_ASSERT_EQUALS(world.controller().pressedElement(), (int)QuickTimeModern::kElementNone);
		}
	}

	void test_a_press_without_the_control_key_steps_as_before() {
		for (uint r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerShuttleTest::kReleases[r]);
			world.ticks(60);
			const Common::Rect button = world.controller().layout().element(QuickTimeModern::kElementStepForward);
			world.mouse(Common::EVENT_LBUTTONDOWN, button.left + 8, button.top + 8);
			world.mouse(Common::EVENT_LBUTTONUP, button.left + 8, button.top + 8);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			TS_ASSERT(world.movie().getCurrentTime() > 0);
		}
	}

	void test_the_step_buttons_are_drawn_as_the_slider_with_its_marker_while_the_button_is_held() {
		QuickTime::ResourcePack *pack = QuickTimeModernControllerEventsTest::openPack();
		if (!pack)
			return;

		for (uint r = 0; r < 3; r++) {
			const QuickTime::Version version = QuickTimeModernControllerShuttleTest::kReleases[r];
			World world(version, 160, 120, 1200, false, 32, pack);
			world.ticks(60);
			world.goTo(600);
			const Common::Rect area = QuickTimeModern::ControllerShuttle::area(version, world.controller().layout());

			const Common::String resting = QuickTimeModernControllerShuttleTest::digest(*world.movie().render(), area);
			Common::Point right = QuickTimeModernControllerShuttleTest::pointOf(world, area.width() / 2 - 3);
			world.mouse(Common::EVENT_LBUTTONDOWN, right.x, right.y, Common::KBD_META);
			TS_ASSERT(world.movie().needsRender());
			const Common::String atRight = QuickTimeModernControllerShuttleTest::digest(*world.movie().render(), area);
			TS_ASSERT(atRight != resting);

			// The marker moves with the pointer
			Common::Point left = QuickTimeModernControllerShuttleTest::pointOf(world, -area.width() / 2 + 3);
			world.mouse(Common::EVENT_MOUSEMOVE, left.x, left.y, Common::KBD_META);
			const Common::String atLeft = QuickTimeModernControllerShuttleTest::digest(*world.movie().render(), area);
			TS_ASSERT(atLeft != atRight);

			// Let go, the buttons are the buttons again
			world.mouse(Common::EVENT_LBUTTONUP, left.x, left.y, Common::KBD_META);
			world.act(QuickTimeModern::kActionPlay, 0);
			TS_ASSERT_EQUALS(QuickTimeModernControllerShuttleTest::digest(*world.movie().render(), area), resting);
		}

		delete pack;
	}
};

#endif
