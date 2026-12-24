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

#ifndef GK3_BASE_BROADCAST_TARGET_H
#define GK3_BASE_BROADCAST_TARGET_H

#include "common/scummsys.h"

#include "gk3/ref_ptr.h"

namespace Gk3 {

class InterfaceEvent;
class ClassInfo;
class Layer;
class Persist;
class Point;
class Rect;

class BroadcastTarget {
public:
	BroadcastTarget();
	explicit BroadcastTarget(int dynamicCtor);
	virtual ~BroadcastTarget();

	virtual void enable();
	virtual void disable();
	virtual void dispatchEvent(const RefPtr<InterfaceEvent> &event);
	virtual void onEvent(int id);
	virtual void onEventType1(int id, int value, int tag);
	virtual void onEnable(int value);
	virtual void onDisable(int value);
	virtual void update(uint32 now);
	virtual void onEventType3(int kind, void *data);
	virtual void onEventType4(int kind, void *data);
	virtual void onLayerOpening(Layer *layer, Layer *other);
	virtual void onLayerActivated(Layer *layer, Layer *other);
	virtual void onLayerDeactivated(Layer *layer, Layer *other);
	virtual void onLayerClosed(Layer *layer, Layer *other);
	virtual void onGameProgressEvent(int value);
	virtual void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(BroadcastTarget *object, Persist *persist, int version);
	static ClassInfo *initClassInfo();

protected:
	bool _isActive;
};

} // End of namespace Gk3

#endif // GK3_BASE_BROADCAST_TARGET_H
