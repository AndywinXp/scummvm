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
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_flag_scope.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/model_dirty_collector.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/graphics/model_rect_recorder.h"
#include "gk3/graphics/sprite_viewport.h"
#include "gk3/graphics/viewport.h"
#include "gk3/graphics/viewport_state_guard.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int kDebugFlagHitTest = 20;
static const int kDebugFlagBoundaryModels = 16;
static const int kDebugFlagKeepSavedViewport = 8;

typedef Common::Array<Common::Pair<Common::String, bool> > ModelVisibilityList;

ViewportStateGuard::ViewportStateGuard(const Rect *rect, float fov, bool rebuildSurfaces) : _rebuildSurfaces(rebuildSurfaces), _savedNearDist(0.0f), _savedFarDist(0.0f), _savedFov(0.0f), _savedCameraHeading(0.0f), _savedCameraPitch(0.0f), _savedCameraDistance(0.0f) {
	capture();
	g_engine->setViewport(rect, _savedNearDist, _savedFarDist, fov, _rebuildSurfaces);
}

ViewportStateGuard::~ViewportStateGuard() {
	g_engine->setViewport(&_viewportRect, _savedNearDist, _savedFarDist, _savedFov, _rebuildSurfaces);
	g_engine->setGlobalLight(&_globalLight);
	g_engine->setCameraHeading(_savedCameraHeading, 0);
	g_engine->setCameraPitch(_savedCameraPitch, 0);
	g_engine->setCameraTarget(&_savedCameraTarget, 0);
	g_engine->setCameraDistance(_savedCameraDistance, 0);
	g_engine->updateCamera();
}

void ViewportStateGuard::capture() {
	g_engine->getViewport(&_viewportRect, &_savedNearDist, &_savedFarDist, &_savedFov);
	_globalLight = *g_engine->getLightPosition();
	_savedCameraHeading = g_engine->getCameraHeading();
	_savedCameraPitch = g_engine->getCameraPitch();
	_savedCameraTarget = *g_engine->getCameraTarget();
	_savedCameraDistance = g_engine->getCameraDistance();
}

Viewport::Viewport(SceneData *sceneData, const Rect *rect) : Control(), _sceneHandle(0), _sceneData(sceneData), _incrementalRenderState(0) {
	ClassInfo::registerObject("Viewport", this);
	setSceneHandle(_sceneData->_curScene, false, true);
	setIncrementalRendering(g_engine->getIncrementalRendering());
	g_engine->setGlobalLight(&_sceneData->_gblLightPos);
	setRect(rect);
	setVisible(true);
}

Viewport::Viewport(int dynamicCtor) : Control(dynamicCtor), _sceneHandle(0), _sceneData(nullptr), _incrementalRenderState(0) {
	ClassInfo::registerObject("Viewport", this);
}

Viewport::~Viewport() {
	ClassInfo::unregisterObject("Viewport", this);
}

ClassInfo *Viewport::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("Viewport", 2, 56, 500, reinterpret_cast<CreateInstanceFunction>(&Viewport::createInstance), reinterpret_cast<PersistCallbackFunction>(&Viewport::serializeFieldsCallback), nullptr, 1, parents);
}

void *Viewport::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Viewport", kInstanceKindHeap);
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

SpriteViewport::SpriteViewport(const Rect *rect) : Control(rect), _mode(0), _antialiasScale(1, 1), _userOptions(0), _renderOptions(0xFFFF), _needsRender(true) {
	ClassInfo::registerObject("SpriteViewport", this);
}

SpriteViewport::SpriteViewport(int dynamicCtor) : Control(dynamicCtor), _mode(0), _antialiasScale(1, 1), _userOptions(0), _renderOptions(0), _cameraAngle(dynamicCtor), _needsRender(false) {
	ClassInfo::registerObject("SpriteViewport", this);
}

SpriteViewport::~SpriteViewport() {
	ClassInfo::unregisterObject("SpriteViewport", this);
	_backingStore.release();
	_viewport.release();
}

ClassInfo *SpriteViewport::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("SpriteViewport", 1, 132, 500, reinterpret_cast<CreateInstanceFunction>(&SpriteViewport::createInstance), reinterpret_cast<PersistCallbackFunction>(&SpriteViewport::serializeFieldsCallback), nullptr, 1, parents);
}

void *SpriteViewport::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SpriteViewport", kInstanceKindHeap);
}

SpriteViewport *SpriteViewport::createInstance() {
	return new SpriteViewport(0);
}

