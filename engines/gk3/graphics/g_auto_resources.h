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

#ifndef GK3_GRAPHICS_G_AUTO_RESOURCES_H
#define GK3_GRAPHICS_G_AUTO_RESOURCES_H

#include "common/scummsys.h"

#include "gk3/base/geometry_types.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class GAutoBitmap8 {
public:
	GAutoBitmap8() : _bitmapHandle(0) {}

	void create(int32 width, int32 height);
	void release();

	int getHandle() const { return _bitmapHandle; }

private:
	int _bitmapHandle;
};

class GAutoSprite {
public:
	GAutoSprite();

	static ClassInfo *initClassInfo();
	static void serializeStatics(Persist *archive);

	int assign(int handle);
	void create(const char *name, const Point *size, int flags);
	void create(const char *name, int32 width, int32 height, int flags);
	void release();
	void blitFrom(int sourceHandle, const Point *position, const Rect *sourceRect);
	const Point *getSize();
	bool persist(Persist *archive, const char *name);

	int getHandle() const { return _spriteHandle; }

private:
	int _spriteHandle;
};

class GAutoTexture {
public:
	GAutoTexture() : _textureHandle(0) {}

	int assign(int handle);
	void create(int32 width, int32 height);
	void release();

	int getHandle() const { return _textureHandle; }

private:
	int _textureHandle;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_AUTO_RESOURCES_H
