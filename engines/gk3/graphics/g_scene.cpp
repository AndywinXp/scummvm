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

#include "common/stablemap.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/config/g_config_file.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/graphics/bsp_trace_entry.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

static const int32 kTraceStackSize = 400;
static const float kSideTolerance = -0.001f;
static const float kDegreesToRadians = 0.0174532924f;

static const Vec3 kSkyboxCubeVertices[8] = {
	{ -1.0f, 1.0f, -1.0f },
	{ 1.0f, 1.0f, -1.0f },
	{ -1.0f, -1.0f, -1.0f },
	{ 1.0f, -1.0f, -1.0f },
	{ -1.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 1.0f },
	{ -1.0f, -1.0f, 1.0f },
	{ 1.0f, -1.0f, 1.0f }
};

static const int kSkyboxFaceCorners[6][4] = {
	{ 0, 4, 6, 2 },
	{ 5, 1, 3, 7 },
	{ 1, 0, 2, 3 },
	{ 4, 5, 7, 6 },
	{ 4, 0, 1, 5 },
	{ 2, 6, 7, 3 }
};

typedef Common::StableMap<Common::String, bool, StringLessNoCase> TextureNameSet;
typedef Common::StableMap<Common::String, TextureNameSet, StringLessNoCase> ModelTextureMap;

struct GSceneSurfaceRecord {
	uint16 modelIndex;
	uint16 reserved;
	char textureName[32];
	float lightMapU0;
	float lightMapV0;
	float lightMapUScale;
	float lightMapVScale;
	float detailScale;
	int32 flags;
};

struct BspFileHeader {
	int32 magic;
	int32 version;
	int32 unknown;
	int32 rootNode;
	int32 modelCount;
	int32 vertexCount;
	int32 uvCount;
	int32 polygonVertexIndexCount;
	int32 polygonUvIndexCount;
	int32 surfaceCount;
	int32 planeCount;
	int32 nodeCount;
	int32 polygonCount;
};

GScene::GScene(const char *name, const char *lightMapName) : GResource(name), _fileVersion(0) {
	for (int i = 0; i < 6; i++)
		_skyboxMask[i] = 0;

	syncNameString();

	if (lightMapName)
		_lightMapName = lightMapName;
}

GScene::GScene(void *unused, const char *name) : GResource(unused, name), _fileVersion(0) {
	for (int i = 0; i < 6; i++)
		_skyboxMask[i] = 0;

	syncNameString();
}

GScene::~GScene() {
	delete _sceneConfig;
}

void GScene::syncNameString() {
	_lightMapName = _name;
	_azimuth = 0.0f;
	resetFields();
}

