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
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/list_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/search_windows.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/widgets.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

SidneySuspectsScreen::SidneySuspectsScreen() : ParentControl(g_engine->getSidneyScreenRect()), GNotifyTarget(), _curProfile(0), _curFile(nullptr), _match(false), _matchProfile(0), _matchProfileIndex(0), _lsrPrint(false), _sidneyMgr(nullptr), _sidneyText(nullptr), _fileList(nullptr) {
	ClassInfo::registerObject("SidneySuspectsScreen", this);

	for (int32 i = 0; i < kProfileCount; i++)
		_profiles[i] = nullptr;

	for (int32 i = 0; i < kFileTypeCount; i++)
		_linksList[i] = false;

	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

	Common::String basename = _sidneyMgr->getLocalizeFile();
	Common::String fileName = basename + ".txt";

	_sidneyText = new ConfigFile(fileName.c_str(), basename.c_str());

	if (!_sidneyText->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Sidney text file '%s'.", basename.c_str());

		return;
	}

	_sidneyText->setSection("Suspects Screen");

	GNotifyTarget *target = static_cast<GNotifyTarget *>(this);
	SidneyButtonSpec src;
	SidneyButtonSpec menu1Specs[1];

	src.text = _sidneyText->getString("MenuItem1", "");
	src.center = false;
	src.commandId = 1;
	menu1Specs[0] = src;
	_menu1.init(menu1Specs, 1, target);

	SidneyButtonSpec menu2Specs[8];

	src.text = _sidneyText->getString("Menu2Item1", "");
	src.center = false;
	src.commandId = 2;
	menu2Specs[0] = src;
	src.text = _sidneyText->getString("Menu2Item2", "");
	src.center = false;
	src.commandId = 3;
	menu2Specs[1] = src;
	src.text = _sidneyText->getString("Menu2Item3", "");
	src.center = false;
	src.commandId = 4;
	menu2Specs[2] = src;
	src.text = _sidneyText->getString("Menu2Item4", "");
	src.center = false;
	src.commandId = 5;
	menu2Specs[3] = src;
	src.text = _sidneyText->getString("Menu2Item5", "");
	src.center = false;
	src.commandId = 6;
	menu2Specs[4] = src;
	src.text = _sidneyText->getString("Menu2Item6", "");
	src.center = false;
	src.commandId = 7;
	menu2Specs[5] = src;
	src.text = _sidneyText->getString("Menu2Item7", "");
	src.center = false;
	src.commandId = 8;
	menu2Specs[6] = src;
	src.text = _sidneyText->getString("Menu2Item8", "");
	src.center = false;
	src.commandId = 9;
	menu2Specs[7] = src;
	_menu2.init(menu2Specs, 8, target);

	SidneyButtonSpec menu3Specs[4];

	src.text = _sidneyText->getString("Menu3Item1", "");
	src.center = false;
	src.commandId = 12;
	menu3Specs[0] = src;
	src.text = _sidneyText->getString("Menu3Item2", "");
	src.enabled = false;
	src.center = false;
	src.commandId = 13;
	menu3Specs[1] = src;
	src.text = _sidneyText->getString("Menu3Item3", "");
	menu3Specs[2] = src;
	src.text = _sidneyText->getString("Menu3Item4", "");
	src.center = false;
	src.enabled = true;
	src.commandId = 14;
	menu3Specs[3] = src;
	_menu3.init(menu3Specs, 4, target);

	_menuName1.setText(_sidneyText->getString("Menu1Name", "").c_str());
	_menuName1.setMenu(&_menu1);
	_menuName1.setVisible(true);
	_menuName2.setText(_sidneyText->getString("Menu2Name", "").c_str());
	_menuName2.setMenu(&_menu2);
	_menuName2.setVisible(true);
	_menuName3.setText(_sidneyText->getString("Menu3Name", "").c_str());
	_menuName3.setMenu(&_menu3);
	_menuName3.showDisabled();
	_menuName3.setVisible(true);

	Control *menuNames[3];

	menuNames[0] = &_menuName1;
	menuNames[1] = &_menuName2;
	menuNames[2] = &_menuName3;

	Common::String title = _sidneyText->getString("ScreenName", "");

	_sidneyMgr->setupScreenHeader(this, &_menuBarControl, &_screenNameText, title.c_str(), &_topAngleControl, &_topStripControl, &_menuBarSprite, &_topMenuBarSprite, menuNames, 3, 16);
	_sidneyMgr->buildHeaderSprites(&_screenNameText, &_menuBarSprite, &_topMenuBarSprite);
	_menu1.setMenuName(&_menuName1);
	_menu2.setMenuName(&_menuName2);
	_menu3.setMenuName(&_menuName3);
	addChildFirst(&_menu1, true);
	addChildFirst(&_menuName1, true);
	addChildFirst(&_menu2, true);
	addChildFirst(&_menuName2, true);
	addChildFirst(&_menu3, true);
	addChildFirst(&_menuName3, true);

	int32 windowTop = (SidneyMgr::kAreaHeight - 325) / 2 + 15;

	_fileViewWindow.init(13, windowTop, 166, (SidneyMgr::kAreaHeight - 325) / 2 + 165, nullptr);
	addChildLast(&_fileViewWindow, true);

	int32 matchWidth = _sidneyText->getInt("kMatchWindowWidth", 0);
	int32 matchHeight = _sidneyText->getInt("kMatchWindowHeight", 0);

	_matchWindow.setParent(this);
	_matchWindow.setConfigFile(_sidneyText);

	int32 matchLeft = (SidneyMgr::kAreaWidth - matchWidth) / 2;
	int32 matchTop = (SidneyMgr::kAreaHeight - matchHeight) / 2 + 15;

	_matchWindow.setup(matchLeft, matchTop, matchWidth + matchLeft - 1, matchHeight + matchTop - 19);
	_matchWindow.setTitleAlignment(24);
	addChildFirst(&_matchWindow, true);
	_curProfile = 0;

	for (int32 i = 0; i < kProfileCount; i++)
		_profiles[i] = nullptr;

	_fileList = nullptr;

	for (int32 i = 0; i < kFileTypeCount; i++)
		_linksList[i] = false;

	_match = false;
	_matchTimer.setParent(this);

	Point zero(0, 0);

	_backgroundControl.setSprite(&zero, g_engine->getSprite("s_bkgnd", 0, 0));
	_backgroundControl.setVisible(true);
	addChildLast(&_backgroundControl, true);
	ParentControl::moveTo(g_engine->getSidneyOrigin());
}

