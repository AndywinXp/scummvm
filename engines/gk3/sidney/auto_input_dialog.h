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

#ifndef GK3_SIDNEY_AUTO_INPUT_DIALOG_H
#define GK3_SIDNEY_AUTO_INPUT_DIALOG_H

#include "common/str.h"

#include "gk3/base/notify.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_button.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SidneyMgr;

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

#endif // GK3_SIDNEY_AUTO_INPUT_DIALOG_H
