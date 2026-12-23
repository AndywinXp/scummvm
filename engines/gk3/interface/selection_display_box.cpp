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
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/interface/selection_display_box.h"
#include "gk3/interface/text_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

SelectionDisplayBox::SelectionDisplayBox(int32 x, int32 y, int32 width, int32 height, const Notify *abortNotify) : ParentControl(), GNotifyTarget(), _selectionBar(0xFFFFFF, 0.5f), _trap(nullptr), _font(nullptr) {
	_abortNotify.setTarget(0);
	_abortNotify.setCode(0);

	if (abortNotify) {
		_abortNotify.setTarget(abortNotify->getTarget());
		_abortNotify.setCode(abortNotify->getCode());
	}

	addChildLast(&_selectionBar, true);

	Point origin(0, 0);

	_trap = new MouseTrap(this, &origin, g_engine->getScreenSize(), this, 1);
	InterfaceMgr::getTopOrPendingLayer()->addChildFirst(_trap, true);
	_trap->setVisible(true);
	_font = g_engine->getFontMgr()->getFont("f_arial_t8");
	_appearance.setControl(this);
	_appearance.setBorderSprites("rc_box_corner_tl", "rc_box_corner_br", "rc_box_corner_bl", "rc_box_corner_tr", "rc_box_side", "rc_box_top");
	_appearance.setBackground(8750469, 1.0f);

	Point size(width, height);
	Point position(x, y);

	setSize(&size);
	setPosition(&position);
}

SelectionDisplayBox::SelectionDisplayBox(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _selectionBar(dynamicCtor), _appearance(dynamicCtor), _trap(nullptr), _font(nullptr) {
	_abortNotify.setTarget(0);
	_abortNotify.setCode(0);
}

SelectionDisplayBox::~SelectionDisplayBox() {
	InterfaceMgr::getTopOrPendingLayer()->removeChild(_trap);
	delete _trap;

	for (uint32 i = 0; i < _text.size(); i++)
		delete _text[i];

	_text.clear();
}

SelectionDisplayBox *SelectionDisplayBox::createInstance() {
	return new SelectionDisplayBox(0);
}

void SelectionDisplayBox::serializeFieldsCallback(SelectionDisplayBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SelectionDisplayBox::serializeFields(Persist *persist, int version) {
	persist->persistDeque("mItems", &_items, 1);
	persist->persistPointerDeque("mText", &_text, false, "TextControl");
	Gk3Engine::persistFont(persist, "mpFont", &_font);

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "ColorControl", "SelectionDisplayBox");

	persist->persistInstanceReference("mTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	_abortNotify.persistWithoutAutoSend(persist, "mAbortNotify");

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SelectionDisplayBox");
}

void SelectionDisplayBox::addItem(const TextNotifyEntry &entry) {
	TextControl *text = new TextControl();

	text->setFont(_font);
	text->setText(entry.text.c_str());

	Rect textRect = text->getRect();
	int32 left = _rect.left;
	int32 top = _rect.top;
	int32 right = _rect.right;
	int32 bottom;

	top += _font->getLineExtra() + _items.size() * (_font->getLineHeight() + _font->getLineExtra());
	bottom = top + _font->getLineHeight() + _font->getLineExtra();

	int32 margin = _font->getLineExtra() + g_engine->getSpriteSize(g_engine->getSprite("rc_box_side", 0, 0))->x;

	right -= margin;
	left += margin;
	if (right - left < textRect.right - textRect.left) {
		Rect boxRect = _rect;

		boxRect.left += right + textRect.left - textRect.right - left;
		if (boxRect.left < 2) {
			int32 difference = 2 - boxRect.left;

			boxRect.left = 2;
			boxRect.right += difference;
			if (boxRect.right - 2 > g_engine->getScreenWidth() - 2)
				boxRect.right = 2 * boxRect.right - g_engine->getScreenWidth();
		}

		setRect(&boxRect);
		left = margin + boxRect.left;
		right = boxRect.right - margin;

		for (uint32 i = 0; i < _text.size(); i++) {
			Rect existing = _text[i]->getRect();

			existing.left = left;
			existing.right = right;
			_text[i]->setRect(&existing);
			_text[i]->setCentered(true, 1);
		}
	}

	Rect placed(left, top, right, bottom);

	text->setRect(&placed);
	text->setCentered(true, 1);
	text->setVisible(true);
	_items.push_back(entry);
	_text.push_back(text);
	addChildLast(text, true);

	Point size(_rect.right - _rect.left, _items.size() * (_font->getLineHeight() + _font->getLineExtra()) + 2 * _font->getLineExtra());

	setSize(&size);
}

void SelectionDisplayBox::onNotifyTarget(int code) {
	if (code == 0x4D4F5554)
		g_engine->postNotify(&_abortNotify);
}

void SelectionDisplayBox::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void SelectionDisplayBox::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

int SelectionDisplayBox::onMouseMove(const Point *point) {
	uint32 index = 0;
	while (index < _text.size()) {
		if (_text[index]->containsPoint(point))
			break;

		index++;
	}

	if (index < _text.size()) {
		int32 rowHeight = _font->getLineHeight() + _font->getLineExtra();
		int32 top = _rect.top + _font->getLineExtra() + index * rowHeight;
		Rect bar(_rect.left + _font->getLineExtra(), top, _rect.right - _font->getLineExtra(), top + rowHeight);

		_selectionBar.setRect(&bar);

		if (!_selectionBar.isVisible())
			_selectionBar.setVisible(true);
	}

	if (index >= _text.size() && _selectionBar.isVisible())
		_selectionBar.hide();

	return 1;
}

int SelectionDisplayBox::onLeftUp(const Point *point) {
	for (uint32 i = 0; i < _text.size(); i++) {
		if (_text[i]->containsPoint(point)) {
			g_engine->postNotify(&_items[i].notify);
			return 1;
		}
	}

	return 0;
}

} // End of namespace Gk3
