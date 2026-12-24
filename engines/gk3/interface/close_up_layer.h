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

#ifndef GK3_INTERFACE_CLOSE_UP_LAYER_H
#define GK3_INTERFACE_CLOSE_UP_LAYER_H

#include "gk3/base/notify_targets.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/layers.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class Plate;

class CloseUpLayer : public Layer, public GNotifyTarget {
public:
	CloseUpLayer();
	explicit CloseUpLayer(int dynamicCtor);
	~CloseUpLayer() override;

	void onLayerOpening(Layer *layer, Layer *other) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	void onNotifyTarget(int code) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onKeyDown(int key, int modifiers) override;
	void onGameProgressEvent(int value) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;

	void setItem(int item) { _item = item; }
	int getItem() const { return _item; }

	static Point *getCloseButtonPosition(Point *position);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CloseUpLayer *object, Persist *persist, int version);
	static CloseUpLayer *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	int _item;
	Plate *_closeUp;
	Plate *_pages[4];
	ColorControl _control;
	Button _closeButton;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CLOSE_UP_LAYER_H
