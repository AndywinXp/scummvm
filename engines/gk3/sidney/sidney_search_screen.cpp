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

#include "common/array.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_button_spec.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_search_screen.h"

namespace Gk3 {

SidneySearchScreen::SidneySearchScreen() : ParentControl(g_engine->getSidneyScreenRect()), _sidneyMgr(nullptr), _sidneyText(nullptr) {
	_sidneyMgr = static_cast<SidneyMgr *>(*g_engine->getApp()->getLayerMgr()->getLayerSlot(16, true));

	Common::String basename = _sidneyMgr->getLocalizeFile();
	Common::String fileName = basename + ".txt";

	_sidneyText = new ConfigFile(fileName.c_str(), basename.c_str());

	if (!_sidneyText->load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Sidney text file '%s'.", basename.c_str());

		return;
	}

	_sidneyText->setSection("Search Screen");

	for (int32 i = 0; i < kHistoryItemCount; i++)
		_historyMenuItems[i] = "InvalidMenuItem";

	_historyMenuName.setText("History");
	_historyMenuName.setMenu(&_historyMenu);
	_historyMenuName.setVisible(true);

	Control *menuNames[1];

	menuNames[0] = &_historyMenuName;

	Common::String title = _sidneyText->getString("ScreenName", "");

	_sidneyMgr->setupScreenHeader(this, &_stretchControl, &_titleText, title.c_str(), &_topAngleControl, &_topStripControl, &_menuBarSprite, &_topMenuBarSprite, menuNames, 1, 400);
	_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
	_historyMenu.setMenuName(&_historyMenuName);
	addChildFirst(&_historyMenu, true);
	addChildFirst(&_historyMenuName, true);
	_searchWindow.setParent(this);
	_searchWindow.init();
	_searchWindow.setVisible(true);
	addChildLast(&_searchWindow, true);

	Point origin(0, 0);

	_background.setSprite(&origin, g_engine->getSprite("s_bkgnd", 0, 0));
	_background.setVisible(true);
	addChildLast(&_background, false);
	moveTo(g_engine->getSidneyOrigin());
}

SidneySearchScreen::SidneySearchScreen(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _searchWindow(dynamicCtor), _stretchControl(dynamicCtor), _background(dynamicCtor), _titleText(dynamicCtor), _topAngleControl(dynamicCtor), _topStripControl(dynamicCtor), _sidneyMgr(nullptr), _sidneyText(nullptr), _historyMenu(dynamicCtor), _historyMenuName(dynamicCtor) {
}

SidneySearchScreen::~SidneySearchScreen() {
	delete _sidneyText;
}

SidneySearchScreen *SidneySearchScreen::createInstance() {
	return new SidneySearchScreen(0);
}

void SidneySearchScreen::serializeFieldsCallback(SidneySearchScreen *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneySearchScreen::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "SearchWindow", "SidneySearchScreen");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneySearchScreen");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneySearchScreen");
	persist->comment("member: type=%s, owner type=%s", "TextControl", "SidneySearchScreen");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneySearchScreen");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "SidneySearchScreen");
	_menuBarSprite.persist(persist, "mMenuBarSprite");
	_topMenuBarSprite.persist(persist, "mTopMenuBarSprite");
	Persist::persistString(persist, "mMsg", &_msg);
	persist->persistInstanceReference("mSidneyMgr", (void **)&_sidneyMgr, ClassInfo::findByName("SidneyMgr"));
	persist->persistInstanceReference("mpSidneyText", (void **)&_sidneyText, ClassInfo::findByName("ConfigFile"));
	persist->comment("member: type=%s, owner type=%s", "SidneyMenu", "SidneySearchScreen");
	persist->comment("member: type=%s, owner type=%s", "SidneyMenuName", "SidneySearchScreen");
	persist->persistStringRange("mHistoryMenuItems", _historyMenuItems, _historyMenuItems + kHistoryItemCount, 1);

	if (!persist->isSaving())
		_sidneyMgr->buildHeaderSprites(&_titleText, &_menuBarSprite, &_topMenuBarSprite);
}

void SidneySearchScreen::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
}

void SidneySearchScreen::onNotifyTarget(int code) {
}

void SidneySearchScreen::updateHistoryMenu() {
	Common::Array<Common::String> history = _searchWindow.getHistory();
	SidneyButtonSpec specs[kHistoryItemCount];
	Point menuPosition(_historyMenu.getRect().left, _historyMenu.getRect().top);
	int32 count = (int32)history.size();

	if (count > kHistoryItemCount) {
		warning("SidneySearchScreen::updateHistoryMenu(): %d history entries, only %d fit in the menu", count, (int)kHistoryItemCount);
		count = kHistoryItemCount;
	}

	_historyMenu.clearButtons();

	for (int32 i = 0; i < count; i++) {
		SidneyButtonSpec spec;

		_historyMenuItems[i] = Common::String::format("%d", (int)history.size() - i);
		_historyMenuItems[i] += ". ";
		_historyMenuItems[i] += history[i];
		spec.origin = Point(0, 0);
		spec.center = false;
		spec.text = _historyMenuItems[i];
		spec.commandId = i + 10;
		specs[i] = spec;
	}

	_historyMenu.init(specs, count, static_cast<GNotifyTarget *>(&_searchWindow));
	_historyMenu.moveTo(&menuPosition);
}

void SidneySearchScreen::loadSubject(const Common::String &subject) {
	_searchWindow.navigateTo(subject);
}

} // End of namespace Gk3
