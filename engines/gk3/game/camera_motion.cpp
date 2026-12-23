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
#include "gk3/base/notify.h"
#include "gk3/base/vector3.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_controller.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/glide_controller.h"
#include "gk3/game/inspect_glide_controller.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const float kQuarterTurn = 1.5707964f;
static const float kMinPitch = -1.5533431f;
static const float kMaxPitch = 1.5533431f;
static const float kHeightClamp = 60.0f;
static const float kFocusDistance = 20.0f;
static const float kConstrainDistance = 10.0f;
static const double kHeightTolerance = 6.0;

void Camera::glideTo(const CameraAngle *angle, const Notify *notify, bool requireCinematics, float steps, bool remember) {
	if (_smoothMotion) {
		App *app = g_engine->getApp();

		if (!requireCinematics || _cinematicsEnabled)
			pushController(new GlideController(angle, notify, steps), true);
		else if (Notify::isValid(notify))
			g_engine->postNotify(notify);

		if (g_engine->hasCurrentConversation()) {
			if (remember) {
				if (app->getStageMgr()->getStage()->getConversationMgr()->getDialogueCameraCount() > 0)
					_dialogueAngle.copySpecFrom(angle);
				else
					_sceneAngle.copySpecFrom(angle);
			}
		} else if (remember) {
			_sceneAngle.copySpecFrom(angle);
		}
	} else {
		cutTo(angle, requireCinematics, remember);

		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	}
}

float *Camera::getFocusPoint(float *out) {
	Vec3 nearPoint;
	Vec3 farPoint;
	Vec3 eye;
	Vector3 direction;
	Vec3 result;

	Gk3Engine::unprojectScreenPoint(g_engine->getScreenCenter(), &nearPoint, &farPoint);
	_targetAngle.spec.getPosition(&eye.x);
	Vector3::subtract(&direction.x, &nearPoint.x, &eye.x);
	direction.normalize();
	direction.x = direction.x * kFocusDistance;
	direction.y = direction.y * kFocusDistance;
	direction.z = direction.z * kFocusDistance;
	Vector3::subtract(&result.x, &nearPoint.x, &direction.x);
	out[0] = result.x;
	out[1] = result.y;
	out[2] = result.z;
	return out;
}

void Camera::inspect(ModelObject *object, const Notify *notify) {
	CameraAngle angle;
	Vec3 position;

	object->fillInspectCameraAngle(&angle);
	_preInspectAngle.copySpecFrom(&_targetAngle);
	_lastInspectCut = false;
	angle.spec.getPosition(&position.x);
	if (isPathInBounds(&position.x)) {
		if (_smoothMotion) {
			pushController(new InspectGlideController(&angle, object, notify), true);
		} else {
			cutTo(&angle, false, false);
			_lastObject = object;

			if (Notify::isValid(notify))
				g_engine->postNotify(notify);
		}
	}
}

void Camera::restoreInspectAngle(const Notify *notify) {
	if (!_smoothMotion || _lastInspectCut) {
		cutTo(&_preInspectAngle, false, false);

		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	} else {
		pushController(new GlideController(&_preInspectAngle, notify, 0.0f), true);
	}
}

void Camera::inspectWithAngle(ModelObject *object, const CameraAngle *angle, const Notify *notify) {
	_preInspectAngle.copySpecFrom(&_targetAngle);
	_lastInspectCut = false;

	if (!_smoothMotion) {
		cutTo(angle, false, false);
		_lastObject = object;

		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	} else {
		pushController(new InspectGlideController(angle, object, notify), true);
	}
}

void Camera::cutTo(const CameraAngle *angle, bool requireCinematics, bool remember) {
	App *app = g_engine->getApp();

	if (!requireCinematics || _cinematicsEnabled) {
		if (_useBoundaries) {
			SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
			Vec3 position;

			angle->spec.getPosition(&position.x);

			bool enclosed = isPointEnclosedByModels(&position.x, &sceneData->_cameraBoundModels);
			if (!enclosed)
				enclosed = isPointEnclosedByModels(&position.x, &_extraBoundaryModels);

			if (enclosed) {
				_targetAngle.copySpecFrom(angle);
				applyAngle(false, true);
			} else if (Gk3Engine::isDeveloperMode()) {
				warning("Camera::cutTo(): attempted to cut to camera out of bounds {%.3f,%.3f,%.3f}", position.x, position.y, position.z);
			}
		} else {
			_targetAngle.copySpecFrom(angle);
			applyAngle(true, true);
		}
	}

	if (!g_engine->hasCurrentConversation()) {
		if (remember)
			_sceneAngle.copySpecFrom(angle);
	} else if (remember) {
		if (app->getStageMgr()->getStage()->getConversationMgr()->getDialogueCameraCount() <= 0)
			_sceneAngle.copySpecFrom(angle);
		else
			_dialogueAngle.copySpecFrom(angle);
	}
}

