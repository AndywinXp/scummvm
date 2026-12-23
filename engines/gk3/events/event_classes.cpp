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

#include "gk3/gk3.h"
#include "gk3/base/rect.h"
#include "gk3/events/action_event.h"
#include "gk3/events/cursor_time_event.h"
#include "gk3/events/event1029.h"
#include "gk3/events/event1030.h"
#include "gk3/events/game_event.h"
#include "gk3/events/layer_event.h"
#include "gk3/events/screen_size_changed_data.h"
#include "gk3/events/screen_size_changed_event.h"
#include "gk3/events/value_tag_event.h"

namespace Gk3 {

ActionEvent::~ActionEvent() {
}

RefPtr<ActionEvent> ActionEvent::create(int id) {
	return RefPtr<ActionEvent>(new ActionEvent(id, 0));
}

ValueTagEvent::~ValueTagEvent() {
}

CursorTimeEvent::~CursorTimeEvent() {
}

RefPtr<ActionEvent> CursorTimeEvent::create(int id, int eventTime) {
	return RefPtr<ActionEvent>(new CursorTimeEvent(id, eventTime));
}

Event1029::~Event1029() {
}

RefPtr<ActionEvent> Event1029::makeTag0(int kind, char value) {
	return RefPtr<ActionEvent>(new Event1029(kind, value));
}

RefPtr<ActionEvent> Event1029::makeTag1(int kind, int value) {
	return RefPtr<ActionEvent>(new Event1029(kind, 1, value));
}

RefPtr<ActionEvent> Event1029::makeTag2(int kind, int value) {
	return RefPtr<ActionEvent>(new Event1029(kind, 2, value));
}

Event1030::~Event1030() {
}

RefPtr<ActionEvent> Event1030::makeTag0(int kind, char value) {
	return RefPtr<ActionEvent>(new Event1030(kind, value));
}

RefPtr<ActionEvent> Event1030::makeTag1(int kind, int value) {
	return RefPtr<ActionEvent>(new Event1030(kind, 1, value));
}

RefPtr<ActionEvent> Event1030::makeTag2(int kind, int value) {
	return RefPtr<ActionEvent>(new Event1030(kind, 2, value));
}

GameEvent::~GameEvent() {
}

RefPtr<ActionEvent> GameEvent::create(int value) {
	return RefPtr<ActionEvent>(new GameEvent(value));
}

LayerEvent::~LayerEvent() {
}

RefPtr<ActionEvent> LayerEvent::makeOpeningEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x407, layer, otherLayer));
}

RefPtr<ActionEvent> LayerEvent::makeActivatedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x408, layer, otherLayer));
}

RefPtr<ActionEvent> LayerEvent::makeDeactivatedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x409, layer, otherLayer));
}

RefPtr<ActionEvent> LayerEvent::makeClosedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<ActionEvent>(new LayerEvent(0x40A, layer, otherLayer));
}

ScreenSizeChangedData::ScreenSizeChangedData(int32 width, int32 height) {
	Rect design(0, 0, 640, 480);
	Rect windowRect(0, 0, width, height);
	Rect screen(0, 0, 640, 480);

	size.x = width;
	size.y = height;
	design.centerOn(&windowRect);
	designRect = design;
	screen.centerOn(g_engine->getScreenRect());
	screenRect = screen;
}

ScreenSizeChangedEvent::~ScreenSizeChangedEvent() {
}

RefPtr<ActionEvent> ScreenSizeChangedEvent::create(int32 width, int32 height) {
	return RefPtr<ActionEvent>(new ScreenSizeChangedEvent(width, height));
}

} // End of namespace Gk3
