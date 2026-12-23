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
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/ui_translator.h"

namespace Gk3 {

enum {
	kVkReturn = 13,
	kVkEscape = 27,
	kVkEnd = 35,
	kVkHome = 36,
	kVkLeft = 37,
	kVkUp = 38,
	kVkRight = 39,
	kVkDown = 40
};

void Menu::setVisible(bool visible) {
	if (visible) {
		if (_needsRecalc) {
			recalcLayout();
			_needsRecalc = false;
		}

		clampToScreen();
	}

	Control::setVisible(visible);
	refreshHover();
}

void Menu::onEnable(int value) {
	_isActive = true;
	refreshHover();
}

void Menu::onDisable(int value) {
	_isActive = false;
	close(false, false);
}

int Menu::pollKeys() {
	forwardPollKeys(&EventHandler::pollKeys);
	return 1;
}

int Menu::onKeyDown(int key, int modifiers) {
	if (!_visible)
		return 0;

	if (forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown))
		return 1;

	int virtualKey = UITranslator::keyCodeToVirtualKey(key);
	int newSelection = _selection;
	int direction = 3;
	int handled = 1;

	if (virtualKey == kVkReturn) {
		if (newSelection != -1)
			activateItem(newSelection);

		return handled;
	}

	if (virtualKey == kVkEscape) {
		if (!_isPopup && !_popupParent) {
			setSelection(-1, false);
			return handled;
		}

		close(false, false);
	} else if (virtualKey == kVkEnd) {
		newSelection = _items.size() - 1;
	} else if (virtualKey == kVkHome) {
		newSelection = 0;
	} else if (virtualKey == kVkLeft) {
		if (_spec.orient == 0) {
			newSelection--;
			direction = 1;
		} else if (!isSubMenuOpen()) {
			handled = 0;
		} else {
			openSubMenu(_selection, true);
		}
	} else if (virtualKey == kVkUp) {
		if (_spec.orient == 1) {
			newSelection--;
			direction = 1;
		}
	} else if (virtualKey == kVkRight || virtualKey == kVkDown) {
		if (virtualKey == kVkRight && _spec.orient == 0) {
			newSelection++;
		} else if (virtualKey == kVkDown && _spec.orient == 1) {
			newSelection++;
		} else if (hasSubMenuSelected() && !isSubMenuOpen()) {
			openSubMenu(_selection, true);
		}
	} else {
		handled = 0;
	}

	if (!_isPopup && !_popupParent && _selection == -1)
		return 0;

	if (_selection != newSelection && (_isPopup || _popupParent)) {
		if (_selection == -1) {
			newSelection = 0;
		} else if (_items.empty()) {
			warning("Menu::onKeyDown(): menu without items");
			return handled;
		} else {
			uint32 steps = 0;

			while (true) {
				if (newSelection >= 0) {
					if (newSelection >= (int)_items.size())
						newSelection = 0;
				} else {
					newSelection = _items.size() - 1;
				}

				if (_items[newSelection].data.type != MenuItemData::kTypeSeparator)
					break;

				steps++;

				if (steps > _items.size()) {
					warning("Menu::onKeyDown(): menu contains only separators");
					break;
				}

				if (direction == 3)
					newSelection++;
				else
					newSelection--;
			}
		}

		setSelection(newSelection, false);
	}

	return handled;
}

bool Menu::hasSubMenuSelected() {
	if (_selection == -1)
		return false;

	if (_selection >= (int)_items.size()) {
		warning("Menu::hasSubMenuSelected(): selection %d outside 0..%d", _selection, (int)_items.size() - 1);
		return false;
	}

	const MenuItemData &itemData = _items[_selection].data;
	return itemData.type == MenuItemData::kTypePopup && itemData.popup;
}

bool Menu::isSubMenuOpen() {
	if (_selection == -1)
		return false;

	if (_selection >= (int)_items.size()) {
		warning("Menu::isSubMenuOpen(): selection %d outside 0..%d", _selection, (int)_items.size() - 1);
		return false;
	}

	return _items[_selection].data.isOpenPopup();
}

int Menu::onLeftDown(const Point *point) {
	if (!_visible)
		return 0;

	if (forwardPointEvent(point, &EventHandler::onLeftDown))
		return 1;

	if (_visible)
		return handleMouseDown(point);

	return 0;
}

int Menu::onMiddleDown(const Point *point) {
	if (!_visible)
		return 0;

	if (forwardPointEvent(point, &EventHandler::onMiddleDown))
		return 1;

	if (_visible)
		return handleMouseDown(point);

	return 0;
}

int Menu::onRightDown(const Point *point) {
	if (!_visible)
		return 0;

	if (forwardPointEvent(point, &EventHandler::onRightDown))
		return 1;

	if (_visible)
		return handleMouseDown(point);

	return 0;
}

int Menu::handleMouseDown(const Point *point) {
	int result = 0;

	if (Control::containsPoint(point))
		return 1;

	if (_isPopup || _popupParent) {
		result = 1;
		close(true, false);
	}

	return result;
}

int Menu::onMouseMove(const Point *point) {
	return _visible && (forwardPointEvent(point, &EventHandler::onMouseMove) || Control::containsPoint(point));
}

int Menu::onLeftUp(const Point *point) {
	return _visible && (forwardPointEvent(point, &EventHandler::onLeftUp) || Control::containsPoint(point));
}

