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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/rect.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/plane.h"
#include "gk3/graphics/soft_raster_state.h"
#include "gk3/graphics/hw_renderer/g_scene_hw.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/graphics/hw_renderer/hw_render_state.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

static const uint32 kSceneColorWhite = 0xFFFFFFFF;
static const uint32 kSceneColorBlack = 0xFF000000;
static const uint32 kSceneWireColor = 0xFFFFFFFF;
static const uint32 kSceneWireColorTranslucent = 0xFFB4B4B4;
static const uint32 kSceneDrawFlags = kHwDoNotClip | kHwDoNotUpdateExtents;
static const uint32 kModelDrawFlags = kHwDoNotClip;
static const uint32 kSkyboxDepthBits = 0x3F7FFF58;
static const int32 kPolygonCapacity = 16;
static const int32 kMaxFacesPerDraw = 5000;
static const float kFrontFaceTolerance = 0.001f;
static const float kSceneWireDepthOffset = 0.0005f;
static const float kModelWireDepthOffset = 0.001953125f;

GSceneSurfaceMesh::GSceneSurfaceMesh() : radius(0.0f), unused16(0.0f), unused20(0.0f), unused24(0), visitStamp(0), vertexCount(0), triangleCount(0), indices(nullptr) {
	center.x = 0.0f;
	center.y = 0.0f;
	center.z = 0.0f;
}

GSceneSurfaceMesh::~GSceneSurfaceMesh() {
	delete[] indices;
}

GSceneHW::GSceneHW(const char *name, const char *lightMapName) : GScene(name, lightMapName) {
	GSceneHW::resetFields();
}

GSceneHW::GSceneHW(void *unused, const char *name) : GScene(unused, name) {
	GSceneHW::resetFields();
}

GSceneHW::~GSceneHW() {
	GSceneHW::unload();
}

HwRenderState *Gk3Engine::getHwRenderState() {
	if (!_hwRenderState)
		_hwRenderState = new HwRenderState();

	return _hwRenderState;
}

void Gk3Engine::releaseHwRenderState() {
	delete _hwRenderState;
	_hwRenderState = nullptr;
}

void GSceneHW::allocateBuffers() {
	HwRenderState *hw = g_engine->getHwRenderState();

	hw->meshVertices.reserve(500);
	hw->clipVertices.reserve(500);
	hw->clipIndices.reserve(300);
	hw->visibleSurfaces.reserve(2000);
}

void GSceneHW::shrinkBuffers() {
	HwRenderState *hw = g_engine->getHwRenderState();

	if (hw->meshVertices.getCapacity() != 500) {
		hw->meshVertices.clear();

		if (hw->meshVertices.getCapacity() < 500)
			hw->meshVertices.reserve(500);
	}

	if (hw->clipVertices.getCapacity() != 500) {
		hw->clipVertices.clear();

		if (hw->meshVertices.getCapacity() < 500)
			hw->meshVertices.reserve(500);
	}

	if (hw->clipIndices.getCapacity() != 300) {
		hw->clipIndices.clear();

		if (hw->meshVertices.getCapacity() < 300)
			hw->meshVertices.reserve(300);
	}

	if (hw->visibleSurfaces.getCapacity() != 2000) {
		hw->visibleSurfaces.resize(0);
		hw->meshVertices.reserve(2000);
	}
}

void GSceneHW::freeBuffers() {
	HwRenderState *hw = g_engine->getHwRenderState();

	hw->meshVertices.clear();
	hw->clipVertices.clear();
	hw->clipIndices.clear();
	hw->visibleSurfaces.clear();
}

void GSceneHW::resetFields() {
	GScene::resetFields();
	_surfaceMeshes = nullptr;
	_vertexTransformed = nullptr;
}

int GSceneHW::unload() {
	delete[] _vertexTransformed;

	if (_surfaceMeshes) {
		for (int32 i = 0; i < _surfaceCount; i++)
			delete _surfaceMeshes[i];

		delete[] _surfaceMeshes;
	}

	_vertexTransformed = nullptr;
	_surfaceMeshes = nullptr;
	return GScene::unload();
}

void GSceneHW::allocateArrays() {
	GScene::allocateArrays();
	_surfaceMeshes = new GSceneSurfaceMesh *[_surfaceCount]();
	_vertexTransformed = new byte[_vertexCount];
}

