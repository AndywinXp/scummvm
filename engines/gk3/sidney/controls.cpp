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

#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/widgets.h"
#include "gk3/sidney/window.h"

namespace Gk3 {

SidneyMenu::SidneyMenu() : ParentControl(g_engine->getScreenRect()), _totalNumButtons(0), _numButtons(0), _menuWidth(0), _buttonHeight(0), _target(nullptr), _smallSpacer(0), _largeSpacer(0), _menuName(nullptr) {
	ClassInfo::registerObject("SidneyMenu", this);

	for (int index = 0; index < kSpacerCount; index++)
		_spacers.push_back(new SpriteControl());

	for (int index = 0; index < kSpacerCount; index++)
		_spacers[index]->clearSprite();
}

SidneyMenu::SidneyMenu(int dynamicCtor) : ParentControl(dynamicCtor), _totalNumButtons(0), _numButtons(0), _menuWidth(0), _buttonHeight(0), _target(nullptr), _smallSpacer(0), _largeSpacer(0), _menuName(nullptr) {
	ClassInfo::registerObject("SidneyMenu", this);
}

SidneyMenu::~SidneyMenu() {
	ClassInfo::unregisterObject("SidneyMenu", this);

	for (uint32 index = 0; index < _buttons.size(); index++)
		delete _buttons[index];

	for (uint32 index = 0; index < _spacers.size(); index++)
		delete _spacers[index];

	for (int index = 0; index < kSpacerCount; index++)
		_spacerSprites[index].release();
}

ClassInfo *SidneyMenu::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("SidneyMenu", 1, 456, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMenu::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMenu::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyMenu::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMenu", kInstanceKindHeap);
}

void SidneyMenu::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

SidneyMenuName::SidneyMenuName() : SpriteControl(), _mode(1), _menu(nullptr) {
	ClassInfo::registerObject("SidneyMenuName", this);
}

SidneyMenuName::SidneyMenuName(const Rect *rect, int mode) : SpriteControl(rect), _mode(mode), _menu(nullptr) {
	ClassInfo::registerObject("SidneyMenuName", this);
}

SidneyMenuName::SidneyMenuName(int dynamicCtor) : SpriteControl(dynamicCtor), _mode(0), _menu(nullptr) {
	ClassInfo::registerObject("SidneyMenuName", this);
}

SidneyMenuName::~SidneyMenuName() {
	ClassInfo::unregisterObject("SidneyMenuName", this);

	_disabledSprite.release();
	_enabledSprite.release();
}

ClassInfo *SidneyMenuName::initClassInfo() {
	static const char *const parents[] = {"SpriteControl"};

	return new ClassInfo("SidneyMenuName", 2, 104, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMenuName::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMenuName::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyMenuName::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMenuName", kInstanceKindHeap);
}

void SidneyMenuName::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyMenuName *SidneyMenuName::createInstance() {
	return new SidneyMenuName(0);
}

void SidneyMenuName::serializeFieldsCallback(SidneyMenuName *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMenuName::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mMode", &_mode, &defaultZero);
	persist->persistInstanceReference("mMenu", (void **)&_menu, ClassInfo::findByName("SidneyMenu"));
	Persist::persistString(persist, "mText", &_text);
	_enabledSprite.persist(persist, "mEnabledSprite");
	_disabledSprite.persist(persist, "mDisabledSprite");

	if (!persist->isSaving()) {
		if (!_text.empty())
			renderSprites();
	}
}

void SidneyMenuName::setText(const char *text) {
	_text = text;
	createSprites();
	renderSprites();

	if (_mode == 1)
		showEnabled();
	else
		showDisabled();
}

void SidneyMenuName::showDisabled() {
	_mode = 0;

	Point position(_rect.left, _rect.top);

	setSprite(&position, _disabledSprite.getHandle());
}

void SidneyMenuName::showEnabled() {
	Point position(_rect.left, _rect.top);

	_mode = 1;
	setSprite(&position, _enabledSprite.getHandle());
}

void SidneyMenuName::setMenu(SidneyMenu *menu) {
	_menu = menu;
}

void SidneyMenuName::createSprites() {
	int barHandle = g_engine->getSprite("s_bar_stretch", 0, 0);
	const Point *barSize = g_engine->getSpriteSize(barHandle);
	int32 barHeight = barSize->y;
	Point textSize;
	Font *font = g_engine->getFontMgr()->getFont("sid_emb_10");

	font->measureString(&textSize, _text.c_str(), -1);

	int arrowHandle = g_engine->getSprite("s_dwnarw", 0, 0);
	const Point *arrowSize = g_engine->getSpriteSize(arrowHandle);
	int32 width = arrowSize->x + textSize.x + 18;

	_enabledSprite.create("EnabledSprite", width, barHeight, 0);
	_disabledSprite.create("DisabledSprite", width, barHeight, 0);

	Rect rect(0, 0, width, barHeight);

	setRect(&rect);
}

void SidneyMenuName::renderSprites() {
	int barHandle = g_engine->getSprite("s_bar_stretch", 0, 0);
	const Point *barSize = g_engine->getSpriteSize(barHandle);
	int32 barHeight = barSize->y;
	Font *enabledFont = g_engine->getFontMgr()->getFont("sid_emb_10");
	Font *disabledFont = g_engine->getFontMgr()->getFont("sid_no_emb_10");
	Point textSize;

	enabledFont->measureString(&textSize, _text.c_str(), -1);

	int arrowHandle = g_engine->getSprite("s_dwnarw", 0, 0);
	int arrowDisabledHandle = g_engine->getSprite("s_dwnarw_noemb", 0, 0);
	const Point *arrowSize = g_engine->getSpriteSize(arrowHandle);
	int32 width = arrowSize->x + textSize.x + 18;

	for (int32 x = 0; x < width; x++) {
		Point position(x, 0);

		g_engine->blitSprite(_enabledSprite.getHandle(), barHandle, &position, nullptr, nullptr);
		g_engine->blitSprite(_disabledSprite.getHandle(), barHandle, &position, nullptr, nullptr);
	}

	Rect clip(0, 1, width, barHeight - 2);
	Point textPosition(8, 0);

	if (g_engine->isChineseBuild()) {
		clip.bottom = barHeight + 3;
		textPosition.y = -3;
	}

	if (g_engine->isChineseBuild())
		g_engine->setTextEmbossMode(1);

	enabledFont->drawString(_enabledSprite.getHandle(), &textPosition, 4, _text.c_str(), -1, &clip, nullptr);

	if (g_engine->isChineseBuild())
		g_engine->setTextEmbossMode(2);

	disabledFont->drawString(_disabledSprite.getHandle(), &textPosition, 4, _text.c_str(), -1, &clip, nullptr);

	if (g_engine->isChineseBuild())
		g_engine->setTextEmbossMode(0);

	Point arrowPosition(textSize.x + 11, 3);

	g_engine->blitSprite(_enabledSprite.getHandle(), arrowHandle, &arrowPosition, nullptr, nullptr);
	g_engine->blitSprite(_disabledSprite.getHandle(), arrowDisabledHandle, &arrowPosition, nullptr, nullptr);
}

int SidneyMenuName::onMouseMove(const Point *point) {
	if (_mode != 1)
		return 0;

	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	if (!containsPoint(point)) {
		if (_menu->containsPoint(point)) {
			interfaceMgr->releaseMouseCaptureIf(this);
			interfaceMgr->setMouseCapture(_menu);
		} else {
			if (_menu->isVisible())
				_menu->hide();

			interfaceMgr->releaseMouseCaptureIf(this);
		}

		return 1;
	}

	Control *captured = interfaceMgr->_mouseCaptured;

	if (!captured) {
		interfaceMgr->setMouseCapture(this);

		if (!_menu->isVisible())
			_menu->setVisible(true);
	} else if (captured != this) {
		interfaceMgr->releaseMouseCaptureIf(captured);
		interfaceMgr->setMouseCapture(this);

		if (!_menu->isVisible())
			_menu->setVisible(true);
	}

	return 1;
}

SidneyStickyButton::SidneyStickyButton() : SidneyButton(), _active(false) {
	ClassInfo::registerObject("SidneyStickyButton", this);
}

SidneyStickyButton::SidneyStickyButton(int dynamicCtor) : SidneyButton(dynamicCtor), _active(false) {
	ClassInfo::registerObject("SidneyStickyButton", this);
}

SidneyStickyButton::~SidneyStickyButton() {
	ClassInfo::unregisterObject("SidneyStickyButton", this);
}

ClassInfo *SidneyStickyButton::initClassInfo() {
	static const char *const parents[] = {"SidneyButton"};

	return new ClassInfo("SidneyStickyButton", 1, 232, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyStickyButton::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyStickyButton::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyStickyButton::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyStickyButton", kInstanceKindHeap);
}

void SidneyStickyButton::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyStickyButton *SidneyStickyButton::createInstance() {
	return new SidneyStickyButton(0);
}

void SidneyStickyButton::serializeFieldsCallback(SidneyStickyButton *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyStickyButton::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mActive", &_active, &defaultFalse);
}

int SidneyStickyButton::onLeftUp(const Point *point) {
	int result = 0;

	if (_mode == 2 || _mode == 3) {
		InterfaceMgr *interfaceMgr = g_engine->getInterfaceMgr();

		if (interfaceMgr->_mouseCaptured == this) {
			if (isPixelOpaque(point)) {
				_mode = 0;
				updateSprite();
				result = 1;
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 1;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 0;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 1;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				_active = true;
				_mode = 0;
				g_engine->postNotify(&_notify);

				if (_menu && _menu->isVisible())
					_menu->hide();
			} else {
				_mode = 0;
				result = 1;
			}

			interfaceMgr->releaseMouseCapture();
		} else {
			_mode = 0;
		}

		updateSprite();
	}

	return result;
}

void SidneyStickyButton::enable() {
	_active = true;
	updateSprite();
}

void SidneyStickyButton::clearActive() {
	_active = false;
	updateSprite();
}

void SidneyStickyButton::updateSprite() {
	int sprite;

	switch (_mode) {
	case 0:
		sprite = _active ? _downSprite : _upSprite;

		if (!sprite)
			sprite = _upSprite;

		break;
	case 1:
	case 3:
		sprite = _active ? _downSprite : _hoverSprite;

		if (!sprite)
			sprite = _upSprite;

		break;
	case 2:
		sprite = _downSprite;

		if (!sprite)
			sprite = _upSprite;

		break;
	case 4:
		sprite = _disabledSprite;

		if (!sprite) {
			if (_visible)
				hide();

			sprite = _upSprite;
		}

		break;
	default:
		sprite = _upSprite;

		break;
	}

	Point position(_rect.left, _rect.top);

	setSprite(&position, sprite);
}

void SidneyStickyButton::invalidate() {
	updateSprite();
	Control::invalidate();
}

SidneyTitleBar::SidneyTitleBar() : TitleBar() {
	ClassInfo::registerObject("SidneyTitleBar", this);

	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
}

SidneyTitleBar::SidneyTitleBar(int dynamicCtor) : TitleBar(dynamicCtor), _appearance(dynamicCtor) {
	ClassInfo::registerObject("SidneyTitleBar", this);
}

SidneyTitleBar::~SidneyTitleBar() {
	ClassInfo::unregisterObject("SidneyTitleBar", this);
}

ClassInfo *SidneyTitleBar::initClassInfo() {
	static const char *const parents[] = {"TitleBar"};

	return new ClassInfo("SidneyTitleBar", 1, 648, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyTitleBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyTitleBar::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyTitleBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyTitleBar", kInstanceKindHeap);
}

void SidneyTitleBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyTitleBar *SidneyTitleBar::createInstance() {
	return new SidneyTitleBar(0);
}

void SidneyTitleBar::serializeFieldsCallback(SidneyTitleBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyTitleBar::serializeFields(Persist *persist, int version) {
	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyTitleBar");
}

void SidneyTitleBar::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	_appearance.draw(surface, clip);
	ParentControl::draw(surface, clip);
}

void SidneyTitleBar::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

SidneyTextControl::SidneyTextControl() : TextControl(), _hCenter(false), _vCenter(false), _rightJustify(false), _yAdjust(0) {
	ClassInfo::registerObject("SidneyTextControl", this);

	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

SidneyTextControl::SidneyTextControl(int dynamicCtor) : TextControl(dynamicCtor), _appearance(dynamicCtor), _hCenter(false), _vCenter(false), _rightJustify(false), _yAdjust(0) {
	ClassInfo::registerObject("SidneyTextControl", this);
}

SidneyTextControl::~SidneyTextControl() {
	ClassInfo::unregisterObject("SidneyTextControl", this);
}

ClassInfo *SidneyTextControl::initClassInfo() {
	static const char *const parents[] = {"TextControl"};

	return new ClassInfo("SidneyTextControl", 1, 148, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyTextControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyTextControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyTextControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyTextControl", kInstanceKindHeap);
}

void SidneyTextControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyTextControl *SidneyTextControl::createInstance() {
	return new SidneyTextControl(0);
}

void SidneyTextControl::serializeFieldsCallback(SidneyTextControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyTextControl::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int32 defaultZeroInt = 0;

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyTextControl");

	Persist::persistBool(persist, "mHCenter", &_hCenter, &defaultFalse);
	Persist::persistBool(persist, "mVCenter", &_vCenter, &defaultFalse);
	Persist::persistBool(persist, "mRightJustify", &_rightJustify, &defaultFalse);
	Persist::persistValue(persist, "mYAdjust", &_yAdjust, &defaultZeroInt);
}

void SidneyTextControl::setText(const char *text) {
	_text = text;

	Point size(0, 0);

	if (*text) {
		if (_font)
			_font->measureString(&size, _text.c_str(), -1);
		else
			warning("SidneyTextControl::setText(): the control has no font");
	}

	if (_rect != defaultHotSpotRect) {
		Point newSize(_rect.right - _rect.left, _rect.bottom - _rect.top);

		if (newSize.x < size.x)
			newSize.x = size.x;

		if (newSize.y < size.y)
			newSize.y = size.y;

		setSize(&newSize);
	} else {
		Rect rect(0, 0, size.x, size.y);

		setRect(&rect);
	}
}

void SidneyTextControl::setHighlighted(bool highlighted) {
	if (highlighted)
		_appearance.setBorderSprites("s_box_corner_tl_l", "s_box_corner_br_l", "s_box_corner_bl_l", "s_box_corner_tr_l", "s_box_side_l", "s_box_top_l");
	else
		_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");

	_appearance.renderBox();
	invalidate();
}

void SidneyTextControl::setBorderWidth(int32 width) {
	_borderWidth = width;
}

void SidneyTextControl::setCentering(bool center, bool horizontal, bool vertical, int32 adjustY) {
	_center = center;
	_hCenter = horizontal;
	_vCenter = vertical;
	_yAdjust = adjustY;
}

void SidneyTextControl::setRightJustify(bool rightJustify) {
	_rightJustify = rightJustify;
}

void SidneyTextControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	_appearance.draw(surface, clip);

	const char *text = _text.c_str();
	int32 fitLength = getFittingLength(text, -1);

	if (fitLength <= 0)
		return;

	Rect rect = _rect;
	Point position(rect.left, rect.top);
	Point size(0, 0);

	if (*text) {
		_font->measureString(&size, text, -1);

		if (_hCenter && _vCenter) {
			position.x += (rect.right - size.x - rect.left) / 2;
			position.y += _yAdjust + (rect.bottom - rect.top - size.y) / 2;
		} else if (!_vCenter) {
			if (_hCenter)
				position.x += (rect.right - size.x - rect.left) / 2;
			else if (_rightJustify)
				position.x += rect.right - _borderWidth - size.x - rect.left;
			else
				position.x += _borderWidth;
		} else {
			if (_rightJustify)
				position.x += rect.right - _borderWidth - size.x - rect.left;
			else
				position.x += _borderWidth;

			position.y += _yAdjust + (rect.bottom - rect.top - size.y) / 2;
		}
	}

	RectList clipped;

	if (clip->clip(&rect, &clipped)) {
		for (uint32 i = 0; i < clipped.getCount(); i++) {
			if (_center) {
				Rect textRect(position.x, position.y, size.x + position.x, size.y + position.y - (g_engine->isChineseBuild() ? 0 : 1));
				Rect visible;

				if (!visible.intersect(&clipped.getRect(i), &textRect))
					visible = Rect(0, 0, 0, 0);

				if (visible.left < visible.right && visible.top < visible.bottom)
					_font->drawString(surface, &position, 4, text, fitLength, &visible, nullptr);
			} else {
				_font->drawString(surface, &position, 4, text, fitLength, &clipped.getRect(i), nullptr);
			}
		}
	}

	clipped.clear();
}

void SidneyTextControl::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

SidneyStatusMessage::SidneyStatusMessage() : _flash(false), _startTime(0), _flashRate(0), _flashFont(false) {
	ClassInfo::registerObject("SidneyStatusMessage", this);

	_startTime = g_engine->getTime();
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);

	Point size(220, 17);

	_textControl.setSize(&size);
	_textControl.setFontByName("sid_text_14_grn");
	_textControl.setCentering(true, true, true, 1);
	addChildLast(&_textControl, true);
}

SidneyStatusMessage::SidneyStatusMessage(int dynamicCtor) : ParentControl(dynamicCtor), _textControl(dynamicCtor), _flash(false), _startTime(0), _flashRate(0), _flashFont(false), _appearance(dynamicCtor) {
	ClassInfo::registerObject("SidneyStatusMessage", this);
}

SidneyStatusMessage::~SidneyStatusMessage() {
	ClassInfo::unregisterObject("SidneyStatusMessage", this);
}

ClassInfo *SidneyStatusMessage::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("SidneyStatusMessage", 1, 428, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyStatusMessage::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyStatusMessage::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyStatusMessage::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyStatusMessage", kInstanceKindHeap);
}

void SidneyStatusMessage::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyStatusMessage *SidneyStatusMessage::createInstance() {
	return new SidneyStatusMessage(0);
}

void SidneyStatusMessage::serializeFieldsCallback(SidneyStatusMessage *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyStatusMessage::serializeFields(Persist *persist, int version) {
	const bool defaultBoolFalse = false;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistString(persist, "mText", &_text);
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "SidneyStatusMessage");
	Persist::persistBool(persist, "mFlash", &_flash, &defaultBoolFalse);
	Persist::persistValue(persist, "mStartTime", &_startTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mFlashRate", &_flashRate, &defaultZeroUnsigned);
	Persist::persistBool(persist, "mFlashFont", &_flashFont, &defaultBoolFalse);
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyStatusMessage");
}

void SidneyStatusMessage::place(int32 x, int32 y) {
	Point size(248, 44);

	setSize(&size);

	if (x == -1)
		x = (SidneyMgr::kAreaWidth - 248) / 2;

	if (y == -1)
		y = (SidneyMgr::kAreaHeight - 44) / 2;

	Point position(x, y);

	moveTo(&position);

	Point textPosition(x + 14, y + 13);

	_textControl.moveTo(&textPosition);

	if (!_textControl.isVisible())
		_textControl.setVisible(true);
}

void SidneyStatusMessage::setMessage(const char *text) {
	_text = text;
	_textControl.setText(_text.c_str());
}

void SidneyStatusMessage::setFlash(bool flash, uint32 rate) {
	_flash = flash;
	_flashRate = rate;

	if (!flash) {
		_textControl.setFontByName("sid_text_14_grn");
		invalidate();
		_flashFont = false;
	}
}

void SidneyStatusMessage::update(uint32 now) {
	if (!_flash)
		return;

	if (now - _startTime < _flashRate)
		return;

	if (_flashFont) {
		_textControl.setFontByName("sid_text_14_grn");
		invalidate();
		_flashFont = false;
	} else {
		_textControl.setFontByName("sid_text_14");
		invalidate();
		_flashFont = true;
	}

	_startTime = now;
}

void SidneyStatusMessage::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void SidneyStatusMessage::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	_appearance.draw(surface, clip);
	ParentControl::draw(surface, clip);
}

SidneyMessageBox::SidneyMessageBox() : ParentControl(), GNotifyTarget(), _hMargin(10), _vMargin(8), _width(250), _trap(nullptr), _owner(nullptr) {
	ClassInfo::registerObject("SidneyMessageBox", this);

	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);

	SidneyButtonSpec spec;

	spec.text = "OK";
	_button.init(&spec, static_cast<GNotifyTarget *>(this));
	addChildLast(&_textBox, true);
	addChildLast(&_button, true);
}

SidneyMessageBox::SidneyMessageBox(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _button(dynamicCtor), _textBox(dynamicCtor), _hMargin(0), _vMargin(0), _width(0), _appearance(dynamicCtor), _trap(nullptr), _owner(nullptr) {
	ClassInfo::registerObject("SidneyMessageBox", this);
}

SidneyMessageBox::~SidneyMessageBox() {
	ClassInfo::unregisterObject("SidneyMessageBox", this);

	removeChild(&_textBox);
	removeChild(&_button);

	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

ClassInfo *SidneyMessageBox::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneyMessageBox", 2, 692, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMessageBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMessageBox::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyMessageBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMessageBox", kInstanceKindHeap);
}

void SidneyMessageBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyMessageBox *SidneyMessageBox::createInstance() {
	return new SidneyMessageBox(0);
}

void SidneyMessageBox::serializeFieldsCallback(SidneyMessageBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMessageBox::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "SidneyMessageBox");
	persist->comment("member: type=%s, owner type=%s", "TextBox", "SidneyMessageBox");
	Persist::persistString(persist, "myMessage", &_message);
	Persist::persistValue(persist, "mHMargin", &_hMargin, &defaultZero);
	Persist::persistValue(persist, "mVMargin", &_vMargin, &defaultZero);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyMessageBox");
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	persist->persistInstanceReference("mpOwner", (void **)&_owner, ClassInfo::findByName("ParentControl"));
}

void SidneyMessageBox::setMargins(int32 hMargin, int32 vMargin) {
	_hMargin = hMargin;
	_vMargin = vMargin;
}

void SidneyMessageBox::setOwner(ParentControl *owner) {
	_owner = owner;
	setMessage(" ");

	if (!_textBox.isVisible())
		_textBox.setVisible(true);
}

void SidneyMessageBox::setMessage(const Common::String &message) {
	_message = message;

	Rect textRect(0, 0, _width - 2 * _hMargin, g_engine->getScreenHeight());
	Font *font = g_engine->getFontMgr()->getFont("sid_text_14");

	_textBox.setup(_message.c_str(), &textRect, font);

	int32 textHeight = _textBox._yOffset;
	Point textSize(_width - 2 * _hMargin, textHeight);

	_textBox.setSize(&textSize);

	int32 buttonHeight = _button.getRect().bottom - _button.getRect().top;
	int32 buttonWidth = _button.getRect().right - _button.getRect().left;
	int32 totalHeight = textHeight + buttonHeight + 2 * _vMargin + _vMargin;
	Rect rect(0, 0, _width, totalHeight);

	setRect(&rect);

	Point textPosition(_hMargin, _vMargin);

	_textBox.moveTo(&textPosition);

	Point buttonPosition((_width - buttonWidth) / 2, totalHeight - _vMargin - buttonHeight);

	_button.moveTo(&buttonPosition);
}

void SidneyMessageBox::setCentered(bool centered) {
	_textBox._center = centered;
}

void SidneyMessageBox::setButtonVisible(bool visible) {
	if (visible) {
		if (!_button.isVisible())
			_button.setVisible(true);
	} else {
		if (_button.isVisible())
			_button.hide();
	}
}

void SidneyMessageBox::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void SidneyMessageBox::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

void SidneyMessageBox::onNotifyTarget(int code) {
	if (!code)
		hide();
}

void SidneyMessageBox::setVisible(bool visible) {
	if (visible && !_trap) {
		Point origin(0, 0);

		_trap = new MouseTrap(static_cast<GNotifyTarget *>(this), &origin, g_engine->getScreenSize(), nullptr, 1);
		_owner->addChildAfter(this, _trap, true);
		_trap->setVisible(true);

		SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
		const Point &sidneyOrigin = sidneyMgr->getOrigin();
		Rect dirtyRect(sidneyOrigin.x, sidneyOrigin.y, sidneyOrigin.x + SidneyMgr::kAreaWidth, sidneyOrigin.y + SidneyMgr::kAreaHeight);

		g_engine->addDirtyRect(&dirtyRect);
	}

	Control::setVisible(visible);
}

void SidneyMessageBox::hide() {
	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

SidneyWindow::SidneyWindow() : ParentControl(), _bitmap(0), _control(nullptr), _commandId(0), _notify(0, 0), _highlightable(false), _highlighted(false), _selected(false) {
	ClassInfo::registerObject("SidneyWindow", this);

	_titleText.setFontByName("sid_text_14");
	_titleText.setBorderWidth(8);
	_titleText.setCentering(true, false, true, 2);
	_titleText.setRightJustify(true);
	addChildLast(&_titleText, true);
	addChildLast(&_bitmapSprite, true);
	addChildLast(&_bodyText, true);
	addChildLast(&_frame, true);
}

SidneyWindow::SidneyWindow(int dynamicCtor) : ParentControl(dynamicCtor), _bitmap(0), _bodyText(dynamicCtor), _titleText(dynamicCtor), _frame(dynamicCtor), _bitmapSprite(dynamicCtor), _control(nullptr), _commandId(0), _notify(0, 0), _highlightable(false), _highlighted(false), _selected(false) {
	ClassInfo::registerObject("SidneyWindow", this);
}

SidneyWindow::~SidneyWindow() {
	ClassInfo::unregisterObject("SidneyWindow", this);
}

ClassInfo *SidneyWindow::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("SidneyWindow", 1, 724, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyWindow::serializeFieldsCallback), nullptr, 1, parents);
}

void *SidneyWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyWindow", kInstanceKindHeap);
}

void SidneyWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyWindow *SidneyWindow::createInstance() {
	return new SidneyWindow(0);
}

void SidneyWindow::serializeFieldsCallback(SidneyWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyWindow::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const bool defaultFalse = false;

	Persist::persistString(persist, "mTitle", &_title);
	persist->persistSpriteHandle("mBitmap", &_bitmap, &defaultSpriteHandle);

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "TextBox", "SidneyWindow");
		persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "SidneyWindow");
		persist->comment("member: type=%s, owner type=%s", "SidneyControl", "SidneyWindow");
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyWindow");
	}

	persist->persistInstanceReference("mpControl", (void **)&_control, ClassInfo::findByName("Control"));
	Persist::persistValue(persist, "mCommandID", &_commandId);
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistBool(persist, "mHighlightable", &_highlightable, &defaultFalse);
	Persist::persistBool(persist, "mHighlighted", &_highlighted, &defaultFalse);
	Persist::persistBool(persist, "mSelected", &_selected, &defaultFalse);
}

void SidneyWindow::init(int32 left, int32 top, int32 right, int32 bodyBottom, GNotifyTarget *target) {
	Rect windowRect(left, top, right, bodyBottom + 18);

	setRect(&windowRect);

	if (target) {
		_notify.setTarget(target->getHandle());
		_notify.setCode(_commandId);
	}

	Rect titleRect(left, top, right, top + 18);

	_titleText.setRect(&titleRect);
	_titleText.setVisible(true);

	Rect frameRect(left, top, right, bodyBottom);

	_frame.setRect(&frameRect);

	Point framePosition(left, top + 17);

	_frame.moveTo(&framePosition);
	_frame.setVisible(true);

	if (_bitmap)
		_bitmapSprite.setVisible(true);
}

