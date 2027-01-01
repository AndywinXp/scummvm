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

#include "video/quicktime/vr/hotspots.h"

namespace QuickTimeVr {

static const uint32 kEnableOne = 0;
static const uint32 kEnableType = 1;
static const uint32 kEnableAll = 2;

void HotSpotEnables::reset() {
	_disabledByDefault = false;
	_ids.clear();
	_types.clear();
}

void HotSpotEnables::set(uint32 kind, uint32 value, QuickTime::OSType type, bool enable) {
	switch (kind) {
	case kEnableAll:
		_disabledByDefault = !enable;
		_ids.clear();
		_types.clear();
		break;
	case kEnableType:
		setByType(value, enable);
		break;
	case kEnableOne:
		setById(value, type, enable);
		break;
	default:
		break;
	}
}

void HotSpotEnables::setById(uint32 id, QuickTime::OSType type, bool enable) {
	for (uint i = 0; i < _ids.size(); i++) {
		if (_ids[i].id == id) {
			_ids[i].enabled = enable;
			return;
		}
	}

	IdEntry entry;
	entry.id = id;
	entry.type = type;
	entry.enabled = enable;
	_ids.push_back(entry);
}

void HotSpotEnables::setByType(QuickTime::OSType type, bool enable) {
	bool found = false;

	for (uint i = 0; i < _types.size() && !found; i++) {
		if (_types[i].type == type) {
			_types[i].enabled = enable;
			found = true;
		}
	}

	if (!found) {
		TypeEntry entry;
		entry.type = type;
		entry.enabled = enable;
		_types.push_back(entry);
	}

	// What was switched one by one follows the type as well.
	for (uint i = 0; i < _ids.size(); i++) {
		if (_ids[i].type == type)
			_ids[i].enabled = enable;
	}
}

bool HotSpotEnables::isEnabled(uint32 id, QuickTime::OSType type) const {
	for (uint i = 0; i < _ids.size(); i++) {
		if (_ids[i].id == id)
			return _ids[i].enabled;
	}

	for (uint i = 0; i < _types.size(); i++) {
		if (_types[i].type == type)
			return _types[i].enabled;
	}

	return !_disabledByDefault;
}

HotSpotTracker::HotSpotTracker(HotSpotHost &host) : _host(host), _current(0) {
}

QuickTime::OSType HotSpotTracker::typeOf(uint32 id) const {
	if (id == 0)
		return 0;

	const HotSpot *hotSpot = _host.findHotSpot(id);
	return hotSpot ? hotSpot->type : kHotSpotUndefined;
}

bool HotSpotTracker::answers(uint32 id, QuickTime::OSType &type) const {
	type = typeOf(id);
	return id != 0 && _enables.isEnabled(id, type);
}

int32 HotSpotTracker::customCursor(uint32 id, int phase) const {
	const HotSpot *hotSpot = _host.findHotSpot(id);
	return hotSpot ? hotSpot->cursorIds[phase] : 0;
}

bool HotSpotTracker::pointerOver(uint32 id) {
	QuickTime::OSType type = 0;
	bool enabled = answers(id, type);

	if (!enabled)
		id = 0;

	if (_current != id && _current != 0) {
		_host.tellMouseOver(_current, kHotSpotLeave);
		_host.showStatus(Common::String());
		_host.tellNodeEvent(MKTAG('e', 'x', 'i', 't'), _current);
	}

	bool entered = false;

	if (enabled) {
		if (_current == id) {
			_host.tellMouseOver(id, kHotSpotWithin);
		} else {
			_host.tellMouseOver(id, kHotSpotEnter);
			entered = true;

			const HotSpot *hotSpot = _host.findHotSpot(id);
			if (hotSpot && !hotSpot->name.empty())
				_host.showStatus(hotSpot->name);
		}
	}

	_current = id;

	if (enabled)
		_host.showCursor(hotSpotCursor(type, customCursor(id, kPhaseOver), kPhaseOver));

	// The script of a hot spot that is entered runs after its cursor is shown
	if (entered)
		_host.tellNodeEvent(MKTAG('e', 'n', 't', 'r'), id);

	return enabled;
}

bool HotSpotTracker::pointerPressed(uint32 id) {
	QuickTime::OSType type = 0;
	bool enabled = answers(id, type);

	if (enabled)
		_host.showCursor(hotSpotCursor(type, customCursor(id, kPhasePressed), kPhasePressed));

	return enabled;
}

bool HotSpotTracker::pointerReleased(uint32 id) {
	QuickTime::OSType type = 0;
	bool enabled = answers(id, type);

	if (!enabled)
		return false;

	_host.showCursor(hotSpotCursor(type, customCursor(id, kPhaseReleased), kPhaseReleased));

	const HotSpot *hotSpot = _host.findHotSpot(id);
	if (hotSpot)
		_host.activate(*hotSpot);

	return true;
}

} // End of namespace QuickTimeVr
