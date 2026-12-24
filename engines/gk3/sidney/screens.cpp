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
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/list_controls.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/email.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/widgets.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

static const Rect kMainScreenRect(0, 0, SidneyMgr::kAreaWidth, SidneyMgr::kAreaHeight);
static const Rect kMakeIDScreenRect(0, 0, SidneyMgr::kAreaWidth, SidneyMgr::kAreaHeight);
static const int kFirstEMail = 38;
static const int kEMailCount = 6;
static const int kEMailListWidth = 250;
static const int kEMailListHeight = 150;
static const int kEgoGrace = 529;

SidneyMainScreen::SidneyMainScreen() : ParentControl(&kMainScreenRect), GNotifyTarget(), _fileList(nullptr), _timer(nullptr), _scanning(false) {
	ClassInfo::registerObject("SidneyMainScreen", this);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	_sidneyText = _sidneyMgr->getSidneyText();
	_sidneyText->setSection("Main Screen");

	GNotifyTarget *target = static_cast<GNotifyTarget *>(this);
	ButtonSpec searchSpec(5, 24, "b_search_u", "b_search_d", "b_search_h", "b_search_x", "SidEnter", nullptr, 0, true, true, 1);

	_searchButton.initFromSpecNames(&searchSpec, target);
	addChildLast(&_searchButton, true);

	int32 step = _searchButton.getRect().right - _searchButton.getRect().left + 3;
	ButtonSpec emailSpec(step + 5, 24, "b_email_u", "b_email_d", "b_email_h", "b_email_x", "SidEnter", nullptr, 0, true, true, 7);

	_emailButton.initFromSpecNames(&emailSpec, target);
	addChildLast(&_emailButton, true);

	ButtonSpec filesSpec(2 * step + 5, 24, "b_files_u", "b_files_d", "b_files_h", "b_files_x", "SidEnter", nullptr, 0, true, true, 8);

	_filesButton.initFromSpecNames(&filesSpec, target);
	addChildLast(&_filesButton, true);

	SidneyButtonSpec exitSpec;

	exitSpec.font = "sid_text_18_ul";
	exitSpec.fontOn = "sid_text_18";
	exitSpec.sideSprite = "s_but18_side";
	exitSpec.middleSprite = "s_but18_stretch";
	exitSpec.sideSpriteOn = "s_but18_side_l";
	exitSpec.middleSpriteOn = "s_but18_stretch_l";

	ButtonSpec analyzeSpec(3 * step + 5, 24, "b_analyze_u", "b_analyze_d", "b_analyze_h", "b_analyze_x", "SidEnter", nullptr, 0, true, true, 2);

	_analyzeButton.initFromSpecNames(&analyzeSpec, target);
	addChildLast(&_analyzeButton, true);

	ButtonSpec translateSpec(4 * step + 5, 24, "b_transl_u", "b_transl_d", "b_transl_h", "b_transl_x", "SidEnter", nullptr, 0, true, true, 3);

	_translateButton.initFromSpecNames(&translateSpec, target);
	addChildLast(&_translateButton, true);

	ButtonSpec addDataSpec(5 * step + 5, 24, "b_addata_u", "b_addata_d", "b_addata_h", "b_addata_x", "SidEnter", nullptr, 0, true, true, 6);

	_addDataButton.initFromSpecNames(&addDataSpec, target);
	addChildLast(&_addDataButton, true);

	ButtonSpec makeIdSpec(6 * step + 5, 24, "b_makeid_u", "b_makeid_d", "b_makeid_h", "b_makeid_x", "SidEnter", nullptr, 0, true, true, 4);

	_makeIdButton.initFromSpecNames(&makeIdSpec, target);
	addChildLast(&_makeIdButton, true);

	ButtonSpec suspectsSpec(7 * step + 5, 24, "b_suspt_u", "b_suspt_d", "b_suspt_h", "b_suspt_x", "SidEnter", nullptr, 0, true, true, 5);

	_suspectsButton.initFromSpecNames(&suspectsSpec, target);
	addChildLast(&_suspectsButton, true);

	exitSpec.text = _sidneyText->getString("MenuItem9", "");
	exitSpec.commandId = 9;
	_exitButton.init(&exitSpec, target);
	addChildLast(&_exitButton, true);

	Point exitPosition(SidneyMgr::kAreaWidth - (_exitButton.getRect().right - _exitButton.getRect().left) - 10, SidneyMgr::kAreaHeight - (_exitButton.getRect().bottom - _exitButton.getRect().top) - 10);

	_exitButton.moveTo(&exitPosition);
	_statusMessage.place(-1, -1);
	addChildFirst(&_statusMessage, true);
	_sidneyText->setSection("AddData Screen");

	Common::String okButton = _sidneyText->getString("OKButton", "");
	Common::String inputPrompt = _sidneyText->getString("InputPrompt", "");
	Common::String inputComplete = _sidneyText->getString("InputComplete", "");

	_addDataDialog.setTexts(inputComplete.c_str(), inputPrompt.c_str(), okButton.c_str());
	_addDataDialog.layout();
	_addDataDialog.setSidneyMgr(_sidneyMgr);
	addChildFirst(&_addDataDialog, true);
	_timer = new Timer();
	_timer->setParent(this);

	Point backgroundPosition(0, 0);

	_background.setSprite(&backgroundPosition, g_engine->getSprite("s_main_scn", 0, 0));
	_background.setVisible(true);
	addChildLast(&_background, false);

	Point origin = _sidneyMgr->getOrigin();

	moveTo(&origin);
	_fileList = nullptr;
}

