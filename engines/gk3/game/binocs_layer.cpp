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

#include "gk3/gk3.h"
#include "gk3/game/actor.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/animator.h"
#include "gk3/game/binocs_controller.h"
#include "gk3/game/binocs_layer.h"
#include "gk3/game/camera.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const float kBinocsPickRayLength = 10000.0f;

BinocsLayer::BinocsLayer() : Layer(g_engine->getScreenRect()), _binocsController(nullptr) {
	addBroadcastTargetFirst(g_engine->getApp()->getAnimator(), false);
}

BinocsLayer::BinocsLayer(int dynamicCtor) : Layer(dynamicCtor), _savedCameraAngle(dynamicCtor), _binocsController(nullptr), _waiter(dynamicCtor) {
}

BinocsLayer::~BinocsLayer() {
	if (_binocsController) {
		delete _binocsController;
		_binocsController = nullptr;
	}
}

BinocsLayer *BinocsLayer::createInstance() {
	return new BinocsLayer(0);
}

void BinocsLayer::serializeFieldsCallback(BinocsLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

const char *BinocsLayer::getClassName() {
	return "BinocsLayer";
}

void BinocsLayer::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "CameraAngle", "BinocsLayer");
	persist->persistInstanceReference("mBinocsController", (void **)&_binocsController, ClassInfo::findByName("BinocsController"));
	persist->persistPointerDeque("mShowObjectArray", &_showObjects, false, "ModelObject");
	persist->comment("member: type=%s, owner type=%s", "GenericWaiter", "BinocsLayer");
}

bool BinocsLayer::isObjectTypeBelow4(uint32 type) {
	return type < 4;
}

template<class T>
void BinocsLayer::hideSceneObjects(StdDeque<ModelObject *> *stored, const StdDeque<T *> &source, bool store) {
	for (uint32 i = 0; i < source.size(); i++) {
		ModelObject *object = source[i];
		uint32 type = object->getType();

		if (type == 5 || !isObjectTypeBelow4(type)) {
			int graphicsScene = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
			GScene *scene = g_engine->getScene(graphicsScene);

			if (scene->isModelVisible(object->getName())) {
				if (store)
					stored->appendReportingDuplicate(object, true);

				g_engine->setSceneModelVisible(graphicsScene, object->getName(), 0);
			}
		} else {
			int handle = object->getHandle();

			if (handle && g_engine->isModelVisible(handle)) {
				if (store)
					stored->appendReportingDuplicate(object, true);

				g_engine->setModelVisible(handle, false);
			}
		}
	}
}

void BinocsLayer::showStoredSceneObjects(StdDeque<ModelObject *> *stored) {
	for (uint32 i = 0; i < stored->size(); i++) {
		ModelObject *object = (*stored)[i];
		uint32 type = object->getType();

		if (type == 5 || !isObjectTypeBelow4(type)) {
			g_engine->setSceneModelVisible(g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), object->getName(), 1);
		} else {
			int handle = object->getHandle();

			if (handle)
				g_engine->setModelVisible(handle, true);
		}
	}

	stored->clear();
}

void BinocsLayer::hideSceneObjects(bool store) {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();

	g_engine->setSceneModelVisible(sceneData->getGraphicsScene(), sceneData->getFloorName().c_str(), 0);
	hideSceneObjects<ModelObject>(&_showObjects, sceneData->getModelObjects(), store);
	hideSceneObjects<Actor>(&_showObjects, sceneData->getActors(), store);
	hideSceneObjects<AnimGasProp>(&_showObjects, sceneData->getAnimGasProps(), store);
}

void BinocsLayer::showHiddenObjects() {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();

	g_engine->setSceneModelVisible(sceneData->getGraphicsScene(), sceneData->getFloorName().c_str(), 1);
	showStoredSceneObjects(&_showObjects);
}

void BinocsLayer::onEvent(int id) {
	if (!g_engine->getCurrentScene())
		return;

	Camera *camera = g_engine->getApp()->getCamera();

	if (id == 1037) {
		hideSceneObjects(true);
		_savedCameraAngle.copySpecFrom(&camera->getTargetAngle());

		float position[3];

		_savedCameraAngle.spec.getPosition(position);
		position[1] = position[1] + kBinocsPickRayLength;
		_savedCameraAngle.spec.setTargetFromPosition(position);
		_savedCameraAngle.notifyObservers();
		camera->setUseBoundaries(false);
		camera->cutTo(&_savedCameraAngle, false, true);
		_binocsController = new BinocsController(this);
		camera->pushController(_binocsController, false);
		addChildLast(_binocsController, true);
		setVisible(true);
	} else if (id == 1038) {
		showHiddenObjects();
		camera->setFov(_savedCameraAngle.spec.getEffectiveFov());
		_savedCameraAngle.copySpecFrom(&camera->getTargetAngle());

		float position[3];

		_savedCameraAngle.spec.getPosition(position);
		position[1] = position[1] - kBinocsPickRayLength;
		_savedCameraAngle.spec.setTargetFromPosition(position);
		_savedCameraAngle.notifyObservers();
		camera->cutTo(&_savedCameraAngle, false, true);
		camera->setUseBoundaries(true);
		camera->popControllersThrough(static_cast<CameraController *>(camera->getTopHook()));
		removeChild(_binocsController);
		delete _binocsController;
		_binocsController = nullptr;
		hide();
	}
}

void BinocsLayer::draw(int surface, const RectList *clip) {
	if (_visible) {
		ParentControl::draw(surface, clip);
		g_engine->getCurrentScene()->draw(surface, clip);
		_binocsController->draw(surface, clip);
	}
}

void BinocsLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);

	if (_binocsController) {
		_binocsController->updateMaskSprite();
		_binocsController->layoutForScreenSize();
	}
}

} // End of namespace Gk3
