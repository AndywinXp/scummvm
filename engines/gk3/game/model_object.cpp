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
#include "gk3/base/vector3.h"
#include "gk3/config/static_config.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/model_object.h"
#include "gk3/game/model_transform_list.h"
#include "gk3/game/model_visibility_scope.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/model_spec.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kDefaultModelAmbientRange = 0.3f;
static const float kInspectCameraEyeHeightAboveFloor = 70.0f;
static const float kInspectCameraStepDegrees = 90.0f;

ModelObject::ModelObject(const ModelSpec *spec, int scene, bool isActor) : _inspectCamera(), _handle(0) {
	ClassInfo::registerObject("ModelObject", this);

	Vec3 invalid = Vec3::huge;

	_inspectCamera.setTargetFromPosition(&invalid.x);
	_name = spec->model;
	_type = spec->type;
	_noun = spec->noun;
	_initHidden = spec->hidden;
	_initAnim = spec->initAnim;
	_hitTest = true;
	_handle = 0;
	_defVerb = spec->verb;

	if (_type >= 4) {
		if (_type != 5)
			_hitTest = false;

		if (scene != 0) {
			if (!_name.hasPrefixIgnoreCase("skybox")) {
				if (!g_engine->hasSceneModel(scene, _name.c_str())) {
					if (Gk3Engine::isDeveloperMode())
						warning("Error: scene '%s' does not have a scene model of name '%s'.", g_engine->getScene(scene)->getName(), _name.c_str());
				}
			}
		}
	} else {
		_handle = g_engine->findOrCreateModel(_name.c_str(), -1, 0);
		g_engine->lockModel(_handle);

		GModelX *model = static_cast<GModelX *>(g_engine->getModel(_handle));

		model->setVisible(!_initHidden);
		model->_dirtyFlags |= 2;
		model->_fixedShadow = false;
		model->_moveCountdown = 4;
		model->_fixedLighting = spec->fixedLight;
		model->_dirtyFlags |= 2;

		if (spec->fixedLight) {
			model->setLightColor(&spec->fullLight);
		} else {
			Vec3 color;

			color.x = Vec3::one.x * 0.5f;
			color.y = Vec3::one.y * 0.5f;
			color.z = Vec3::one.z * 0.5f;
			model->setLightColor(&color);
		}

		float ambientRange = spec->ambientRange;
		if (ambientRange < 0.0f)
			ambientRange = kDefaultModelAmbientRange;

		float swAmbientRange = spec->swAmbientRange;
		if (swAmbientRange < 0.0f) {
			StaticConfig *staticConfig = g_engine->getApp()->getStaticConfig();

			staticConfig->setSectionIfStale(*g_engine->getModelAmbientRangeCookie(), "Scene");
			swAmbientRange = staticConfig->getFloat(g_engine->getModelAmbientRangeCookie(), "Model Ambient Range", 0.3f);

			if (isActor)
				swAmbientRange = staticConfig->getFloat(g_engine->getActorAmbientRangeCookie(), "Actor Ambient Range", swAmbientRange);
		}

		if (model->_ambientRange != ambientRange) {
			model->_dirtyFlags |= 2;
			model->_ambientRange = ambientRange;
		}

		if (swAmbientRange != model->_swAmbientRange) {
			model->_swAmbientRange = swAmbientRange;
			model->_dirtyFlags |= 2;
		}
	}

	setShadowEnabled(spec->shadow);
	setShadowTexture(spec->shadowTexture.c_str());
}

ModelObject::ModelObject(int dynamicCtor) : _type(0), _noun(0), _initHidden(false), _inspectCamera(dynamicCtor), _handle(0), _hitTest(false), _defVerb(0) {
	ClassInfo::registerObject("ModelObject", this);
}

ModelObject::~ModelObject() {
	ClassInfo::unregisterObject("ModelObject", this);

	if (_handle)
		g_engine->unlockModel(_handle);
}

ClassInfo *ModelObject::initClassInfo() {
	return new ClassInfo("ModelObject", 3, 92, 500, reinterpret_cast<CreateInstanceFunction>(&ModelObject::createInstance), reinterpret_cast<PersistCallbackFunction>(&ModelObject::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&ModelObject::serializeStatics), 0, nullptr);
}

void *ModelObject::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ModelObject", kInstanceKindHeap);
}

ModelObject *ModelObject::createInstance() {
	return new ModelObject(0);
}