int GScene::load() {
	if (_loaded)
		return 0;

	FileMgr *fileMgr = g_engine->getFileMgr();

	GResource::load();

	Common::String sceneFile = Common::String(_name) + ".scn";
	char resolvedPath[260];

	if (fileMgr->findResourcePath(sceneFile.c_str(), resolvedPath, 260) && resolvedPath[0])
		sceneFile = resolvedPath;

	_sceneConfig = new GConfigFile(sceneFile.c_str());
	if (!_sceneConfig->load(nullptr))
		warning("Could not load scene file '%s'", _sceneConfig->getFileName());

	_sceneConfig->setSection("");

	Common::String bspName = Common::String(_sceneConfig->getString("bsp", _name)) + ".bsp";
	uint32 configVersion = (uint32)_sceneConfig->getInt("version", 0);
	if ((configVersion & ~0xFFu) < 0x200)
		warning("%s is version %3x and expected version %3x. Re-export the scene.", _sceneConfig->getFileName(), configVersion, 514);

	_sceneConfig->setSection("Skybox");
	setSkyboxFace(0, _sceneConfig->getString("Left", nullptr));
	setSkyboxFace(1, _sceneConfig->getString("Right", nullptr));
	setSkyboxFace(2, _sceneConfig->getString("Front", nullptr));
	setSkyboxFace(3, _sceneConfig->getString("Back", nullptr));
	setSkyboxFace(4, _sceneConfig->getString("Up", nullptr));
	setSkyboxFace(5, _sceneConfig->getString("Down", nullptr));
	_azimuth = _sceneConfig->getFloat("Azimuth", 0.0f);

	int fileHandleStorage = 0;
	int file = *fileMgr->open(&fileHandleStorage, bspName.c_str(), 1);
	if (!file) {
		g_engine->reportMissingResource(getTypeName(), bspName.c_str());
		bspName = "default.bsp";
		file = *fileMgr->open(&fileHandleStorage, bspName.c_str(), 1);
		if (!file)
			error("Error opening %s", bspName.c_str());
	}

	BspFileHeader header;
	if (fileMgr->read(file, &header, 52, 1) != 1 || header.magic != 1396917582)
		g_engine->fatalReadError(bspName.c_str());

	uint32 fileVersion = (uint32)header.version;

	_fileVersion = header.version;

	if ((fileVersion & ~0xFFu) > 0x200)
		error("Scene %s uses an unrecognized file version %d.%02d.  Expected: %d.%02d", _name, (int)(fileVersion >> 8), (int)(fileVersion & 0xFF), 2, 2);

	if (fileVersion != configVersion)
		warning("%s is version %3x and %s is version %3x. Re-export the scene.", _sceneConfig->getFileName(), configVersion, bspName.c_str(), fileVersion);

	if (header.modelCount < 0 || header.vertexCount < 0 || header.uvCount < 0 || header.polygonVertexIndexCount < 0 || header.polygonUvIndexCount < 0 || header.surfaceCount < 0 || header.planeCount < 0 || header.nodeCount < 0 || header.polygonCount < 0) {
		warning("GScene::load(): the counts of '%s' are negative", bspName.c_str());
		g_engine->fatalReadError(bspName.c_str());
	}

	_modelCount = header.modelCount;
	_vertexCount = header.vertexCount;
	_uvCount = header.uvCount;
	_polygonUvIndexCount = header.polygonUvIndexCount;
	_polygonVertexIndexCount = header.polygonVertexIndexCount;
	_surfaceCount = header.surfaceCount;
	_nodeCount = header.nodeCount;
	_planeCount = header.planeCount;
	_polygonCount = header.polygonCount;
	allocateArrays();
	_lightMapSet = loadLightMapSet(_lightMapName.c_str());

	Common::Array<Common::String> fileModelNames;
	Common::StableMap<Common::String, int> nameMap;

	fileModelNames.resize(_modelCount);

	for (int32 i = 0; i < _modelCount; i++) {
		char rawName[33];

		if (fileMgr->read(file, rawName, 32, 1) != 1)
			g_engine->fatalReadError(bspName.c_str());

		rawName[32] = 0;
		fileModelNames[i] = rawName;
		fileModelNames[i].toUppercase();
		nameMap[fileModelNames[i]] = -1;
	}

	_modelCount = (int32)nameMap.size();
	_modelNames.resize(_modelCount);
	_modelVis.resize(_modelCount);
	setAllModelsVisible(1);

	int32 sortedIndex = 0;

	for (Common::StableMap<Common::String, int>::iterator it = nameMap.begin(); it != nameMap.end(); ++it) {
		_modelNames[sortedIndex] = it->first;
		it->second = sortedIndex;
		sortedIndex++;
	}

	Common::Array<int> fileToSortedIndex;

	fileToSortedIndex.resize(fileModelNames.size());

	for (uint32 i = 0; i < fileModelNames.size(); i++)
		fileToSortedIndex[i] = nameMap[fileModelNames[i]];

	if (!readSurfaces(file))
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _nodes, 16, _nodeCount) != _nodeCount)
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _polygons, 8, _polygonCount) != _polygonCount)
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _planes, 16, _planeCount) != _planeCount)
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _vertices, 12, _vertexCount) != _vertexCount)
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _uvs, 8, _uvCount) != _uvCount)
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _polygonVertexIndices, 2, _polygonVertexIndexCount) != _polygonVertexIndexCount)
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _polygonUvIndices, 2, _polygonUvIndexCount) != _polygonUvIndexCount)
		g_engine->fatalReadError(bspName.c_str());

	if (fileMgr->read(file, _nodeInfo, 16, _nodeCount) != _nodeCount)
		g_engine->fatalReadError(bspName.c_str());

	_rootNode = header.rootNode;

	for (int32 i = 0; i < _surfaceCount; i++) {
		uint16 fileIndex = _surfaces[i].modelIndex;
		if (fileIndex < fileToSortedIndex.size())
			_surfaces[i].modelIndex = (uint16)fileToSortedIndex[fileIndex];
		else
			_surfaces[i].modelIndex = 0;
	}

	if (!loadExtraData(file))
		g_engine->fatalReadError(bspName.c_str());

	for (int32 i = 0; i < _planeCount; i++) {
		_planes[i].normal.x = -_planes[i].normal.x;
		_planes[i].normal.y = -_planes[i].normal.y;
		_planes[i].normal.z = -_planes[i].normal.z;
		_planes[i].distance = -_planes[i].distance;
	}

	for (int32 i = 0; i < _nodeCount; i++) {
		uint16 swapped = _nodes[i].frontChild;

		_nodes[i].frontChild = _nodes[i].backChild;
		_nodes[i].backChild = swapped;
	}

	fileMgr->close(file);
	return 0;
}

int GScene::unload() {
	_modelVis.clear();
	_modelNames.clear();

	delete[] _vertices;
	delete[] _viewVertices;
	delete[] _uvs;
	delete[] _polygonVertexIndices;
	delete[] _polygonUvIndices;
	delete[] _surfaces;
	delete[] _planes;
	delete[] _nodes;
	delete[] _polygons;
	delete[] _nodeInfo;
	delete _sceneConfig;
	releaseSkybox();
	resetFields();
	return GResource::unload();
}

int GScene::lock() {
	int result = GResource::lock();
	if (result == 1)
		lockResources();

	return result;
}

int GScene::unlock() {
	int result = GResource::unlock();
	if (!result)
		unlockResources();

	return result;
}

