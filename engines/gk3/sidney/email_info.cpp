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
#include "gk3/config/config_file.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/email_info.h"

namespace Gk3 {

EMailInfo::EMailInfo() : ParentControl(), _sidneyFile(nullptr) {
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

EMailInfo::EMailInfo(int dynamicCtor) : ParentControl(dynamicCtor), _logoControl(dynamicCtor), _fromLabel(dynamicCtor), _toLabel(dynamicCtor), _ccLabel(dynamicCtor), _subjectLabel(dynamicCtor), _fromText(dynamicCtor), _toText(dynamicCtor), _ccText(dynamicCtor), _subjectText(dynamicCtor), _dateText(dynamicCtor), _sidneyFile(nullptr), _appearance(dynamicCtor) {
}

EMailInfo::~EMailInfo() {
}

EMailInfo *EMailInfo::createInstance() {
	return new EMailInfo(0);
}

void EMailInfo::serializeFieldsCallback(EMailInfo *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void EMailInfo::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "EMailInfo");
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "EMailInfo");
	persist->logMember(this, ClassInfo::findByName("EMailInfo"), &_dateText, ClassInfo::findByName("SidneyTextControl"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "EMailInfo");
}

void EMailInfo::build() {
	Rect infoRect(0, 0, 531, 102);

	setRect(&infoRect);

	Point position(447, 13);

	_logoControl.setSprite(&position, g_engine->getSprite("s_schat_logo", 0, 0));
	_logoControl.setVisible(true);
	addChildLast(&_logoControl, true);
	_fromLabel.setFontByName("sid_text_14");
	_fromLabel.setText(_sidneyFile->getString("From", "").c_str());
	position = Point(10, 11);
	_fromLabel.moveTo(&position);
	_fromLabel.setVisible(true);
	addChildLast(&_fromLabel, true);
	_toLabel.setFontByName("sid_text_14");
	_toLabel.setText(_sidneyFile->getString("To", "").c_str());
	position = Point(10, 30);
	_toLabel.moveTo(&position);
	_toLabel.setVisible(true);
	addChildLast(&_toLabel, true);
	_ccLabel.setFontByName("sid_text_14");
	_ccLabel.setText(_sidneyFile->getString("CC", "").c_str());
	position = Point(10, 49);
	_ccLabel.moveTo(&position);
	_ccLabel.setVisible(true);
	addChildLast(&_ccLabel, true);
	_subjectLabel.setFontByName("sid_text_14");
	_subjectLabel.setText(_sidneyFile->getString("Subject", "").c_str());
	position = Point(10, 78);
	_subjectLabel.moveTo(&position);
	_subjectLabel.setVisible(true);
	addChildLast(&_subjectLabel, true);

	Rect textRect(0, 0, 202, 18);

	_fromText.setFontByName("sid_text_14");
	_fromText.setBorderWidth(8);
	_fromText.setCentering(1, 0, 1, 2);
	_fromText.setRect(&textRect);
	position = Point(90, 9);
	_fromText.moveTo(&position);
	_fromText.setVisible(true);
	addChildLast(&_fromText, true);
	_ccText.setFontByName("sid_text_14");
	_ccText.setBorderWidth(8);
	_ccText.setCentering(1, 0, 1, 2);
	_ccText.setRect(&textRect);
	position = Point(90, 47);
	_ccText.moveTo(&position);
	_ccText.setVisible(true);
	addChildLast(&_ccText, true);
	_toText.setFontByName("sid_text_14");
	_toText.setBorderWidth(8);
	_toText.setCentering(1, 0, 1, 2);
	_toText.setRect(&textRect);
	position = Point(90, 28);
	_toText.moveTo(&position);
	_toText.setVisible(true);
	addChildLast(&_toText, true);

	Rect subjectRect(0, 0, 350, 18);

	_subjectText.setFontByName("sid_text_14");
	_subjectText.setBorderWidth(8);
	_subjectText.setCentering(1, 0, 1, 2);
	_subjectText.setRect(&subjectRect);
	position = Point(90, 76);
	_subjectText.moveTo(&position);
	_subjectText.setVisible(true);
	addChildLast(&_subjectText, true);

	Rect dateRect(0, 0, 136, 18);

	_dateText.setFontByName("sid_text_14");
	_dateText.setCentering(1, 1, 1, 2);
	_dateText.setRect(&dateRect);
	position = Point(303, 28);
	_dateText.moveTo(&position);
	_dateText.setVisible(true);
	addChildLast(&_dateText, true);
}

void EMailInfo::showEMail(ConfigFile *emailText) {
	_fromText.setText(emailText->getString("From", "").c_str());
	_fromText.invalidate();
	_toText.setText(emailText->getString("To", "").c_str());
	_toText.invalidate();
	_ccText.setText(emailText->getString("CC", "").c_str());
	_ccText.invalidate();
	_subjectText.setText(emailText->getString("Subject", "").c_str());
	_subjectText.invalidate();
	_dateText.setText(emailText->getString("Date", "").c_str());
	_dateText.invalidate();
}

void EMailInfo::setSidneyText(ConfigFile *sidneyText) {
	_sidneyFile = sidneyText;
}

void EMailInfo::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void EMailInfo::draw(int surface, const RectList *clip) {
	_appearance.draw(surface, clip);
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
