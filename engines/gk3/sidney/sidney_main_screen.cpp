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
#include "gk3/base/timer.h"
#include "gk3/config/config_file.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/button_spec.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/list_item.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_list_box_data.h"
#include "gk3/sidney/sidney_main_screen.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const Rect kSidneyScreenRect(0, 0, SidneyMgr::kAreaWidth, SidneyMgr::kAreaHeight);

SidneyMainScreen::SidneyMainScreen() : ParentControl(&kSidneyScreenRect), GNotifyTarget(), _fileList(nullptr), _timer(nullptr), _scanning(false) {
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
}

SidneyMainScreen::~SidneyMainScreen() {
	delete _timer;
	delete _fileList;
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

} // End of namespace Gk3