SidneyMainScreen::SidneyMainScreen(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _background(dynamicCtor), _fileList(nullptr), _addDataButton(dynamicCtor), _analyzeButton(dynamicCtor), _emailButton(dynamicCtor), _makeIdButton(dynamicCtor), _searchButton(dynamicCtor), _suspectsButton(dynamicCtor), _translateButton(dynamicCtor), _filesButton(dynamicCtor), _exitButton(dynamicCtor), _statusMessage(dynamicCtor), _addDataDialog(dynamicCtor), _timer(nullptr), _scanning(false), _sidneyMgr(nullptr), _sidneyText(nullptr) {
	ClassInfo::registerObject("SidneyMainScreen", this);
}

SidneyMainScreen::~SidneyMainScreen() {
	ClassInfo::unregisterObject("SidneyMainScreen", this);
	delete _timer;
	delete _fileList;
}

ClassInfo *SidneyMainScreen::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneyMainScreen", 2, 3072, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMainScreen::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMainScreen::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyMainScreen::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMainScreen", kInstanceKindHeap);
}

void SidneyMainScreen::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyMainScreen *SidneyMainScreen::createInstance() {
	return new SidneyMainScreen(0);
}

void SidneyMainScreen::serializeFieldsCallback(SidneyMainScreen *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMainScreen::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	ClassInfo *ownerClass = ClassInfo::findByName("SidneyMainScreen");

	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyMainScreen");
	persist->persistInstanceReference("mpFileList", (void **)&_fileList, ClassInfo::findByName("SidneyListBox"));
	persist->comment("member: type=%s, owner type=%s", "Button", "SidneyMainScreen");
	persist->comment("member: type=%s, owner type=%s", "Button", "SidneyMainScreen");
	persist->comment("member: type=%s, owner type=%s", "Button", "SidneyMainScreen");
	persist->logMember(this, ownerClass, &_makeIdButton, ClassInfo::findByName("Button"));
	persist->logMember(this, ownerClass, &_searchButton, ClassInfo::findByName("Button"));
	persist->logMember(this, ownerClass, &_suspectsButton, ClassInfo::findByName("Button"));
	persist->logMember(this, ownerClass, &_translateButton, ClassInfo::findByName("Button"));
	persist->logMember(this, ownerClass, &_filesButton, ClassInfo::findByName("Button"));
	persist->logMember(this, ownerClass, &_exitButton, ClassInfo::findByName("SidneyButton"));
	persist->comment("member: type=%s, owner type=%s", "SidneyStatusMessage", "SidneyMainScreen");
	persist->logMember(this, ownerClass, &_addDataDialog, ClassInfo::findByName("AutoInputDialog"));
	persist->persistInstanceReference("mpTimer", (void **)&_timer, ClassInfo::findByName("Timer"));
	Persist::persistBool(persist, "mScanning", &_scanning, &defaultFalse);
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
}

void SidneyMainScreen::onScreenShown() {
	_sidneyText->setSection("AddData Screen");

	if (_fileList && _fileList->isVisible())
		_fileList->hide();
}

void SidneyMainScreen::startAddData() {
	_sidneyMgr->pushSidneyLock();

	if (_fileList && _fileList->isVisible())
		_fileList->hide();

	_scanning = true;
	_statusMessage.setMessage(_sidneyText->getString("WaitForInput", "").c_str());

	if (!_statusMessage.isVisible())
		_statusMessage.setVisible(true);

	_timer->setPeriod(2000);
	_timer->getNotify()->setTarget(getHandle());
	_timer->getNotify()->setCode(10);
	_timer->start();
}

void SidneyMainScreen::startScanner() {
	Generics *generics = g_engine->getApp()->getGenerics();

	generics->setGameVariableInt("SidScanner", 0);
	generics->setFlag("UsingScanner");
	_sidneyMgr->popSidneyLock();
	g_engine->getApp()->getLayerMgr()->push(8, 1);
}