void SidneyWindow::setBodySize(int32 width, int32 height) {
	Rect windowRect(_rect.left, _rect.top, _rect.left + width, _rect.top + height + 18);

	setRect(&windowRect);

	Rect current = _rect;
	Rect titleRect(current.left, current.top, current.right, current.top + 18);

	_titleText.setRect(&titleRect);
	setTitle(_title.c_str());

	Rect frameRect(current.left, current.top, current.right, current.bottom);

	_frame.setRect(&frameRect);

	Point framePosition(current.left, current.top + 17);

	_frame.moveTo(&framePosition);
}

void SidneyWindow::setTitle(const char *title) {
	_title = title;
	_titleText.setText(_title.c_str());
}

void SidneyWindow::setTitleAlignment(int alignment) {
	if (alignment == 8) {
		_titleText.setCentering(true, false, true, 2);
		_titleText.setRightJustify(true);
	} else {
		_titleText.setCentering(true, alignment != 56, true, 2);
		_titleText.setRightJustify(false);
	}
}

void SidneyWindow::setBitmap(int sprite) {
	_bitmap = sprite;

	if (_bodyText.isVisible())
		_bodyText.hide();

	if (_control && _control->isVisible())
		_control->hide();

	const Point *spriteSize = g_engine->getSpriteSize(_bitmap);
	Point position(_rect.left + (_rect.right - _rect.left - spriteSize->x) / 2, (_rect.bottom - _rect.top - spriteSize->y - 20) / 2 + _rect.top + 17);

	_bitmapSprite.setSprite(&position, _bitmap);

	if (!_bitmapSprite.isVisible())
		_bitmapSprite.setVisible(true);
}

