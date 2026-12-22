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

#include "common/debug.h"
#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

int Gk3Engine::getSprite(const char *name, int loadNow, int flags) {
	int32 index;
	GSprite *sprite = (GSprite *)_spriteTable->findByName(name, &index);
	if (!sprite) {
		sprite = new GSprite(name, flags);

		if (index == -1)
			index = _spriteTable->add(sprite);
		else
			_spriteTable->setAtGrow(index, sprite);
	}

	if (loadNow)
		sprite->load();

	return makeResourceHandle(sprite, index);
}

int Gk3Engine::loadSprite(const char *name, int flags) {
	int32 index;
	GSprite *sprite = (GSprite *)_spriteTable->findByName(name, &index);
	if (sprite) {
		sprite->load();
		return makeResourceHandle(sprite, index);
	}

	sprite = new GSprite(name, flags);
	if (sprite->loadIfExists()) {
		if (index == -1)
			index = _spriteTable->add(sprite);
		else
			_spriteTable->setAtGrow(index, sprite);

		return makeResourceHandle(sprite, index);
	}

	delete sprite;
	return 0;
}

int Gk3Engine::createSprite(const char *name, int32 width, int32 height, int flags) {
	GSprite *sprite = new GSprite(name, flags);

	sprite->create(width, height);
	sprite->lock();

	int32 index = _spriteTable->add(sprite);
	return makeResourceHandle(sprite, index);
}

void Gk3Engine::blitSprite(int destination, int source, const Point *position, const Rect *sourceRect, const BlitFx *fx) {
	GSprite *sourceSprite = getSpriteObject(source);
	GSprite *destinationSprite = getSpriteObject(destination);
	if (!sourceSprite || !destinationSprite)
		return;

	destinationSprite->blit(sourceSprite, position, sourceRect, fx);
}

void Gk3Engine::blitTextureToSprite(int spriteHandle, int textureHandle, const Point *position, const Rect *clipRect, const BlitFx *fx) {
	GTexture *texture = getTexture(textureHandle);
	GSprite *sprite = getSpriteObject(spriteHandle);
	if (!texture || !sprite)
		return;

	sprite->blitTexture(texture, position, clipRect, fx);
}

void Gk3Engine::addSpriteRef(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->lock();
}

void Gk3Engine::releaseSpriteRef(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->unlock();
}

void Gk3Engine::reloadSpriteByName(const char *name) {
	GSprite *sprite = (GSprite *)_spriteTable->findByName(name, nullptr);
	if (sprite)
		sprite->unlockAll();
}

const Point *Gk3Engine::getSpriteSize(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return nullptr;

	return sprite->getSurface()->getSize();
}

void Gk3Engine::setSpriteTransparent(int handle, uint8 transparent) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->setTransparent(transparent);
}

void Gk3Engine::setSpritePixelHitTest(int handle, bool enabled) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->setPixelHitTest(enabled);
}

void Gk3Engine::unloadSpriteIfUnused(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	if (sprite->getLockCount() <= 0)
		sprite->unload();
}

bool Gk3Engine::isSpritePixelOpaque(int handle, const Point *point) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return false;

	return sprite->hitTest(point);
}

void *Gk3Engine::lockSpritePixels(int handle, int32 *pitch) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return nullptr;

	if (pitch)
		*pitch = sprite->getSurface()->getPitch();

	return sprite->lockBits();
}

bool Gk3Engine::saveSprite(int handle, const char *name, int unused) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return false;

	return sprite->getSurface()->save(name, 2, 1);
}

void Gk3Engine::resizeSprite(int handle, const Point *size, bool force) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->resize(size, force);
}

void Gk3Engine::unlockSpritePixels(int handle) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->unlockBits();
}

bool Gk3Engine::copySpriteName(int handle, char *destination, int32 size) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return false;

	return copyStringTruncating(destination, sprite->getName(), size, -1);
}

uint32 Gk3Engine::getSpritePixel(int handle, int32 x, int32 y) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return 0;

	return sprite->getPixel(x, y);
}

void Gk3Engine::unloadUnreferencedSprites() {
	for (int32 i = 0; i < _spriteTable->getCount(); i++) {
		GResource *resource = (GResource *)*_spriteTable->elementAt(i);
		if (resource && resource->getLockCount() <= 0)
			resource->unload();
	}
}

void Gk3Engine::reloadSprites() {
	int32 count = _spriteTable->getCount();

	for (int32 i = 0; i < count; i++) {
		GSprite *sprite = (GSprite *)*_spriteTable->elementAt(i);
		if (sprite && (sprite->getFlags() & 2) == 0) {
			int lockCount = sprite->getLockCount();
			if (lockCount <= 0 || (sprite->getFlags() & 4) != 0) {
				sprite->unlockAll();
				sprite->unload();

				for (int j = 0; j < lockCount; j++)
					sprite->lock();
			}
		}
	}
}

void Gk3Engine::fillSpriteRectFactor(int handle, uint32 color, const Rect *rect, float factor) {
	BlitFx fx;

	fx.function = factor != 1.0;
	fx.srcOpacity = factor;
	fillSpriteRect(handle, color, rect, &fx);
}

void Gk3Engine::fillSpriteRect(int handle, uint32 color, const Rect *rect, const BlitFx *fx) {
	GSprite *sprite = getSpriteObject(handle);
	if (!sprite)
		return;

	sprite->fillRect(color, rect, fx);
}

int Gk3Engine::getSpriteHandle(const char *name, int loadNow, int flags) {
	return getSprite(name, loadNow, flags);
}

void Gk3Engine::dumpLoadedObjects() {
	int32 total = 0;

	debug("----------------------------------------------------------");
	debug("Name                                X    Y   Bytes    Type Lock      Age");

	for (int32 i = 0; i < _spriteTable->getCount(); i++) {
		GSprite *sprite = (GSprite *)*_spriteTable->elementAt(i);
		if (sprite && sprite->isLoaded() && (sprite->getFlags() & 2) == 0) {
			int lockFlag = sprite->getLockCount() > 0;
			uint32 age = _frameCounter - sprite->getLastUseFrame();

			sprite->touch();

			const Point *size = sprite->getSurface()->getSize();
			int32 bytes = 2 * size->y * size->x;

			debug("%s", Common::String::format("%-32s %4d %4d %7d sprite %4d %8d", sprite->getName(), size->x, size->y, bytes, lockFlag, (int)age).c_str());
			total += bytes;
		}
	}

	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture && texture->isLoaded()) {
			int lockFlag = texture->getLockCount() > 0;
			uint32 age = _frameCounter - texture->getLastUseFrame();
			GSurface *surface = texture->getSurface(0);
			if (surface) {
				const Point *size = surface->getSize();
				int32 bytes = 2 * size->y * size->x;

				debug("%s", Common::String::format("%-32s %4d %4d %7d texture %4d %8d", texture->getName(), size->x, size->y, bytes, lockFlag, (int)age).c_str());
				total += bytes;
			}
		}
	}

	debug("                                             Total");
	debug("%s", Common::String::format("                                          %8d", total).c_str());
	debug("----------------------------------------------------------");
}

} // End of namespace Gk3
