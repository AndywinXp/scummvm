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

#ifndef GK3_INTERFACE_CONFIG_CONTROLS_LAYER_H
#define GK3_INTERFACE_CONFIG_CONTROLS_LAYER_H

#include "common/array.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/text_controls.h"

namespace Gk3 {

class AppearanceUtil;
class Button;
class ClassInfo;
class ConfigFile;
class Font;
class ForceShowCursor;
class GameHelpText;
class HideCursor;
class Persist;

class ConfigControlsLayer : public Layer, public GNotifyTarget {
public:
	ConfigControlsLayer();
	explicit ConfigControlsLayer(int dynamicCtor);
	~ConfigControlsLayer() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	int onLeftDown(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onKeyDown(int key, int modifiers) override;
	void onEnable(int time) override;
	void onDisable(int time) override;
	void onNotifyTarget(int code) override;

	void createKeyRows();
	void beginRebind(int row);
	bool isKeyBindable(int keyCode);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConfigControlsLayer *object, Persist *persist, int version);
	static ConfigControlsLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	AppearanceUtil *_appearance;
	StdDeque<GameHelpText *> _textControls;
	StdDeque<Button *> _buttons;
	StdDeque<TextControl *> _buttonText;
	TextControl _title;
	Font *_keyFont;
	Font *_descFont;
	int32 _selected;
	Common::Array<int32> _uiKeyMap;
	ConfigFile *_keyTextConfig;
	HideCursor *_hideCursor;
	ConfigFile *_controlsConfig;
	ForceShowCursor *_showCursor;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CONFIG_CONTROLS_LAYER_H