void GScene::serializeFields(Persist *persist) {
	Common::Array<Common::Pair<Common::String, bool> > modelVisibility;
	Common::Array<Common::Pair<Common::String, Common::String> > modelTextures;

	Persist::persistString(persist, "m_LMapName", &_lightMapName);
	GResource::serializeFields(persist);

	if (persist->isSaving()) {
		touch();
		modelVisibility.resize(_modelNames.size(), Common::Pair<Common::String, bool>(Common::String(), false));

		for (uint32 i = 0; i < modelVisibility.size(); i++) {
			modelVisibility[i].first = _modelNames[i];
			modelVisibility[i].second = _modelVis[i] != 0;
		}
	}

	{
		PersistScope scope(persist, "modelVis", kScopeMember);

		persist->persistVectorCount(&modelVisibility, &scope);
		persist->persistPairStringBoolRange(modelVisibility.begin(), modelVisibility.end(), &scope);
	}

	if (!persist->isSaving()) {
		for (uint32 i = 0; i < modelVisibility.size(); i++)
			setModelVisible(modelVisibility[i].first.c_str(), modelVisibility[i].second);
	}

	if (persist->isSaving()) {
		ModelTextureMap textureNames;

		for (int32 i = 0; i < _surfaceCount; i++) {
			const GSceneSurface *surface = &_surfaces[i];
			if (surface->modelIndex >= _modelNames.size()) {
				warning("GScene::serializeFields(): surface %d refers to model %d of %u", i, surface->modelIndex, _modelNames.size());
				continue;
			}

			if (!surface->texture) {
				warning("GScene::serializeFields(): surface %d has no texture", i);
				continue;
			}

			textureNames[_modelNames[surface->modelIndex]].insert(Common::Pair<Common::String, bool>(Common::String(surface->texture->getName()), true));
		}

		for (ModelTextureMap::iterator it = textureNames.begin(); it != textureNames.end(); ++it) {
			if (it->second.size() == 1)
				modelTextures.push_back(Common::Pair<Common::String, Common::String>(it->first, it->second.begin()->first));
		}
	}

	{
		PersistScope scope(persist, "modelTex", kScopeMember);

		persist->persistDequeCount(&modelTextures, &scope);
		persist->persistDequeElements(modelTextures.begin(), modelTextures.end(), &scope);
	}

	if (persist->isSaving())
		return;

	for (uint32 i = 0; i < modelTextures.size(); i++) {
		int textureHandle = g_engine->loadTexture(modelTextures[i].second.c_str(), 0, 1, 2);
		GTexture *texture = g_engine->getTexture(textureHandle);

		setModelTexture(modelTextures[i].first.c_str(), texture, false);
	}

	if (needsSplitSkybox()) {
		for (int i = 0; i < 24; i++) {
			if (_skybox[i] && _lockCount > 0) {
				for (int j = 0; j < _lockCount; j++)
					_skybox[i]->lock();
			}
		}
	}
}

const char *GScene::getTypeName() {
	return "scene";
}

void GScene::resetFields() {
	_lightMapSet = nullptr;
	_vertices = nullptr;
	_viewVertices = nullptr;
	_uvs = nullptr;
	_polygonVertexIndices = nullptr;
	_polygonUvIndices = nullptr;
	_surfaces = nullptr;
	_planes = nullptr;
	_nodes = nullptr;
	_polygons = nullptr;
	_nodeInfo = nullptr;
	_rootNode = 0xFFFF;
	_sceneConfig = nullptr;
	_modelCount = 0;
	_vertexCount = 0;
	_uvCount = 0;
	_polygonVertexIndexCount = 0;
	_polygonUvIndexCount = 0;
	_surfaceCount = 0;
	_planeCount = 0;
	_nodeCount = 0;
	_polygonCount = 0;
	_chromeTexture = nullptr;

	for (int i = 0; i < 24; i++)
		_skybox[i] = nullptr;

	for (int i = 0; i < 6; i++)
		_skyboxMask[i] = 0;

	_skyboxSplit = 0;
}

void GScene::allocateArrays() {
	_vertices = new Vec3[_vertexCount];
	_viewVertices = new Vec3[_vertexCount];
	_uvs = new Vec2[_uvCount];
	_polygonVertexIndices = new uint16[_polygonVertexIndexCount];
	_polygonUvIndices = new uint16[_polygonUvIndexCount];
	_surfaces = new GSceneSurface[_surfaceCount];
	_planes = new Plane[_planeCount];
	_nodes = new BspNode[_nodeCount];
	_polygons = new BspPolygon[_polygonCount];
	_nodeInfo = new BspNodeInfo[_nodeCount];
}

void GScene::rebuildSurfaces() {
}

void GScene::uploadLightmaps() {
}

int GScene::loadExtraData(int file) {
	return 1;
}

void GScene::reload() {
	Common::Array<byte> savedVisibility = _modelVis;

	unload();
	load();
	_modelVis = savedVisibility;
}

bool GScene::needsSplitSkybox() {
	if (g_engine->isHardwareRenderer()) {
		Point size(512, 512);

		GSurface::adjustTextureSize(&size);

		HwDeviceInfo *info = g_engine->getHwDeviceInfo();

		if (info->caps.maxTextureWidth < size.x || info->caps.maxTextureHeight < size.y)
			return true;
	}

	return false;
}

GTexture *GScene::findResource(const char *name, const char *extension, int flags) {
	if (!name)
		return nullptr;

	if (!*name)
		return nullptr;

	Common::String fileName = Common::String(name) + extension;
	if (!g_engine->getFileMgr()->fileExists(fileName.c_str()))
		return nullptr;

	int handle = g_engine->loadTexture(name, 0, flags, 2);
	return g_engine->getTexture(handle);
}

GTexture *GScene::loadLightMapSet(const char *name) {
	GTexture *lightMapSet = findResource(name, ".mul", 7);
	if (!lightMapSet)
		return nullptr;

	lightMapSet->touch();

	if (lightMapSet->getSurfaceCount() == _surfaceCount)
		return lightMapSet;

	lightMapSet->touch();
	warning("Error: light map set %s%s does not match BSP tree %s%s - # surfaces in scene: %d, # textures in light map: %d", name, ".mul", _name, ".bsp", lightMapSet->getSurfaceCount(), _surfaceCount);
	return nullptr;
}

