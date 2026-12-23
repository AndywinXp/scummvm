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

#include "common/array.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/point.h"
#include "gk3/base/rect_list.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vector3.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/camera.h"
#include "gk3/game/model_object.h"
#include "gk3/game/model_visibility_scope.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_flag_scope.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/model_dirty_collector.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/model_rect_recorder.h"
#include "gk3/graphics/viewport.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int kDebugFlagHitTest = 20;
static const int kDebugFlagBoundaryModels = 16;
static const int kDebugFlagKeepSavedViewport = 8;

typedef Common::Array<Common::Pair<Common::String, bool> > ModelVisibilityList;

Viewport::Viewport(SceneData *sceneData, const Rect *rect) : Control(), _sceneHandle(0), _sceneData(sceneData), _incrementalRenderState(0) {
	setSceneHandle(_sceneData->_curScene, false, true);
	setIncrementalRendering(g_engine->getIncrementalRendering());
	g_engine->setGlobalLight(&_sceneData->_gblLightPos);
	setRect(rect);
	setVisible(true);
}

Viewport::Viewport(int dynamicCtor) : Control(dynamicCtor), _sceneHandle(0), _sceneData(nullptr), _incrementalRenderState(0) {
}

Viewport::~Viewport() {
}

void Viewport::addExtraModels(ModelDirtyCollector *collector) {
}

void Viewport::refreshExtraModels(ModelRectRecorder *recorder) {
}

void Viewport::serializeFields(Persist *persist, int version) {
	const uint32 defaultSceneHandle = 0;
	uint32 sceneHandle = _sceneHandle;

	persist->persistSceneHandle("mSceneHandle", &sceneHandle, &defaultSceneHandle);
	_sceneHandle = sceneHandle;
	persist->persistInstanceReference("mSceneData", (void **)&_sceneData, ClassInfo::findByName("SceneData"));

	if (!persist->isSaving())
		setIncrementalRendering(g_engine->getIncrementalRendering());
}

void Viewport::setIncrementalRendering(bool enable) {
	if (enable)
		_incrementalRenderState = 2 * (int)(g_engine->getDisplayFlags() & 1);
	else
		_incrementalRenderState = 0;
}

int Viewport::collectTextureFlag(const Common::String *name, int visible, void *entries) {
	ModelVisibilityList *list = static_cast<ModelVisibilityList *>(entries);

	list->push_back(Common::Pair<Common::String, bool>(*name, visible != 0));
	return 1;
}

void Viewport::setSceneHandle(int handle, bool force, bool activate) {
	if (!force && _sceneHandle == handle)
		return;

	ModelVisibilityList visibility;

	if (_sceneHandle != 0) {
		GScene *oldScene = g_engine->getScene(_sceneHandle);

		oldScene->forEachModel(collectTextureFlag, &visibility);
	}

	_sceneHandle = handle;

	if (handle) {
		if (activate)
			g_engine->rebuildSceneSurfaces(handle);

		g_engine->setAllSceneModelsVisible(_sceneHandle, 1);

		GScene *scene = g_engine->getScene(_sceneHandle);

		for (uint32 i = 0; i < visibility.size(); i++)
			scene->setModelVisible(visibility[i].first.c_str(), visibility[i].second);
	}

	g_engine->updateAllModelLights();
	invalidate();
}

void Viewport::invalidate() {
	Control::invalidate();

	if (_incrementalRenderState == 3)
		_incrementalRenderState = 2;
}

Viewport *Viewport::createInstance() {
	return new Viewport(0);
}

void Viewport::serializeFieldsCallback(Viewport *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Viewport::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	RectList *clipRects = const_cast<RectList *>(clip);

	g_engine->beginScene();

	int state = _incrementalRenderState;
	if (state >= 0 && state <= 2) {
		if (_sceneHandle) {
			bool previousIgnore = g_engine->swapIgnoreSceneChanged(true);

			{
				SceneFlagScope scope;

				if (g_engine->getDebugManagerFlag(kDebugFlagHitTest)) {
					for (uint32 i = 0; i < _sceneData->_modelObjects.size(); i++) {
						ModelObject *object = _sceneData->_modelObjects[i];
						if (object->getType() == 5)
							scope.set(object->getName(), object->isHitTest(), 0);
						else if (object->getType() == 6)
							scope.set(object->getName(), 0, 0);
					}
				}

				g_engine->renderScene(_sceneHandle, 0);
			}

			g_engine->swapIgnoreSceneChanged(previousIgnore);
		}

		clipRects->add(&_rect);
	}

	RectList dirtyRects;

	dirtyRects.addAll(clip);

	bool incremental = state == 2 || state == 3;
	ModelDirtyCollector collector(this, clipRects, &dirtyRects, incremental);

	for (uint32 i = 0; i < _sceneData->_modelObjects.size(); i++)
		collector.addModel(_sceneData->_modelObjects[i]);

	for (uint32 i = 0; i < _sceneData->_animGasProps.size(); i++)
		collector.addModel(_sceneData->_animGasProps[i]);

	for (uint32 i = 0; i < _sceneData->_actors.size(); i++)
		collector.addActor(_sceneData->_actors[i]);

	addExtraModels(&collector);

	Common::Array<int> extraHandles;

	if (g_engine->isHardwareRenderer() && g_engine->getDebugManagerFlag(kDebugFlagBoundaryModels))
		warning("Viewport::draw(): the camera boundary models need the hardware renderer");

	PrimitiveMgr *primitives = g_engine->getApp()->getPrimitiveMgr();
	if (primitives)
		primitives->addModelsToViewport(&collector);

	for (uint32 i = 0; i < extraHandles.size(); i++)
		collector.addHandle(extraHandles[i], false);

	collector.finish();

	if (state == 2) {
		g_engine->pauseTime();
		g_engine->saveViewport();
		g_engine->resumeTime();
	} else if (state == 3) {
		if (!g_engine->getDebugManagerFlag(kDebugFlagKeepSavedViewport)) {
			g_engine->restoreViewportDepth(&dirtyRects);
			g_engine->restoreViewportColor(clip);
		}
	}

	RectList recordedRects;
	ModelRectRecorder recorder(this, clipRects, &recordedRects, incremental);

	for (uint32 i = 0; i < _sceneData->_modelObjects.size(); i++)
		recorder.recordModel(_sceneData->_modelObjects[i]);

	for (uint32 i = 0; i < _sceneData->_animGasProps.size(); i++)
		recorder.recordModel(_sceneData->_animGasProps[i]);

	for (uint32 i = 0; i < _sceneData->_actors.size(); i++)
		recorder.recordModel(_sceneData->_actors[i]);

	refreshExtraModels(&recorder);

	if (primitives)
		primitives->removeModelsFromViewport(&recorder);

	if (!extraHandles.empty()) {
		ModelVisibilityScope visibility;

		for (uint32 i = 0; i < extraHandles.size(); i++)
			visibility.set(extraHandles[i], true, false);

		ModelDrawState *drawState = g_engine->getModelDrawState();
		int savedShadeMode = drawState->curModelShadeMode;

		drawState->curModelShadeMode = 1;

		for (uint32 i = 0; i < extraHandles.size(); i++)
			recorder.recordHandle(extraHandles[i]);

		drawState->curModelShadeMode = savedShadeMode;
	}

	if (incremental)
		clipRects->addAll(&recordedRects);

	g_engine->unlockSoftwareBuffers();
	recordedRects.clear();
	dirtyRects.clear();
	g_engine->endScene();

	if (_incrementalRenderState == 2)
		_incrementalRenderState = 3;
}