void ModelObject::serializeFieldsCallback(ModelObject *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ModelObject::serializeStatics(Persist *persist) {
	void *value = nullptr;

	Persist::persistTransientPtr(persist, "sDefaultModelAmbient", &value);

	if (!persist->isSaving())
		*g_engine->getModelAmbientRangeCookie() = 0;

	Persist::persistTransientPtr(persist, "sDefaultActorAmbient", &value);

	if (!persist->isSaving())
		*g_engine->getActorAmbientRangeCookie() = 0;
}

void ModelObject::serializeFields(Persist *persist, int version) {
	const int defaultType = 4;
	const int defaultNoun = 0;
	const bool defaultFalse = false;
	const int defaultHandle = 0;
	const int defaultVerb = 0;

	Persist::persistString(persist, "mName", &_name);
	persist->persistModelObjectType("mType", &_type, &defaultType);
	persist->persistNounText("mNoun", &_noun, &defaultNoun);
	Persist::persistBool(persist, "mbInitHidden", &_initHidden, &defaultFalse);
	Persist::persistString(persist, "mInitAnim", &_initAnim);
	persist->comment("member: type=%s, owner type=%s", "CameraAngleSpec", "ModelObject");
	persist->persistModelHandle("mHandle", &_handle, &defaultHandle);
	Persist::persistBool(persist, "mbHitTest", &_hitTest, &defaultFalse);
	persist->persistVerbText("mDefVerb", &_defVerb, &defaultVerb);
}

bool ModelObject::hasSameName(const ModelObject *other) const {
	return Gk3Engine::stringsEqualIgnoreCase(_name.c_str(), other->_name.c_str());
}

Common::String ModelObject::describe() const {
	return Common::String::format("ModelObject %s (%s)", _name.c_str(), Gk3Engine::nounToString(_noun).c_str());
}

void ModelObject::setShadowEnabled(bool enabled) {
	if (_handle) {
		GModel *model = g_engine->getModel(_handle);

		model->setShadowEnabled(enabled);
	} else if (enabled) {
		if (Gk3Engine::isDeveloperMode())
			warning("Warning: attempted to set a shadow on something other than a prop or actor ('%s').", _name.c_str());
	}
}

void ModelObject::setShadowTexture(const char *name) {
	if (_handle) {
		if (name && *name) {
			g_engine->setModelShadowEnabled(_handle, true);

			int texture = g_engine->loadTexture(name, 0, 1, 2);

			g_engine->setModelShadowTexture(_handle, texture);
		} else {
			g_engine->setModelShadowEnabled(_handle, false);
			g_engine->setModelShadowTexture(_handle, 0);
		}
	} else if (name && *name) {
		if (Gk3Engine::isDeveloperMode())
			warning("Warning: attempted to set a shadow on something other than a prop or actor ('%s').", _name.c_str());
	}
}

void ModelObject::setInspectCamera(const CameraAngleSpec *spec) {
	Vector3 position;
	Vector3 invalid(Vec3::huge.x, Vec3::huge.y, Vec3::huge.z);

	_inspectCamera.getPosition(&position.x);

	if (!position.approxEquals(&invalid.x)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Duplicate Inspect Cameras set for model %s", _name.c_str());
	}

	_inspectCamera = *spec;
}

bool ModelObject::isVisible() {
	int visible;

	if (_type == 4)
		visible = g_engine->isSceneModelVisible(g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), _name.c_str());
	else
		visible = g_engine->isModelVisible(_handle);

	return visible != 0;
}

const Rect *ModelObject::getScreenRect() {
	if (_handle && isVisible())
		return static_cast<GModelX *>(g_engine->getModel(_handle))->getDirtyRect(g_engine->getPreviousBuffer());

	return &Rect::zero;
}

