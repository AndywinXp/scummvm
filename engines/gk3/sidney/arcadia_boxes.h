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

#ifndef GK3_SIDNEY_ARCADIA_BOXES_H
#define GK3_SIDNEY_ARCADIA_BOXES_H

#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/interface/edit_boxes.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"
#include "gk3/sidney/sidney_buttons.h"
#include "gk3/sidney/widgets.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class MouseTrap;
class Persist;
class SidneyFile;
class SidneyMgr;
class SidneyTranslateScreen;

class ArcadiaEditControl : public SingleLineEditBox {
public:
	ArcadiaEditControl();
	explicit ArcadiaEditControl(int dynamicCtor);
	~ArcadiaEditControl() override;

	void onReturnKey() override;

	void setParent(SidneyTranslateScreen *parent);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ArcadiaEditControl *object, Persist *persist, int version);
	static ArcadiaEditControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SidneyTranslateScreen *_parent;
};

class ArcadiaInputBox : public ParentControl, public GNotifyTarget {
public:
	ArcadiaInputBox();
	explicit ArcadiaInputBox(int dynamicCtor);
	~ArcadiaInputBox() override;

	void onNotifyTarget(int code) override;
	void setVisible(bool visible) override;
	void hide() override;

	void setup();
	void setParent(SidneyTranslateScreen *parent);
	void setConfigFile(ConfigFile *file);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ArcadiaInputBox *object, Persist *persist, int version);
	static ArcadiaInputBox *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _fontStr;
	SidneyControl _background;
	TextControl _prompt;
	ArcadiaEditControl _edit;
	SidneyTranslateScreen *_parent;
	ConfigFile *_sidneyFile;
	MouseTrap *_trap;
};

class ArcadiaYesNoBox : public ParentControl, public GNotifyTarget {
public:
	ArcadiaYesNoBox();
	explicit ArcadiaYesNoBox(int dynamicCtor);
	~ArcadiaYesNoBox() override;

	void onNotifyTarget(int code) override;
	void setVisible(bool visible) override;
	void hide() override;

	void setup();
	void setSubject(const Common::String &text);
	void setQuestion(const Common::String &text);
	void setParent(SidneyTranslateScreen *parent);
	void setConfigFile(ConfigFile *file);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ArcadiaYesNoBox *object, Persist *persist, int version);
	static ArcadiaYesNoBox *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _fontStr;
	SidneyControl _background;
	TextBox _subjectText;
	TextControl _questionText;
	SidneyButton _yesButton;
	SidneyButton _noButton;
	SidneyFile *_file;
	SidneyTranslateScreen *_parent;
	ConfigFile *_sidneyFile;
	MouseTrap *_trap;
};

class AutoInputDialog : public ParentControl {
public:
	AutoInputDialog();
	explicit AutoInputDialog(int dynamicCtor);
	~AutoInputDialog() override;

	void update(uint32 now) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;

	void layout();
	void setTexts(const char *title, const char *prompt, const char *buttonText);
	void setInputFullText(const char *fullText);
	void startAutoType();
	void setSidneyMgr(SidneyMgr *sidneyMgr);
	void setNotify(const Notify *notify);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AutoInputDialog *object, Persist *persist, int version);
	static AutoInputDialog *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	SidneyMgr *_sidneyMgr;
	Common::String _font;
	Common::String _titleText;
	Common::String _promptText;
	Common::String _inputFullText;
	Common::String _buttonText;
	TextControl _title;
	TextControl _prompt;
	TextControl _input;
	SidneyButton _button;
	Common::String _inputText;
	int32 _inputIndex;
	bool _autoType;
	int _autoTypeState;
	uint32 _startTime;
	uint32 _nextKeyTime;
	AppearanceUtil _appearance;
	Notify _notify;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_ARCADIA_BOXES_H
