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
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"

namespace Gk3 {

SidneyMenu::SidneyMenu() : ParentControl(g_engine->getScreenRect()), _totalNumButtons(0), _numButtons(0), _menuWidth(0), _buttonHeight(0), _target(nullptr), _smallSpacer(0), _largeSpacer(0), _menuName(nullptr) {
	for (int index = 0; index < kSpacerCount; index++)
		_spacers.push_back(new SpriteControl());

	for (int index = 0; index < kSpacerCount; index++)
		_spacers[index]->clearSprite();
}

SidneyMenu::SidneyMenu(int dynamicCtor) : ParentControl(dynamicCtor), _totalNumButtons(0), _numButtons(0), _menuWidth(0), _buttonHeight(0), _target(nullptr), _smallSpacer(0), _largeSpacer(0), _menuName(nullptr) {
}

SidneyMenu::~SidneyMenu() {
	for (uint32 index = 0; index < _buttons.size(); index++)
		delete _buttons[index];

	for (uint32 index = 0; index < _spacers.size(); index++)
		delete _spacers[index];

	for (int index = 0; index < kSpacerCount; index++)
		_spacerSprites[index].release();
}

SidneyMenu *SidneyMenu::createInstance() {
	return new SidneyMenu(0);
}

void SidneyMenu::serializeFieldsCallback(SidneyMenu *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMenu::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const int defaultSpriteHandle = 0;

	persist->persistPointerDeque("mSidneyButton", &_buttons, false, "SidneyButton");
	persist->persistDeque("mButtonSpecs", &_buttonSpecs, 1);
	Persist::persistValue(persist, "mTotalNumButtons", &_totalNumButtons);
	Persist::persistValue(persist, "mNumButtons", &_numButtons);
	Persist::persistValue(persist, "mMenuWidth", &_menuWidth);
	Persist::persistValue(persist, "mButtonHeight", &_buttonHeight, &defaultZero);
	persist->persistInstanceReference("mTarget", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));
	persist->persistSpriteHandle("mSmallSpacer", &_smallSpacer, &defaultSpriteHandle);
	persist->persistSpriteHandle("mLargeSpacer", &_largeSpacer, &defaultSpriteHandle);
	persist->persistPointerDeque("mSpacers", &_spacers, false, "SpriteControl");
	persist->persistAutoSpriteArray("mSpacerSprites", _spacerSprites, _spacerSprites + kSpacerCount, 1);
	persist->persistInstanceReference("mMenuName", (void **)&_menuName, ClassInfo::findByName("SidneyMenuName"));

	if (!persist->isSaving()) {
		for (int32 index = 0; index < _totalNumButtons; index++) {
			if (index >= kSpacerCount || index >= (int32)_buttonSpecs.size()) {
				warning("SidneyMenu::serializeFields(): button index %d out of range", index);
				break;
			}

			if (_buttonSpecs[index].text == "^")
				tileSprite(&_spacerSprites[index], _largeSpacer, _menuWidth - 2);
			else
				tileSprite(&_spacerSprites[index], _smallSpacer, _menuWidth - 2);
		}
	}
}

void SidneyMenu::init(const SidneyButtonSpec *specs, int count, GNotifyTarget *target) {
	_totalNumButtons = count;
	_buttonSpecs.clear();

	for (int32 index = 0; index < _totalNumButtons; index++)
		_buttonSpecs.push_back(specs[index]);

	_target = target;
	_smallSpacer = g_engine->getSprite("s_bit_space1", 0, 0);
	_largeSpacer = g_engine->getSprite("s_bit_space2", 0, 0);
	createButtons();
	layoutItems();
}

void SidneyMenu::addButton(const SidneyButtonSpec *spec) {
	Point position(_rect.left, _rect.top);

	clearButtons();
	_buttonSpecs.push_back(*spec);
	_totalNumButtons++;
	createButtons();
	layoutItems();
	moveTo(&position);
}

void SidneyMenu::clearButtons() {
	for (int32 index = 0; index < _totalNumButtons; index++) {
		if (index >= kSpacerCount) {
			warning("SidneyMenu::clearButtons(): spacer index %d out of range", index);
			break;
		}

		removeChild(_spacers[index]);
		_spacers[index]->clearSprite();

		if (index < _numButtons)
			removeChild(_buttons[index]);
	}

	for (uint32 index = 0; index < _buttons.size(); index++)
		delete _buttons[index];

	_buttons.clear();
}

bool SidneyMenu::hasCommandId(int commandId) {
	for (int32 index = 0; index < _totalNumButtons; index++) {
		if (_buttonSpecs[index].commandId == commandId)
			return true;
	}

	return false;
}

