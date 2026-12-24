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
#include "gk3/config/config.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/arcadia_boxes.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

ArcadiaEditControl::ArcadiaEditControl() : SingleLineEditBox(), _parent(nullptr) {
	ClassInfo::registerObject("ArcadiaEditControl", this);
}

ArcadiaEditControl::ArcadiaEditControl(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _parent(nullptr) {
	ClassInfo::registerObject("ArcadiaEditControl", this);
}

ArcadiaEditControl::~ArcadiaEditControl() {
	ClassInfo::unregisterObject("ArcadiaEditControl", this);
}

ClassInfo *ArcadiaEditControl::initClassInfo() {
	static const char *const parents[] = {"SingleLineEditBox"};

	return new ClassInfo("ArcadiaEditControl", 1, 124, 500, reinterpret_cast<CreateInstanceFunction>(&ArcadiaEditControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&ArcadiaEditControl::serializeFieldsCallback), nullptr, 1, parents);
}

void *ArcadiaEditControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ArcadiaEditControl", kInstanceKindHeap);
}

void ArcadiaEditControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ArcadiaEditControl *ArcadiaEditControl::createInstance() {
	return new ArcadiaEditControl(0);
}

void ArcadiaEditControl::serializeFieldsCallback(ArcadiaEditControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ArcadiaEditControl::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
}

void ArcadiaEditControl::onReturnKey() {
	if (!_parent) {
		warning("ArcadiaEditControl::onReturnKey(): there is no parent screen");
		return;
	}

	_parent->onInputEntered(_text.c_str());
}

void ArcadiaEditControl::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

ArcadiaInputBox::ArcadiaInputBox() : ParentControl(), GNotifyTarget(), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
	ClassInfo::registerObject("ArcadiaInputBox", this);
	_fontStr = "sid_text_14";
	addChildFirst(&_background, true);
	addChildFirst(&_prompt, true);
	addChildFirst(&_edit, true);
}

ArcadiaInputBox::ArcadiaInputBox(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _background(dynamicCtor), _prompt(dynamicCtor), _edit(dynamicCtor), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
	ClassInfo::registerObject("ArcadiaInputBox", this);
}

ArcadiaInputBox::~ArcadiaInputBox() {
	ClassInfo::unregisterObject("ArcadiaInputBox", this);

	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

ClassInfo *ArcadiaInputBox::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("ArcadiaInputBox", 2, 540, 500, reinterpret_cast<CreateInstanceFunction>(&ArcadiaInputBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&ArcadiaInputBox::serializeFieldsCallback), nullptr, 2, parents);
}

void *ArcadiaInputBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ArcadiaInputBox", kInstanceKindHeap);
}

void ArcadiaInputBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ArcadiaInputBox *ArcadiaInputBox::createInstance() {
	return new ArcadiaInputBox(0);
}

void ArcadiaInputBox::serializeFieldsCallback(ArcadiaInputBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ArcadiaInputBox::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mFontStr", &_fontStr);
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "ArcadiaInputBox");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "ArcadiaInputBox");
	persist->comment("member: type=%s, owner type=%s", "ArcadiaEditControl", "ArcadiaInputBox");
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
}

void ArcadiaInputBox::onNotifyTarget(int code) {
}

void ArcadiaInputBox::setup() {
	if (!_sidneyFile) {
		warning("ArcadiaInputBox::setup(): there is no text file");
		return;
	}

	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	int32 left = sidneyMgr->getOrigin().x + 268;
	int32 top = sidneyMgr->getOrigin().y + 65;
	Rect boxRect(left, top, left + 250, top + 60);

	setRect(&boxRect);
	_background.setRect(&_rect);
	_background.setVisible(true);
	_sidneyFile->setSection("Translate Screen");
	_prompt.setFontByName(_fontStr.c_str());

	Point position(left + 20, top + 20);

	_prompt.moveTo(&position);
	_prompt.setText(_sidneyFile->getString("Input", "").c_str());
	_prompt.setVisible(true);

	int32 promptLeft = _prompt.getRect().left;
	int32 promptWidth = _prompt.getRect().right - _prompt.getRect().left;
	int32 promptTop = _prompt.getRect().top;

	_edit.setParent(_parent);
	_edit.setFont(g_engine->getFontMgr()->getFont("sid_text_14"));
	_edit.setCaretColor(0x2FABC1);
	_edit.limitToChars(8);

	Rect editRect(0, 0, 62, 14);

	_edit.setRect(&editRect);
	position = Point(promptWidth + promptLeft + 10, promptTop);
	_edit.moveTo(&position);
	_edit.setVisible(true);
}

