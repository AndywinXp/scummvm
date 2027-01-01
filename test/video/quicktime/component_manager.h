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


namespace QuickTimeTestComponent {

using namespace QuickTime;

inline ComponentID registerTest(ComponentManager &manager, RecordingComponent &component, const char *type, const char *subType, const char *manufacturer,
		uint32 flags = 0, uint32 registerFlags = 0, uint32 version = 0) {
	ComponentInfo info;
	info.name = subType;
	info.version = version;
	return manager.registerComponent(ComponentDescription(tag(type), tag(subType), tag(manufacturer), flags), info, &component, registerFlags);
}

inline Common::Array<ComponentID> enumerate(const ComponentManager &manager, const ComponentDescription &criteria = ComponentDescription()) {
	Common::Array<ComponentID> ids;
	for (ComponentID id = manager.findNext(0, criteria); id != 0; id = manager.findNext(id, criteria))
		ids.push_back(id);
	return ids;
}

} // End of namespace QuickTimeTestComponent

class QuickTimeComponentManagerTestSuite : public CxxTest::TestSuite {
public:
	void test_registration_and_description_round_trip() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentInfo info;
			info.name = "Apple Cinepak";
			info.info = "decompressor";
			info.version = 0x2102;
			ComponentID id = m->registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("appl"), 0x2C5C, 0xFFFF), info, &c);
			TS_ASSERT(id != 0);

			ComponentDescription description;
			ComponentInfo answer;
			TS_ASSERT(m->describe(id, description, answer));
			TS_ASSERT_EQUALS(description.type, tag("dcmp"));
			TS_ASSERT_EQUALS(description.subType, tag("cvid"));
			TS_ASSERT_EQUALS(description.manufacturer, tag("appl"));
			TS_ASSERT_EQUALS(description.flags, 0x2C5Cu);
			TS_ASSERT_EQUALS(description.flagsMask, id); // GetComponentInfo answers the component in the mask field
			TS_ASSERT_EQUALS(answer.name, "Apple Cinepak");
			TS_ASSERT_EQUALS(answer.info, "decompressor");
			TS_ASSERT_EQUALS(answer.version, 0x2102u);

			TS_ASSERT(!m->describe(id + 1, description, answer));
			TS_ASSERT(!m->describe(0, description, answer));
			TS_ASSERT(m->exists(ComponentDescription(tag("dcmp"), tag("cvid"), 0)));
			delete m;
		}
	}

	void test_a_component_needs_an_implementation() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		TS_ASSERT_EQUALS(m->registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("appl")), ComponentInfo(), nullptr), 0u);
		TS_ASSERT_EQUALS(m->count(ComponentDescription()), 0u);
		delete m;
	}

	void test_ids_are_not_reused() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		RecordingComponent c;
		ComponentID first = registerTest(*m, c, "dcmp", "cvid", "appl");
		TS_ASSERT_EQUALS(m->unregisterComponent(first), kNoErr);
		ComponentID second = registerTest(*m, c, "dcmp", "cvid", "appl");
		TS_ASSERT(second != first);
		ComponentDescription d;
		ComponentInfo i;
		TS_ASSERT(!m->describe(first, d, i));
		TS_ASSERT_EQUALS(m->unregisterComponent(first), kInvalidComponentID);
		delete m;
	}

	void test_open_and_close_send_their_messages() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");

			ComponentInstance *instance = m->open(id);
			TS_ASSERT(instance != nullptr);
			TS_ASSERT_EQUALS(c.opens, 1);
			TS_ASSERT(c.lastInstance == instance);
			TS_ASSERT_EQUALS(m->countInstances(id), 1u);
			TS_ASSERT_EQUALS(Component::componentOf(instance), id);

			ComponentInstance *second = m->open(id);
			TS_ASSERT(second != nullptr && second != instance);
			TS_ASSERT_EQUALS(m->countInstances(id), 2u);

			TS_ASSERT_EQUALS(m->close(instance), kNoErr);
			TS_ASSERT_EQUALS(c.closes, 1);
			TS_ASSERT_EQUALS(m->countInstances(id), 1u);
			TS_ASSERT_EQUALS(m->close(second), kNoErr);
			TS_ASSERT_EQUALS(m->countInstances(id), 0u);

			TS_ASSERT(m->open(0) == nullptr);
			TS_ASSERT(m->open(id + 100) == nullptr);
			delete m;
		}
	}

	void test_instances_have_their_own_storage_and_error() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		RecordingComponent c;
		ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
		ComponentInstance *a = m->open(id);
		ComponentInstance *b = m->open(id);
		int one = 1, two = 2;

		TS_ASSERT(Component::storage(a) == nullptr);
		Component::setStorage(a, &one);
		Component::setStorage(b, &two);
		TS_ASSERT(Component::storage(a) == &one);
		TS_ASSERT(Component::storage(b) == &two);

		TS_ASSERT_EQUALS(m->instanceError(a), kNoErr);
		m->setInstanceError(a, -50);
		TS_ASSERT_EQUALS(m->instanceError(b), kNoErr);
		TS_ASSERT_EQUALS(m->instanceError(a), -50);
		TS_ASSERT_EQUALS(m->instanceError(a), kNoErr); // reading clears it

		m->close(a);
		TS_ASSERT_EQUALS(m->instanceError(a), kInvalidComponentID);
		m->setInstanceError(a, -1);
		TS_ASSERT_EQUALS(m->instanceError(nullptr), kInvalidComponentID);
		m->close(b);
		delete m;
	}

	void test_a_refused_open_is_closed_and_leaves_no_instance() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			c.openResult = -108;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");

			TS_ASSERT(m->open(id) == nullptr);
			TS_ASSERT_EQUALS(c.opens, 1);
			TS_ASSERT_EQUALS(c.closes, 1); // the Close message follows a failed Open
			TS_ASSERT_EQUALS(m->countInstances(id), 0u);
			TS_ASSERT_EQUALS(m->unregisterComponent(id), kNoErr);
			delete m;
		}
	}

	void test_opening_a_component_says_why_it_fails() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
			ComponentInstance *instance = reinterpret_cast<ComponentInstance *>(1);

			TS_ASSERT_EQUALS(m->openComponent(id, instance), kNoErr);
			TS_ASSERT(instance != nullptr);
			m->close(instance);

			TS_ASSERT_EQUALS(m->openComponent(id + 1000, instance), kInvalidComponentID);
			TS_ASSERT(instance == nullptr);
			TS_ASSERT_EQUALS(m->openComponent(0, instance), kInvalidComponentID);

			c.openResult = -108;
			instance = reinterpret_cast<ComponentInstance *>(1);
			TS_ASSERT_EQUALS(m->openComponent(id, instance), -108);
			TS_ASSERT(instance == nullptr);
			TS_ASSERT_EQUALS(c.closes, 2); // the closed instance and the one of the refused open
			TS_ASSERT_EQUALS(m->countInstances(id), 0u);
			delete m;
		}
	}

	void test_stale_and_foreign_instances_answer_errors() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		RecordingComponent c;
		ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
		ComponentInstance *stale = m->open(id);
		m->close(stale);

		TS_ASSERT_EQUALS(m->close(stale), kInvalidComponentID);
		TS_ASSERT_EQUALS(m->call(stale, 0, nullptr), kBadComponentInstance);
		TS_ASSERT_EQUALS(m->call(nullptr, 0, nullptr), kBadComponentInstance);
		TS_ASSERT_EQUALS(m->version(stale), kBadComponentInstance);
		TS_ASSERT_EQUALS(m->canDo(stale, 0), kBadComponentInstance);

		// the record is not handed out again for a good while, so the stale pointer stays stale
		for (int i = 0; i < 10; ++i)
			m->close(m->open(id));
		TS_ASSERT_EQUALS(m->close(stale), kInvalidComponentID);

		ComponentInstance *other = m->open(id);
		TS_ASSERT(other != stale);
		TS_ASSERT_EQUALS(m->close(reinterpret_cast<ComponentInstance *>(&c)), kInvalidComponentID);
		m->close(other);
		delete m;
	}

	void test_selectors_of_the_component_reach_dispatch() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
			ComponentInstance *instance = m->open(id);
			int params = 0;

			TS_ASSERT_EQUALS(m->call(instance, 2, &params), 102);
			TS_ASSERT_EQUALS(c.dispatches, 1);
			TS_ASSERT_EQUALS(c.lastSelector, 2);
			TS_ASSERT(c.lastParams == &params);
			TS_ASSERT(c.lastInstance == instance);
			TS_ASSERT_EQUALS(m->call(instance, 9, nullptr), kBadComponentSelector);
			m->close(instance);
			delete m;
		}
	}

	void test_standard_selectors() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl", 0, 0, 0x2102);
			ComponentInstance *instance = m->open(id);

			TS_ASSERT_EQUALS(m->version(instance), 0x2102);
			TS_ASSERT_EQUALS(m->canDo(instance, 0), 1);
			TS_ASSERT_EQUALS(m->canDo(instance, 3), 1);
			TS_ASSERT_EQUALS(m->canDo(instance, 4), 0);
			TS_ASSERT_EQUALS(m->canDo(instance, -1), 0);
			TS_ASSERT_EQUALS(m->call(instance, kComponentCanDoSelect, nullptr), kBadComponentSelector);

			TS_ASSERT_EQUALS(m->call(instance, kComponentRegisterSelect, nullptr), kNoErr);
			TS_ASSERT_EQUALS(c.registers, 1);
			c.registerResult = -3003;
			TS_ASSERT_EQUALS(m->call(instance, kComponentRegisterSelect, nullptr), -3003);

			// the standard messages do not reach dispatch
			TS_ASSERT_EQUALS(c.dispatches, 0);

			// Open and Close can be sent to an instance without opening or closing it
			TS_ASSERT_EQUALS(m->call(instance, kComponentOpenSelect, nullptr), kNoErr);
			TS_ASSERT_EQUALS(c.opens, 2);
			TS_ASSERT_EQUALS(m->call(instance, kComponentCloseSelect, nullptr), kNoErr);
			TS_ASSERT_EQUALS(c.closes, 1);
			TS_ASSERT_EQUALS(m->countInstances(id), 1u);

			m->close(instance);
			delete m;
		}
	}

	void test_the_set_of_standard_selectors_follows_the_flavour() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
			ComponentInstance *instance = m->open(id);

			ComponentResult unregister = m->call(instance, kComponentUnregisterSelect, nullptr);
			if (isLegacy(kTestedVersions[r])) {
				TS_ASSERT_EQUALS(unregister, kBadComponentSelector);
				TS_ASSERT_EQUALS(c.unregisters, 0);
			} else {
				TS_ASSERT_EQUALS(unregister, kNoErr);
				TS_ASSERT_EQUALS(c.unregisters, 1);
			}

			TS_ASSERT_EQUALS(m->call(instance, -8, nullptr), kBadComponentSelector);
			TS_ASSERT_EQUALS(m->call(instance, -100, nullptr), kBadComponentSelector);
			m->close(instance);
			delete m;
		}
	}

	void test_unregister_answers_the_errors_of_the_original() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
			ComponentInstance *instance = m->open(id);

			TS_ASSERT_EQUALS(m->unregisterComponent(id), kValidInstancesExist);
			TS_ASSERT_EQUALS(m->count(ComponentDescription()), 1u);
			m->close(instance);
			TS_ASSERT_EQUALS(m->unregisterComponent(id), kNoErr);
			TS_ASSERT_EQUALS(m->count(ComponentDescription()), 0u);
			TS_ASSERT_EQUALS(m->unregisterComponent(id), kInvalidComponentID);
			TS_ASSERT_EQUALS(m->unregisterComponent(0), kInvalidComponentID);
			TS_ASSERT_EQUALS(m->countInstances(id), 0u);
			delete m;
		}
	}

	void test_close_and_unregister_closes_every_instance() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		RecordingComponent c;
		ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
		ComponentInstance *a = m->open(id);
		ComponentInstance *b = m->open(id);
		ComponentInstance *d = m->open(id);

		TS_ASSERT_EQUALS(m->closeAndUnregister(id), kNoErr);
		TS_ASSERT_EQUALS(c.closes, 3);
		TS_ASSERT_EQUALS(m->count(ComponentDescription()), 0u);
		TS_ASSERT_EQUALS(m->close(a), kInvalidComponentID);
		TS_ASSERT_EQUALS(m->close(b), kInvalidComponentID);
		TS_ASSERT_EQUALS(m->close(d), kInvalidComponentID);
		TS_ASSERT_EQUALS(m->closeAndUnregister(id), kInvalidComponentID);
		delete m;
	}

	void test_owned_components_are_deleted_with_their_registration() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			int destroyed = 0;
			RecordingComponent *owned = new RecordingComponent;
			owned->destroyed = &destroyed;
			RecordingComponent *kept = new RecordingComponent;
			kept->destroyed = &destroyed;
			ComponentID ownedId = m->registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("appl")), ComponentInfo(), owned, kRegisterOwned);
			ComponentID keptId = m->registerComponent(ComponentDescription(tag("dcmp"), tag("rpza"), tag("appl")), ComponentInfo(), kept);

			TS_ASSERT_EQUALS(m->unregisterComponent(keptId), kNoErr);
			TS_ASSERT_EQUALS(destroyed, 0);
			TS_ASSERT_EQUALS(m->unregisterComponent(ownedId), kNoErr);
			TS_ASSERT_EQUALS(destroyed, 1);
			delete kept;

			// still registered when the manager goes away: deleted with it
			RecordingComponent *last = new RecordingComponent;
			last->destroyed = &destroyed;
			m->registerComponent(ComponentDescription(tag("dcmp"), tag("smc "), tag("appl")), ComponentInfo(), last, kRegisterOwned);
			delete m;
			TS_ASSERT_EQUALS(destroyed, 3);
		}
	}

	void test_the_manager_closes_what_is_left_open() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl");
			m->open(id);
			m->open(id);
			delete m;
			TS_ASSERT_EQUALS(c.opens, 2);
			TS_ASSERT_EQUALS(c.closes, 2);
		}
	}

	void test_the_manager_sends_the_unregister_message_when_it_goes_away() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl", 0, kRegisterWantsUnregister);
			m->close(m->open(id));
			delete m;
			TS_ASSERT_EQUALS(c.unregisters, isLegacy(kTestedVersions[r]) ? 0 : 1);
		}
	}

	void test_the_register_message_runs_for_components_that_ask() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent quiet;
			RecordingComponent asking;
			registerTest(*m, quiet, "dcmp", "rpza", "appl");
			ComponentID id = registerTest(*m, asking, "dcmp", "cvid", "appl", kComponentWantsRegisterMessage);

			TS_ASSERT(id != 0);
			TS_ASSERT_EQUALS(quiet.registers, 0);
			TS_ASSERT_EQUALS(asking.registers, 1);
			TS_ASSERT_EQUALS(asking.lastRegisterId, id);
			// the message is sent to a temporary instance
			TS_ASSERT_EQUALS(asking.opens, 1);
			TS_ASSERT_EQUALS(asking.closes, 1);
			TS_ASSERT_EQUALS(m->countInstances(id), 0u);
			TS_ASSERT_EQUALS(m->count(ComponentDescription()), 2u);
			delete m;
		}
	}

	void test_a_component_can_refuse_to_stay_registered() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent refusing;
			refusing.registerResult = kComponentDontRegister;
			uint32 seed = m->listModSeed();
			ComponentID id = registerTest(*m, refusing, "vhdw", "dci ", "appl", kComponentWantsRegisterMessage);

			TS_ASSERT_EQUALS(id, 0u);
			TS_ASSERT_EQUALS(refusing.registers, 1);
			TS_ASSERT_EQUALS(m->count(ComponentDescription()), 0u);
			TS_ASSERT(m->listModSeed() != seed);
			delete m;
		}
	}

	void test_a_component_that_cannot_open_cannot_receive_the_register_message() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		RecordingComponent c;
		c.openResult = -108;
		ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl", kComponentWantsRegisterMessage);
		TS_ASSERT_EQUALS(id, 0u);
		TS_ASSERT_EQUALS(c.registers, 0);
		TS_ASSERT_EQUALS(m->count(ComponentDescription()), 0u);
		delete m;
	}

	void test_the_list_seed_follows_the_changes_of_the_list() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			uint32 seed = m->listModSeed();
			ComponentID a = registerTest(*m, c, "dcmp", "cvid", "appl");
			ComponentID b = registerTest(*m, c, "dcmp", "rpza", "appl");
			TS_ASSERT(m->listModSeed() != seed);

			seed = m->listModSeed();
			ComponentInstance *instance = m->open(a);
			m->close(instance);
			TS_ASSERT_EQUALS(m->listModSeed(), seed);
			m->setDefault(b, kDefaultComponentAnySubType);
			TS_ASSERT_EQUALS(m->listModSeed(), seed);

			m->capture(a, b);
			TS_ASSERT(m->listModSeed() != seed);
			seed = m->listModSeed();
			m->uncapture(a);
			TS_ASSERT(m->listModSeed() != seed);
			seed = m->listModSeed();
			m->unregisterComponent(a);
			TS_ASSERT(m->listModSeed() != seed);
			delete m;
		}
	}

	void test_capture_hides_a_component() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID standard = registerTest(*m, c, "play", "std ", "appl");
			ComponentID vr = registerTest(*m, c, "play", "STpn", "jkd ");

			TS_ASSERT_EQUALS(m->capture(standard, vr), (ComponentResult)standard);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("play"), 0, 0)), 1u);
			Common::Array<ComponentID> ids = enumerate(*m);
			TS_ASSERT_EQUALS(ids.size(), 1u);
			TS_ASSERT_EQUALS(ids[0], vr);

			// the captured component is still there for whoever holds it
			ComponentDescription description;
			ComponentInfo info;
			TS_ASSERT(m->describe(standard, description, info));
			ComponentInstance *instance = m->open(standard);
			TS_ASSERT(instance != nullptr);
			m->close(instance);

			TS_ASSERT_EQUALS(m->capture(standard, vr), 0);          // captured already
			TS_ASSERT_EQUALS(m->capture(0x7FFFFFF0u, vr), kInvalidComponentID);
			TS_ASSERT_EQUALS(m->capture(standard, 0x7FFFFFF0u), kInvalidComponentID);
			TS_ASSERT_EQUALS(m->uncapture(vr), kComponentNotCaptured);
			TS_ASSERT_EQUALS(m->uncapture(0x7FFFFFF0u), kInvalidComponentID);
			TS_ASSERT_EQUALS(m->uncapture(standard), kNoErr);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("play"), 0, 0)), 2u);
			delete m;
		}
	}

	void test_the_default_component_is_the_first_of_its_kind() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent a, b, d;
			registerTest(*m, a, "play", "STpn", "jkd ");
			ComponentID standard = registerTest(*m, b, "play", "std ", "appl");
			registerTest(*m, d, "play", "stna", "appl");

			// the first of the type in registry order
			ComponentInstance *instance = m->openDefault(tag("play"), 0);
			TS_ASSERT_EQUALS(a.opens, 1);
			m->close(instance);

			// a subtype asks for that subtype only
			instance = m->openDefault(tag("play"), tag("std "));
			TS_ASSERT_EQUALS(b.opens, 1);
			m->close(instance);

			TS_ASSERT_EQUALS(m->setDefault(standard, kDefaultComponentAnySubType | kDefaultComponentAnyManufacturer), kNoErr);
			instance = m->openDefault(tag("play"), 0);
			TS_ASSERT_EQUALS(b.opens, 2);
			TS_ASSERT_EQUALS(a.opens, 1);
			m->close(instance);

			TS_ASSERT_EQUALS(m->setDefault(0, 0), kInvalidComponentID);
			TS_ASSERT(m->openDefault(tag("zzzz"), 0) == nullptr);
			delete m;
		}
	}

	void test_a_component_registered_without_default_is_found_last() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent preferred, fallback;
			ComponentID preferredId = registerTest(*m, preferred, "dcmp", "cvid", "zzzz");
			ComponentID fallbackId = registerTest(*m, fallback, "dcmp", "cvid", "BROD", 0, kRegisterNoDefault);

			// 'BROD' sorts before 'zzzz', but the fallback asked to go behind every component of
			// its type
			Common::Array<ComponentID> ids = enumerate(*m);
			TS_ASSERT_EQUALS(ids.size(), 2u);
			TS_ASSERT_EQUALS(ids[0], preferredId);
			TS_ASSERT_EQUALS(ids[1], fallbackId);
			ComponentInstance *instance = m->openDefault(tag("dcmp"), tag("cvid"));
			TS_ASSERT_EQUALS(preferred.opens, 1);
			m->close(instance);
			delete m;
		}
	}

	void test_open_default_tries_the_next_component_when_one_refuses() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		RecordingComponent refusing, willing;
		refusing.openResult = -108;
		registerTest(*m, refusing, "dcmp", "cvid", "BROD");
		registerTest(*m, willing, "dcmp", "cvid", "appl");

		ComponentInstance *instance = m->openDefault(tag("dcmp"), tag("cvid"));
		TS_ASSERT(instance != nullptr);
		TS_ASSERT_EQUALS(refusing.opens, 1);
		TS_ASSERT_EQUALS(willing.opens, 1);
		m->close(instance);

		willing.openResult = -108;
		TS_ASSERT(m->openDefault(tag("dcmp"), tag("cvid")) == nullptr);
		delete m;
	}

	void test_equal_descriptors_by_release() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// 2.01 and 2.12 go behind the first equal one, the others in front of the equal ones
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c1, c2, c3;
			ComponentID i1 = registerTest(*m, c1, "dcmp", "cvid", "appl");
			ComponentID i2 = registerTest(*m, c2, "dcmp", "cvid", "appl");
			ComponentID i3 = registerTest(*m, c3, "dcmp", "cvid", "appl");
			Common::Array<ComponentID> ids = enumerate(*m);
			TS_ASSERT_EQUALS(ids.size(), 3u);

			if (kTestedVersions[r] == kVersion2_01 || kTestedVersions[r] == kVersion2_12) {
				TS_ASSERT_EQUALS(ids[0], i1);
				TS_ASSERT_EQUALS(ids[1], i3);
				TS_ASSERT_EQUALS(ids[2], i2);
			} else {
				TS_ASSERT_EQUALS(ids[0], i3);
				TS_ASSERT_EQUALS(ids[1], i2);
				TS_ASSERT_EQUALS(ids[2], i1);
			}

			// the first of them opens for a lookup by type and subtype
			ComponentInstance *instance = m->openDefault(tag("dcmp"), tag("cvid"));
			TS_ASSERT_EQUALS(Component::componentOf(instance), ids[0]);
			m->close(instance);
			delete m;
		}
	}

	void test_the_order_of_the_keys_follows_the_flavour() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent c;
			ComponentID ordinary = registerTest(*m, c, "dcmp", "cvid", "appl");
			ComponentID high = m->registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), 0xA9000000u), ComponentInfo(), &c);
			Common::Array<ComponentID> ids = enumerate(*m);

			if (isLegacy(kTestedVersions[r])) {
				TS_ASSERT_EQUALS(ids[0], high); // a manufacturer with the high bit set sorts first as a signed number
				TS_ASSERT_EQUALS(ids[1], ordinary);
			} else {
				TS_ASSERT_EQUALS(ids[0], ordinary);
				TS_ASSERT_EQUALS(ids[1], high);
			}
			delete m;
		}
	}

	void test_a_duplicate_display_component_competes_by_version() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// 2.01 and 2.12 keep the higher component version of two equal 'vhdw' components
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			bool contest = kTestedVersions[r] == kVersion2_01 || kTestedVersions[r] == kVersion2_12;
			RecordingComponent oldDriver, newDriver, equalDriver, tooOld;

			ComponentID oldId = registerTest(*m, oldDriver, "vhdw", "dci ", "appl", 0, 0, 0x2000);
			ComponentID newId = registerTest(*m, newDriver, "vhdw", "dci ", "appl", 0, 0, 0x2100);
			ComponentDescription d;
			ComponentInfo i;
			if (contest) {
				TS_ASSERT(newId != 0);
				TS_ASSERT(!m->describe(oldId, d, i));
				TS_ASSERT(m->describe(newId, d, i));
				TS_ASSERT_EQUALS(oldDriver.opens, 1);
				TS_ASSERT_EQUALS(oldDriver.closes, 1);
				TS_ASSERT_EQUALS(newDriver.opens, 1);
			} else {
				TS_ASSERT(m->describe(oldId, d, i));
				TS_ASSERT(m->describe(newId, d, i));
				TS_ASSERT_EQUALS(oldDriver.opens, 0);
			}

			// an equal version replaces the registered one
			ComponentID equalId = registerTest(*m, equalDriver, "vhdw", "dci ", "appl", 0, 0, 0x2100);
			// a lower version is refused
			ComponentID lowId = registerTest(*m, tooOld, "vhdw", "dci ", "appl", 0, 0, 0x1000);
			if (contest) {
				TS_ASSERT(equalId != 0);
				TS_ASSERT(!m->describe(newId, d, i));
				TS_ASSERT_EQUALS(lowId, 0u);
				TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("vhdw"), 0, 0)), 1u);
			} else {
				TS_ASSERT(equalId != 0);
				TS_ASSERT(lowId != 0);
				TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("vhdw"), 0, 0)), 4u);
			}
			delete m;
		}
	}

	void test_other_duplicates_are_both_kept() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent a, b;
			ComponentID first = registerTest(*m, a, "dcmp", "cvid", "appl", 0, 0, 0x2000);
			ComponentID second = registerTest(*m, b, "dcmp", "cvid", "appl", 0, 0, 0x1000);
			TS_ASSERT(first != 0 && second != 0);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("dcmp"), tag("cvid"), tag("appl"))), 2u);
			TS_ASSERT_EQUALS(a.opens + b.opens, 0);
			delete m;
		}
	}

	void test_delegate_belongs_to_the_modern_flavour() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent top, base;
			ComponentInstance *topInstance = m->open(registerTest(*m, top, "play", "std ", "appl"));
			ComponentInstance *baseInstance = m->open(registerTest(*m, base, "play", "base", "appl"));
			int params = 0;

			ComponentResult result = m->delegate(topInstance, baseInstance, 1, &params);
			if (isLegacy(kTestedVersions[r])) {
				TS_ASSERT_EQUALS(result, kNoErr);
				TS_ASSERT_EQUALS(base.dispatches, 0);
			} else {
				TS_ASSERT_EQUALS(result, 101);
				TS_ASSERT_EQUALS(base.dispatches, 1);
				TS_ASSERT_EQUALS(base.lastSelector, 1);
				TS_ASSERT(base.lastParams == &params);
				TS_ASSERT(base.lastInstance == baseInstance);
				TS_ASSERT_EQUALS(top.dispatches, 0);

				TS_ASSERT_EQUALS(m->delegate(topInstance, baseInstance, 9, nullptr), kBadComponentSelector);
				m->close(baseInstance);
				TS_ASSERT_EQUALS(m->delegate(topInstance, baseInstance, 1, nullptr), kBadComponentInstance);
				TS_ASSERT_EQUALS(m->delegate(nullptr, topInstance, 1, nullptr), kBadComponentInstance);
				baseInstance = nullptr;
			}

			m->close(baseInstance);
			m->close(topInstance);
			delete m;
		}
	}

	void test_the_target_chain_belongs_to_the_modern_flavour() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			RecordingComponent top, base;
			ComponentInstance *topInstance = m->open(registerTest(*m, top, "play", "std ", "appl"));
			ComponentInstance *baseInstance = m->open(registerTest(*m, base, "play", "base", "appl"));

			TS_ASSERT(Component::target(baseInstance) == baseInstance);
			TS_ASSERT_EQUALS(m->setTarget(baseInstance, topInstance), kNoErr);
			TS_ASSERT_EQUALS(base.targets, 1);
			TS_ASSERT(base.lastTarget == topInstance);
			if (isLegacy(kTestedVersions[r])) {
				TS_ASSERT(Component::target(baseInstance) == baseInstance);
			} else {
				TS_ASSERT(Component::target(baseInstance) == topInstance);
			}

			TS_ASSERT_EQUALS(m->setTarget(nullptr, topInstance), kBadComponentInstance);
			m->close(baseInstance);
			m->close(topInstance);
			delete m;
		}
	}

	void test_the_unregister_message_goes_to_components_that_asked_and_were_opened() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		for (uint r = 0; r < kTestedReleases; ++r) {
			ComponentManager *m = createManager(kTestedVersions[r]);
			bool modern = !isLegacy(kTestedVersions[r]);
			RecordingComponent never, used, notAsking;

			ComponentID neverId = registerTest(*m, never, "dcmp", "cvid", "appl", 0, kRegisterWantsUnregister);
			ComponentID usedId = registerTest(*m, used, "dcmp", "rpza", "appl", 0, kRegisterWantsUnregister);
			ComponentID quietId = registerTest(*m, notAsking, "dcmp", "smc ", "appl");
			m->close(m->open(usedId));
			m->close(m->open(quietId));

			TS_ASSERT_EQUALS(m->unregisterComponent(neverId), kNoErr);
			TS_ASSERT_EQUALS(never.unregisters, 0);
			TS_ASSERT_EQUALS(m->unregisterComponent(usedId), kNoErr);
			TS_ASSERT_EQUALS(used.unregisters, modern ? 1 : 0);
			TS_ASSERT_EQUALS(m->unregisterComponent(quietId), kNoErr);
			TS_ASSERT_EQUALS(notAsking.unregisters, 0);
			delete m;
		}
	}

	void test_a_refused_registration_is_unregistered_like_any_other() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion4_12);
		RecordingComponent c;
		c.registerResult = -1;
		ComponentID id = registerTest(*m, c, "dcmp", "cvid", "appl", kComponentWantsRegisterMessage, kRegisterWantsUnregister);
		TS_ASSERT_EQUALS(id, 0u);
		// the temporary instance opened the component, so the Unregister message follows
		TS_ASSERT_EQUALS(c.unregisters, 1);
		delete m;
	}
};
