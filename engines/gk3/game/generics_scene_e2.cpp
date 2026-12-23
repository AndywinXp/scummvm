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

#include "gk3/gk3.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/actor_spec.h"
#include "gk3/game/animator.h"
#include "gk3/game/generic_warper.h"
#include "gk3/game/generics.h"
#include "gk3/game/model_object.h"
#include "gk3/game/position.h"
#include "gk3/game/position_spec.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/model_spec.h"
#include "gk3/interface/app.h"

namespace Gk3 {

SceneData *Generics::getCurrentSceneData(const char *function) {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene || !scene->getSceneData()) {
		warning("%s(): there is no current scene", function);
		return nullptr;
	}

	return scene->getSceneData();
}

int Generics::buildModelLodKeys(const char *modelName, float dist, float error, int numLevels) {
	int model = Gk3Engine::getModelHandleByName(modelName);
	if (model) {
		g_engine->buildModelLodKeys(model, error, numLevels);
		g_engine->setModelLodDistance(model, dist);
		return 0;
	}

	return 1;
}

int Generics::dumpModel(const char *modelName) {
	int result = 1;
	int handle = Gk3Engine::getSceneModelHandleByName(modelName);
	if (handle) {
		GModel *model = g_engine->getModel(handle);
		const char *name = model->getName();
		if (Gk3Engine::stringsEqualIgnoreCase(modelName, name)) {
			ReportScope scope(__FILE__, __LINE__, 7, nullptr);

			scope.print("Dumping model '%s'...\n\n", name);
			model->touch();

			for (int32 mesh = 0; mesh < model->getMeshCount(); mesh++) {
				scope.print("\n--- Mesh %d ---\n", mesh);
				scope.indent();

				for (int32 group = 0; group < model->getMeshGroupCount(mesh); group++) {
					scope.print("--- Group %d: vertices = %d ---\n\n", group, model->getMeshGroupVertexCount(mesh, group));
					scope.indent();

					for (int32 vertex = 0; vertex < model->getMeshGroupVertexCount(mesh, group); vertex++) {
						model->touch();
						const Vec3 *vertices = model->getMesh(mesh)->getGroupVertexArray(group);

						scope.print("(%f, %f, %f)\n", vertices[vertex].x, vertices[vertex].y, vertices[vertex].z);
					}

					scope.unindent();
				}

				scope.unindent();
				model->touch();
			}

			result = 0;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Unable to find model '%s' - GEngine returned '%s' instead", modelName, name);
		}
	}

	return result;
}

int Generics::dumpModelNames() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	Common::StableMap<Common::String, int, StringLessNoCase> names;

	scope.print("Dumping model names...\n\n");

	SceneData *sceneData = getCurrentSceneData("Generics::dumpModelNames");
	if (!sceneData)
		return 1;

	const StdDeque<ModelObject *> &objects = sceneData->getModelObjects();
	for (uint32 i = 0; i < objects.size(); i++) {
		Common::String name = objects[i]->getName();
		if (names.find(name) == names.end())
			names[name] = 0;
	}

	for (Common::StableMap<Common::String, int, StringLessNoCase>::iterator it = names.begin(); it != names.end(); ++it)
		scope.print("%s\n", it->first.c_str());

	return 0;
}

int Generics::dumpSceneModelNames() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	Common::StableMap<Common::String, int, StringLessNoCase> names;

	scope.print("Dumping scene model names...\n\n");

	SceneData *sceneData = getCurrentSceneData("Generics::dumpSceneModelNames");
	if (!sceneData)
		return 1;

	GScene *graphicsScene = g_engine->getScene(sceneData->getGraphicsScene());

	graphicsScene->touch();

	const Common::Array<Common::String> &modelNames = graphicsScene->getModelNames();
	for (uint32 i = 0; i < modelNames.size(); i++) {
		graphicsScene->touch();

		if (names.find(modelNames[i]) == names.end())
			names[modelNames[i]] = 0;
	}

	for (Common::StableMap<Common::String, int, StringLessNoCase>::iterator it = names.begin(); it != names.end(); ++it)
		scope.print("%s\n", it->first.c_str());

	return 0;
}

int Generics::doesModelExist(int *out, const char *modelName) {
	*out = 0;

	SceneData *sceneData = getCurrentSceneData("Generics::doesModelExist");
	if (!sceneData)
		return 0;

	const StdDeque<ModelObject *> &objects = sceneData->getModelObjects();
	for (uint32 i = 0; i < objects.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(objects[i]->getName(), modelName)) {
			*out = 1;
			break;
		}
	}

	return 0;
}

int Generics::doesSceneModelExist(int *out, const char *modelName) {
	*out = 0;

	SceneData *sceneData = getCurrentSceneData("Generics::doesSceneModelExist");
	if (!sceneData)
		return 0;

	*out = g_engine->hasSceneModel(sceneData->getGraphicsScene(), modelName);
	return 0;
}

