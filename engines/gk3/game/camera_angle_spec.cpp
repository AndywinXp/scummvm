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
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vector3.h"
#include "gk3/game/camera_angle_spec.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const int kDefaultCameraAngleType = 1;

CameraAngleSpec::CameraAngleSpec() {
	horizAngle = 0.0f;
	vertAngle = 0.0f;
	target.x = 0.0f;
	target.y = 0.0f;
	target.z = 0.0f;
	distance = 1.0f;
	fov = 0.0f;
	type = 0;
}

CameraAngleSpec::CameraAngleSpec(float horiz, float vert, const float *targetPosition, float cameraDistance, float cameraFov, int angleType) {
	horizAngle = horiz;
	vertAngle = vert;
	target.x = targetPosition[0];
	target.y = targetPosition[1];
	target.z = targetPosition[2];
	distance = cameraDistance;
	fov = cameraFov;
	type = angleType;
}

CameraAngleSpec::CameraAngleSpec(int dynamicCtor) {
	horizAngle = 0.0f;
	vertAngle = 0.0f;
	target.x = 0.0f;
	target.y = 0.0f;
	target.z = 0.0f;
	distance = 0.0f;
	fov = 0.0f;
	type = 0;
}

CameraAngleSpec::~CameraAngleSpec() {
}

CameraAngleSpec *CameraAngleSpec::createInstance() {
	return new CameraAngleSpec(0);
}

void CameraAngleSpec::serializeFieldsCallback(CameraAngleSpec *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraAngleSpec::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;

	Persist::persistValue(persist, "mHorizAngle", &horizAngle, &defaultZeroFloat);
	Persist::persistValue(persist, "mVertAngle", &vertAngle, &defaultZeroFloat);
	Persist::persistVec3(persist, "mTarget", &target, &Vec3::zero);
	Persist::persistValue(persist, "mDistance", &distance, &defaultZeroFloat);
	Persist::persistValue(persist, "mFOV", &fov, &defaultZeroFloat);
	persist->persistCameraAngleType("mType", &type, &kDefaultCameraAngleType);
}

void CameraAngleSpec::getPosition(float *out) const {
	Vector3 invalid(Vec3::huge.x, Vec3::huge.y, Vec3::huge.z);
	if (invalid.approxEquals(&target.x)) {
		out[0] = Vec3::huge.x;
		out[1] = Vec3::huge.y;
		out[2] = Vec3::huge.z;
		return;
	}

	Matrix4x3 matrix = Matrix4x3::identity;

	matrix.translateZ = matrix.translateZ - distance;
	matrix.rotateX(vertAngle);
	matrix.rotateY(horizAngle);
	matrix.translateBy(&target.x);
	out[0] = 0.0f;
	out[1] = 0.0f;
	out[2] = 0.0f;
	matrix.transformPoints(out, out, 1, 12);
}

float CameraAngleSpec::getEffectiveFov() const {
	if (fov != 0.0f)
		return fov;

	Scene *scene = g_engine->getCurrentScene();
	if (!scene || !scene->getSceneData()) {
		warning("CameraAngleSpec::getEffectiveFov(): no scene is loaded");
		return 0.0f;
	}

	return scene->getSceneData()->getDefaultFov();
}

void CameraAngleSpec::setTargetFromPosition(const float *position) {
	Vector3 invalid(Vec3::huge.x, Vec3::huge.y, Vec3::huge.z);
	if (invalid.approxEquals(position)) {
		target = Vec3::huge;
		return;
	}

	Matrix4x3 matrix = Matrix4x3::identity;

	matrix.rotateX(vertAngle);
	matrix.rotateY(horizAngle);
	matrix.translateBy(position);
	target.x = 0.0f;
	target.z = distance;
	target.y = 0.0f;
	matrix.transformPoints(&target.x, &target.x, 1, 12);
}

Common::String CameraAngleSpec::toSifString() const {
	Common::String result = Common::String::format("angle={%.2f, %.2f}, pos={%.2f, %.2f, %.2f}", horizAngle * 57.295776f, vertAngle * 57.295776f, target.x, target.y, target.z);

	if (fov != 0.0f)
		result += Common::String::format(", fov=%.1f", fov * 57.295776f);

	return result;
}

bool CameraAngleSpec::operator==(const CameraAngleSpec &other) const {
	if (fabs(horizAngle - other.horizAngle) < kApproxEqualTolerance && fabs(vertAngle - other.vertAngle) < kApproxEqualTolerance && fabs(distance - other.distance) < kApproxEqualTolerance) {
		float otherFov = other.getEffectiveFov();
		if (fabs(getEffectiveFov() - otherFov) < kApproxEqualTolerance) {
			Vector3 first(target.x, target.y, target.z);
			if (first.approxEquals(&other.target.x))
				return true;
		}
	}

	return false;
}

} // End of namespace Gk3