int GScene::readSurfaces(int file) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int32 viewWidth;
	int32 viewHeight;
	float fov;

	g_engine->getCamera()->getViewport(&viewWidth, &viewHeight, nullptr, nullptr, &fov);

	float halfWidth = (float)((double)viewWidth * 0.5);

	for (int32 i = 0; i < _surfaceCount; i++) {
		GSceneSurfaceRecord record;

		if (fileMgr->read(file, &record, 60, 1) != 1)
			return 0;

		GSceneSurface *surface = &_surfaces[i];

		memset(surface, 0, sizeof(GSceneSurface));
		surface->modelIndex = record.modelIndex;
		surface->lightMapU0 = record.lightMapU0;
		surface->lightMapV0 = record.lightMapV0;
		surface->lightMapUScale = record.lightMapUScale;
		surface->lightMapVScale = record.lightMapVScale;
		surface->flags = (uint16)record.flags;

		int quality;

		if ((record.flags & 1) != 0)
			quality = 2;
		else
			quality = ((~record.flags) >> 1) & 1;

		int format = (record.flags & 0x40) != 0 ? 6 : 1;

		record.textureName[31] = 0;

		int textureHandle = g_engine->loadTexture(record.textureName, 0, format, quality);

		surface->texture = g_engine->getTexture(textureHandle);

		GSurface *textureSurface = surface->texture->getSurface(0);
		float textureWidth = (float)textureSurface->getWidth();
		float textureHeight = (float)textureSurface->getHeight();
		float startU = -surface->lightMapU0 * textureWidth;
		float startV = -surface->lightMapV0 * textureHeight;
		float endU = textureWidth / surface->lightMapUScale + startU;
		float endV = textureHeight / surface->lightMapVScale + startV;
		int32 startUTexel = (int32)startU;
		int32 startVTexel = (int32)startV;
		int32 alignedStartU = startUTexel & ~7;
		int32 alignedStartV = startVTexel & ~7;
		int32 endUTexel = (int32)endU;
		int32 endVTexel = (int32)endV;

		surface->lightMapWidth = (uint16)(((endUTexel + 7) & 0xFFF8) - (startUTexel & 0xFFF8));
		surface->lightMapHeight = (uint16)(((endVTexel + 7) & 0xFFF8) - (startVTexel & 0xFFF8));

		double scaleU = (endU - startU) / (double)surface->lightMapWidth;

		surface->lightMapUScale = (float)(scaleU * surface->lightMapUScale);
		surface->lightMapVScale = (float)((endV - startV) / (double)surface->lightMapHeight * surface->lightMapVScale);
		surface->lightMapU0 = (startU - (float)alignedStartU) / textureWidth + surface->lightMapU0;
		surface->lightMapV0 = (startV - (float)alignedStartV) / textureHeight + surface->lightMapV0;

		uint16 largest = surface->lightMapWidth;

		if (surface->lightMapWidth < surface->lightMapHeight)
			largest = surface->lightMapHeight;

		if (largest == 0) {
			warning("GScene::readSurfaces(): the light map of surface %d is empty", i);
			surface->detailDistance = 1;
			continue;
		}

		surface->detailDistance = (uint32)(int64)(record.detailScale * halfWidth / (float)largest);
		if (surface->detailDistance == 0)
			surface->detailDistance = 1;
	}

	return 1;
}

void GScene::lockResources() {
	applyLockToResources(true);
}

void GScene::unlockResources() {
	applyLockToResources(false);
}

void GScene::applyLockToResources(bool lock) {
	if (_lightMapSet) {
		if (lock)
			_lightMapSet->lock();
		else
			_lightMapSet->unlock();
	}

	if (_chromeTexture) {
		if (lock)
			_chromeTexture->lock();
		else
			_chromeTexture->unlock();
	}

	for (int i = 0; i < 24; i++) {
		if (_skybox[i]) {
			if (lock)
				_skybox[i]->lock();
			else
				_skybox[i]->unlock();
		}
	}

	for (int i = 0; i < 6; i++) {
		if (_skyboxMask[i]) {
			GBitmap8 *mask = g_engine->getBitmap8Object(_skyboxMask[i]);

			if (lock)
				mask->lock();
			else
				mask->unlock();
		}
	}

	for (int32 i = 0; i < _surfaceCount; i++) {
		GTexture *texture = _surfaces[i].texture;

		if (lock)
			texture->lock();
		else
			texture->unlock();
	}
}

void GScene::releaseSkybox() {
	for (int i = 0; i < 6; i++)
		setSkyboxFace(i, nullptr);
}

int GScene::setModelVisible(const char *name, int visible) {
	touch();

	int index = findModel(name);
	if (index != -1)
		_modelVis[index] = visible != 0;

	return index;
}

void GScene::setAllModelsVisible(int visible) {
	touch();

	for (uint32 i = 0; i < _modelVis.size(); i++)
		_modelVis[i] = visible != 0;
}

void GScene::enableSurfFlags(const char *name, int flags, int enable) {
	touch();

	int model = findModel(name);
	if (model == -1)
		return;

	for (int32 i = 0; i < _surfaceCount; i++) {
		GSceneSurface *surface = &_surfaces[i];
		if (surface->modelIndex == model) {
			if (enable)
				surface->flags |= flags;
			else
				surface->flags &= ~(uint16)flags;
		}
	}
}

void GScene::setModelTexture(const char *name, GTexture *texture, bool unlockOld) {
	touch();

	int model = findModel(name);
	if (model == -1)
		return;

	for (int32 i = 0; i < _surfaceCount; i++) {
		GSceneSurface *surface = &_surfaces[i];
		if (surface->modelIndex == model) {
			if (_lockCount > 0 && unlockOld) {
				surface->texture->unlock();
				texture->lock();
			}

			surface->texture = texture;
			onSurfaceChanged((uint32)i);
		}
	}
}

