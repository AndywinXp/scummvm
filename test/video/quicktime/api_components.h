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

#include "test/video/quicktime/component_helpers.h"
#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/api.h"

namespace QuickTimeApiComponentsTest {

using namespace QuickTime;
using namespace QuickTimeTestComponent;

// The runtime of a release and its layer.
struct Release {
	Runtime *runtime;

	explicit Release(Version version) {
		Options options;
		options.display = DisplayModel::forDepth(32);
		runtime = Runtime::create(version, options);
	}

	~Release() { delete runtime; }

	Api &api() { return runtime->api(); }
};

const OSType kType = MKTAG('z', 'z', 'a', 'p');

ComponentDescription description(const char *subType, uint32 flags = 0) {
	return ComponentDescription(kType, tag(subType), tag("appl"), flags);
}

ComponentInfo information(const char *name, uint32 version = 0) {
	ComponentInfo info;
	info.name = name;
	info.info = "test component";
	info.version = version;
	return info;
}

} // End of namespace QuickTimeApiComponentsTest

// The Component Manager calls of the layer, in the releases that have them.
class QuickTimeApiComponentsTestSuite : public CxxTest::TestSuite {
	QuickTimeVrGlueTest::GlueWorld *_world;

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void test_a_component_registers_is_found_counted_and_described() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent component;
			const ComponentDescription cd = description("one", 0x2C5C);
			const int32 seedBefore = api.getComponentListModSeed();
			const ComponentID id = api.registerComponent(&cd, &component, 1, information("First", 0x2102));
			TS_ASSERT(id != 0);
			TS_ASSERT(api.getComponentListModSeed() != seedBefore);

			const ComponentDescription looking(kType, 0, 0);
			TS_ASSERT_EQUALS(api.countComponents(&looking), 1);
			TS_ASSERT_EQUALS(api.findNextComponent(0, &looking), id);
			TS_ASSERT_EQUALS(api.findNextComponent(id, &looking), 0u);

