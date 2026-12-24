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
#include "gk3/config/config.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/id_maker.h"
#include "gk3/sidney/screens.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

static const char *const kJobSpriteSuffixes[15] = {
	"doc", "coroner", "blood", "nytimes", "freelance", "emonthly", "sportsi", "elec", "plumb", "ency", "shoes", "auto", "diaper", "nopd", "security"
};

static const char *const kJobTextKeys[16] = {
	"security", "Menu1Item1", "Menu1Item2", "Menu1Item3", "Menu2Item1", "Menu2Item2", "Menu2Item3", "Menu2Item4", "Menu3Item1", "Menu3Item2", "Menu4Item1", "Menu4Item2", "Menu4Item3", "Menu4Item4", "Menu5Item1", "Menu5Item2"
};

IDMaker::IDMaker() : ParentControl(), _name(1), _parent(nullptr), _sidneyFile(nullptr), _sidneyMgr(nullptr), _curJob(0) {
	ClassInfo::registerObject("IDMaker", this);
	addChildFirst(&_jobText, true);
	addChildFirst(&_backgroundPanel, true);
	addChildFirst(&_selectText, true);
	addChildFirst(&_leftPanel, true);
	addChildFirst(&_rightPanel, true);
	addChildFirst(&_portraitSprite, true);
	addChildFirst(&_bracketSprite, true);
	addChildFirst(&_printButton, true);
	addChildFirst(&_gabrielButton, true);
	addChildFirst(&_graceButton, true);
}

IDMaker::IDMaker(int dynamicCtor) : ParentControl(dynamicCtor), _name(0), _jobText(dynamicCtor), _selectText(dynamicCtor), _backgroundPanel(dynamicCtor), _leftPanel(dynamicCtor), _rightPanel(dynamicCtor), _printButton(dynamicCtor), _gabrielButton(dynamicCtor), _graceButton(dynamicCtor), _portraitSprite(dynamicCtor), _bracketSprite(dynamicCtor), _parent(nullptr), _sidneyFile(nullptr), _sidneyMgr(nullptr), _curJob(0) {
	ClassInfo::registerObject("IDMaker", this);
}

IDMaker::~IDMaker() {
	ClassInfo::unregisterObject("IDMaker", this);
}

ClassInfo *IDMaker::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("IDMaker", 2, 1476, 500, reinterpret_cast<CreateInstanceFunction>(&IDMaker::createInstance), reinterpret_cast<PersistCallbackFunction>(&IDMaker::serializeFieldsCallback), nullptr, 1, parents);
}

void *IDMaker::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "IDMaker", kInstanceKindHeap);
}

void IDMaker::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

IDMaker *IDMaker::createInstance() {
	return new IDMaker(0);
}

void IDMaker::serializeFieldsCallback(IDMaker *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void IDMaker::serializeFields(Persist *persist, int version) {
	if (!g_engine->isChineseBuild())
		Persist::persistValue(persist, "mName", &_name);

	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "IDMaker");
	persist->comment("member: type=%s, owner type=%s", "SidneyTextControl", "IDMaker");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "IDMaker");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "IDMaker");
	persist->comment("member: type=%s, owner type=%s", "SidneyControl", "IDMaker");
	persist->comment("member: type=%s, owner type=%s", "SidneyButton", "IDMaker");
	persist->comment("member: type=%s, owner type=%s", "Button", "IDMaker");
	persist->logMember(this, ClassInfo::findByName("IDMaker"), &_graceButton, ClassInfo::findByName("Button"));
	persist->logMember(this, ClassInfo::findByName("IDMaker"), &_portraitSprite, ClassInfo::findByName("SpriteControl"));
	persist->logMember(this, ClassInfo::findByName("IDMaker"), &_bracketSprite, ClassInfo::findByName("SpriteControl"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("SidneyMakeIDScreen"));
	persist->persistInstanceReference("mpSidneyFile", (void **)&_sidneyFile, ClassInfo::findByName("ConfigFile"));
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	Persist::persistValue(persist, "mCurJob", &_curJob);
}