void GScene::setLightMapName(const char *name) {
	const char *wanted = name;
	if (!wanted)
		wanted = _name;

	if (scumm_stricmp(_lightMapName.c_str(), wanted) == 0)
		return;

	touch();
	_lightMapName = wanted;

	GTexture *lightMapSet = loadLightMapSet(_lightMapName.c_str());

	transferLocks(_lightMapSet, lightMapSet);
	_lightMapSet = lightMapSet;

	for (int32 i = 0; i < _surfaceCount; i++)
		onSurfaceChanged((uint32)i);
}

void GScene::setChromeTexture(const char *name) {
	touch();

	GTexture *texture = findResource(name, ".bmp", 1);

	transferLocks(_chromeTexture, texture);
	_chromeTexture = texture;
}

void GScene::setSkyboxFace(int face, const char *name) {
	_skyboxSplit = needsSplitSkybox();

	if (_skybox[face]) {
		if (_skyboxSplit) {
			for (int quadrant = 0; quadrant < 4; quadrant++) {
				delete _skybox[face + 6 * quadrant];
				_skybox[face + 6 * quadrant] = nullptr;
			}
		} else {
			transferLocks(_skybox[face], nullptr);
			_skybox[face] = nullptr;
		}
	}

	if (_skyboxMask[face]) {
		GBitmap8 *oldMask = g_engine->getBitmap8Object(_skyboxMask[face]);

		transferLocks(oldMask, nullptr);
		_skyboxMask[face] = 0;
	}

	int format = g_engine->isHardwareRenderer() ? 1 : 0;

	if (!name)
		return;

	Common::String baseName(name);

	touch();

	if (!g_engine->getFileMgr()->fileExists((baseName + ".bmp").c_str()))
		return;

	int textureHandle = g_engine->loadTexture(baseName.c_str(), 1, format, 2);
	GTexture *texture = g_engine->getTexture(textureHandle);

	texture->addFlags(0x10);

	if (_skyboxSplit) {
		GSurface *source = texture->getSurface(0);
		int32 width = source->getWidth();
		int32 height = source->getHeight();
		int32 halfWidth = width / 2;
		int32 halfHeight = height / 2;
		Point zeroPoint(0, 0);

		for (int quadrant = 0; quadrant < 4; quadrant++) {
			Common::String quadrantName = baseName + Common::String::format("_SKYQUAD%d", quadrant);
			Rect sourceRect;

			if (quadrant == 0)
				sourceRect = Rect(0, 0, halfWidth, halfHeight);
			else if (quadrant == 1)
				sourceRect = Rect(halfWidth, 0, width, halfHeight);
			else if (quadrant == 2)
				sourceRect = Rect(0, halfHeight, halfWidth, height);
			else
				sourceRect = Rect(halfWidth, halfHeight, width, height);

			GTexture *quad = new GTexture(quadrantName.c_str(), format, 2);
			Point quadSize(halfWidth, halfHeight);

			quad->create(&quadSize, false);
			quad->copyFrom(texture, &zeroPoint, &sourceRect, nullptr);
			transferLocks(_skybox[face + 6 * quadrant], quad);
			_skybox[face + 6 * quadrant] = quad;
		}
	} else {
		transferLocks(_skybox[face], texture);
		_skybox[face] = texture;
	}

	int maskHandle = g_engine->loadBitmap8((baseName + "_mask").c_str());
	if (maskHandle) {
		GBitmap8 *oldMask = nullptr;

		if (_skyboxMask[face])
			oldMask = g_engine->getBitmap8Object(_skyboxMask[face]);

		transferLocks(oldMask, g_engine->getBitmap8Object(maskHandle));
		_skyboxMask[face] = maskHandle;
	}
}

bool GScene::hasModel(const char *name) {
	touch();
	return findModel(name) != -1;
}

int GScene::isModelVisible(const char *name) {
	touch();

	int model = findModel(name);
	if (model == -1)
		return 0;

	return _modelVis[model];
}

int GScene::forEachModel(GSceneModelCallback callback, void *argument) {
	touch();

	for (uint32 i = 0; i < _modelNames.size(); i++) {
		if (!callback(&_modelNames[i], _modelVis[i], argument))
			return 0;
	}

	return 1;
}

BoundingBox *GScene::getModelBounds(BoundingBox *out, const char *name) {
	touch();

	int model = findModel(name);
	BoundingBox bounds;

	for (int32 i = 0; i < _polygonCount; i++) {
		const BspPolygon *polygon = &_polygons[i];
		if (model != -1 && _surfaces[polygon->surface].modelIndex != model)
			continue;

		const uint16 *index = &_polygonVertexIndices[polygon->firstIndex];
		const uint16 *end = index + polygon->vertexCount;
		for (; index < end; index++) {
			const Vec3 *vertex = &_vertices[*index];
			if (!(vertex->z >= bounds.min.z))
				bounds.min.z = vertex->z;

			if (!(vertex->y >= bounds.min.y))
				bounds.min.y = vertex->y;

			if (!(vertex->x >= bounds.min.x))
				bounds.min.x = vertex->x;

			if (bounds.max.z < vertex->z)
				bounds.max.z = vertex->z;

			if (!(bounds.max.y >= vertex->y))
				bounds.max.y = vertex->y;

			if (!(bounds.max.x >= vertex->x))
				bounds.max.x = vertex->x;
		}
	}

	*out = bounds;
	return out;
}

int GScene::findModel(const char *name) {
	if (!name)
		return -1;

	Common::String key(name);

	key.toUppercase();

	int32 count = (int32)_modelNames.size();
	int32 first = 0;

	while (count > 0) {
		int32 half = count / 2;
		if (_modelNames[first + half] < key) {
			first = first + half + 1;
			count -= half + 1;
		} else {
			count = half;
		}
	}

	if (first == (int32)_modelNames.size())
		return -1;

	if (_modelNames[first] != key)
		return -1;

	return first;
}

