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
#include "gk3/graphics/font.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/search_window.h"
#include "gk3/sidney/sidney_content_window.h"
#include "gk3/sidney/sidney_mgr.h"
#include "gk3/sidney/sidney_search_edit_control.h"
#include "gk3/sidney/sidney_search_screen.h"

namespace Gk3 {

SidneySearchEditControl::SidneySearchEditControl() : _windowParent(nullptr), _screenParent(nullptr) {
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
	loadSearchTable();
}

SidneySearchEditControl::SidneySearchEditControl(int dynamicCtor) : SingleLineEditBox(dynamicCtor), GNotifyTarget(dynamicCtor), _appearance(dynamicCtor), _windowParent(nullptr), _screenParent(nullptr) {
}

SidneySearchEditControl::~SidneySearchEditControl() {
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

		sidneyMgr->showMessageBox(sidneyText->getString("NotFound", ""), 1, true, &position);
	} else {
		_windowParent->navigateTo(found->second);
	}
}

} // End of namespace Gk3
