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
#include "gk3/game/flag_mgr.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/list_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/widgets.h"

namespace Gk3 {

static const char *const kTranslateTextNames[5] = {
	"SUMScript",
	"AbbeTape",
	"BuchTape",
	"ArcadiaText",
	"ArcSUMText"
};

static const char *const kTranslateTextNameSumUpdate = "ArcSUMText";
static const char *const kSingleSpace = " ";

SidneyTranslateScreen::SidneyTranslateScreen() : ParentControl(g_engine->getSidneyScreenRect()), GNotifyTarget(), _curFileType(0), _sidneyMgr(nullptr), _sidneyText(nullptr), _fileList(nullptr) {
	ClassInfo::registerObject("SidneyTranslateScreen", this);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

	Common::String basename = _sidneyMgr->getLocalizeFile();
	Common::String fileName = basename + ".txt";

	_sidneyText = new ConfigFile(fileName.c_str(), basename.c_str());

	if (!_sidneyText->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Sidney text file '%s'.", basename.c_str());

		return;
	}

	_sidneyText->setSection("Translate Screen");

	SidneyButtonSpec spec;

	spec.center = false;
	spec.commandId = 1;
	spec.shortcutKey = 111;
	spec.text = _sidneyText->getString("MenuItem1", "");
	_menu1.init(&spec, 1, static_cast<GNotifyTarget *>(this));
	_menuName1.setText(_sidneyText->getString("MenuName", "").c_str());
	_menuName1.setMenu(&_menu1);
	_menuName1.setVisible(true);

	Control *menuNames[1];

	menuNames[0] = &_menuName1;

	Common::String title = _sidneyText->getString("ScreenName", "");

	_sidneyMgr->setupScreenHeader(this, &_menuBarControl, &_screenNameText, title.c_str(), &_topAngleControl, &_topStripControl, &_menuBarSprite, &_topMenuBarSprite, menuNames, 1, 16);
	_sidneyMgr->buildHeaderSprites(&_screenNameText, &_menuBarSprite, &_topMenuBarSprite);
	_menu1.setMenuName(&_menuName1);
	addChildFirst(&_menu1, true);
	addChildFirst(&_menuName1, true);
	_yesNoBox.setParent(this);
	_yesNoBox.setConfigFile(_sidneyText);
	_yesNoBox.setup();
	_yesNoBox.setSubject(_sidneyText->getString("Subject", ""));
	_yesNoBox.setQuestion(_sidneyText->getString("Question", ""));
	addChildFirst(&_yesNoBox, true);
	_inputBox.setParent(this);
	_inputBox.setConfigFile(_sidneyText);
	_inputBox.setup();
	_translateWindow.setParent(this);
	_translateWindow.setConfigFile(_sidneyText);

	int32 windowLeft = (SidneyMgr::kAreaWidth - 526) / 2;
	int32 windowTop = (SidneyMgr::kAreaHeight - 340) / 2 + 15;

	_translateWindow.setup(windowLeft, windowTop, windowLeft + 526, (SidneyMgr::kAreaHeight - 340) / 2 + 337);
	addChildLast(&_translateWindow, true);
	_fileList = nullptr;

	Point zero(0, 0);

	_backgroundControl.setSprite(&zero, g_engine->getSprite("s_bkgnd", 0, 0));
	_backgroundControl.setVisible(true);
	addChildLast(&_backgroundControl, true);
	ParentControl::moveTo(g_engine->getSidneyOrigin());
}

SidneyTranslateScreen::SidneyTranslateScreen(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _translateWindow(dynamicCtor), _yesNoBox(dynamicCtor), _inputBox(dynamicCtor), _menu1(dynamicCtor), _menuName1(dynamicCtor), _menuBarControl(dynamicCtor), _backgroundControl(dynamicCtor), _screenNameText(dynamicCtor), _topAngleControl(dynamicCtor), _topStripControl(dynamicCtor), _curFileType(0), _sidneyMgr(nullptr), _sidneyText(nullptr), _fileList(nullptr) {
	ClassInfo::registerObject("SidneyTranslateScreen", this);
}

SidneyTranslateScreen::~SidneyTranslateScreen() {
	ClassInfo::unregisterObject("SidneyTranslateScreen", this);

	if (_fileList)
		delete _fileList;

	delete _sidneyText;
	_topMenuBarSprite.release();
	_menuBarSprite.release();
}

ClassInfo *SidneyTranslateScreen::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneyTranslateScreen", 1, 6008, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyTranslateScreen::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyTranslateScreen::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyTranslateScreen::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyTranslateScreen", kInstanceKindHeap);
}