SidneySuspectsScreen::SidneySuspectsScreen(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _fileViewWindow(dynamicCtor), _matchWindow(dynamicCtor), _matchTimer(dynamicCtor), _menu1(dynamicCtor), _menuName1(dynamicCtor), _menu2(dynamicCtor), _menuName2(dynamicCtor), _menu3(dynamicCtor), _menuName3(dynamicCtor), _menuBarControl(dynamicCtor), _backgroundControl(dynamicCtor), _screenNameText(dynamicCtor), _topAngleControl(dynamicCtor), _topStripControl(dynamicCtor), _curProfile(0), _curFile(nullptr), _match(false), _matchProfile(0), _matchProfileIndex(0), _lsrPrint(false), _sidneyMgr(nullptr), _sidneyText(nullptr), _fileList(nullptr) {
	ClassInfo::registerObject("SidneySuspectsScreen", this);

	for (int32 i = 0; i < kProfileCount; i++)
		_profiles[i] = nullptr;

	for (int32 i = 0; i < kFileTypeCount; i++)
		_linksList[i] = false;
}

SidneySuspectsScreen::~SidneySuspectsScreen() {
	ClassInfo::unregisterObject("SidneySuspectsScreen", this);

	if (_fileList)
		delete _fileList;

	for (int32 i = 0; i < kProfileCount; i++) {
		if (_profiles[i]) {
			if (_profiles[i]->isVisible())
				removeChild(_profiles[i]);

			delete _profiles[i];
		}
	}

	delete _sidneyText;
	_topMenuBarSprite.release();
	_menuBarSprite.release();
}

ClassInfo *SidneySuspectsScreen::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneySuspectsScreen", 2, 5096, 500, reinterpret_cast<CreateInstanceFunction>(&SidneySuspectsScreen::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneySuspectsScreen::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneySuspectsScreen::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneySuspectsScreen", kInstanceKindHeap);
}

