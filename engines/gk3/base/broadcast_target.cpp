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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/broadcast_target.h"
#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/events/action_event.h"
#include "gk3/events/cursor_time_event.h"
#include "gk3/events/event1029.h"
#include "gk3/events/event1030.h"
#include "gk3/events/game_event.h"
#include "gk3/events/layer_event.h"
#include "gk3/events/screen_size_changed_event.h"

namespace Gk3 {

BroadcastTarget::BroadcastTarget() {
	_isActive = false;
}

BroadcastTarget::BroadcastTarget(int dynamicCtor) {
	_isActive = false;
}

BroadcastTarget::~BroadcastTarget() {
}

void BroadcastTarget::enable() {
	if (!_isActive) {
		RefPtr<ActionEvent> event = CursorTimeEvent::create(0x400, g_engine->getTime());

		dispatchEvent(event);
	}
}

void BroadcastTarget::disable() {
	if (_isActive) {
		RefPtr<ActionEvent> event = CursorTimeEvent::create(0x401, g_engine->getTime());

		dispatchEvent(event);
	}
}

void BroadcastTarget::dispatchEvent(const RefPtr<ActionEvent> &event) {
	ActionEvent *action = event.get();

	if (!action) {
		warning("BroadcastTarget::dispatchEvent(): null event");
		return;
	}

	switch (action->getCategory()) {
	case 0:
		onEvent(action->getId());
		break;
	case 2: {
		CursorTimeEvent *timeEvent = static_cast<CursorTimeEvent *>(action);

		switch (timeEvent->getId()) {
		case 0x400:
			onEnable(timeEvent->getTime());
			break;
		case 0x401:
			onDisable(timeEvent->getTime());
			break;
		case 0x404:
			update(timeEvent->getTime());
			break;
		default:
			break;
		}

		break;
	}
	case 3: {
		Event1029 *typedEvent = static_cast<Event1029 *>(action);

		onEventType3(typedEvent->getKind(), typedEvent->getValuePointer());
		break;
	}
	case 4: {
		Event1030 *typedEvent = static_cast<Event1030 *>(action);

		onEventType4(typedEvent->getKind(), typedEvent->getValuePointer());
		break;
	}
	case 5: {
		LayerEvent *layerEvent = static_cast<LayerEvent *>(action);

		switch (layerEvent->getId()) {
		case 0x407:
			onLayerOpening(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		case 0x408:
			onLayerActivated(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		case 0x409:
			onLayerDeactivated(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		case 0x40A:
			onLayerClosed(layerEvent->getLayer(), layerEvent->getOtherLayer());
			break;
		default:
			break;
		}

		break;
	}
	case 6:
		onGameEvent(static_cast<GameEvent *>(action)->getValue());
		break;
	case 7: {
		ScreenSizeChangedEvent *sizeEvent = static_cast<ScreenSizeChangedEvent *>(action);

		onScreenSizeChanged(sizeEvent->getSize(), sizeEvent->getDesignRect(), sizeEvent->getScreenRect());
		break;
	}
	default:
		break;
	}
}

void BroadcastTarget::onEvent(int id) {
}

void BroadcastTarget::onEventType1(int id, int value, int tag) {
}

void BroadcastTarget::onEnable(int value) {
	_isActive = true;
}

void BroadcastTarget::onDisable(int value) {
	_isActive = false;
}

void BroadcastTarget::update(uint32 now) {
}

void BroadcastTarget::onEventType3(int kind, void *data) {
}

void BroadcastTarget::onEventType4(int kind, void *data) {
}

void BroadcastTarget::onLayerOpening(Layer *layer, Layer *other) {
}

void BroadcastTarget::onLayerActivated(Layer *layer, Layer *other) {
}

void BroadcastTarget::onLayerDeactivated(Layer *layer, Layer *other) {
}

void BroadcastTarget::onLayerClosed(Layer *layer, Layer *other) {
}

void BroadcastTarget::onGameEvent(int value) {
}

void BroadcastTarget::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
}

} // End of namespace Gk3
