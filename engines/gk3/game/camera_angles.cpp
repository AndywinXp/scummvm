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
#include "gk3/dev/report_scope.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_look_target.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/camera_angle_spec.h"
#include "gk3/game/camera_spec.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const int kDefaultCameraAngleType = 1;
static const float kRadiansToDegrees = 57.295776f;

typedef Common::StableMap<Common::String, CameraAngle *, StringLessNoCase> CameraAngleMap;

CameraAngle::CameraAngle() : Subject(), spec() {
	ClassInfo::registerObject("CameraAngle", this);
}

CameraAngle::CameraAngle(const CameraAngleSpec &angleSpec) : Subject(), spec(angleSpec) {
	ClassInfo::registerObject("CameraAngleSpec", &spec);
	ClassInfo::registerObject("CameraAngle", this);
}

CameraAngle::CameraAngle(float horiz, float vert, const float *targetPosition, float cameraDistance, float cameraFov, int angleType) : Subject(), spec(horiz, vert, targetPosition, cameraDistance, cameraFov, angleType) {
	ClassInfo::registerObject("CameraAngle", this);
}

CameraAngle::CameraAngle(int dynamicCtor) : Subject(dynamicCtor), spec(dynamicCtor) {
	ClassInfo::registerObject("CameraAngle", this);
}

CameraAngle::~CameraAngle() {
	ClassInfo::unregisterObject("CameraAngle", this);
}

void *CameraAngle::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CameraAngle", kInstanceKindHeap);
}

ClassInfo *CameraAngle::initClassInfo() {
	const char *const parents[] = {"CameraAngleSpec", Subject::getRegisteredName()};

	return new ClassInfo("CameraAngle", 1, 56, 500, reinterpret_cast<CreateInstanceFunction>(&CameraAngle::createInstance), nullptr, nullptr, 2, parents);
}

CameraAngle *CameraAngle::createInstance() {
	return new CameraAngle(0);
}

void CameraAngle::setTarget(const float *targetPosition, bool notify) {
	spec.target.x = targetPosition[0];
	spec.target.y = targetPosition[1];
	spec.target.z = targetPosition[2];

	if (notify)
		notifyObservers();
}

void CameraAngle::setDistance(float cameraDistance, bool notify) {
	spec.distance = cameraDistance;

	if (notify)
		notifyObservers();
}

void CameraAngle::setFov(float cameraFov, bool notify) {
	spec.fov = cameraFov;

	if (notify)
		notifyObservers();
}

CameraAngle *CameraAngle::copySpecFrom(const CameraAngle *other) {
	if (!other) {
		warning("CameraAngle::copySpecFrom(): no source angle");
		return this;
	}

	spec = other->spec;
	notifyObservers();
	return this;
}

CameraAngleSpec::CameraAngleSpec() {
	ClassInfo::registerObject("CameraAngleSpec", this);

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
	ClassInfo::registerObject("CameraAngleSpec", this);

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
	ClassInfo::registerObject("CameraAngleSpec", this);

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
	ClassInfo::unregisterObject("CameraAngleSpec", this);
}

void *CameraAngleSpec::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CameraAngleSpec", kInstanceKindHeap);
}

ClassInfo *CameraAngleSpec::initClassInfo() {
	return new ClassInfo("CameraAngleSpec", 1, 32, 500, reinterpret_cast<CreateInstanceFunction>(&CameraAngleSpec::createInstance), reinterpret_cast<PersistCallbackFunction>(&CameraAngleSpec::serializeFieldsCallback), nullptr, 0, nullptr);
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

CameraSpec::CameraSpec() {
	angle = Vec2::invalid;
	position = Vec3::huge;
	fov = 0.0f;
}

bool CameraSpec::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = persistFields(persist);

	persist->endObject();
	return result;
}

bool CameraSpec::persistFields(Persist *persist) {
	const float defaultZeroFloat = 0.0f;

	bool result = Persist::persistString(persist, "label", &label);

	if (!Persist::persistVec2(persist, "angle", &angle, &Vec2::zero))
		result = false;

	if (!Persist::persistVec3(persist, "pos", &position, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "FOV", &fov, &defaultZeroFloat))
		return false;

	return result;
}

bool CameraSpec::operator==(const CameraSpec &other) const {
	return label.compareToIgnoreCase(other.label) == 0;
}

CameraAngleLookTarget::CameraAngleLookTarget(CameraAngle *subject) : LookTarget(), Observer(), _cameraAngle(subject) {
	_continuous = false;
	_needsUpdate = true;
	subject->addObserver(this);
}

CameraAngleLookTarget::~CameraAngleLookTarget() {
}

void CameraAngleLookTarget::updatePosition() {
	Vec3 position;

	_cameraAngle->spec.getPosition(&position.x);
	setPosition(&position.x);
}

void CameraAngleLookTarget::onSubjectChanged(Subject *subject) {
	setNeedsUpdate();
}

CameraAngleMgr::CameraAngleMgr() {
	ClassInfo::registerObject("CameraAngleMgr", this);
}

CameraAngleMgr::CameraAngleMgr(int dynamicCtor) {
	ClassInfo::registerObject("CameraAngleMgr", this);
}

CameraAngleMgr::~CameraAngleMgr() {
	ClassInfo::unregisterObject("CameraAngleMgr", this);

	clear();
}

void *CameraAngleMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CameraAngleMgr", kInstanceKindHeap);
}

ClassInfo *CameraAngleMgr::initClassInfo() {
	return new ClassInfo("CameraAngleMgr", 1, 20, 200, reinterpret_cast<CreateInstanceFunction>(&CameraAngleMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&CameraAngleMgr::serializeFieldsCallback), nullptr, 0, nullptr);
}