void SidneyTranslateScreen::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyTranslateScreen *SidneyTranslateScreen::createInstance() {
	return new SidneyTranslateScreen(0);
}

void SidneyTranslateScreen::serializeFieldsCallback(SidneyTranslateScreen *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyTranslateScreen::serializeFields(Persist *persist, int version) {
	const int defaultZeroInt = 0;

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "TranslateWindow", "SidneyTranslateScreen");

	Persist::persistValue(persist, "mCurFileType", &_curFileType, &defaultZeroInt);

	if (Gk3Engine::isDeveloperMode()) {
		ClassInfo *screenClass = ClassInfo::findByName("SidneyTranslateScreen");
		ClassInfo *spriteControlClass = ClassInfo::findByName("SpriteControl");

		persist->comment("member: type=%s, owner type=%s", "ArcadiaYesNoBox", "SidneyTranslateScreen");
		persist->comment("member: type=%s, owner type=%s", "ArcadiaInputBox", "SidneyTranslateScreen");
		persist->comment("member: type=%s, owner type=%s", "SidneyMenu", "SidneyTranslateScreen");
		persist->comment("member: type=%s, owner type=%s", "SidneyMenuName", "SidneyTranslateScreen");
		persist->logMember(this, screenClass, &_menuBarControl, spriteControlClass);
		persist->logMember(this, screenClass, &_backgroundControl, spriteControlClass);
		persist->logMember(this, screenClass, &_screenNameText, ClassInfo::findByName("TextControl"));
		persist->logMember(this, screenClass, &_topAngleControl, spriteControlClass);
		persist->logMember(this, screenClass, &_topStripControl, spriteControlClass);
	}

	_menuBarSprite.persist(persist, "mMenuBarSprite");
	_topMenuBarSprite.persist(persist, "mTopMenuBarSprite");
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mpFileList", (void **)&_fileList, ClassInfo::findByName("SidneyListBox"));

	if (!persist->isSaving())
		_sidneyMgr->buildHeaderSprites(&_screenNameText, &_menuBarSprite, &_topMenuBarSprite);
}

void SidneyTranslateScreen::onScreenShown() {
	if (_fileList) {
		if (_fileList->isVisible())
			_fileList->hide();
	}
}

bool SidneyTranslateScreen::translateFile(SidneyFile *file) {
	bool translated = false;
	int fileType = file->getFileType();

	_sidneyMgr->hideMessageBox();

	if (fileType < 27 || fileType > 30) {
		Point position(-1, -1);

		_sidneyMgr->showMessageBox(_sidneyText->getString("NotTranslatable", ""), 1, true, &position);
	} else if (!g_engine->isChineseBuild() && fileType == 30 && g_engine->getApp()->getStageMgr()->getEgo() == 507) {
		_sidneyMgr->queueMsg("02O4Z2ZZ81", nullptr, 1, true, true);
	} else {
		translated = true;
		_curFileType = fileType;
		_translateWindow.openFile(file);
	}

	return translated;
}

