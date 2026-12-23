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

#ifndef GK3_INTERFACE_SCROLL_THUMB_H
#define GK3_INTERFACE_SCROLL_THUMB_H

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class ScrollBar;

class ScrollThumb : public SpriteControl, public GNotifyTarget {
public:
	ScrollThumb(int32 minimumY, int32 maximumY);
	explicit ScrollThumb(int dynamicCtor);
	~ScrollThumb() override;

	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;

	void setScrollBar(ScrollBar *scrollBar);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ScrollThumb *object, Persist *persist, int version);
	static ScrollThumb *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	friend class ScrollBar;

	ScrollBar *_scrollBar;
	int32 _minY;
	int32 _maxY;
	int32 _slideRange;
	Point _offset;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_SCROLL_THUMB_H
