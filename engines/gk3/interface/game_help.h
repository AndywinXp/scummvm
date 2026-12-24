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

#ifndef GK3_INTERFACE_GAME_HELP_H
#define GK3_INTERFACE_GAME_HELP_H

#include "common/array.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/control.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Font;
class ForceShowCursor;
class Persist;
class SpriteControl;

class GameHelpText : public Control {
public:
	GameHelpText();
	explicit GameHelpText(int dynamicCtor);
	~GameHelpText() override;

	void draw(int surface, const RectList *clip) override;

	void init(const char *text, const Point *position, int32 width, Font *font);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GameHelpText *object, Persist *persist, int version);
	static GameHelpText *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	void layoutText();

	Font *_font;
	Point _pos;
	Common::String _text;
	int32 _numLines;
	int32 _width;
	Common::Array<int32> _breakOffsets;
};

class GameHelpLayer : public Layer, public GNotifyTarget {
public:
	GameHelpLayer();
	explicit GameHelpLayer(int dynamicCtor);
	~GameHelpLayer() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	int onKeyDown(int key, int modifiers) override;
	void onEnable(int time) override;
	void onDisable(int time) override;
	void onNotifyTarget(int id) override;

	void showPage(int page);

	static void closeHelp();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GameHelpLayer *object, Persist *persist, int version);
	static GameHelpLayer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	StdDeque<GameHelpText *> _helpTexts;
	AppearanceUtil *_appearance;
	StdDeque<SpriteControl *> _pageSprites;
	TextControl _title;
	ConfigFile *_helpScreenConfig;
	ConfigFile *_keyboardConfig;
	int _numPages;
	int _currentPage;
	Button _nextButton;
	Button _prevButton;
	Button _exitButton;
	ForceShowCursor *_forceShowCursor;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_GAME_HELP_H
