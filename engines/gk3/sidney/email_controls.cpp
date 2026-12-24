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
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/email.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/search_windows.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

EMailInfo::EMailInfo() : ParentControl(), _sidneyFile(nullptr) {
	ClassInfo::registerObject("EMailInfo", this);
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

EMailInfo::EMailInfo(int dynamicCtor) : ParentControl(dynamicCtor), _logoControl(dynamicCtor), _fromLabel(dynamicCtor), _toLabel(dynamicCtor), _ccLabel(dynamicCtor), _subjectLabel(dynamicCtor), _fromText(dynamicCtor), _toText(dynamicCtor), _ccText(dynamicCtor), _subjectText(dynamicCtor), _dateText(dynamicCtor), _sidneyFile(nullptr), _appearance(dynamicCtor) {
	ClassInfo::registerObject("EMailInfo", this);
}

EMailInfo::~EMailInfo() {
	ClassInfo::unregisterObject("EMailInfo", this);
}

ClassInfo *EMailInfo::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("EMailInfo", 1, 1416, 500, reinterpret_cast<CreateInstanceFunction>(&EMailInfo::createInstance), reinterpret_cast<PersistCallbackFunction>(&EMailInfo::serializeFieldsCallback), nullptr, 1, parents);
}

void *EMailInfo::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "EMailInfo", kInstanceKindHeap);
}

void EMailInfo::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

EMailButtons::EMailButtons() : ParentControl(), _notifyee(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("EMailButtons", this);
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

EMailButtons::EMailButtons(int dynamicCtor) : ParentControl(dynamicCtor), _nextButton(dynamicCtor), _previousButton(dynamicCtor), _replyButton(dynamicCtor), _composeButton(dynamicCtor), _printButton(dynamicCtor), _exitButton(dynamicCtor), _notifyee(nullptr), _sidneyFile(nullptr), _appearance(dynamicCtor) {
	ClassInfo::registerObject("EMailButtons", this);
}

EMailButtons::~EMailButtons() {
	ClassInfo::unregisterObject("EMailButtons", this);
}

ClassInfo *EMailButtons::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("EMailButtons", 1, 1624, 500, reinterpret_cast<CreateInstanceFunction>(&EMailButtons::createInstance), reinterpret_cast<PersistCallbackFunction>(&EMailButtons::serializeFieldsCallback), nullptr, 1, parents);
}

void *EMailButtons::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "EMailButtons", kInstanceKindHeap);
}

void EMailButtons::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

EMailText::EMailText(const Rect *rect) : SidneyListBox(rect) {
	ClassInfo::registerObject("EMailText", this);
}

EMailText::EMailText(int dynamicCtor) : SidneyListBox(dynamicCtor) {
	ClassInfo::registerObject("EMailText", this);
}

EMailText::~EMailText() {
	ClassInfo::unregisterObject("EMailText", this);
}

ClassInfo *EMailText::initClassInfo() {
	static const char *const parents[] = {"SidneyListBox"};

	return new ClassInfo("EMailText", 1, 804, 500, reinterpret_cast<CreateInstanceFunction>(&EMailText::createInstance), reinterpret_cast<PersistCallbackFunction>(&EMailText::serializeFieldsCallback), nullptr, 1, parents);
}

void *EMailText::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "EMailText", kInstanceKindHeap);
}

void EMailText::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

EMailText *EMailText::createInstance() {
	return new EMailText(0);
}