			ComponentDescription answer;
			Common::String name;
			Common::String info;
			TS_ASSERT_EQUALS(api.getComponentInfo(id, &answer, &name, &info), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(answer.type, kType);
			TS_ASSERT_EQUALS(answer.subType, tag("one"));
			TS_ASSERT_EQUALS(answer.manufacturer, tag("appl"));
			TS_ASSERT_EQUALS(answer.flags, 0x2C5Cu);
			TS_ASSERT_EQUALS(answer.flagsMask, id);
			TS_ASSERT_EQUALS(name, "First");
			TS_ASSERT_EQUALS(info, "test component");

			// the two texts are optional, and so is the description
			TS_ASSERT_EQUALS(api.getComponentInfo(id, &answer), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.getComponentInfo(id, nullptr), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.getComponentInfo(id + 1000, &answer), (OSErr)kInvalidComponentID);

			TS_ASSERT_EQUALS(api.unregisterComponent(id), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.countComponents(&looking), 0);
			TS_ASSERT_EQUALS(api.unregisterComponent(id), (OSErr)kInvalidComponentID);
			TS_ASSERT_EQUALS(api.getComponentInfo(id, &answer), (OSErr)kInvalidComponentID);
		}
	}

	void test_the_flag_of_the_sdk_that_puts_a_component_behind_the_others_of_its_type() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent second;
			RecordingComponent first;
			RecordingComponent behind;
			const ComponentDescription secondCd = description("bbbb");
			const ComponentDescription firstCd = description("aaaa");
			const ComponentDescription behindCd = description("0000");
			const ComponentID secondId = api.registerComponent(&secondCd, &second, 1, information("b"));
			const ComponentID firstId = api.registerComponent(&firstCd, &first, 1, information("a"));
			const ComponentDescription looking(kType, 0, 0);

			// the registry is sorted by subtype
			TS_ASSERT_EQUALS(api.findNextComponent(0, &looking), firstId);
			TS_ASSERT_EQUALS(api.findNextComponent(firstId, &looking), secondId);

			// registerComponentAfterExisting keeps it behind the others of the type whatever its subtype
			const ComponentID behindId = api.registerComponent(&behindCd, &behind, 1 | 4, information("0"));
			TS_ASSERT_EQUALS(api.findNextComponent(secondId, &looking), behindId);
			TS_ASSERT_EQUALS(api.countComponents(&looking), 3);
		}
	}

	void test_a_registration_refused_by_the_register_message_answers_nothing() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent component;
			component.registerResult = kComponentDontRegister;
			const ComponentDescription cd = description("refu", kComponentWantsRegisterMessage);
			TS_ASSERT_EQUALS(api.registerComponent(&cd, &component, 0, information("refused")), 0u);
			const ComponentDescription looking(kType, 0, 0);
			TS_ASSERT_EQUALS(api.countComponents(&looking), 0);
			TS_ASSERT_EQUALS(component.registers, 1);
		}
	}

	void test_instances_open_count_and_close() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent component;
			const ComponentDescription cd = description("open");
			const ComponentID id = api.registerComponent(&cd, &component, 1, information("open"));

			ComponentInstance *first = api.openComponent(id);
			ComponentInstance *second = api.openComponent(id);
			TS_ASSERT(first != nullptr && second != nullptr && first != second);
			TS_ASSERT_EQUALS(component.opens, 2);
			TS_ASSERT_EQUALS(api.countComponentInstances(id), 2);
			TS_ASSERT_EQUALS(api.countComponentInstances(id + 1000), 0);

			// a component with instances cannot be unregistered
			TS_ASSERT_EQUALS(api.unregisterComponent(id), (OSErr)kValidInstancesExist);

			TS_ASSERT_EQUALS(api.closeComponent(first), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(component.closes, 1);
			TS_ASSERT_EQUALS(api.countComponentInstances(id), 1);
			TS_ASSERT_EQUALS(api.closeComponent(first), (OSErr)kInvalidComponentID);
			TS_ASSERT_EQUALS(api.closeComponent(nullptr), (OSErr)kInvalidComponentID);
			TS_ASSERT_EQUALS(api.closeComponent(second), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.unregisterComponent(id), (OSErr)kNoErr);
			TS_ASSERT(api.openComponent(id) == nullptr);
		}
	}

	void test_opening_with_the_error_of_the_component() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent component;
			const ComponentDescription cd = description("opna");
			const ComponentID id = api.registerComponent(&cd, &component, 1, information("opna"));

			ComponentInstance *instance = nullptr;
			TS_ASSERT_EQUALS(api.openAComponent(id, &instance), (OSErr)kNoErr);
			TS_ASSERT(instance != nullptr);
			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);

			component.openResult = -128;
			TS_ASSERT_EQUALS(api.openAComponent(id, &instance), (OSErr)-128);
			TS_ASSERT(instance == nullptr);

			// the refused instance was closed again
			TS_ASSERT_EQUALS(api.countComponentInstances(id), 0);
			TS_ASSERT_EQUALS(component.closes, component.opens);

			TS_ASSERT_EQUALS(api.openAComponent(id + 1000, &instance), (OSErr)kInvalidComponentID);
			TS_ASSERT(instance == nullptr);
		}
	}

	void test_the_error_and_the_storage_of_an_instance() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent component;
			const ComponentDescription cd = description("errs");
			const ComponentID id = api.registerComponent(&cd, &component, 1, information("errs"));
			ComponentInstance *instance = api.openComponent(id);
			TS_ASSERT(instance != nullptr);

			TS_ASSERT_EQUALS(api.getComponentInstanceError(instance), (OSErr)kNoErr);
			api.setComponentInstanceError(instance, -2010);
			TS_ASSERT_EQUALS(api.getComponentInstanceError(instance), (OSErr)-2010);
			// reading the error clears it
			TS_ASSERT_EQUALS(api.getComponentInstanceError(instance), (OSErr)kNoErr);

			int storage = 0;
			TS_ASSERT(api.getComponentInstanceStorage(instance) == nullptr);
			api.setComponentInstanceStorage(instance, &storage);
			TS_ASSERT(api.getComponentInstanceStorage(instance) == &storage);

			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);

			// an instance that is not open has none of it
			TS_ASSERT_EQUALS(api.getComponentInstanceError(instance), (OSErr)kInvalidComponentID);
			api.setComponentInstanceError(instance, -1);
			TS_ASSERT(api.getComponentInstanceStorage(instance) == nullptr);
			api.setComponentInstanceStorage(instance, &storage);
			TS_ASSERT(api.getComponentInstanceStorage(instance) == nullptr);
			TS_ASSERT_EQUALS(api.getComponentInstanceError(nullptr), (OSErr)kInvalidComponentID);
		}
	}

	void test_the_default_component_of_a_type_opens() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			TS_ASSERT(api.openDefaultComponent(kType, tag("dflt")) == nullptr);

			RecordingComponent component;
			const ComponentDescription cd = description("dflt");
			api.registerComponent(&cd, &component, 1, information("dflt"));
			ComponentInstance *instance = api.openDefaultComponent(kType, tag("dflt"));
			TS_ASSERT(instance != nullptr);
			TS_ASSERT(api.openDefaultComponent(kType, tag("nope")) == nullptr);
			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);

			// any subtype
			instance = api.openDefaultComponent(kType, 0);
			TS_ASSERT(instance != nullptr);
			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);
		}
	}

	void test_opening_the_default_component_with_the_error_of_the_last_that_did_not_open() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			ComponentInstance *instance = nullptr;

			// no component: the handler cannot be found
			TS_ASSERT_EQUALS(api.openADefaultComponent(kType, tag("defa"), &instance), (OSErr)-2003);
			TS_ASSERT(instance == nullptr);

			RecordingComponent first;
			RecordingComponent second;
			first.openResult = -10;
			second.openResult = -20;
			const ComponentDescription firstCd = description("defa");
			const ComponentDescription secondCd = ComponentDescription(kType, tag("defa"), tag("bbbb"));
			api.registerComponent(&firstCd, &first, 1, information("first"));
			api.registerComponent(&secondCd, &second, 1, information("second"));

			// both are tried in the order of the registry and the answer is the error of the last
			TS_ASSERT_EQUALS(api.openADefaultComponent(kType, tag("defa"), &instance), (OSErr)-20);
			TS_ASSERT(instance == nullptr);
			TS_ASSERT_EQUALS(first.opens, 1);
			TS_ASSERT_EQUALS(second.opens, 1);

			// the first that opens is the one
			second.openResult = kNoErr;
			TS_ASSERT_EQUALS(api.openADefaultComponent(kType, tag("defa"), &instance), (OSErr)kNoErr);
			TS_ASSERT(instance != nullptr);
			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);
		}
	}

	void test_a_captured_component_is_hidden_until_it_is_released() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent captured;
			RecordingComponent capturing;
			const ComponentDescription capturedCd = description("capd");
			const ComponentDescription capturingCd = description("capg");
			const ComponentID capturedId = api.registerComponent(&capturedCd, &captured, 1, information("captured"));
			const ComponentID capturingId = api.registerComponent(&capturingCd, &capturing, 1, information("capturing"));
			const ComponentDescription looking(kType, tag("capd"), 0);
			const int32 seed = api.getComponentListModSeed();

			TS_ASSERT_EQUALS(api.captureComponent(capturedId, capturingId), capturedId);
			TS_ASSERT(api.getComponentListModSeed() != seed);
			TS_ASSERT_EQUALS(api.countComponents(&looking), 0);
			TS_ASSERT_EQUALS(api.findNextComponent(0, &looking), 0u);

			// a second capture does nothing
			TS_ASSERT_EQUALS(api.captureComponent(capturedId, capturingId), 0u);
			TS_ASSERT_EQUALS(api.captureComponent(capturedId + 1000, capturingId), (ComponentID)kInvalidComponentID);
			TS_ASSERT_EQUALS(api.captureComponent(capturedId, capturingId + 1000), (ComponentID)kInvalidComponentID);

			TS_ASSERT_EQUALS(api.uncaptureComponent(capturedId), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.countComponents(&looking), 1);
			TS_ASSERT_EQUALS(api.uncaptureComponent(capturedId), (OSErr)kComponentNotCaptured);
			TS_ASSERT_EQUALS(api.uncaptureComponent(capturedId + 1000), (OSErr)kInvalidComponentID);
		}
	}

	void test_the_default_component_moves_in_front_of_the_components_it_stands_for() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent first;
			RecordingComponent second;
			const ComponentDescription firstCd = description("aaaa");
			const ComponentDescription secondCd = description("bbbb");
			const ComponentID firstId = api.registerComponent(&firstCd, &first, 1, information("a"));
			const ComponentID secondId = api.registerComponent(&secondCd, &second, 1, information("b"));
			const ComponentDescription looking(kType, 0, 0);
			TS_ASSERT_EQUALS(api.findNextComponent(0, &looking), firstId);

			// defaultComponentAnySubType: the component is the default of every subtype
			TS_ASSERT_EQUALS(api.setDefaultComponent(secondId, 4), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.findNextComponent(0, &looking), secondId);
			TS_ASSERT_EQUALS(api.findNextComponent(secondId, &looking), firstId);
			TS_ASSERT_EQUALS(api.setDefaultComponent(secondId + 1000, 0), (OSErr)kInvalidComponentID);
		}
	}

	void test_the_selectors_that_every_component_has() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent component;
			const ComponentDescription cd = description("sels");
			const ComponentID id = api.registerComponent(&cd, &component, 1, information("sels", 0x1234));
			ComponentInstance *instance = api.openComponent(id);
			TS_ASSERT(instance != nullptr);

			// the component implements the selectors 0 to 3
			TS_ASSERT_EQUALS(api.componentFunctionImplemented(instance, 2), 1);
			TS_ASSERT_EQUALS(api.componentFunctionImplemented(instance, 9), 0);
			TS_ASSERT_EQUALS(api.getComponentVersion(instance), 0x1234);
			TS_ASSERT_EQUALS(api.componentFunctionImplemented(nullptr, 2), (int32)kBadComponentInstance);
			TS_ASSERT_EQUALS(api.getComponentVersion(nullptr), (int32)kBadComponentInstance);
			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.componentFunctionImplemented(instance, 2), (int32)kBadComponentInstance);
		}
	}

	void test_the_calls_that_send_a_selector_to_an_instance() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent component;
			const ComponentDescription cd = description("send");
			const ComponentID id = api.registerComponent(&cd, &component, 1, information("send", 7));
			ComponentInstance *instance = api.openComponent(id);
			ComponentInstance *other = api.openComponent(id);
			TS_ASSERT(instance != nullptr && other != nullptr);

			TS_ASSERT_EQUALS(api.callComponentCanDo(instance, 1), 1);
			TS_ASSERT_EQUALS(api.callComponentCanDo(instance, 100), 0);
			TS_ASSERT_EQUALS(api.callComponentVersion(instance), 7);
			TS_ASSERT_EQUALS(api.callComponentRegister(instance), (ComponentResult)kNoErr);
			TS_ASSERT_EQUALS(component.registers, 1);
			TS_ASSERT_EQUALS(component.lastRegisterId, id);

			TS_ASSERT_EQUALS(api.componentSetTarget(instance, other), (int32)kNoErr);
			TS_ASSERT_EQUALS(component.targets, 1);
			TS_ASSERT(component.lastTarget == other);
			TS_ASSERT_EQUALS(api.callComponentTarget(instance, other), (ComponentResult)kNoErr);
			TS_ASSERT_EQUALS(component.targets, 2);

			// the Unregister selector is the modern flavour only
			const ComponentResult unregister = api.callComponentUnregister(instance);
			if (isLegacy(kTestedVersions[r])) {
				TS_ASSERT_EQUALS(unregister, (ComponentResult)kBadComponentSelector);
				TS_ASSERT_EQUALS(component.unregisters, 0);
			} else {
				TS_ASSERT_EQUALS(unregister, (ComponentResult)kNoErr);
				TS_ASSERT_EQUALS(component.unregisters, 1);
			}

			TS_ASSERT_EQUALS(api.callComponentVersion(nullptr), (ComponentResult)kBadComponentInstance);
			TS_ASSERT_EQUALS(api.callComponentRegister(nullptr), (ComponentResult)kBadComponentInstance);
			TS_ASSERT_EQUALS(api.closeComponent(other), (OSErr)kNoErr);
			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);
		}
	}

	void test_a_call_that_a_component_does_not_handle_goes_on_to_the_base_component() {
		using namespace QuickTimeApiComponentsTest;
		for (uint r = 0; r < kTestedReleases; r++) {
			Release release(kTestedVersions[r]);
			TS_ASSERT(release.runtime != nullptr);
			if (!release.runtime)
				continue;

			Api &api = release.api();
			RecordingComponent base;
			const ComponentDescription cd = description("base");
			const ComponentID id = api.registerComponent(&cd, &base, 1, information("base"));
			ComponentInstance *instance = api.openComponent(id);
			TS_ASSERT(instance != nullptr);

			int params = 0;
			const ComponentResult result = api.delegateComponentCall(2, &params, instance);
			if (isLegacy(kTestedVersions[r])) {
				// the releases before 3.0 answer nothing and hand nothing on
				TS_ASSERT_EQUALS(result, (ComponentResult)0);
				TS_ASSERT_EQUALS(base.dispatches, 0);
			} else {
				TS_ASSERT_EQUALS(result, (ComponentResult)102);
				TS_ASSERT_EQUALS(base.dispatches, 1);
				TS_ASSERT_EQUALS(base.lastSelector, (int16)2);
				TS_ASSERT(base.lastParams == &params);
				TS_ASSERT(base.lastInstance == instance);
			}

			TS_ASSERT_EQUALS(api.closeComponent(instance), (OSErr)kNoErr);
		}
	}
};