int GSceneHW::loadExtraData(int file) {
	FileMgr *fileMgr = g_engine->getFileMgr();

	if (_fileVersion < 0x101) {
		g_engine->reportErrorf("Old format scene file no longer supported.");
		return 1;
	}

	bool oldFormat = _fileVersion == 257;

	if (oldFormat)
		g_engine->reportErrorf("Loading old format scene file.");

	for (int32 i = 0; i < _surfaceCount; i++) {
		byte record[36];
		int32 recordSize = oldFormat ? 24 : 36;

		if (fileMgr->read(file, record, recordSize, 1) != 1)
			return 0;

		int32 vertexCount = READ_LE_INT32(record + (oldFormat ? 16 : 28));
		int32 triangleCount = READ_LE_INT32(record + (oldFormat ? 20 : 32));

		if (vertexCount < 0 || triangleCount < 0) {
			warning("GSceneHW::loadExtraData(): surface %d has %d vertices and %d triangles", i, vertexCount, triangleCount);
			return 0;
		}

		GSceneSurfaceMesh *mesh = new GSceneSurfaceMesh();

		_surfaceMeshes[i] = mesh;
		mesh->center.x = READ_LE_FLOAT32(record);
		mesh->center.y = READ_LE_FLOAT32(record + 4);
		mesh->center.z = READ_LE_FLOAT32(record + 8);
		mesh->radius = READ_LE_FLOAT32(record + 12);

		if (oldFormat) {
			mesh->unused16 = 0.0f;
			mesh->unused20 = 1.0f;
			mesh->unused24 = 0xFFFFFF;
		} else {
			mesh->unused16 = READ_LE_FLOAT32(record + 16);
			mesh->unused20 = READ_LE_FLOAT32(record + 20);
			mesh->unused24 = READ_LE_UINT32(record + 24);
		}

		mesh->vertexCount = vertexCount;
		mesh->triangleCount = triangleCount;
		mesh->visitStamp = 0;
		mesh->indices = new uint16[vertexCount + 3 * triangleCount];

		if (fileMgr->read(file, mesh->indices, 2, vertexCount) != vertexCount)
			return 0;

		if (fileMgr->read(file, &mesh->indices[vertexCount], 2, 3 * triangleCount) != 3 * triangleCount)
			return 0;
	}

	return 1;
}

void GSceneHW::render(int clear) {
	SoftRasterState *raster = g_engine->getRasterState();
	HwRenderState *hw = g_engine->getHwRenderState();

	touch();

	int clearColor = 1;

	if ((uint32)raster->curSceneShadeMode > 1)
		clearColor = clear;

	hw->visitStamp++;
	g_engine->clearViewport(0, clearColor, 1);

	if (!raster->curSceneShadeMode)
		return;

	raster->sceneEyePos = *g_engine->getCameraPosition();

	if (_surfaceCount <= 0)
		warning("GSceneHW::render(): the scene has no surfaces");
	else if (_surfaceMeshes[0]) {
		hw->visibleSurfaces.resize(0);
		collectVisibleSurfaces((uint32)_rootNode, 0x3F);
		renderSurfaces();
	}

	drawSkybox();
}

void GSceneHW::drawSkyboxFace(int face, GVertex *vertices, int32 count) {
	SoftRasterState *raster = g_engine->getRasterState();
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();

	raster->statTrianglesSubmitted += count - 2;

	int32 clippedCount = Gk3Engine::clipPolygon(vertices, count, 15, 1);
	if (clippedCount < 3)
		return;

	raster->statTrianglesDrawn += clippedCount - 2;

	if (_skybox[face]) {
		loadShaderStates(info, kShaderTex);
		bindTexture(info, 0, _skybox[face]->getDeviceTexture(0));
	} else {
		HwDeviceInfo::checkResult(info->setTextureStageState(0, kHwStageColorOp, kHwTextureOpDisable), false);
	}

	applyStageState(info, 0, kHwStageAddress, kHwAddressClamp);
	Gk3Engine::projectVertices(vertices, clippedCount);

	for (int32 i = 0; i < clippedCount; i++) {
		vertices[i].color = kSceneColorWhite;
		vertices[i].z = Gk3Engine::intBitsToFloat(kSkyboxDepthBits);
	}

	info->flushTextureStageStates();

	if (raster->curSceneShadeMode != 1)
		submitPrimitive(info, kHwTriangleFan, vertices, clippedCount, kSceneDrawFlags);

	if (raster->curSceneShadeMode == 1 || raster->curSceneShadeMode == 2)
		submitPrimitive(info, kHwLineStrip, vertices, clippedCount, kSceneDrawFlags);
}

void GSceneHW::invalidateTexture(GTexture *texture) {
	texture->markDirty();
}

void GSceneHW::onSurfaceChanged(uint32) {
}

void GSceneHW::rebuildSurfaces() {
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();

	touch();
	g_engine->beginScene();
	info->device->evictTextures();

	for (int32 i = 0; i < _surfaceCount; i++)
		_surfaces[i].texture->getDeviceTexture(0);

	for (int32 i = 0; i < 24; i++) {
		if (_skybox[i])
			_skybox[i]->getDeviceTexture(0);
	}

	g_engine->endScene();
	uploadLightmaps();
}

void GSceneHW::uploadLightmaps() {
	touch();
	g_engine->beginScene();

	if (_lightMapSet) {
		for (int32 i = 0; ; i++) {
			_lightMapSet->touch();

			if (i >= _lightMapSet->getSurfaceCount())
				break;

			if ((_lightMapSet->getSurface(i)->getFlags() & GSurface::kFlagSolid) == 0)
				_lightMapSet->getDeviceTexture(i);
		}
	}

	g_engine->endScene();
}

