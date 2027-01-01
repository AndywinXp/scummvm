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

#ifndef TESTBED_QUICKTIME_H
#define TESTBED_QUICKTIME_H

#include "testbed/testsuite.h"

namespace Testbed {

/**
 * Tests of the QuickTime library (video/quicktime): the movie player, with buttons that change the
 * release, the display, the movie and the API (Runtime or Decoder) and that drive the playback
 * while it runs, the sizes of the picture, the playback clock and the components. The movie, the
 * release and the display model are remembered from one test to the next. A test that needs
 * something that the library does not do is skipped.
 */
namespace QuickTimetests {

TestExitStatus testMovieController();
TestExitStatus testScaling();
TestExitStatus testPlaybackClock();
TestExitStatus testComponents();

} // End of namespace QuickTimetests

class QuickTimeTestSuite : public Testsuite {
public:
	QuickTimeTestSuite();
	~QuickTimeTestSuite() override {}
	const char *getName() const override {
		return "QuickTime";
	}

	const char *getDescription() const override {
		return "QuickTime runtime";
	}
};

} // End of namespace Testbed

#endif
