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

#ifndef GK3_SIDNEY_TRANSLATE_WINDOW_H
#define GK3_SIDNEY_TRANSLATE_WINDOW_H

#include "common/str.h"

#include "gk3/base/timer.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_sticky_button.h"
#include "gk3/sidney/sidney_window.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyFile;
class SidneyListBox;
class SidneyMgr;
class SidneyTranslateScreen;

class TranslateWindow : public SidneyWindow {
public:
	TranslateWindow();
	explicit TranslateWindow(int dynamicCtor);
	~TranslateWindow() override;

	void setup(int32 left, int32 top, int32 right, int32 bottom);
	void onKeywordAccepted();
	void openFile(SidneyFile *file);
	void translateNow();
	void showTranslation();
	void addTextLine(const char *text);
	void addTextBlock(const char *keyPrefix);
	void selectLanguage(int languageId);
	void setParent(SidneyTranslateScreen *parent);
	void setConfigFile(ConfigFile *file);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TranslateWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static TranslateWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	Common::String _fontStr;
	SidneyControl _selectionPanel;
	TextControl _fromLabel;
	TextControl _toLabel;
	SidneyButton _translateButton;
	SidneyStickyButton _languageButtons[8];
	SpriteControl _arrows;
	bool _didTranslation;
	Timer _messageTimer;
	int _fromLanguage;
	int _toLanguage;
	SidneyListBox *_translateArea;
	int32 _textHeight;
	SidneyMgr *_sidneyMgr;
	SidneyFile *_file;
	SidneyTranslateScreen *_parent;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_TRANSLATE_WINDOW_H