void GSceneHW::collectVisibleSurfaces(uint32 node, uint32 clipFlags) {
	SoftRasterState *raster = g_engine->getRasterState();
	HwRenderState *hw = g_engine->getHwRenderState();
	ModelDrawState *drawState = g_engine->getModelDrawState();

	while (node != 0xFFFF) {
		const BspNode *bspNode = &_nodes[node];
		const Plane *plane = &_planes[bspNode->plane];
		float distance = raster->sceneEyePos.z * plane->normal.z + raster->sceneEyePos.y * plane->normal.y + raster->sceneEyePos.x * plane->normal.x + plane->distance;
		int side;

		if (distance >= -0.001)
			side = distance > 0.001;
		else
			side = -1;

		if (clipFlags) {
			const BspNodeInfo *info = &_nodeInfo[node];
			Vec3 center;

			drawState->viewMatrix.transformPoints(&center.x, &info->center.x, 1, 12);
			clipFlags = Gk3Engine::getSphereClipFlags(&center, info->radius, clipFlags);

			if (clipFlags == 255)
				return;
		}

		uint16 polygonStart;
		uint16 polygonCount;
		uint16 nextNode;

		if (side <= 0) {
			if (bspNode->backChild != 0xFFFF)
				collectVisibleSurfaces(bspNode->backChild, clipFlags);

			polygonStart = bspNode->backPolygonStart;
			polygonCount = bspNode->backPolygonCount;
			nextNode = bspNode->frontChild;
		} else {
			if (bspNode->frontChild != 0xFFFF)
				collectVisibleSurfaces(bspNode->frontChild, clipFlags);

			polygonStart = bspNode->frontPolygonStart;
			polygonCount = bspNode->frontPolygonCount;
			nextNode = bspNode->backChild;
		}

		if (polygonStart != 0xFFFF) {
			const BspPolygon *polygon = &_polygons[polygonStart];
			const BspPolygon *end = polygon + polygonCount;

			for (; polygon < end; polygon++) {
				GSceneSurfaceMesh *mesh = _surfaceMeshes[polygon->surface];

				if (mesh->visitStamp != hw->visitStamp) {
					hw->visibleSurfaces.push_back(polygon->surface);
					mesh->visitStamp = hw->visitStamp;
				}
			}
		}

		node = nextNode;
	}
}

void GSceneHW::renderSurfaces() {
	HwRenderState *hw = g_engine->getHwRenderState();
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();

	memset(_vertexTransformed, 0, _vertexCount);
	applyRenderState(info, kHwStateCullMode, kHwCullCounterClockwise);

	for (uint32 i = 0; i < hw->visibleSurfaces.size(); i++)
		drawOpaqueSurface(hw->visibleSurfaces[i]);

	setBlendStates(info, false);
	loadShaderStates(info, kShaderTex);
	applyRenderState(info, kHwStateZBias, 2);

	if ((g_engine->getEngineFlags() & 0x10000) == 0)
		info->setTextureStageFilters(0, true);

	info->flushTextureStageStates();

	for (int32 i = (int32)hw->visibleSurfaces.size() - 1; i >= 0; i--)
		drawTranslucentSurface(hw->visibleSurfaces[i]);

	setOpaqueBlendStates(info);
	applyRenderState(info, kHwStateCullMode, kHwCullNone);
}

void GSceneHW::drawWireOverlay(HwDeviceInfo *info, const GSceneSurfaceMesh *mesh, uint32 clipFlags) {
	loadShaderStates(info, kShaderDiffuse);
	info->flushTextureStageStates();
	bindTexture(info, 0, nullptr);

	for (int32 triangle = 0; triangle < 3 * mesh->triangleCount; triangle += 3) {
		GVertex polygon[kPolygonCapacity];

		memset(polygon, 0, sizeof(polygon));

		for (int32 corner = 0; corner < 3; corner++) {
			uint16 localIndex = mesh->indices[mesh->vertexCount + triangle + corner];
			const Vec3 *source = &_viewVertices[mesh->indices[localIndex]];

			polygon[corner].x = source->x;
			polygon[corner].y = source->y;
			polygon[corner].z = source->z;
			polygon[corner].color = kSceneWireColor;
		}

		int32 count = Gk3Engine::clipPolygon(polygon, 3, clipFlags, 8);
		if (count < 3)
			continue;

		Gk3Engine::projectVertices(polygon, count);

		for (int32 i = 0; i < count; i++)
			polygon[i].z = polygon[i].z - kSceneWireDepthOffset;

		polygon[count] = polygon[0];
		submitPrimitive(info, kHwLineStrip, polygon, count + 1, kSceneDrawFlags);
	}
}

bool GSceneHW::clipMeshTriangles(const GSceneSurfaceMesh *mesh, uint32 clipFlags) {
	HwRenderState *hw = g_engine->getHwRenderState();
	const uint16 *triangles = &mesh->indices[mesh->vertexCount];

	hw->clipVertices.resize(0);
	hw->clipIndices.resize(0);

	for (int32 triangle = 0; triangle < mesh->triangleCount; triangle++) {
		GVertex polygon[kPolygonCapacity];

		memset(polygon, 0, sizeof(polygon));
		polygon[0] = hw->meshVertices[triangles[3 * triangle]];
		polygon[1] = hw->meshVertices[triangles[3 * triangle + 1]];
		polygon[2] = hw->meshVertices[triangles[3 * triangle + 2]];

		int32 base = (int32)hw->clipVertices.size();
		int32 count = Gk3Engine::clipPolygon(polygon, 3, clipFlags, 3);

		for (int32 i = 0; i < count; i++)
			hw->clipVertices.push_back(polygon[i]);

		for (int32 i = 1; i < count - 1; i++) {
			hw->clipIndices.push_back((uint16)base);
			hw->clipIndices.push_back((uint16)(base + i));
			hw->clipIndices.push_back((uint16)(base + i + 1));
		}
	}

	return hw->clipVertices.size() != 0 && hw->clipIndices.size() != 0;
}

