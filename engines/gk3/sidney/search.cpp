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
#include "gk3/config/config.h"
#include "gk3/graphics/font.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/content.h"
#include "gk3/sidney/search_windows.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_mgr.h"

namespace Gk3 {

SidneySearchScreen::SidneySearchScreen() : ParentControl(g_engine->getSidneyScreenRect()), _sidneyMgr(nullptr), _sidneyText(nullptr) {
	ClassInfo::registerObject("SidneySearchScreen", this);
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

	if (g_engine->isNov1999Build())
		_historyMenuName.setText(_sidneyText->getString("HistoryMenuName", "").c_str());
	else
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
	ClassInfo::registerObject("SidneySearchScreen", this);
}

SidneySearchScreen::~SidneySearchScreen() {
	ClassInfo::unregisterObject("SidneySearchScreen", this);
	delete _sidneyText;
}

ClassInfo *SidneySearchScreen::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("SidneySearchScreen", 2, 3456, 500, reinterpret_cast<CreateInstanceFunction>(&SidneySearchScreen::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneySearchScreen::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneySearchScreen::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneySearchScreen", kInstanceKindHeap);
}

void SidneySearchScreen::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

SidneySearchEditControl::SidneySearchEditControl() : _windowParent(nullptr), _screenParent(nullptr) {
	ClassInfo::registerObject("SidneySearchEditControl", this);
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
	loadSearchTable();
}

SidneySearchEditControl::SidneySearchEditControl(int dynamicCtor) : SingleLineEditBox(dynamicCtor), GNotifyTarget(dynamicCtor), _appearance(dynamicCtor), _windowParent(nullptr), _screenParent(nullptr) {
	ClassInfo::registerObject("SidneySearchEditControl", this);
}

SidneySearchEditControl::~SidneySearchEditControl() {
	ClassInfo::unregisterObject("SidneySearchEditControl", this);
}

ClassInfo *SidneySearchEditControl::initClassInfo() {
	static const char *const parents[] = {"SingleLineEditBox", "GNotifyTarget"};

	return new ClassInfo("SidneySearchEditControl", 3, 204, 500, reinterpret_cast<CreateInstanceFunction>(&SidneySearchEditControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&SidneySearchEditControl::serializeFieldsCallback), nullptr, 2, parents);
}

void *SidneySearchEditControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SidneySearchEditControl", kInstanceKindHeap);
}

void SidneySearchEditControl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SidneySearchEditControl *SidneySearchEditControl::createInstance() {
	return new SidneySearchEditControl(0);
}

void SidneySearchEditControl::serializeFieldsCallback(SidneySearchEditControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneySearchEditControl::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneySearchEditControl");
	persist->persistInstanceReference("mpWindowParent", (void **)&_windowParent, ClassInfo::findByName("SearchWindow"));
	persist->persistInstanceReference("mpScreenParent", (void **)&_screenParent, ClassInfo::findByName("SidneySearchScreen"));

	if (!persist->isSaving())
		loadSearchTable();
}

void SidneySearchEditControl::loadSearchTable() {
	Common::String name("sidsearch");
	Common::String fileName = name + ".txt";
	ConfigFile sections(fileName.c_str(), name.c_str());

	if (!sections.load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read Sidney text file '%s'.", name.c_str());

		return;
	}

	Common::Array<Common::String> sectionNames;

	sections.getSectionNames(&sectionNames);

	if (sectionNames.empty() && Gk3Engine::isDeveloperMode())
		warning("Error reading SidSearch.txt.");

	for (uint32 i = 0; i < sectionNames.size(); i++) {
		if (sectionNames[i].empty())
			continue;

		sections.setSection(sectionNames[i].c_str());

		Common::String text = sections.getString("text", "");
		char buffer[1000];

		if (text.size() >= sizeof(buffer))
			warning("SidneySearchEditControl::loadSearchTable(): the keywords of '%s' are longer than %u characters", sectionNames[i].c_str(), (uint)(sizeof(buffer) - 1));

		Common::strlcpy(buffer, text.c_str(), sizeof(buffer));

		char *token = g_engine->splitTokens(buffer, ",");

		if (!token) {
			if (Gk3Engine::isDeveloperMode())
				warning("SidSearch.txt missing text=.");

			break;
		}

		do {
			_searchTable[Common::String(token)] = sectionNames[i];
			token = g_engine->splitTokens(nullptr, ",");
		} while (token);
	}
}

void SidneySearchEditControl::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

void SidneySearchEditControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	_appearance.draw(surface, clip);
	SingleLineEditBox::draw(surface, clip);
}

void SidneySearchEditControl::onNotifyTarget(int code) {
	if (code == 1) {
		onReturnKey();
	} else if (code == 2) {
		clear();

		if (!_windowParent) {
			warning("SidneySearchEditControl::onNotifyTarget(): the search window is not set");
			return;
		}

		_windowParent->getContentWindow()->clear();
	}
}

void SidneySearchEditControl::moveByFontSlack(int32 deltaY) {
	int32 height = _rect.bottom - _rect.top;
	int32 fontHeight = _font->getLineHeight() + _font->getLineExtra();

	if (height > fontHeight)
		moveBy((height - fontHeight) >> 1, deltaY);
}

void SidneySearchEditControl::setParents(SidneySearchScreen *screen, SearchWindow *window) {
	_windowParent = window;
	_screenParent = screen;
}

void SidneySearchEditControl::onReturnKey() {
	if (!_screenParent || !_windowParent) {
		warning("SidneySearchEditControl::onReturnKey(): the parents are not set");
		return;
	}

	SidneyMgr *sidneyMgr = _screenParent->getSidneyMgr();

	if (sidneyMgr->getMessageBox()->isVisible()) {
		sidneyMgr->getMessageBox()->hide();
		return;
	}

	Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator found = _searchTable.find(_text);

	if (found == _searchTable.end()) {
		ConfigFile *sidneyText = sidneyMgr->getSidneyText();

		sidneyText->setSection("Search Screen");

		Point position(-1, -1);

		if (g_engine->isChineseBuild())
			sidneyMgr->showMessageBox("Subject not found.", 1, true, &position);
		else
			sidneyMgr->showMessageBox(sidneyText->getString("NotFound", ""), 1, true, &position);
	} else {
		_windowParent->navigateTo(found->second);
	}
}

} // End of namespace Gk3
