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

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/api.h"

// The calls of the SDK that Runtime::api() gives: the object of a release, and the calls of the error state.
class QuickTimeApiTestSuite : public CxxTest::TestSuite {
	QuickTimeVrGlueTest::GlueWorld *_world;

	static const QuickTime::Version *releases() {
		static const QuickTime::Version kReleases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12,
				QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return kReleases;
	}

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void test_the_runtime_of_every_release_gives_the_same_api_object_each_time() {
		for (uint r = 0; r < 6; r++) {
			QuickTime::Options options;
			options.display = QuickTime::DisplayModel::forDepth(32);
			QuickTime::Runtime *runtime = QuickTime::Runtime::create(releases()[r], options);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			QuickTime::Api &api = runtime->api();
			TS_ASSERT_EQUALS(&api, &runtime->api());
			TS_ASSERT_EQUALS(&api.runtime(), runtime);
			delete runtime;
		}
	}

	void test_a_new_runtime_has_no_error_and_a_task_without_movies_does_nothing() {
		for (uint r = 0; r < 6; r++) {
			QuickTime::Options options;
			options.display = QuickTime::DisplayModel::forDepth(32);
			QuickTime::Runtime *runtime = QuickTime::Runtime::create(releases()[r], options);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			QuickTime::Api &api = runtime->api();
			api.moviesTask(nullptr, 10);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.getMoviesStickyError(), QuickTime::kNoErr);
			api.clearMoviesStickyError();
			TS_ASSERT_EQUALS(api.getMoviesStickyError(), QuickTime::kNoErr);
			delete runtime;
		}
	}
};
