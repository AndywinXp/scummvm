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
#include "gk3/interface/text_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/auto_input_dialog.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

AutoInputDialog::AutoInputDialog() : ParentControl(), _sidneyMgr(nullptr), _inputIndex(0), _autoType(false), _autoTypeState(0), _startTime(0), _nextKeyTime(0) {
	_font = "sid_text_14";
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
	addChildLast(&_title, true);
	addChildLast(&_prompt, true);
	addChildLast(&_input, true);
	addChildLast(&_button, true);
}

AutoInputDialog::AutoInputDialog(int dynamicCtor) : ParentControl(dynamicCtor), _sidneyMgr(nullptr), _title(dynamicCtor), _prompt(dynamicCtor), _input(dynamicCtor), _button(dynamicCtor), _inputIndex(0), _autoType(false), _autoTypeState(0), _startTime(0), _nextKeyTime(0), _appearance(dynamicCtor) {
}

AutoInputDialog::~AutoInputDialog() {
}

AutoInputDialog *AutoInputDialog::createInstance() {
	return new AutoInputDialog(0);
}

void AutoInputDialog::serializeFieldsCallback(AutoInputDialog *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AutoInputDialog::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;

	persist->persistInstanceReference("mpSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	Persist::persistString(persist, "mFont", &_font);
	Persist::persistString(persist, "mTitleText", &_titleText);
	Persist::persistString(persist, "mPromptText", &_promptText);
	Persist::persistString(persist, "mInputFullText", &_inputFullText);
	Persist::persistString(persist, "mButtonText", &_buttonText);
	persist->comment("member: type=%s, owner type=%s", "TextControl", "AutoInputDialog");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "AutoInputDialog");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "AutoInputDialog");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "AutoInputDialog");
	Persist::persistString(persist, "mInputText", &_inputText);
	Persist::persistValue(persist, "mInputIndex", &_inputIndex);
	Persist::persistBool(persist, "mAutoType", &_autoType);
	Persist::persistValue(persist, "mAutoTypeState", &_autoTypeState);
	Persist::persistValue(persist, "mStartTime", &_startTime, &defaultZero);
	Persist::persistValue(persist, "mNextKeyTime", &_nextKeyTime, &defaultZero);
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "AutoInputDialog");
	_notify.persistWithoutAutoSend(persist, "mNotify");
}

void AutoInputDialog::setSidneyMgr(SidneyMgr *sidneyMgr) {
	_sidneyMgr = sidneyMgr;
}

void AutoInputDialog::setNotify(const Notify *notify) {
	_notify.setTarget(notify->getTarget());
	_notify.setCode(notify->getCode());
}

void AutoInputDialog::layout() {
	Point size(240, 105);

	setSize(&size);

	Point position((SidneyMgr::kAreaWidth - 240) / 2, (SidneyMgr::kAreaHeight - 105) / 2);

	moveTo(&position);

	int32 top = position.y;

	position.x += 15;
	position.y += 9;
	_title.moveTo(&position);
	_title.setFontByName(_font.c_str());
	_title.setText(_titleText.c_str());
	_title.setVisible(true);
	position.y = top + 32;
	_prompt.moveTo(&position);
	_prompt.setFontByName(_font.c_str());
	_prompt.setText(_promptText.c_str());
	_prompt.setVisible(true);
	position.y = top + 52;
	_input.moveTo(&position);
	_input.setFontByName(_font.c_str());
	_inputText = "_";
	_input.setText(_inputText.c_str());
	_input.setVisible(true);
	position.y = top + 78;

	SidneyButtonSpec spec;

	spec.origin = position;
	spec.text = _buttonText;
	spec.width = 40;
	_button.init(&spec, nullptr);
}

void AutoInputDialog::setTexts(const char *title, const char *prompt, const char *buttonText) {
	_titleText = title;
	_promptText = prompt;
	_buttonText = buttonText;
}

void AutoInputDialog::setInputFullText(const char *fullText) {
	_inputFullText = fullText;
}

void AutoInputDialog::startAutoType() {
	_startTime = g_engine->getLayerTime();
	_inputText = "_";
	_inputIndex = 0;
	_autoTypeState = 10;
	_autoType = true;
}

void AutoInputDialog::update(uint32 now) {
	if (!_autoType)
		return;

	if (_autoTypeState == 10) {
		if (now - _startTime < 500)
			return;

		_startTime = now;
		_nextKeyTime = 100 - (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -401.0);
		_autoTypeState++;
		return;
	}

	if (_autoTypeState != 11) {
		if (_autoTypeState == 12) {
			if (now - _startTime >= 1500)
				_autoTypeState = 13;
		} else if (_autoTypeState == 13) {
			int64 soundIndex = (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -2.0);
			Common::String soundName = Common::String::format("CompKeySpace%d", (int)(1 - soundIndex));

			g_engine->getSoundMgr()->playSound2D(1, soundName.c_str(), 100.0f, false, 10, nullptr);
			_button.click(true);
			_autoType = false;
			_inputText = "_";
			_input.setText(_inputText.c_str());
			hide();
			_sidneyMgr->popSidneyLock();

			if (_notify.isValid())
				g_engine->postNotify(&_notify);

			_notify.setTarget(0);
			_notify.setCode(0);
		}

		return;
	}

	if (_inputIndex >= (int32)_inputFullText.size()) {
		_startTime = now;
		_autoTypeState++;
		return;
	}

	if (now - _startTime >= _nextKeyTime) {
		_inputText = _inputFullText.substr(0, _inputIndex + 1);
		_inputText += "_";
		_input.setText(_inputText.c_str());
		_input.invalidate();

		int64 soundIndex = (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -4.0);
		Common::String soundName = Common::String::format("CompKeySin%d", (int)(1 - soundIndex));

		g_engine->getSoundMgr()->playSound2D(1, soundName.c_str(), 100.0f, false, 10, nullptr);
		_startTime = now;

		int64 keyDelay = (int64)((double)g_engine->getRandomValue() * 0.000030518509 * -401.0);

		_inputIndex++;
		_nextKeyTime = 100 - keyDelay;
	}
}

void AutoInputDialog::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void AutoInputDialog::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

} // End of namespace Gk3