void EMailText::serializeFieldsCallback(EMailText *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void EMailText::serializeFields(Persist *persist, int version) {
}

void EMailText::showCustomControl(Control *control) {
	clear(229);
	addControlItem(control, nullptr);
}

void EMailText::showBody(ConfigFile *emailText) {
	clear(229);

	int value = 1;
	Common::String line = emailText->getString("Body1", "");

	while (!line.empty()) {
		if (line == "<space>")
			line = " ";

		TextBox *box = new TextBox();
		Rect rect(0, 0, 511, g_engine->getScreenHeight());

		box->_center = false;
		box->setup(line.c_str(), &rect, g_engine->getFontMgr()->getFont("sid_text_14"));

		Point size(511, box->_yOffset);

		box->setSize(&size);
		addControlItem(box, nullptr);
		value++;
		line = emailText->getString(Common::String::format("Body%d", value).c_str(), "");
	}
}

HermeticalSymbols::HermeticalSymbols() : ParentControl(), _sidneyFile(nullptr) {
	ClassInfo::registerObject("HermeticalSymbols", this);
	addChildLast(&_file1Text, true);
	addChildLast(&_file2Text, true);
	addChildLast(&_symbol1Sprite, true);
	addChildLast(&_symbol2Sprite, true);
	addChildLast(&_symbol3Sprite, true);
	addChildLast(&_symbol4Sprite, true);
	addChildLast(&_file3Text, true);
	addChildLast(&_file4Text, true);
	addChildLast(&_file5Text, true);
	addChildLast(&_file6Text, true);
	addChildLast(&_file7Text, true);
	addChildLast(&_file8Text, true);
	addChildLast(&_file9Text, true);
}

HermeticalSymbols::HermeticalSymbols(int dynamicCtor) : ParentControl(dynamicCtor), _file1Text(dynamicCtor), _file2Text(dynamicCtor), _symbol1Sprite(dynamicCtor), _symbol2Sprite(dynamicCtor), _symbol3Sprite(dynamicCtor), _symbol4Sprite(dynamicCtor), _file3Text(dynamicCtor), _file4Text(dynamicCtor), _file5Text(dynamicCtor), _file6Text(dynamicCtor), _file7Text(dynamicCtor), _file8Text(dynamicCtor), _file9Text(dynamicCtor), _sidneyFile(nullptr) {
	ClassInfo::registerObject("HermeticalSymbols", this);
}

HermeticalSymbols::~HermeticalSymbols() {
	ClassInfo::unregisterObject("HermeticalSymbols", this);
}

ClassInfo *HermeticalSymbols::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("HermeticalSymbols", 1, 1284, 500, reinterpret_cast<CreateInstanceFunction>(&HermeticalSymbols::createInstance), reinterpret_cast<PersistCallbackFunction>(&HermeticalSymbols::serializeFieldsCallback), nullptr, 1, parents);
}

void *HermeticalSymbols::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "HermeticalSymbols", kInstanceKindHeap);
}

void HermeticalSymbols::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

HermeticalSymbols *HermeticalSymbols::createInstance() {
	return new HermeticalSymbols(0);
}

