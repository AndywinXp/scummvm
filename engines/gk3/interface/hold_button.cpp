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
#include "gk3/interface/hold_button.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

HoldButton::HoldButton() : Button(), _lastUpdate(0), _initDelay(500), _delay(0), _running(false) {
}

HoldButton::HoldButton(int dynamicCtor) : Button(dynamicCtor), _lastUpdate(0), _initDelay(0), _delay(0), _running(false) {
}

HoldButton::~HoldButton() {
}

HoldButton *HoldButton::createInstance() {
	return new HoldButton(0);
}

void HoldButton::serializeFieldsCallback(HoldButton *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void HoldButton::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mLastUpdate", &_lastUpdate, &defaultZero);
	Persist::persistValue(persist, "mInitDelay", &_initDelay, &defaultZero);
	Persist::persistValue(persist, "mDelay", &_delay, &defaultZero);
	Persist::persistBool(persist, "mRunning", &_running, &defaultFalse);
}

int HoldButton::onLeftDown(const Point *point) {
	int result = Button::onLeftDown(point);
	if (result) {
		_running = false;
		_lastUpdate = g_engine->getLayerTime();
		return 1;
	}

	return result;
}

int HoldButton::onLeftUp(const Point *point) {
	int result = Button::onLeftUp(point);
	if (result) {
		_lastUpdate = 0;
		_running = false;
		return 1;
	}

	return result;
}

void HoldButton::update(uint32 now) {
	if (_mode == 2 || _mode == 3) {
		uint32 delay = _running ? _delay : _initDelay;
		if (delay <= now - _lastUpdate) {
			_running = true;
			_lastUpdate = now;
			g_engine->postNotify(&_notify);
		}
	}
}

} // End of namespace Gk3
