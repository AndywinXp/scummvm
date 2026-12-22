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
#include "gk3/graphics/g_auto_texture.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"

namespace Gk3 {

int GAutoTexture::assign(int handle) {
	release();
	_textureHandle = handle;
	return handle;
}

void GAutoTexture::create(int32 width, int32 height) {
	Point oldSize(0, 0);

	if (_textureHandle)
		oldSize = g_engine->getTextureSize(_textureHandle);

	Point size(width, height);

	GSurface::adjustTextureSize(&size);

	if (!_textureHandle)
		oldSize = size;

	if (!_textureHandle || oldSize.x != size.x || oldSize.y != size.y) {
		release();

		if (oldSize.x > 0 && oldSize.y > 0) {
			int &counter = g_engine->getAutoTextureCounter();
			Common::String name = Common::String::format("#%d#", counter);

			counter++;
			_textureHandle = g_engine->createTexture(name.c_str(), size.x, size.y, 1);
		}
	}
}

void GAutoTexture::release() {
	if (_textureHandle) {
		g_engine->unlockTexture(_textureHandle);

		GTexture *texture = g_engine->getTexture(_textureHandle);

		g_engine->getTextureTable()->destroy(texture);
		_textureHandle = 0;
	}
}

} // End of namespace Gk3
