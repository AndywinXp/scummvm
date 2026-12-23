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
#include "gk3/base/rect_list.h"
#include "gk3/interface/color_control.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ColorControl::ColorControl(uint32 color, float darkness) : Control(), _color(color), _darkness(darkness) {
}

ColorControl::ColorControl(const Rect *rect, uint32 color, float darkness) : Control(rect), _color(color), _darkness(darkness) {
}

ColorControl::ColorControl(int dynamicCtor) : Control(dynamicCtor), _color(0), _darkness(0.0f) {
}

ColorControl::~ColorControl() {
}

ColorControl *ColorControl::createInstance() {
	return new ColorControl(0);
}

void ColorControl::serializeFieldsCallback(ColorControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ColorControl::serializeFields(Persist *persist, int version) {
	const uint32 defaultColor = 0;
	const float defaultDarkness = 0.0f;

	Persist::persistHexValue(persist, "mColor", &_color, &defaultColor);
	Persist::persistValue(persist, "mOpacity", &_darkness, &defaultDarkness);
}

void ColorControl::draw(int surface, const RectList *clip) {
	if (_visible) {
		RectList clipped;
		if (clip->clip(&_rect, &clipped)) {
			for (uint32 i = 0; i < clipped.getCount(); i++)
				g_engine->fillSpriteRectFactor(surface, _color, &clipped.getRect(i), _darkness);
		}

		clipped.clear();
	}
}

uint32 ColorControl::getColor() {
	return _color;
}

float ColorControl::getDarkness() {
	return _darkness;
}

} // End of namespace Gk3
