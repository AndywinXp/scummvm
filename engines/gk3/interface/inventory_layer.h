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

#ifndef GK3_INTERFACE_INVENTORY_LAYER_H
#define GK3_INTERFACE_INVENTORY_LAYER_H

#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/scroll_controls.h"

namespace Gk3 {

class ActionData;
class ClassInfo;
class ConfigFile;
class NounList;
class Persist;
class Plate;
class ScrollBar;

class InventoryLayer : public Layer, public ScrollTarget, public GNotifyTarget {
public:
	InventoryLayer();
	explicit InventoryLayer(int dynamicCtor);
	~InventoryLayer() override;

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onNotifyTarget(int code) override;
	void onEvent(int id) override;
	int onLeftClick(const Point *point, int buttons) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerClosed(Layer *layer, Layer *other) override;
	void onScroll(int position) override;

	void addInventoryActions(int timeblock, NounList *nounList, ActionData *actionData);
	void selectActiveItemPlate();
	Common::String getItemSpriteName3(int item);
	Common::String getItemSpriteName9(int item);
	Common::String getItemSpriteName9Op(int item);
	Common::String getItemSpriteName6Alpha(int item);
	ScrollBar *createScrollBar();
	void rebuildPlates();
	void clearPlates();
	void layoutPlates();
	int getRowCount();

	static void addItemActions(int noun, ActionData *actionData, bool inspectOnly);
	static int getVisibleRows();
	static int getColumns();
	static void getScrollBarPosAndSize(Point *position, Point *size);
	static void getExitButtonPos(Point *position);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(InventoryLayer *object, Persist *persist, int version);
	static InventoryLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	Plate *_currentPlate;
	SpriteControl _screenShotSprite;
	GAutoSprite _screenShot;
	uint32 _screenShotColor;
	float _screenShotOpacity;
	ScrollBar *_scrollBar;
	SpriteControl *_highlight;
	ConfigFile *_sprites;
	StdDeque<Plate *> _plates;
	Button _exitButton;
	int _currentRow;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_INVENTORY_LAYER_H
