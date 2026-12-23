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
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_make_id_screen.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

static const Rect kSidneyScreenRect(0, 0, SidneyMgr::kAreaWidth, SidneyMgr::kAreaHeight);

SidneyMakeIDScreen::SidneyMakeIDScreen() : ParentControl(&kSidneyScreenRect), GNotifyTarget(), _sidneyText(nullptr) {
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
}

SidneyMakeIDScreen::~SidneyMakeIDScreen() {
	delete _sidneyText;
	_topMenuBarSprite.release();
	_menuBarSprite.release();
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

} // End of namespace Gk3
