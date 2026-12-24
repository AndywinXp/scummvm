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
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/list_controls.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int32 kTextBoxMaxLines = 20;

TextControl::TextControl() : Control(), _borderWidth(0), _font(nullptr), _center(false), _centerMethod(1), _blink(false), _blinkOn(false), _blinkStartTime(0), _blinkRate(0) {
	ClassInfo::registerObject("TextControl", this);
}

TextControl::TextControl(int dynamicCtor) : Control(dynamicCtor), _borderWidth(0), _font(nullptr), _center(false), _centerMethod(0), _blink(false), _blinkOn(false), _blinkStartTime(0), _blinkRate(0) {
	ClassInfo::registerObject("TextControl", this);
}

TextControl::~TextControl() {
	ClassInfo::unregisterObject("TextControl", this);
}

void *TextControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TextControl", kInstanceKindHeap);
}

void TextControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *TextControl::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("TextControl", 2, 88, 500, reinterpret_cast<CreateInstanceFunction>(&TextControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&TextControl::serializeFieldsCallback), nullptr, 1, parents);
}

TextControl *TextControl::createInstance() {
	return new TextControl(0);
}

void TextControl::serializeFieldsCallback(TextControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TextControl::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;
	const int defaultCenterMethod = 0;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistString(persist, "mText", &_text);
	Persist::persistValue(persist, "mBorderWidth", &_borderWidth, &defaultZeroInt);
	Gk3Engine::persistFont(persist, "mpFont", &_font);
	Persist::persistBool(persist, "mCenter", &_center, &defaultFalse);
	persist->persistCenterMethod("mCenterMethod", &_centerMethod, &defaultCenterMethod);
	Persist::persistBool(persist, "mBlink", &_blink, &defaultFalse);
	Persist::persistBool(persist, "mBlinkOn", &_blinkOn, &defaultFalse);
	Persist::persistValue(persist, "mBlinkStartTime", &_blinkStartTime, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mBlinkRate", &_blinkRate, &defaultZeroUnsigned);
}

void TextControl::setText(const char *text) {
	_text = text;
	refresh();

	Point size(0, 0);

	if (*text) {
		if (_font)
			_font->measureString(&size, _text.c_str(), -1);
		else
			warning("TextControl::setText(): the control has no font");
	}

	if (_rect != defaultHotSpotRect) {
		setSize(&size);
	} else {
		Rect rect(0, 0, size.x, size.y);

		setRect(&rect);
	}
}

int32 TextControl::getFittingLength(const char *text, int32 length) {
	if (length == -1)
		length = strlen(text);

	if (length && !_font) {
		warning("TextControl::getFittingLength(): the control has no font");
		return 0;
	}

	if (length) {
		int32 width = _rect.right - _rect.left;
		Point size(width, _rect.bottom - _rect.top);
		int32 fitCount;

		_font->measureText(&size, &fitCount, width - 2 * _borderWidth, text, length);
		length = fitCount;
	}

	return length;
}

void TextControl::setFont(Font *font) {
	_font = font;
}

void TextControl::setFontByName(const char *name) {
	setFont(g_engine->getFontMgr()->getFont(name));
}

void TextControl::setCentered(bool center, int method) {
	_center = center;
	_centerMethod = method;
}

void TextControl::setBlink(bool blink, uint32 rate) {
	_blink = blink;
	_blinkRate = rate;
	_blinkStartTime = g_engine->getLayerTime();
	_blinkOn = true;
}

void TextControl::hide() {
	_blink = false;
	setVisible(false);
}

void TextControl::stopBlinkAndHide() {
	_blink = false;

	if (_visible)
		hide();
}

void TextControl::update(uint32 now) {
	if (_blink) {
		if (now - _blinkStartTime >= _blinkRate) {
			if (_blinkOn) {
				if (_visible)
					setVisible(false);

				_blinkOn = false;
			} else {
				if (!_visible)
					setVisible(true);

				_blinkOn = true;
			}

			_blinkStartTime = now;
		}
	}
}

void TextControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	const char *text = _text.c_str();
	int32 fitLength = getFittingLength(text, -1);
	if (fitLength <= 0)
		return;

	Rect rect = _rect;

	if (g_engine->isChineseBuild())
		rect.bottom++;

	Point position(rect.left + _borderWidth, rect.top);
	RectList clipped;
	if (clip->clip(&rect, &clipped)) {
		for (uint32 i = 0; i < clipped.getCount(); i++) {
			if (_center)
				_font->drawTextInRect(surface, &rect, _centerMethod, 27, text, fitLength, &clipped.getRect(i), nullptr);
			else
				_font->drawString(surface, &position, 4, text, fitLength, &clipped.getRect(i), nullptr);
		}
	}

	clipped.clear();
}

TextBox::TextBox() : Control(), _font(nullptr), _center(true), _numLines(0), _yOffset(0) {
	ClassInfo::registerObject("TextBox", this);
}

