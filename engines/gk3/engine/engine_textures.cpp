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
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

int Gk3Engine::loadTexture(const char *name, int loadNow, int format, int quality) {
	int32 index;
	GTexture *texture = (GTexture *)_textureTable->findByName(name, &index);
	if (!texture) {
		texture = new GTexture(name, format, quality);

		if (index == -1)
			index = _textureTable->add(texture);
		else
			_textureTable->setAtGrow(index, texture);
	}

	if (loadNow)
		texture->load();

	return makeResourceHandle(texture, index);
}

int Gk3Engine::createTexture(const char *name, int32 width, int32 height, int format) {
	GTexture *texture = new GTexture(name, format, 2);
	Point size(width, height);

	texture->create(&size, true);
	texture->lock();

	int32 index = _textureTable->add(texture);
	return makeResourceHandle(texture, index);
}

void Gk3Engine::unloadTexture(int handle) {
	GTexture *texture = getTexture(handle);
	if (!texture)
		return;

	if (texture->getLockCount() <= 0)
		texture->unload();
}

int Gk3Engine::lockTexture(int handle) {
	GTexture *texture = getTexture(handle);
	if (!texture)
		return 0;

	return texture->lock();
}

int Gk3Engine::unlockTexture(int handle) {
	GTexture *texture = getTexture(handle);
	if (!texture)
		return 0;

	return texture->unlock();
}

Point Gk3Engine::getTextureSize(int handle) {
	GTexture *texture = getTexture(handle);
	Point size(0, 0);

	if (texture) {
		GSurface *surface = texture->getSurface(0);
		if (surface)
			size = *surface->getSize();
	}

	return size;
}

void Gk3Engine::unloadAllTextures() {
	for (int32 i = 0; i < _textureTable->getCount(); i++) {
		GResource *resource = (GResource *)*_textureTable->elementAt(i);
		if (resource && resource->getLockCount() <= 0)
			resource->unload();
	}
}

void Gk3Engine::reloadTextures() {
	int32 count = _textureTable->getCount();

	for (int32 i = 0; i < count; i++) {
		GTexture *texture = (GTexture *)*_textureTable->elementAt(i);
		if (texture) {
			int lockCount = texture->getLockCount();
			if (lockCount <= 0 || (texture->getFlags() & 4) != 0) {
				texture->unlockAll();
				texture->unload();

				for (int j = 0; j < lockCount; j++)
					texture->lock();
			}
		}
	}
}

void Gk3Engine::copyTexture(int destination, int source, const Point *position, const Rect *clipRect, const BlitFx *fx) {
	GTexture *sourceTexture = getTexture(source);
	GTexture *destinationTexture = getTexture(destination);
	if (!sourceTexture || !destinationTexture)
		return;

	destinationTexture->copyFrom(sourceTexture, position, clipRect, fx);
}

int Gk3Engine::loadTextureHandle(const char *name, int loadNow, int format) {
	return loadTexture(name, loadNow, format, 2);
}

} // End of namespace Gk3
