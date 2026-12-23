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

#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_control.h"

namespace Gk3 {

SidneyControl::SidneyControl() : Control(), _appearance() {
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 0.5f);
}

SidneyControl::SidneyControl(int dynamicCtor) : Control(dynamicCtor), _appearance(dynamicCtor) {
}

SidneyControl::~SidneyControl() {
}

SidneyControl *SidneyControl::createInstance() {
	return new SidneyControl(0);
}

void SidneyControl::serializeFieldsCallback(SidneyControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyControl::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyControl");
}

void SidneyControl::draw(int surface, const RectList *clip) {
	if (_visible)
		_appearance.draw(surface, clip);
}

void SidneyControl::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

} // End of namespace Gk3