void SidneyTranslateScreen::showFileList() {
	if (_fileList) {
		if (!_fileList->isVisible()) {
			_fileList->clear(325);
			_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
			_fileList->setVisible(true);
		}

		return;
	}

	Rect listRect(0, 0, 153, 325);

	_fileList = new SidneyListBox(&listRect);
	_fileList->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("FileList", "").c_str(), 0, nullptr);

	const Point *origin = g_engine->getSidneyOrigin();
	Point position(origin->x + 33, (SidneyMgr::kAreaHeight - 325) / 2 + origin->y - 5);

	_fileList->moveTo(&position);
	_fileList->setListBoxId(1000);
	_fileList->setFont("sid_text_14");
	_fileList->setBoldFont("sid_text_14_grn");
	_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
	_fileList->setVisible(true);
	addChildAfter(&_menu1, _fileList, true);
	_sidneyMgr->playEmptyFilelistDialog();
}

void SidneyTranslateScreen::showTranslatePrompt() {
	_yesNoBox.setup();
	_yesNoBox.setSubject(_sidneyText->getString("Subject", ""));
	_yesNoBox.setQuestion(_sidneyText->getString("Question", ""));

	if (!_yesNoBox.isVisible())
		_yesNoBox.setVisible(true);
}

void SidneyTranslateScreen::onInputEntered(const char *input) {
	Common::String text = input;
	Common::String keyword = _sidneyText->getString("SUMScript1", "");

	_inputBox.hide();
	removeChild(&_inputBox);

	if (text.equalsIgnoreCase(keyword)) {
		_translateWindow.onKeywordAccepted();
	} else {
		_yesNoBox.setup();
		_yesNoBox.setSubject(_sidneyText->getString("BadInput1", ""));
		_yesNoBox.setQuestion(_sidneyText->getString("BadInput2", ""));

		if (!_yesNoBox.isVisible())
			_yesNoBox.setVisible(true);
	}
}

void SidneyTranslateScreen::onNotifyTarget(int code) {
	if (code >= 1000 && code < 1999) {
		ListItem *selected = _fileList->getSelectedItem();
		SidneyFile *file = static_cast<SidneyListBoxData *>(selected->getExtraData())->getFile();

		if (file->getFileType() && translateFile(file))
			_fileList->hide();

		return;
	}

	if (code == 1) {
		showFileList();
	} else if (code > 1) {
		if (code <= 9) {
			_translateWindow.selectLanguage(code);
		} else {
			switch (code) {
			case 10:
				if (!g_engine->isChineseBuild() && _curFileType == 30 && g_engine->getApp()->getStageMgr()->getEgo() == 507)
					_sidneyMgr->queueMsg("02O4Z2ZZ81", nullptr, 1, true, true);
				else
					_translateWindow.translateNow();

				break;
			case 11:
				_yesNoBox.hide();
				addChildBefore(&_yesNoBox, &_inputBox, true);
				_inputBox.setup();
				_inputBox.setVisible(true);

				break;
			case 12:
				_yesNoBox.hide();

				break;
			default:
				if (code == 13 && g_engine->getApp()->getStageMgr()->getEgo() != 529) {
					if (_curFileType == 28) {
						g_engine->getApp()->getFlagMgr()->setFlagTrue(148);
						_sidneyMgr->queueMsg("02od95epf2", nullptr, 1, true, true);
					} else {
						g_engine->getApp()->getFlagMgr()->setFlagTrue(149);
						_sidneyMgr->queueMsg("02o945epf2", nullptr, 1, true, true);
					}
				}

				break;
			}
		}
	}
}

void SidneyTranslateScreen::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

