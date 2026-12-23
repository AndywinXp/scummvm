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

#include "gk3/base/g_notify_target.h"
#include "gk3/config/config_file.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/email_buttons.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_email_screen.h"

namespace Gk3 {

EMailButtons::EMailButtons() : ParentControl(), _notifyee(nullptr), _sidneyFile(nullptr) {
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

EMailButtons::EMailButtons(int dynamicCtor) : ParentControl(dynamicCtor), _nextButton(dynamicCtor), _previousButton(dynamicCtor), _replyButton(dynamicCtor), _composeButton(dynamicCtor), _printButton(dynamicCtor), _exitButton(dynamicCtor), _notifyee(nullptr), _sidneyFile(nullptr), _appearance(dynamicCtor) {
}

EMailButtons::~EMailButtons() {
}

EMailButtons *EMailButtons::createInstance() {
	return new EMailButtons(0);
}

void EMailButtons::serializeFieldsCallback(EMailButtons *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void EMailButtons::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "EMailButtons");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "EMailButtons");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "EMailButtons");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "EMailButtons");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "EMailButtons");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "EMailButtons");
	persist->persistInstanceReference("mpNotifyee", (void **)&_notifyee, ClassInfo::findByName("SidneyEMailScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "EMailButtons");
}

void EMailButtons::build() {
	Rect buttonsRect(0, 0, 531, 29);

	setRect(&buttonsRect);

	SidneyButtonSpec spec;

	spec.origin = Point(63, 8);
	spec.text = _sidneyFile->getString("Next", "");
	spec.width = 66;
	spec.commandId = 2;
	_nextButton.init(&spec, static_cast<GNotifyTarget *>(_notifyee));
	addChildLast(&_nextButton, true);
	spec.origin = Point(141, 8);
	spec.text = _sidneyFile->getString("Previous", "");
	spec.width = 66;
	spec.commandId = 3;
	_previousButton.init(&spec, static_cast<GNotifyTarget *>(_notifyee));
	addChildLast(&_previousButton, true);
	spec.origin = Point(219, 8);
	spec.text = _sidneyFile->getString("Reply", "");
	spec.width = 66;
	spec.commandId = 4;
	_replyButton.init(&spec, static_cast<GNotifyTarget *>(_notifyee));
	addChildLast(&_replyButton, true);
	spec.origin = Point(297, 8);
	spec.text = _sidneyFile->getString("Compose", "");
	spec.width = 66;
	spec.commandId = 5;
	_composeButton.init(&spec, static_cast<GNotifyTarget *>(_notifyee));
	addChildLast(&_composeButton, true);
	spec.origin = Point(375, 8);
	spec.text = _sidneyFile->getString("Print", "");
	spec.width = 66;
	spec.commandId = 6;
	_printButton.init(&spec, static_cast<GNotifyTarget *>(_notifyee));
	addChildLast(&_printButton, true);
	spec.origin = Point(469, 8);
	spec.text = _sidneyFile->getString("Exit", "");
	spec.width = 50;
	spec.commandId = 7;
	_exitButton.init(&spec, static_cast<GNotifyTarget *>(_notifyee));
	addChildLast(&_exitButton, true);

	Point position(0, 329);

	moveTo(&position);
}

void EMailButtons::setButtonActive(int index, bool active) {
	if (index) {
		if (index == 1)
			_previousButton.setActive(active);
	} else {
		_nextButton.setActive(active);
	}
}

void EMailButtons::setSidneyText(ConfigFile *sidneyText) {
	_sidneyFile = sidneyText;
}

void EMailButtons::setNotifyee(SidneyEMailScreen *screen) {
	_notifyee = screen;
}

void EMailButtons::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void EMailButtons::draw(int surface, const RectList *clip) {
	_appearance.draw(surface, clip);
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