void SidneySuspectsScreen::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneySuspectsScreen *SidneySuspectsScreen::createInstance() {
	return new SidneySuspectsScreen(0);
}

void SidneySuspectsScreen::serializeFieldsCallback(SidneySuspectsScreen *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneySuspectsScreen::serializeFields(Persist *persist, int version) {
	const int defaultZeroInt = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mCurProfile", &_curProfile, &defaultZeroInt);
	persist->persistLinkWindowArray("mProfiles", &_profiles[0], &_profiles[kProfileCount], false);

	ClassInfo *screenClass = ClassInfo::findByName("SidneySuspectsScreen");

	if (Gk3Engine::isDeveloperMode())
		persist->logMember(this, screenClass, &_fileViewWindow, ClassInfo::findByName("SidneyWindow"));

	persist->persistInstanceReference("mpCurFile", (void **)&_curFile, ClassInfo::findByName("SidneyFile"));
	persist->persistBoolRange("mLinksList", &_linksList[0], &_linksList[kFileTypeCount], 1);

	if (Gk3Engine::isDeveloperMode()) {
		persist->logMember(this, screenClass, &_matchWindow, ClassInfo::findByName("MatchWindow"));
		persist->logMember(this, screenClass, &_matchTimer, ClassInfo::findByName("Timer"));
	}

	Persist::persistBool(persist, "mMatch", &_match, &defaultFalse);
	Persist::persistValue(persist, "mMatchProfile", &_matchProfile, &defaultZeroInt);
	Persist::persistValue(persist, "mMatchProfileIndex", &_matchProfileIndex, &defaultZeroInt);
	Persist::persistBool(persist, "mLSRPrint", &_lsrPrint, &defaultFalse);

	if (Gk3Engine::isDeveloperMode()) {
		ClassInfo *menuClass = ClassInfo::findByName("SidneyMenu");
		ClassInfo *menuNameClass = ClassInfo::findByName("SidneyMenuName");
		ClassInfo *spriteControlClass = ClassInfo::findByName("SpriteControl");

		persist->comment("member: type=%s, owner type=%s", "SidneyMenu", "SidneySuspectsScreen");
		persist->comment("member: type=%s, owner type=%s", "SidneyMenuName", "SidneySuspectsScreen");
		persist->logMember(this, screenClass, &_menu2, menuClass);
		persist->logMember(this, screenClass, &_menuName2, menuNameClass);
		persist->logMember(this, screenClass, &_menu3, menuClass);
		persist->logMember(this, screenClass, &_menuName3, menuNameClass);
		persist->logMember(this, screenClass, &_menuBarControl, spriteControlClass);
		persist->logMember(this, screenClass, &_backgroundControl, spriteControlClass);
		persist->logMember(this, screenClass, &_screenNameText, ClassInfo::findByName("TextControl"));
		persist->logMember(this, screenClass, &_topAngleControl, spriteControlClass);
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneySuspectsScreen");
	}

	_menuBarSprite.persist(persist, "mMenuBarSprite");
	_topMenuBarSprite.persist(persist, "mTopMenuBarSprite");
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mpFileList", (void **)&_fileList, ClassInfo::findByName("SidneyListBox"));

	if (!persist->isSaving())
		_sidneyMgr->buildHeaderSprites(&_screenNameText, &_menuBarSprite, &_topMenuBarSprite);
}

void SidneySuspectsScreen::onScreenShown() {
	if (_fileList && _fileList->isVisible())
		_fileList->hide();

	int currentTime = g_engine->getApp()->getStageMgr()->getCurrentTime();
	SidneyButtonSpec spec;

	_sidneyText->setSection("Suspects Screen");

	if (currentTime >= 9 && !_menu2.hasCommandId(10)) {
		spec.text = _sidneyText->getString("Menu2Item9", "");
		spec.width = -1;
		spec.center = false;
		spec.commandId = 10;
		_menu2.addButton(&spec);
	}

	if (g_engine->getApp()->getFlagMgr()->isFlagSet(162) && currentTime >= 10 && !_menu2.hasCommandId(11)) {
		spec.text = _sidneyText->getString("Menu2Item10", "");
		spec.width = -1;
		spec.center = false;
		spec.commandId = 11;
		_menu2.addButton(&spec);
		showProfile(9);
		setCurrentFile(_sidneyMgr->getRootFile()->findFileById(8));
		linkCurrentFile();
	}
}

void SidneySuspectsScreen::showProfile(int profile) {
	LinkWindow *current = _profiles[_curProfile];

	if (current) {
		if (current->isVisible())
			current->hide();

		removeChild(_profiles[_curProfile]);
	}

	if (!_profiles[profile]) {
		_profiles[profile] = new LinkWindow();
		_profiles[profile]->setParent(this);
		_profiles[profile]->setupProfile(profile);
		_menu3.enableButton(2);
	}

	addChildBefore(&_backgroundControl, _profiles[profile], true);

	const Point *origin = g_engine->getSidneyOrigin();
	Point position(origin->x + 181, (SidneyMgr::kAreaHeight - 325) / 2 + origin->y + 15);

	_profiles[profile]->moveTo(&position);
	_profiles[profile]->setVisible(true);
	_curProfile = profile;
}

void SidneySuspectsScreen::linkCurrentFile() {
	_sidneyText->setSection("Suspects Screen");

	LinkWindow *current = _profiles[_curProfile];

	if (current) {
		current->addLink(_curFile);
	} else {
		Point position(-1, -1);

		_sidneyMgr->showMessageBox(_sidneyText->getString("NoSuspect", ""), 1, true, &position);
	}
}

void SidneySuspectsScreen::unlinkCurrentFile() {
	if (!_profiles[_curProfile]) {
		warning("SidneySuspectsScreen::unlinkCurrentFile(): the current profile has no window");
		return;
	}

	_profiles[_curProfile]->removeCurrentLink();
}

void SidneySuspectsScreen::startMatch() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	int ego = g_engine->getApp()->getStageMgr()->getEgo();

	if (ego == 507) {
		_sidneyMgr->queueMsg("02o7a2zqr1", nullptr, 1, true, true);
		return;
	}

	int fileType = _curFile->getFileType();

	_matchProfile = -1;
	_lsrPrint = false;

	if (fileType == 12) {
		_matchProfile = findProfileByFingerprintType(2);

		if (_matchProfile == 1)
			flagMgr->setFlag(137, true);

		if (_matchProfile == -1)
			_matchProfile = findProfileByFingerprintType(10);
	} else if (fileType == 13) {
		_matchProfile = findProfileByFingerprintType(3);

		if (_matchProfile == 0)
			flagMgr->setFlag(136, true);
	} else if (fileType == 14) {
		_matchProfile = findProfileByFingerprintType(8);

		if (_matchProfile == 9)
			flagMgr->setFlag(135, true);
	} else if (fileType == 19) {
		if (ego != 507) {
			_lsrPrint = true;
			_matchProfile = findProfileByFingerprintType(4);

			if (_matchProfile == 5)
				flagMgr->setFlag(138, true);
		} else {
			_sidneyMgr->queueMsg("02ox660qr1", nullptr, 1, true, true);
			return;
		}
	}

	beginMatchAnalysis();
}