int Generics::doesActorExist(int *out, const char *actorName) {
	*out = 0;

	int noun = Gk3Engine::getNounByName(actorName);
	if (noun && Gk3Engine::hasAnimator() && g_engine->getApp()->getAnimator()->findActorById(noun))
		*out = 1;

	return 0;
}

int Generics::addModel(int preload, const char *modelSpec) {
	if (Gk3Engine::hasValidSceneData()) {
		ModelSpec spec;
		uint32 size = strlen(modelSpec) + 1;
		char *buffer = new char[size];

		Common::strlcpy(buffer, modelSpec, size);
		bool parsed = SifData::parseModelSpec(buffer, &spec);
		delete[] buffer;

		if (parsed) {
			if (preload) {
				spec.preload();
			} else {
				SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();

				sceneData->addModel(&spec);

				if (!spec.initAnim.empty()) {
					ModelObject *object = sceneData->getModelFromName(spec.model.c_str());
					if (object) {
						int anim = g_engine->loadAnimHandle(spec.initAnim.c_str(), -1, 0);

						g_engine->initAnimModel(anim, object->getHandle());
						g_engine->unloadAnimIfUnlocked(anim);
					}
				}
			}
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Error: unable to process modelDesc '%s' for AddModel()", modelSpec);
		}
	}

	return 0;
}

int Generics::addActor(int preload, const char *actorSpec) {
	if (Gk3Engine::hasValidSceneData()) {
		ActorSpec spec;
		uint32 size = strlen(actorSpec) + 1;
		char *buffer = new char[size];

		Common::strlcpy(buffer, actorSpec, size);
		bool parsed = SifData::parseActorSpec(buffer, &spec);
		delete[] buffer;

		if (parsed) {
			if (preload) {
				spec.preload();
			} else {
				SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();

				sceneData->addActor(&spec);

				ModelObject *object = sceneData->getModelFromNoun(spec.noun);

				if (!spec.initAnim.empty()) {
					if (object) {
						int anim = g_engine->loadAnimHandle(spec.initAnim.c_str(), -1, 0);

						g_engine->initAnimModel(anim, object->getHandle());
						g_engine->unloadAnimIfUnlocked(anim);
					} else {
						warning("Generics::addActor(): the actor noun %d has no model object", spec.noun);
					}
				}
			}
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Error: unable to process actorDesc '%s' for AddActor()", actorSpec);
		}
	}

	return 0;
}

int Generics::addPosition(int preload, const char *positionSpec) {
	if (Gk3Engine::hasValidSceneData()) {
		PositionSpec spec;
		uint32 size = strlen(positionSpec) + 1;
		char *buffer = new char[size];

		Common::strlcpy(buffer, positionSpec, size);
		bool parsed = SifData::parsePositionSpec(buffer, &spec);
		delete[] buffer;

		if (parsed) {
			if (!preload)
				g_engine->getCurrentScene()->getSceneData()->addPosition(&spec);
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Error: unable to process PositionDesc '%s' for AddPosition()", positionSpec);
		}
	}

	return 0;
}

int Generics::setHitTestModelEnabled(const char *modelName, bool enable) {
	ModelObject *object = Gk3Engine::getModelObjectByName(modelName);
	if (object) {
		object->setHitTestEnabled(enable);
		return 0;
	}

	return 1;
}

int Generics::setModelShadowEnabled(const char *modelName, bool enable) {
	ModelObject *object = Gk3Engine::getModelObjectByName(modelName);
	if (object) {
		object->setShadowEnabled(enable);
		return 0;
	}

	return 1;
}

int Generics::isModelVisible(int *out, const char *modelName) {
	*out = 0;

	int model = Gk3Engine::getSceneModelHandleByName(modelName);
	if (model) {
		*out = g_engine->isModelVisible(model) != 0;
		return 0;
	}

	return 1;
}

int Generics::setModelAmbientRange(const char *modelName, float range) {
	int model = Gk3Engine::getSceneModelHandleByName(modelName);
	if (model) {
		if (range < 0.0 || range > 1.0) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: range of %.3f not between 0.0 and 1.0 for model ambient", range);
		} else {
			g_engine->setModelSWAmbientRange(model, range);
			return 0;
		}
	}

	return 1;
}