void SpriteViewport::serializeFieldsCallback(SpriteViewport *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SpriteViewport::serializeFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultOrigin[2] = { 0, 0 };

	Persist::persistValue(persist, "mMode", &_mode, &defaultZeroUnsigned);
	Persist::persistPointOrBytes(persist, "mAntialiasScale", &_antialiasScale.x, defaultOrigin);
	Persist::persistHexValue(persist, "mUserOptions", &_userOptions, &defaultZeroUnsigned);
	Persist::persistHexValue(persist, "mRenderOptions", &_renderOptions, &defaultZeroUnsigned);
	persist->comment("member: type=%s, owner type=%s", "CameraAngle", "SpriteViewport");
	_viewport.persist(persist, "mViewport");
	_backingStore.persist(persist, "mBackingStore");

	if (!persist->isSaving())
		_needsRender = true;
}

void SpriteViewport::getRenderRect(Rect *outRect) {
	if ((int)_mode < 2 || (int)_mode > 3) {
		*outRect = _rect;
	} else {
		Point alignedSize;

		getAlignedSize(&alignedSize);
		*outRect = Rect(0, 0, alignedSize.x, alignedSize.y);
	}
}

void SpriteViewport::renderOffscreenThumbnail() {
	Point origin(0, 0);
	Rect rendered;

	getRenderRect(&rendered);

	int32 width = rendered.right - rendered.left;
	int32 height = rendered.bottom - rendered.top;
	GAutoSprite capture;

	capture.create("SpriteViewport", width, height, 0);

	if (!capture.getHandle() || !g_engine->beginOffscreenScene(rendered.right, rendered.bottom)) {
		warning("SpriteViewport::renderOffscreenThumbnail(): the %dx%d thumbnail cannot be rendered", width, height);
		capture.release();
		return;
	}

	Rect scratch;

	renderScene(&scratch);

	int32 pitch = 0;
	byte *bits = (byte *)g_engine->lockSpritePixels(capture.getHandle(), &pitch);
	bool done = g_engine->endOffscreenScene(bits, pitch, &rendered);

	g_engine->unlockSpritePixels(capture.getHandle());

	if (!done) {
		warning("SpriteViewport::renderOffscreenThumbnail(): the rendered thumbnail cannot be read back");
		capture.release();
		return;
	}

	if (_mode == 3) {
		Point scale;
		Rect source = rendered;

		getEffectiveScale(&scale);

		if (scale.x > 1) {
			Point size(width, height);
			uint16 *pixels = (uint16 *)g_engine->lockSpritePixels(capture.getHandle(), &pitch);
			Point halfSize(size.x / 2, size.y / 2);

			Gk3Engine::halveImage16(pixels, &halfSize, pitch, pixels, &size, pitch, 0);

			if (scale.x >= 4) {
				size.x /= 2;
				size.y /= 2;
				halfSize.x = size.x / 2;
				halfSize.y = size.y / 2;
				Gk3Engine::halveImage16(pixels, &halfSize, pitch, pixels, &size, pitch, 0);
			}

			g_engine->unlockSpritePixels(capture.getHandle());

			const Point *viewportSize = _viewport.getSize();

			source = Rect(origin.x, origin.y, origin.x + viewportSize->x, origin.y + viewportSize->y);
		}

		_viewport.blitFrom(capture.getHandle(), &origin, &source);
	} else {
		_viewport.blitFrom(capture.getHandle(), &origin, nullptr);
	}

	capture.release();
}

int SpriteViewport::renderScene(Rect *outRect) {
	getRenderRect(outRect);

	ViewportStateGuard guard(outRect, _cameraAngle.spec.getEffectiveFov(), false);
	Scene *scene = g_engine->getCurrentScene();

	g_engine->setCameraHeading(_cameraAngle.spec.horizAngle, 0);
	g_engine->setCameraPitch(_cameraAngle.spec.vertAngle, 0);
	g_engine->setCameraTarget(&_cameraAngle.spec.target, 0);
	g_engine->setCameraDistance(_cameraAngle.spec.distance, 0);
	g_engine->updateCamera();
	g_engine->beginScene();

	if (!scene)
		warning("SpriteViewport::renderScene(): there is no current scene");

	if ((_renderOptions & 1) != 0 && scene)
		g_engine->renderScene(scene->getSceneData()->getGraphicsScene(), 1);
	else
		g_engine->clearViewport(0x323232, 1, 1);

	Common::Array<int> handles;

	if (scene) {
		SceneData *sceneData = scene->getSceneData();

		if ((_renderOptions & 2) != 0) {
			const StdDeque<ModelObject *> &objects = sceneData->getModelObjects();
			for (uint32 i = 0; i < objects.size(); i++) {
				if (objects[i]->getHandle() && objects[i]->isVisible())
					handles.push_back(objects[i]->getHandle());
			}

			const StdDeque<AnimGasProp *> &props = sceneData->getAnimGasProps();
			for (uint32 i = 0; i < props.size(); i++) {
				if (props[i]->ModelObject::getHandle() && props[i]->isVisible())
					handles.push_back(props[i]->ModelObject::getHandle());
			}
		}

		if ((_renderOptions & 4) != 0) {
			const StdDeque<Actor *> &actors = sceneData->getActors();
			for (uint32 i = 0; i < actors.size(); i++) {
				if (actors[i]->getHandle() && actors[i]->isVisible())
					handles.push_back(actors[i]->getHandle());
			}
		}
	}

	g_engine->lockSoftwareBuffers();
	g_engine->drawModels(handles.empty() ? nullptr : &handles[0], (int32)handles.size(), nullptr, 0);
	g_engine->unlockSoftwareBuffers();
	g_engine->endScene();
	return 0;
}