void GSceneHW::drawOpaqueSurface(uint32 surfaceIndex) {
	HwRenderState *hw = g_engine->getHwRenderState();
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *drawState = g_engine->getModelDrawState();
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();
	GSceneSurface *surface = &_surfaces[surfaceIndex];

	if (!_modelVis[surface->modelIndex])
		return;

	if ((surface->flags & 0x40) != 0)
		return;

	GSceneSurfaceMesh *mesh = _surfaceMeshes[surfaceIndex];
	int32 count = mesh->vertexCount;
	int32 indexCount = 3 * mesh->triangleCount;
	GTexture *texture = surface->texture;

	raster->statTrianglesSubmitted += mesh->triangleCount;

	Vec3 center;

	drawState->viewMatrix.transformPoints(&center.x, &mesh->center.x, 1, 12);

	uint32 clipFlags = Gk3Engine::getSphereClipFlags(&center, mesh->radius, 63);
	if (clipFlags == 255)
		return;

	hw->meshVertices.resize((uint32)count);

	for (int32 i = 0; i < count; i++) {
		uint16 sceneIndex = mesh->indices[i];

		if (!_vertexTransformed[sceneIndex]) {
			_vertexTransformed[sceneIndex] = 1;
			drawState->viewMatrix.transformPoints(&_viewVertices[sceneIndex].x, &_vertices[sceneIndex].x, 1, 12);
		}

		GVertex *vertex = &hw->meshVertices[i];

		vertex->x = _viewVertices[sceneIndex].x;
		vertex->y = _viewVertices[sceneIndex].y;
		vertex->z = _viewVertices[sceneIndex].z;
		vertex->u = _uvs[sceneIndex].x;
		vertex->v = _uvs[sceneIndex].y;
		vertex->u2 = (vertex->u + surface->lightMapU0) * surface->lightMapUScale;
		vertex->v2 = (vertex->v + surface->lightMapV0) * surface->lightMapVScale;
	}

	if (raster->curSceneShadeMode == 1 || raster->curSceneShadeMode == 2)
		drawWireOverlay(info, mesh, clipFlags);

	GVertex *vertices = hw->meshVertices.data();
	const uint16 *indices = &mesh->indices[mesh->vertexCount];

	if (clipFlags) {
		clipFlags = (uint32)Gk3Engine::getClipFlags(reinterpret_cast<const float *>(vertices), count, (int32)sizeof(GVertex));
		if (clipFlags == 255)
			return;

		if (clipFlags) {
			if (!clipMeshTriangles(mesh, clipFlags))
				return;

			vertices = hw->clipVertices.data();
			count = (int32)hw->clipVertices.size();
			indices = hw->clipIndices.data();
			indexCount = (int32)hw->clipIndices.size();
		}
	}

	if (raster->curSceneShadeMode == 1)
		return;

	bool lightmapBlend = _lightMapSet && raster->curSceneShadeMode == 4 && info->caps.canBlendAtAll;

	if ((surface->flags & 8) != 0)
		lightmapBlend = false;

	Gk3Engine::projectVertices(vertices, count);

	uint32 engineFlags = g_engine->getEngineFlags();

	if ((engineFlags & 0x1000000) != 0) {
		GSurface *debugSource = texture->getSurface(0);

		texture = g_engine->getTexMgrDebugTexture(debugSource->getWidth(), debugSource->getHeight());
		lightmapBlend = false;
	}

	GSurface *textureSurface = texture->getSurface(0);

	bindTexture(info, 0, texture->getDeviceTexture(0));
	setOpaqueBlendStates(info);

	if (info->caps.forceColorKey)
		applyRenderState(info, kHwStateColorKeyEnable, (textureSurface->getFlags() & GSurface::kFlagTransparent) != 0);
	else
		applyRenderState(info, kHwStateAlphaTestEnable, (textureSurface->getFlags() & GSurface::kFlagTransparent) != 0);

	bool filtered = (textureSurface->getFlags() & GSurface::kFlagTexture) != 0;
	uint32 renderFlags = g_engine->getRenderOptions()->getFlags();

	if ((engineFlags & 0x400000) != 0) {
		uint32 seed = surfaceIndex;
		uint32 red = crtRandom(&seed) & 0xFF;
		uint32 green = crtRandom(&seed) & 0xFF;
		uint32 blue = crtRandom(&seed) & 0xFF;

		setVertexColors(vertices, count, 0xFF000000 | (blue << 16) | (green << 8) | red);
		bindTexture(info, 0, nullptr);
		loadShaderStates(info, kShaderDiffuse);
		info->flushTextureStageStates();
		submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
		return;
	}

	if (_lightMapSet && (engineFlags & 0x100000) != 0) {
		GSurface *lightMapSurface = _lightMapSet->getSurface(surfaceIndex);

		if ((lightMapSurface->getFlags() & GSurface::kFlagSolid) != 0) {
			loadShaderStates(info, kShaderDiffuse);
			bindTexture(info, 0, nullptr);
			setVertexColors(vertices, count, lightColor(lightMapSurface->getSolidColor()));
		} else {
			loadShaderStates(info, kShaderTex);
			applyStageState(info, 0, kHwStageAddress, kHwAddressClamp);
			applyStageState(info, 0, kHwStageMagFilter, kHwFilterPoint);
			applyStageState(info, 0, kHwStageMinFilter, kHwFilterPoint);

			for (int32 i = 0; i < count; i++) {
				vertices[i].u = vertices[i].u2;
				vertices[i].v = vertices[i].v2;
				vertices[i].color = kSceneColorWhite;
			}

			bindTexture(info, 0, _lightMapSet->getDeviceTexture(surfaceIndex));
		}

		info->flushTextureStageStates();
		submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
		return;
	}

	if (!lightmapBlend) {
		loadShaderStates(info, kShaderTex);
		info->setTextureStageFilters(0, filtered);
		info->flushTextureStageStates();
		setVertexColors(vertices, count, kSceneColorWhite);
		submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
		return;
	}

	GSurface *lightMapSurface = _lightMapSet->getSurface(surfaceIndex);
	bool doubled = (renderFlags & 2) != 0;

	if ((lightMapSurface->getFlags() & GSurface::kFlagSolid) != 0) {
		int32 shader = (doubled ? 1 : 0) | kShaderTexModDiffuse;

		if (info->caps.shaders[shader].supported) {
			setVertexColors(vertices, count, lightColor(lightMapSurface->getSolidColor()));
			loadShaderStates(info, shader);
			info->setTextureStageFilters(0, filtered);
			info->flushTextureStageStates();
			submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
			return;
		}
	} else {
		int32 shader = (doubled ? 1 : 0) | kShaderTexModTex;

		if (info->caps.shaders[shader].supported) {
			loadShaderStates(info, shader);
			info->setTextureStageFilters(0, filtered);
			bindTexture(info, 1, _lightMapSet->getDeviceTexture(surfaceIndex));
			applyStageState(info, 1, kHwStageMagFilter, kHwFilterLinear);
			applyStageState(info, 1, kHwStageMinFilter, kHwFilterLinear);
			applyStageState(info, 1, kHwStageTexCoordIndex, 1);
			applyStageState(info, 1, kHwStageAddress, kHwAddressClamp);
			info->flushTextureStageStates();
			submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
			return;
		}
	}

	drawLightmapFallback(info, texture, surfaceIndex, vertices, count, indices, indexCount, mesh);
}

