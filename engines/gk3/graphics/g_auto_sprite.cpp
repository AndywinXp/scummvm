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

#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GAutoSprite::GAutoSprite() : _spriteHandle(0) {
}

int GAutoSprite::assign(int handle) {
	release();
	_spriteHandle = handle;
	return handle;
}

void GAutoSprite::create(const char *name, const Point *size, int flags) {
	create(name, size->x, size->y, flags);
}

void GAutoSprite::create(const char *name, int32 width, int32 height, int flags) {
	int32 currentWidth = 0;
	int32 currentHeight = 0;

	if (_spriteHandle) {
		GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);

		sprite->touch();
		currentWidth = sprite->getSurface()->getWidth();
		currentHeight = sprite->getSurface()->getHeight();
	}

	if (!_spriteHandle || currentWidth != width || currentHeight != height) {
		release();

		if (width > 0 && height > 0) {
			int &counter = g_engine->getAutoSpriteCounter();
			Common::String uniqueName = Common::String::format("#%d#%s", counter, name);

			counter++;
			_spriteHandle = g_engine->createSprite(uniqueName.c_str(), width, height, flags);
		}
	}
}

void GAutoSprite::release() {
	if (_spriteHandle) {
		g_engine->releaseSpriteRef(_spriteHandle);

		GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);

		g_engine->getSpriteTable()->destroy(sprite);
		_spriteHandle = 0;
	}
}

void GAutoSprite::blitFrom(int sourceHandle, const Point *position, const Rect *sourceRect) {
	g_engine->blitSprite(_spriteHandle, sourceHandle, position, sourceRect, nullptr);
}

const Point *GAutoSprite::getSize() {
	GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);

	sprite->touch();
	return sprite->getSurface()->getSize();
}

bool GAutoSprite::persist(Persist *archive, const char *name) {
	const int defaultSpriteHandle = 0;
	return archive->persistSpriteHandle(name, &_spriteHandle, &defaultSpriteHandle);
}

void GAutoSprite::serializeStatics(Persist *archive) {
	const int32 defaultZeroInt = 0;
	int &counter = g_engine->getAutoSpriteCounter();
	int32 value = counter;

	Persist::persistValue(archive, "counter", &value, &defaultZeroInt);

	if (!archive->isSaving()) {
		if (counter < value)
			counter = value;
	}
}

} // End of namespace Gk3
