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

#ifndef GK3_INTERFACE_LSR_LAYER_H
#define GK3_INTERFACE_LSR_LAYER_H

#include "gk3/base/g_notify_target.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/button.h"
#include "gk3/interface/color_control.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class Plate;

class LSRLayer : public Layer, public GNotifyTarget {
public:
	LSRLayer();
	explicit LSRLayer(int dynamicCtor);
	~LSRLayer() override;

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onLayerOpening(Layer *layer, Layer *other) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onLayerDeactivated(Layer *layer, Layer *other) override;
	int onKeyDown(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;

	void turnPage(bool previous);
	void showPage(int page);

	static Point *getExitButtonPosition(Point *position);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LSRLayer *object, Persist *persist, int version);
	static LSRLayer *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	Point _origin;
	ColorControl _background;
	SpriteControl _pageSprite;
	Button _exitButton;
	StdDeque<Plate *> _lsr;
	int _currentPage;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LSR_LAYER_H
