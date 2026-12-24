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

#ifndef GK3_INTERFACE_STACKED_HOOK_CONTROL_H
#define GK3_INTERFACE_STACKED_HOOK_CONTROL_H

#include "gk3/game/std_deque.h"
#include "gk3/interface/hook_control.h"

namespace Gk3 {

class StackedHookControl : public HookControl {
public:
	explicit StackedHookControl(const Rect *rect);
	explicit StackedHookControl(int dynamicCtor);
	~StackedHookControl() override;

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;

	void pushHook(Control *hook);
	void popHook();
	Control *getTopHook() const { return _hookStack.back(); }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(StackedHookControl *object, Persist *persist, int version);
	static StackedHookControl *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	void enableTop();
	void disableTop();

	friend class Camera;

	StdDeque<Control *> _hookStack;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_STACKED_HOOK_CONTROL_H
