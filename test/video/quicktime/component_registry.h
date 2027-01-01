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

#include "video/quicktime/component/registry.h"

#include "test/video/quicktime/component_helpers.h"

namespace QuickTimeTestComponent {

using namespace QuickTime;

inline RegistryPolicy registryPolicyLegacy(bool exact) {
	RegistryPolicy policy;
	policy.signedKeys = true;
	policy.exactMatch = exact;
	return policy;
}

inline RegistryPolicy registryPolicyModern() {
	RegistryPolicy policy;
	policy.signedKeys = false;
	policy.exactMatch = false;
	return policy;
}

inline ComponentEntry *addEntry(ComponentRegistry &registry, RecordingComponent &component, const char *type, const char *subType, const char *manufacturer,
		uint32 flags = 0, uint32 registerFlags = 0, ComponentEntry **exact = nullptr) {
	ComponentDescription description(tag(type), tag(subType), tag(manufacturer), flags);
	return registry.add(description, ComponentInfo(), &component, registerFlags, exact);
}

inline Common::Array<ComponentID> idsOf(const ComponentRegistry &registry, const ComponentDescription &criteria) {
	Common::Array<ComponentID> ids;
	for (const ComponentEntry *entry = registry.findNext(0, criteria); entry; entry = registry.findNext(entry->id, criteria))
		ids.push_back(entry->id);
	return ids;
}

// a deterministic sequence for the randomized check
class Lcg {
public:
	explicit Lcg(uint32 seed) : _state(seed) {}

	// a number in [0, max]
	uint32 next(uint32 max) {
		_state = _state * 1664525u + 1013904223u;
		return (_state >> 8) % (max + 1);
	}

private:
	uint32 _state;
};

// the registry as the original kept it: a singly linked list, with the scan of the insertion
// position written the way each flavour wrote it
struct ModelEntry {
	uint32 id;
	uint32 type;
	uint32 subType;
	uint32 manufacturer;
	ModelEntry *next;

	ModelEntry() : id(0), type(0), subType(0), manufacturer(0), next(nullptr) {}
};

class ModelList {
public:
	ModelList(bool legacy, bool exact) : _legacy(legacy), _exact(exact), _head(nullptr) {}

	~ModelList() {
		while (_head) {
			ModelEntry *next = _head->next;
			delete _head;
			_head = next;
		}
	}

	ModelEntry *head() const { return _head; }

	// the legacy scan: stop at the first entry that is not smaller; an equal entry is the answer
	// itself for the releases that report it
	ModelEntry *findInsertPosition(uint32 type, uint32 subType, uint32 manufacturer) const {
		ModelEntry *result = nullptr;
		for (ModelEntry *entry = _head; entry; entry = entry->next) {
			int order = compare(entry, type, subType, manufacturer);
			if (order > 0)
				break;

			if (order == 0) {
				if (_exact)
					result = entry;
				break;
			}

			result = entry;
		}
		return result;
	}

	// the modern scan: the new entry goes in front of the first entry that is not smaller
	ModelEntry *findPreviousModern(uint32 type, uint32 subType, uint32 manufacturer) const {
		ModelEntry *previous = nullptr;
		for (ModelEntry *cursor = _head; cursor; cursor = cursor->next) {
			if (type <= cursor->type) {
				if (type != cursor->type)
					break;

				if (subType <= cursor->subType && (subType != cursor->subType || cursor->manufacturer >= manufacturer))
					break;
			}
			previous = cursor;
		}
		return previous;
	}

	ModelEntry *position(uint32 type, uint32 subType, uint32 manufacturer) const {
		return _legacy ? findInsertPosition(type, subType, manufacturer) : findPreviousModern(type, subType, manufacturer);
	}

	void link(ModelEntry *entry, ModelEntry *after) {
		if (after) {
			entry->next = after->next;
			after->next = entry;
		} else {
			entry->next = _head;
			_head = entry;
		}
	}

	ModelEntry *add(uint32 id, uint32 type, uint32 subType, uint32 manufacturer, bool noDefault) {
		ModelEntry *entry = new ModelEntry;
		entry->id = id;
		entry->type = type;
		entry->subType = subType;
		entry->manufacturer = manufacturer;
		link(entry, position(type + (noDefault ? 1 : 0), subType, manufacturer));
		return entry;
	}

