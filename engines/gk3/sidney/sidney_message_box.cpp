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
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_message_box.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

SidneyMessageBox::SidneyMessageBox() : ParentControl(), GNotifyTarget(), _hMargin(10), _vMargin(8), _width(250), _trap(nullptr), _owner(nullptr) {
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
}

SidneyMessageBox::~SidneyMessageBox() {
	removeChild(&_textBox);
	removeChild(&_button);

	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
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

} // End of namespace Gk3
