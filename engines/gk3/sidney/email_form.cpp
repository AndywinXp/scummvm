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

#include "gk3/config/config_file.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/email_form.h"
#include "gk3/sidney/email_text.h"
#include "gk3/sidney/hermetical_symbols.h"
#include "gk3/sidney/sidney_email_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/solomon_layout.h"

namespace Gk3 {

EMailForm::EMailForm() : ParentControl(), _emailText(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
	addChildLast(&_info, true);
	addChildLast(&_buttons, true);
}

EMailForm::EMailForm(int dynamicCtor) : ParentControl(dynamicCtor), _info(dynamicCtor), _emailText(nullptr), _buttons(dynamicCtor), _parent(nullptr), _sidneyFile(nullptr) {
}

EMailForm::~EMailForm() {
	delete _emailText;
}

EMailForm *EMailForm::createInstance() {
	return new EMailForm(0);
}

void EMailForm::serializeFieldsCallback(EMailForm *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void EMailForm::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "EMailInfo", "EMailForm");
	persist->persistInstanceReference("mpEMailText", (void **)&_emailText, ClassInfo::findByName("EMailText"));
	persist->comment("member: type=%s, owner type=%s", "EMailButtons", "EMailForm");
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyEMailScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void EMailForm::build() {
	Rect formRect(0, 0, 531, 358);

	setRect(&formRect);
	_sidneyFile = _parent->getSidneyText();
	_info.setSidneyText(_sidneyFile);
	_info.build();
	_info.setVisible(true);

	Rect textRect(0, 101, 531, 330);

	_emailText = new EMailText(&textRect);
	_emailText->setSelectionEnabled(false);
	_emailText->setVisible(true);
	addChildFirst(_emailText, true);
	_buttons.setSidneyText(_sidneyFile);
	_buttons.setNotifyee(_parent);
	_buttons.build();
	_buttons.setVisible(true);

	Point position((SidneyMgr::kAreaWidth - 531) / 2, (SidneyMgr::kAreaHeight - 358) / 2 + 15);

	moveTo(&position);
}

void EMailForm::showEMail(ConfigFile *emailText) {
	_info.showEMail(emailText);

	int currentEMail = _parent->getCurrentEMail();

	if (currentEMail == 41) {
		SolomonLayout *layout = new SolomonLayout();

		layout->setSidneyFile(_sidneyFile);
		layout->setup();
		_emailText->showCustomControl(layout);
		return;
	}

	if (currentEMail == 42) {
		HermeticalSymbols *symbols = new HermeticalSymbols();

		symbols->setSidneyFile(_sidneyFile);
		symbols->setup();
		_emailText->showCustomControl(symbols);
		return;
	}

	_emailText->showBody(emailText);
}

void EMailForm::enableButton(int index) {
	_buttons.setButtonActive(index, true);
}

void EMailForm::disableButton(int index) {
	_buttons.setButtonActive(index, false);
}

void EMailForm::setParent(SidneyEMailScreen *screen) {
	_parent = screen;
}

void EMailForm::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