void SpriteViewport::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	RectList *clipRects = const_cast<RectList *>(clip);
	Point origin(0, 0);

	if (g_engine->isUiComposite()) {
		if (_mode == 0) {
			_needsRender = false;
			return;
		}

		if (_needsRender) {
			_needsRender = false;
			renderOffscreenThumbnail();
		}
	} else if (_needsRender || _mode == 0) {
		GAutoSprite offscreen;
		GAutoSprite *backing = nullptr;
		bool useOffscreen = false;
		bool showCached = false;
		Rect rendered;

		if (needsOffscreenRender()) {
			useOffscreen = true;

			if ((_userOptions & 2) == 0) {
				Point alignedSize;

				getAlignedSize(&alignedSize);
				offscreen.create("SpriteViewport", alignedSize.x, alignedSize.y, 0);
				backing = &offscreen;
			} else {
				backing = &_backingStore;
			}

			backing->blitFrom(g_engine->getPrimarySprite(), &origin, nullptr);
		}

		renderScene(&rendered);
		_needsRender = false;

		if (_mode == 0) {
			clipRects->add(&rendered);
		} else if (_mode == 1) {
			_viewport.blitFrom(g_engine->getPrimarySprite(), &origin, &rendered);

			if (!useOffscreen) {
				g_engine->addDirtyRect(&rendered);
				clipRects->add(&rendered);
			}
		} else if (_mode == 2) {
			_viewport.blitFrom(g_engine->getPrimarySprite(), &origin, &rendered);
		} else if (_mode == 3) {
			Point scale;
			Rect source = rendered;

			getEffectiveScale(&scale);
			if (scale.x > 1) {
				int primary = g_engine->getPrimarySprite();
				Point size(rendered.right - rendered.left, rendered.bottom - rendered.top);
				int32 pitch = 0;
				uint16 *pixels = (uint16 *)g_engine->lockSpritePixels(primary, &pitch);
				Point halfSize(size.x / 2, size.y / 2);

				Gk3Engine::halveImage16(pixels, &halfSize, pitch, pixels, &size, pitch, 0);

				if (scale.x >= 4) {
					size.x /= 2;
					size.y /= 2;
					halfSize.x = size.x / 2;
					halfSize.y = size.y / 2;
					Gk3Engine::halveImage16(pixels, &halfSize, pitch, pixels, &size, pitch, 0);
				}

				g_engine->unlockSpritePixels(primary);

				const Point *viewportSize = _viewport.getSize();

				source = Rect(origin.x, origin.y, origin.x + viewportSize->x, origin.y + viewportSize->y);
			}

			_viewport.blitFrom(g_engine->getPrimarySprite(), &origin, &source);
		}

		if (useOffscreen) {
			g_engine->blitSprite(g_engine->getPrimarySprite(), backing->getHandle(), &origin, nullptr, nullptr);
			showCached = true;
		}

		offscreen.release();

		if (!showCached)
			return;
	}

	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;
	const Point *viewportSize = _viewport.getSize();
	if (viewportSize->x == width && viewportSize->y == height) {
		Point position(_rect.left, _rect.top);

		g_engine->blitSpriteClipped(surface, _viewport.getHandle(), &position, nullptr, clipRects, nullptr);
	} else if (clipRects->getCount() > 0) {
		Rect destination = _rect;
		GSurface *source = g_engine->getSpriteObject(_viewport.getHandle())->getSurface();
		GSurface *target = g_engine->getSpriteObject(surface)->getSurface();

		target->stretchBlit(source, &destination, nullptr);
		g_engine->addDirtyRect(&destination);
		clipRects->add(&destination);
	}
}

void SpriteViewport::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	updateSprites(false);
}

void SpriteViewport::markDirty() {
	_needsRender = true;
	updateSprites(true);
	invalidate();
}