CameraAngleMgr *CameraAngleMgr::createInstance() {
	return new CameraAngleMgr(0);
}

void CameraAngleMgr::serializeFieldsCallback(CameraAngleMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraAngleMgr::serializeFields(Persist *persist, int version) {
	persist->persistMapStringCameraAngle("mAngles", &_angles, 1);
}

void CameraAngleMgr::glideTo(const char *name, const Notify *notify, bool requireCinematics, float steps, bool remember) {
	CameraAngle *angle = getAngle(name);
	if (angle)
		g_engine->getApp()->getCamera()->glideTo(angle, notify, requireCinematics, steps, remember);
	else if (Gk3Engine::isDeveloperMode())
		warning("CameraAngleMgr::glideTo(): camera angle '%s' does not exist", name);
}

void CameraAngleMgr::cutTo(const char *name, bool requireCinematics, bool remember) {
	CameraAngle *angle = getAngle(name);
	if (angle)
		g_engine->getApp()->getCamera()->cutTo(angle, requireCinematics, remember);
	else if (Gk3Engine::isDeveloperMode())
		warning("CameraAngleMgr::cutTo(): camera angle '%s' does not exist", name);
}

void CameraAngleMgr::addAngle(const char *name, const CameraAngle *angle) {
	if (getAngle(name) && Gk3Engine::isDeveloperMode())
		warning("CameraAngleMgr::addAngle(): attempt to insert duplicate camera angle %s", name);

	setAngle(name, angle);
}

void CameraAngleMgr::setAngle(const char *name, const CameraAngle *angle) {
	CameraAngle *copy = new CameraAngle();

	copy->copySpecFrom(angle);

	CameraAngleMap::iterator found = _angles.find(name);
	if (found == _angles.end()) {
		_angles[name] = copy;
	} else {
		delete found->second;
		found->second = copy;
	}
}

CameraAngle *CameraAngleMgr::getAngle(const char *name) {
	CameraAngleMap::iterator found = _angles.find(name);
	if (found == _angles.end())
		return nullptr;

	return found->second;
}

int32 CameraAngleMgr::getAngleNamesByType(Common::Array<Common::String> *outNames, int type, bool includeOutOfBounds) {
	int32 count = 0;

	for (CameraAngleMap::iterator it = _angles.begin(); it != _angles.end(); ++it) {
		if (type != -1 && it->second->spec.type != type)
			continue;

		Vec3 position;
		it->second->spec.getPosition(&position.x);

		bool inBounds = g_engine->getApp()->getCamera()->isPathInBounds(&position.x);
		if (!inBounds && !includeOutOfBounds) {
			if (Gk3Engine::isDeveloperMode())
				warning("CameraAngleMgr::getAngleNamesByType(): camera ('%s') outside bounds", it->first.c_str());
		} else {
			outNames->push_back(it->first);
			count++;

			if (!inBounds && Gk3Engine::isDeveloperMode())
				warning("CameraAngleMgr::getAngleNamesByType(): camera ('%s') outside bounds", it->first.c_str());
		}
	}

	return count;
}

int32 CameraAngleMgr::getAngleCount() const {
	return _angles.size();
}

Common::String CameraAngleMgr::getAngleName(int32 index) {
	if (index < 0 || index >= (int32)_angles.size()) {
		warning("CameraAngleMgr::getAngleName(): index %d out of range", index);
		return Common::String();
	}

	CameraAngleMap::iterator it = _angles.begin();

	for (int32 i = 0; i < index; i++)
		++it;

	return it->first;
}

void CameraAngleMgr::clear() {
	for (CameraAngleMap::iterator it = _angles.begin(); it != _angles.end(); ++it)
		delete it->second;

	_angles.clear();
}

void CameraAngleSpec::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	float fovDegrees = getEffectiveFov() * kRadiansToDegrees;
	float vertDegrees = vertAngle * kRadiansToDegrees;
	float horizDegrees = horizAngle * kRadiansToDegrees;

	scope.print("angles: horizontal = %f, vertical = %f\ntarget: x = %f, y = %f, z = %f\ndistance = %f\nfield of view = %f\ntype = %s\nSIF: angle={%.2f, %.2f}, pos={%.2f, %.2f, %.2f}\n", horizDegrees, vertDegrees, target.x, target.y, target.z, distance, fovDegrees, Gk3Engine::cameraAngleTypeToString(type), horizDegrees, vertDegrees, target.x, target.y, target.z);
}

void CameraAngleSpec::dumpShort(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	float vertDegrees = vertAngle * kRadiansToDegrees;
	float horizDegrees = horizAngle * kRadiansToDegrees;
	float fovDegrees = getEffectiveFov() * kRadiansToDegrees;

	scope.print("h=%.2f, v=%.2f, pos=(%.2f,%.2f,%.2f), fov=%.2f", horizDegrees, vertDegrees, target.x, target.y, target.z, fovDegrees);

	if (!parent)
		scope.print("\n");
}

void CameraAngleMgr::dump(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (Common::StableMap<Common::String, CameraAngle *, StringLessNoCase>::const_iterator it = _angles.begin(); it != _angles.end(); ++it) {
		scope.print("%s = ", it->first.c_str());
		it->second->spec.dumpShort(&scope);
		scope.print("\n");
	}
}

void Camera::printReport(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	_targetAngle.spec.dump(&scope);
	scope.print("smooth motion = %s\nusing boundaries = %s\n", Gk3Engine::toString(_smoothMotion), Gk3Engine::toString(_useBoundaries));
}

void Camera::dumpCurrentAngle(const ReportScope *stream) const {
	_targetAngle.spec.dumpShort(stream);
}

} // End of namespace Gk3