TranslateWindow::TranslateWindow() : SidneyWindow(), _didTranslation(false), _fromLanguage(0), _toLanguage(0), _translateArea(nullptr), _textHeight(0), _sidneyMgr(nullptr), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("TranslateWindow", this);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	_fontStr = "sid_text_14";
	addChildFirst(&_selectionPanel, true);
	addChildFirst(&_fromLabel, true);
	addChildFirst(&_toLabel, true);
	addChildFirst(&_languageButtons[0], true);
	addChildFirst(&_languageButtons[1], true);
	addChildFirst(&_languageButtons[2], true);
	addChildFirst(&_languageButtons[3], true);
	addChildFirst(&_arrows, true);
	addChildFirst(&_languageButtons[4], true);
	addChildFirst(&_languageButtons[5], true);
	addChildFirst(&_languageButtons[6], true);
	addChildFirst(&_languageButtons[7], true);
	addChildFirst(&_translateButton, true);
}

TranslateWindow::TranslateWindow(int dynamicCtor) : SidneyWindow(dynamicCtor), _selectionPanel(dynamicCtor), _fromLabel(dynamicCtor), _toLabel(dynamicCtor), _translateButton(dynamicCtor), _languageButtons{SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor), SidneyStickyButton(dynamicCtor)}, _arrows(dynamicCtor), _didTranslation(false), _messageTimer(dynamicCtor), _fromLanguage(0), _toLanguage(0), _translateArea(nullptr), _textHeight(0), _sidneyMgr(nullptr), _file(nullptr), _parent(nullptr), _sidneyFile(nullptr) {
	ClassInfo::registerObject("TranslateWindow", this);
}

TranslateWindow::~TranslateWindow() {
	ClassInfo::unregisterObject("TranslateWindow", this);

	if (_translateArea)
		delete _translateArea;
}

ClassInfo *TranslateWindow::initClassInfo() {
	static const char *const parents[] = {"SidneyWindow"};

	return new ClassInfo("TranslateWindow", 1, 3252, 500, reinterpret_cast<CreateInstanceFunction>(&TranslateWindow::createInstance), reinterpret_cast<PersistCallbackFunction>(&TranslateWindow::serializeFieldsCallback), nullptr, 1, parents);
}

void *TranslateWindow::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TranslateWindow", kInstanceKindHeap);
}

void TranslateWindow::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

TranslateWindow *TranslateWindow::createInstance() {
	return new TranslateWindow(0);
}

