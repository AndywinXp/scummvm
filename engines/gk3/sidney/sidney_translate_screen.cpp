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
#include "gk3/config/config_file.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/list_item.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_list_box_data.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_translate_screen.h"

namespace Gk3 {

SidneyTranslateScreen::SidneyTranslateScreen() : ParentControl(g_engine->getSidneyScreenRect()), GNotifyTarget(), _curFileType(0), _sidneyMgr(nullptr), _sidneyText(nullptr), _fileList(nullptr) {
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
}

SidneyTranslateScreen::~SidneyTranslateScreen() {
	if (_fileList)
		delete _fileList;

	delete _sidneyText;
	_topMenuBarSprite.release();
	_menuBarSprite.release();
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
	} else if (fileType == 30 && g_engine->getApp()->getStageMgr()->getEgo() == 507) {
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
				if (_curFileType == 30 && g_engine->getApp()->getStageMgr()->getEgo() == 507)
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

} // End of namespace Gk3
