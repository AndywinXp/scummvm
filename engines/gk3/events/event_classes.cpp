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
#include "gk3/events/cursor_time_event.h"
#include "gk3/events/game_progress_event.h"
#include "gk3/events/interface_event.h"
#include "gk3/events/layer_event.h"
#include "gk3/events/screen_size_changed_data.h"
#include "gk3/events/screen_size_changed_event.h"
#include "gk3/events/setting_changed_event.h"
#include "gk3/events/setting_request_event.h"
#include "gk3/events/value_tag_event.h"

namespace Gk3 {

InterfaceEvent::~InterfaceEvent() {
}

RefPtr<InterfaceEvent> InterfaceEvent::create(int id) {
	return RefPtr<InterfaceEvent>(new InterfaceEvent(id, 0));
}

ValueTagEvent::~ValueTagEvent() {
}

CursorTimeEvent::~CursorTimeEvent() {
}

RefPtr<InterfaceEvent> CursorTimeEvent::create(int id, int eventTime) {
	return RefPtr<InterfaceEvent>(new CursorTimeEvent(id, eventTime));
}

SettingChangedEvent::~SettingChangedEvent() {
}

RefPtr<InterfaceEvent> SettingChangedEvent::makeTag0(int kind, char value) {
	return RefPtr<InterfaceEvent>(new SettingChangedEvent(kind, value));
}

RefPtr<InterfaceEvent> SettingChangedEvent::makeTag1(int kind, int value) {
	return RefPtr<InterfaceEvent>(new SettingChangedEvent(kind, 1, value));
}

RefPtr<InterfaceEvent> SettingChangedEvent::makeTag2(int kind, int value) {
	return RefPtr<InterfaceEvent>(new SettingChangedEvent(kind, 2, value));
}

SettingRequestEvent::~SettingRequestEvent() {
}

RefPtr<InterfaceEvent> SettingRequestEvent::makeTag0(int kind, char value) {
	return RefPtr<InterfaceEvent>(new SettingRequestEvent(kind, value));
}

RefPtr<InterfaceEvent> SettingRequestEvent::makeTag1(int kind, int value) {
	return RefPtr<InterfaceEvent>(new SettingRequestEvent(kind, 1, value));
}

RefPtr<InterfaceEvent> SettingRequestEvent::makeTag2(int kind, int value) {
	return RefPtr<InterfaceEvent>(new SettingRequestEvent(kind, 2, value));
}

GameProgressEvent::~GameProgressEvent() {
}

RefPtr<InterfaceEvent> GameProgressEvent::create(int value) {
	return RefPtr<InterfaceEvent>(new GameProgressEvent(value));
}

LayerEvent::~LayerEvent() {
}

RefPtr<InterfaceEvent> LayerEvent::makeOpeningEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<InterfaceEvent>(new LayerEvent(0x407, layer, otherLayer));
}

RefPtr<InterfaceEvent> LayerEvent::makeActivatedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<InterfaceEvent>(new LayerEvent(0x408, layer, otherLayer));
}

RefPtr<InterfaceEvent> LayerEvent::makeDeactivatedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<InterfaceEvent>(new LayerEvent(0x409, layer, otherLayer));
}

RefPtr<InterfaceEvent> LayerEvent::makeClosedEvent(Layer *layer, Layer *otherLayer) {
	return RefPtr<InterfaceEvent>(new LayerEvent(0x40A, layer, otherLayer));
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

RefPtr<InterfaceEvent> ScreenSizeChangedEvent::create(int32 width, int32 height) {
	return RefPtr<InterfaceEvent>(new ScreenSizeChangedEvent(width, height));
}

} // End of namespace Gk3
