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

#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/dev/report_indicator.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ReportIndicator::ReportIndicator(const char *fontName1, const char *fontName2, int top) : Control(), _nextTime(0), _currentCount(0), _totalCount(0) {
	_font1 = g_engine->getFontMgr()->getFont(fontName1);
	_font2 = g_engine->getFontMgr()->getFont(fontName2);
	_currentFont = _font1;
	positionAtRight(top);
}

ReportIndicator::ReportIndicator(int dynamicCtor) : Control(dynamicCtor), _font1(nullptr), _font2(nullptr), _currentFont(nullptr), _nextTime(0), _currentCount(0), _totalCount(0) {
}

ReportIndicator::~ReportIndicator() {
}

ReportIndicator *ReportIndicator::createInstance() {
	return new ReportIndicator(0);
}

void ReportIndicator::serializeFieldsCallback(ReportIndicator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ReportIndicator::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;

	Gk3Engine::persistFont(persist, "mFont1", &_font1);
	Gk3Engine::persistFont(persist, "mFont2", &_font2);
	Gk3Engine::persistFont(persist, "mCurrentFont", &_currentFont);
	Persist::persistValue(persist, "mNextTime", &_nextTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mCurrentCount", &_currentCount, &defaultZero);
	Persist::persistValue(persist, "mTotalCount", &_totalCount, &defaultZero);
}

void ReportIndicator::positionAtRight(int top) {
	Rect rect;

	rect.top = top;
	rect.bottom = top + _font1->getLineHeight() + _font1->getLineExtra();
	rect.right = g_engine->getScreenWidth() - 12;
	rect.left = rect.right - 4 * (_font1->getMaxGlyphWidth() + _font1->getCharExtra());
	setRect(&rect);
}

void ReportIndicator::update(uint32 now) {
	if (_font1 != _font2 && now > _nextTime) {
		bool wasFirstFont = _currentFont == _font1;

		_nextTime = now + 1000;
		_currentFont = wasFirstFont ? _font2 : _font1;
		invalidate();
	}
}

int ReportIndicator::onLeftClick(const Point *point, int buttons) {
	if (buttons & 0x10)
		_currentCount = 0;

	if (_visible)
		hide();

	return 1;
}

int ReportIndicator::onDragBegin(const Point *point, const Point *delta, int buttons) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();
	if (!interfaceMgr->_mouseCaptured) {
		interfaceMgr->setMouseCapture(this);
		return 1;
	}

	return 0;
}

int ReportIndicator::onDrag(const Point *point, const Point *delta, int buttons) {
	Rect rect = _rect;

	rect.offset(delta);

	if (!(buttons & 0x10)) {
		const Rect *screenRect = g_engine->getScreenRect();

		if (rect.left < 0) {
			int32 shift = -rect.left;

			rect.left += shift;
			rect.right += shift;
		} else if (rect.right > screenRect->right) {
			int32 shift = screenRect->right - rect.right;

			rect.left += shift;
			rect.right += shift;
		}

		if (rect.top < 0) {
			int32 shift = -rect.top;

			rect.top += shift;
			rect.bottom += shift;
		} else if (rect.bottom > screenRect->bottom) {
			int32 shift = screenRect->bottom - rect.bottom;

			rect.top += shift;
			rect.bottom += shift;
		}
	}

	Point position(rect.left, rect.top);

	moveTo(&position);
	return 1;
}

int ReportIndicator::onDragEnd(const Point *point, int buttons) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();
	if (interfaceMgr->_mouseCaptured == this) {
		interfaceMgr->releaseMouseCapture();
		return 1;
	}

	return 0;
}

void ReportIndicator::draw(int surface, const RectList *clip) {
	if (!_visible || !_currentCount)
		return;

	RectList clipped;
	if (clip->clip(&_rect, &clipped)) {
		Common::String text = Common::String::format("%d", _currentCount);

		for (uint32 i = 0; i < clipped.getCount(); i++) {
			Rect clipRect = clipped.getRect(i);
			Point position(_rect.right, _rect.top);

			_currentFont->drawText(surface, &position, 4, 8, text.c_str(), -1, &clipRect, nullptr);
		}
	}
}

} // End of namespace Gk3