void SidneyMainScreen::processScanResult() {
	Generics *generics = g_engine->getApp()->getGenerics();
	int scanId = 0;

	generics->getGameVariableInt(&scanId, "SidScanner");
	generics->clearFlag("UsingScanner");

	if (scanId != 0 && _sidneyMgr->hasFile(scanId)) {
		if (g_engine->getApp()->getStageMgr()->getEgo() == 529)
			_sidneyMgr->queueMsg("02o4g716r1", nullptr, 1, true, true);
		else
			_sidneyMgr->queueMsg("02o4g2k6r1", nullptr, 1, true, true);

		generics->setGameVariableInt("SidScanner", 0);
		_scanning = false;
		return;
	}

	_sidneyMgr->pushSidneyLock();

	if (scanId == 0) {
		_statusMessage.setMessage(_sidneyText->getString("AbortInput", "").c_str());

		if (!_statusMessage.isVisible())
			_statusMessage.setVisible(true);

		_timer->setPeriod(2000);
		_timer->getNotify()->setTarget(getHandle());
		_timer->getNotify()->setCode(12);
		_timer->start();
		generics->setGameVariableInt("SidScanner", 0);
		_scanning = false;
		return;
	}

	_statusMessage.setMessage(_sidneyText->getString("ScanningItem", "").c_str());
	_statusMessage.setFlash(true, 500);

	if (!_statusMessage.isVisible())
		_statusMessage.setVisible(true);

	Notify notify(getHandle(), 11);

	g_engine->getSoundMgr()->playSound2D(1, "SidScan", 100.0f, false, 10, &notify);
}

void SidneyMainScreen::addScannedItem() {
	int value = 0;

	g_engine->getApp()->getGenerics()->getGameVariableInt(&value, "SidScanner");

	Common::String key = Common::String::format("ScanItem%d", value);
	Common::String text = _sidneyText->getString(key.c_str(), "");

	_addDataDialog.setInputFullText(text.c_str());
	_addDataDialog.setVisible(true);
	_addDataDialog.startAutoType();

	SidneyFile *file = _sidneyMgr->getOrCreateFile(value);

	file->setFileName(text);
	awardScanScore(value);
	g_engine->getApp()->getGenerics()->setGameVariableInt("SidScanner", 0);
	_scanning = false;
}

void SidneyMainScreen::awardScanScore(int scanId) {
	ScoreMgr *scoreMgr = g_engine->getApp()->getScoreMgr();

	switch (scanId) {
	case 1:
		scoreMgr->increaseScore(143);
		break;

	case 2:
		scoreMgr->increaseScore(144);
		break;

	case 3:
		scoreMgr->increaseScore(142);
		break;

	case 4:
		scoreMgr->increaseScore(359);
		break;

	case 5:
		scoreMgr->increaseScore(141);
		break;

	case 6:
		scoreMgr->increaseScore(230);
		break;

	case 7:
		scoreMgr->increaseScore(192);
		break;

	case 9:
		scoreMgr->increaseScore(301);
		break;

	case 12:
		scoreMgr->increaseScore(338);
		break;

	case 13:
		scoreMgr->increaseScore(336);
		break;

	case 14:
		scoreMgr->increaseScore(337);
		break;

	case 19:
		scoreMgr->increaseScore(231);
		break;

	case 20:
		scoreMgr->increaseScore(139);
		break;

	case 21:
		scoreMgr->increaseScore(137);
		break;

	case 22:
		scoreMgr->increaseScore(138);
		break;

	case 23:
		scoreMgr->increaseScore(272);
		break;

	case 24:
		scoreMgr->increaseScore(273);
		break;

	case 25:
		scoreMgr->increaseScore(274);
		break;

	case 26:
		scoreMgr->increaseScore(232);
		break;

	case 27:
		scoreMgr->increaseScore(331);
		break;

	case 28:
		scoreMgr->increaseScore(140);
		break;

	case 29:
		scoreMgr->increaseScore(193);
		break;

	case 33:
		scoreMgr->increaseScore(148);
		break;

	case 34:
		scoreMgr->increaseScore(146);
		break;

	case 35:
		scoreMgr->increaseScore(145);
		break;

	case 36:
		scoreMgr->increaseScore(149);
		break;

	case 37:
		scoreMgr->increaseScore(147);
		break;

	default:
		break;
	}
}

void SidneyMainScreen::showFileList() {
	if (_fileList) {
		if (!_fileList->isVisible()) {
			_fileList->clear(330);
			_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
			_fileList->setVisible(true);
		}

		return;
	}

	Rect rect(0, 0, 153, 330);

	_fileList = new SidneyListBox(&rect);
	_fileList->init(static_cast<GNotifyTarget *>(this), true, _sidneyText->getString("FileList", "").c_str(), 0, nullptr);

	Point position(_sidneyMgr->getOrigin().x + 40, _sidneyMgr->getOrigin().y + (SidneyMgr::kAreaHeight - 348) / 2);

	_fileList->moveTo(&position);
	_fileList->setListBoxId(1000);
	_fileList->setFont("sid_text_14");
	_fileList->setBoldFont("sid_text_14_grn");
	_fileList->addFileItems(_sidneyMgr->getRootFile(), 0);
	_fileList->setVisible(true);
	addChildFirst(_fileList, true);
	_sidneyMgr->playEmptyFilelistDialog();
}