void ArcadiaInputBox::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

void ArcadiaInputBox::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

void ArcadiaInputBox::setVisible(bool visible) {
	_edit.clear();

	if (visible && !_trap) {
		if (!_parent) {
			warning("ArcadiaInputBox::setVisible(): there is no parent screen");
			return;
		}

		Point zero(0, 0);

		_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), nullptr, 1);
		_parent->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void ArcadiaInputBox::hide() {
	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

ArcadiaYesNoBox::ArcadiaYesNoBox() : ParentControl(), GNotifyTarget(), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
	ClassInfo::registerObject("ArcadiaYesNoBox", this);
	_fontStr = "sid_text_14";
	addChildFirst(&_background, true);
	addChildFirst(&_subjectText, true);
	addChildFirst(&_questionText, true);
	addChildFirst(&_yesButton, true);
	addChildFirst(&_noButton, true);
}

ArcadiaYesNoBox::ArcadiaYesNoBox(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _background(dynamicCtor), _subjectText(dynamicCtor), _questionText(dynamicCtor), _yesButton(dynamicCtor), _noButton(dynamicCtor), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr), _trap(nullptr) {
	ClassInfo::registerObject("ArcadiaYesNoBox", this);
}

ArcadiaYesNoBox::~ArcadiaYesNoBox() {
	ClassInfo::unregisterObject("ArcadiaYesNoBox", this);

	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

ClassInfo *ArcadiaYesNoBox::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("ArcadiaYesNoBox", 2, 1048, 500, reinterpret_cast<CreateInstanceFunction>(&ArcadiaYesNoBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&ArcadiaYesNoBox::serializeFieldsCallback), nullptr, 2, parents);
}

void *ArcadiaYesNoBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ArcadiaYesNoBox", kInstanceKindHeap);
}

void ArcadiaYesNoBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ArcadiaYesNoBox *ArcadiaYesNoBox::createInstance() {
	return new ArcadiaYesNoBox(0);
}

void ArcadiaYesNoBox::serializeFieldsCallback(ArcadiaYesNoBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ArcadiaYesNoBox::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mFontStr", &_fontStr);
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "TextBox", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "ArcadiaYesNoBox");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "ArcadiaYesNoBox");
	persist->persistInstanceReference("mpFile", (void **)&_file, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
}

void ArcadiaYesNoBox::onNotifyTarget(int code) {
}

void ArcadiaYesNoBox::setup() {
	if (!_sidneyFile) {
		warning("ArcadiaYesNoBox::setup(): there is no text file");
		return;
	}

	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	int32 left = sidneyMgr->getOrigin().x + 268;
	int32 top = sidneyMgr->getOrigin().y + 45;
	Rect boxRect(left, top, left + 280, top + 120);

	setRect(&boxRect);
	_background.setRect(&_rect);
	_background.setVisible(true);
	_subjectText._center = false;

	Rect textRect(left + 20, top + 20, _rect.right - 20, SidneyMgr::kAreaHeight);

	_subjectText.setup("", &textRect, g_engine->getFontMgr()->getFont(_fontStr.c_str()));

	Point size(_subjectText.getRect().right - _subjectText.getRect().left, _subjectText._yOffset);

	_subjectText.setSize(&size);
	_subjectText.setVisible(true);
	_questionText.setFontByName(_fontStr.c_str());

	Point position(left + 20, top + 50);

	_questionText.moveTo(&position);
	_questionText.setVisible(true);
	_sidneyFile->setSection("Translate Screen");

	Common::String buttonText = _sidneyFile->getString("Yes", "");
	int32 buttonTop = top + 90;
	SidneyButtonSpec spec;

	spec.origin = Point(left + 60, buttonTop);
	spec.text = buttonText;
	spec.width = 50;
	spec.commandId = 11;
	_yesButton.init(&spec, static_cast<GNotifyTarget *>(_parent));
	buttonText = _sidneyFile->getString("No", "");
	spec.origin = Point(left + 140, buttonTop);
	spec.text = buttonText;
	spec.width = 50;
	spec.commandId = 12;
	_noButton.init(&spec, static_cast<GNotifyTarget *>(_parent));
}