void ModelObject::fillInspectCameraAngle(CameraAngle *angle) {
	Vector3 position;
	Vector3 invalid(Vec3::huge.x, Vec3::huge.y, Vec3::huge.z);

	_inspectCamera.getPosition(&position.x);

	if (!position.approxEquals(&invalid.x)) {
		CameraAngle copy(_inspectCamera);

		angle->copySpecFrom(&copy);
		return;
	}

	BoundingBox bounds;

	if (_handle) {
		bounds = *g_engine->getModelBoundingBox(_handle);
	} else {
		BoundingBox sceneBounds;

		g_engine->getSceneModelBounds(&sceneBounds, g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), _name.c_str());
		bounds = sceneBounds;
	}

	Vector3 corners[2];

	corners[0].x = bounds.min.x;
	corners[0].y = bounds.min.y;
	corners[0].z = bounds.min.z;
	corners[1].x = bounds.max.x;
	corners[1].y = bounds.max.y;
	corners[1].z = bounds.max.z;

	float target[3];
	Vector3 span;

	corners[0].midpointOfPair(target);
	corners[0].spanOfPair(&span.x);

	double spanLength = span.length();
	double extent = spanLength * 0.5 + spanLength * 0.5;
	float distance = (float)extent;

	if (_handle && (uint32)_type <= 1)
		target[1] = bounds.max.y - 6.0f;

	if (extent >= 25.0) {
		if (extent > 200.0)
			distance = 200.0f;
	} else {
		distance = 25.0f;
	}

	const Vec3 *cameraPosition = g_engine->getCameraPosition();
	Vector3 cameraEye(cameraPosition->x, cameraPosition->y, cameraPosition->z);
	float heading = cameraEye.headingTo(target);

	if (_handle && (uint32)_type <= 1) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorByName(_name.c_str());

		heading = (float)(actor->getWalker()->getCurHeading() + 3.1415927);
		distance = (float)(distance * 0.5);
	}

	angle->spec.target.x = target[0];
	angle->spec.target.y = target[1];
	angle->spec.target.z = target[2];
	angle->spec.distance = distance;
	angle->spec.horizAngle = heading;

	Vec3 floorPoint;

	floorPoint.x = target[0];
	floorPoint.y = target[1];
	floorPoint.z = target[2];

	if (g_engine->getCurrentScene()->snapPointToFloor(&floorPoint, nullptr))
		floorPoint.y = floorPoint.y + 70.0f;
	else
		floorPoint.y = kInspectCameraEyeHeightAboveFloor;

	double pitch = asin((floorPoint.y - target[1]) / distance);
	if (pitch <= 0.52359879) {
		if (pitch < -0.52359879)
			pitch = -0.52359879;
	} else {
		pitch = 0.52359879;
	}

	angle->spec.vertAngle = (float)pitch;
	angle->notifyObservers();

	float eye[3];

	angle->spec.getPosition(eye);
	angle->spec.target.x = eye[0];
	angle->spec.target.y = eye[1];
	angle->spec.target.z = eye[2];
	angle->spec.distance = 1.0f;
	angle->notifyObservers();

	if (g_engine->getApp()->getCamera()->getUseBoundaries()) {
		int attempt = 1;
		float offset = 0.0f;

		while (true) {
			float candidate[3];

			angle->spec.getPosition(candidate);

			if (g_engine->getApp()->getCamera()->isPathInBounds(candidate))
				return;

			if (attempt == 4) {
				offset = 0.0f;
			} else if ((attempt & 1) != 0) {
				offset = (float)(kInspectCameraStepDegrees * 0.017453292 + offset);
			}

			angle->spec.target.x = target[0];
			angle->spec.target.y = target[1];
			angle->spec.target.z = target[2];
			angle->spec.distance = distance;
			angle->spec.horizAngle = (float)(offset + heading);
			angle->spec.getPosition(eye);
			angle->spec.target.x = eye[0];
			angle->spec.target.y = eye[1];
			angle->spec.target.z = eye[2];
			angle->spec.distance = 1.0f;
			angle->notifyObservers();

			int previous = attempt++;

			offset = offset * -1.0f;

			if (previous >= 4)
				return;
		}
	}
}

void ModelTransformList::capture(GModel *model) {
	model->touch();

	int32 meshCount = model->getMeshCount();
	Matrix4x3 filler = Matrix4x3::identity;

	filler.m00 = 2147483648.0f;

	while (_transforms.size() > (uint)meshCount)
		_transforms.pop_back();

	while (_transforms.size() < (uint)meshCount)
		_transforms.push_back(filler);

	for (int32 i = 0; i < meshCount; i++)
		_transforms.push_back(*model->getTransformPtr(i));
}

ModelVisibilityScope::ModelVisibilityScope() {
}

ModelVisibilityScope::~ModelVisibilityScope() {
	for (uint32 i = 0; i < _saved.size(); i++)
		g_engine->setModelVisible(_saved[i].first, _saved[i].second != 0);

	_saved.clear();
}

void ModelVisibilityScope::set(int model, bool visible, bool force) {
	int wasVisible = g_engine->isModelVisible(model);
	if (force || wasVisible != (int)visible) {
		g_engine->setModelVisible(model, visible);
		_saved.push_back(Common::Pair<int, int>(model, wasVisible));
	}
}

} // End of namespace Gk3
