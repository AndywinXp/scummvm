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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/soft_raster_state.h"

namespace Gk3 {

GScene *Gk3Engine::getScene(int handle) {
	int32 index = handle & 0xFFFF;
	if (index >= _sceneTable->getCount())
		error("Gk3Engine::getScene(): the handle %d is outside the table of %d entries", handle, _sceneTable->getCount());

	return (GScene *)getHandleObject(_sceneTable, handle, "getScene");
}

int Gk3Engine::loadScene(const char *name, const char *lightMapName, int loadNow) {
	int32 index;
	GScene *scene = (GScene *)_sceneTable->findByName(name, &index);
	if (scene) {
		scene->setLightMapName(lightMapName);
	} else {
		if (_hardwareRenderer)
			warning("Gk3Engine::loadScene(): the hardware scene renderer is not implemented");

		scene = new GSceneSW(name, lightMapName);

		if (index == -1)
			index = _sceneTable->add(scene);
		else
			_sceneTable->setAtGrow(index, scene);
	}

	if (loadNow)
		scene->load();

	return makeResourceHandle(scene, index);
}

int Gk3Engine::loadSceneHandle(const char *name, int loadNow) {
	return loadScene(name, nullptr, loadNow);
}

bool Gk3Engine::hasSceneModel(int scene, const char *name) {
	return getScene(scene)->hasModel(name);
}

int Gk3Engine::isSceneModelVisible(int scene, const char *name) {
	return getScene(scene)->isModelVisible(name);
}

int Gk3Engine::lockScene(int scene) {
	return getScene(scene)->lock();
}

int Gk3Engine::unlockScene(int scene) {
	return getScene(scene)->unlock();
}

void Gk3Engine::unloadSceneIfUnlocked(int scene) {
	GScene *object = getScene(scene);
	if (object->getLockCount() <= 0)
		object->unload();
}

void Gk3Engine::getSceneName(int scene, char *buffer, int32 size) {
	copyStringTruncating(buffer, getScene(scene)->getName(), size, -1);
}

int Gk3Engine::pickSceneScreenPoint(int scene, const Point *point, char *outModelName, char *outTextureName, int32 nameSize, Vec3 *outPoint) {
	return getScene(scene)->pickScreenPoint(point, outModelName, outTextureName, nameSize, outPoint);
}

int Gk3Engine::traceSceneRay(int scene, const Vec3 *start, const Vec3 *end, char *outModelName, int32 nameSize, Vec3 *outPoint, const char *modelName, uint32 *outTexel, int32 *outLightColor, char *outTextureName) {
	return getScene(scene)->traceRay(start, end, outModelName, nameSize, outPoint, modelName, outTexel, outLightColor, outTextureName);
}

void Gk3Engine::setSceneLightMapName(int scene, const char *name) {
	getScene(scene)->setLightMapName(name);
	onSceneChanged(scene);
}

void Gk3Engine::setSceneModelTexture(int scene, const char *modelName, int texture) {
	GTexture *object = getTexture(texture);
	if (!object) {
		warning("Gk3Engine::setSceneModelTexture(): the texture handle %d is invalid", texture);
		return;
	}

	getScene(scene)->setModelTexture(modelName, object, true);
	onSceneChanged(scene);
}

void Gk3Engine::reloadScene(int scene) {
	GScene *object = getScene(scene);
	int lockCount = object->getLockCount();

	while (object->getLockCount() > 0)
		object->unlock();

	getScene(scene)->reload();

	for (int i = 0; i < lockCount; i++)
		object->lock();

	onSceneChanged(scene);
}

void Gk3Engine::renderScene(int scene, int argument) {
	if (!getRasterState()->sceneDepth)
		error("Attempt to render without calling StartRender");

	getScene(scene)->render(argument);
}

void Gk3Engine::unloadUnlockedScenes() {
	for (int32 i = 0; i < _sceneTable->getCount(); i++) {
		GScene *object = (GScene *)*_sceneTable->elementAt(i);
		if (object && object->getLockCount() <= 0)
			object->unload();
	}
}

BoundingBox *Gk3Engine::getSceneModelBounds(BoundingBox *out, int scene, const char *name) {
	BoundingBox bounds;

	getScene(scene)->getModelBounds(&bounds, name);
	*out = bounds;
	return out;
}

void Gk3Engine::setAllSceneModelsVisible(int scene, int visible) {
	getScene(scene)->setAllModelsVisible(visible);
	onSceneChanged(scene);
}

void Gk3Engine::setSceneModelVisible(int scene, const char *modelName, int visible) {
	GScene *object = getScene(scene);
	if (object->isModelVisible(modelName) != visible) {
		object->setModelVisible(modelName, visible);
		onSceneChanged(scene);
	}
}

void Gk3Engine::invalidateSceneTexture(int scene, int texture) {
	GScene *object = getScene(scene);
	GTexture *textureObject = getTexture(texture);
	if (!textureObject) {
		warning("Gk3Engine::invalidateSceneTexture(): the texture handle %d is invalid", texture);
		return;
	}

	object->invalidateTexture(textureObject);
	onSceneChanged(scene);
}

void Gk3Engine::rebuildSceneSurfaces(int scene) {
	getScene(scene)->rebuildSurfaces();
}

void Gk3Engine::uploadSceneLightmaps(int scene) {
	getScene(scene)->uploadLightmaps();
}

} // End of namespace Gk3
