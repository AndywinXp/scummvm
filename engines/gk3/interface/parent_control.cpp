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

#include "gk3/interface/parent_control.h"

namespace Gk3 {

void ParentControl::addEventHandlerFirst(EventHandler *handler, bool syncState) {
	if (syncState)
		syncEnabledState(handler);

	_eventHandlers.insertFrontSafe(handler);
}

void ParentControl::addBroadcastTargetFirst(BroadcastTarget *target, bool syncState) {
	if (syncState)
		syncEnabledState(target);

	_broadcastTargets.insertFrontSafe(target);
}

void ParentControl::addBroadcastTargetLast(BroadcastTarget *target, bool syncState) {
	if (syncState)
		syncEnabledState(target);

	_broadcastTargets.appendSafe(target);
}

void ParentControl::removeBroadcastTarget(BroadcastTarget *target) {
	if (_broadcastTargets.getLockCount() <= 0)
		_broadcastTargets.remove(target);
	else
		_broadcastTargets.removeSafe(target);
}

void ParentControl::syncEnabledState(BroadcastTarget *target) {
	if (!target) {
		warning("ParentControl::syncEnabledState(): null target");
		return;
	}

	if (_isActive)
		target->enable();
	else
		target->disable();
}

} // End of namespace Gk3
