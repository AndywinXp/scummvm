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

#ifndef GK3_SIDNEY_SIDNEY_EMAIL_SCREEN_H
#define GK3_SIDNEY_SIDNEY_EMAIL_SCREEN_H

#include "gk3/base/g_notify_target.h"
#include "gk3/base/timer.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/email_form.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyEMailFile;
class SidneyFile;
class SidneyListBox;
class SidneyMgr;

class SidneyEMailScreen : public ParentControl, public GNotifyTarget {
public:
	SidneyEMailScreen();
	explicit SidneyEMailScreen(int dynamicCtor);
	~SidneyEMailScreen() override;

	void onLayerActivated(Layer *layer, Layer *other) override;
	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void onScreenShown();
	bool isEMailRead(int emailId);
	void showList();
	void showEMail(int emailId);

	ConfigFile *getSidneyText() const { return _sidneyText; }
	int getCurrentEMail() const { return _currentEMail; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyEMailScreen *object, Persist *persist, int version);
	static SidneyEMailScreen *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	SidneyEMailFile *getEMailFile(int32 index);

	SpriteControl _menuBar;
	SpriteControl _background;
	TextControl _titleText;
	SpriteControl _topAngle;
	SpriteControl _topStrip;
	GAutoSprite _menuBarSprite;
	GAutoSprite _topMenuBarSprite;
	EMailForm _form;
	Timer _timer;
	SidneyFile *_emailFiles;
	SidneyListBox *_fileList;
	ConfigFile *_sidneyText;
	ConfigFile *_emailText;
	SidneyMgr *_sidneyMgr;
	int _currentEMail;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_EMAIL_SCREEN_H
