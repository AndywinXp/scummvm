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
#include "gk3/base/math_types.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kDefaultNearDistance = 12.0f;
static const float kDefaultFarDistance = 24000.0f;
static const float kHalfRightAngle = 0.70710677f;
static const float kDegreesToRadians = 0.017453292f;
static const float kHalfPi = 1.5707964f;
static const float kDefaultFovDegrees = 60.0f;

GCamera::GCamera() {
	ClassInfo::registerObject("GCamera", this);
	_transform = Matrix4x3::identity;
	_transform.m00 = 2147483600.0f;
	_targetPos = Vec3::zero;
	_viewDist = 10.0f;
	_horizAngle = 0.0f;
	_vertAngle = 0.0f;
	_eyePos = Vec3::zero;
	_viewWidth = g_engine->getScreenWidth();
	_viewHeight = g_engine->getScreenHeight();
	_aspectScale = 1.0f;
	_fov = kDefaultFovDegrees * kDegreesToRadians;

	double fovScale = tan(_fov * 0.5);

	_fovScale = (float)fovScale;
	_invFovScale = (float)(1.0 / fovScale);

	_clipPlanes[0].normal.x = 0.0f;
	_clipPlanes[0].normal.y = 0.0f;
	_clipPlanes[0].normal.z = 1.0f;
	_clipPlanes[0].distance = (float)(-(fovScale * 12.0));
	_clipPlanes[1].normal.x = 0.0f;
	_clipPlanes[1].normal.y = 0.0f;
	_clipPlanes[1].normal.z = -1.0f;
	_clipPlanes[1].distance = (float)(fovScale * 24000.0);
	_clipPlanes[2].normal.x = kHalfRightAngle;
	_clipPlanes[2].normal.y = 0.0f;
	_clipPlanes[2].normal.z = kHalfRightAngle;
	_clipPlanes[2].distance = 0.0f;
	_clipPlanes[3].normal.x = -kHalfRightAngle;
	_clipPlanes[3].normal.y = 0.0f;
	_clipPlanes[3].normal.z = kHalfRightAngle;
	_clipPlanes[3].distance = 0.0f;
	_clipPlanes[4].normal.x = 0.0f;
	_clipPlanes[4].normal.y = -kHalfRightAngle;
	_clipPlanes[4].normal.z = kHalfRightAngle;
	_clipPlanes[4].distance = 0.0f;
	_clipPlanes[5].normal.x = 0.0f;
	_clipPlanes[5].normal.y = kHalfRightAngle;
	_clipPlanes[5].normal.z = kHalfRightAngle;
	_clipPlanes[5].distance = 0.0f;
}

GCamera::GCamera(int dynamicCtor) {
	ClassInfo::registerObject("GCamera", this);
	_transform = Matrix4x3::identity;
	_transform.m00 = 2147483600.0f;
	_targetPos = Vec3::zero;
	_horizAngle = 0.0f;
	_vertAngle = 0.0f;
	_viewDist = 0.0f;
	_eyePos = Vec3::zero;
	_viewWidth = 0;
	_viewHeight = 0;
	_fov = 0.0f;
	_aspectScale = 0.0f;
	_fovScale = 0.0f;
	_invFovScale = 0.0f;

	for (int i = 0; i < 6; i++) {
		_clipPlanes[i].normal = Vec3::zero;
		_clipPlanes[i].distance = 0.0f;
	}
}

GCamera::~GCamera() {
	ClassInfo::unregisterObject("GCamera", this);
}

ClassInfo *GCamera::initClassInfo() {
	return new ClassInfo("GCamera", 3, 208, 50, reinterpret_cast<CreateInstanceFunction>(&GCamera::createInstance), reinterpret_cast<PersistCallbackFunction>(&GCamera::serializeFieldsCallback), nullptr, 0, nullptr);
}

GCamera *GCamera::createInstance() {
	GCamera *camera = new GCamera(0);
	ClassInfo *info = ClassInfo::findByName("GCamera");

	if (info)
		info->registerHeapInstance(camera, kInstanceKindHeap);

	return camera;
}

