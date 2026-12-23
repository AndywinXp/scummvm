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
#include "gk3/config/config_file.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/language_chooser.h"
#include "gk3/sidney/sidney_button_spec.h"

namespace Gk3 {

LanguageChooser::LanguageChooser() : ParentControl(), GNotifyTarget(), _sidneyFile(nullptr), _hMargin(10), _vMargin(8), _width(250), _trap(nullptr), _owner(nullptr) {
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
	addChildLast(&_textBox, true);
}

LanguageChooser::LanguageChooser(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _frenchButton(dynamicCtor), _englishButton(dynamicCtor), _latinButton(dynamicCtor), _textBox(dynamicCtor), _appearance(dynamicCtor), _sidneyFile(nullptr), _hMargin(0), _vMargin(0), _width(0), _trap(nullptr), _owner(nullptr) {
}

LanguageChooser::~LanguageChooser() {
	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

LanguageChooser *LanguageChooser::createInstance() {
	return new LanguageChooser(0);
}

void LanguageChooser::serializeFieldsCallback(LanguageChooser *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LanguageChooser::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "LanguageChooser");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "LanguageChooser");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "LanguageChooser");
	persist->comment("member: type=%s, owner type=%s", "TextBox", "LanguageChooser");
	Persist::persistString(persist, "myMessage", &_message);
	Persist::persistValue(persist, "mHMargin", &_hMargin);
	Persist::persistValue(persist, "mVMargin", &_vMargin);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "LanguageChooser");
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	persist->persistInstanceReference("mpOwner", (void **)&_owner, ClassInfo::findByName("ParentControl"));
}

void LanguageChooser::onNotifyTarget(int code) {
}

void LanguageChooser::setup(GNotifyTarget *target, ParentControl *owner) {
	SidneyButtonSpec spec;

	spec.text = _sidneyFile->getString("French", "");
	spec.width = 60;
	spec.commandId = 29;
	_frenchButton.init(&spec, target);
	addChildLast(&_frenchButton, true);
	spec.text = _sidneyFile->getString("English", "");
	spec.width = 60;
	spec.commandId = 30;
	_englishButton.init(&spec, target);
	addChildLast(&_englishButton, true);
	spec.text = _sidneyFile->getString("Latin", "");
	spec.width = 60;
	spec.commandId = 31;
	_latinButton.init(&spec, target);
	addChildLast(&_latinButton, true);
	setMessage("Default Language Chooser Text");

	if (!_textBox.isVisible())
		_textBox.setVisible(true);

	_owner = owner;
}

void LanguageChooser::setMessageCentered(bool centered) {
	_textBox._center = centered;
}

void LanguageChooser::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

void LanguageChooser::setMessage(const Common::String &message) {
	_message = message;

	Rect textRect(0, 0, _width - 2 * _hMargin, g_engine->getScreenHeight());

	_textBox.setup(_message.c_str(), &textRect, g_engine->getFontMgr()->getFont("sid_text_14"));

	int32 textHeight = _textBox._yOffset;
	Point size(_width - 2 * _hMargin, textHeight);

	_textBox.setSize(&size);

	Point buttonSize;

	_frenchButton.getRect().getSize(&buttonSize);

	int32 boxHeight = textHeight + buttonSize.y + 2 * _vMargin + _vMargin;
	Rect boxRect(0, 0, _width, boxHeight);

	setRect(&boxRect);

	Point position(_hMargin, _vMargin);

	_textBox.moveTo(&position);

	int32 buttonTop = boxHeight - _vMargin - buttonSize.y;

	position = Point((_width - 3 * buttonSize.x - 8) >> 1, buttonTop);
	_frenchButton.moveTo(&position);

	int32 frenchLeft = position.x;

	position = Point(buttonSize.x + frenchLeft + 8, buttonTop);
	_englishButton.moveTo(&position);
	position = Point(2 * buttonSize.x + 16 + frenchLeft, buttonTop);
	_latinButton.moveTo(&position);
}

void LanguageChooser::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void LanguageChooser::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

void LanguageChooser::setVisible(bool visible) {
	if (visible && !_trap) {
		if (!_owner) {
			warning("LanguageChooser::setVisible(): there is no owner control");
			return;
		}

		Point zero(0, 0);

		_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), nullptr, 1);
		_owner->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void LanguageChooser::hide() {
	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

} // End of namespace Gk3
