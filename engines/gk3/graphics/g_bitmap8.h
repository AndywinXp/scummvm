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

#ifndef GK3_GRAPHICS_G_BITMAP8_H
#define GK3_GRAPHICS_G_BITMAP8_H

#include "common/scummsys.h"

#include "gk3/graphics/g_resource.h"

namespace Gk3 {

class GBitmap8 : public GResource {
public:
	explicit GBitmap8(const char *name);
	GBitmap8(void *owner, const char *name);
	~GBitmap8() override;

	const char *getTypeName() override;
	int load() override;
	int unload() override;

	byte *create(int32 width, int32 height);
	int32 getWidth();
	int32 getHeight();
	int32 getPitch();
	uint32 *getPalette(int32 *count);
	byte *lockPixels();
	byte *getPixels();
	bool isLocked() override;
	int unlockPixels();
	byte getPixel(int32 x, int32 y);
	bool tryLoad();
	byte *allocatePixels(int32 width, int32 height);

private:
	void initMembers();
	void readImage(int fileHandle, const char *name);
	void fillRandomBitmap(int fileHandle, const char *name);

	byte *_pixels;
	int32 _width;
	int32 _height;
	int32 _pitch;
	uint32 *_palette;
	int32 _paletteCount;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_BITMAP8_H
