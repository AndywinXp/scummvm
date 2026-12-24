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

#ifndef GK3_GRAPHICS_SCENE_SW_H
#define GK3_GRAPHICS_SCENE_SW_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/graphics/g_scene.h"

namespace Gk3 {

struct SoftPolygon;

struct GSceneSWSurfaceRecord {
	SoftPolygon *firstPolygon = nullptr;
	uint32 minDepth = 0;
	GSceneSurface *surface = nullptr;
};

struct GSceneSWCacheLevel {
	GSceneSWCacheLevel *next = nullptr;
	GSceneSWCacheLevel *prev = nullptr;
	uint16 *pixels = nullptr;
	uint16 width = 0;
	uint16 height = 0;
};

class DeferredPolygonList : public Common::Array<uint16> {
public:
	uint32 getCapacity() const {
		return _capacity;
	}
};

struct GSceneSWState {
	GSceneSWCacheLevel cacheListHead;
	uint32 surfaceCacheBytes;
	uint32 surfaceCacheLimit;
	int32 bspStackCapacity;
	uint32 polygonSequence;
	DeferredPolygonList *deferredPolygons;

	GSceneSWState();
	~GSceneSWState();
};

class GSceneSW : public GScene {
public:
	GSceneSW(const char *name, const char *lightMapName);
	GSceneSW(void *unused, const char *name);
	~GSceneSW() override;

	int unload() override;
	void resetFields() override;
	void allocateArrays() override;
	void render(int argument) override;
	void drawSkyboxFace(int face, GVertex *vertices, int32 count) override;
	void invalidateTexture(GTexture *texture) override;
	void onSurfaceChanged(uint32 surfaceIndex) override;

	static uint32 setSurfaceCacheLimit(uint32 limit);
	static void allocateBuffers();
	static void shrinkBuffers();
	static void freeBuffers();
	static void flushSurfaceCache();
	static int getSurfaceDetailLevel(const GSceneSurface *surface, uint32 minDepth);
	static void drawDebugText(const char *text, uint16 *pixels, int32 x, int32 y, int32 pitch, uint16 color);
	static int32 getDebugTextWidth(const char *text);

private:
	void submitPolygons(const BspPolygon *polygons, uint32 count);
	void acquireSurfaceCache(uint32 surfaceIndex);
	void buildSurfaceCache(GSceneSWCacheLevel *entry, uint32 surfaceIndex, int level);
	void drawSurfaceLists();
	void drawSkyboxLists();
	void drawDeferredPolygons();

	static void releaseCacheLevel(GSceneSWCacheLevel *level);
	static void evictOldestUntil(uint32 limit);
	static uint32 crtRandom(uint32 *seed);

	GSceneSWSurfaceRecord *_surfaceRecords;
	GSceneSWCacheLevel *_surfaceCache;
	GSceneSWSurfaceRecord _skyboxRecords[24];
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_SCENE_SW_H