void TranslateWindow::serializeFieldsCallback(TranslateWindow *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TranslateWindow::serializeFields(Persist *persist, int version) {
	const int defaultZeroInt = 0;
	const bool defaultFalse = false;

	Persist::persistString(persist, "mFontStr", &_fontStr);
	Persist::persistValue(persist, "mFromLanguage", &_fromLanguage, &defaultZeroInt);
	Persist::persistValue(persist, "mToLanguage", &_toLanguage, &defaultZeroInt);
	persist->persistInstanceReference("mpTranslateArea", (void **)&_translateArea, ClassInfo::findByName("SidneyListBox"));
	Persist::persistValue(persist, "mTextHeight", &_textHeight, &defaultZeroInt);

	if (Gk3Engine::isDeveloperMode()) {
		ClassInfo *windowClass = ClassInfo::findByName("TranslateWindow");
		ClassInfo *textControlClass = ClassInfo::findByName("TextControl");
		ClassInfo *stickyButtonClass = ClassInfo::findByName("SidneyStickyButton");

		persist->comment("member: type=%s, owner type=%s", "SidneyControl", "TranslateWindow");
		persist->logMember(this, windowClass, &_fromLabel, textControlClass);
		persist->logMember(this, windowClass, &_toLabel, textControlClass);
		persist->logMember(this, windowClass, &_translateButton, ClassInfo::findByName("SidneyButton"));
		persist->logMember(this, windowClass, &_languageButtons[0], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[1], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[2], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[3], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[4], stickyButtonClass);
		persist->logMember(this, windowClass, &_languageButtons[5], stickyButtonClass);
		persist->comment("member: type=%s, owner type=%s", "SidneyStickyButton", "TranslateWindow");
		persist->logMember(this, windowClass, &_languageButtons[7], stickyButtonClass);
		persist->logMember(this, windowClass, &_arrows, ClassInfo::findByName("SpriteControl"));
	}

	Persist::persistBool(persist, "mDidTranslation", &_didTranslation, &defaultFalse);

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "Timer", "TranslateWindow");

	persist->persistInstanceReference("mpSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpFile", (void **)&_file, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyTranslateScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
}

void TranslateWindow::setup(int32 left, int32 top, int32 right, int32 bottom) {
	SidneyWindow::init(left, top, right, bottom, nullptr);

	Rect listRect(left, top + 17, left + 526, top + 256);

	_translateArea = new SidneyListBox(&listRect);
	_translateArea->setSelectionEnabled(false);
	_translateArea->setLeftMargin(19);
	_translateArea->setTopMargin(13);
	_translateArea->setVisible(true);
	addChildFirst(_translateArea, true);

	Rect panelRect(left, top + 255, left + 526, top + 340);

	_selectionPanel.setRect(&panelRect);
	_selectionPanel.setVisible(true);
	_sidneyFile->setSection("Translate Screen");
	_fromLabel.setFontByName("sid_pdn_10_ul");
	_fromLabel.setText(_sidneyFile->getString("From", "").c_str());

	Point position(left + 50, top + 258);

	_fromLabel.moveTo(&position);
	_fromLabel.setVisible(true);
	_toLabel.setFontByName("sid_pdn_10_ul");
	_toLabel.setText(_sidneyFile->getString("To", "").c_str());
	position = Point(left + 170, top + 258);
	_toLabel.moveTo(&position);
	_toLabel.setVisible(true);
	position = Point(left + 105, top + 271);
	_arrows.setSprite(&position, g_engine->getSprite("s_from_to", 0, 0));
	_arrows.setVisible(true);

	GNotifyTarget *target = nullptr;

	if (_parent)
		target = static_cast<GNotifyTarget *>(_parent);

	SidneyButtonSpec spec;
	Common::String label = _sidneyFile->getString("English", "");

	label.toUppercase();
	spec.origin = Point(left + 32, top + 271);
	spec.text = label;
	spec.commandId = 2;
	spec.width = 70;
	_languageButtons[0].init(&spec, target);
	_languageButtons[0].enable();
	_languageButtons[0].invalidate();
	_fromLanguage = 2;

	label = _sidneyFile->getString("Latin", "");
	label.toUppercase();
	spec.origin = Point(left + 32, top + 287);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 3;
	_languageButtons[1].init(&spec, target);

	label = _sidneyFile->getString("French", "");
	label.toUppercase();
	spec.origin = Point(left + 32, top + 303);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 4;
	_languageButtons[2].init(&spec, target);

	label = _sidneyFile->getString("Italian", "");
	label.toUppercase();
	spec.origin = Point(left + 32, top + 319);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 5;
	_languageButtons[3].init(&spec, target);

	label = _sidneyFile->getString("English", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 271);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 6;
	_languageButtons[4].init(&spec, target);

	label = _sidneyFile->getString("Latin", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 287);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 7;
	_languageButtons[5].init(&spec, target);
	_languageButtons[5].enable();
	_languageButtons[5].invalidate();
	_toLanguage = 7;

	label = _sidneyFile->getString("French", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 303);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 8;
	_languageButtons[6].init(&spec, target);

	label = _sidneyFile->getString("Italian", "");
	label.toUppercase();
	spec.origin = Point(left + 147, top + 319);
	spec.text = label;
	spec.width = 70;
	spec.commandId = 9;
	_languageButtons[7].init(&spec, target);

	label = _sidneyFile->getString("TranslateNow", "");
	spec.origin = Point(left + 306, top + 291);
	spec.text = label;
	spec.width = -1;
	spec.commandId = 10;
	_translateButton.init(&spec, target);
	_messageTimer.setParent(this);
}

void TranslateWindow::onKeywordAccepted() {
	addTextLine(kSingleSpace);
	addTextBlock(kTranslateTextNameSumUpdate);
	g_engine->getApp()->getFlagMgr()->setFlagTrue(118);
	showTranslation();
	_sidneyFile->setSection("Translate Screen");
	addTextLine(kSingleSpace);
	addTextLine(_sidneyFile->getString("Updating", "").c_str());

	SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

	sidneyMgr->queueMsg("02OFS2ZPF5", nullptr, 1, true, true);
	g_engine->getApp()->getScoreMgr()->increaseScore(333);
}

void TranslateWindow::openFile(SidneyFile *file) {
	_didTranslation = false;
	_textHeight = 0;
	_file = file;

	Common::String fileName = file->getFileName();

	SidneyWindow::setTitle(fileName.c_str());
	_translateArea->clear(238);
	_sidneyFile->setSection("Translate Screen");

	Common::String line = Common::String::format(_sidneyFile->getString("OpenFile", "").c_str(), fileName.c_str());

	addTextLine(line.c_str());
	addTextLine(kSingleSpace);

	int32 blockIndex = _file->getFileType() - 27;

	if (_file->getFileType() == 30) {
		g_engine->getApp()->getFlagMgr()->setFlagTrue(119);

		if (g_engine->getApp()->getFlagMgr()->isFlagSet(118))
			++blockIndex;
	}

	addTextBlock(kTranslateTextNames[blockIndex]);
	invalidate();

	if (!_visible)
		setVisible(true);
}

void TranslateWindow::translateNow() {
	int fileType = _file->getFileType();
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	_sidneyFile->setSection("Translate Screen");

	if ((fileType == 28 && _fromLanguage != 4) || (fileType == 29 && _fromLanguage != 5) || ((fileType == 27 || fileType == 30) && _fromLanguage != 3)) {
		Point position(-1, -1);

		_sidneyMgr->showMessageBox(_sidneyFile->getString("WrongFrom", ""), 1, true, &position);
		return;
	}

	if (_toLanguage == 6) {
		if (fileType != 30 || flagMgr->isFlagSet(118)) {
			if (_didTranslation) {
				Point position(-1, -1);

				_sidneyMgr->showMessageBox(_sidneyFile->getString("NoFurther", ""), 1, true, &position);
				return;
			}
		} else {
			openFile(_file);
		}

		showTranslation();
	} else {
		SidneyMgr *sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

		if (g_engine->getApp()->getStageMgr()->getEgo() == 529)
			sidneyMgr->queueMsg("02oc02zq91", nullptr, 1, true, true);
		else
			sidneyMgr->queueMsg("02OC02ZFH1", nullptr, 1, true, true);
	}
}

void TranslateWindow::showTranslation() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	int32 textHeight = _textHeight;

	if (textHeight >= 202)
		_translateArea->setScrollPosition(textHeight);

	addTextLine(kSingleSpace);
	_sidneyFile->setSection("Translate Screen");

	Common::String language;

	if (_file->getFileType() == 28)
		language = _sidneyFile->getString("French", "");
	else if (_file->getFileType() == 29)
		language = _sidneyFile->getString("Italian", "");
	else
		language = _sidneyFile->getString("Latin", "");

	Common::String line = Common::String::format(_sidneyFile->getString("Translating", "").c_str(), language.c_str());

	addTextLine(line.c_str());
	addTextLine(kSingleSpace);

	int32 blockIndex;

	if (_file->getFileType() == 30 && flagMgr->isFlagSet(118))
		blockIndex = _file->getFileType() - 26;
	else
		blockIndex = _file->getFileType() - 27;

	Common::String block = Common::String(kTranslateTextNames[blockIndex]) + "T";

	addTextBlock(block.c_str());

	if (_file->getFileType() == 30 && !flagMgr->isFlagSet(118))
		_parent->showTranslatePrompt();

	if ((_file->getFileType() == 28 && !flagMgr->isFlagSet(148)) || (_file->getFileType() == 29 && !flagMgr->isFlagSet(149))) {
		if (!_parent) {
			warning("TranslateWindow::showTranslation(): there is no parent screen");
			return;
		}

		_messageTimer.setPeriod(2000);
		_messageTimer.getNotify()->setTarget(static_cast<GNotifyTarget *>(_parent)->getHandle());
		_messageTimer.getNotify()->setCode(13);
		_messageTimer.start();
	}

	if ((_file->getFileType() == 28 && !flagMgr->isFlagSet(148)) || (_file->getFileType() == 29 && !flagMgr->isFlagSet(149))) {
		_messageTimer.setPeriod(2000);
		_messageTimer.getNotify()->setTarget(static_cast<GNotifyTarget *>(_parent)->getHandle());
		_messageTimer.getNotify()->setCode(13);
		_messageTimer.start();
	}

	int scoreIndex = _file->getFileType() - 27;

	if (scoreIndex == 0)
		g_engine->getApp()->getScoreMgr()->increaseScore(332);
	else if (scoreIndex == 1)
		g_engine->getApp()->getScoreMgr()->increaseScore(150);
	else if (scoreIndex == 2)
		g_engine->getApp()->getScoreMgr()->increaseScore(194);

	_didTranslation = true;
}