void GSceneHW::drawLightmapFallback(HwDeviceInfo *info, GTexture *texture, uint32 surfaceIndex, GVertex *vertices, int32 count, const uint16 *indices, int32 indexCount, const GSceneSurfaceMesh *mesh) {
	SoftRasterState *raster = g_engine->getRasterState();
	GSurface *textureSurface = texture->getSurface(0);
	GSurface *lightMapSurface = _lightMapSet->getSurface(surfaceIndex);
	bool filtered = (textureSurface->getFlags() & GSurface::kFlagTexture) != 0;
	uint32 renderFlags = g_engine->getRenderOptions()->getFlags();

	if ((textureSurface->getFlags() & GSurface::kFlagTransparent) != 0) {
		uint32 pixel;

		if ((lightMapSurface->getFlags() & GSurface::kFlagSolid) != 0)
			pixel = lightMapSurface->getSolidColor();
		else
			pixel = lightMapSurface->getPixel(lightMapSurface->getWidth() / 2, lightMapSurface->getHeight() / 2);

		uint32 color = lightColor(pixel);
		int32 shader = (int32)((renderFlags >> 1) & 1) | kShaderTexModDiffuse;

		if (shader == kShaderTexMod2xDiffuse && !info->caps.shaders[kShaderTexMod2xDiffuse].supported) {
			shader = kShaderTexModDiffuse;

			uint32 red = 2 * ((color >> 16) & 0xFF);
			uint32 green = 2 * ((color >> 8) & 0xFF);
			uint32 blue = 2 * (color & 0xFF);

			if (red >= 255)
				red = 255;

			if (green >= 255)
				green = 255;

			if (blue >= 255)
				blue = 255;

			color = 0xFF000000 | (red << 16) | (green << 8) | blue;
		}

		setVertexColors(vertices, count, color);

		if (info->caps.shaders[shader].supported) {
			loadShaderStates(info, shader);
			info->setTextureStageFilters(0, filtered);
			info->flushTextureStageStates();
			submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
			return;
		}
	}

	loadShaderStates(info, kShaderTex);
	info->setTextureStageFilters(0, filtered);
	info->flushTextureStageStates();
	setVertexColors(vertices, count, kSceneColorWhite);
	submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
	setBlendStates(info, (renderFlags & 2) != 0);

	if ((lightMapSurface->getFlags() & GSurface::kFlagSolid) != 0) {
		loadShaderStates(info, kShaderDiffuse);
		bindTexture(info, 0, nullptr);

		uint32 solid = lightMapSurface->getSolidColor();
		uint32 color = lightColor(solid);

		if (info->caps.mustBlendAlpha) {
			uint32 sum = (color & 0xFF) + ((color >> 8) & 0xFF) + ((color >> 16) & 0xFF);

			color = (0xFF - sum / 3) << 24;
		}

		setVertexColors(vertices, count, color);
	} else {
		loadShaderStates(info, kShaderTex);
		applyStageState(info, 0, kHwStageAddress, kHwAddressClamp);

		for (int32 i = 0; i < count; i++) {
			vertices[i].u = vertices[i].u2;
			vertices[i].v = vertices[i].v2;
			vertices[i].color = kSceneColorWhite;
		}

		if (info->caps.mustBlendAlpha) {
			loadShaderStates(info, kShaderTexModDiffuse);
			setVertexColors(vertices, count, kSceneColorBlack);
		}

		bindTexture(info, 0, _lightMapSet->getDeviceTexture(surfaceIndex));
	}

	info->flushTextureStageStates();
	submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);
	raster->statTrianglesDrawn += mesh->triangleCount;
}

