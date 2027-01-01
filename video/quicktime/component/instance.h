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

#ifndef VIDEO_QUICKTIME_COMPONENT_INSTANCE_H
#define VIDEO_QUICKTIME_COMPONENT_INSTANCE_H

#include "video/quicktime/component.h"

namespace QuickTime {

struct ComponentEntry;

/**
 * One open instance of a component. The managers allocate the records and keep them until they are
 * destroyed, so a stale pointer is recognised (and answers an error) instead of reaching freed
 * memory.
 */
class ComponentInstance {
public:
	ComponentInstance() : _entry(nullptr), _storage(nullptr), _error(kNoErr), _target(nullptr) {}

private:
	friend class Component;
	friend class ComponentManagerBase;

	ComponentEntry *_entry; // 0 while the record is free
	void *_storage;
	ComponentResult _error;
	ComponentInstance *_target;
};

} // End of namespace QuickTime

#endif
