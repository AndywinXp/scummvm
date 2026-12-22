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
#include "gk3/base/point.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_resource.h"

namespace Gk3 {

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
