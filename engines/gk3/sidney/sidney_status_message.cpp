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
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_status_message.h"

namespace Gk3 {

SidneyStatusMessage::SidneyStatusMessage() : _flash(false), _startTime(0), _flashRate(0), _flashFont(false) {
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
}

SidneyStatusMessage::~SidneyStatusMessage() {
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

} // End of namespace Gk3