Vec3 GScene::halfSum(const Vec3 &first, const Vec3 &second) {
	Vec3 result;

	result.x = (first.x + second.x) * 0.5f;
	result.y = (first.y + second.y) * 0.5f;
	result.z = (first.z + second.z) * 0.5f;
	return result;
}

void GScene::setQuad(GVertex *quad, const Vec3 &first, const Vec3 &second, const Vec3 &third, const Vec3 &fourth) {
	memset(quad, 0, 4 * sizeof(GVertex));
	quad[0].x = first.x;
	quad[0].y = first.y;
	quad[0].z = first.z;
	quad[1].x = second.x;
	quad[1].y = second.y;
	quad[1].z = second.z;
	quad[1].u = 1.0f;
	quad[2].x = third.x;
	quad[2].y = third.y;
	quad[2].z = third.z;
	quad[2].u = 1.0f;
	quad[2].v = 1.0f;
	quad[3].x = fourth.x;
	quad[3].y = fourth.y;
	quad[3].z = fourth.z;
	quad[3].v = 1.0f;
}

int GScene::pickScreenPoint(const Point *point, char *outModelName, char *outTextureName, int32 nameSize, Vec3 *outPoint) {
	Vec3 start;
	Vec3 end;

	touch();
	g_engine->unprojectScreenPoint(point, &start, &end);

	if (traceRay(&start, &end, outModelName, nameSize, outPoint, nullptr, nullptr, nullptr, outTextureName))
		return 1;

	const Vec3 *cameraPosition = g_engine->getCameraPosition();
	Vec3 direction;

	direction.x = start.x - cameraPosition->x;
	direction.y = start.y - cameraPosition->y;
	direction.z = start.z - cameraPosition->z;
	return pickSkybox(&direction, outModelName, nameSize, nullptr, outTextureName);
}

int GScene::traceRay(const Vec3 *start, const Vec3 *end, char *outModelName, int32 nameSize, Vec3 *outPoint, const char *modelName, uint32 *outTexel, int32 *outLightColor, char *outTextureName) {
	BspTraceEntry stack[kTraceStackSize];
	int32 top = 0;
	bool anyModel = true;
	int modelIndex = 0;
	Vec3 segmentStart = *start;
	Vec3 segmentEnd = *end;

	touch();

	if (modelName) {
		anyModel = false;
		modelIndex = findModel(modelName);
		if (modelIndex == -1)
			return 0;
	}

	if (_rootNode != 0xFFFF) {
		top = 1;
		stack[0] = BspTraceEntry(_rootNode, &segmentStart, &segmentEnd);
	}

	while (top != 0) {
		top--;

		BspTraceEntry entry = stack[top];
		int node = entry.node;

		segmentStart = entry.start;
		segmentEnd = entry.end;

		if (entry.kind == 1) {
			while (node != 0xFFFF) {
				const BspNode *bspNode = &_nodes[node];
				const Plane *plane = &_planes[bspNode->plane];
				float startDistance = segmentStart.y * plane->normal.y + segmentStart.x * plane->normal.x + segmentStart.z * plane->normal.z + plane->distance;
				float endDistance = segmentEnd.y * plane->normal.y + segmentEnd.x * plane->normal.x + segmentEnd.z * plane->normal.z + plane->distance;
				int startSide;
				int endSide;

				if (startDistance >= kSideTolerance)
					startSide = startDistance > -kSideTolerance;
				else
					startSide = -1;

				if (endDistance >= kSideTolerance)
					endSide = endDistance > -kSideTolerance;
				else
					endSide = -1;

				if (startSide != 0) {
					if (startSide == endSide) {
						if (startSide >= 0)
							node = bspNode->frontChild;
						else
							node = bspNode->backChild;

						continue;
					}
				} else if (endSide == 0) {
					break;
				}

				if (top + 2 > kTraceStackSize) {
					warning("GScene::traceRay(): the trace stack of %d entries is full", kTraceStackSize);
					return 0;
				}

				float deltaY = segmentEnd.y - segmentStart.y;
				float deltaZ = segmentEnd.z - segmentStart.z;
				float fraction = startDistance / (startDistance - endDistance);
				Vec3 split;

				split.x = (segmentEnd.x - segmentStart.x) * fraction + segmentStart.x;
				split.y = deltaY * fraction + segmentStart.y;
				split.z = deltaZ * fraction + segmentStart.z;

				if (startSide <= endSide) {
					if (bspNode->frontChild != 0xFFFF) {
						stack[top] = BspTraceEntry(bspNode->frontChild, &split, &segmentEnd);
						top++;
					}

					stack[top] = BspTraceEntry(node, &split, -1);
					top++;
					node = bspNode->backChild;
					segmentEnd = split;
				} else {
					if (bspNode->backChild != 0xFFFF) {
						stack[top] = BspTraceEntry(bspNode->backChild, &split, &segmentEnd);
						top++;
					}

					stack[top] = BspTraceEntry(node, &split, 1);
					top++;
					node = bspNode->frontChild;
				}
			}

			continue;
		}

		const BspNode *bspNode = &_nodes[node];
		const Plane *plane = &_planes[bspNode->plane];
		const BspPolygon *polygon;
		int32 polygonCount;

		if (entry.side > 0) {
			polygon = &_polygons[bspNode->frontPolygonStart];
			polygonCount = bspNode->frontPolygonCount;
		} else {
			polygon = &_polygons[bspNode->backPolygonStart];
			polygonCount = bspNode->backPolygonCount;
		}

		for (int i = 0; i < polygonCount; i++, polygon++) {
			if (!anyModel && _surfaces[polygon->surface].modelIndex != modelIndex)
				continue;

			if (!intersectPolygon(&entry.start, polygon, plane, outTexel, outLightColor, nameSize, outTextureName))
				continue;

			if (outPoint)
				*outPoint = entry.start;

			if (outModelName)
				Gk3Engine::copyStringToBuffer(outModelName, _modelNames[_surfaces[polygon->surface].modelIndex], nameSize);

			return 1;
		}
	}

	return 0;
}