int Generics::setModelLighting(const char *modelName, float ambient, int r, int g, int b) {
	int handle = Gk3Engine::getSceneModelHandleByName(modelName);
	if (handle) {
		GModelX *model = static_cast<GModelX *>(g_engine->getModel(handle));

		model->_dirtyFlags |= 2;
		model->_fixedLighting = true;

		if (g_engine->isSoftwareRenderer()) {
			if (model->_swAmbientRange != ambient) {
				model->_swAmbientRange = ambient;
				model->_dirtyFlags |= 2;
			}
		} else if (model->_ambientRange != ambient) {
			model->_ambientRange = ambient;
			model->_dirtyFlags |= 2;
		}

		Vec3 color;

		color.x = (float)((double)r * 0.001953125);
		color.y = (float)((double)g * 0.001953125);
		color.z = (float)((double)b * 0.001953125);
		model->setLightColor(&color);
		return 0;
	}

	return 1;
}

int Generics::setModelShadowTexture(int preload, const char *modelName, const char *textureName) {
	int model = Gk3Engine::getSceneModelHandleByName(modelName);
	if (!model)
		return 1;

	if (preload == 1)
		g_engine->getModel(model)->load();

	if (!textureName || !*textureName) {
		if (!preload) {
			g_engine->setModelShadowEnabled(model, false);
			g_engine->setModelShadowTexture(model, 0);
		}

		return 0;
	}

	int texture = Gk3Engine::getTextureHandleByName(textureName);
	if (texture) {
		if (preload) {
			g_engine->getTexture(texture)->load();
		} else {
			g_engine->setModelShadowEnabled(model, true);
			g_engine->setModelShadowTexture(model, texture);
		}

		return 0;
	}

	return 1;
}

int Generics::isSceneModelVisible(int *out, const char *modelName) {
	int result = 0;
	int exists;

	doesSceneModelExist(&exists, modelName);
	if (!exists) {
		if (Gk3Engine::isDeveloperMode())
			warning("Scene model '%s' does not exist in scene", modelName);

		result = 1;
	}

	SceneData *sceneData = getCurrentSceneData("Generics::isSceneModelVisible");
	if (!sceneData)
		return 1;

	*out = g_engine->isSceneModelVisible(sceneData->getGraphicsScene(), modelName);
	return result;
}

int Generics::showHideModelCallback(int handle, void *argument) {
	g_engine->setModelVisible(handle, argument != nullptr);
	return 1;
}

int Generics::setAllModelsVisible(uint8 visible) {
	return g_engine->forEachModelHandle(showHideModelCallback, (void *)(uintptr)visible) == 0;
}

int Generics::setModelVisible(const char *modelName, uint8 visible) {
	int model = Gk3Engine::getSceneModelHandleByName(modelName);
	if (model) {
		g_engine->setModelVisible(model, visible != 0);
		return 0;
	}

	return 1;
}

int Generics::setModelGroupVisible(const char *groupName, uint8 visible) {
	if (!getCurrentSceneData("Generics::setModelGroupVisible"))
		return 1;

	if (g_engine->getCurrentScene()->setModelGroupVisible(groupName, visible != 0))
		return 0;

	if (Gk3Engine::isDeveloperMode())
		warning("Model group '%s' does not exist in scene", groupName);

	return 1;
}

int Generics::setSceneModelVisible(const char *modelName, uint8 visible) {
	int result = 0;
	int exists;

	doesSceneModelExist(&exists, modelName);
	if (!exists) {
		if (Gk3Engine::isDeveloperMode())
			warning("Scene model '%s' does not exist in scene", modelName);

		result = 1;
	}

	SceneData *sceneData = getCurrentSceneData("Generics::setSceneModelVisible");
	if (!sceneData)
		return 1;

	g_engine->setSceneModelVisible(sceneData->getGraphicsScene(), modelName, visible);
	return result;
}

int Generics::callSceneFunction(const Notify *wait, const char *parameter) {
	if (!getCurrentSceneData("Generics::callSceneFunction"))
		return 0;

	g_engine->getCurrentScene()->callSceneFunction(const_cast<Notify *>(wait), parameter);
	return 0;
}

int Generics::dumpLocations() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping locations...\n\n");

	for (int i = 0; i <= 84; i++) {
		if (Gk3Engine::isValidLocation(i) && i)
			scope.print("Location '%s' is %s\n", Gk3Engine::locationToCode(i), Gk3Engine::locationToName(i));
	}

	return 0;
}

int Generics::dumpPosition(const char *positionName) {
	int result = 1;
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping position...\n\n");

	Position *position = Gk3Engine::getPositionByName(positionName);
	if (position) {
		position->dump(&scope);
		result = 0;
	}

	return result;
}

int Generics::dumpPositions() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping positions...\n\n");

	SceneData *sceneData = getCurrentSceneData("Generics::dumpPositions");
	if (!sceneData)
		return 1;

	Common::StableMap<Common::String, Position *, StringLessNoCase> &positions = sceneData->getPositions();
	for (Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator it = positions.begin(); it != positions.end(); ++it) {
		scope.print("%s: ", it->first.c_str());
		it->second->dumpBrief(&scope);
		scope.print("\n");
	}

	return 0;
}