	void detach(ModelEntry *entry) {
		ModelEntry *previous = nullptr;
		for (ModelEntry *cursor = _head; cursor != entry; cursor = cursor->next)
			previous = cursor;

		if (previous)
			previous->next = entry->next;
		else
			_head = entry->next;
	}

	void drop(ModelEntry *entry) {
		detach(entry);
		delete entry;
	}

	void setDefault(ModelEntry *entry, uint16 flags) {
		detach(entry);
		link(entry, position(entry->type, (flags & 4) != 0 ? 0 : entry->subType, (flags & 2) != 0 ? 0 : entry->manufacturer));
	}

	ModelEntry *find(uint32 id) const {
		for (ModelEntry *entry = _head; entry; entry = entry->next) {
			if (entry->id == id)
				return entry;
		}
		return nullptr;
	}

private:
	int compare(const ModelEntry *entry, uint32 type, uint32 subType, uint32 manufacturer) const {
		if (entry->type != type)
			return less(entry->type, type);
		if (entry->subType != subType)
			return less(entry->subType, subType);
		if (entry->manufacturer != manufacturer)
			return less(entry->manufacturer, manufacturer);
		return 0;
	}

	static int less(uint32 a, uint32 b) {
		return (int32)a < (int32)b ? -1 : 1;
	}

	bool _legacy;
	bool _exact;
	ModelEntry *_head;
};

} // End of namespace QuickTimeTestComponent

