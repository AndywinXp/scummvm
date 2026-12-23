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

#ifndef GK3_DEV_MINI_CONSOLE_H
#define GK3_DEV_MINI_CONSOLE_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class BackgroundControl;
class ClassInfo;
class MiniConsoleCommand;
class MiniConsoleDisplay;
class Persist;

class MiniConsole : public ParentControl {
public:
	MiniConsole();
	explicit MiniConsole(int dynamicCtor);
	~MiniConsole() override;

	void rebuild();
	void show(bool visible);

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	int onKeyDown(int key, int modifiers) override;
	int pollKeys() override;
	int onLeftDown(const Point *point) override;
	int onMiddleDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onMiddleUp(const Point *point) override;
	int onRightUp(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MiniConsole *object, Persist *persist, int version);
	static MiniConsole *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Point _offset;
	MiniConsoleDisplay *_display;
	MiniConsoleCommand *_command;
	BackgroundControl *_background;
};

} // End of namespace Gk3

#endif // GK3_DEV_MINI_CONSOLE_H