void Camera::moveToAngle(const CameraAngle *angle) {
	Vec3 oldPosition;
	Vec3 newPosition;
	Vec3 sum;
	Vec3 result;

	_targetAngle.spec.getPosition(&oldPosition.x);
	angle->spec.getPosition(&newPosition.x);

	if (_useBoundaries)
		constrainToBoundaries(&oldPosition.x, &newPosition.x);

	_targetAngle.copySpecFrom(angle);
	Vector3::add(&sum.x, &_targetAngle.spec.target.x, &oldPosition.x);
	Vector3::subtract(&result.x, &sum.x, &newPosition.x);
	_targetAngle.spec.target = result;
	_targetAngle.notifyObservers();
	applyAngle(true, false);
}

void Camera::translate(int mask, float amount, bool apply) {
	if (fabs(amount) < kApproxEqualTolerance)
		return;

	if (isReverseDirection(mask))
		amount = -amount;

	int alongHeading = mask & 3;
	Scene *scene = g_engine->getCurrentScene();

	if (alongHeading == 3 || alongHeading == 1) {
		Vec3 position;
		Vec3 floorPoint;
		float drop = 0.0f;

		_targetAngle.spec.getPosition(&position.x);
		floorPoint = position;
		if (_useBoundaries && scene->snapPointToFloor(&floorPoint, nullptr))
			drop = position.y - floorPoint.y;

		double angle = _targetAngle.spec.horizAngle;

		position.x = (float)(sin(angle) * amount + position.x);
		position.z = (float)(cos(angle) * amount + position.z);

		if (drop != 0.0f) {
			floorPoint = position;
			if (scene->snapPointToFloor(&floorPoint, nullptr))
				position.y = floorPoint.y + drop;
		}

		_targetAngle.spec.setTargetFromPosition(&position.x);
	}

	if ((mask & 4) != 0 || (mask & 8) != 0) {
		Vec3 position;
		Vec3 floorPoint;
		float drop = 0.0f;

		_targetAngle.spec.getPosition(&position.x);
		floorPoint = position;
		if (_useBoundaries && scene->snapPointToFloor(&floorPoint, nullptr))
			drop = position.y - floorPoint.y;

		float rotated = _targetAngle.spec.horizAngle + kQuarterTurn;
		double angle = rotated;

		position.x = (float)(sin(angle) * amount + position.x);
		position.z = (float)(cos(angle) * amount + position.z);

		if (drop != 0.0f) {
			floorPoint = position;
			if (scene->snapPointToFloor(&floorPoint, nullptr))
				position.y = floorPoint.y + drop;
		}

		_targetAngle.spec.setTargetFromPosition(&position.x);
	}

	int vertical = mask & 0x30;
	if (vertical == 0x30 || vertical == 0x10)
		_targetAngle.spec.target.y = _targetAngle.spec.target.y + amount;

	_targetAngle.notifyObservers();

	if (apply)
		applyAngle(false, false);
}

bool Camera::isReverseDirection(int mask) {
	return (mask & 3) == 1 || (mask & 8) != 0 || (mask & 0x30) == 0x10;
}

void Camera::translateTowardTarget(int mask, float amount, bool apply) {
	if (fabs(amount) < kApproxEqualTolerance)
		return;

	if (isReverseDirection(mask))
		amount = -amount;

	int alongHeading = mask & 3;
	if (alongHeading == 3 || alongHeading == 1) {
		Vec3 eye;
		Vector3 direction;
		Vec3 step;
		Vec3 moved;

		_targetAngle.spec.getPosition(&eye.x);
		Vector3::subtract(&direction.x, &_targetAngle.spec.target.x, &eye.x);
		direction.normalize();
		Vector3::multiply(&step.x, &direction.x, amount);
		Vector3::add(&moved.x, &_targetAngle.spec.target.x, &step.x);
		_targetAngle.spec.target = moved;
	}

	if ((mask & 4) != 0 || (mask & 8) != 0) {
		float rotated = _targetAngle.spec.horizAngle + kQuarterTurn;
		double angle = rotated;
		Vec3 moved = _targetAngle.spec.target;

		moved.x = (float)(sin(angle) * amount + moved.x);
		moved.z = (float)(cos(angle) * amount + moved.z);
		_targetAngle.spec.target = moved;
	}

	int vertical = mask & 0x30;
	if (vertical == 0x30 || vertical == 0x10)
		_targetAngle.spec.target.y = _targetAngle.spec.target.y + amount;

	_targetAngle.notifyObservers();

	if (apply)
		applyAngle(false, false);
}

