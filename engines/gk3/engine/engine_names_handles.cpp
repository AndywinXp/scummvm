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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

const char *Gk3Engine::objectNameOrEmpty(const GResource *object) {
	if (object)
		return object->getName();

	return "";
}

const char *Gk3Engine::textureToName(void *texture) {
	return objectNameOrEmpty(static_cast<GTexture *>(texture));
}

bool Gk3Engine::textureFromName(const char *name, void **texture) {
	if (*name == '\0') {
		*texture = nullptr;
		return true;
	}

	int handle = g_engine->loadTextureHandle(name, 0, 1);

	*texture = g_engine->getTexture(handle);
	return *texture != nullptr;
}

const char *Gk3Engine::spriteHandleToName(int handle) {
	if (handle == 0)
		return "";

	GSprite *sprite = g_engine->getSpriteObject(handle);
	if (!sprite) {
		warning("Gk3Engine::spriteHandleToName(): handle %d has no sprite", handle);
		return "";
	}

	return sprite->getName();
}

bool Gk3Engine::spriteHandleFromName(const char *name, int *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->getSpriteHandle(name, 0, 0);
	return *handle != 0;
}

const char *Gk3Engine::textureHandleToName(int handle) {
	if (handle == 0)
		return "";

	GTexture *texture = g_engine->getTexture(handle);
	if (!texture) {
		warning("Gk3Engine::textureHandleToName(): handle %d has no texture", handle);
		return "";
	}

	return texture->getName();
}

bool Gk3Engine::textureHandleFromName(const char *name, int *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->loadTextureHandle(name, 0, 1);
	return *handle != 0;
}

const char *Gk3Engine::bitmap8HandleToName(int handle) {
	if (handle == 0)
		return "";

	GBitmap8 *bitmap = g_engine->getBitmap8Object(handle);
	if (!bitmap) {
		warning("Gk3Engine::bitmap8HandleToName(): handle %d has no bitmap", handle);
		return "";
	}

	return bitmap->getName();
}

bool Gk3Engine::bitmap8HandleFromName(const char *name, int *handle) {
	if (*name == '\0') {
		*handle = 0;
		return true;
	}

	*handle = g_engine->getBitmap8Handle(name, 0);
	return *handle != 0;
}

} // End of namespace Gk3
