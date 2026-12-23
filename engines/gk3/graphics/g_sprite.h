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

#ifndef GK3_GRAPHICS_G_SPRITE_H
#define GK3_GRAPHICS_G_SPRITE_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/g_resource.h"

namespace Gk3 {

class BlitFx;
class GSurface;
class GTexture;

class GSprite : public GResource {
public:
	explicit GSprite(const char *name);
	GSprite(const char *name, int format);
	GSprite(int dynamicCtor, const char *name);
	~GSprite() override;

	const char *getTypeName() override;
	int load() override;
	int unload() override;
	bool isLocked() override;
	void serializeFields(Persist *persist) override;

	void create(int32 width, int32 height);
	void attachSurface(byte *pixels, int32 width, int32 height, int32 pitch);
	void attachSurface(byte *pixels, int32 width, int32 height, int32 pitch, byte *alphaPlane, int32 alphaPitch);
	void setTransparent(uint8 transparent);
	void setPixelHitTest(bool enabled);
	void setPersistPixels(bool enabled);
	void setVisible(bool visible);
	bool loadIfExists();
	int isTransparent();
	bool hitTest(const Point *point);
	uint32 getPixel(int32 x, int32 y);
	void blit(GSprite *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx);
	void blitTexture(GTexture *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx);
	void stretchBlit(GSprite *source, const Rect *destinationRect, const Rect *sourceRect);
	void fillRect(uint32 color, const Rect *rect, const BlitFx *fx);
	void resize(const Point *size, bool force);
	void *lockBits();
	void *getLockedBits();
	bool hasLockedBits();
	void unlockBits();
	GSurface *getSurface();

	uint32 getFlags() const { return _flags; }

private:
	void initMembers();

	GSurface *_surface;
	uint32 _flags;
	int _format;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_SPRITE_H