int SidneySuspectsScreen::findProfileByFingerprintType(int fileType) {
	int profile = 0;

	while (!_profiles[profile] || !_profiles[profile]->hasFingerprintLink() || _profiles[profile]->getFingerprintLinkType() != fileType) {
		if (++profile >= kProfileCount)
			return -1;
	}

	return profile;
}

void SidneySuspectsScreen::beginMatchAnalysis() {
	_sidneyMgr->pushSidneyLock();
	_sidneyText->setSection("Suspects Screen");
	_matchWindow.setStatusText(_sidneyText->getString("MatchAnalyze", "").c_str());
	_matchWindow.setPrintSprite(_curFile->getFileType(), false);
	_matchWindow.deactivateButton(1);
	_matchWindow.deactivateButton(2);

	if (!_matchWindow.isVisible())
		_matchWindow.setVisible(true);

	g_engine->getSoundMgr()->playSound2D(1, "Working3", 100.0f, false, 10, nullptr);
	_matchTimer.setPeriod(1500);
	_matchTimer.getNotify()->setTarget(static_cast<GNotifyTarget *>(this)->getHandle());
	_matchTimer.getNotify()->setCode(17);
	_matchTimer.start();
}

void SidneySuspectsScreen::playMatchScan() {
	_matchWindow.playScan(_curFile->getFileType());
}

