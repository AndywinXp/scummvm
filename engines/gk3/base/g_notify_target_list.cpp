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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/base/g_notify_target_list.h"

namespace Gk3 {

GNotifyTargetList::GNotifyTargetList() {
}

GNotifyTargetList::~GNotifyTargetList() {
	_freeSlots.clear();
	_slots.clear();
}

GNotifyTargetList *GNotifyTargetList::getInstance() {
	return g_engine->getNotifyTargetList();
}

int GNotifyTargetList::registerTarget(GNotifyTarget *target) {
	uint32 slot;

	if (_freeSlots.empty()) {
		slot = _slots.size();
		_slots.push_back(target);
	} else {
		slot = _freeSlots.back();
		_slots[slot] = target;
		_freeSlots.pop_back();
	}

	return (int)(((uint32)target->getSerial() << 16) | (slot & 0xFFFF));
}

void GNotifyTargetList::unregisterTarget(GNotifyTarget *target) {
	uint32 slot = (uint16)target->getHandle();
	if (slot >= _slots.size()) {
		warning("GNotifyTargetList::unregisterTarget(): slot %u is out of range", slot);
		return;
	}

	_slots[slot] = nullptr;
	_freeSlots.push_back(slot);
}

bool GNotifyTargetList::isValidHandle(int handle) const {
	uint32 slot = (uint16)handle;
	if (slot >= _slots.size()) {
		warning("GNotifyTargetList::isValidHandle(): slot %u is out of range", slot);
		return false;
	}

	GNotifyTarget *target = _slots[slot];
	return target && target->getHandle() == handle;
}

void GNotifyTargetList::deliver(int handle, int code) {
	uint32 slot = (uint16)handle;
	if (slot >= _slots.size()) {
		warning("GNotifyTargetList::deliver(): slot %u is out of range", slot);
		return;
	}

	GNotifyTarget *target = _slots[slot];
	if (target)
		target->onNotifyTarget(code);
}

} // End of namespace Gk3