void SidneyMainScreen::onNotifyTarget(int code) {
	if (code >= 1000 && code < 1999) {
		ListItem *selected = _fileList ? _fileList->getSelectedItem() : nullptr;

		if (!selected) {
			warning("SidneyMainScreen::onNotifyTarget(): no selected list item");
			return;
		}

		SidneyFile *file = static_cast<SidneyListBoxData *>(selected->getExtraData())->getFile();

		if (file->getFileType() != 0) {
			_fileList->hide();

			int fileType = file->getFileType();

			if ((fileType < 1 || fileType > 19) && (fileType < 33 || fileType > 37)) {
				if (fileType < 20 || fileType > 26)
					_sidneyMgr->translateFile(file);
				else if (g_engine->getApp()->getStageMgr()->getEgo() == 507)
					_sidneyMgr->queueMsg("02o4z2zz81", nullptr, 1, true, true);
				else
					_sidneyMgr->showFileOnMapScreen(file);
			} else {
				_sidneyMgr->showFileOnSuspectsScreen(file);
			}
		}
	}

	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();

	if (code > 9999)
		return;

	if (code == 9999) {
		_sidneyMgr->showScreen(0);
		Gk3Engine::getCaptionMgr()->removeAllCaptions();
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(16);

		if (g_engine->getApp()->getFlagMgr()->isFlagSet(114)) {
			g_engine->getApp()->getGenerics()->setLocation(nullptr, "r25");
			g_engine->getApp()->getActionMgr()->playSheepFunction("r25_all", "ExitSidney", false, nullptr);
		} else {
			g_engine->getApp()->getGenerics()->setLocation(nullptr, "hal");
		}

		return;
	}

	switch (code) {
	case 1:
		if (stageMgr->getEgo() == 529)
			_sidneyMgr->showScreen(1);
		else
			_sidneyMgr->queueMsg("02O6I2ZQR1", nullptr, 1, true, true);

		break;

	case 2:
		if (stageMgr->getEgo() == 529)
			_sidneyMgr->showScreen(2);
		else
			_sidneyMgr->queueMsg("02o7a2zqr1", nullptr, 1, true, true);

		break;

	case 3:
		_sidneyMgr->showScreen(3);
		break;

	case 4:
		_sidneyMgr->showScreen(4);
		break;

	case 5:
		_sidneyMgr->showScreen(5);
		break;

	case 6:
		if (stageMgr->getCurrentTime() == 6)
			_sidneyMgr->queueMsg("0264g2zpf1", nullptr, 2, true, true);
		else
			startAddData();

		break;

	case 7:
		if (stageMgr->getEgo() == 507) {
			g_engine->getApp()->getFlagMgr()->setFlagTrue(131);
			_sidneyMgr->queueMsg("02O1E2ZQR1", nullptr, 1, true, true);
		} else {
			_sidneyMgr->showScreen(7);
		}

		break;

	case 8:
		showFileList();
		break;

	case 9:
		Gk3Engine::getCaptionMgr()->removeAllCaptions();
		g_engine->getApp()->getLayerMgr()->popIfTopMode1(16);
		g_engine->getApp()->getGenerics()->setLocation(nullptr, "r25");
		g_engine->getApp()->getActionMgr()->playSheepFunction("r25_all", "ExitSidney", false, nullptr);
		break;

	case 10:
		_timer->stop();
		_statusMessage.setMessage("");
		_statusMessage.hide();
		startScanner();
		break;

	case 11:
		_timer->stop();
		_statusMessage.setFlash(false, 500);
		_statusMessage.setMessage("");
		_statusMessage.hide();
		addScannedItem();
		break;

	case 12:
		_timer->stop();
		_statusMessage.setMessage("");
		_statusMessage.hide();
		_sidneyMgr->popSidneyLock();
		break;

	default:
		break;
	}
}

void SidneyMainScreen::onLayerActivated(Layer *layer, Layer *other) {
	if (_scanning)
		processScanResult();
}

void SidneyMainScreen::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

