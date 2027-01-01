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

#include "video/quicktime/component/builtin.h"

#include "test/video/quicktime/component_helpers.h"


namespace QuickTimeTestComponent {

using namespace QuickTime;

struct Triple {
	const char *type;
	const char *subType; // 0: the wildcard subtype
	const char *manufacturer;
};

// the registry order of each release: signed numbers by type, subtype, manufacturer ('IV31' <
// 'cvid' < 'iv31': upper case first)
const Triple kOrder11[] = {
	{"dcmp", "IV31", "intl"}, {"dcmp", "IV32", "intl"}, {"dcmp", "YVU9", "intl"}, {"dcmp", "cvid", "appl"}, {"dcmp", "iv31", "intl"},
	{"dcmp", "iv32", "intl"}, {"dcmp", "jpeg", "appl"}, {"dcmp", "raw ", "appl"}, {"dcmp", "rle ", "appl"}, {"dcmp", "rpza", "appl"},
	{"dcmp", "rt21", "appl"}, {"dcmp", "smc ", "appl"}, {"play", nullptr, "appl"}
};

const Triple kOrder201[] = {
	{"NAVG", "std ", "appl"}, {"dcmp", "IV31", "intl"}, {"dcmp", "IV32", "intl"}, {"dcmp", "YVU9", "intl"}, {"dcmp", "cvid", "appl"},
	{"dcmp", "iv31", "intl"}, {"dcmp", "iv32", "intl"}, {"dcmp", "jpeg", "appl"}, {"dcmp", "raw ", "appl"}, {"dcmp", "rle ", "appl"},
	{"dcmp", "rpza", "appl"}, {"dcmp", "rt21", "appl"}, {"dcmp", "smc ", "appl"}, {"dhlr", "hndl", "appl"}, {"play", "std ", "appl"}
};

const Triple kOrder212[] = {
	{"NAVG", "std ", "appl"}, {"dcmp", "IV31", "intl"}, {"dcmp", "IV32", "intl"}, {"dcmp", "cvid", "appl"}, {"dcmp", "iv31", "intl"},
	{"dcmp", "iv32", "intl"}, {"dcmp", "jpeg", "appl"}, {"dcmp", "raw ", "appl"}, {"dcmp", "rle ", "appl"}, {"dcmp", "rpza", "appl"},
	{"dcmp", "smc ", "appl"}, {"dhlr", "hndl", "appl"}, {"play", "STpn", "jkd "}, {"play", "std ", "appl"}, {"play", "stna", "appl"}
};

inline OSType tagOrZero(const char *s) {
	return s ? tag(s) : 0;
}

// the hook of a test: every component is a recording one that the manager owns
inline ComponentID recordingHook(ComponentManager &manager, const BuiltinComponent &component, void *context) {
	Common::Array<BuiltinKind> *kinds = static_cast<Common::Array<BuiltinKind> *>(context);
	if (kinds)
		kinds->push_back(component.kind);

	return registerBuiltinComponent(manager, component, new RecordingComponent, kRegisterOwned);
}

inline ComponentID refusingHook(ComponentManager &manager, const BuiltinComponent &component, void *context) {
	return 0;
}

inline BuiltinHooks allRecording(Common::Array<BuiltinKind> *kinds) {
	BuiltinHooks hooks;
	hooks.context = kinds;
	for (int i = 0; i < kBuiltinKindCount; ++i)
		hooks.hooks[i] = recordingHook;

	return hooks;
}

inline Common::Array<ComponentDescription> describeAll(const ComponentManager &manager, const ComponentDescription &criteria) {
	Common::Array<ComponentDescription> found;
	for (ComponentID id = manager.findNext(0, criteria); id != 0; id = manager.findNext(id, criteria)) {
		ComponentDescription description;
		ComponentInfo info;
		manager.describe(id, description, info);
		found.push_back(description);
	}

	return found;
}


inline void checkOrder(Version version, const Triple *expected, uint count) {
	ComponentManager *m = createManager(version);
	Common::Array<BuiltinKind> kinds;
	TS_ASSERT_EQUALS(registerBuiltinComponents(*m, version, allRecording(&kinds)), count);

	Common::Array<ComponentDescription> found = describeAll(*m, ComponentDescription());
	TS_ASSERT_EQUALS(found.size(), count);
	for (uint i = 0; i < count && i < found.size(); ++i) {
		TS_ASSERT_EQUALS(found[i].type, tag(expected[i].type));
		TS_ASSERT_EQUALS(found[i].subType, tagOrZero(expected[i].subType));
		TS_ASSERT_EQUALS(found[i].manufacturer, tag(expected[i].manufacturer));
	}

	delete m;
}

} // End of namespace QuickTimeTestComponent

