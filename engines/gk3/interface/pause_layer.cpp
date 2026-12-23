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
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/pause_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const Point kPauseLayerOrigin(0, 0);

PauseLayer::PauseLayer() : Layer(&kPauseLayerOrigin, g_engine->getSprite("paused", 0, 0)), _hideCursor(nullptr) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("PauseLayer");

	centerIn(g_engine->getScreenRect());
	setVisible(true);
}

PauseLayer::PauseLayer(int dynamicCtor) : Layer(dynamicCtor), _hideCursor(nullptr) {
}

PauseLayer::~PauseLayer() {
	delete _hideCursor;
	_hideCursor = nullptr;
}

PauseLayer *PauseLayer::createInstance() {
	return new PauseLayer(0);
}

void PauseLayer::serializeFieldsCallback(PauseLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PauseLayer::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mHideCursor", (void **)&_hideCursor, ClassInfo::findByName("HideCursor"));
}

int PauseLayer::onKeyDown(int key, int modifiers) {
	return forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);
}

void PauseLayer::onEnable(int time) {
	_isActive = true;
	_hideCursor = new HideCursor(true);
}

void PauseLayer::onDisable(int time) {
	_isActive = false;
	delete _hideCursor;
	_hideCursor = nullptr;
}

} // End of namespace Gk3