void GSceneHW::drawTranslucentSurface(uint32 surfaceIndex) {
	HwRenderState *hw = g_engine->getHwRenderState();
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *drawState = g_engine->getModelDrawState();
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();
	GSceneSurface *surface = &_surfaces[surfaceIndex];

	if (!_modelVis[surface->modelIndex])
		return;

	if ((surface->flags & 0x40) == 0)
		return;

	GSceneSurfaceMesh *mesh = _surfaceMeshes[surfaceIndex];
	GTexture *texture = surface->texture;
	int32 count = mesh->vertexCount;
	int32 indexCount = 3 * mesh->triangleCount;

	raster->statTrianglesSubmitted += mesh->triangleCount;

	Vec3 center;

	drawState->viewMatrix.transformPoints(&center.x, &mesh->center.x, 1, 12);

	uint32 clipFlags = Gk3Engine::getSphereClipFlags(&center, mesh->radius, 63);
	if (clipFlags == 255)
		return;

	hw->meshVertices.resize((uint32)count);

	for (int32 i = 0; i < count; i++) {
		uint16 sceneIndex = mesh->indices[i];
		GVertex *vertex = &hw->meshVertices[i];

		drawState->viewMatrix.transformPoints(&vertex->x, &_vertices[sceneIndex].x, 1, 12);
		vertex->u = _uvs[sceneIndex].x;
		vertex->v = _uvs[sceneIndex].y;
	}

	GVertex *vertices = hw->meshVertices.data();
	const uint16 *indices = &mesh->indices[mesh->vertexCount];

	if (clipFlags) {
		clipFlags = (uint32)Gk3Engine::getClipFlags(reinterpret_cast<const float *>(vertices), count, (int32)sizeof(GVertex));
		if (clipFlags == 255)
			return;

		if (clipFlags) {
			if (!clipMeshTriangles(mesh, clipFlags))
				return;

			vertices = hw->clipVertices.data();
			count = (int32)hw->clipVertices.size();
			indices = hw->clipIndices.data();
			indexCount = (int32)hw->clipIndices.size();
		}
	}

	setVertexColors(vertices, count, kSceneColorWhite);
	bindTexture(info, 0, texture->getDeviceTexture(0));
	Gk3Engine::projectVertices(vertices, count);

	if (raster->curSceneShadeMode != 1)
		submitIndexedPrimitive(info, kHwTriangleList, vertices, count, indices, indexCount, kSceneDrawFlags);

	if (raster->curSceneShadeMode == 1 || raster->curSceneShadeMode == 2) {
		setVertexColors(vertices, count, kSceneWireColorTranslucent);
		submitIndexedPrimitive(info, kHwLineStrip, vertices, count, indices, indexCount, kSceneDrawFlags);
	}

	raster->statTrianglesDrawn += mesh->triangleCount;
}

uint32 GSceneHW::crtRandom(uint32 *seed) {
	*seed = *seed * 214013 + 2531011;
	return (*seed >> 16) & 0x7FFF;
}

uint32 GSceneHW::lightColor(uint32 pixel) {
	return 0xFF000000 | ((pixel & 0xFF) << 16) | (pixel & 0xFF00) | ((pixel >> 16) & 0xFF);
}

void GSceneHW::setVertexColors(GVertex *vertices, int32 count, uint32 color) {
	for (int32 i = 0; i < count; i++)
		vertices[i].color = color;
}

void GSceneHW::applyRenderState(HwDeviceInfo *info, uint32 state, uint32 value) {
	HwDeviceInfo::checkResult(info->setRenderState(state, value), false);
}

void GSceneHW::applyStageState(HwDeviceInfo *info, int32 stage, int32 type, uint32 value) {
	HwDeviceInfo::checkResult(info->setTextureStageState(stage, type, value), false);
}

