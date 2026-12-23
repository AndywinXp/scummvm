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

#ifndef GK3_SIDNEY_SIDNEY_MAKE_ID_SCREEN_H
#define GK3_SIDNEY_SIDNEY_MAKE_ID_SCREEN_H

#include "gk3/base/g_notify_target.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/id_maker.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyMgr;

class SidneyMakeIDScreen : public ParentControl, public GNotifyTarget {
public:
	SidneyMakeIDScreen();
	explicit SidneyMakeIDScreen(int dynamicCtor);
	~SidneyMakeIDScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	ConfigFile *getSidneyText() const { return _sidneyText; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMakeIDScreen *object, Persist *persist, int version);
	static SidneyMakeIDScreen *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	IDMaker _idMaker;
	SidneyMenu _menu1;
	SidneyMenuName _menuName1;
	SidneyMenu _menu2;
	SidneyMenuName _menuName2;
	SidneyMenu _menu3;
	SidneyMenuName _menuName3;
	SidneyMenu _menu4;
	SidneyMenuName _menuName4;
	SidneyMenu _menu5;
	SidneyMenuName _menuName5;
	SpriteControl _menuBar;
	SpriteControl _background;
	TextControl _titleText;
	SpriteControl _topAngle;
	SpriteControl _topStrip;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_MAKE_ID_SCREEN_H
