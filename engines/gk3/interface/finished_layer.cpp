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
#include "gk3/graphics/g_sprite.h"
#include "gk3/interface/app.h"
#include "gk3/interface/finished_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

FinishedLayer::FinishedLayer() : Layer(g_engine->getScreenRect()) {
	if (Gk3Engine::isDeveloperMode())
		setLayerName("FinishedLayer");

	loadBackground();
	setVisible(true);
}

FinishedLayer::FinishedLayer(int dynamicCtor) : Layer(dynamicCtor) {
}

FinishedLayer::~FinishedLayer() {
}

FinishedLayer *FinishedLayer::createInstance() {
	return new FinishedLayer(0);
}

void FinishedLayer::serializeFieldsCallback(FinishedLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FinishedLayer::serializeFields(Persist *persist, int version) {
	if (!persist->isSaving())
		loadBackground();
}

int FinishedLayer::onKeyDown(int key, int modifiers) {
	g_engine->getApp()->requestClose(true, true);
	return 1;
}

int FinishedLayer::onLeftClick(const Point *point, int buttons) {
	g_engine->getApp()->requestClose(true, true);
	return 1;
}

void FinishedLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	loadBackground();
}

void FinishedLayer::loadBackground() {
	int handle = g_engine->getSprite("Finished", 0, 0);
	GSprite *sprite = g_engine->getSpriteObject(handle);
	bool force = false;

	if (sprite->isLoaded()) {
		sprite->touch();

		const Point *size = g_engine->getSpriteSize(handle);
		if (size->x != g_engine->getScreenSize()->x || size->y != g_engine->getScreenSize()->y) {
			sprite->touch();

			if (size->x != Gk3Engine::kDesignScreenWidth || size->y != Gk3Engine::kDesignScreenHeight)
				force = true;
		}
	}

	sprite->resize(g_engine->getScreenSize(), force);

	Point position(_rect.left, _rect.top);

	setSprite(&position, handle);
}

} // End of namespace Gk3