void HermeticalSymbols::serializeFieldsCallback(HermeticalSymbols *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void HermeticalSymbols::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "HermeticalSymbols");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file4Text, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file5Text, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file6Text, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file7Text, ClassInfo::findByName("TextControl"));
	persist->comment("member: type=%s, owner type=%s", "TextControl", "HermeticalSymbols");
	persist->logMember(this, ClassInfo::findByName("HermeticalSymbols"), &_file9Text, ClassInfo::findByName("TextControl"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void HermeticalSymbols::setSidneyFile(ConfigFile *sidneyFile) {
	_sidneyFile = sidneyFile;
}

void HermeticalSymbols::setup() {
	Rect rect(0, 0, 320, 400);

	setRect(&rect);
	_file1Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file1Text.setText(_sidneyFile->getString("HermFile1", "").c_str());

	Point position(10, 10);

	_file1Text.moveTo(&position);
	_file1Text.setVisible(true);
	_file2Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file2Text.setText(_sidneyFile->getString("HermFile2", "").c_str());

	int32 firstTextHeight = _file1Text.getRect().bottom - _file1Text.getRect().top;

	position.x += 14;
	position.y += 2 * firstTextHeight;
	_file2Text.moveTo(&position);
	_file2Text.setVisible(true);

	Point origin(0, 0);
	int symbolHandle = g_engine->getSprite("sid_symb_1", 0, 0);

	g_engine->setSpriteTransparent(symbolHandle, 1);
	_symbol1Sprite.setSprite(&origin, symbolHandle);
	position.x += 14;
	position.y += _file1Text.getRect().bottom - _file1Text.getRect().top;
	_symbol1Sprite.moveTo(&position);
	_symbol1Sprite.setVisible(true);

	int32 symbolHeight = _symbol1Sprite.getRect().bottom - _symbol1Sprite.getRect().top;
	int32 secondTextHeight = _file2Text.getRect().bottom - _file2Text.getRect().top;
	int32 symbolWidth = _symbol1Sprite.getRect().right - _symbol1Sprite.getRect().left;

	origin = Point(0, 0);
	_symbol2Sprite.setSprite(&origin, g_engine->getSprite("sid_symb_2", 0, 0));
	position.y = position.y + symbolHeight - 10;
	_symbol2Sprite.moveTo(&position);
	_symbol2Sprite.setVisible(true);
	origin = Point(0, 0);
	_symbol3Sprite.setSprite(&origin, g_engine->getSprite("sid_symb_3", 0, 0));
	position.y = position.y + symbolHeight - 10;
	_symbol3Sprite.moveTo(&position);
	_symbol3Sprite.setVisible(true);
	origin = Point(0, 0);
	_symbol4Sprite.setSprite(&origin, g_engine->getSprite("sid_symb_4", 0, 0));
	position.y = position.y + symbolHeight - 20;
	_symbol4Sprite.moveTo(&position);
	_symbol4Sprite.setVisible(true);
	_file3Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file3Text.setText(_sidneyFile->getString("HermFile3", "").c_str());
	position.x += symbolWidth + 14;

	int32 textOffset = (symbolHeight - secondTextHeight) / 2;

	position.y = textOffset + _symbol1Sprite.getRect().top;
	_file3Text.moveTo(&position);
	_file3Text.setVisible(true);
	_file4Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file4Text.setText(_sidneyFile->getString("HermFile4", "").c_str());
	position.y = textOffset + _symbol2Sprite.getRect().top;
	_file4Text.moveTo(&position);
	_file4Text.setVisible(true);
	_file5Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file5Text.setText(_sidneyFile->getString("HermFile5", "").c_str());
	position.y = textOffset + _symbol3Sprite.getRect().top;
	_file5Text.moveTo(&position);
	_file5Text.setVisible(true);
	_file6Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file6Text.setText(_sidneyFile->getString("HermFile6", "").c_str());
	position.y = textOffset + _symbol4Sprite.getRect().top;
	_file6Text.moveTo(&position);
	_file6Text.setVisible(true);
	_file7Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file7Text.setText(_sidneyFile->getString("HermFile7", "").c_str());
	position.x += 21;
	position.y += secondTextHeight + 4;
	_file7Text.moveTo(&position);
	_file7Text.setVisible(true);
	_file8Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file8Text.setText(_sidneyFile->getString("HermFile8", "").c_str());
	position.y += secondTextHeight + 4;
	_file8Text.moveTo(&position);
	_file8Text.setVisible(true);
	_file9Text.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_file9Text.setText(_sidneyFile->getString("HermFile9", "").c_str());
	position.y += secondTextHeight + 4;
	_file9Text.moveTo(&position);
	_file9Text.setVisible(true);
}

EMailForm::EMailForm() : ParentControl(), _emailText(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("EMailForm", this);
	addChildLast(&_info, true);
	addChildLast(&_buttons, true);
}

EMailForm::EMailForm(int dynamicCtor) : ParentControl(dynamicCtor), _info(dynamicCtor), _emailText(nullptr), _buttons(dynamicCtor), _parent(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("EMailForm", this);
}

EMailForm::~EMailForm() {
	ClassInfo::unregisterObject("EMailForm", this);
	delete _emailText;
}

ClassInfo *EMailForm::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("EMailForm", 1, 3252, 500, reinterpret_cast<CreateInstanceFunction>(&EMailForm::createInstance), reinterpret_cast<PersistCallbackFunction>(&EMailForm::serializeFieldsCallback), nullptr, 1, parents);
}

void *EMailForm::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "EMailForm", kInstanceKindHeap);
}

void EMailForm::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
