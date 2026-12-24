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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_sprite.h"

namespace Gk3 {

static const size_t kCountedHeaderSize = 8;

static const uint32 kMinMemoryLimitBytes = 0x1000000;
static const uint32 kMaxMemoryLimitBytes = 209715200;

void Gk3Engine::addAllocatedBytes(int32 bytes) {
	_allocatedBytes += bytes;
}

void Gk3Engine::removeAllocatedBytes(int32 bytes) {
	_allocatedBytes -= bytes;
}

void *Gk3Engine::allocateCounted(size_t size) {
	byte *block = (byte *)malloc(size + kCountedHeaderSize);

	while (!block) {
		if (!g_engine || !g_engine->reclaimMemory(1000000))
			error("Out of memory (requested %u bytes).", (uint)size);

		block = (byte *)malloc(size + kCountedHeaderSize);
	}

	WRITE_UINT32(block, (uint32)size);

	if (g_engine)
		g_engine->addAllocatedBytes((int32)size);

	return block + kCountedHeaderSize;
}

void Gk3Engine::freeCounted(void *block) {
	if (!block)
		return;

	byte *start = (byte *)block - kCountedHeaderSize;

	if (g_engine)
		g_engine->removeAllocatedBytes((int32)READ_UINT32(start));

	free(start);
}

void Gk3Engine::setCacheMemoryLimit(uint32 limit) {
	_cacheMemoryLimit = limit;

	if (limit && limit < 1000000)
		_cacheMemoryLimit = 1000000;
}

bool Gk3Engine::enforceMemoryLimit() {
	if (_allocatedBytes > _cacheMemoryLimit && _cacheMemoryLimit)
		return evictResourcesUntil(_cacheMemoryLimit - 1000000);

	return false;
}

void Gk3Engine::unloadResourcesByAge(uint32 firstStamp, uint32 lastStamp) {
	GResourceTable *tables[4];

	tables[0] = _sceneTable;
	tables[1] = _modelTable;
	tables[2] = _animTable;
	tables[3] = _bitmap8Table;

	for (int32 t = 0; t < 4; t++) {
		GResourceTable *table = tables[t];
		for (int32 i = 0; i < table->getCount(); i++) {
			GResource *resource = (GResource *)*table->elementAt(i);
			if (resource && resource->getLockCount() <= 0 && resource->isLoaded()) {
				uint32 stamp = resource->getLastUseFrame();
				if (stamp >= firstStamp && stamp <= lastStamp)
					resource->unload();
			}
		}
	}
}

bool Gk3Engine::reclaimMemory(int32 bytes) {
	return evictResourcesUntil(_allocatedBytes - bytes);
}

bool Gk3Engine::evictResourcesUntil(uint32 targetBytes) {
	GResourceTable *tables[4];
	bool evicted = false;

	tables[0] = _sceneTable;
	tables[1] = _modelTable;
	tables[2] = _animTable;
	tables[3] = _bitmap8Table;

	while (_allocatedBytes > targetBytes) {
		GResource *resource = findLeastRecentlyUsed(tables, 4);
		if (!resource)
			break;

		resource->unload();
		evicted = true;
	}

	return evicted;
}

bool Gk3Engine::setSurfaceMemoryLimit(uint32 limit) {
	_surfaceMemoryLimit = limit;

	if (limit && limit < 1000000)
		_surfaceMemoryLimit = 1000000;

	return enforceSurfaceMemoryLimit();
}

bool Gk3Engine::enforceSurfaceMemoryLimit() {
	if ((uint32)_surfaceMemoryUsed > _surfaceMemoryLimit && _surfaceMemoryLimit)
		return unloadOldestUntil(10 * _surfaceMemoryLimit / 9);

	return false;
}

void Gk3Engine::unloadObjectsUsedBetween(uint32 firstStamp, uint32 lastStamp) {
	for (int32 i = 0; i < _spriteTable->getCount(); i++) {
		GSprite *sprite = (GSprite *)*_spriteTable->elementAt(i);
		if (sprite && (sprite->getFlags() & 2) == 0 && sprite->getLockCount() <= 0 && sprite->isLoaded()) {
			uint32 stamp = sprite->getLastUseFrame();
			if (stamp >= firstStamp && stamp <= lastStamp)
				sprite->unload();
		}
	}

	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GResource *texture = (GResource *)*_textureTable->elementAt(i);
		if (texture && texture->getLockCount() <= 0 && texture->isLoaded()) {
			uint32 stamp = texture->getLastUseFrame();
			if (stamp >= firstStamp && stamp <= lastStamp)
				texture->unload();
		}
	}
}

bool Gk3Engine::unloadOldestUntil(uint32 targetBytes) {
	bool unloaded = false;

	if ((uint32)_surfaceMemoryUsed > targetBytes) {
		do {
			GResource *resource = findOldestUnlocked(_spriteTable, _textureTable);
			if (!resource)
				break;

			resource->unload();
			unloaded = true;
		} while ((uint32)_surfaceMemoryUsed > targetBytes);
	}

	return unloaded;
}

GResource *Gk3Engine::findOldestUnlocked(GResourceTable *sprites, GResourceTable *textures) {
	GResource *oldest = nullptr;
	uint32 oldestAge = 0;

	for (int32 i = 0; i < sprites->getCount(); i++) {
		GSprite *sprite = (GSprite *)*sprites->elementAt(i);
		if (sprite && (sprite->getFlags() & 2) == 0 && sprite->getLockCount() <= 0 && sprite->isLoaded()) {
			uint32 age = _frameCounter - sprite->getLastUseFrame();
			if (age > oldestAge) {
				oldestAge = age;
				oldest = sprite;
			}
		}
	}

	for (int32 i = 0; i < textures->getCount(); i++) {
		GResource *texture = (GResource *)*textures->elementAt(i);
		if (texture && texture->getLockCount() <= 0 && texture->isLoaded()) {
			uint32 age = _frameCounter - texture->getLastUseFrame();
			if (age > oldestAge) {
				oldestAge = age;
				oldest = texture;
			}
		}
	}

	return oldest;
}