SidneyMakeIDScreen::SidneyMakeIDScreen() : ParentControl(&kMakeIDScreenRect), GNotifyTarget(), _sidneyText(nullptr) {
	ClassInfo::registerObject("SidneyMakeIDScreen", this);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

	Common::String name = _sidneyMgr->getLocalizeFile();
	Common::String fileName = name + ".txt";

	_sidneyText = new ConfigFile(fileName.c_str(), name.c_str());

	if (!_sidneyText->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("SidneyMakeIDScreen::SidneyMakeIDScreen(): Unable to find/load/read Sidney text file '%s'.", name.c_str());

		return;
	}

	_sidneyText->setSection("MakeID Screen");

	GNotifyTarget *target = static_cast<GNotifyTarget *>(this);
	SidneyButtonSpec firstSpecs[3];
	SidneyButtonSpec source;

	source.center = false;
	source.text = _sidneyText->getString("Menu1Item1", "");
	source.commandId = 1;
	firstSpecs[0] = source;
	source.text = _sidneyText->getString("Menu1Item2", "");
	source.commandId = 2;
	firstSpecs[1] = source;
	source.text = _sidneyText->getString("Menu1Item3", "");
	source.commandId = 3;
	firstSpecs[2] = source;
	_menu1.init(firstSpecs, 3, target);

	SidneyButtonSpec secondSpecs[4];

	source.text = _sidneyText->getString("Menu2Item1", "");
	source.commandId = 4;
	secondSpecs[0] = source;
	source.text = _sidneyText->getString("Menu2Item2", "");
	source.commandId = 5;
	secondSpecs[1] = source;
	source.text = _sidneyText->getString("Menu2Item3", "");
	source.commandId = 6;
	secondSpecs[2] = source;
	source.text = _sidneyText->getString("Menu2Item4", "");
	source.commandId = 7;
	secondSpecs[3] = source;
	_menu2.init(secondSpecs, 4, target);

	SidneyButtonSpec thirdSpecs[2];

	source.text = _sidneyText->getString("Menu3Item1", "");
	source.commandId = 8;
	thirdSpecs[0] = source;
	source.text = _sidneyText->getString("Menu3Item2", "");
	source.commandId = 9;
	thirdSpecs[1] = source;
	_menu3.init(thirdSpecs, 2, target);

	SidneyButtonSpec fourthSpecs[4];

	source.text = _sidneyText->getString("Menu4Item1", "");
	source.commandId = 10;
	fourthSpecs[0] = source;
	source.text = _sidneyText->getString("Menu4Item2", "");
	source.commandId = 11;
	fourthSpecs[1] = source;
	source.text = _sidneyText->getString("Menu4Item3", "");
	source.commandId = 12;
	fourthSpecs[2] = source;
	source.text = _sidneyText->getString("Menu4Item4", "");
	source.commandId = 13;
	fourthSpecs[3] = source;
	_menu4.init(fourthSpecs, 4, target);

	SidneyButtonSpec fifthSpecs[2];

	source.text = _sidneyText->getString("Menu5Item1", "");
	source.commandId = 14;
	fifthSpecs[0] = source;
	source.text = _sidneyText->getString("Menu5Item2", "");
	source.commandId = 15;
	fifthSpecs[1] = source;
	_menu5.init(fifthSpecs, 2, target);

	_menuName1.setText(_sidneyText->getString("Menu1Name", "").c_str());
	_menuName1.setMenu(&_menu1);
	_menuName1.setVisible(true);
	_menuName2.setText(_sidneyText->getString("Menu2Name", "").c_str());
	_menuName2.setMenu(&_menu2);
	_menuName2.setVisible(true);
	_menuName3.setText(_sidneyText->getString("Menu3Name", "").c_str());
	_menuName3.setMenu(&_menu3);
	_menuName3.setVisible(true);
	_menuName4.setText(_sidneyText->getString("Menu4Name", "").c_str());
	_menuName4.setMenu(&_menu4);
	_menuName4.setVisible(true);
	_menuName5.setText(_sidneyText->getString("Menu5Name", "").c_str());
	_menuName5.setMenu(&_menu5);
	_menuName5.setVisible(true);

	SidneyMenuName *menuNames[5];

	menuNames[0] = &_menuName1;
	menuNames[1] = &_menuName2;
	menuNames[2] = &_menuName3;
	menuNames[3] = &_menuName4;
	menuNames[4] = &_menuName5;

	Common::String title = _sidneyText->getString("ScreenName", "");

	_sidneyMgr->setupScreenHeader(this, &_menuBar, &_titleText, title.c_str(), &_topAngle, &_topStrip, &_menuBarSprite, &_topMenuBarSprite, menuNames, 5, 6);
	_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
	_menu1.setMenuName(&_menuName1);
	_menu2.setMenuName(&_menuName2);
	_menu3.setMenuName(&_menuName3);
	_menu4.setMenuName(&_menuName4);
	_menu5.setMenuName(&_menuName5);
	addChildFirst(&_menu1, true);
	addChildFirst(&_menuName1, true);
	addChildFirst(&_menu2, true);
	addChildFirst(&_menuName2, true);
	addChildFirst(&_menu3, true);
	addChildFirst(&_menuName3, true);
	addChildFirst(&_menu4, true);
	addChildFirst(&_menuName4, true);
	addChildFirst(&_menu5, true);
	addChildFirst(&_menuName5, true);
	_idMaker.setParent(this);
	_idMaker.setup();
	_idMaker.setVisible(true);
	addChildLast(&_idMaker, true);

	Point backgroundPosition(0, 0);

	_background.setSprite(&backgroundPosition, g_engine->getSprite("s_bkgnd", 0, 0));
	_background.setVisible(true);
	addChildLast(&_background, true);

	Point origin = _sidneyMgr->getOrigin();

	moveTo(&origin);
}