void SidneySuspectsScreen::showNextMatchCandidate() {
	for (;;) {
		if (_matchProfileIndex >= kProfileCount) {
			finishMatch();
			return;
		}

		LinkWindow *candidate = _profiles[_matchProfileIndex];

		if (candidate && candidate->hasFingerprintLink())
			break;

		++_matchProfileIndex;
	}

	_matchWindow.setPrintSprite(_profiles[_matchProfileIndex]->getFingerprintLinkType(), false);
	_matchWindow.setCandidateName(_matchProfileIndex);

	int code;

	if (_matchProfile == _matchProfileIndex) {
		code = 20;
	} else {
		code = 19;

		if (!g_engine->isChineseBuild())
			_matchProfileIndex = _matchProfileIndex + 1;
	}

	_matchTimer.setPeriod(1500);
	_matchTimer.getNotify()->setTarget(static_cast<GNotifyTarget *>(this)->getHandle());
	_matchTimer.getNotify()->setCode(code);
	_matchTimer.start();

	if (g_engine->isChineseBuild())
		_matchProfileIndex++;

	if (_matchProfileIndex >= kProfileCount)
		finishMatch();
}

void SidneySuspectsScreen::finishMatch() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	_sidneyMgr->popSidneyLock();
	_sidneyText->setSection("Suspects Screen");

	if (_matchProfile == -1) {
		_matchWindow.setStatusText(_sidneyText->getString("MatchNone", "").c_str());
		_matchWindow.setCandidateName(-1);
		_matchWindow.deactivateButton(1);
		_matchWindow.activateButton(2);

		if (_lsrPrint) {
			if (!flagMgr->isFlagSet(134)) {
				flagMgr->setFlag(134, true);
				_sidneyMgr->queueMsg("02oX660SL1", nullptr, 1, true, true);
			}
		}

		return;
	}

	_matchWindow.setPrintSprite(_curFile->getFileType(), true);
	_matchWindow.setStatusText(_sidneyText->getString("MatchFound", "").c_str());
	_matchWindow.setCandidateName(_matchProfile);
	_matchWindow.activateButton(1);
	_matchWindow.activateButton(2);
	showProfile(_matchProfile);

	if (_matchProfile == 0) {
		g_engine->getApp()->getScoreMgr()->increaseScore(339);
		_sidneyMgr->queueMsg("027x65q3L1", nullptr, 1, true, true);
	} else if (_matchProfile == 1) {
		g_engine->getApp()->getScoreMgr()->increaseScore(341);
		_sidneyMgr->queueMsg("027x65q3L2", nullptr, 1, true, true);
	} else if (_matchProfile == 5) {
		g_engine->getApp()->getScoreMgr()->increaseScore(363);
		_sidneyMgr->queueMsg("02ox660sj1", nullptr, 1, true, true);
	} else if (_matchProfile == 9) {
		g_engine->getApp()->getScoreMgr()->increaseScore(340);
		_sidneyMgr->queueMsg("027x65q3L3", nullptr, 1, true, true);
	}
}

void SidneySuspectsScreen::setCurrentFile(SidneyFile *file) {
	int fileType = file->getFileType();

	if (fileType > 0 && fileType < kFileTypeCount) {
		_curFile = file;
		_sidneyMgr->hideMessageBox();

		Common::String spriteName = Common::String(LinkWindow::kFileTypeNames[fileType]) + "9";

		_fileViewWindow.setTitle(file->getFileName().c_str());
		_fileViewWindow.setTitleAlignment(8);
		_fileViewWindow.setBitmap(g_engine->getSprite(spriteName.c_str(), 0, 0));

		if (!_fileViewWindow.isVisible())
			_fileViewWindow.setVisible(true);

		if (_menuName3.getMode() != 1)
			_menuName3.showEnabled();

		if (fileType >= 12 && fileType < 20 && hasLinkedFingerprint())
			_menu3.enableButton(3);
		else
			_menu3.disableButton(3);
	}
}