void TranslateWindow::addTextLine(const char *text) {
	TextBox *box = new TextBox();

	box->_center = false;

	Rect rect(0, 0, 488, g_engine->getScreenSize()->y);

	box->setup(text, &rect, g_engine->getFontMgr()->getFont(_fontStr.c_str()));

	Point size(488, box->_yOffset);

	box->setSize(&size);
	_textHeight += box->_yOffset;
	_translateArea->addControlItem(box, nullptr);
}

void TranslateWindow::addTextBlock(const char *keyPrefix) {
	_sidneyFile->setSection("Translate Screen");

	int32 index = 1;
	Common::String line = _sidneyFile->getString(Common::String::format("%s%d", keyPrefix, index).c_str(), "");

	while (!line.empty()) {
		if (line == "<space>")
			line = kSingleSpace;

		addTextLine(line.c_str());
		++index;
		line = _sidneyFile->getString(Common::String::format("%s%d", keyPrefix, index).c_str(), "");
	}
}

void TranslateWindow::selectLanguage(int languageId) {
	switch (languageId) {
	case 2:
		_languageButtons[1].clearActive();
		_languageButtons[2].clearActive();
		_languageButtons[3].clearActive();

		break;
	case 3:
		_languageButtons[0].clearActive();
		_languageButtons[2].clearActive();
		_languageButtons[3].clearActive();

		break;
	case 4:
		_languageButtons[1].clearActive();
		_languageButtons[0].clearActive();
		_languageButtons[3].clearActive();

		break;
	case 5:
		_languageButtons[1].clearActive();
		_languageButtons[2].clearActive();
		_languageButtons[0].clearActive();

		break;
	case 6:
		_languageButtons[5].clearActive();
		_languageButtons[6].clearActive();
		_languageButtons[7].clearActive();

		break;
	case 7:
		_languageButtons[4].clearActive();
		_languageButtons[6].clearActive();
		_languageButtons[7].clearActive();

		break;
	case 8:
		_languageButtons[5].clearActive();
		_languageButtons[4].clearActive();
		_languageButtons[7].clearActive();

		break;
	case 9:
		_languageButtons[5].clearActive();
		_languageButtons[6].clearActive();
		_languageButtons[4].clearActive();

		break;
	default:
		break;
	}

	if (languageId >= 6)
		_toLanguage = languageId;
	else
		_fromLanguage = languageId;
}

void TranslateWindow::setParent(SidneyTranslateScreen *parent) {
	_parent = parent;
}

void TranslateWindow::setConfigFile(ConfigFile *file) {
	_sidneyFile = file;
}

} // End of namespace Gk3