int GScene::intersectPolygon(const Vec3 *point, const BspPolygon *polygon, const Plane *plane, uint32 *outTexel, int32 *outLightColor, int32 nameSize, char *outTextureName) {
	const GSceneSurface *surface = &_surfaces[polygon->surface];
	GTexture *texture = surface->texture;

	if (!_modelVis[surface->modelIndex])
		return 0;

	int32 triangleCount = polygon->vertexCount - 2;
	if (triangleCount <= 0)
		return 0;

	Vec2 hitUv = Vec2::zero;
	bool hit = false;

	for (int i = 0; i < triangleCount; i++) {
		int32 first = polygon->firstIndex;
		Vec3 triangle[3];
		Vec2 uvs[3];

		triangle[0] = _vertices[_polygonVertexIndices[first]];
		triangle[1] = _vertices[_polygonVertexIndices[first + i + 1]];
		triangle[2] = _vertices[_polygonVertexIndices[first + i + 2]];
		uvs[0] = _uvs[_polygonUvIndices[first]];
		uvs[1] = _uvs[_polygonUvIndices[first + i + 1]];
		uvs[2] = _uvs[_polygonUvIndices[first + i + 2]];

		if (!Gk3Engine::pointInTriangle(point, triangle, plane, uvs, &hitUv))
			continue;

		if (outTextureName)
			Gk3Engine::copyStringTruncating(outTextureName, texture->getName(), nameSize, -1);

		GSurface *textureSurface = texture->getSurface(0);
		if ((textureSurface->getFlags() & GSurface::kFlagTransparent) == 0 && (surface->flags & 0x10) == 0 && !outTexel) {
			hit = true;
			break;
		}

		int32 width = textureSurface->getWidth();
		int32 height = textureSurface->getHeight();
		int32 texelX = (int32)(float)((double)width * hitUv.x) & (width - 1);
		int32 texelY = (int32)(float)((double)height * hitUv.y) & (height - 1);
		if (!textureSurface->isTransparentAt(texelX, texelY)) {
			uint32 pixel = textureSurface->getPixel(texelX, texelY);

			if (outTexel)
				*outTexel = pixel;

			hit = true;
			break;
		}
	}

	if (!hit)
		return 0;

	if (!outLightColor)
		return 1;

	if (!_lightMapSet) {
		*outLightColor = 0xFFFFFF;
		return 1;
	}

	GSurface *lightMap = _lightMapSet->getSurface(polygon->surface);
	int32 lightMapWidth = lightMap->getWidth();
	int32 lightMapHeight = lightMap->getHeight();
	float u = (float)(((double)(hitUv.x + surface->lightMapU0) * surface->lightMapUScale) * (double)lightMapWidth);
	float v = (float)(((double)(hitUv.y + surface->lightMapV0) * surface->lightMapVScale) * (double)lightMapHeight);
	int32 x0 = (int32)u;
	int32 y0 = (int32)v;
	float fractionX = u - (float)x0;
	float fractionY = v - (float)y0;
	int32 x1 = (int32)(int64)(u + 1.0f);
	int32 y1 = (int32)(int64)(v + 1.0f);

	if (x0 >= 0) {
		if (x0 > lightMapWidth - 1)
			x0 = lightMapWidth - 1;
	} else {
		x0 = 0;
	}

	if (y0 >= 0) {
		if (y0 > lightMapHeight - 1)
			y0 = lightMapHeight - 1;
	} else {
		y0 = 0;
	}

	if (x1 >= 0) {
		if (x1 > lightMapWidth - 1)
			x1 = lightMapWidth - 1;
	} else {
		x1 = 0;
	}

	if (y1 >= 0) {
		if (y1 > lightMapHeight - 1)
			y1 = lightMapHeight - 1;
	} else {
		y1 = 0;
	}

	uint32 pixel00 = lightMap->getPixel(x0, y0);
	uint32 pixel01 = lightMap->getPixel(x0, y1);
	uint32 pixel10 = lightMap->getPixel(x1, y0);
	uint32 pixel11 = lightMap->getPixel(x1, y1);
	float inverseY = 1.0f - fractionY;
	float inverseX = 1.0f - fractionX;
	float red = ((float)(pixel10 & 0xFF) * inverseY + (float)(pixel11 & 0xFF) * fractionY) * fractionX + ((float)(pixel00 & 0xFF) * inverseY + (float)(pixel01 & 0xFF) * fractionY) * inverseX;
	float green = ((float)((pixel10 >> 8) & 0xFF) * inverseY + (float)((pixel11 >> 8) & 0xFF) * fractionY) * fractionX + ((float)((pixel00 >> 8) & 0xFF) * inverseY + (float)((pixel01 >> 8) & 0xFF) * fractionY) * inverseX;
	float blue = ((float)((pixel10 >> 16) & 0xFF) * inverseY + (float)((pixel11 >> 16) & 0xFF) * fractionY) * fractionX + ((float)((pixel00 >> 16) & 0xFF) * inverseY + (float)((pixel01 >> 16) & 0xFF) * fractionY) * inverseX;

	*outLightColor = (int32)((uint8)(int)red | ((uint8)(int)green << 8) | ((uint8)(int)blue << 16));
	return 1;
}