int Generics::dumpTimes() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	scope.print("Dumping time blocks...\n\n");

	for (int i = 0; i <= 17; i++) {
		if (Gk3Engine::isValidTimeblock(i) && i)
			scope.print("Time '%s' is %s\n", Gk3Engine::timeblockToCode(i), Gk3Engine::timeblockToName(i));
	}

	return 0;
}

int Generics::reEnter(const Notify *wait) {
	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();

	warpToLocationAndTime(wait, stageMgr->getCurrentLocation(), stageMgr->getCurrentTime(), true);
	return 0;
}

int Generics::setAspectRatio(float ratio) {
	Scene *scene = g_engine->getCurrentScene();
	if (scene)
		scene->setAspectRatio(ratio);

	return 0;
}

int Generics::setGlobalLight(float x, float y, float z) {
	Vec3 rgb;

	rgb.x = x;
	rgb.y = y;
	rgb.z = z;
	g_engine->setGlobalLight(&rgb);
	return refreshScreen();
}

int Generics::setLocation(const Notify *wait, const char *location) {
	int locationId = Gk3Engine::getLocationByName(location, true);
	if (locationId) {
		warpToLocation(wait, locationId, false);
		return 0;
	}

	return 1;
}

int Generics::setLocationTime(const Notify *wait, const char *location, const char *gameTime) {
	int locationId = Gk3Engine::getLocationByName(location, true);
	if (locationId) {
		int timeblock = Gk3Engine::getTimeblockByName(gameTime);
		if (timeblock) {
			warpToLocationAndTime(wait, locationId, timeblock, false);
			return 0;
		}
	}

	return 1;
}

int Generics::setScene(int preload, const char *sceneName, bool noPreloadTextures) {
	Scene *scene = g_engine->getCurrentScene();
	if (scene) {
		int handle = Gk3Engine::getSceneHandleByName(sceneName, true);
		if (handle) {
			if (preload) {
				g_engine->lockScene(handle);
				g_engine->unlockScene(handle);
			} else {
				scene->setGraphicsScene(handle, noPreloadTextures);
			}

			return 0;
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: no current scene!");
	}

	return 1;
}

int Generics::setTime(const Notify *wait, const char *gameTime) {
	int timeblock = Gk3Engine::getTimeblockByName(gameTime);
	if (timeblock) {
		warpToTime(wait, timeblock, false);
		return 0;
	}

	return 1;
}

int Generics::uploadSceneLightmaps(int preload, const char *sceneName) {
	Scene *scene = g_engine->getCurrentScene();
	if (scene) {
		int handle = Gk3Engine::getSceneHandleByName(sceneName, true);
		if (handle) {
			if (preload) {
				g_engine->lockScene(handle);
				g_engine->unlockScene(handle);
			} else {
				g_engine->uploadSceneLightmaps(handle);
			}

			return 0;
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: no current scene!");
	}

	return 1;
}

int Generics::warp(const Notify *wait, const char *locationAndTime, bool quiet, int flag) {
	int location = 0;
	int time = 0;
	int result = 1;
	char *scan = const_cast<char *>(locationAndTime);
	while (Common::isSpace(*scan))
		scan++;

	if (Common::isAlpha(*scan)) {
		scan = Gk3Engine::parseLocationPrefix(scan, &location);
		scan = Gk3Engine::parseTimeblockPrefix(scan, &time);
	} else if (Common::isDigit(*scan)) {
		scan = Gk3Engine::parseTimeblockPrefix(scan, &time);
		scan = Gk3Engine::parseLocationPrefix(scan, &location);
	}

	if (scan) {
		if (location) {
			result = 0;

			if (time)
				warpToLocationAndTime(wait, location, time, flag != 0);
			else
				warpToLocation(wait, location, flag != 0);
		} else if (time) {
			warpToTime(wait, time, flag != 0);
			return 0;
		} else if (!quiet && Gk3Engine::isDeveloperMode()) {
			warning("Error: '%s' is not a valid location and/or time string. Call 'DumpLocations()' and/or 'DumpTimes()' for possible values for location and time. Example string: \"Din110a\"", locationAndTime);
		}
	}

	return result;
}

int Generics::warpToLocation(const Notify *wait, int location, bool flag) {
	_waiter.wait(new GenericWarper(location, 0, flag, wait));
	return 0;
}

int Generics::warpToLocationAndTime(const Notify *wait, int location, int gameTime, bool flag) {
	_waiter.wait(new GenericWarper(location, gameTime, flag, wait));
	return 0;
}

int Generics::warpToTime(const Notify *wait, int gameTime, bool flag) {
	_waiter.wait(new GenericWarper(0, gameTime, flag, wait));
	return 0;
}

} // End of namespace Gk3
