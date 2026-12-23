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
#include "gk3/interface/toggle_button.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ToggleButton::ToggleButton(bool startToggled) : Button(), _down(true) {
	if (startToggled)
		toggle();
}

ToggleButton::ToggleButton(int dynamicCtor) : Button(dynamicCtor), _down(false) {
}

ToggleButton::~ToggleButton() {
}

ToggleButton *ToggleButton::createInstance() {
	return new ToggleButton(0);
}

void ToggleButton::serializeFieldsCallback(ToggleButton *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ToggleButton::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mDown", &_down, &defaultFalse);
}

int ToggleButton::onLeftUp(const Point *point) {
	if (_mode == 2 || _mode == 3)
		toggle();

	return Button::onLeftUp(point);
}

void ToggleButton::toggle() {
	int downSprite = _downSprite;
	bool wasUp = !_down;

	_downSprite = _upSprite;
	_upSprite = downSprite;
	_down = wasUp;
}

} // End of namespace Gk3
