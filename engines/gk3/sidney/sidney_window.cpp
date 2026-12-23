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
#include "gk3/base/g_notify_target.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_window.h"

namespace Gk3 {

SidneyWindow::SidneyWindow() : ParentControl(), _bitmap(0), _control(nullptr), _commandId(0), _notify(0, 0), _highlightable(false), _highlighted(false), _selected(false) {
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
}

SidneyWindow::~SidneyWindow() {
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
