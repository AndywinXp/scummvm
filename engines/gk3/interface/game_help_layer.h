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

#ifndef GK3_INTERFACE_GAME_HELP_LAYER_H
#define GK3_INTERFACE_GAME_HELP_LAYER_H

#include "gk3/base/g_notify_target.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/button.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/text_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class ForceShowCursor;
class GameHelpText;
class Persist;
class SpriteControl;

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

#endif // GK3_INTERFACE_GAME_HELP_LAYER_H
