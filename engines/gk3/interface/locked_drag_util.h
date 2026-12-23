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

#ifndef GK3_INTERFACE_LOCKED_DRAG_UTIL_H
#define GK3_INTERFACE_LOCKED_DRAG_UTIL_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class Control;
class HideCursor;
class Persist;

class LockedDragUtil {
public:
	LockedDragUtil();
	explicit LockedDragUtil(int dynamicCtor);
	virtual ~LockedDragUtil();

	bool hasCapture();
	void onCaptureLost(int id);
	void recenterMouse(int unused);
	void start();
	void stop(bool force);

	void setControl(Control *control) { _control = control; }
	void setUseMouseSmoothing(bool use) { _useMouseSmoothing = use; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LockedDragUtil *object, Persist *persist, int version);
	static LockedDragUtil *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	Control *_control;
	bool _useMouseSmoothing;
	HideCursor *_hideCursor;
	bool _oldMouseSmoothing;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LOCKED_DRAG_UTIL_H
