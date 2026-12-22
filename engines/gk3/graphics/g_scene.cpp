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
#include "gk3/config/g_config_file.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/graphics/g_bitmap8.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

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
	if (g_engine->isHardwareRenderer())
		warning("GScene::needsSplitSkybox(): the hardware renderer is not implemented");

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

} // End of namespace Gk3
