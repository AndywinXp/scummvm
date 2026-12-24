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

#ifndef GK3_SIDNEY_WIDGETS_H
#define GK3_SIDNEY_WIDGETS_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/list_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/plates.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/sidney/sidney_buttons.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class GNotifyTarget;
class MouseTrap;
class Persist;
class SidneyFile;
class SidneyMenuName;
class SidneyMgr;

class SidneyControl : public Control {
public:
	SidneyControl();
	explicit SidneyControl(int dynamicCtor);
	~SidneyControl() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyControl *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyControl *createInstance();
	static ClassInfo *initClassInfo();

private:
	AppearanceUtil _appearance;
};

class SidneyListBoxData : public ListItemData {
public:
	SidneyListBoxData();
	explicit SidneyListBoxData(int dynamicCtor);
	~SidneyListBoxData();

	SidneyFile *getFile() const { return _file; }
	void setFile(SidneyFile *file) { _file = file; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyListBoxData *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyListBoxData *createInstance();
	static ClassInfo *initClassInfo();

private:
	SidneyFile *_file;
};

class SidneyListBox : public ListBox {
public:
	explicit SidneyListBox(const Rect *rect);
	explicit SidneyListBox(int dynamicCtor);
	~SidneyListBox() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void setVisible(bool visible) override;
	void hide() override;

	void init(GNotifyTarget *target, bool hasTitleBar, const char *title, int titleNotifyId, ParentControl *owner);
	void addFileItems(SidneyFile *folder, int depth);
	void addCloseButton(int commandId);

	void setListBoxId(int32 id) { _listBoxId = id; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyListBox *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static SidneyListBox *createInstance();
	static ClassInfo *initClassInfo();

private:
	bool _canClose;
	SidneyButton _closeButton;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyText;
	StdDeque<SidneyListBoxData *> _sidneyFileData;
	MouseTrap *_trap;
	ParentControl *_owner;
	AppearanceUtil _appearance;
};

class SidneyMenu : public ParentControl {
public:
	enum {
		kSpacerCount = 20
	};

	SidneyMenu();
	explicit SidneyMenu(int dynamicCtor);
	~SidneyMenu() override;

	int onLeftUp(const Point *point) override;
	int onMouseMove(const Point *point) override;

	void init(const SidneyButtonSpec *specs, int count, GNotifyTarget *target);
	void addButton(const SidneyButtonSpec *spec);
	void clearButtons();
	bool hasCommandId(int commandId);
	int createButtons();
	void layoutItems();
	void setMenuName(SidneyMenuName *menuName);
	void enableButton(int index);
	void disableButton(int index);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMenu *object, Persist *persist, int version);
	static SidneyMenu *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	static void tileSprite(GAutoSprite *destination, int sprite, int32 width);

	StdDeque<SidneyButton *> _buttons;
	StdDeque<SidneyButtonSpec> _buttonSpecs;
	int32 _totalNumButtons;
	int32 _numButtons;
	int32 _menuWidth;
	int32 _buttonHeight;
	GNotifyTarget *_target;
	int _smallSpacer;
	int _largeSpacer;
	StdDeque<SpriteControl *> _spacers;
	GAutoSprite _spacerSprites[kSpacerCount];
	SidneyMenuName *_menuName;
};

class SidneyMenuName : public SpriteControl {
public:
	SidneyMenuName();
	SidneyMenuName(const Rect *rect, int mode);
	explicit SidneyMenuName(int dynamicCtor);
	~SidneyMenuName() override;

	int onMouseMove(const Point *point) override;

	void setText(const char *text);
	void showDisabled();
	void showEnabled();
	void setMenu(SidneyMenu *menu);
	void createSprites();
	void renderSprites();

	int getMode() const { return _mode; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMenuName *object, Persist *persist, int version);
	static SidneyMenuName *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int _mode;
	SidneyMenu *_menu;
	Common::String _text;
	GAutoSprite _enabledSprite;
	GAutoSprite _disabledSprite;
};

class SidneyMessageBox : public ParentControl, public GNotifyTarget {
public:
	SidneyMessageBox();
	explicit SidneyMessageBox(int dynamicCtor);
	~SidneyMessageBox() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;
	void setVisible(bool visible) override;
	void hide() override;

	void setMargins(int32 hMargin, int32 vMargin);
	void setOwner(ParentControl *owner);
	void setMessage(const Common::String &message);
	void setCentered(bool centered);
	void setButtonVisible(bool visible);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyMessageBox *object, Persist *persist, int version);
	static SidneyMessageBox *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SidneyButton _button;
	TextBox _textBox;
	Common::String _message;
	int32 _hMargin;
	int32 _vMargin;
	int32 _width;
	AppearanceUtil _appearance;
	MouseTrap *_trap;
	ParentControl *_owner;
};

class SidneyMsg {
public:
	SidneyMsg();
	SidneyMsg(const SidneyMsg &other);

	SidneyMsg &operator=(const SidneyMsg &other);

	bool persist(Persist *persist, const char *name);

	Common::String me;
	Notify notify;
	int32 lines;
	bool fidget;
	bool allowEasySkip;
};

class SidneyTextControl : public TextControl {
public:
	SidneyTextControl();
	explicit SidneyTextControl(int dynamicCtor);
	~SidneyTextControl() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void setText(const char *text);
	void setHighlighted(bool highlighted);
	void setBorderWidth(int32 width);
	void setCentering(bool center, bool horizontal, bool vertical, int32 adjustY);
	void setRightJustify(bool rightJustify);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyTextControl *object, Persist *persist, int version);
	static SidneyTextControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	AppearanceUtil _appearance;
	bool _hCenter;
	bool _vCenter;
	bool _rightJustify;
	int32 _yAdjust;
};

class SidneyStatusMessage : public ParentControl {
public:
	SidneyStatusMessage();
	explicit SidneyStatusMessage(int dynamicCtor);
	~SidneyStatusMessage() override;

	void update(uint32 now) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void place(int32 x, int32 y);
	void setMessage(const char *text);
	void setFlash(bool flash, uint32 rate);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyStatusMessage *object, Persist *persist, int version);
	static SidneyStatusMessage *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _text;
	SidneyTextControl _textControl;
	bool _flash;
	uint32 _startTime;
	uint32 _flashRate;
	bool _flashFont;
	AppearanceUtil _appearance;
};

class SidneyTitleBar : public TitleBar {
public:
	SidneyTitleBar();
	explicit SidneyTitleBar(int dynamicCtor);
	~SidneyTitleBar() override;

	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyTitleBar *object, Persist *persist, int version);
	static SidneyTitleBar *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	AppearanceUtil _appearance;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_WIDGETS_H