SidneyMakeIDScreen::SidneyMakeIDScreen(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _idMaker(dynamicCtor), _menu1(dynamicCtor), _menuName1(dynamicCtor), _menu2(dynamicCtor), _menuName2(dynamicCtor), _menu3(dynamicCtor), _menuName3(dynamicCtor), _menu4(dynamicCtor), _menuName4(dynamicCtor), _menu5(dynamicCtor), _menuName5(dynamicCtor), _menuBar(dynamicCtor), _background(dynamicCtor), _titleText(dynamicCtor), _topAngle(dynamicCtor), _topStrip(dynamicCtor), _sidneyMgr(nullptr), _sidneyText(nullptr) {
	ClassInfo::registerObject("SidneyMakeIDScreen", this);
}

SidneyMakeIDScreen::~SidneyMakeIDScreen() {
	ClassInfo::unregisterObject("SidneyMakeIDScreen", this);
	delete _sidneyText;
	_topMenuBarSprite.release();
	_menuBarSprite.release();
}

ClassInfo *SidneyMakeIDScreen::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneyMakeIDScreen", 1, 4876, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyMakeIDScreen::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyMakeIDScreen::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyMakeIDScreen::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyMakeIDScreen", kInstanceKindHeap);
}

void SidneyMakeIDScreen::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyMakeIDScreen *SidneyMakeIDScreen::createInstance() {
	return new SidneyMakeIDScreen(0);
}

void SidneyMakeIDScreen::serializeFieldsCallback(SidneyMakeIDScreen *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyMakeIDScreen::serializeFields(Persist *persist, int version) {
	ClassInfo *ownerClass = ClassInfo::findByName("SidneyMakeIDScreen");
	ClassInfo *menuClass = ClassInfo::findByName("SidneyMenu");
	ClassInfo *menuNameClass = ClassInfo::findByName("SidneyMenuName");
	ClassInfo *spriteControlClass = ClassInfo::findByName("SpriteControl");

	persist->logMember(this, ownerClass, &_idMaker, ClassInfo::findByName("IDMaker"));
	persist->logMember(this, ownerClass, &_menu1, menuClass);
	persist->logMember(this, ownerClass, &_menuName1, menuNameClass);
	persist->logMember(this, ownerClass, &_menu2, menuClass);
	persist->logMember(this, ownerClass, &_menuName2, menuNameClass);
	persist->logMember(this, ownerClass, &_menu3, menuClass);
	persist->logMember(this, ownerClass, &_menuName3, menuNameClass);
	persist->logMember(this, ownerClass, &_menu4, menuClass);
	persist->logMember(this, ownerClass, &_menuName4, menuNameClass);
	persist->logMember(this, ownerClass, &_menu5, menuClass);
	persist->logMember(this, ownerClass, &_menuName5, menuNameClass);
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyMakeIDScreen");
	persist->logMember(this, ownerClass, &_background, spriteControlClass);
	persist->logMember(this, ownerClass, &_titleText, ClassInfo::findByName("TextControl"));
	persist->logMember(this, ownerClass, &_topAngle, spriteControlClass);
	persist->logMember(this, ownerClass, &_topStrip, spriteControlClass);
	_menuBarSprite.persist(persist, "mMenuBarSprite");
	_topMenuBarSprite.persist(persist, "mTopMenuBarSprite");
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));

	if (!persist->isSaving())
		_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
}

void SidneyMakeIDScreen::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

void SidneyMakeIDScreen::onNotifyTarget(int code) {
	if (code > 0) {
		if (code <= 15) {
			_idMaker.setJob(code);
		} else {
			switch (code) {
			case 16:
				_idMaker.printId();
				break;

			case 17:
				_idMaker.selectGabriel();
				break;

			case 18:
				_idMaker.selectGrace();
				break;

			default:
				break;
			}
		}
	}
}

