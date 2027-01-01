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

#include "video/quicktime/runtime.h"

#include "test/video/quicktime/component_helpers.h"


namespace QuickTimeTestComponent {

using namespace QuickTime;

/**
 * What a host of the library sees: a Runtime whose components() is one of the
 * managers.
 */
class ManagerRuntime : public Runtime {
public:
	explicit ManagerRuntime(Version version) : Runtime(version, Options()), _manager(createManager(version)) {}
	~ManagerRuntime() override { delete _manager; }

	ComponentManager &components() override { return *_manager; }
	Movie *openMovie(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) override { return nullptr; }
	void closeMovie(Movie *movie) override {}
	void task() override {}

private:
	ComponentManager *_manager;
};

} // End of namespace QuickTimeTestComponent

class QuickTimeComponentRuntimeTestSuite : public CxxTest::TestSuite {
public:
	void test_games_register_through_the_runtime() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ManagerRuntime owner(kTestedVersions[r]);
			Runtime &runtime = owner;
			RecordingComponent component;

			ComponentID id = runtime.components().registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("BROD")), ComponentInfo(), &component);
			TS_ASSERT(id != 0);
			TS_ASSERT(runtime.components().exists(ComponentDescription(tag("dcmp"), tag("cvid"), 0)));

			ComponentInstance *instance = runtime.components().open(id);
			TS_ASSERT(instance != nullptr);
			TS_ASSERT_EQUALS(runtime.components().call(instance, 1, nullptr), 101);
			TS_ASSERT_EQUALS(runtime.components().close(instance), kNoErr);
			TS_ASSERT_EQUALS(runtime.components().unregisterComponent(id), kNoErr);
		}
	}

	void test_the_release_of_the_runtime_drives_the_registration_rules() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			// the components outlive the runtime: it closes the instances that are still open when
			// it goes
			RecordingComponent first, second;
			ManagerRuntime owner(kTestedVersions[r]);
			Runtime &runtime = owner;
			ComponentDescription description(tag("dcmp"), tag("cvid"), tag("appl"));

			ComponentID a = runtime.components().registerComponent(description, ComponentInfo(), &first);
			ComponentID b = runtime.components().registerComponent(description, ComponentInfo(), &second);
			ComponentID inFront = runtime.components().findNext(0, description);
			TS_ASSERT_EQUALS(inFront, (runtime.version() >= kVersion2_01 && isLegacy(runtime.version())) ? a : b);
		}
	}

	void test_the_manager_is_the_flavour_of_the_engine() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			// the components outlive the runtime: it closes the instances that are still open when
			// it goes
			RecordingComponent top, base;
			ManagerRuntime owner(kTestedVersions[r]);
			Runtime &runtime = owner;
			ComponentInstance *topInstance = runtime.components().open(runtime.components().registerComponent(
				ComponentDescription(tag("play"), tag("std "), tag("appl")), ComponentInfo(), &top));
			ComponentInstance *baseInstance = runtime.components().open(runtime.components().registerComponent(
				ComponentDescription(tag("play"), tag("base"), tag("appl")), ComponentInfo(), &base));

			// only the modern engine delegates to a base component
			TS_ASSERT_EQUALS(runtime.components().delegate(topInstance, baseInstance, 2, nullptr), isLegacy(kTestedVersions[r]) ? 0 : 102);
		}
	}
};
