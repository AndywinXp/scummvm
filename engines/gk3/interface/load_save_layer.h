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

#ifndef GK3_INTERFACE_LOAD_SAVE_LAYER_H
#define GK3_INTERFACE_LOAD_SAVE_LAYER_H

#include "common/array.h"
#include "common/str-array.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/button.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/load_save_entry.h"
#include "gk3/interface/scroll_target.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class ColorControl;
class Persist;
class ScrollBar;

class LoadSaveLayer : public Layer, public ScrollTarget, public GNotifyTarget {
public:
	explicit LoadSaveLayer(int mode);
	LoadSaveLayer(int dynamicCtor, bool persistTag);
	~LoadSaveLayer() override;

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onNotifyTarget(int code) override;
	void onEvent(int id) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void onScroll(int position) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onKeyDown(int key, int modifiers) override;

	virtual void selectEntry(int index);
	virtual void loadSelected() = 0;

	void layoutForScreen();
	void addBorder(const Rect *rect);
	void resetLayout();
	void scrollToAndSelect(int index);

	static bool anySaveGameExists();
	static Common::StringArray listSaveFiles();
	static void showSaveLoadError(int errorCode, bool saving);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LoadSaveLayer *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	int _mode;
	Button _exitButton;
	Button _actionButton;
	Rect _columnRects[3];
	ScrollBar *_scrollBar;
	Common::Array<LoadSaveEntry> _entries;
	int32 _entryCount;
	ColorControl *_backgrounds[3];
	int32 _lineExtra;
	SpriteControl _thumbnail;
	Common::Array<ColorControl *> _borders;
	int32 _selectedNum;
	int32 _firstVisible;
	int32 _lastVisible;
	bool _keyboardMovement;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LOAD_SAVE_LAYER_H
