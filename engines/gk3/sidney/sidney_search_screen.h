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

#ifndef GK3_SIDNEY_SIDNEY_SEARCH_SCREEN_H
#define GK3_SIDNEY_SIDNEY_SEARCH_SCREEN_H

#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/search_window.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyMgr;

class SidneySearchScreen : public ParentControl, public GNotifyTarget {
public:
	static const int32 kHistoryItemCount = 10;

	SidneySearchScreen();
	explicit SidneySearchScreen(int dynamicCtor);
	~SidneySearchScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void updateHistoryMenu();
	void loadSubject(const Common::String &subject);

	ConfigFile *getSidneyText() const { return _sidneyText; }
	SidneyMgr *getSidneyMgr() const { return _sidneyMgr; }
	SearchWindow *getSearchWindow() { return &_searchWindow; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneySearchScreen *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneySearchScreen *createInstance();
	static ClassInfo *initClassInfo();

private:
	SearchWindow _searchWindow;
	SpriteControl _stretchControl;
	SpriteControl _background;
	TextControl _titleText;
	SpriteControl _topAngleControl;
	SpriteControl _topStripControl;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	Common::String _msg;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	SidneyMenu _historyMenu;
	SidneyMenuName _historyMenuName;
	Common::String _historyMenuItems[kHistoryItemCount];
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_SEARCH_SCREEN_H