class QuickTimeComponentRegistryTestSuite : public CxxTest::TestSuite {
public:
	void test_walks_in_type_subtype_manufacturer_order() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *cvidApple = addEntry(registry, c, "dcmp", "cvid", "appl");
		ComponentEntry *rpza = addEntry(registry, c, "dcmp", "rpza", "appl");
		ComponentEntry *handler = addEntry(registry, c, "dhlr", "hndl", "appl");
		ComponentEntry *cvidBrod = addEntry(registry, c, "dcmp", "cvid", "BROD");
		ComponentEntry *clock = addEntry(registry, c, "clok", "tick", "appl");

		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids.size(), 5u);
		TS_ASSERT_EQUALS(ids[0], clock->id);    // clok < dcmp < dhlr
		TS_ASSERT_EQUALS(ids[1], cvidBrod->id); // 'BROD' (0x42...) < 'appl' (0x61...)
		TS_ASSERT_EQUALS(ids[2], cvidApple->id);
		TS_ASSERT_EQUALS(ids[3], rpza->id);     // 'cvid' < 'rpza'
		TS_ASSERT_EQUALS(ids[4], handler->id);
	}

	void test_signed_keys_sort_high_bit_first() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry legacy(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *plain = addEntry(legacy, c, "dcmp", "cvid", "appl");
		ComponentDescription high(tag("dcmp"), tag("cvid"), 0x80000001u);
		ComponentEntry *highManufacturer = legacy.add(high, ComponentInfo(), &c, 0, nullptr);

		Common::Array<ComponentID> ids = idsOf(legacy, ComponentDescription());
		TS_ASSERT_EQUALS(ids.size(), 2u);
		TS_ASSERT_EQUALS(ids[0], highManufacturer->id); // negative as a signed number
		TS_ASSERT_EQUALS(ids[1], plain->id);

		ComponentRegistry modern(registryPolicyModern());
		plain = addEntry(modern, c, "dcmp", "cvid", "appl");
		highManufacturer = modern.add(high, ComponentInfo(), &c, 0, nullptr);
		ids = idsOf(modern, ComponentDescription());
		TS_ASSERT_EQUALS(ids[0], plain->id);            // large as an unsigned number
		TS_ASSERT_EQUALS(ids[1], highManufacturer->id);
	}

	void test_signed_keys_apply_to_type_and_subtype() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *ascii = addEntry(registry, c, "play", "std ", "appl");
		ComponentEntry *highType = registry.add(ComponentDescription(0xA5000000u, 1, 1), ComponentInfo(), &c, 0, nullptr);
		ComponentEntry *highSub = registry.add(ComponentDescription(tag("play"), 0xFF000000u, 1), ComponentInfo(), &c, 0, nullptr);

		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids[0], highType->id);
		TS_ASSERT_EQUALS(ids[1], highSub->id);
		TS_ASSERT_EQUALS(ids[2], ascii->id);
	}

	void test_zero_fields_are_wildcards() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		addEntry(registry, c, "dcmp", "cvid", "appl");
		addEntry(registry, c, "dcmp", "rpza", "appl");
		addEntry(registry, c, "dcmp", "cvid", "BROD");
		addEntry(registry, c, "dhlr", "hndl", "appl");

		TS_ASSERT_EQUALS(registry.count(ComponentDescription()), 4u);
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(tag("dcmp"), 0, 0)), 3u);
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(tag("dcmp"), tag("cvid"), 0)), 2u);
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(tag("dcmp"), tag("cvid"), tag("BROD"))), 1u);
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(0, 0, tag("appl"))), 3u);
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(0, tag("hndl"), 0)), 1u);
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(tag("dcmp"), tag("zzzz"), 0)), 0u);
	}

	void test_flags_match_under_the_mask() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *withBit = addEntry(registry, c, "dcmp", "cvid", "appl", 0x0C5C);
		ComponentEntry *withoutBit = addEntry(registry, c, "dcmp", "cvid", "BROD", 0x0C4C);

		// mask 0 ignores the flags
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(0, 0, 0, 0x10, 0)), 2u);
		// only the entries that have bit 0x10 set
		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription(0, 0, 0, 0x10, 0x10));
		TS_ASSERT_EQUALS(ids.size(), 1u);
		TS_ASSERT_EQUALS(ids[0], withBit->id);
		// only the entries that have it clear
		ids = idsOf(registry, ComponentDescription(0, 0, 0, 0, 0x10));
		TS_ASSERT_EQUALS(ids.size(), 1u);
		TS_ASSERT_EQUALS(ids[0], withoutBit->id);
		// bits outside the mask do not count
		TS_ASSERT_EQUALS(registry.count(ComponentDescription(0, 0, 0, 0x0C5C, 0x0C40)), 2u);
	}

	void test_captured_entries_are_skipped() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *first = addEntry(registry, c, "dcmp", "cvid", "BROD");
		ComponentEntry *second = addEntry(registry, c, "dcmp", "cvid", "appl");

		first->captured = true;
		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription(tag("dcmp"), tag("cvid"), 0));
		TS_ASSERT_EQUALS(ids.size(), 1u);
		TS_ASSERT_EQUALS(ids[0], second->id);
		TS_ASSERT_EQUALS(registry.count(ComponentDescription()), 1u);
		// the entry is still there for whoever has its id
		TS_ASSERT(registry.find(first->id) == first);

		first->captured = false;
		TS_ASSERT_EQUALS(registry.count(ComponentDescription()), 2u);
	}

	void test_find_next_starts_over_for_an_unknown_previous() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *first = addEntry(registry, c, "dcmp", "cvid", "BROD");
		ComponentEntry *second = addEntry(registry, c, "dcmp", "cvid", "appl");
		ComponentDescription any;

		TS_ASSERT(registry.findNext(0, any) == first);
		TS_ASSERT(registry.findNext(first->id, any) == second);
		TS_ASSERT(registry.findNext(second->id, any) == nullptr);
		// an id that names no component behaves like 0
		TS_ASSERT(registry.findNext(0x7FFFFFFFu, any) == first);
	}

	void test_equal_key_goes_in_front_without_exact_match() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *exact = reinterpret_cast<ComponentEntry *>(1);
		ComponentEntry *a = addEntry(registry, c, "dcmp", "cvid", "appl", 0, 0, &exact);
		TS_ASSERT(exact == nullptr);
		ComponentEntry *b = addEntry(registry, c, "dcmp", "cvid", "appl", 0, 0, &exact);
		TS_ASSERT(exact == nullptr);
		ComponentEntry *d = addEntry(registry, c, "dcmp", "cvid", "appl", 0, 0, &exact);
		TS_ASSERT(exact == nullptr);

		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids.size(), 3u);
		TS_ASSERT_EQUALS(ids[0], d->id); // the newest first
		TS_ASSERT_EQUALS(ids[1], b->id);
		TS_ASSERT_EQUALS(ids[2], a->id);
	}

	void test_equal_key_goes_behind_the_first_equal_with_exact_match() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(true));
		RecordingComponent c;
		ComponentEntry *exact = nullptr;
		ComponentEntry *a = addEntry(registry, c, "dcmp", "cvid", "appl", 0, 0, &exact);
		TS_ASSERT(exact == nullptr);
		ComponentEntry *b = addEntry(registry, c, "dcmp", "cvid", "appl", 0, 0, &exact);
		TS_ASSERT(exact == a);
		ComponentEntry *d = addEntry(registry, c, "dcmp", "cvid", "appl", 0, 0, &exact);
		TS_ASSERT(exact == a);

		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids.size(), 3u);
		TS_ASSERT_EQUALS(ids[0], a->id); // behind the first equal one, in front of the others
		TS_ASSERT_EQUALS(ids[1], d->id);
		TS_ASSERT_EQUALS(ids[2], b->id);
	}

	void test_unequal_keys_are_not_reported_as_exact() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(true));
		RecordingComponent c;
		ComponentEntry *exact = reinterpret_cast<ComponentEntry *>(1);
		addEntry(registry, c, "dcmp", "cvid", "appl", 0, 0, &exact);
		addEntry(registry, c, "dcmp", "cvid", "BROD", 0, 0, &exact);
		TS_ASSERT(exact == nullptr);
		addEntry(registry, c, "dcmp", "rpza", "appl", 0, 0, &exact);
		TS_ASSERT(exact == nullptr);
	}

	void test_no_default_registers_behind_the_whole_type() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *first = addEntry(registry, c, "play", "std ", "appl");
		ComponentEntry *last = addEntry(registry, c, "play", "stna", "appl");
		ComponentEntry *other = addEntry(registry, c, "plbz", "aaaa", "appl");

		// 'play' < 'plaz' < 'plbz': the key of a no-default component is the type plus one
		ComponentEntry *noDefault = addEntry(registry, c, "play", "STpn", "appl", 0, kRegisterNoDefault);
		ComponentEntry *plain = addEntry(registry, c, "play", "STpn", "appl");

		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids.size(), 5u);
		TS_ASSERT_EQUALS(ids[0], plain->id);
		TS_ASSERT_EQUALS(ids[1], first->id);
		TS_ASSERT_EQUALS(ids[2], last->id);
		TS_ASSERT_EQUALS(ids[3], noDefault->id);
		TS_ASSERT_EQUALS(ids[4], other->id);
	}

	void test_set_default_moves_to_the_front_of_its_group() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *a = addEntry(registry, c, "dcmp", "cvid", "BROD");
		ComponentEntry *b = addEntry(registry, c, "dcmp", "cvid", "appl");
		ComponentEntry *d = addEntry(registry, c, "dcmp", "rpza", "appl");

		// any manufacturer: in front of the components of its type and subtype
		registry.moveToDefault(b, kDefaultComponentAnyManufacturer);
		Common::Array<ComponentID> ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids[0], b->id);
		TS_ASSERT_EQUALS(ids[1], a->id);
		TS_ASSERT_EQUALS(ids[2], d->id);

		// any subtype and any manufacturer: in front of the whole type
		registry.moveToDefault(d, kDefaultComponentAnySubType | kDefaultComponentAnyManufacturer);
		ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids[0], d->id);
		TS_ASSERT_EQUALS(ids[1], b->id);
		TS_ASSERT_EQUALS(ids[2], a->id);

		// the same descriptor: the scan stops at the first entry that sorts after the key, which is
		// the one that was moved to the front
		registry.moveToDefault(b, kDefaultComponentIdentical);
		ids = idsOf(registry, ComponentDescription());
		TS_ASSERT_EQUALS(ids[0], b->id);
		TS_ASSERT_EQUALS(ids[1], d->id);
		TS_ASSERT_EQUALS(ids[2], a->id);
	}

	void test_set_default_keeps_the_id_and_the_entry() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *a = addEntry(registry, c, "play", "STpn", "appl");
		ComponentEntry *b = addEntry(registry, c, "play", "std ", "appl");
		ComponentID id = b->id;

		registry.moveToDefault(b, kDefaultComponentAnySubType | kDefaultComponentAnyManufacturer);
		TS_ASSERT(registry.find(id) == b);
		TS_ASSERT_EQUALS(registry.size(), 2u);
		TS_ASSERT(registry.findNext(0, ComponentDescription(tag("play"), 0, 0)) == b);
		TS_ASSERT(registry.findNext(b->id, ComponentDescription(tag("play"), 0, 0)) == a);
	}

	void test_set_default_with_cleared_subtype_respects_the_signed_order() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		// a negative subtype sorts before a cleared one: the default of the type goes behind it
		ComponentEntry *negative = registry.add(ComponentDescription(tag("play"), 0x80000001u, 1), ComponentInfo(), &c, 0, nullptr);
		ComponentEntry *positive = addEntry(registry, c, "play", "STpn", "appl");

		registry.moveToDefault(positive, kDefaultComponentAnySubType | kDefaultComponentAnyManufacturer);
		TS_ASSERT(registry.at(0) == negative);
		TS_ASSERT(registry.at(1) == positive);

		ComponentRegistry modern(registryPolicyModern());
		negative = modern.add(ComponentDescription(tag("play"), 0x80000001u, 1), ComponentInfo(), &c, 0, nullptr);
		positive = addEntry(modern, c, "play", "STpn", "appl");
		modern.moveToDefault(positive, kDefaultComponentAnySubType | kDefaultComponentAnyManufacturer);
		TS_ASSERT(modern.at(0) == positive);
		TS_ASSERT(modern.at(1) == negative);
	}

	void test_random_operations_follow_the_scan_of_the_original() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// the legacy releases scan with signed compares (the exact match answers the equal entry),
		// the modern one with unsigned ones
		const bool legacy[3] = {true, true, false};
		const bool exact[3] = {false, true, false};
		const uint32 types[3] = {tag("dcmp"), tag("play"), 0xA5000000u};
		const uint32 subTypes[4] = {1, tag("cvid"), tag("rpza"), 0x80000010u};
		const uint32 manufacturers[4] = {1, tag("appl"), tag("BROD"), 0xFF000000u};

		for (int policy = 0; policy < 3; ++policy) {
			Lcg source(20261226);
			RegistryPolicy registryPolicy;
			registryPolicy.signedKeys = legacy[policy];
			registryPolicy.exactMatch = exact[policy];
			ComponentRegistry registry(registryPolicy);
			ModelList model(legacy[policy], exact[policy]);
			RecordingComponent component;

			for (int step = 0; step < 400; ++step) {
				uint operation = source.next(9);
				uint32 type = types[source.next(2)];
				uint32 subType = subTypes[source.next(3)];
				uint32 manufacturer = manufacturers[source.next(3)];

				if (operation < 5 || registry.size() == 0) {
					bool noDefault = source.next(5) == 0;
					ComponentEntry *added = registry.add(ComponentDescription(type, subType, manufacturer), ComponentInfo(), &component,
						noDefault ? kRegisterNoDefault : 0, nullptr);
					model.add(added->id, type, subType, manufacturer, noDefault);
				} else if (operation < 7) {
					ComponentEntry *entry = registry.at(source.next(registry.size() - 1));
					model.drop(model.find(entry->id));
					registry.remove(entry);
				} else {
					ComponentEntry *entry = registry.at(source.next(registry.size() - 1));
					uint16 flags = source.next(7);
					model.setDefault(model.find(entry->id), flags);
					registry.moveToDefault(entry, flags);
				}

				uint index = 0;
				for (ModelEntry *expected = model.head(); expected; expected = expected->next, ++index) {
					TS_ASSERT(index < registry.size());
					if (index >= registry.size() || registry.at(index)->id != expected->id) {
						TS_FAIL("the order of the registry differs from the scan of the original");
						return;
					}
				}
				TS_ASSERT_EQUALS(index, registry.size());
			}
		}
	}

	void test_ids_are_unique_and_not_reused() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *a = addEntry(registry, c, "dcmp", "cvid", "appl");
		ComponentID first = a->id;
		TS_ASSERT(first != 0);
		registry.remove(a);
		TS_ASSERT(registry.find(first) == nullptr);
		ComponentEntry *b = addEntry(registry, c, "dcmp", "cvid", "appl");
		TS_ASSERT(b->id != first);
		TS_ASSERT(registry.find(0) == nullptr);
	}

	void test_registered_description_has_no_flags_mask() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		ComponentRegistry registry(registryPolicyLegacy(false));
		RecordingComponent c;
		ComponentEntry *entry = registry.add(ComponentDescription(1, 2, 3, 0x10, 0xFF), ComponentInfo(), &c, 0, nullptr);
		TS_ASSERT_EQUALS(entry->description.flagsMask, 0u);
		TS_ASSERT_EQUALS(entry->description.flags, 0x10u);
	}
};
