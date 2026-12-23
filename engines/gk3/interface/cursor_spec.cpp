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

#include "gk3/gk3.h"
#include "gk3/anim/anim_sequence.h"
#include "gk3/anim/strip_sequence.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config_file.h"
#include "gk3/config/static_config.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CursorSpec::CursorSpec() : _sequence(nullptr), _hotSpot(0, 0), _allowFading(false) {
}

CursorSpec::CursorSpec(const char *name) : _name(name), _sequence(nullptr), _hotSpot(0, 0), _allowFading(false) {
	Common::String fileName = _name + ".cur";
	ConfigFile config(fileName.c_str(), _name.c_str());
	if (config.load(true)) {
		delete _sequence;
		_sequence = AnimSequence::createFromData(&config);

		Common::String hotSpot = config.getString("Hotspot", "");
		if (!hotSpot.empty()) {
			if (Gk3Engine::stringsEqualIgnoreCase(hotSpot.c_str(), "Center")) {
				Point size;

				_sequence->getCelSize(&size, 0);
				_hotSpot.x = size.x / 2;
				_hotSpot.y = size.y / 2;
			} else {
				StringTokenizer tokenizer(",", hotSpot.c_str(), false);
				bool ok;
				int32 value;

				tokenizer.getInt(&value, &ok);
				_hotSpot.x = value;
				tokenizer.getInt(&value, &ok);
				_hotSpot.y = value;
			}
		}

		StaticConfig *staticConfig = g_engine->getApp()->getStaticConfig();
		uint32 *cookie = g_engine->getCursorSpecAllowFadingCookie();

		staticConfig->setSectionIfStale(*cookie, "Cursor");

		bool globalFading = staticConfig->getBool(cookie, "Global Fading", false);

		_allowFading = config.getBool("Allow Fading", globalFading);
	} else {
		delete _sequence;
		_sequence = new StripSequence(name, 1, 15);
	}
}

CursorSpec::CursorSpec(int dynamicCtor) : _sequence(nullptr), _hotSpot(0, 0), _allowFading(false) {
}

CursorSpec::~CursorSpec() {
	delete _sequence;
}

CursorSpec &CursorSpec::operator=(const CursorSpec &other) {
	if (this != &other) {
		AnimSequence *clone = nullptr;

		if (other._sequence)
			clone = other._sequence->clone();

		delete _sequence;
		_sequence = clone;
		_hotSpot.x = other._hotSpot.x;
		_hotSpot.y = other._hotSpot.y;
		_allowFading = other._allowFading;
	}

	return *this;
}

CursorSpec *CursorSpec::createInstance() {
	return new CursorSpec(0);
}

void CursorSpec::serializeFieldsCallback(CursorSpec *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CursorSpec::serializeStatics(Persist *persist) {
	void *value = nullptr;

	Persist::persistTransientPtr(persist, "sAllowFading", &value);

	if (!persist->isSaving())
		*g_engine->getCursorSpecAllowFadingCookie() = 0;
}

void CursorSpec::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistString(persist, "mName", &_name);
	persist->persistInstanceReference("mSequence", (void **)&_sequence, ClassInfo::findByName("AnimSequence"));
	Persist::persistPointWithDefault(persist, "mHotSpot", &_hotSpot.x);
	Persist::persistBool(persist, "mAllowFading", &_allowFading, &defaultFalse);
}

} // End of namespace Gk3