void ArcadiaYesNoBox::setSubject(const Common::String &text) {
	_subjectText.setText(text.c_str());

	Point size(_subjectText.getRect().right - _subjectText.getRect().left, _subjectText._yOffset);

	_subjectText.setSize(&size);

	Point position(_questionText.getRect().left, _subjectText.getRect().bottom + 8);

	_questionText.moveTo(&position);
}

void ArcadiaYesNoBox::setQuestion(const Common::String &text) {
	_questionText.setText(text.c_str());
}

void ArcadiaYesNoBox::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

void ArcadiaYesNoBox::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

void ArcadiaYesNoBox::setVisible(bool visible) {
	if (visible && !_trap) {
		if (!_parent) {
			warning("ArcadiaYesNoBox::setVisible(): there is no parent screen");
			return;
		}

		Point zero(0, 0);

		_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), nullptr, 1);
		_parent->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void ArcadiaYesNoBox::hide() {
	if (_trap) {
		_parent->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

LanguageChooser::LanguageChooser() : ParentControl(), GNotifyTarget(), _sidneyFile(nullptr), _hMargin(10), _vMargin(8), _width(250), _trap(nullptr), _owner(nullptr) {
	ClassInfo::registerObject("LanguageChooser", this);
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
	addChildLast(&_textBox, true);
}

LanguageChooser::LanguageChooser(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _frenchButton(dynamicCtor), _englishButton(dynamicCtor), _latinButton(dynamicCtor), _textBox(dynamicCtor), _appearance(dynamicCtor), _sidneyFile(nullptr), _hMargin(0), _vMargin(0), _width(0), _trap(nullptr), _owner(nullptr) {
	ClassInfo::registerObject("LanguageChooser", this);
}

LanguageChooser::~LanguageChooser() {
	ClassInfo::unregisterObject("LanguageChooser", this);

	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}
}

ClassInfo *LanguageChooser::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("LanguageChooser", 2, 1152, 500, reinterpret_cast<CreateInstanceFunction>(&LanguageChooser::createInstance), reinterpret_cast<PersistCallbackFunction>(&LanguageChooser::serializeFieldsCallback), nullptr, 2, parents);
}

void *LanguageChooser::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "LanguageChooser", kInstanceKindHeap);
}

void LanguageChooser::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

LanguageChooser *LanguageChooser::createInstance() {
	return new LanguageChooser(0);
}

void LanguageChooser::serializeFieldsCallback(LanguageChooser *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void LanguageChooser::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "LanguageChooser");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "LanguageChooser");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "LanguageChooser");
	persist->comment("member: type=%s, owner type=%s", "TextBox", "LanguageChooser");
	Persist::persistString(persist, "myMessage", &_message);
	Persist::persistValue(persist, "mHMargin", &_hMargin);
	Persist::persistValue(persist, "mVMargin", &_vMargin);
	Persist::persistValue(persist, "mWidth", &_width, &defaultZero);
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "LanguageChooser");
	persist->persistInstanceReference("mpTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	persist->persistInstanceReference("mpOwner", (void **)&_owner, ClassInfo::findByName("ParentControl"));
}

void LanguageChooser::onNotifyTarget(int code) {
}

