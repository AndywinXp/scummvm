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
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/control.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/specs.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MoveResizeUtil::MoveResizeUtil(uint32 modes, uint32 options) : _control(nullptr), _modes(modes), _options(options), _constrainRect(0, 0, 0, 0), _borderRect(8, 8, 8, 8), _minSize(10, 10), _maxSize(0, 0), _statsBackground(0), _dragOffset(0, 0), _currentDrag(0) {
	ClassInfo::registerObject("MoveResizeUtil", this);

	CursorMgr *cursorMgr = g_engine->getApp()->getCursorMgr();

	_verticalResizeCursor = cursorMgr->getSpec("c_dragresizev", 0);
	_horizontalResizeCursor = cursorMgr->getSpec("c_dragresizeh", 0);
	_diagonal1ResizeCursor = cursorMgr->getSpec("c_dragresized1", 0);
	_diagonal2ResizeCursor = cursorMgr->getSpec("c_dragresized2", 0);
	_moveCursor = cursorMgr->getSpec("c_dragmove", 0);
	_statsFont = g_engine->getFontMgr()->getFont(nullptr);
}

MoveResizeUtil::MoveResizeUtil(int dynamicCtor) : _control(nullptr), _modes(0), _options(0), _constrainRect(0, 0, 0, 0), _borderRect(0, 0, 0, 0), _minSize(0, 0), _maxSize(0, 0), _verticalResizeCursor(nullptr), _horizontalResizeCursor(nullptr), _diagonal1ResizeCursor(nullptr), _diagonal2ResizeCursor(nullptr), _moveCursor(nullptr), _statsFont(nullptr), _statsBackground(0), _dragOffset(0, 0), _currentDrag(0) {
	ClassInfo::registerObject("MoveResizeUtil", this);
}

MoveResizeUtil::~MoveResizeUtil() {
	ClassInfo::unregisterObject("MoveResizeUtil", this);
}

