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
#include "gk3/config/config.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/cursors.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/zoom_window.h"

namespace Gk3 {

ZoomWindow::ZoomWindow() : ParentControl(), GNotifyTarget(), _useOkButton(false), _hMargin(10), _vMargin(10), _width(0), _sidneyFile(nullptr), _trap(nullptr), _owner(nullptr) {
	ClassInfo::registerObject("ZoomWindow", this);
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
	addChildLast(&_sprite, true);
	addChildLast(&_textBox, true);

	Rect rect(0, 0, 5, 5);

	setRect(&rect);
}

ZoomWindow::ZoomWindow(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _sprite(dynamicCtor), _textBox(dynamicCtor), _yesButton(dynamicCtor), _noButton(dynamicCtor), _okButton(dynamicCtor), _appearance(dynamicCtor), _useOkButton(false), _hMargin(0), _vMargin(0), _width(0), _sidneyFile(nullptr), _trap(nullptr), _owner(nullptr) {
	ClassInfo::registerObject("ZoomWindow", this);
}

ZoomWindow::~ZoomWindow() {
	ClassInfo::unregisterObject("ZoomWindow", this);

	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

ClassInfo *ZoomWindow::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("ZoomWindow", 2, 1212, 500, reinterpret_cast<CreateInstanceFunction>(&ZoomWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&ZoomWindow::serializeFieldsCallback), nullptr, 2, parents);
}

void *ZoomWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ZoomWindow", kInstanceKindHeap);
}

void ZoomWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ZoomWindow *ZoomWindow::createInstance() {
	return new ZoomWindow(0);
}

void ZoomWindow::serializeFieldsCallback(ZoomWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ZoomWindow::serializeFields(Persist *persist, int version) {
	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "ZoomWindow");
		persist->comment("member: type=%s, owner type=%s", "TextBox", "ZoomWindow");
		persist->comment("member: type=%s, owner type=%s", "SidneyButton", "ZoomWindow");
		persist->comment("member: type=%s, owner type=%s", "SidneyButton", "ZoomWindow");
		persist->comment("member: type=%s, owner type=%s", "SidneyButton", "ZoomWindow");
	}

	Persist::persistBool(persist, "mUseOKButton", &_useOkButton);
	Persist::persistValue(persist, "mHMargin", &_hMargin);
	Persist::persistValue(persist, "mVMargin", &_vMargin);
	Persist::persistValue(persist, "mWidth", &_width);
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "ZoomWindow");

	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	persist->persistInstanceReference("mpOwner", (void **)&_owner, ClassInfo::findByName("ParentControl"));
}

void ZoomWindow::onNotifyTarget(int code) {
}

void ZoomWindow::setMargins(int32 hMargin, int32 vMargin) {
	_hMargin = hMargin;
	_vMargin = vMargin;
}

void ZoomWindow::setSidneyFile(ConfigFile *sidneyFile) {
	_sidneyFile = sidneyFile;
}

void ZoomWindow::setup(GNotifyTarget *target, ParentControl *owner) {
	if (!_sidneyFile) {
		warning("ZoomWindow::setup(): there is no text file");
		return;
	}

	SidneyButtonSpec spec;

	spec.text = _sidneyFile->getString("YesButton", "");
	spec.width = 40;
	spec.commandId = 3;
	_yesButton.init(&spec, target);
	addChildLast(&_yesButton, true);

	spec.text = _sidneyFile->getString("NoButton", "");
	spec.width = 40;
	spec.commandId = 4;
	_noButton.init(&spec, target);
	addChildLast(&_noButton, true);

	spec.text = _sidneyFile->getString("OKButton", "");
	spec.width = 40;
	spec.commandId = 5;
	_okButton.init(&spec, target);
	addChildLast(&_okButton, true);

	_owner = owner;
}

void ZoomWindow::setUseOkButton(bool useOkButton) {
	_useOkButton = useOkButton;
}

void ZoomWindow::setContent(int sprite, const Common::String &text) {
	const Point *spriteSize = g_engine->getSpriteSize(sprite);
	int32 spriteWidth = spriteSize->x;
	int32 spriteHeight = spriteSize->y;
	int32 contentWidth = spriteWidth + 2 * _hMargin;
	Font *font = g_engine->getFontMgr()->getFont("sid_text_14");
	Rect textRect(0, 0, spriteWidth, g_engine->getScreenSize()->y);
	Common::String unescaped = Gk3Engine::unescapeString(text);

	_textBox.setup(unescaped.c_str(), &textRect, font);

	int32 textHeight = _textBox._yOffset;
	Point size(contentWidth - 2 * _hMargin, textHeight);

	_textBox.setSize(&size);
	_yesButton.getRect().getSize(&size);

	int32 buttonWidth = size.x;
	int32 buttonHeight = size.y;
	int32 totalHeight = buttonHeight + 4 * _vMargin + spriteHeight + textHeight;
	Rect windowRect(0, 0, contentWidth, totalHeight);

	setRect(&windowRect);

	Point position(_hMargin, _vMargin);

	_sprite.moveTo(&position);
	position = Point(_sprite.getRect().left, _sprite.getRect().top);
	_sprite.setSprite(&position, sprite);

	if (!_sprite.isVisible())
		_sprite.setVisible(true);

	position = Point(_hMargin, spriteHeight + 2 * _vMargin);
	_textBox.moveTo(&position);

	if (!_textBox.isVisible())
		_textBox.setVisible(true);

	SidneyButton *lastButton;

	if (_useOkButton) {
		if (_yesButton.isVisible())
			_yesButton.hide();

		if (_noButton.isVisible())
			_noButton.hide();

		position = Point((contentWidth - buttonWidth) >> 1, totalHeight - _vMargin - buttonHeight);
		_okButton.moveTo(&position);
		lastButton = &_okButton;
	} else {
		if (_okButton.isVisible())
			_okButton.hide();

		int32 yesLeft = (contentWidth - (2 * buttonWidth + 50)) >> 1;
		int32 buttonTop = totalHeight - _vMargin - buttonHeight;

		position = Point(yesLeft, buttonTop);
		_yesButton.moveTo(&position);
		position = Point(buttonWidth + yesLeft + 50, buttonTop);
		_noButton.moveTo(&position);

		if (!_yesButton.isVisible())
			_yesButton.setVisible(true);

		lastButton = &_noButton;
	}

	if (!lastButton->isVisible())
		lastButton->setVisible(true);
}

void ZoomWindow::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void ZoomWindow::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	_appearance.draw(surface, clip);
	ParentControl::draw(surface, clip);
}

void ZoomWindow::setVisible(bool visible) {
	if (visible && !_trap) {
		if (!_owner) {
			warning("ZoomWindow::setVisible(): there is no owner control");
			return;
		}

		Point zero(0, 0);

		_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), nullptr, 1);
		_owner->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void ZoomWindow::hide() {
	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

} // End of namespace Gk3
