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
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/scroll_bar.h"
#include "gk3/interface/scroll_thumb.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ScrollThumb::ScrollThumb(int32 minimumY, int32 maximumY) : SpriteControl(), GNotifyTarget(), _scrollBar(nullptr), _minY(minimumY), _maxY(maximumY), _slideRange(maximumY - minimumY), _offset(0, 0) {
}

ScrollThumb::ScrollThumb(int dynamicCtor) : SpriteControl(dynamicCtor), GNotifyTarget(dynamicCtor), _scrollBar(nullptr), _minY(0), _maxY(0), _slideRange(0), _offset(0, 0) {
}

ScrollThumb::~ScrollThumb() {
}

ScrollThumb *ScrollThumb::createInstance() {
	return new ScrollThumb(0);
}

void ScrollThumb::serializeFieldsCallback(ScrollThumb *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ScrollThumb::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mScrollBar", (void **)&_scrollBar, ClassInfo::findByName("ScrollBar"));
	Persist::persistValue(persist, "minY", &_minY, &defaultZero);
	Persist::persistValue(persist, "maxY", &_maxY, &defaultZero);
	Persist::persistValue(persist, "slideRange", &_slideRange, &defaultZero);
	Persist::persistPointWithDefault(persist, "mOffset", &_offset.x);
}

void ScrollThumb::setScrollBar(ScrollBar *scrollBar) {
	_scrollBar = scrollBar;
}

void ScrollThumb::onNotifyTarget(int code) {
}

int ScrollThumb::onDragBegin(const Point *point, const Point *delta, int buttons) {
	_offset.x = _rect.left;
	_offset.y = _rect.top;
	_offset.x -= point->x;
	_offset.y -= point->y;
	g_engine->getInterfaceMgr()->setMouseCapture(this);
	return 1;
}

int ScrollThumb::onDrag(const Point *point, const Point *delta, int buttons) {
	int32 y = point->y + _offset.y;
	if (y > _maxY)
		y = _maxY;

	if (y < _minY)
		y = _minY;

	int32 position = 0;

	if (_slideRange == 0)
		warning("ScrollThumb::onDrag(): the slide range is zero");
	else
		position = (int32)(int64)((double)(y - _minY) * (double)_scrollBar->_maxPosition / (double)_slideRange);

	Point target(_rect.left, y);
	moveTo(&target);
	_scrollBar->setThumbPosition(position, false);
	return 1;
}

int ScrollThumb::onDragEnd(const Point *point, int buttons) {
	int32 position = _scrollBar->getThumbPosition();

	_scrollBar->setThumbPosition(position, true);
	g_engine->getInterfaceMgr()->releaseMouseCaptureIf(this);
	return 1;
}

} // End of namespace Gk3
