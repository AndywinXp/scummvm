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
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_title_bar.h"

namespace Gk3 {

SidneyTitleBar::SidneyTitleBar() : TitleBar() {
	_appearance.setControl(this);
	_appearance.setBorderSprites("s_box_corner_tl", "s_box_corner_br", "s_box_corner_bl", "s_box_corner_tr", "s_box_side", "s_box_top");
	_appearance.setBackground(0, 1.0f);
}

SidneyTitleBar::SidneyTitleBar(int dynamicCtor) : TitleBar(dynamicCtor), _appearance(dynamicCtor) {
}

SidneyTitleBar::~SidneyTitleBar() {
}

SidneyTitleBar *SidneyTitleBar::createInstance() {
	return new SidneyTitleBar(0);
}

void SidneyTitleBar::serializeFieldsCallback(SidneyTitleBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyTitleBar::serializeFields(Persist *persist, int version) {
	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "AppearanceUtil", "SidneyTitleBar");
}

void SidneyTitleBar::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	_appearance.draw(surface, clip);
	ParentControl::draw(surface, clip);
}

void SidneyTitleBar::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_appearance.renderBox();
}

} // End of namespace Gk3