void SidneyWindow::setText(const char *text) {
	if (_bitmap) {
		if (_bitmapSprite.isVisible())
			_bitmapSprite.hide();
	}

	if (_control && _control->isVisible())
		_control->hide();

	Rect frameRect = _frame.getRect();

	_bodyText.setup(text, &frameRect, g_engine->getFontMgr()->getFont("sid_text_14"));

	int32 frameHeight = frameRect.bottom - frameRect.top;
	int32 textHeight = _bodyText._yOffset;
	Point size(frameRect.right - frameRect.left, textHeight);

	_bodyText.setSize(&size);

	Point position(frameRect.left, frameRect.top + (frameHeight - textHeight) / 2);

	_bodyText.moveTo(&position);

	if (!_bodyText.isVisible())
		_bodyText.setVisible(true);
}

void SidneyWindow::setHighlightable(bool highlightable) {
	_highlightable = highlightable;
}

void SidneyWindow::setCommandId(int commandId) {
	_commandId = commandId;
}

void SidneyWindow::setSelected(bool selected) {
	if (_selected != selected) {
		_selected = selected;
		setHighlighted(selected);

		if (_selected)
			g_engine->postNotify(&_notify);
	}
}

void SidneyWindow::setHighlighted(bool highlighted) {
	if (_highlighted != highlighted) {
		_titleText.setHighlighted(highlighted);
		_highlighted = highlighted;
	}
}

int SidneyWindow::onLeftDown(const Point *point) {
	if (!containsPoint(point) || !_highlightable)
		return 0;

	setSelected(true);
	return 1;
}

void SidneyWindow::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
