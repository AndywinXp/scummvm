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

#include "common/debug.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/engine/render_options.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/graphics/model_support.h"
#include "gk3/graphics/scene_sw.h"
#include "gk3/graphics/soft_raster.h"
#include "gk3/graphics/texture.h"

namespace Gk3 {

struct DebugGlyph {
	char code;
	const char *rows[7];
};

static const DebugGlyph kDebugFontGlyphs[11] = {
	{ '0', { " XXX ", "X   X", "X   X", "X   X", "X   X", "X   X", " XXX " } },
	{ '1', { " X ", "XX ", " X ", " X ", " X ", " X ", "XXX" } },
	{ '2', { " XXX ", "X   X", "    X", "   X ", "  X  ", " X   ", "XXXXX" } },
	{ '3', { " XXX ", "X   X", "    X", "   X ", "    X", "X   X", " XXX " } },
	{ '4', { "X   X", "X   X", "X   X", "XXXXX", "    X", "    X", "    X" } },
	{ '5', { "XXXXX", "X    ", "XXXX ", "    X", "    X", "X   X", " XXX " } },
	{ '6', { " XXX ", "X    ", "XXXX ", "X   X", "X   X", "X   X", " XXX " } },
	{ '7', { "XXXXX", "    X", "   X ", "  X  ", "  X  ", " X   ", " X   " } },
	{ '8', { " XXX ", "X   X", "X   X", " XXX ", "X   X", "X   X", " XXX " } },
	{ '9', { " XXX ", "X   X", "X   X", " XXXX", "    X", "X   X", " XXX " } },
	{ 'x', { "     ", "X   X", " X X ", "  X  ", " X X ", "X   X", "     " } }
};

static const float kSideTolerance = -0.001f;

GSceneSWState::GSceneSWState() : surfaceCacheBytes(0), surfaceCacheLimit(0x800000), bspStackCapacity(400), polygonSequence(0), deferredPolygons(nullptr) {
	cacheListHead.next = &cacheListHead;
	cacheListHead.prev = &cacheListHead;
	cacheListHead.pixels = nullptr;
	cacheListHead.width = 0;
	cacheListHead.height = 0;
}

GSceneSWState::~GSceneSWState() {
	delete deferredPolygons;
}

GSceneSW::GSceneSW(const char *name, const char *lightMapName) : GScene(name, lightMapName) {
	GSceneSW::resetFields();
}

GSceneSW::GSceneSW(void *unused, const char *name) : GScene(unused, name) {
	GSceneSW::resetFields();
}

GSceneSW::~GSceneSW() {
	GSceneSW::unload();
}

uint32 GSceneSW::setSurfaceCacheLimit(uint32 limit) {
	GSceneSWState *state = g_engine->getSceneSWState();
	uint32 result = state->surfaceCacheLimit;

	if (state->surfaceCacheLimit != limit) {
		state->surfaceCacheLimit = limit;

		if (state->cacheListHead.prev != &state->cacheListHead) {
			evictOldestUntil(limit);
			result = state->surfaceCacheBytes;
		}
	}

	return result;
}

void GSceneSW::allocateBuffers() {
	GSceneSWState *state = g_engine->getSceneSWState();

	Gk3Engine::reserveScanBuffers(2500, 1500, 2000, 1000);

	if (!state->deferredPolygons)
		state->deferredPolygons = new DeferredPolygonList();

	state->deferredPolygons->reserve(500);
}

void GSceneSW::shrinkBuffers() {
	GSceneSWState *state = g_engine->getSceneSWState();

	Gk3Engine::resizeScanBuffers(2500, 1500, 2000, 1000);

	if (!state->deferredPolygons || state->deferredPolygons->getCapacity() != 500) {
		DeferredPolygonList *rebuilt = new DeferredPolygonList();

		rebuilt->reserve(500);

		if (state->deferredPolygons) {
			for (uint32 i = 0; i < state->deferredPolygons->size(); i++)
				rebuilt->push_back((*state->deferredPolygons)[i]);

			delete state->deferredPolygons;
		}

		state->deferredPolygons = rebuilt;
	}
}

void GSceneSW::freeBuffers() {
	GSceneSWState *state = g_engine->getSceneSWState();

	Gk3Engine::freeScanBuffers();
	delete state->deferredPolygons;
	state->deferredPolygons = nullptr;
}

void GSceneSW::resetFields() {
	GScene::resetFields();
	_surfaceRecords = nullptr;
	_surfaceCache = nullptr;
}

int GSceneSW::unload() {
	flushSurfaceCache();
	delete[] _surfaceRecords;
	delete[] _surfaceCache;
	_surfaceRecords = nullptr;
	_surfaceCache = nullptr;
	return GScene::unload();
}

void GSceneSW::allocateArrays() {
	GScene::allocateArrays();
	_surfaceRecords = new GSceneSWSurfaceRecord[_surfaceCount];
	_surfaceCache = new GSceneSWCacheLevel[_surfaceCount * 4];
	memset((void *)_surfaceRecords, 0, _surfaceCount * sizeof(GSceneSWSurfaceRecord));
	memset((void *)_surfaceCache, 0, _surfaceCount * 4 * sizeof(GSceneSWCacheLevel));
}

void GSceneSW::render(int argument) {
	SoftRasterState *rasterState = g_engine->getRasterState();
	GSceneSWState *state = g_engine->getSceneSWState();

	touch();

	ModelDrawState *drawState = g_engine->getModelDrawState();

	drawState->modelLightColor.x = 1.0f;
	drawState->modelLightColor.y = 1.0f;
	drawState->modelLightColor.z = 1.0f;
	rasterState->statSurfacesBuilt = 0;

	if (!state->deferredPolygons)
		state->deferredPolygons = new DeferredPolygonList();

	state->deferredPolygons->resize(0);
	state->polygonSequence = 0;
	Gk3Engine::beginScanFrame();

	if (!rasterState->curSceneShadeMode) {
		g_engine->lockSoftwareBuffers();
		Gk3Engine::resolveVisibleSpans();
		g_engine->unlockSoftwareBuffers();
		return;
	}

	for (int32 i = 0; i < _surfaceCount; i++) {
		_surfaceRecords[i].surface = &_surfaces[i];
		_surfaceRecords[i].minDepth = 0xFFFFFFFF;
		_surfaceRecords[i].firstPolygon = nullptr;
	}

	for (int i = 0; i < 24; i++) {
		_skyboxRecords[i].surface = nullptr;
		_skyboxRecords[i].firstPolygon = nullptr;
	}

	rasterState->sceneEyePos = *g_engine->getCameraPosition();
	drawState->viewMatrix.transformPoints(&_viewVertices[0].x, &_vertices[0].x, _vertexCount, 12);

	Common::Array<BspWalkEntry> stack;

	stack.resize(state->bspStackCapacity);

	if (_rootNode != 0xFFFF) {
		stack[0] = BspWalkEntry(0, (uint16)_rootNode, 0x3F);

		int top = 1;

		do {
			top--;

			BspWalkEntry entry = stack[top];
			uint32 clipFlags = entry.clipFlags;
			uint16 node = entry.node;
			const BspNode *bspNode = &_nodes[node];
			const Plane *plane = &_planes[bspNode->plane];

			if (entry.kind == 1) {
				submitPolygons(&_polygons[bspNode->frontPolygonStart], bspNode->frontPolygonCount);
			} else if (entry.kind == 2) {
				submitPolygons(&_polygons[bspNode->backPolygonStart], bspNode->backPolygonCount);
			} else {
				int32 depth = top;

				while (true) {
					float distance = rasterState->sceneEyePos.z * plane->normal.z + rasterState->sceneEyePos.y * plane->normal.y + rasterState->sceneEyePos.x * plane->normal.x + plane->distance;
					int side;

					if (distance >= kSideTolerance)
						side = distance > -kSideTolerance;
					else
						side = -1;

					if (clipFlags) {
						const BspNodeInfo *info = &_nodeInfo[node];
						Vec3 center;

						drawState->viewMatrix.transformPoints(&center.x, &info->center.x, 1, 12);
						clipFlags = Gk3Engine::getSphereClipFlags(&center, info->radius, clipFlags);
						if (clipFlags == 255)
							break;
					}

					if (depth + 2 >= state->bspStackCapacity) {
						int32 oldCapacity = state->bspStackCapacity;

						state->bspStackCapacity = oldCapacity / 2 + oldCapacity;
						debug(1, "Reallocating BSP walk stack from %d to %d.", oldCapacity, state->bspStackCapacity);
						stack.resize(state->bspStackCapacity);
					}

					if (side <= 0) {
						if (bspNode->frontChild != 0xFFFF) {
							stack[depth] = BspWalkEntry(0, bspNode->frontChild, clipFlags);
							depth++;
						}

						if (bspNode->backPolygonStart != 0xFFFF) {
							stack[depth] = BspWalkEntry(2, node, clipFlags);
							depth++;
						}

						node = bspNode->backChild;
					} else {
						if (bspNode->backChild != 0xFFFF) {
							stack[depth] = BspWalkEntry(0, bspNode->backChild, clipFlags);
							depth++;
						}

						if (bspNode->frontPolygonStart != 0xFFFF) {
							stack[depth] = BspWalkEntry(1, node, clipFlags);
							depth++;
						}

						node = bspNode->frontChild;
					}

					if (node == 0xFFFF)
						break;

					bspNode = &_nodes[node];
					plane = &_planes[bspNode->plane];
				}

				top = depth;
			}
		} while (top != 0);
	}

	drawSkybox();
	g_engine->lockSoftwareBuffers();
	Gk3Engine::resolveVisibleSpans();
	drawSurfaceLists();
	drawSkyboxLists();
	drawDeferredPolygons();
	g_engine->unlockSoftwareBuffers();
}

void GSceneSW::submitPolygons(const BspPolygon *polygons, uint32 count) {
	SoftRasterState *rasterState = g_engine->getRasterState();
	GSceneSWState *state = g_engine->getSceneSWState();
	const BspPolygon *end = polygons + count;
	for (const BspPolygon *polygon = polygons; polygon < end; polygon++) {
		GSceneSurface *surface = &_surfaces[polygon->surface];
		if (!_modelVis[surface->modelIndex])
			continue;

		GSurface *textureSurface = surface->texture->getSurface(0);
		if (((textureSurface->getFlags() & GSurface::kFlagTransparent) != 0 || (surface->flags & 0x40) != 0) && (g_engine->getEngineFlags() & 0x1D00000) == 0) {
			state->deferredPolygons->push_back((uint16)(polygon - _polygons));
			continue;
		}

		rasterState->statTrianglesSubmitted += polygon->vertexCount - 2;

		int32 clipFlags = Gk3Engine::getClipFlagsIndexed(_viewVertices, &_polygonVertexIndices[polygon->firstIndex], polygon->vertexCount);
		if (clipFlags == 255)
			continue;

		int32 vertexCount = polygon->vertexCount;
		GVertex *vertices = Gk3Engine::allocScanVertices(vertexCount + 6);
		if (!vertices)
			return;

		const uint16 *vertexIndices = &_polygonVertexIndices[polygon->firstIndex];
		const uint16 *uvIndices = &_polygonUvIndices[polygon->firstIndex];

		for (int32 i = 0; i < vertexCount; i++) {
			const Vec3 *source = &_viewVertices[vertexIndices[i]];

			vertices[i].x = source->x;
			vertices[i].y = source->y;
			vertices[i].z = source->z;
			vertices[i].u = _uvs[uvIndices[i]].x;
			vertices[i].v = _uvs[uvIndices[i]].y;
		}

		if (clipFlags) {
			vertexCount = Gk3Engine::clipPolygon(vertices, vertexCount, (uint32)clipFlags, 1);
			if (vertexCount < 3)
				continue;
		}

		float minimumDepth = 2147483600.0f;

		rasterState->statTrianglesDrawn += vertexCount - 2;

		for (int32 i = 0; i < vertexCount; i++) {
			if (vertices[i].z < minimumDepth)
				minimumDepth = vertices[i].z;
		}

		Gk3Engine::projectVertices(vertices, vertexCount);

		uint32 depth = (uint32)(int64)minimumDepth;
		GSceneSWSurfaceRecord *record = &_surfaceRecords[polygon->surface];
		if (depth < record->minDepth)
			record->minDepth = depth;

		Gk3Engine::addScanPolygon(vertexCount, record, state->polygonSequence);
		state->polygonSequence++;
	}
}

void GSceneSW::drawSkyboxFace(int face, GVertex *vertices, int32 count) {
	SoftRasterState *rasterState = g_engine->getRasterState();
	GSceneSWState *state = g_engine->getSceneSWState();
	int32 clippedCount = count;
	int outcodeOr = 0;
	int outcodeAnd = 255;

	rasterState->statTrianglesSubmitted += count - 2;

	if (count <= 0)
		return;

	for (int i = 0; i < count; i++) {
		float negatedZ = -vertices[i].z;
		int outcode = 0;

		if (vertices[i].z < vertices[i].x)
			outcode = 2;

		if (vertices[i].x < negatedZ)
			outcode |= 1;

		if (vertices[i].z < vertices[i].y)
			outcode |= 4;

		if (vertices[i].y < negatedZ)
			outcode |= 8;

		outcodeOr |= outcode;
		outcodeAnd &= outcode;
	}

	if (outcodeAnd)
		return;

	if (outcodeOr) {
		clippedCount = Gk3Engine::clipPolygon(vertices, clippedCount, (uint32)outcodeOr, 1);
		if (clippedCount < 3)
			return;
	}

	rasterState->statTrianglesDrawn += clippedCount - 2;

	GVertex *scanVertices = Gk3Engine::allocScanVertices(clippedCount);
	if (!scanVertices)
		return;

	memcpy(scanVertices, vertices, clippedCount * sizeof(GVertex));

	for (int i = 0; i < clippedCount; i++) {
		float inverseDepth = (float)(1.0 / scanVertices[i].z);

		scanVertices[i].rhw = inverseDepth;
		scanVertices[i].x = inverseDepth * scanVertices[i].x * rasterState->projHalfWidth + rasterState->projCenterX;
		scanVertices[i].y = rasterState->projCenterY - inverseDepth * scanVertices[i].y * rasterState->projHalfHeight;
		scanVertices[i].z = 65535.0f;
	}

	Gk3Engine::addScanPolygon(clippedCount, &_skyboxRecords[face], state->polygonSequence);
	state->polygonSequence++;
}

int GSceneSW::getSurfaceDetailLevel(const GSceneSurface *surface, uint32 minDepth) {
	uint32 detailDistance = surface->detailDistance;
	int result;

	if (minDepth >= detailDistance) {
		if (minDepth >= 2 * detailDistance)
			result = 3 - (minDepth < 4 * detailDistance);
		else
			result = 1;
	} else {
		result = 0;
	}

	int surfaceQuality = g_engine->getRenderOptions()->getSurfaceQuality();
	if (surfaceQuality == 0) {
		if ((surface->flags & 2) != 0) {
			if (result < 3)
				return 3;
		} else if ((surface->flags & 1) == 0 && result < 2) {
			return 2;
		}
	} else if (surfaceQuality == 1) {
		if ((surface->flags & 2) != 0) {
			if (result < 2)
				return 2;
		} else if ((surface->flags & 1) == 0 && result < 1) {
			return 1;
		}
	} else if (surfaceQuality == 2) {
		if ((surface->flags & 2) != 0 && result < 1)
			return 1;
	}

	return result;
}

void GSceneSW::releaseCacheLevel(GSceneSWCacheLevel *level) {
	delete[] level->pixels;
	level->pixels = nullptr;
	g_engine->getSceneSWState()->surfaceCacheBytes -= 2 * level->width * level->height;
	level->next->prev = level->prev;
	level->prev->next = level->next;
}

void GSceneSW::evictOldestUntil(uint32 limit) {
	GSceneSWState *state = g_engine->getSceneSWState();
	GSceneSWCacheLevel *oldest = state->cacheListHead.prev;
	while (oldest != &state->cacheListHead) {
		if (state->surfaceCacheBytes <= limit)
			break;

		releaseCacheLevel(oldest);
		oldest = state->cacheListHead.prev;
	}
}

void GSceneSW::acquireSurfaceCache(uint32 surfaceIndex) {
	SoftRasterState *rasterState = g_engine->getRasterState();
	GSceneSWState *state = g_engine->getSceneSWState();
	GSceneSurface *surface = &_surfaces[surfaceIndex];
	int level = getSurfaceDetailLevel(surface, _surfaceRecords[surfaceIndex].minDepth);
	uint32 area = surface->lightMapWidth * surface->lightMapHeight;
	int minimumLevel = 0;

	while (area > 0x40000) {
		area >>= 2;
		minimumLevel++;
	}

	if (level < minimumLevel)
		level = minimumLevel;

	uint32 entryIndex = level + 4 * surfaceIndex;
	GSceneSWCacheLevel *entry = &_surfaceCache[entryIndex];
	bool needsInsert = true;

	if (!entry->pixels) {
		bool found = false;

		while (level > 0 && _surfaceCache[entryIndex - 1].pixels && (g_engine->getEngineFlags() & 0x800000) == 0) {
			GSceneSWCacheLevel *finer = &_surfaceCache[entryIndex - 1];

			entry->width = finer->width >> 1;
			entry->height = finer->height >> 1;
			if (entry->width != 0 && entry->height != 0) {
				entry->pixels = new uint16[entry->width * entry->height];

				Point destinationSize(entry->width, entry->height);
				Point sourceSize(finer->width, finer->height);

				Gk3Engine::halveImage16(entry->pixels, &destinationSize, 2 * entry->width, finer->pixels, &sourceSize, 2 * finer->width, (g_engine->getDisplayFlags() & 0x10) != 0 ? 3 : 0);
				needsInsert = false;
				break;
			}

			entryIndex--;
			level--;
			entry = &_surfaceCache[entryIndex];
			if (entry->pixels) {
				found = true;
				break;
			}
		}

		if (found) {
			entry->next->prev = entry->prev;
			entry->prev->next = entry->next;
			entry->next = state->cacheListHead.next;
			entry->prev = &state->cacheListHead;
			state->cacheListHead.next->prev = entry;
			state->cacheListHead.next = entry;
		} else {
			if (needsInsert)
				buildSurfaceCache(entry, surfaceIndex, level);

			state->surfaceCacheBytes += 2 * entry->width * entry->height;
			if (state->surfaceCacheBytes > state->surfaceCacheLimit)
				evictOldestUntil(state->surfaceCacheLimit);

			entry->prev = &state->cacheListHead;
			entry->next = state->cacheListHead.next;
			state->cacheListHead.next->prev = entry;
			state->cacheListHead.next = entry;
			rasterState->statSurfacesBuilt++;
		}
	} else {
		entry->next->prev = entry->prev;
		entry->prev->next = entry->next;
		entry->next = state->cacheListHead.next;
		entry->prev = &state->cacheListHead;
		state->cacheListHead.next->prev = entry;
		state->cacheListHead.next = entry;
	}

	rasterState->softTextureBits = entry->pixels;
	rasterState->softTextureWidth = entry->width;
	rasterState->softTextureHeight = entry->height;
}

uint32 GSceneSW::crtRandom(uint32 *seed) {
	*seed = *seed * 214013 + 2531011;
	return (*seed >> 16) & 0x7FFF;
}

void GSceneSW::buildSurfaceCache(GSceneSWCacheLevel *entry, uint32 surfaceIndex, int level) {
	SoftRasterState *rasterState = g_engine->getRasterState();
	GSceneSurface *surface = &_surfaces[surfaceIndex];

	entry->width = surface->lightMapWidth >> level;
	entry->height = surface->lightMapHeight >> level;

	if (!entry->width)
		entry->width = 1;

	if (!entry->height)
		entry->height = 1;

	entry->pixels = new uint16[entry->width * entry->height];

	GSurface *lightMap = nullptr;
	Vec2 uvOrigin;

	uvOrigin.x = -surface->lightMapU0;
	uvOrigin.y = -surface->lightMapV0;

	if (_lightMapSet)
		lightMap = _lightMapSet->getSurface(surfaceIndex);

	uint32 flags = g_engine->getEngineFlags();
	if ((flags & 0x1000000) != 0) {
		GSurface *textureSurface = surface->texture->getSurface(0);
		GTexture *debugTexture = g_engine->getTexMgrDebugTexture(textureSurface->getWidth(), textureSurface->getHeight());

		Gk3Engine::resampleTextureMipUnlit(entry, debugTexture, 0);
	} else if (lightMap && (flags & 0x100000) != 0) {
		Gk3Engine::resampleSurfaceUnlit(entry, lightMap);
	} else if ((flags & 0x400000) != 0) {
		uint32 seed = level + surfaceIndex;
		uint32 red = crtRandom(&seed) & 0xFF;
		uint32 green = crtRandom(&seed) & 0xFF;
		uint32 blue = crtRandom(&seed) & 0xFF;

		Gk3Engine::bakeCacheLevelSolidLight(entry, surface->texture, level, &uvOrigin, (red << 16) | (green << 8) | blue);
	} else if (_lightMapSet && rasterState->curSceneShadeMode == 4 && (surface->flags & 8) == 0) {
		if ((lightMap->getFlags() & GSurface::kFlagSolid) != 0)
			Gk3Engine::bakeCacheLevelSolidLight(entry, surface->texture, level, &uvOrigin, lightMap->getSolidColor());
		else
			Gk3Engine::bakeCacheLevelLightmapped(entry, lightMap, surface->texture, level, &uvOrigin);
	} else {
		Gk3Engine::bakeCacheLevelUnlit(entry, surface->texture, level, &uvOrigin);
	}

	if ((g_engine->getEngineFlags() & 0x800000) != 0) {
		Common::String label = Common::String::format("%dx%d", entry->width, entry->height);
		if (entry->width >= 6 * label.size() && entry->height >= 8) {
			int32 x = (entry->width - getDebugTextWidth(label.c_str())) / 2;
			int32 y = (int32)((uint32)(entry->height - 7) / 2);

			drawDebugText(label.c_str(), entry->pixels, x + 1, y + 1, entry->width, 0);
			drawDebugText(label.c_str(), entry->pixels, x, y, entry->width, 0xFFFF);
		}
	}
}

void GSceneSW::drawDebugText(const char *text, uint16 *pixels, int32 x, int32 y, int32 pitch, uint16 color) {
	uint16 *destination = &pixels[x + pitch * y];

	for (; *text; text++) {
		int glyph = 0;
		while (glyph < 11 && kDebugFontGlyphs[glyph].code != *text)
			glyph++;

		if (glyph >= 11)
			continue;

		int32 width = (int32)strlen(kDebugFontGlyphs[glyph].rows[0]);

		for (int row = 0; row < 7; row++) {
			for (int32 column = 0; column < width; column++) {
				if (kDebugFontGlyphs[glyph].rows[row][column] != ' ')
					destination[row * pitch + column] = color;
			}
		}

		destination += width + 1;
	}
}

int32 GSceneSW::getDebugTextWidth(const char *text) {
	int32 result = 0;

	for (; *text; text++) {
		int glyph = 0;
		while (glyph < 11 && kDebugFontGlyphs[glyph].code != *text)
			glyph++;

		if (glyph < 11)
			result += (int32)strlen(kDebugFontGlyphs[glyph].rows[0]) + 1;
	}

	return result;
}

void GSceneSW::drawSurfaceLists() {
	for (int32 i = 0; i < _surfaceCount; i++) {
		if (_surfaceRecords[i].firstPolygon) {
			acquireSurfaceCache((uint32)i);
			Gk3Engine::drawSurfacePolygons(_surfaceRecords[i].firstPolygon);
		}
	}
}

void GSceneSW::drawSkyboxLists() {
	SoftRasterState *rasterState = g_engine->getRasterState();
	int level = 2 - g_engine->getRenderOptions()->getSurfaceQuality();

	for (int i = 0; i < 24; i++) {
		if (!_skyboxRecords[i].firstPolygon)
			continue;

		GTexture *texture = _skybox[i];
		Point size;

		texture->getMipSize(&size, level);
		rasterState->softTextureWidth = size.x;
		rasterState->softTextureHeight = size.y;
		rasterState->softTextureBits = (const uint16 *)texture->lockMipBits(level);
		Gk3Engine::drawSurfacePolygons(_skyboxRecords[i].firstPolygon);
		texture->unlockMipBits(level);
	}
}

void GSceneSW::drawDeferredPolygons() {
	SoftRasterState *rasterState = g_engine->getRasterState();
	ModelDrawState *drawState = g_engine->getModelDrawState();
	GSceneSWState *state = g_engine->getSceneSWState();

	if (!state->deferredPolygons)
		return;

	for (uint32 i = 0; i < state->deferredPolygons->size(); i++) {
		const BspPolygon *polygon = &_polygons[(*state->deferredPolygons)[i]];
		int32 first = polygon->firstIndex;
		const GSceneSurface *surface = &_surfaces[polygon->surface];
		GSurface *lightMap = nullptr;

		if (_lightMapSet)
			lightMap = _lightMapSet->getSurface(polygon->surface);

		bool translucent = (surface->flags & 0x40) != 0;

		drawState->currentTexture = surface->texture;

		uint32 faceColor;

		if (lightMap && rasterState->curSceneShadeMode == 4) {
			uint32 pixel = lightMap->getPixel(lightMap->getWidth() / 2, lightMap->getHeight() / 2);

			faceColor = 0xFF000000 | ((pixel & 0xFF) << 16) | (pixel & 0xFF00) | ((pixel >> 16) & 0xFF);
		} else {
			faceColor = 0xFFFFFFFF;
		}

		GVertex vertices[3];
		const uint16 faces[3] = { 0, 1, 2 };

		memset((void *)vertices, 0, sizeof(vertices));
		vertices[0].color = faceColor;
		vertices[1].color = faceColor;
		vertices[2].color = faceColor;
		vertices[0].x = _viewVertices[_polygonVertexIndices[first]].x;
		vertices[0].y = _viewVertices[_polygonVertexIndices[first]].y;
		vertices[0].z = _viewVertices[_polygonVertexIndices[first]].z;
		vertices[0].u = _uvs[_polygonUvIndices[first]].x;
		vertices[0].v = _uvs[_polygonUvIndices[first]].y;

		for (int32 k = 0; k < polygon->vertexCount - 2; k++) {
			const Vec3 *second = &_viewVertices[_polygonVertexIndices[first + 1 + k]];
			const Vec3 *third = &_viewVertices[_polygonVertexIndices[first + 2 + k]];
			const Vec2 *secondUv = &_uvs[_polygonUvIndices[first + 1 + k]];
			const Vec2 *thirdUv = &_uvs[_polygonUvIndices[first + 2 + k]];

			vertices[1].x = second->x;
			vertices[1].y = second->y;
			vertices[1].z = second->z;
			vertices[1].u = secondUv->x;
			vertices[1].v = secondUv->y;
			vertices[2].x = third->x;
			vertices[2].y = third->y;
			vertices[2].z = third->z;
			vertices[2].u = thirdUv->x;
			vertices[2].v = thirdUv->y;
			Gk3Engine::drawPerspectiveTriangles(vertices, 3, faces, 1, 0x3F, &faceColor, translucent);
		}
	}
}

void GSceneSW::invalidateTexture(GTexture *texture) {
	touch();

	for (int32 i = 0; i < _surfaceCount; i++) {
		if (_surfaces[i].texture != texture)
			continue;

		for (int level = 0; level < 4; level++) {
			GSceneSWCacheLevel *entry = &_surfaceCache[i * 4 + level];
			if (entry->pixels)
				releaseCacheLevel(entry);
		}
	}
}

void GSceneSW::onSurfaceChanged(uint32 surfaceIndex) {
	for (int level = 0; level < 4; level++) {
		GSceneSWCacheLevel *entry = &_surfaceCache[surfaceIndex * 4 + level];
		if (entry->pixels)
			releaseCacheLevel(entry);
	}
}

void GSceneSW::flushSurfaceCache() {
	evictOldestUntil(0);
}

} // End of namespace Gk3