void IDMaker::setup() {
	Rect idRect(0, 0, 426, 300);

	setRect(&idRect);
	_sidneyFile = _parent->getSidneyText();

	Point position(142, 54);

	_portraitSprite.moveTo(&position);
	_portraitSprite.setVisible(true);
	position = Point(96, 128);
	_bracketSprite.setSprite(&position, g_engine->getSprite("s_id_bracket", 0, 0));
	_bracketSprite.setVisible(true);

	Rect jobRect(0, 0, 426, 18);

	_jobText.setRect(&jobRect);
	_jobText.setFontByName("sid_text_14");
	_jobText.setBorderWidth(8);
	_jobText.setCentering(1, 0, 1, 2);
	_jobText.setRightJustify(true);
	setJob(1);
	_jobText.setVisible(true);

	Rect backgroundRect(0, 17, 426, 282);

	_backgroundPanel.setRect(&backgroundRect);
	_backgroundPanel.setVisible(true);

	Rect selectRect(0, 0, 76, 18);

	_selectText.setRect(&selectRect);
	_selectText.setFontByName("sid_text_14");
	_selectText.setBorderWidth(8);
	_selectText.setCentering(1, 1, 1, 2);
	_selectText.setText(_sidneyFile->getString("Select", "").c_str());
	position = Point(22, 29);
	_selectText.moveTo(&position);
	_selectText.setVisible(true);

	Rect leftRect(0, 0, 76, 175);

	_leftPanel.setRect(&leftRect);
	position = Point(22, 46);
	_leftPanel.moveTo(&position);
	_leftPanel.setVisible(true);

	Rect rightRect(0, 0, 259, 168);

	_rightPanel.setRect(&rightRect);
	position = Point(140, 52);
	_rightPanel.moveTo(&position);
	_rightPanel.setVisible(true);

	SidneyButtonSpec spec;

	spec.origin = Point(263, 246);
	spec.text = _sidneyFile->getString("Print", "");
	spec.commandId = 16;
	_printButton.init(&spec, static_cast<GNotifyTarget *>(_parent));

	ButtonSpec gabrielSpec(26, 52, "gab_mugshot", "gab_mugshot", "gab_mugshot", "gab_mugshot", nullptr, nullptr, 0, true, true, 17);
	ButtonSpec graceSpec(26, 137, "gra_mugshot", "gra_mugshot", "gra_mugshot", "gra_mugshot", nullptr, nullptr, 0, true, true, 18);

	_gabrielButton.initFromSpecNames(&gabrielSpec, static_cast<GNotifyTarget *>(_parent));
	_graceButton.initFromSpecNames(&graceSpec, static_cast<GNotifyTarget *>(_parent));
	position = Point((SidneyMgr::kAreaWidth - 426) / 2, (SidneyMgr::kAreaHeight - 300) / 2 + 15);
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));
	moveTo(&position);
}

void IDMaker::setJob(int job) {
	_curJob = job;

	Common::String menuName;
	Common::String separator = " ; ";
	Common::String jobName = _sidneyFile->getString(kJobTextKeys[job], "");

	if (job >= 4) {
		if (job >= 8) {
			if (job >= 10) {
				if (job >= 14)
					menuName = _sidneyFile->getString("Menu5Name", "");
				else
					menuName = _sidneyFile->getString("Menu4Name", "");
			} else {
				menuName = _sidneyFile->getString("Menu3Name", "");
			}
		} else {
			menuName = _sidneyFile->getString("Menu2Name", "");
		}
	} else {
		menuName = _sidneyFile->getString("Menu1Name", "");
	}

	Common::String caption = menuName + separator + jobName;

	_jobText.setText(caption.c_str());
	_jobText.invalidate();

	Common::String spriteName = (_name == 1) ? "gab_" : "gra_";

	spriteName += kJobSpriteSuffixes[job - 1];

	int sprite = g_engine->getSprite(spriteName.c_str(), 0, 0);
	Point position(_portraitSprite.getRect().left, _portraitSprite.getRect().top);

	_portraitSprite.setSprite(&position, sprite);
}

void IDMaker::selectGabriel() {
	int job = _curJob;

	_name = 1;
	setJob(job);
}

void IDMaker::selectGrace() {
	int job = _curJob;

	_name = 2;
	setJob(job);
}

void IDMaker::printId() {
	App *app = g_engine->getApp();
	StageMgr *stageMgr = app->getStageMgr();
	int ego = stageMgr->getEgo();

	if (ego == 529) {
		_sidneyMgr->queueMsg("02O8G5FZ51", nullptr, 1, true, true);
		return;
	}

	if (_name == 2 && ego == 507) {
		_sidneyMgr->queueMsg("02O8G5F961", nullptr, 1, true, true);
		return;
	}

	if (stageMgr->getCurrentTime() != 9) {
		_sidneyMgr->queueMsg("02o8g5fvu1", nullptr, 1, true, true);
		return;
	}

	const char *itemName;
	const char *messageId;

	switch (_curJob) {
	case 3:
		itemName = "FAKE_ID_BLOODBANK";
		messageId = "02O8G5Fq21";
		break;
	case 4:
		itemName = "FAKE_ID_NYT_REP";
		messageId = "02O8G5F772";
		break;
	case 5:
		itemName = "FAKE_ID_REPORTER";
		messageId = "02O8G5F772";
		break;
	case 6:
	case 7:
		_sidneyMgr->queueMsg("02o8g5fnv1", nullptr, 1, true, true);
		return;
	case 12:
		itemName = "FAKE_ID_CAR";
		messageId = "02O8G5Fq21";
		break;
	case 13:
		itemName = "FAKE_ID_DIAPERS";
		messageId = "02O8G5Fq21";
		break;
	default:
		_sidneyMgr->queueMsg("02o8g5f1k1", nullptr, 1, true, true);
		return;
	}

	int hasItem = 0;

	app->getGenerics()->doesEgoHaveInvItem(&hasItem, itemName);

	if (hasItem) {
		_sidneyMgr->queueMsg("0xf724xbl1", nullptr, 1, true, true);
		return;
	}

	g_engine->getSoundMgr()->playSound2D(1, "SidPrintID", 100.0f, false, 10, nullptr);
	_sidneyMgr->queueMsg(messageId, nullptr, 1, true, true);
	g_engine->getApp()->getGenerics()->egoTakeInvItem(itemName);
	g_engine->getApp()->getScoreMgr()->increaseScore(196);
}

void IDMaker::setParent(SidneyMakeIDScreen *parent) {
	_parent = parent;
}

void IDMaker::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

} // End of namespace Gk3
