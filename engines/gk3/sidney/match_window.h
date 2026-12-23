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

#ifndef GK3_SIDNEY_MATCH_WINDOW_H
#define GK3_SIDNEY_MATCH_WINDOW_H

#include "gk3/interface/movie_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_box.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_text_control.h"
#include "gk3/sidney/sidney_window.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneySuspectsScreen;

class MatchWindow : public SidneyWindow {
public:
	MatchWindow();
	explicit MatchWindow(int dynamicCtor);
	~MatchWindow() override;

	void hide() override;

	void setup(int32 left, int32 top, int32 right, int32 bottom);
	void setStatusText(const char *text);
	void setPrintSprite(int fileType, bool matched);
	void setComparisonSprite(int fileType);
	void setCandidateName(int profile);
	void playScan(int fileType);
	void activateButton(int button);
	void deactivateButton(int button);
	void setParent(SidneySuspectsScreen *parent);
	void setConfigFile(ConfigFile *text);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MatchWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static MatchWindow *createInstance();
	static ClassInfo *initClassInfo();

	static const char *const kPrintSpriteNames[30];

private:
	SidneyTextControl _statusText;
	TextBox _textBox;
	TextControl _titleText;
	SidneyControl _printFrame;
	SpriteControl _printSprite;
	SpriteControl _compareSprite;
	MovieControl _matchMovie;
	SidneyButton _linkButton;
	SidneyButton _closeButton;
	SidneySuspectsScreen *_parent;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_MATCH_WINDOW_H
