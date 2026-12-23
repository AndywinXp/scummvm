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
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_text_control.h"

namespace Gk3 {

SidneyTextControl::SidneyTextControl() : TextControl(), _hCenter(false), _vCenter(false), _rightJustify(false), _yAdjust(0) {
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

SidneyTextControl::SidneyTextControl(int dynamicCtor) : TextControl(dynamicCtor), _appearance(dynamicCtor), _hCenter(false), _vCenter(false), _rightJustify(false), _yAdjust(0) {
}

SidneyTextControl::~SidneyTextControl() {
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
				Rect textRect(position.x, position.y, size.x + position.x, size.y + position.y - 1);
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

} // End of namespace Gk3