void GCamera::serializeFieldsCallback(GCamera *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GCamera::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;
	const int32 defaultZeroInt = 0;

	Persist::persistVec3(persist, "m_TargetPos", &_targetPos, &Vec3::zero);
	Persist::persistValue(persist, "m_HorizAngle", &_horizAngle, &defaultZeroFloat);
	Persist::persistValue(persist, "m_VertAngle", &_vertAngle, &defaultZeroFloat);
	Persist::persistValue(persist, "m_ViewDist", &_viewDist, &defaultZeroFloat);
	Persist::persistVec3(persist, "m_EyePos", &_eyePos, &Vec3::zero);
	Persist::persistMatrix4x3(persist, "m_Transform", &_transform);
	Persist::persistValue(persist, "m_ViewWidth", &_viewWidth, &defaultZeroInt);
	Persist::persistValue(persist, "m_ViewHeight", &_viewHeight, &defaultZeroInt);
	Persist::persistValue(persist, "m_Fov", &_fov, &defaultZeroFloat);
	persist->persistPlaneArray("m_ClipPlanes", _clipPlanes, _clipPlanes + 6, 1);
	Persist::persistValue(persist, "m_AspectScale", &_aspectScale, &defaultZeroFloat);
	Persist::persistValue(persist, "m_FovScale", &_fovScale, &defaultZeroFloat);
	Persist::persistValue(persist, "m_InvFovScale", &_invFovScale, &defaultZeroFloat);
}

void GCamera::setTargetPos(const Vec3 *position, int update) {
	_targetPos = *position;

	if (update)
		updateTransform();
}

void GCamera::setViewDistance(float distance, int update) {
	_viewDist = distance;

	if (update)
		updateTransform();
}

void GCamera::setHorizAngle(float angle, int update) {
	_horizAngle = Gk3Engine::wrapAngleTwoPi(angle);

	if (update)
		updateTransform();
}

void GCamera::setVertAngle(float angle, int update) {
	_vertAngle = Gk3Engine::wrapAngleTwoPi(angle);

	if (update)
		updateTransform();
}

void GCamera::updateTransform() {
	if (_viewHeight == 0) {
		warning("GCamera::updateTransform(): the view height is zero");
		return;
	}

	Matrix4x3 matrix = Matrix4x3::identity;

	matrix.translateZ = -_viewDist + matrix.translateZ;
	matrix.rotateX(_vertAngle);
	matrix.rotateY(_horizAngle);
	matrix.translateX = _targetPos.x + matrix.translateX;
	matrix.translateY = _targetPos.y + matrix.translateY;
	matrix.translateZ = _targetPos.z + matrix.translateZ;
	_eyePos = Vec3::zero;
	matrix.transformPoints(&_eyePos.x, &_eyePos.x, 1, 12);

	Vector3 direction(_targetPos.x - _eyePos.x, _targetPos.y - _eyePos.y, _targetPos.z - _eyePos.z);
	Vector3 forward = direction;

	forward.normalize();

	Vector3 up(-(forward.x * forward.y), 1.0f - forward.y * forward.y, -(forward.z * forward.y));

	up.normalize();

	Vector3 right;

	Vector3::cross(&right.x, &up.x, &forward.x);

	_transform.m01 = up.x;
	_transform.m00 = right.x;
	_transform.m11 = up.y;
	_transform.m10 = right.y;
	_transform.m21 = up.z;
	_transform.m20 = right.z;
	_transform.m02 = forward.x;
	_transform.m12 = forward.y;
	_transform.m22 = forward.z;
	_transform.translateX = -_eyePos.z * right.z + -_eyePos.y * right.y + -_eyePos.x * right.x;
	_transform.translateY = -_eyePos.z * up.z + -_eyePos.y * up.y + -_eyePos.x * up.x;

	Vector3 negatedEye(-_eyePos.x, -_eyePos.y, -_eyePos.z);

	_transform.translateZ = negatedEye.z * forward.z + negatedEye.y * forward.y + negatedEye.x * forward.x;

	float aspect = (float)((double)_viewWidth / (double)_viewHeight);

	_aspectScale = aspect;

	float scaleZ = (float)(tan(_fov * 0.5) * aspect);

	_fovScale = scaleZ;
	_invFovScale = (float)(1.0 / scaleZ);
	_transform.scale(1.0f, aspect, scaleZ);
}

