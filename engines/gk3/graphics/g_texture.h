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

#ifndef GK3_GRAPHICS_G_TEXTURE_H
#define GK3_GRAPHICS_G_TEXTURE_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/g_resource.h"

namespace Gk3 {

class BlitFx;
class GSprite;
class GSurface;
class HwTexture;
class MulReader;

class GTexture : public GResource {
public:
	explicit GTexture(const char *name);
	GTexture(const char *name, int format, int quality);
	GTexture(void *unused, const char *name);
	~GTexture() override;

	const char *getTypeName() override;
	int load() override;
	int unload() override;
	bool isLocked() override;
	void serializeFields(Persist *persist) override;

	void init();
	void create(const Point *size, bool canMip);
	Point *getMipSize(Point *size, int level);
	int32 getMipPitch(int level);
	void copyFrom(GTexture *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx);
	void copyFromSprite(GSprite *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx);
	void markDirty();
	void *lockMipBits(int level);
	void unlockMipBits(int level);
	GSurface *getSurface(int index);
	HwTexture *getDeviceTexture(int index);
	void buildMipChain();
	void allocSurfaces(int count);
	void loadBitmap(int file, const char *name);
	void loadMul(int handle, const char *name);
	void loadMulImages(MulReader *reader, const char *name);
	void syncDeviceFlag();
	void allocMipBuffers();
	int32 computeMipLevels();
	void buildMipLevel(int level);

	uint32 getFlags() const { return _flags; }
	int getMipLevelCount() const { return _mipLevelCount; }
	void addFlags(uint32 flags) { _flags |= flags; }
	int getSurfaceCount() const { return _surfaceCount; }

private:
	GSurface **_surfaces;
	HwTexture **_deviceTextures;
	uint32 _flags;
	int _surfaceCount;
	int _format;
	int _quality;
	int _mipLevelCount;
	uint32 _dirtyMipMask;
	uint16 *_mipBuffer;
	uint16 *_mipBits[4];
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_TEXTURE_H
