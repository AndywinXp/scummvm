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

#ifndef GK3_INTERFACE_MOVE_RESIZE_UTIL_H
#define GK3_INTERFACE_MOVE_RESIZE_UTIL_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"

namespace Gk3 {

class ClassInfo;
class Control;
class CursorSpec;
class Font;
class Persist;
class RectList;

class MoveResizeUtil {
public:
	MoveResizeUtil(uint32 modes, uint32 options);
	explicit MoveResizeUtil(int dynamicCtor);
	virtual ~MoveResizeUtil();

	void setModes(uint32 modes);
	void setOptions(uint32 options);
	void setControl(Control *control) { _control = control; }
	void setConstrainRect(const Rect *rect);
	void constrainMove(Rect *rect);
	void getConstrainedRect(Rect *result, const Rect *rect);
	void onCaptureLost(int id);
	int startResize(const Point *point);
	int startMove(const Point *point, const Point *startPoint, int buttons);
	int updateDrag(const Point *point, const Point *delta, int buttons);
	int onMouseUp(const Point *point, int buttons);
	CursorSpec *getCursorAt(const Point *point);
	int getDragZone(const Point *point, bool ignoreModes);
	void endDrag();
	void applyConstraints(int zone, Rect *rect);
	void drawStats(int surface, const RectList *clip);

	static bool isCornerZone(int zone);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MoveResizeUtil *object, Persist *persist, int version);
	static MoveResizeUtil *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Control *_control;
	uint32 _modes;
	uint32 _options;
	Rect _constrainRect;
	Rect _borderRect;
	Point _minSize;
	Point _maxSize;
	CursorSpec *_verticalResizeCursor;
	CursorSpec *_horizontalResizeCursor;
	CursorSpec *_diagonal1ResizeCursor;
	CursorSpec *_diagonal2ResizeCursor;
	CursorSpec *_moveCursor;
	Font *_statsFont;
	uint32 _statsBackground;
	Point _dragOffset;
	uint32 _currentDrag;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MOVE_RESIZE_UTIL_H