TextBox::TextBox(int dynamicCtor) : Control(dynamicCtor), _font(nullptr), _center(false), _numLines(0), _yOffset(0) {
	ClassInfo::registerObject("TextBox", this);
}

TextBox::~TextBox() {
	ClassInfo::unregisterObject("TextBox", this);
}

void *TextBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TextBox", kInstanceKindHeap);
}

void TextBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *TextBox::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("TextBox", 4, 172, 500, reinterpret_cast<CreateInstanceFunction>(&TextBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&TextBox::serializeFieldsCallback), nullptr, 1, parents);
}

TextBox *TextBox::createInstance() {
	return new TextBox(0);
}

void TextBox::serializeFieldsCallback(TextBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TextBox::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int32 defaultZero = 0;

	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistString(persist, "textData", &_textData);
	Persist::persistBool(persist, "mCenter", &_center, &defaultFalse);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZero);
	persist->persistIntDeque("mBreakOffsets", &_breakOffsets, 1);
	persist->persistIntDeque("mXOffsets", &_xOffsets, 1);
	Persist::persistValue(persist, "mYOffset", &_yOffset, &defaultZero);
}

void TextBox::setup(const char *text, const Rect *rect, Font *font) {
	_textData = text;

	if (!font)
		font = g_engine->getFontMgr()->getFont("f_caption_default");

	_font = font;
	setRect(rect);
	wrapText();
}

void TextBox::setText(const char *text) {
	_textData = text;
	wrapText();
}

void TextBox::wrapText() {
	Point size;

	_rect.getSize(&size);

	if (_textData.size()) {
		int32 lineEnds[kTextBoxMaxLines];
		int32 lineWidths[kTextBoxMaxLines];
		int32 lines = _font->wordWrap(lineEnds, lineWidths, kTextBoxMaxLines, " \t-/", size.x, _textData.c_str(), _textData.size());

		_numLines = lines;
		_yOffset = _font->getLineExtra() + lines * (_font->getLineHeight() + _font->getLineExtra());
		_breakOffsets.clear();
		_xOffsets.clear();

		for (int32 i = 0; i < _numLines; i++) {
			_breakOffsets.push_back(lineEnds[i]);

			int32 offset = 0;

			if (_center)
				offset = size.x / 2 - lineWidths[i] / 2;

			_xOffsets.push_back(offset);
		}
	}
}

void TextBox::draw(int surface, const RectList *clip) {
	if (_visible && _textData.size()) {
		Rect rect = _rect;
		RectList clipped;
		if (clip->clip(&rect, &clipped)) {
			int32 step = _font->getLineHeight() + _font->getLineExtra();

			g_engine->setTextBoxMode(g_engine->isChineseBuild());

			for (uint32 clipIndex = 0; clipIndex < clipped.getCount(); clipIndex++) {
				Rect clipRect = clipped.getRect(clipIndex);
				int32 top = rect.top;

				for (int32 line = 0; line < _numLines; line++) {
					int32 start = 0;

					if (line)
						start = _breakOffsets[line - 1];

					int32 length = _breakOffsets[line] - start;
					Point position(rect.left + _xOffsets[line], top);

					_font->drawString(surface, &position, 4, _textData.c_str() + start, length, &clipRect, nullptr);
					top += step;
				}
			}

			g_engine->setTextBoxMode(false);
		}

		clipped.clear();
	}
}

TextNotifyEntry::TextNotifyEntry() {
	notify.setTarget(0);
	notify.setCode(0);
}

bool TextNotifyEntry::persist(Persist *persist, const char *label) {
	persist->beginObject(label);

	bool result = Persist::persistString(persist, "mText", &text);

	if (!notify.persistWithoutAutoSend(persist, "mNotify"))
		result = false;

	persist->endObject();
	return result;
}

SelectionDisplayBox::SelectionDisplayBox(int32 x, int32 y, int32 width, int32 height, const Notify *abortNotify) : ParentControl(), GNotifyTarget(), _selectionBar(0xFFFFFF, 0.5f), _trap(nullptr), _font(nullptr) {
	ClassInfo::registerObject("SelectionDisplayBox", this);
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
	ClassInfo::registerObject("SelectionDisplayBox", this);
	_abortNotify.setTarget(0);
	_abortNotify.setCode(0);
}

SelectionDisplayBox::~SelectionDisplayBox() {
	ClassInfo::unregisterObject("SelectionDisplayBox", this);
	InterfaceMgr::getTopOrPendingLayer()->removeChild(_trap);
	delete _trap;

	for (uint32 i = 0; i < _text.size(); i++)
		delete _text[i];

	_text.clear();
}

void *SelectionDisplayBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SelectionDisplayBox", kInstanceKindHeap);
}

void SelectionDisplayBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *SelectionDisplayBox::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SelectionDisplayBox", 2, 420, 500, reinterpret_cast<CreateInstanceFunction>(&SelectionDisplayBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&SelectionDisplayBox::serializeFieldsCallback), nullptr, 2, parents);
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