SidneyEMailScreen::SidneyEMailScreen() : ParentControl(g_engine->getSidneyScreenRect()), GNotifyTarget(), _menuBar(), _background(), _titleText(), _topAngle(), _topStrip(), _form(), _timer(), _emailFiles(nullptr), _fileList(nullptr), _sidneyText(nullptr), _emailText(nullptr), _sidneyMgr(nullptr), _currentEMail(kFirstEMail) {
	ClassInfo::registerObject("SidneyEMailScreen", this);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	_sidneyText = _sidneyMgr->getSidneyText();
	_sidneyText->setSection("EMail Screen");

	Common::String title = _sidneyText->getString("ScreenName", "");

	_sidneyMgr->setupScreenHeader(this, &_menuBar, &_titleText, title.c_str(), &_topAngle, &_topStrip, &_menuBarSprite, &_topMenuBarSprite, nullptr, 0, 16);
	_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
	_form.setParent(this);
	_form.build();
	addChildFirst(&_form, true);

	Common::String basename = "eSidneyEMail";
	Common::String fileName = basename + ".txt";

	_emailText = new ConfigFile(fileName.c_str(), basename.c_str());

	if (_emailText->load(true)) {
		_emailText->setSection("EMail Files");
		_fileList = nullptr;
		_emailFiles = _sidneyMgr->getEMailFolder();
		_timer.setParent(this);

		Point origin(0, 0);

		_background.setSprite(&origin, g_engine->getSprite("s_bkgnd", 0, 0));
		_background.setVisible(true);
		addChildLast(&_background, true);
		moveTo(g_engine->getSidneyOrigin());
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Unable to find/load/read Sidney e-mail text file '%s'.", basename.c_str());
	}
}

SidneyEMailScreen::SidneyEMailScreen(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _menuBar(dynamicCtor), _background(dynamicCtor), _titleText(dynamicCtor), _topAngle(dynamicCtor), _topStrip(dynamicCtor), _form(dynamicCtor), _timer(dynamicCtor), _emailFiles(nullptr), _fileList(nullptr), _sidneyText(nullptr), _emailText(nullptr), _sidneyMgr(nullptr), _currentEMail(kFirstEMail) {
	ClassInfo::registerObject("SidneyEMailScreen", this);
}

SidneyEMailScreen::~SidneyEMailScreen() {
	ClassInfo::unregisterObject("SidneyEMailScreen", this);
	delete _fileList;
	delete _emailText;
	_topMenuBarSprite.release();
	_menuBarSprite.release();
}

ClassInfo *SidneyEMailScreen::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneyEMailScreen", 2, 3920, 500, reinterpret_cast<CreateInstanceFunction>(&SidneyEMailScreen::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneyEMailScreen::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneyEMailScreen::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneyEMailScreen", kInstanceKindHeap);
}

void SidneyEMailScreen::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneyEMailScreen *SidneyEMailScreen::createInstance() {
	return new SidneyEMailScreen(0);
}

