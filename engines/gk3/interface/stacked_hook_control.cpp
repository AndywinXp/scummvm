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

#include "gk3/events/action_event.h"
#include "gk3/interface/stacked_hook_control.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

StackedHookControl::StackedHookControl(const Rect *rect) : HookControl(rect) {
}

StackedHookControl::StackedHookControl(int dynamicCtor) : HookControl(dynamicCtor) {
}

StackedHookControl::~StackedHookControl() {
}

StackedHookControl *StackedHookControl::createInstance() {
	return new StackedHookControl(0);
}

void StackedHookControl::serializeFieldsCallback(StackedHookControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StackedHookControl::serializeFields(Persist *persist, int version) {
	persist->persistPointerDeque("mHookStack", &_hookStack, false, "HookControl");
}

void StackedHookControl::pushHook(Control *hook) {
	if (_hookStack.size())
		disableTop();

	setHook(hook, true);
	_hookStack.push_back(hook);
	enableTop();
}

void StackedHookControl::popHook() {
	if (_hookStack.empty()) {
		warning("StackedHookControl::popHook(): the hook stack is empty");
		return;
	}

	disableTop();
	_hookStack.pop_back();

	if (!_hookStack.size()) {
		clearHook();
		return;
	}

	setHook(_hookStack.back(), true);
	enableTop();
}

void StackedHookControl::dispatchEvent(const RefPtr<ActionEvent> &event) {
	ActionEvent *action = event.get();
	if (action && action->getId() > 1124) {
		for (uint32 i = 0; i + 1 < _hookStack.size(); i++)
			_hookStack[i]->dispatchEvent(event);
	}

	HookControl::dispatchEvent(event);
}

void StackedHookControl::enableTop() {
	if (_isActive) {
		if (_hookStack.empty()) {
			warning("StackedHookControl::enableTop(): the hook stack is empty");
			return;
		}

		_hookStack.back()->enable();
	}
}

void StackedHookControl::disableTop() {
	if (_hookStack.empty()) {
		warning("StackedHookControl::disableTop(): the hook stack is empty");
		return;
	}

	_hookStack.back()->disable();
}

} // End of namespace Gk3