class QuickTimeComponentBuiltinTestSuite : public CxxTest::TestSuite {
public:
	void test_enumeration_of_release_1_1() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		checkOrder(kVersion1_1, kOrder11, sizeof(kOrder11) / sizeof(kOrder11[0]));
	}

	void test_enumeration_of_release_2_01() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		checkOrder(kVersion2_01, kOrder201, sizeof(kOrder201) / sizeof(kOrder201[0]));
	}

	void test_enumeration_of_release_2_12() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		checkOrder(kVersion2_12, kOrder212, sizeof(kOrder212) / sizeof(kOrder212[0]));
	}

	void test_the_hooks_are_called_in_the_order_of_the_original() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		Common::Array<BuiltinComponent> list;
		listBuiltinComponents(kVersion2_12, list);
		const BuiltinKind expected212[] = {kBuiltinJpeg, kBuiltinRle, kBuiltinIndeo3, kBuiltinIndeo3, kBuiltinIndeo3, kBuiltinIndeo3, kBuiltinSmc,
			kBuiltinRaw, kBuiltinCinepak, kBuiltinRpza, kBuiltinDataHandler, kBuiltinQtvrPanorama, kBuiltinQtvrObject, kBuiltinNavigation, kBuiltinMovieController};
		TS_ASSERT_EQUALS(list.size(), sizeof(expected212) / sizeof(expected212[0]));
		for (uint i = 0; i < list.size(); ++i)
			TS_ASSERT_EQUALS(list[i].kind, expected212[i]);

		// 1.1 registers a controller and no data handler; QuickTime VR needs 2.12; the YVU9 codec
		// and RT21 stop at 2.01
		listBuiltinComponents(kVersion1_1, list);
		const BuiltinKind expected11[] = {kBuiltinJpeg, kBuiltinRle, kBuiltinRt21, kBuiltinIndeo3, kBuiltinIndeo3, kBuiltinIndeo3, kBuiltinIndeo3,
			kBuiltinSmc, kBuiltinRaw, kBuiltinCinepak, kBuiltinRpza, kBuiltinIndeoYvu9, kBuiltinMovieController};
		TS_ASSERT_EQUALS(list.size(), sizeof(expected11) / sizeof(expected11[0]));
		for (uint i = 0; i < list.size(); ++i)
			TS_ASSERT_EQUALS(list[i].kind, expected11[i]);

		listBuiltinComponents(kVersion2_01, list);
		const BuiltinKind expected201[] = {kBuiltinJpeg, kBuiltinRle, kBuiltinRt21, kBuiltinIndeo3, kBuiltinIndeo3, kBuiltinIndeo3, kBuiltinIndeo3,
			kBuiltinSmc, kBuiltinRaw, kBuiltinCinepak, kBuiltinRpza, kBuiltinIndeoYvu9, kBuiltinDataHandler, kBuiltinNavigation, kBuiltinMovieController};
		TS_ASSERT_EQUALS(list.size(), sizeof(expected201) / sizeof(expected201[0]));
		for (uint i = 0; i < list.size(); ++i)
			TS_ASSERT_EQUALS(list[i].kind, expected201[i]);
	}

	void test_the_hook_of_each_kind_sees_the_components_of_the_kind() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		Common::Array<BuiltinKind> kinds;
		registerBuiltinComponents(*m, kVersion2_12, allRecording(&kinds));
		uint indeo = 0;
		for (uint i = 0; i < kinds.size(); ++i)
			indeo += kinds[i] == kBuiltinIndeo3 ? 1 : 0;

		TS_ASSERT_EQUALS(indeo, 4u); // the Indeo 3 module registers four components
		delete m;
	}

	void test_a_kind_without_a_hook_is_not_registered() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		BuiltinHooks hooks;
		hooks.hooks[kBuiltinCinepak] = refusingHook;
		hooks.hooks[kBuiltinRpza] = recordingHook;

		TS_ASSERT_EQUALS(registerBuiltinComponents(*m, kVersion2_12, hooks), 1u); // the refused one does not count
		TS_ASSERT_EQUALS(m->count(ComponentDescription()), 1u);
		TS_ASSERT(m->exists(ComponentDescription(tag("dcmp"), tag("rpza"), tag("appl"))));
		delete m;
	}

	void test_the_modern_releases_register_nothing_here() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		const Version modern[] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint i = 0; i < 3; ++i) {
			ComponentManager *m = createManager(modern[i]);
			Common::Array<BuiltinComponent> list;
			listBuiltinComponents(modern[i], list);
			TS_ASSERT_EQUALS(list.size(), 0u);
			TS_ASSERT_EQUALS(registerBuiltinComponents(*m, modern[i], allRecording(nullptr)), 0u);
			delete m;
		}
	}

	void test_counts_and_sequences_of_ten_criteria() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		const Version releases[] = {kVersion1_1, kVersion2_01, kVersion2_12};
		// expected counts: all, dcmp, cvid, iv31, dhlr, play, NAVG, manufacturer intl, manufacturer
		// appl, flag 0x10 set
		const uint expected[3][10] = {
			{13, 12, 1, 1, 0, 1, 0, 5, 8, 9},
			{15, 12, 1, 1, 1, 1, 1, 5, 10, 9},
			{15, 10, 1, 1, 1, 3, 1, 4, 10, 10}
		};

		for (uint r = 0; r < 3; ++r) {
			ComponentManager *m = createManager(releases[r]);
			registerBuiltinComponents(*m, releases[r], allRecording(nullptr));
			TS_ASSERT_EQUALS(m->count(ComponentDescription()), expected[r][0]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("dcmp"), 0, 0)), expected[r][1]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("dcmp"), tag("cvid"), 0)), expected[r][2]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(0, tag("iv31"), 0)), expected[r][3]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("dhlr"), 0, 0)), expected[r][4]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("play"), 0, 0)), expected[r][5]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("NAVG"), 0, 0)), expected[r][6]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(0, 0, tag("intl"))), expected[r][7]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(0, 0, tag("appl"))), expected[r][8]);
			TS_ASSERT_EQUALS(m->count(ComponentDescription(0, 0, 0, 0x10, 0x10)), expected[r][9]);
			delete m;
		}
	}

	void test_the_flags_of_the_descriptors_follow_the_release() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		struct Case {
			Version version;
			const char *subType;
			uint32 flags;
		};
		const Case cases[] = {
			{kVersion1_1, "jpeg", 0}, {kVersion2_01, "jpeg", 0}, {kVersion2_12, "jpeg", 0x10},
			{kVersion1_1, "raw ", 0}, {kVersion2_01, "raw ", 0}, {kVersion2_12, "raw ", 0x1C},
			{kVersion1_1, "cvid", 0x0C5C}, {kVersion2_01, "cvid", 0x0C5C}, {kVersion2_12, "cvid", 0x2C5C},
			{kVersion2_12, "rpza", 0x0C5C}, {kVersion1_1, "YVU9", 0x0C5C}
		};

		for (uint i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
			ComponentManager *m = createManager(cases[i].version);
			registerBuiltinComponents(*m, cases[i].version, allRecording(nullptr));
			Common::Array<ComponentDescription> found = describeAll(*m, ComponentDescription(tag("dcmp"), tag(cases[i].subType), 0));
			TS_ASSERT_EQUALS(found.size(), 1u);
			if (found.size() == 1)
				TS_ASSERT_EQUALS(found[0].flags, cases[i].flags);
			delete m;
		}
	}

	void test_component_versions_and_names() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		struct Case {
			Version version;
			const char *type;
			const char *subType;
			uint32 componentVersion;
			const char *name;
		};
		const Case cases[] = {
			{kVersion1_1, "dcmp", "cvid", 0x0110, "Apple Cinepak"},
			{kVersion2_01, "dcmp", "cvid", 0x2001, "Apple Cinepak"},
			{kVersion2_12, "dcmp", "cvid", 0x2102, "Apple Cinepak"},
			{kVersion1_1, "dcmp", "iv32", 0x3204, "Intel Indeo R3.2"},
			{kVersion2_12, "dcmp", "iv32", 0x3206, "Intel Indeo R3.2"},
			{kVersion2_01, "dcmp", "YVU9", 0x1101, "Intel Indeo Raw"},
			{kVersion2_01, "dhlr", "hndl", 0x2001, "Handle data hdlr"},
			{kVersion2_12, "dhlr", "hndl", 0x2102, "Handle data hdlr"},
			{kVersion2_12, "play", "STpn", 0x1003, "Apple QTVR Pano"},
			{kVersion2_12, "play", "stna", 0x1003, "Apple QTVR Obj"},
			{kVersion2_12, "NAVG", "std ", 0x2102, "NAVGstd appl"},
			{kVersion2_12, "play", "std ", 0x2102, "Apple MC32"},
			{kVersion2_01, "play", "std ", 0x2001, "Apple MC"},
			{kVersion1_1, "dcmp", "rt21", 0x0110, "Apple Route21"}
		};

		for (uint i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
			ComponentManager *m = createManager(cases[i].version);
			registerBuiltinComponents(*m, cases[i].version, allRecording(nullptr));
			ComponentID id = m->findNext(0, ComponentDescription(tag(cases[i].type), tag(cases[i].subType), 0));
			TS_ASSERT(id != 0);

			ComponentDescription description;
			ComponentInfo info;
			TS_ASSERT(m->describe(id, description, info));
			TS_ASSERT_EQUALS(info.version, cases[i].componentVersion);
			TS_ASSERT_EQUALS(info.name, cases[i].name);

			ComponentInstance *instance = m->open(id);
			TS_ASSERT(instance != nullptr);
			TS_ASSERT_EQUALS(m->version(instance), (ComponentResult)cases[i].componentVersion);
			m->close(instance);
			delete m;
		}
	}

	void test_the_standard_controller_of_each_release() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// 1.1 registers the wildcard subtype, 2.01 and 2.12 the standard one
		ComponentManager *m = createManager(kVersion1_1);
		registerBuiltinComponents(*m, kVersion1_1, allRecording(nullptr));
		TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("play"), tag("std "), 0)), 0u);
		TS_ASSERT(m->openDefault(tag("play"), 0) != nullptr);
		delete m;

		m = createManager(kVersion2_12);
		registerBuiltinComponents(*m, kVersion2_12, allRecording(nullptr));
		TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("play"), tag("std "), 0)), 1u);
		TS_ASSERT(m->openDefault(tag("play"), tag("std ")) != nullptr);
		delete m;
	}

	void test_a_game_component_registers_next_to_the_built_in_set() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		registerBuiltinComponents(*m, kVersion2_12, allRecording(nullptr));
		RecordingComponent game;

		ComponentID id = m->registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("BROD")), ComponentInfo(), &game);
		TS_ASSERT(id != 0);
		TS_ASSERT_EQUALS(m->count(ComponentDescription(tag("dcmp"), tag("cvid"), 0)), 2u);
		// 'BROD' sorts before 'appl': the game's decoder is the first Cinepak
		TS_ASSERT_EQUALS(m->findNext(0, ComponentDescription(tag("dcmp"), tag("cvid"), 0)), id);
		TS_ASSERT_EQUALS(m->count(ComponentDescription()), 16u);
		delete m;
	}

	void test_the_registration_helper_describes_the_component() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentManager *m = createManager(kVersion2_12);
		RecordingComponent component;
		Common::Array<BuiltinComponent> list;
		listBuiltinComponents(kVersion2_12, list);

		ComponentID id = registerBuiltinComponent(*m, list[0], &component);
		ComponentDescription description;
		ComponentInfo info;
		TS_ASSERT(m->describe(id, description, info));
		TS_ASSERT_EQUALS(description.type, list[0].description.type);
		TS_ASSERT_EQUALS(description.subType, list[0].description.subType);
		TS_ASSERT_EQUALS(info.name, list[0].name);
		TS_ASSERT_EQUALS(info.version, list[0].version);
		delete m;
	}
};
