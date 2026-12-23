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
#include "gk3/interface/private_bottom_layer.h"

namespace Gk3 {

PrivateBottomLayer::PrivateBottomLayer() : Layer(g_engine->getScreenRect()) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("PrivateBottomLayer");

	enable();
	setVisible(true);
}

PrivateBottomLayer::PrivateBottomLayer(int dynamicCtor) : Layer(dynamicCtor) {
}

PrivateBottomLayer::~PrivateBottomLayer() {
}

PrivateBottomLayer *PrivateBottomLayer::createInstance() {
	return new PrivateBottomLayer(0);
}

void PrivateBottomLayer::draw(int surface, const RectList *clip) {
	for (uint32 i = 0; i < clip->getCount(); i++) {
		Rect rect = clip->getRect(i);

		g_engine->fillSpriteRectFactor(surface, 0, &rect, 1.0f);
	}
}

void PrivateBottomLayer::drawBorders(int surface, const RectList *clip) {
	draw(surface, clip);
}

void PrivateBottomLayer::onSlot61(int value) {
}

} // End of namespace Gk3
