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
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/list_item.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_email_file.h"
#include "gk3/sidney/sidney_email_screen.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/sidney_list_box.h"
#include "gk3/sidney/sidney_list_box_data.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

static const int kFirstEMail = 38;
static const int kEMailCount = 6;
static const int kEMailListWidth = 250;
static const int kEMailListHeight = 150;
static const int kEgoGrace = 529;

SidneyEMailScreen::SidneyEMailScreen() : ParentControl(g_engine->getSidneyScreenRect()), GNotifyTarget(), _menuBar(), _background(), _titleText(), _topAngle(), _topStrip(), _form(), _timer(), _emailFiles(nullptr), _fileList(nullptr), _sidneyText(nullptr), _emailText(nullptr), _sidneyMgr(nullptr), _currentEMail(kFirstEMail) {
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
}

SidneyEMailScreen::~SidneyEMailScreen() {
	delete _fileList;
	delete _emailText;
	_topMenuBarSprite.release();
	_menuBarSprite.release();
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