int Menu::onLeftClick(const Point *point, int buttons) {
	if (!_visible)
		return 0;

	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick))
		return 1;

	int result = 0;

	if (Control::containsPoint(point)) {
		result = 1;

		int index = getItemAt(point);
		if (index != -1)
			activateItem(index);
	}

	return result;
}

int Menu::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return _visible && (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons) || updateHover(point, false));
}

int Menu::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (!_visible)
		return 0;

	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin))
		return 1;

	int result = 0;

	if (Control::containsPoint(point)) {
		result = 1;
		g_engine->getApp()->getInterfaceMgr()->setMouseCapture(this);
	}

	return result;
}

int Menu::onDrag(const Point *point, const Point *delta, int buttons) {
	return _visible && (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag) || updateHover(point, true));
}

int Menu::onDragEnd(const Point *point, int buttons) {
	if (!_visible)
		return 0;

	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd))
		return 1;

	int result = 0;

	if (Control::containsPoint(point)) {
		result = 1;

		if (!isSubMenuOpen()) {
			int index = getItemAt(point);
			if (index != -1)
				activateItem(index);
		}
	}

	if (!_isPopup && !_popupParent)
		g_engine->getApp()->getInterfaceMgr()->releaseMouseCaptureIf(this);

	return result;
}

int Menu::updateHover(const Point *point, bool dragging) {
	bool moved = false;

	if (_lastMouseMove.x != point->x || _lastMouseMove.y != point->y) {
		_lastMouseMove = *point;
		moved = true;
	}

	int result = 0;

	if (moved) {
		if (Control::containsPoint(point)) {
			result = 1;
			g_engine->getApp()->getInterfaceMgr()->setMouseCapture(this);
			selectItemAt(point);
		} else if (!isSubMenuOpen()) {
			setSelection(-1, false);

			if (!_isPopup && !_popupParent && !dragging)
				g_engine->getApp()->getInterfaceMgr()->releaseMouseCaptureIf(this);
		}
	}

	return result;
}

void Menu::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_background.setRect(newRect);
	refreshHover();
}

void Menu::refreshHover() {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	interfaceMgr->releaseMouseCaptureIf(this);

	if (!_visible) {
		setSelection(-1, false);
		return;
	}

	if ((_isPopup || _popupParent) && !isSubMenuOpen())
		interfaceMgr->setMouseCapture(this);

	Point mouse;

	GMouse::instance();
	g_engine->getMousePosition(&mouse);
	if (Control::containsPoint(&mouse)) {
		_lastMouseMove = Point(-1, -1);
		onMouseMove(&mouse);
	} else {
		setSelection(-1, false);
	}
}

void Menu::openSubMenu(int index, bool selectFirst) {
	if (index < 0 || index >= (int)_items.size()) {
		warning("Menu::openSubMenu(): item index %d outside 0..%d", index, (int)_items.size() - 1);
		return;
	}

	const MenuItem &item = _items[index];
	Menu *menu = item.data.popup;
	if (!menu) {
		warning("Menu::openSubMenu(): item %d has no menu", index);
		return;
	}

	if (menu->_visible) {
		menu->hide();
	} else {
		Point position(_rect.left, _rect.top);

		if (_spec.orient) {
			position.x += item.fullRect.right;
			position.y += item.fullRect.top;
		} else {
			position.x += item.fullRect.left;
			position.y += item.fullRect.bottom;
		}

		menu->moveTo(&position);
		menu->setVisible(true);

		if (selectFirst)
			menu->setSelection(0, false);
	}

	Control::invalidate();
}

void Menu::close(bool closeParents, bool keepParents) {
	if (_isPopup || _popupParent) {
		if (_visible)
			hide();

		if (!keepParents && closeParents) {
			if (_popupParent)
				_popupParent->close(closeParents, false);
		}
	} else {
		setSelection(-1, false);
		Control::invalidate();
	}

	closeSubMenu();
}

void Menu::closeSubMenu() {
	if (isSubMenuOpen()) {
		Menu *menu = getSubMenu(_selection);

		menu->close(false, true);
		Control::invalidate();
	}
}

void Menu::drawSubMenu(int surface, const RectList *clip) {
	if (isSubMenuOpen())
		getSubMenu(_selection)->draw(surface, clip);
}

void Menu::setSelection(int index, bool openPopup) {
	if (_selection == index)
		return;

	if (isSubMenuOpen())
		closeSubMenu();

	if (_selection != -1)
		invalidateItem(_selection, true);

	_selection = index;

	if (index != -1) {
		invalidateItem(index, true);

		if (hasSubMenuSelected() && openPopup)
			openSubMenu(_selection, false);
	}
}

int Menu::getItemAt(const Point *point) {
	if (_rect.left > point->x || _rect.top > point->y || point->x >= _rect.right || point->y >= _rect.bottom)
		return -1;

	Point local(point->x - _rect.left, point->y - _rect.top);

	for (uint32 i = 0; i < _items.size(); i++) {
		if (_items[i].data.type == MenuItemData::kTypeSeparator)
			continue;

		Rect itemRect = _items[i].fullRect;

		expandRectToColumnWidth(&itemRect);

		if (itemRect.left <= local.x && itemRect.top <= local.y && local.x < itemRect.right && local.y < itemRect.bottom)
			return i;
	}

	return -1;
}

void Menu::selectItemAt(const Point *point) {
	int index = getItemAt(point);
	if (index != -1 || _selection == -1)
		setSelection(index, true);
}

} // End of namespace Gk3