GResource *Gk3Engine::findLeastRecentlyUsed(GResourceTable **tables, int32 count) {
	GResource *oldest = nullptr;
	uint32 oldestAge = 0;

	for (int32 t = 0; t < count; t++) {
		GResourceTable *table = tables[t];
		for (int32 i = 0; i < table->getCount(); i++) {
			GResource *resource = (GResource *)*table->elementAt(i);
			if (resource && resource->getLockCount() <= 0 && resource->isLoaded()) {
				uint32 age = _frameCounter - resource->getLastUseFrame();
				if (age > oldestAge) {
					oldestAge = age;
					oldest = resource;
				}
			}
		}
	}

	return oldest;
}

void Gk3Engine::setMemoryLimits(uint32 totalBytes, int percentSurface, int percentSceneCache) {
	uint32 total = totalBytes;

	if (totalBytes >= kMinMemoryLimitBytes) {
		if (totalBytes > 0xC800000)
			total = kMaxMemoryLimitBytes;
	} else {
		total = kMinMemoryLimitBytes;
	}

	double totalValue = (double)total;
	uint32 surfaceBytes = (uint32)(int64)((double)percentSurface * totalValue * (double)0.01f + 0.5);
	uint32 sceneCacheBytes = (uint32)(int64)((double)percentSceneCache * totalValue * (double)0.01f + 0.5);
	int32 cacheBytes = total - sceneCacheBytes - surfaceBytes;

	if (cacheBytes < 0x100000) {
		if (_softwareRenderer) {
			surfaceBytes = total / 3;
			sceneCacheBytes = total / 3;
		} else {
			surfaceBytes = total >> 1;
			sceneCacheBytes = 0;
		}

		cacheBytes = total - sceneCacheBytes - surfaceBytes;
	}

	setCacheMemoryLimit(cacheBytes);
	setSurfaceMemoryLimit(surfaceBytes);
	GSceneSW::setSurfaceCacheLimit(sceneCacheBytes);
}

int Gk3Engine::getBitmap8(const char *name, int loadNow) {
	int32 index;
	GBitmap8 *bitmap = (GBitmap8 *)_bitmap8Table->findByName(name, &index);
	if (!bitmap) {
		bitmap = new GBitmap8(name);

		if (index == -1)
			index = _bitmap8Table->add(bitmap);
		else
			_bitmap8Table->setAtGrow(index, bitmap);
	}

	if (loadNow)
		bitmap->load();

	return makeResourceHandle(bitmap, index);
}

int Gk3Engine::loadBitmap8(const char *name) {
	int32 index;
	GBitmap8 *bitmap = (GBitmap8 *)_bitmap8Table->findByName(name, &index);
	if (bitmap) {
		bitmap->load();
		return makeResourceHandle(bitmap, index);
	}

	bitmap = new GBitmap8(name);
	if (bitmap->tryLoad()) {
		if (index == -1)
			index = _bitmap8Table->add(bitmap);
		else
			_bitmap8Table->setAtGrow(index, bitmap);

		return makeResourceHandle(bitmap, index);
	}

	delete bitmap;
	return 0;
}

int Gk3Engine::createBitmap8(const char *name, int32 width, int32 height) {
	GBitmap8 *bitmap = new GBitmap8(name);

	bitmap->create(width, height);
	bitmap->lock();

	int32 index = _bitmap8Table->add(bitmap);
	return makeResourceHandle(bitmap, index);
}

byte *Gk3Engine::lockBitmap8Pixels(int handle, int32 *pitch) {
	GBitmap8 *bitmap = getBitmap8Object(handle);
	if (!bitmap)
		return nullptr;

	if (pitch)
		*pitch = bitmap->getPitch();

	return bitmap->lockPixels();
}

void Gk3Engine::unlockBitmap8Pixels(int handle) {
	GBitmap8 *bitmap = getBitmap8Object(handle);
	if (!bitmap)
		return;

	bitmap->unlock();
}

Point Gk3Engine::getBitmap8Size(int handle) {
	GBitmap8 *bitmap = getBitmap8Object(handle);
	Point size(0, 0);

	if (bitmap) {
		size.x = bitmap->getWidth();
		size.y = bitmap->getHeight();
	}

	return size;
}

void Gk3Engine::unloadBitmap8IfUnused(int handle) {
	GBitmap8 *bitmap = getBitmap8Object(handle);
	if (!bitmap)
		return;

	if (bitmap->getLockCount() <= 0)
		bitmap->unload();
}

bool Gk3Engine::getBitmap8Name(int handle, char *destination, int32 size) {
	GBitmap8 *bitmap = getBitmap8Object(handle);
	if (!bitmap)
		return false;

	return copyStringTruncating(destination, bitmap->getName(), size, -1);
}

byte Gk3Engine::getBitmap8Pixel(int handle, int32 x, int32 y) {
	GBitmap8 *bitmap = getBitmap8Object(handle);
	if (!bitmap)
		return 0;

	return bitmap->getPixel(x, y);
}

void Gk3Engine::unloadUnusedBitmap8s() {
	for (int32 i = 0; i < _bitmap8Table->getCount(); i++) {
		GResource *resource = (GResource *)*_bitmap8Table->elementAt(i);
		if (resource && resource->getLockCount() <= 0)
			resource->unload();
	}
}

int Gk3Engine::getBitmap8Handle(const char *name, int loadNow) {
	return getBitmap8(name, loadNow);
}

} // End of namespace Gk3