void SpriteViewport::setMode(int mode) {
	if ((int)_mode == mode)
		return;

	_mode = (uint32)mode;
	markDirty();
}

void SpriteViewport::setAntialiasScale(int32 scaleX, int32 scaleY) {
	if (_antialiasScale.x == scaleX && _antialiasScale.y == scaleY)
		return;

	bool isMode3 = _mode == 3;

	_antialiasScale.x = scaleX;
	_antialiasScale.y = scaleY;

	if (isMode3)
		markDirty();
}

void SpriteViewport::setUserOptions(uint32 options) {
	if (_userOptions == options)
		return;

	_userOptions = options;
	markDirty();
}

Point *SpriteViewport::getEffectiveScale(Point *out) {
	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;
	int32 scaleX = _antialiasScale.x;
	int32 scaleY = _antialiasScale.y;

	if (scaleX > 1) {
		int32 scaledWidth = scaleX * width;

		do {
			if (scaledWidth <= g_engine->getScreenWidth())
				break;

			scaleX--;
			scaledWidth -= width;
		} while (scaleX > 1);
	}

	if (scaleY > 1) {
		int32 scaledHeight = scaleY * height;

		do {
			if (scaledHeight <= g_engine->getScreenHeight())
				break;

			scaleY--;
			scaledHeight -= height;
		} while (scaleY > 1);
	}

	if (scaleX > scaleY)
		scaleX = scaleY;
	else if (scaleX < scaleY)
		scaleY = scaleX;

	out->x = scaleX;
	out->y = scaleY;
	return out;
}

Point *SpriteViewport::getScaledSize(Point *out) {
	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;

	if (_mode == 3) {
		Point scale;

		getEffectiveScale(&scale);
		width *= scale.x;
		height *= scale.y;
	}

	out->x = width;
	out->y = height;
	return out;
}

Point *SpriteViewport::getAlignedSize(Point *out) {
	Point scaledSize;

	getScaledSize(&scaledSize);
	out->x = (scaledSize.x + 3) & ~3;
	out->y = (scaledSize.y + 1) & ~1;
	return out;
}

bool SpriteViewport::needsOffscreenRender() {
	if (_mode == 0)
		return false;

	if (_mode == 1) {
		int32 height = _rect.bottom - _rect.top;
		int32 width = _rect.right - _rect.left;
		const Point *size = _viewport.getSize();
		if (size->x <= width && size->y <= height)
			return false;
	}

	return true;
}

void SpriteViewport::updateSprites(bool force) {
	if (_mode <= 1 && ((_rect.left & 3) != 0 || (_rect.right & 3) != 0 || ((_rect.bottom - _rect.top) & 1) != 0)) {
		Rect aligned = _rect;
		switch (aligned.left & 3) {
		case 1:
			aligned.left--;
			break;

		case 2:
			aligned.left += 2;
			break;

		case 3:
			aligned.left++;
			break;

		default:
			break;
		}

		if (aligned.right - aligned.left <= 4) {
			aligned.right = aligned.left + 4;
		} else {
			switch (aligned.right & 3) {
			case 1:
				aligned.right--;
				break;

			case 2:
				aligned.right += 2;
				break;

			case 3:
				aligned.right++;
				break;

			default:
				break;
			}
		}

		if (aligned.bottom - aligned.top <= 2) {
			aligned.bottom = aligned.top + 2;
		} else {
			if ((aligned.top & 1) != 0)
				aligned.top--;

			if ((aligned.bottom & 1) != 0)
				aligned.bottom--;
		}

		setRect(&aligned);
		return;
	}

	if (_mode == 0) {
		_viewport.assign(0);
		_backingStore.assign(0);
		return;
	}

	int32 width = _rect.right - _rect.left;
	int32 height = _rect.bottom - _rect.top;

	if (!_viewport.getHandle()) {
		_viewport.create("SpriteViewport", width, height, 0);
		_needsRender = true;
	} else if (force || (_userOptions & 1) != 0) {
		const Point *size = _viewport.getSize();
		if (width != size->x || height != size->y) {
			_viewport.create("SpriteViewport", width, height, 0);
			_needsRender = true;
		}
	}

	if (!needsOffscreenRender() || (_userOptions & 2) == 0) {
		_backingStore.assign(0);
		return;
	}

	Point alignedSize;

	getAlignedSize(&alignedSize);

	if (!_backingStore.getHandle()) {
		_backingStore.create("SpriteViewport", alignedSize.x, alignedSize.y, 0);
	} else {
		const Point *size = _backingStore.getSize();
		if (alignedSize.x != size->x || alignedSize.y != size->y)
			_backingStore.create("SpriteViewport", alignedSize.x, alignedSize.y, 0);
	}
}

} // End of namespace Gk3