void SidneyEMailScreen::serializeFieldsCallback(SidneyEMailScreen *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyEMailScreen::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyEMailScreen");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyEMailScreen");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "SidneyEMailScreen");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyEMailScreen");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneyEMailScreen");
	_menuBarSprite.persist(persist, "mMenuBarSprite");
	_topMenuBarSprite.persist(persist, "mTopMenuBarSprite");
	persist->comment("member: type=%s, owner type=%s", "EMailForm", "SidneyEMailScreen");
	persist->persistInstanceReference("mpEMailFiles", (void **)&_emailFiles, ClassInfo::findByName("SidneyFile"));
	persist->persistInstanceReference("mpFileList", (void **)&_fileList, ClassInfo::findByName("SidneyListBox"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mpEMailText", (void **)&_emailText, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	Persist::persistValue(persist, "mCurEMail", &_currentEMail);
	persist->comment("member: type=%s, owner type=%s", "Timer", "SidneyEMailScreen");

	if (!persist->isSaving())
		_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
}

SidneyEMailFile *SidneyEMailScreen::getEMailFile(int32 index) {
	if (index < 0 || index >= (int32)_emailFiles->getChildCount()) {
		warning("SidneyEMailScreen::getEMailFile(): e-mail index %d is outside the e-mail folder", index);
		return nullptr;
	}

	return static_cast<SidneyEMailFile *>(_emailFiles->getChild(index));
}

void SidneyEMailScreen::onScreenShown() {
	_sidneyText->setSection("EMail Screen");

	if (_form.isVisible())
		_form.hide();

	if (_fileList && _fileList->isVisible())
		_fileList->hide();

	showList();
}

bool SidneyEMailScreen::isEMailRead(int emailId) {
	SidneyEMailFile *file = getEMailFile(emailId - kFirstEMail);

	if (!file)
		return false;

	return file->isRead();
}

void SidneyEMailScreen::showList() {
	if (_fileList) {
		if (!_fileList->isVisible()) {
			_fileList->clear(kEMailListHeight);
			_fileList->addFileItems(_emailFiles, 0);
			_fileList->setVisible(true);
		}

		return;
	}

	Rect rect(0, 0, kEMailListWidth, kEMailListHeight);

	_fileList = new SidneyListBox(&rect);

	Common::String title = _sidneyText->getString("EMailList", "");

	_fileList->init(static_cast<GNotifyTarget *>(this), true, title.c_str(), 8, nullptr);

	int32 originX = g_engine->getSidneyOrigin()->x;
	Point position(originX + (SidneyMgr::kAreaWidth - kEMailListWidth) / 2, (SidneyMgr::kAreaHeight - kEMailListHeight) / 2 + originX + 15);

	_fileList->moveTo(&position);
	_fileList->setListBoxId(1000);
	_fileList->setFont("sid_text_14");
	_fileList->setBoldFont("sid_text_14_grn");
	_fileList->addFileItems(_emailFiles, 0);
	_fileList->setVisible(true);
	addChildFirst(_fileList, true);
}

void SidneyEMailScreen::showEMail(int emailId) {
	_currentEMail = emailId;

	SidneyEMailFile *current = getEMailFile(emailId - kFirstEMail);

	if (current)
		current->setRead(true);

	if (!_sidneyMgr->hasUnreadEMail())
		_sidneyMgr->hideNewEMailText();

	bool hasNext = false;

	if (_currentEMail + 1 < kFirstEMail + kEMailCount) {
		for (int32 index = _currentEMail - kFirstEMail + 1; index < kEMailCount && !hasNext; index++) {
			SidneyEMailFile *file = getEMailFile(index);

			if (file && file->isAvailable())
				hasNext = true;
		}
	}

	if (hasNext)
		_form.enableButton(0);
	else
		_form.disableButton(0);

	if (_currentEMail == kFirstEMail)
		_form.disableButton(1);
	else
		_form.enableButton(1);

	Common::String section = Common::String::format("EMail%d", _currentEMail - (kFirstEMail - 1));

	_emailText->setSection(section.c_str());
	_form.showEMail(_emailText);

	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (_currentEMail == 41) {
		flagMgr->setFlagTrue(146);
		g_engine->getApp()->getScoreMgr()->increaseScore(311);
	}

	if (_currentEMail == 42 && !flagMgr->isFlagSet(147)) {
		flagMgr->setFlagTrue(147);
		g_engine->getApp()->getScoreMgr()->increaseScore(364);
		_timer.setPeriod(3000);
		_timer.getNotify()->setTarget(getHandle());
		_timer.getNotify()->setCode(9);
		_timer.start();
	}

	if (!_form.isVisible())
		_form.setVisible(true);
}

void SidneyEMailScreen::onNotifyTarget(int code) {
	if (code >= 1000 && code < 1999) {
		ListItem *item = _fileList->getSelectedItem();

		if (!item || !item->getExtraData()) {
			warning("SidneyEMailScreen::onNotifyTarget(): no e-mail is selected");
			return;
		}

		SidneyListBoxData *data = static_cast<SidneyListBoxData *>(item->getExtraData());

		showEMail(data->getFile()->getFileType());
		_fileList->hide();
		return;
	}

	bool isGrace = g_engine->getApp()->getStageMgr()->getEgo() == kEgoGrace;

	switch (code) {
	case 1:
		showList();
		break;
	case 2:
		for (int32 email = _currentEMail + 1; email < kFirstEMail + kEMailCount; email++) {
			SidneyEMailFile *file = getEMailFile(email - kFirstEMail);

			if (file && file->isAvailable()) {
				_currentEMail = email;
				showEMail(email);
				break;
			}
		}

		break;
	case 3:
		for (int32 email = _currentEMail - 1; email >= kFirstEMail; email--) {
			SidneyEMailFile *file = getEMailFile(email - kFirstEMail);

			if (file && file->isAvailable()) {
				_currentEMail = email;
				showEMail(email);
				break;
			}
		}

		break;
	case 4:
		if (isGrace) {
			if (_currentEMail == 38)
				_sidneyMgr->queueMsg("02O1V0OPF1", nullptr, 1, true, true);
			else if (_currentEMail == 39)
				_sidneyMgr->queueMsg("02O240OPF1", nullptr, 1, true, true);
			else if (_currentEMail == 40)
				_sidneyMgr->queueMsg("02O570OPF1", nullptr, 1, true, true);
			else if (_currentEMail > 40 && _currentEMail <= 42)
				_sidneyMgr->queueMsg("02OXR0OPF1", nullptr, 1, true, true);
		} else {
			_sidneyMgr->queueMsg("02OXL2ZQR1", nullptr, 1, true, true);
		}

		break;
	case 5:
		if (isGrace)
			_sidneyMgr->queueMsg("02OXI2ZZ51", nullptr, 1, true, true);
		else
			_sidneyMgr->queueMsg("02OXI2ZQR1", nullptr, 1, true, true);

		break;
	case 6:
		if (isGrace)
			_sidneyMgr->queueMsg("02OXJ2ZZ51", nullptr, 1, true, true);
		else
			_sidneyMgr->queueMsg("02OXJ2ZQR1", nullptr, 1, true, true);

		break;
	case 7:
		_form.hide();
		showList();
		break;
	case 8:
		_sidneyMgr->goHome();
		break;
	case 9:
		_sidneyMgr->queueMsg("02dg4583L2", nullptr, 2, true, true);
		break;
	default:
		break;
	}
}

void SidneyEMailScreen::onLayerActivated(Layer *layer, Layer *other) {
}

void SidneyEMailScreen::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
