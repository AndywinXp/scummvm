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

#include "common/system.h"

#include "gk3/gk3.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_menu.h"
#include "gk3/sidney/sidney_sticky_button.h"

namespace Gk3 {

SidneyStickyButton::SidneyStickyButton() : SidneyButton(), _active(false) {
}

SidneyStickyButton::SidneyStickyButton(int dynamicCtor) : SidneyButton(dynamicCtor), _active(false) {
}

SidneyStickyButton::~SidneyStickyButton() {
}

SidneyStickyButton *SidneyStickyButton::createInstance() {
	return new SidneyStickyButton(0);
}

void SidneyStickyButton::serializeFieldsCallback(SidneyStickyButton *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyStickyButton::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mActive", &_active, &defaultFalse);
}

int SidneyStickyButton::onLeftUp(const Point *point) {
	int result = 0;

	if (_mode == 2 || _mode == 3) {
		InterfaceMgr *interfaceMgr = g_engine->getInterfaceMgr();

		if (interfaceMgr->_mouseCaptured == this) {
			if (isPixelOpaque(point)) {
				_mode = 0;
				updateSprite();
				result = 1;
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 1;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 0;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				g_system->delayMillis(60);
				_mode = 1;
				updateSprite();
				g_engine->doFrame(0, 0, 1);
				_active = true;
				_mode = 0;
				g_engine->postNotify(&_notify);

				if (_menu && _menu->isVisible())
					_menu->hide();
			} else {
				_mode = 0;
				result = 1;
			}

			interfaceMgr->releaseMouseCapture();
		} else {
			_mode = 0;
		}

		updateSprite();
	}

	return result;
}

void SidneyStickyButton::enable() {
	_active = true;
	updateSprite();
}

void SidneyStickyButton::clearActive() {
	_active = false;
	updateSprite();
}

void SidneyStickyButton::updateSprite() {
	int sprite;

	switch (_mode) {
	case 0:
		sprite = _active ? _downSprite : _upSprite;

		if (!sprite)
			sprite = _upSprite;

		break;
	case 1:
	case 3:
		sprite = _active ? _downSprite : _hoverSprite;

		if (!sprite)
			sprite = _upSprite;

		break;
	case 2:
		sprite = _downSprite;

		if (!sprite)
			sprite = _upSprite;

		break;
	case 4:
		sprite = _disabledSprite;

		if (!sprite) {
			if (_visible)
				hide();

			sprite = _upSprite;
		}

		break;
	default:
		sprite = _upSprite;

		break;
	}

	Point position(_rect.left, _rect.top);

	setSprite(&position, sprite);
}

void SidneyStickyButton::invalidate() {
	updateSprite();
	Control::invalidate();
}

} // End of namespace Gk3