void LanguageChooser::setup(GNotifyTarget *target, ParentControl *owner) {
	SidneyButtonSpec spec;

	spec.text = _sidneyFile->getString("French", "");
	spec.width = 60;
	spec.commandId = 29;
	_frenchButton.init(&spec, target);
	addChildLast(&_frenchButton, true);
	spec.text = _sidneyFile->getString("English", "");
	spec.width = 60;
	spec.commandId = 30;
	_englishButton.init(&spec, target);
	addChildLast(&_englishButton, true);
	spec.text = _sidneyFile->getString("Latin", "");
	spec.width = 60;
	spec.commandId = 31;
	_latinButton.init(&spec, target);
	addChildLast(&_latinButton, true);
	setMessage("Default Language Chooser Text");

	if (!_textBox.isVisible())
		_textBox.setVisible(true);

	_owner = owner;
}

void LanguageChooser::setMessageCentered(bool centered) {
	_textBox._center = centered;
}

void LanguageChooser::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

void LanguageChooser::setMessage(const Common::String &message) {
	_message = message;

	Rect textRect(0, 0, _width - 2 * _hMargin, g_engine->getScreenHeight());

	_textBox.setup(_message.c_str(), &textRect, g_engine->getFontMgr()->getFont("sid_text_14"));

	int32 textHeight = _textBox._yOffset;
	Point size(_width - 2 * _hMargin, textHeight);

	_textBox.setSize(&size);

	Point buttonSize;

	_frenchButton.getRect().getSize(&buttonSize);

	int32 boxHeight = textHeight + buttonSize.y + 2 * _vMargin + _vMargin;
	Rect boxRect(0, 0, _width, boxHeight);

	setRect(&boxRect);

	Point position(_hMargin, _vMargin);

	_textBox.moveTo(&position);

	int32 buttonTop = boxHeight - _vMargin - buttonSize.y;

	position = Point((_width - 3 * buttonSize.x - 8) >> 1, buttonTop);
	_frenchButton.moveTo(&position);

	int32 frenchLeft = position.x;

	position = Point(buttonSize.x + frenchLeft + 8, buttonTop);
	_englishButton.moveTo(&position);
	position = Point(2 * buttonSize.x + 16 + frenchLeft, buttonTop);
	_latinButton.moveTo(&position);
}

void LanguageChooser::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void LanguageChooser::draw(int surface, const RectList *clip) {
	if (_visible) {
		_appearance.draw(surface, clip);
		ParentControl::draw(surface, clip);
	}
}

void LanguageChooser::setVisible(bool visible) {
	if (visible && !_trap) {
		if (!_owner) {
			warning("LanguageChooser::setVisible(): there is no owner control");
			return;
		}

		Point zero(0, 0);

		_trap = new MouseTrap(this, &zero, g_engine->getScreenSize(), nullptr, 1);
		_owner->addChildAfter(this, _trap, true);
		_trap->setVisible(true);
	}

	Control::setVisible(visible);
}

void LanguageChooser::hide() {
	if (_trap) {
		_owner->removeChild(_trap);
		delete _trap;
		_trap = nullptr;
	}

	setVisible(false);
}

AutoInputDialog::AutoInputDialog() : ParentControl(), _sidneyMgr(nullptr), _inputIndex(0), _autoType(false), _autoTypeState(0), _startTime(0), _nextKeyTime(0) {
	ClassInfo::registerObject("AutoInputDialog", this);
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
	ClassInfo::registerObject("AutoInputDialog", this);
}

AutoInputDialog::~AutoInputDialog() {
	ClassInfo::unregisterObject("AutoInputDialog", this);
}

ClassInfo *AutoInputDialog::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("AutoInputDialog", 2, 868, 500, reinterpret_cast<CreateInstanceFunction>(&AutoInputDialog::createInstance), reinterpret_cast<PersistCallbackFunction>(&AutoInputDialog::serializeFieldsCallback), nullptr, 1, parents);
}

void *AutoInputDialog::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AutoInputDialog", kInstanceKindHeap);
}

void AutoInputDialog::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