void GScene::drawSkybox() {
	const Vec3 *eye = g_engine->getCamera()->getEyePos();
	Matrix4x3 rotation = Matrix4x3::identity;
	Vec3 world[8];
	Vec3 view[8];

	rotation.rotateY(_azimuth * kDegreesToRadians);
	rotation.transformPoints(&world[0].x, &kSkyboxCubeVertices[0].x, 8, 12);

	for (int i = 0; i < 8; i++) {
		world[i].x = eye->x + world[i].x;
		world[i].y = eye->y + world[i].y;
		world[i].z = eye->z + world[i].z;
	}

	g_engine->getModelDrawState()->viewMatrix.transformPoints(&view[0].x, &world[0].x, 8, 12);

	for (int face = 0; face < 6; face++) {
		const int *corner = kSkyboxFaceCorners[face];
		const Vec3 &first = view[corner[0]];
		const Vec3 &second = view[corner[1]];
		const Vec3 &third = view[corner[2]];
		const Vec3 &fourth = view[corner[3]];
		GVertex quad[100];

		if (_skyboxSplit) {
			Vec3 firstSecond = halfSum(second, first);
			Vec3 firstFourth = halfSum(fourth, first);
			Vec3 secondThird = halfSum(third, second);
			Vec3 thirdFourth = halfSum(fourth, third);
			Vec3 center = halfSum(thirdFourth, firstSecond);

			if (_skybox[face]) {
				setQuad(quad, first, firstSecond, center, firstFourth);
				drawSkyboxFace(face, quad, 4);
			}

			if (_skybox[face + 6]) {
				setQuad(quad, firstSecond, second, secondThird, center);
				drawSkyboxFace(face + 6, quad, 4);
			}

			if (_skybox[face + 12]) {
				setQuad(quad, firstFourth, center, thirdFourth, fourth);
				drawSkyboxFace(face + 12, quad, 4);
			}

			if (_skybox[face + 18]) {
				setQuad(quad, center, secondThird, third, thirdFourth);
				drawSkyboxFace(face + 18, quad, 4);
			}
		} else if (_skybox[face]) {
			setQuad(quad, first, second, third, fourth);
			drawSkyboxFace(face, quad, 4);
		}
	}
}

int GScene::pickSkybox(const Vec3 *direction, char *outName, int32 outNameSize, uint32 *outColor, char *outBitmapName) {
	Matrix4x3 rotation = Matrix4x3::identity;
	Vec3 rotated;

	rotation.rotateY(_azimuth * -kDegreesToRadians);
	rotation.transformPoints(&rotated.x, &direction->x, 1, 12);

	double absoluteX = fabs(rotated.x);
	double absoluteY = fabs(rotated.y);
	double absoluteZ = fabs(rotated.z);
	int selector = 0;

	if (absoluteX == 0.0 && absoluteY == 0.0 && absoluteZ == 0.0) {
		warning("GScene::pickSkybox(): the direction is the zero vector");
		return 0;
	}

	if (absoluteX > absoluteY)
		selector = 4;

	if (absoluteX > absoluteZ)
		selector |= 2;

	if (absoluteY > absoluteZ)
		selector |= 1;

	int face;
	float u;
	float v;

	switch (selector) {
	case 0:
	case 4:
		u = (float)((rotated.x / rotated.z + 1.0) * 0.5);

		if (rotated.z > 0.0f) {
			face = 3;
			v = (float)((1.0 - rotated.y / rotated.z) * 0.5);
		} else {
			face = 2;
			v = (float)((rotated.y / rotated.z + 1.0) * 0.5);
		}

		break;

	case 1:
	case 3:
		u = (float)((1.0 - rotated.z / rotated.y) * 0.5);

		if (rotated.y > 0.0f) {
			face = 4;
			v = (float)((rotated.x / rotated.y + 1.0) * 0.5);
		} else {
			face = 5;
			v = (float)((1.0 - rotated.x / rotated.y) * 0.5);
		}

		break;

	case 6:
	case 7:
		u = (float)((1.0 - rotated.z / rotated.x) * 0.5);

		if (rotated.x <= 0.0f) {
			face = 0;
			v = (float)((rotated.y / rotated.x + 1.0) * 0.5);
		} else {
			face = 1;
			v = (float)((1.0 - rotated.y / rotated.x) * 0.5);
		}

		break;

	default:
		return 0;
	}

	if (!_skyboxMask[face])
		return 0;

	GBitmap8 *bitmap = g_engine->getBitmap8Object(_skyboxMask[face]);
	int32 y = (int32)((float)bitmap->getHeight() * v);
	int32 x = (int32)((float)bitmap->getWidth() * u);
	int pixel = bitmap->getPixel(x, y);
	if (!pixel)
		return 0;

	Common::String skyboxName = Common::String::format("Skybox_%d", pixel);

	Gk3Engine::copyStringTruncating(outName, skyboxName.c_str(), outNameSize, -1);

	if (outBitmapName) {
		if (_skybox[face])
			Gk3Engine::copyStringTruncating(outBitmapName, _skybox[face]->getName(), outNameSize, -1);
		else
			Gk3Engine::copyStringTruncating(outBitmapName, bitmap->getName(), outNameSize, -1);
	}

	if (outColor) {
		if (_skybox[face]) {
			GSurface *surface = _skybox[face]->getSurface(0);
			int32 colorX = (int32)((float)surface->getWidth() * u);
			int32 colorY = (int32)((float)surface->getHeight() * v);

			*outColor = surface->getPixel(colorX, colorY);
			return 1;
		}

		*outColor = 0;
	}

	return 1;
}

} // End of namespace Gk3