void GSceneHW::loadShaderStates(HwDeviceInfo *info, int32 shader) {
	memcpy(info->pendingStageStates, info->caps.shaders[shader].renderStates, sizeof(info->pendingStageStates));
}

void GSceneHW::bindTexture(HwDeviceInfo *info, int32 stage, HwTexture *texture) {
	HwDeviceInfo::checkResult(info->device->setTexture(stage, texture), false);
}

void GSceneHW::submitPrimitive(HwDeviceInfo *info, int32 primitiveType, const GVertex *vertices, int32 vertexCount, uint32 flags) {
	HwDeviceInfo::checkResult(info->device->drawPrimitive(primitiveType, kHwVertexFormat, vertices, vertexCount, flags), false);
}

void GSceneHW::submitIndexedPrimitive(HwDeviceInfo *info, int32 primitiveType, const GVertex *vertices, int32 vertexCount, const uint16 *indices, int32 indexCount, uint32 flags) {
	HwDeviceInfo::checkResult(info->device->drawIndexedPrimitive(primitiveType, kHwVertexFormat, vertices, vertexCount, indices, indexCount, flags), false);
}

void GSceneHW::setOpaqueBlendStates(HwDeviceInfo *info) {
	applyRenderState(info, kHwStateAlphaBlendEnable, 0);
	applyRenderState(info, kHwStateZWriteEnable, 1);
	applyRenderState(info, kHwStateSrcBlend, kHwBlendOne);
	applyRenderState(info, kHwStateDestBlend, kHwBlendZero);
}

void GSceneHW::setBlendStates(HwDeviceInfo *info, bool doubled) {
	applyRenderState(info, kHwStateAlphaBlendEnable, 1);
	applyRenderState(info, kHwStateZWriteEnable, 0);

	if (doubled && info->caps.destBlendSrcColor && info->caps.srcBlendDestColor) {
		applyRenderState(info, kHwStateSrcBlend, kHwBlendDestColor);
		applyRenderState(info, kHwStateDestBlend, kHwBlendSrcColor);
	} else if (info->caps.destBlendSrcColor) {
		applyRenderState(info, kHwStateSrcBlend, kHwBlendZero);
		applyRenderState(info, kHwStateDestBlend, kHwBlendSrcColor);
	} else if (info->caps.srcBlendDestColor) {
		applyRenderState(info, kHwStateSrcBlend, kHwBlendDestColor);
		applyRenderState(info, kHwStateDestBlend, kHwBlendZero);
	} else if (info->caps.alphaBlendingSupported) {
		applyRenderState(info, kHwStateSrcBlend, kHwBlendSrcAlpha);
		applyRenderState(info, kHwStateDestBlend, kHwBlendInvSrcAlpha);
	} else {
		applyRenderState(info, kHwStateSrcBlend, kHwBlendOne);
		applyRenderState(info, kHwStateDestBlend, kHwBlendOne);
	}
}

int32 GSceneHW::buildFrontFaceIndices(uint16 *outIndices, const GVertex *vertices, const uint16 *faces, int32 faceCount) {
	int32 count = 0;

	for (int32 i = 0; i < faceCount; i++) {
		const uint16 *face = &faces[4 * i];
		const GVertex *first = &vertices[face[0]];
		const GVertex *second = &vertices[face[1]];
		const GVertex *third = &vertices[face[2]];

		if ((third->y - first->y) * (second->x - first->x) - (second->y - first->y) * (third->x - first->x) >= kFrontFaceTolerance) {
			outIndices[count] = face[0];
			outIndices[count + 1] = face[1];
			outIndices[count + 2] = face[2];
			count += 3;
		}
	}

	return count;
}

void Gk3Engine::beginSceneHardware() {
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();
	SoftRasterState *raster = g_engine->getRasterState();

	HwDeviceInfo::checkResult(info->device->beginScene(), false);

	if (g_engine->_uiComposite)
		return;

	Rect rect(raster->viewportLeft, raster->viewportTop, raster->viewportRight, raster->viewportBottom);

	info->device->importViewport(g_engine->_backBufferPixels, g_engine->_displayPitch, &rect);
}

void Gk3Engine::endSceneHardware() {
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();
	SoftRasterState *raster = g_engine->getRasterState();
	Rect rect(raster->viewportLeft, raster->viewportTop, raster->viewportRight, raster->viewportBottom);

	if (!g_engine->_uiComposite)
		info->device->exportViewport(g_engine->_backBufferPixels, g_engine->_displayPitch, &rect);

	HwDeviceInfo::checkResult(info->device->endScene(), false);
}