void SidneySuspectsScreen::showFileList() {
	if (_fileList && _fileList->isVisible())
		return;

	_sidneyText->setSection("Suspects Screen");

	if (_fileList) {
		_fileList->clear(325);
		_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
		_fileList->setVisible(true);
		return;
	}

	Rect listRect(0, 0, 153, 305);

	_fileList = new SidneyListBox(&listRect);
	_fileList->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("FileList", "").c_str(), 0, nullptr);

	const Point *origin = g_engine->getSidneyOrigin();
	Point position(origin->x + 13, (SidneyMgr::kAreaHeight - 325) / 2 + origin->y + 15);

	_fileList->moveTo(&position);
	_fileList->setListBoxId(1000);
	_fileList->setFont("sid_text_14");
	_fileList->setBoldFont("sid_text_14_grn");
	_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
	_fileList->setVisible(true);
	addChildAfter(&_menu1, _fileList, true);
	_sidneyMgr->playEmptyFilelistDialog();
}

bool SidneySuspectsScreen::hasLinkedFingerprint() {
	int profile = 0;

	while (!_profiles[profile] || !_profiles[profile]->hasFingerprintLink()) {
		if (++profile >= kProfileCount)
			return false;
	}

	return true;
}

bool SidneySuspectsScreen::profileHasLinkOfType(int profile, int fileType) {
	return _profiles[profile] && _profiles[profile]->hasLinkOfType(fileType);
}

void SidneySuspectsScreen::disableMenu3Item(int index) {
	_menu3.disableButton(index);
}

bool SidneySuspectsScreen::isFileTypeLinked(int fileType) const {
	if (fileType < 0 || fileType >= kFileTypeCount) {
		warning("SidneySuspectsScreen::isFileTypeLinked(): file type %d out of range", fileType);
		return false;
	}

	return _linksList[fileType];
}

void SidneySuspectsScreen::setFileTypeLinked(int fileType, bool linked) {
	if (fileType < 0 || fileType >= kFileTypeCount) {
		warning("SidneySuspectsScreen::setFileTypeLinked(): file type %d out of range", fileType);
		return;
	}

	_linksList[fileType] = linked;
}

void SidneySuspectsScreen::onNotifyTarget(int code) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();

	_sidneyText->setSection("Suspects Screen");

	if (code >= 1000 && code < 1999) {
		ListItem *selected = _fileList->getSelectedItem();
		SidneyFile *file = static_cast<SidneyListBoxData *>(selected->getExtraData())->getFile();

		if (!file->getFileType())
			return;

		setCurrentFile(file);
		_fileList->hide();
		return;
	}

	if (code <= 15) {
		if (code == 15) {
			linkCurrentFile();
			_matchWindow.hide();
			return;
		}

		if (code == 1) {
			showFileList();
		} else if (code > 1) {
			if (code <= 11) {
				if (stageMgr->getCurrentTime() < 10) {
					if (!flagMgr->isFlagSet(133) && stageMgr->getEgo() == 529) {
						flagMgr->setFlag(133, true);
						_sidneyMgr->queueMsg("02OC52ZPF1", nullptr, 1, true, true);
					}

					if (!flagMgr->isFlagSet(132) && stageMgr->getEgo() == 507) {
						flagMgr->setFlag(132, true);
						_sidneyMgr->queueMsg("02oc52zpf2", nullptr, 1, true, true);
					}
				}

				showProfile(code - 2);
			} else if (code == 12) {
				linkCurrentFile();
			} else if (code == 13) {
				unlinkCurrentFile();
			} else {
				startMatch();
			}
		}

		return;
	}

	switch (code) {
	case 16:
		_matchWindow.hide();

		break;
	case 17:
		playMatchScan();

		break;
	case 18:
		_matchProfileIndex = 0;
		_matchWindow.setComparisonSprite(_curFile->getFileType());
		_matchWindow.setStatusText(_sidneyText->getString("MatchCompare", "").c_str());
		showNextMatchCandidate();

		break;
	case 19:
		showNextMatchCandidate();

		break;
	case 20:
		finishMatch();

		break;
	default:
		break;
	}
}

void SidneySuspectsScreen::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
