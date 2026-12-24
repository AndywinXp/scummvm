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

#ifndef GK3_INTERFACE_LAYER_H
#define GK3_INTERFACE_LAYER_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/interface/layer_border.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;

class Layer : public ParentControl {
public:
	Layer();
	explicit Layer(const Rect *rect);
	Layer(const Point *position, int sprite);
	explicit Layer(int dynamicCtor);
	~Layer() override;

	void enable() override;
	void disable() override;
	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	void onLayerActivated(Layer *layer, Layer *other) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;

	virtual void push(int mode);
	virtual void popIfTopMode1();
	virtual void popIfTopMode0();
	virtual bool isTop();
	virtual bool isOpen();
	virtual void captureBorders(int surface, const Rect *rect);
	virtual void drawBorders(int surface, const RectList *clip);

	int32 getTime();
	const Common::String &getLayerName() const { return _layerName; }
	void setLayerName(const char *name) { _layerName = name; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Layer *object, Persist *persist, int version);
	static Layer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	int32 _timeDelay;
	int32 _savedTime;
	LayerBorder _left;
	LayerBorder _top;
	LayerBorder _right;
	LayerBorder _bottom;
	Common::String _layerName;

private:
	friend class InterfaceMgr;
	friend class ToolTip;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LAYER_H