void Gk3Engine::drawFacesHardware(GVertex *vertices, int32 vertexCount, const uint16 *faces, int32 faceCount, uint32 clipFlags, const uint32 *faceColors, bool shadowPass) {
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();
	SoftRasterState *raster = g_engine->getRasterState();
	ModelDrawState *state = g_engine->getModelDrawState();
	bool wholeArray = clipFlags == 0 && !faceColors;

	if (faceCount > kMaxFacesPerDraw)
		return;

	raster->statTrianglesSubmitted += faceCount;

	if (shadowPass) {
		bool wireMode = state->curModelShadeMode == 1 || state->curModelShadeMode == 2;

		GSceneHW::applyRenderState(info, kHwStateAlphaBlendEnable, !wireMode);
		GSceneHW::applyRenderState(info, kHwStateZWriteEnable, 0);
	} else {
		GSceneHW::setOpaqueBlendStates(info);
	}

	if (state->currentTexture) {
		GSceneHW::loadShaderStates(info, state->lighting2x ? kShaderTexMod2xDiffuse : kShaderTexModDiffuse);
		GSceneHW::bindTexture(info, 0, state->currentTexture->getDeviceTexture(0));

		if (shadowPass && info->caps.mustBlendAlpha) {
			GSceneHW::loadShaderStates(info, kShaderTexModDiffuse);
			GSceneHW::setVertexColors(vertices, vertexCount, 0);
		}

		GSurface *textureSurface = state->currentTexture->getSurface(0);

		info->setTextureStageFilters(0, (textureSurface->getFlags() & GSurface::kFlagTexture) != 0);

		if (info->caps.forceColorKey)
			GSceneHW::applyRenderState(info, kHwStateColorKeyEnable, (state->currentTexture->getSurface(0)->getFlags() & GSurface::kFlagTransparent) != 0);
		else
			GSceneHW::applyRenderState(info, kHwStateAlphaTestEnable, (state->currentTexture->getSurface(0)->getFlags() & GSurface::kFlagTransparent) != 0);
	} else {
		GSceneHW::loadShaderStates(info, kShaderDiffuse);
		GSceneHW::bindTexture(info, 0, nullptr);
	}

	info->flushTextureStageStates();

	if (state->curModelShadeMode != 1) {
		if (!wholeArray) {
			for (int32 face = 0; face < faceCount; face++) {
				GVertex polygon[kPolygonCapacity];

				memset(polygon, 0, sizeof(polygon));

				for (int32 corner = 0; corner < 3; corner++) {
					polygon[corner] = vertices[faces[4 * face + corner]];

					if (faceColors)
						polygon[corner].color = faceColors[face];
				}

				Plane plane;

				Gk3Engine::planeFromTriangle(&plane, reinterpret_cast<const Vec3 *>(&polygon[0].x), reinterpret_cast<const Vec3 *>(&polygon[1].x), reinterpret_cast<const Vec3 *>(&polygon[2].x));

				if (plane.distance < kFrontFaceTolerance)
					continue;

				int32 count = 3;

				if (clipFlags) {
					count = clipPolygon(polygon, 3, clipFlags, 5);
					if (count < 3)
						continue;
				}

				raster->statTrianglesDrawn += count - 2;
				projectVertices(polygon, count);
				GSceneHW::submitPrimitive(info, kHwTriangleFan, polygon, count, kModelDrawFlags);
			}
		} else {
			uint16 frontIndices[3 * kMaxFacesPerDraw];

			projectVertices(vertices, vertexCount);

			int32 indexCount = GSceneHW::buildFrontFaceIndices(frontIndices, vertices, faces, faceCount);

			if (indexCount) {
				GSceneHW::submitIndexedPrimitive(info, kHwTriangleList, vertices, vertexCount, frontIndices, indexCount, kModelDrawFlags);
				raster->statTrianglesDrawn += indexCount / 3;
			}
		}
	}

	if (state->curModelShadeMode != 1 && state->curModelShadeMode != 2)
		return;

	GSceneHW::loadShaderStates(info, kShaderDiffuse);
	info->flushTextureStageStates();

	for (int32 face = 0; face < faceCount; face++) {
		const uint16 *faceIndices = &faces[4 * face];
		Plane plane;

		Gk3Engine::planeFromTriangle(&plane, reinterpret_cast<const Vec3 *>(&vertices[faceIndices[0]].x), reinterpret_cast<const Vec3 *>(&vertices[faceIndices[1]].x), reinterpret_cast<const Vec3 *>(&vertices[faceIndices[2]].x));

		if (!(plane.distance >= kFrontFaceTolerance))
			continue;

		for (int32 corner = 0; corner < 3; corner++) {
			GVertex segment[4];

			memset(segment, 0, sizeof(segment));
			segment[0] = vertices[faceIndices[corner]];
			segment[0].color = state->wireframeColor;

			int32 previous = corner <= 0 ? 2 : corner - 1;

			segment[1] = vertices[faceIndices[previous]];
			segment[1].color = state->wireframeColor;

			if (!clipFlags || clipPolygon(segment, 2, clipFlags, 1) >= 2) {
				projectVertices(segment, 2);
				segment[0].z = segment[0].z - kModelWireDepthOffset;
				segment[1].z = segment[1].z - kModelWireDepthOffset;
				GSceneHW::submitPrimitive(info, kHwLineStrip, segment, 2, kModelDrawFlags);
			}
		}
	}
}

void Gk3Engine::drawWireLineHardware(GVertex *vertices, int32 count) {
	HwDeviceInfo *info = g_engine->getHwDeviceInfo();

	GSceneHW::loadShaderStates(info, kShaderDiffuse);
	info->flushTextureStageStates();
	GSceneHW::submitPrimitive(info, kHwLineStrip, vertices, count, kModelDrawFlags);
}

} // End of namespace Gk3
