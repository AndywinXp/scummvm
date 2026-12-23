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
#include "gk3/base/rect_list.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/text_control.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

TextControl::TextControl() : Control(), _borderWidth(0), _font(nullptr), _center(false), _centerMethod(1), _blink(false), _blinkOn(false), _blinkStartTime(0), _blinkRate(0) {
}

TextControl::TextControl(int dynamicCtor) : Control(dynamicCtor), _borderWidth(0), _font(nullptr), _center(false), _centerMethod(0), _blink(false), _blinkOn(false), _blinkStartTime(0), _blinkRate(0) {
}

TextControl::~TextControl() {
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

} // End of namespace Gk3
