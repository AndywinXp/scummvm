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

#ifndef GK3_SIDNEY_SIDNEY_TRANSLATE_SCREEN_H
#define GK3_SIDNEY_SIDNEY_TRANSLATE_SCREEN_H

#include "gk3/base/g_notify_target.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/arcadia_input_box.h"
#include "gk3/sidney/arcadia_yes_no_box.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_menu_name.h"
#include "gk3/sidney/translate_window.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyFile;
class SidneyListBox;
class SidneyMgr;

class SidneyTranslateScreen : public ParentControl, public GNotifyTarget {
public:
	SidneyTranslateScreen();
	explicit SidneyTranslateScreen(int dynamicCtor);
	~SidneyTranslateScreen() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void onScreenShown();
	bool translateFile(SidneyFile *file);
	void showFileList();
	void showTranslatePrompt();
	void onInputEntered(const char *input);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyTranslateScreen *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static SidneyTranslateScreen *createInstance();
	static ClassInfo *initClassInfo();

private:
	TranslateWindow _translateWindow;
	ArcadiaYesNoBox _yesNoBox;
	ArcadiaInputBox _inputBox;
	SidneyMenu _menu1;
	SidneyMenuName _menuName1;
	SpriteControl _menuBarControl;
	SpriteControl _backgroundControl;
	TextControl _screenNameText;
	SpriteControl _topAngleControl;
	SpriteControl _topStripControl;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	int _curFileType;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	SidneyListBox *_fileList;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_TRANSLATE_SCREEN_H