const Matrix4x3 *GCamera::getViewToWorld(Matrix4x3 *out) {
	if (_viewHeight == 0) {
		warning("GCamera::getViewToWorld(): the view height is zero");
		return out;
	}

	*out = Matrix4x3::identity;
	out->translateZ = out->translateZ - _viewDist;
	out->rotateX(_vertAngle);
	out->rotateY(_horizAngle);
	out->translateX = _targetPos.x + out->translateX;
	out->translateY = _targetPos.y + out->translateY;
	out->translateZ = _targetPos.z + out->translateZ;
	_eyePos = Vec3::zero;
	out->transformPoints(&_eyePos.x, &_eyePos.x, 1, 12);

	Vector3 direction(_targetPos.x - _eyePos.x, _targetPos.y - _eyePos.y, _targetPos.z - _eyePos.z);
	Vector3 forward = direction;

	forward.normalize();

	Vector3 up(-(forward.x * forward.y), 1.0f - forward.y * forward.y, -(forward.z * forward.y));

	up.normalize();

	Vector3 right;

	Vector3::cross(&right.x, &up.x, &forward.x);

	*out = Matrix4x3::identity;

	double aspect = (double)_viewWidth / (double)_viewHeight;

	out->scale(1.0f, (float)(1.0 / aspect), _invFovScale);

	float forwardDot = forward.z * _eyePos.z + forward.y * _eyePos.y + forward.x * _eyePos.x;
	float upDot = up.z * _eyePos.z + up.y * _eyePos.y + up.x * _eyePos.x;

	out->translateX = right.z * _eyePos.z + right.y * _eyePos.y + right.x * _eyePos.x + out->translateX;
	out->translateY = upDot + out->translateY;
	out->translateZ = forwardDot + out->translateZ;

	Matrix4x3 basis = Matrix4x3::identity;

	basis.m00 = right.x;
	basis.m01 = right.y;
	basis.m02 = right.z;
	basis.m10 = up.x;
	basis.m11 = up.y;
	basis.m12 = up.z;
	basis.m20 = forward.x;
	basis.m21 = forward.y;
	basis.m22 = forward.z;
	out->multiply(&basis);
	return out;
}

void GCamera::setViewport(int32 width, int32 height, float nearDistance, float farDistance, float fov) {
	float nearValue = nearDistance;
	float farValue = farDistance;

	if (nearValue == 0.0f)
		nearValue = kDefaultNearDistance;

	if (farValue == 0.0f)
		farValue = kDefaultFarDistance;

	float fovValue = fov;

	if (fov == 0.0f)
		fovValue = kDefaultFovDegrees * kDegreesToRadians;

	_fov = fovValue;
	_viewWidth = width;
	_viewHeight = height;
	updateTransform();
	_clipPlanes[0].distance = -(nearValue * _fovScale);
	_clipPlanes[1].distance = farValue * _fovScale;
}

void GCamera::getViewport(int32 *width, int32 *height, float *nearDistance, float *farDistance, float *fov) {
	if (width)
		*width = _viewWidth;

	if (height)
		*height = _viewHeight;

	if (nearDistance)
		*nearDistance = -(_invFovScale * _clipPlanes[0].distance);

	if (farDistance)
		*farDistance = _invFovScale * _clipPlanes[1].distance;

	if (fov)
		*fov = _fov;
}

void GCamera::setEyePos(const Vec3 *eye) {
	float deltaX = _targetPos.x - eye->x;
	float deltaY = _targetPos.y - eye->y;
	float deltaZ = _targetPos.z - eye->z;

	_viewDist = (float)sqrt(deltaZ * deltaZ + deltaY * deltaY + deltaX * deltaX);
	_horizAngle = (float)atan2(deltaX, deltaZ);

	Vector3 direction(_targetPos.x - eye->x, _targetPos.y - eye->y, _targetPos.z - eye->z);

	direction.normalize();

	float cosine = direction.y;
	if (!(cosine >= -1.0f))
		cosine = -1.0f;
	else if (cosine > 1.0f)
		cosine = 1.0f;

	_vertAngle = (float)(acos(cosine) - kHalfPi);
	updateTransform();
}

} // End of namespace Gk3
