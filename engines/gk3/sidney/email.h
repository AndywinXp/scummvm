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

#ifndef GK3_SIDNEY_EMAIL_H
#define GK3_SIDNEY_EMAIL_H

#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/sidney_file.h"
#include "gk3/sidney/widgets.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Control;
class Persist;
class SidneyEMailScreen;
class SidneyFile;
class SidneyListBox;
class SidneyMgr;

class EMailButtons : public ParentControl {
public:
	EMailButtons();
	explicit EMailButtons(int dynamicCtor);
	~EMailButtons() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void build();
	void setButtonActive(int index, bool active);
	void setSidneyText(ConfigFile *sidneyText);
	void setNotifyee(SidneyEMailScreen *screen);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(EMailButtons *object, Persist *persist, int version);
	static EMailButtons *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SidneyButton _nextButton;
	SidneyButton _previousButton;
	SidneyButton _replyButton;
	SidneyButton _composeButton;
	SidneyButton _printButton;
	SidneyButton _exitButton;
	SidneyEMailScreen *_notifyee;
	ConfigFile *_sidneyFile;
	AppearanceUtil _appearance;
};

class EMailInfo : public ParentControl {
public:
	EMailInfo();
	explicit EMailInfo(int dynamicCtor);
	~EMailInfo() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void build();
	void showEMail(ConfigFile *emailText);
	void setSidneyText(ConfigFile *sidneyText);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(EMailInfo *object, Persist *persist, int version);
	static EMailInfo *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SpriteControl _logoControl;
	TextControl _fromLabel;
	TextControl _toLabel;
	TextControl _ccLabel;
	TextControl _subjectLabel;
	SidneyTextControl _fromText;
	SidneyTextControl _toText;
	SidneyTextControl _ccText;
	SidneyTextControl _subjectText;
	SidneyTextControl _dateText;
	ConfigFile *_sidneyFile;
	AppearanceUtil _appearance;
};

class EMailText : public SidneyListBox {
public:
	explicit EMailText(const Rect *rect);
	explicit EMailText(int dynamicCtor);
	~EMailText() override;

	void showCustomControl(Control *control);
	void showBody(ConfigFile *emailText);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(EMailText *object, Persist *persist, int version);
	static EMailText *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class EMailForm : public ParentControl {
public:
	EMailForm();
	explicit EMailForm(int dynamicCtor);
	~EMailForm() override;

	void draw(int surface, const RectList *clip) override;

	void build();
	void showEMail(ConfigFile *emailText);
	void enableButton(int index);
	void disableButton(int index);
	void setParent(SidneyEMailScreen *screen);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(EMailForm *object, Persist *persist, int version);
	static EMailForm *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	EMailInfo _info;
	EMailText *_emailText;
	EMailButtons _buttons;
	SidneyEMailScreen *_parent;
	ConfigFile *_sidneyFile;
};

class SidneyEMailFile : public SidneyFile {
public:
	explicit SidneyEMailFile(int type);
	explicit SidneyEMailFile(void *dynamicCtor);
	~SidneyEMailFile() override;

	bool isRead() const { return _read; }
	void setRead(bool read) { _read = read; }
	bool isAvailable() const { return _available; }
	void setAvailable(bool available) { _available = available; }

	static void serializeFieldsCallback(SidneyEMailFile *object, Persist *persist, int version);
	static SidneyEMailFile *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool _read;
	bool _available;
};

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
	static void operator delete(void *block);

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

#endif // GK3_SIDNEY_EMAIL_H
