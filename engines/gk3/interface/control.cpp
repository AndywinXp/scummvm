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

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/tool_tip_spec.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

const Rect Control::defaultHotSpotRect(0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF);

Control::Control() : _cursor(nullptr), _toolTip(nullptr), _visible(false), _autoInvalidate(true), _rect(defaultHotSpotRect) {
}

Control::Control(const Rect *rect) : _cursor(nullptr), _toolTip(nullptr), _visible(false), _autoInvalidate(true), _rect(*rect) {
}

Control::Control(const Control &other) : EventHandler(), _cursor(other._cursor), _toolTip(nullptr), _visible(other._visible), _autoInvalidate(other._autoInvalidate), _rect(other._rect) {
	if (other._toolTip)
		_toolTip = new ToolTipSpec(*other._toolTip);
}

Control::Control(int dynamicCtor) : EventHandler(dynamicCtor), _cursor(nullptr), _toolTip(nullptr), _visible(false), _autoInvalidate(true), _rect(defaultHotSpotRect) {
}

Control::~Control() {
	delete _toolTip;

	if (Gk3Engine::hasInterfaceMgr()) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		interfaceMgr->releaseMouseCaptureIf(this);
		interfaceMgr->releaseKeyCaptureIf(this);
	}

	if (_autoInvalidate)
		invalidate();
}

Control *Control::createInstance() {
	return new Control(0);
}

void Control::serializeFieldsCallback(Control *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Control::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mCursor", (void **)&_cursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mToolTip", (void **)&_toolTip, ClassInfo::findByName("ToolTipSpec"));
	Persist::persistBool(persist, "mVisible", &_visible, &defaultFalse);
	Persist::serializeRect(persist, "mRect", &_rect.left, &Rect::zero.left);
	Persist::persistBool(persist, "mAutoInvalidate", &_autoInvalidate, &defaultFalse);
}

void Control::acquireResources() {
}

void Control::releaseResources() {
}

Control *Control::getControlAt(const Point *point) {
	if (containsPoint(point))
		return this;

	return nullptr;
}

bool Control::containsPoint(const Point *point) {
	if (_visible) {
		if (_rect.left <= point->x && _rect.top <= point->y && point->x < _rect.right && point->y < _rect.bottom)
			return true;
	}

	return false;
}

void Control::invalidate() {
	if (_visible && _rect.left < _rect.right && _rect.top < _rect.bottom)
		g_engine->addDirtyRect(&_rect);
}

void Control::refresh() {
	if (_autoInvalidate)
		invalidate();
}

void Control::draw(int surface, const RectList *clip) {
}

void Control::moveTo(const Point *position) {
	setPosition(position);
}

void Control::setRect(const Rect *rect) {
	if (_rect.left == rect->left && _rect.top == rect->top && _rect.right == rect->right && _rect.bottom == rect->bottom)
		return;

	bool wasVisible = _visible;
	bool unionDirty = false;
	Rect dirty;

	if (wasVisible && _autoInvalidate) {
		if (dirty.intersect(&_rect, rect)) {
			dirty.unite(&_rect, rect);

			if ((dirty.right - dirty.left) * (dirty.bottom - dirty.top) < (_rect.right - _rect.left) * (rect->right - rect->left) + (rect->bottom - rect->top) * (_rect.bottom - _rect.top))
				unionDirty = true;
		}

		if (!unionDirty)
			invalidate();
	}

	Rect oldRect = _rect;

	_rect = *rect;
	onRectChanged(&oldRect, rect);

	if (wasVisible && _autoInvalidate) {
		if (unionDirty) {
			if (_visible && dirty.left < dirty.right && dirty.top < dirty.bottom)
				g_engine->addDirtyRect(&dirty);
		} else {
			invalidate();
		}
	}
}

void Control::setPosition(const Point *position) {
	Rect rect(position->x, position->y, position->x + (_rect.right - _rect.left), position->y + (_rect.bottom - _rect.top));

	setRect(&rect);
}

void Control::setVisible(bool visible) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	if (visible) {
		_visible = visible;
		refresh();
	} else {
		refresh();
		_visible = false;
		interfaceMgr->releaseMouseCaptureIf(this);
		interfaceMgr->releaseKeyCaptureIf(this);
	}

	interfaceMgr->invalidateCursorAndToolTip(this);
}

void Control::hide() {
	setVisible(false);
}

CursorSpec *Control::getCursorAt(const Point *point) {
	if (containsPoint(point))
		return _cursor;

	return nullptr;
}

ToolTipSpec *Control::getToolTipAt(const Point *point) {
	if (containsPoint(point))
		return _toolTip;

	return nullptr;
}

void Control::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	if (_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_cursorDirty = true;
		interfaceMgr->_toolTipDirty = true;
	}
}

void Control::setSize(const Point *size) {
	Rect rect(_rect.left, _rect.top, _rect.left + size->x, _rect.top + size->y);

	setRect(&rect);
}

void Control::centerIn(const Rect *container) {
	int32 containerTop = container->top;
	int32 offsetY = (container->bottom - containerTop) / 2 - (_rect.bottom - _rect.top) / 2;
	Point position(container->left + (container->right - container->left) / 2 - (_rect.right - _rect.left) / 2, containerTop + offsetY);

	moveTo(&position);
}

void Control::moveBy(int32 deltaX, int32 deltaY) {
	Point position(_rect.left + deltaX, deltaY + _rect.top);

	moveTo(&position);
}

bool Control::intersectsClip(const RectList *clip) {
	return clip->intersects(&_rect);
}

void Control::setCursor(CursorSpec *cursor) {
	if (_cursor != cursor) {
		_cursor = cursor;

		if (_visible)
			g_engine->getApp()->getInterfaceMgr()->_cursorDirty = true;
	}
}

ToolTipSpec *Control::getToolTipSpec() {
	if (!_toolTip)
		_toolTip = new ToolTipSpec();

	return _toolTip;
}

void Control::invalidateToolTip() {
	if (_visible) {
		InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

		interfaceMgr->_lastToolTip = nullptr;
		interfaceMgr->_toolTipDirty = true;
	}
}

void Control::clearToolTip() {
	delete _toolTip;
	_toolTip = nullptr;
	invalidateToolTip();
}

void Control::setToolTipText(const char *text) {
	if (Gk3Engine::stringsDiffer(getToolTipSpec()->_text.c_str(), text, Gk3Engine::kNoStringLimit)) {
		getToolTipSpec()->_text = text;
		invalidateToolTip();
	}
}

void Control::setToolTipExtraText(const char *text) {
	if (Gk3Engine::stringsDiffer(getToolTipSpec()->_extraText.c_str(), text, Gk3Engine::kNoStringLimit)) {
		getToolTipSpec()->_extraText = text;
		invalidateToolTip();
	}
}

} // End of namespace Gk3