ClassInfo *MoveResizeUtil::initClassInfo() {
	return new ClassInfo("MoveResizeUtil", 1, 104, 500, reinterpret_cast<CreateInstanceFunction>(&MoveResizeUtil::createInstance), reinterpret_cast<PersistCallbackFunction>(&MoveResizeUtil::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *MoveResizeUtil::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MoveResizeUtil", kInstanceKindHeap);
}

void MoveResizeUtil::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

MoveResizeUtil *MoveResizeUtil::createInstance() {
	return new MoveResizeUtil(0);
}

void MoveResizeUtil::serializeFieldsCallback(MoveResizeUtil *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MoveResizeUtil::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;
	const Point defaultOrigin(0, 0);

	persist->persistInstanceReference("mControl", (void **)&_control, ClassInfo::findByName("Control"));
	Persist::persistHexValue(persist, "mModes", &_modes, &defaultZero);
	Persist::persistHexValue(persist, "mOptions", &_options, &defaultZero);
	Persist::persistRectWithDefault(persist, "mConstrainRect", &_constrainRect.left);
	Persist::persistRectWithDefault(persist, "mBorderRect", &_borderRect.left);
	Persist::persistPointWithDefault(persist, "mMaxSize", &_maxSize.x);
	persist->persistInstanceReference("mVerticalResizeCursor", (void **)&_verticalResizeCursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mHorizontalResizeCursor", (void **)&_horizontalResizeCursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mDiagonal1ResizeCursor", (void **)&_diagonal1ResizeCursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mDiagonal2ResizeCursor", (void **)&_diagonal2ResizeCursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mMoveCursor", (void **)&_moveCursor, ClassInfo::findByName("CursorSpec"));
	Gk3Engine::persistFont(persist, "mStatsFont", &_statsFont);
	Persist::persistHexValue(persist, "mStatsBackground", &_statsBackground, &defaultZero);
	Persist::persistPointOrBytes(persist, "mDragOffset", &_dragOffset.x, &defaultOrigin.x);
	Persist::persistHexValue(persist, "mCurrentDrag", &_currentDrag, &defaultZero);
}

void MoveResizeUtil::setModes(uint32 modes) {
	_modes = modes;
}

void MoveResizeUtil::setOptions(uint32 options) {
	_options = options;
}

void MoveResizeUtil::setConstrainRect(const Rect *rect) {
	_constrainRect = *rect;
}

void MoveResizeUtil::constrainMove(Rect *rect) {
	applyConstraints(256, rect);
}

void MoveResizeUtil::getConstrainedRect(Rect *result, const Rect *rect) {
	Rect constrained = *rect;

	constrainMove(&constrained);
	*result = constrained;
}

void MoveResizeUtil::onCaptureLost(int id) {
	endDrag();
}

int MoveResizeUtil::startResize(const Point *point) {
	int zone = getDragZone(point, false);
	if (zone) {
		if (_options & 0x20)
			_control->invalidate();

		if (zone != 256) {
			_currentDrag = zone;
			_dragOffset.x = point->x - _control->getRect().left;
			_dragOffset.y = point->y - _control->getRect().top;
			Gk3Engine::getInterfaceMgr()->setMouseCapture(_control);
		}
	}

	return 1;
}

int MoveResizeUtil::startMove(const Point *point, const Point *startPoint, int buttons) {
	if (Gk3Engine::getInterfaceMgr()->_mouseCaptured == _control)
		return 1;

	if (getDragZone(startPoint, false) == 256) {
		_currentDrag = 256;
		_dragOffset.x = startPoint->x - _control->getRect().left;
		_dragOffset.y = startPoint->y - _control->getRect().top;
		Gk3Engine::getInterfaceMgr()->setMouseCapture(_control);
		return 1;
	}

	return 0;
}

int MoveResizeUtil::updateDrag(const Point *point, const Point *delta, int buttons) {
	if (Gk3Engine::getInterfaceMgr()->_mouseCaptured != _control)
		return 0;

	if (!_control) {
		warning("MoveResizeUtil::updateDrag(): no control");
		return 0;
	}

	Rect rect = _control->getRect();
	Point target(point->x - _dragOffset.x, point->y - _dragOffset.y);

	switch (_currentDrag) {
	case 1:
		rect.left = point->x;
		rect.top = point->y;
		break;
	case 2:
		rect.top = point->y;
		break;
	case 4:
		rect.right = point->x;
		rect.top = point->y;
		break;
	case 8:
		rect.right = point->x;
		break;
	case 16:
		rect.right = point->x;
		rect.bottom = point->y;
		break;
	case 32:
		rect.bottom = point->y;
		break;
	case 64:
		rect.left = point->x;
		rect.bottom = point->y;
		break;
	case 128:
		rect.left = point->x;
		break;
	case 256:
		rect.moveTo(&target);
		break;
	default:
		return 0;
	}

	if (_minSize.x != 0 || _minSize.y != 0) {
		int32 minHeight = _minSize.y;
		if (rect.bottom - rect.top < minHeight) {
			if (_currentDrag > 0) {
				if (_currentDrag <= 2 || _currentDrag == 4)
					rect.top = rect.bottom - minHeight;
				else if (_currentDrag == 16 || _currentDrag == 32 || _currentDrag == 64)
					rect.bottom = rect.top + minHeight;
			}
		}

		int32 minWidth = _minSize.x;
		if (rect.right - rect.left < minWidth) {
			if (_currentDrag == 1) {
				rect.left = rect.right - minWidth;
			} else if (_currentDrag != 4 && _currentDrag != 8 && _currentDrag != 16) {
				if (_currentDrag == 64 || _currentDrag == 128)
					rect.left = rect.right - minWidth;
			} else {
				rect.right = rect.left + minWidth;
			}
		}
	}

	applyConstraints(_currentDrag, &rect);
	_control->setRect(&rect);
	return 1;
}

int MoveResizeUtil::onMouseUp(const Point *point, int buttons) {
	endDrag();
	return 1;
}

void MoveResizeUtil::drawStats(int surface, const RectList *clip) {
	int zone = _currentDrag;
	if (zone == 0)
		return;

	if (zone == 256) {
		if (!(_options & 0x20))
			return;
	} else if (zone == 1 || zone == 2 || zone == 4 || zone == 8 || zone == 16 || zone == 32 || zone == 64 || zone == 128) {
		if (!(_options & 0x10))
			return;
	}

	if (!_control) {
		warning("MoveResizeUtil::drawStats(): no control");
		return;
	}

	Rect controlRect = _control->getRect();
	int32 width = controlRect.right - controlRect.left;
	int32 height = controlRect.bottom - controlRect.top;
	Common::String text;

	if (_options & 0x20) {
		if (_options & 0x10)
			text = Common::String::format("Origin %d,%d\nSize %dx%d", controlRect.left, controlRect.top, width, height);
		else
			text = Common::String::format("Origin %d,%d", controlRect.left, controlRect.top);
	} else {
		text = Common::String::format("Size %dx%d", width, height);
	}

	Point textSize;

	_statsFont->measureString(&textSize, text.c_str(), -1);
	textSize.x += 2;
	textSize.y += 2;

	if (width < textSize.x)
		textSize.x = width;

	if (height < textSize.y)
		textSize.y = height;

	Rect statsRect(controlRect.left, controlRect.top, controlRect.left + textSize.x, controlRect.top + textSize.y);
	RectList visible;
	if (clip->clip(&statsRect, &visible)) {
		Point position(controlRect.left + 1, controlRect.top + 1);

		for (uint32 i = 0; i < visible.getCount(); i++) {
			Rect part = visible.getRect(i);

			g_engine->fillSpriteRectFactor(surface, _statsBackground, &part, 1.0f);
			_statsFont->drawString(surface, &position, 4, text.c_str(), -1, &part, nullptr);
		}
	}
}

CursorSpec *MoveResizeUtil::getCursorAt(const Point *point) {
	int zone = _currentDrag;
	if (!zone)
		zone = getDragZone(point, false);

	if (zone == 1 || zone == 2 || zone == 4 || zone == 8 || zone == 16 || zone == 32 || zone == 64 || zone == 128) {
		if (!(_options & 1))
			zone = 0;
	} else if (zone == 256) {
		if (!(_options & 4) || (!_currentDrag && !(_options & 8)))
			zone = 0;
	}

	switch (zone) {
	case 1:
	case 16:
		return _diagonal1ResizeCursor;
	case 2:
	case 32:
		return _verticalResizeCursor;
	case 4:
	case 64:
		return _diagonal2ResizeCursor;
	case 8:
	case 128:
		return _horizontalResizeCursor;
	case 256:
		return _moveCursor;
	default:
		return nullptr;
	}
}

int MoveResizeUtil::getDragZone(const Point *point, bool ignoreModes) {
	if (!_control) {
		warning("MoveResizeUtil::getDragZone(): no control");
		return 0;
	}

	Rect rect = _control->getRect();
	int zone = 0;
	int32 x = point->x;
	int32 y = point->y;
	if (rect.left <= x && rect.top <= y && x < rect.right && y < rect.bottom) {
		int32 fromLeft = x - rect.left;
		int32 fromRight = rect.right - x;
		int32 fromTop = y - rect.top;
		int32 fromBottom = rect.bottom - y;
		if (fromLeft < _borderRect.left && fromTop < _borderRect.top) {
			zone = 1;
		} else if (fromRight < _borderRect.right && fromTop < _borderRect.top) {
			zone = 4;
		} else if (fromRight < _borderRect.right && fromBottom < _borderRect.bottom) {
			zone = 16;
		} else if (fromLeft < _borderRect.left && fromBottom < _borderRect.bottom) {
			zone = 64;
		} else if (fromLeft < _borderRect.left) {
			zone = 128;
		} else if (fromRight < _borderRect.right) {
			zone = 8;
		} else if (fromTop < _borderRect.top) {
			zone = 2;
		} else if (fromBottom < _borderRect.bottom) {
			zone = 32;
		} else {
			zone = 256;
		}
	}

	if (!ignoreModes && (zone & _modes) == 0)
		return 0;

	return zone;
}

void MoveResizeUtil::endDrag() {
	_dragOffset.x = 0;
	_dragOffset.y = 0;
	_currentDrag = 0;
	Gk3Engine::getInterfaceMgr()->releaseMouseCaptureIf(_control);

	if (!_control) {
		warning("MoveResizeUtil::endDrag(): no control");
		return;
	}

	_control->invalidate();
}

void MoveResizeUtil::applyConstraints(int zone, Rect *rect) {
	if (_constrainRect.left < _constrainRect.right && _constrainRect.top < _constrainRect.bottom && (_constrainRect.left > rect->left || _constrainRect.top > rect->top || rect->right > _constrainRect.right || rect->bottom > _constrainRect.bottom)) {
		if (zone == 256) {
			rect->moveInside(&_constrainRect);
		} else if (!rect->intersect(rect, &_constrainRect)) {
			rect->left = 0;
			rect->top = 0;
			rect->right = 0;
			rect->bottom = 0;
		}
	}

	if (_maxSize.x != 0 || _maxSize.y != 0) {
		int32 top = rect->top;
		int32 maxHeight = _maxSize.y;
		if (rect->bottom - top > maxHeight && zone > 0) {
			if (zone <= 2 || zone == 4)
				rect->top = rect->bottom - maxHeight;
			else if (zone == 16 || zone == 32 || zone == 64)
				rect->bottom = top + maxHeight;
		}

		int32 maxWidth = _maxSize.x;
		if (rect->right - rect->left > maxWidth) {
			switch (zone) {
			case 1:
			case 64:
			case 128:
				rect->left = rect->right - maxWidth;
				break;
			case 4:
			case 8:
			case 16:
				rect->right = rect->left + maxWidth;
				break;
			default:
				break;
			}
		}
	}
}

bool MoveResizeUtil::isCornerZone(int zone) {
	return zone == 1 || zone == 4 || zone == 16 || zone == 64;
}

} // End of namespace Gk3