void Viewport::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	g_engine->getApp()->getCamera()->setViewRect(newRect, false);
}

void Viewport::collectPickedHandle(ModelObject *object, const Point *point, Common::Array<int> *handles) {
	if (!object->getHandle() || !object->isHitTest())
		return;

	const Rect *rect = object->getScreenRect();
	if (rect->left <= point->x && rect->top <= point->y && point->x < rect->right && point->y < rect->bottom)
		handles->push_back(object->getHandle());
}

int Viewport::updateModelLightFromFloor(GModel *model, void *argument) {
	if (model->getType() == 0)
		static_cast<GModelX *>(model)->updateLightFromFloor();

	return 1;
}

int Viewport::pickObject(const Point *point, Common::String *outName1, Common::String *outName2, Vec3 *outPosition) {
	if (!containsPoint(point))
		return 0;

	int result = 0;
	bool previousIgnore = g_engine->swapIgnoreSceneChanged(true);

	{
		SceneFlagScope scope;
		int sceneHit = 0;
		int modelHit = 0;
		char sceneModelName[32] = { 0 };
		char sceneTextureName[32] = { 0 };
		char modelName[32] = { 0 };
		char modelTextureName[32] = { 0 };
		Vec3 scenePoint = Vec3::zero;
		Vec3 modelPoint = Vec3::zero;

		for (uint32 i = 0; i < _sceneData->_modelObjects.size(); i++) {
			ModelObject *object = _sceneData->_modelObjects[i];
			if (object->getType() == 5)
				scope.set(object->getName(), object->isHitTest(), 0);
			else if (object->getType() == 6)
				scope.set(object->getName(), 0, 0);
		}

		if (_sceneHandle)
			sceneHit = g_engine->pickSceneScreenPoint(_sceneHandle, point, outName1 ? sceneModelName : nullptr, outName2 ? sceneTextureName : nullptr, outName1 ? 32 : 0, &scenePoint);

		if (_sceneData->_modelObjects.size()) {
			Common::Array<int> handles;

			for (uint32 i = 0; i < _sceneData->_modelObjects.size(); i++)
				collectPickedHandle(_sceneData->_modelObjects[i], point, &handles);

			for (uint32 i = 0; i < _sceneData->_animGasProps.size(); i++)
				collectPickedHandle(_sceneData->_animGasProps[i], point, &handles);

			for (uint32 i = 0; i < _sceneData->_actors.size(); i++)
				collectPickedHandle(_sceneData->_actors[i], point, &handles);

			if (!handles.empty()) {
				modelHit = g_engine->pickModel(&handles[0], (int32)handles.size(), point, &modelPoint);
				if (modelHit && outName1)
					g_engine->getModelName(modelHit, modelName, 32);
			}
		}

		if (sceneHit && modelHit) {
			const Vec3 *cameraPosition = g_engine->getCameraPosition();
			Vector3 sceneOffset;
			Vector3 modelOffset;

			Vector3::subtract(&sceneOffset.x, &scenePoint.x, &cameraPosition->x);
			Vector3::subtract(&modelOffset.x, &modelPoint.x, &cameraPosition->x);
			if (sceneOffset.lengthSquared() >= modelOffset.lengthSquared())
				sceneHit = 0;
			else
				modelHit = 0;
		}

		if (sceneHit) {
			if (outName1)
				*outName1 = sceneModelName;

			if (outName2)
				*outName2 = sceneTextureName;

			if (outPosition)
				*outPosition = scenePoint;

			result = 2;
		} else if (modelHit) {
			if (outName1)
				*outName1 = modelName;

			if (outName2)
				*outName2 = modelTextureName;

			if (outPosition)
				*outPosition = modelPoint;

			result = 1;
		}
	}

	g_engine->swapIgnoreSceneChanged(previousIgnore);
	return result;
}

} // End of namespace Gk3