void Camera::rotateView(int mask, float amount, bool apply) {
	if (fabs(amount) < kApproxEqualTolerance)
		return;

	int alongHeading = mask & 3;
	if (alongHeading == 3 || (mask & 0x30) == 0x10)
		_targetAngle.spec.vertAngle = _targetAngle.spec.vertAngle - amount;

	if (alongHeading == 1 || (mask & 0x30) == 0x30)
		_targetAngle.spec.vertAngle = _targetAngle.spec.vertAngle + amount;

	if ((mask & 4) != 0)
		_targetAngle.spec.horizAngle = _targetAngle.spec.horizAngle + amount;

	if ((mask & 8) != 0)
		_targetAngle.spec.horizAngle = _targetAngle.spec.horizAngle - amount;

	float vertAngle = _targetAngle.spec.vertAngle;
	if (vertAngle < kMinPitch)
		vertAngle = kMinPitch;
	else if (vertAngle > kMaxPitch)
		vertAngle = kMaxPitch;

	_targetAngle.spec.horizAngle = Gk3Engine::wrapAngleTwoPi(_targetAngle.spec.horizAngle);
	_targetAngle.spec.vertAngle = vertAngle;
	_targetAngle.notifyObservers();

	if (apply)
		applyAngle(false, false);
}

void Camera::resetPitchAndClampHeight() {
	if (_forceCameraCuts)
		return;

	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	Vec3 position;
	Vec3 point;
	Vec3 outPoint;
	float desired;
	float ceiling = Vec3::huge.y;
	float floorHeight = -Vec3::huge.y;

	_targetAngle.spec.vertAngle = 0.0f;
	_targetAngle.spec.getPosition(&position.x);
	point = position;
	if (g_engine->getCurrentScene()->snapPointToFloor(&point, nullptr))
		desired = point.y + kHeightClamp;
	else
		desired = kHeightClamp;

	point.y = Vec3::huge.y;
	if (g_engine->traceSceneRay(sceneData->getGraphicsScene(), &position, &point, nullptr, 0, &outPoint, nullptr, nullptr, nullptr, nullptr))
		ceiling = outPoint.y;

	point.y = -Vec3::huge.y;
	if (g_engine->traceSceneRay(sceneData->getGraphicsScene(), &position, &point, nullptr, 0, &outPoint, nullptr, nullptr, nullptr, nullptr))
		floorHeight = outPoint.y;

	if (desired >= floorHeight) {
		if (desired > ceiling)
			desired = ceiling - sceneData->getCameraRadius();
	} else {
		desired = sceneData->getCameraRadius() + floorHeight;
	}

	if (fabs(position.y - desired) > kHeightTolerance) {
		position.y = desired;
		_targetAngle.spec.setTargetFromPosition(&position.x);
	}

	_targetAngle.notifyObservers();
	applyAngle(false, false);
}

void Camera::applyAngle(bool alreadyConstrained, bool isCut) {
	if (memcmp(&_currentAngle.spec, &_targetAngle.spec, sizeof(CameraAngleSpec)) == 0)
		return;

	Vec3 oldEye = *g_engine->getCameraPosition();

	g_engine->setCameraHeading(_targetAngle.spec.horizAngle, 0);
	g_engine->setCameraPitch(_targetAngle.spec.vertAngle, 0);
	g_engine->setCameraTarget(&_targetAngle.spec.target, 0);
	g_engine->setCameraDistance(_targetAngle.spec.distance, 1);

	float currentFov = _currentAngle.spec.getEffectiveFov();
	if (_targetAngle.spec.getEffectiveFov() != currentFov)
		g_engine->setViewport(&_viewRect, _front, _back, _targetAngle.spec.getEffectiveFov(), 1);

	if (_useBoundaries && !alreadyConstrained) {
		Vec3 newEye = *g_engine->getCameraPosition();
		Vector3 previousEye(oldEye.x, oldEye.y, oldEye.z);
		if (!previousEye.approxEquals(&newEye.x)) {
			Vec3 point = newEye;
			Vector3 direction;
			Vec3 sum;
			Vec3 result;

			Vector3::subtract(&direction.x, &_targetAngle.spec.target.x, &newEye.x);
			direction.normalize();
			direction.x = direction.x * kConstrainDistance;
			direction.y = direction.y * kConstrainDistance;
			direction.z = direction.z * kConstrainDistance;
			point.x = point.x + direction.x;
			point.y = point.y + direction.y;
			point.z = point.z + direction.z;

			if (isCut) {
				constrainToBoundaries(&point.x, &newEye.x);
				Vector3::add(&sum.x, &_targetAngle.spec.target.x, &point.x);
			} else {
				constrainToBoundaries(&oldEye.x, &newEye.x);
				Vector3::add(&sum.x, &_targetAngle.spec.target.x, &oldEye.x);
			}

			Vector3::subtract(&result.x, &sum.x, &newEye.x);
			_targetAngle.spec.target = result;
			_targetAngle.notifyObservers();
			g_engine->setCameraTarget(&_targetAngle.spec.target, 1);
		}
	}

	Vec3 focus;

	_currentAngle.copySpecFrom(&_targetAngle);
	getFocusPoint(&focus.x);
	g_engine->setListener(&focus, _targetAngle.spec.horizAngle, _targetAngle.spec.vertAngle);

	Scene *scene = g_engine->getCurrentScene();
	if (scene)
		scene->onCameraChanged();
	else
		warning("Camera::applyAngle(): no scene is loaded");

	_lastObject = nullptr;
}

} // End of namespace Gk3