int SidneyMenu::createButtons() {
	if (_totalNumButtons <= 0) {
		warning("SidneyMenu::createButtons(): no button specs");
		return 0;
	}

	int32 longestIndex = 0;
	uint32 longestLength = 0;

	for (int32 index = 0; index < _totalNumButtons; index++) {
		if (_buttonSpecs[index].text.size() > longestLength) {
			longestLength = _buttonSpecs[index].text.size();
			longestIndex = index;
		}
	}

	_buttonSpecs[longestIndex].width = -1;

	SidneyButton *probe = new SidneyButton();

	probe->init(&_buttonSpecs[longestIndex], _target);
	_menuWidth = probe->getWidth();
	_buttonHeight = probe->getHeight();
	delete probe;

	int32 count = 0;

	for (int32 index = 0; index < _totalNumButtons; index++) {
		if (_buttonSpecs[index].text != "^") {
			_buttonSpecs[index].width = _menuWidth;

			SidneyButton *button = new SidneyButton();

			_buttons.push_back(button);
			button->init(&_buttonSpecs[index], _target);
			button->setMenu(this);
			count++;
		}
	}

	_numButtons = count;
	return count;
}

void SidneyMenu::layoutItems() {
	const Point *smallSize = g_engine->getSpriteSize(_smallSpacer);
	int32 smallHeight = smallSize->y;
	const Point *largeSize = g_engine->getSpriteSize(_largeSpacer);
	int32 largeHeight = largeSize->y;
	int32 buttonIndex = 0;
	int32 positionY = 0;
	int32 spacerIndex = 0;

	for (int32 index = 0; index < _totalNumButtons; index++) {
		if (spacerIndex >= kSpacerCount) {
			warning("SidneyMenu::layoutItems(): spacer index %d out of range", spacerIndex);
			break;
		}

		GAutoSprite *spacerSprite = &_spacerSprites[spacerIndex];
		SpriteControl *spacer = _spacers[spacerIndex];

		if (_buttonSpecs[index].text != "^") {
			spacerSprite->create("SmallSpacerMenuSprite", _menuWidth - 2, smallHeight, 0);
			tileSprite(spacerSprite, _smallSpacer, _menuWidth - 2);

			Point spacerPosition(1, positionY);

			spacer->setSprite(&spacerPosition, spacerSprite->getHandle());

			if (!spacer->isVisible())
				spacer->setVisible(true);

			addChildLast(spacer, true);
			spacerIndex++;
			positionY += smallHeight;

			Point buttonPosition(0, positionY);

			_buttons[buttonIndex]->moveTo(&buttonPosition);
			addChildLast(_buttons[buttonIndex], true);
			positionY += _buttonHeight;
			buttonIndex++;
		} else {
			spacerSprite->create("LargeSpacerMenuSprite", _menuWidth - 2, largeHeight, 0);
			tileSprite(spacerSprite, _largeSpacer, _menuWidth - 2);

			Point spacerPosition(1, positionY);

			spacer->setSprite(&spacerPosition, spacerSprite->getHandle());

			if (!spacer->isVisible())
				spacer->setVisible(true);

			addChildLast(spacer, true);
			spacerIndex++;
			positionY += largeHeight;
		}
	}

	fitToChildren(false);
}

void SidneyMenu::setMenuName(SidneyMenuName *menuName) {
	_menuName = menuName;

	Point position(menuName->getRect().left, menuName->getRect().bottom);

	moveTo(&position);
}

void SidneyMenu::enableButton(int index) {
	if (index < 1 || index > (int)_buttons.size()) {
		warning("SidneyMenu::enableButton(): button index %d out of range", index);
		return;
	}

	_buttons[index - 1]->setActive(true);
}

void SidneyMenu::disableButton(int index) {
	if (index < 1 || index > (int)_buttons.size()) {
		warning("SidneyMenu::disableButton(): button index %d out of range", index);
		return;
	}

	_buttons[index - 1]->setActive(false);
}

int SidneyMenu::onLeftUp(const Point *point) {
	int result = forwardPointEvent(point, &EventHandler::onLeftUp);

	if (!result)
		return containsPoint(point) ? 1 : 0;

	return result;
}

int SidneyMenu::onMouseMove(const Point *point) {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	if (containsPoint(point)) {
		if (!interfaceMgr->_mouseCaptured)
			interfaceMgr->setMouseCapture(this);
	} else {
		if (!_menuName->containsPoint(point) && _visible)
			hide();

		interfaceMgr->releaseMouseCaptureIf(this);
	}

	return forwardPointEvent(point, &EventHandler::onMouseMove);
}

void SidneyMenu::tileSprite(GAutoSprite *destination, int sprite, int32 width) {
	for (int32 x = 0; x < width; x++) {
		Point position(x, 0);

		g_engine->blitSprite(destination->getHandle(), sprite, &position, nullptr, nullptr);
	}
}

} // End of namespace Gk3
