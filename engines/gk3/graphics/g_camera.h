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

#ifndef GK3_GRAPHICS_G_CAMERA_H
#define GK3_GRAPHICS_G_CAMERA_H

#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/vec3.h"
#include "gk3/graphics/plane.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class GCamera {
public:
	GCamera();
	explicit GCamera(int dynamicCtor);
	virtual ~GCamera();

	void setTargetPos(const Vec3 *position, int update);
	void setViewDistance(float distance, int update);
	void setHorizAngle(float angle, int update);
	void setVertAngle(float angle, int update);
	void updateTransform();
	const Matrix4x3 *getViewToWorld(Matrix4x3 *out);
	void setViewport(int32 width, int32 height, float nearDistance, float farDistance, float fov);
	void getViewport(int32 *width, int32 *height, float *nearDistance, float *farDistance, float *fov);
	void setEyePos(const Vec3 *eye);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GCamera *object, Persist *persist, int version);
	static GCamera *createInstance();
	static ClassInfo *initClassInfo();

	const Vec3 *getTargetPos() const { return &_targetPos; }
	float getHorizAngle() const { return _horizAngle; }
	float getVertAngle() const { return _vertAngle; }
	float getViewDist() const { return _viewDist; }
	float getAspectScale() const { return _aspectScale; }
	float getFovScale() const { return _fovScale; }
	const Vec3 *getEyePos() const { return &_eyePos; }
	const Matrix4x3 *getTransform() const { return &_transform; }
	const Plane *getClipPlanes() const { return _clipPlanes; }

private:
	Vec3 _targetPos;
	float _horizAngle;
	float _vertAngle;
	float _viewDist;
	Vec3 _eyePos;
	Matrix4x3 _transform;
	int32 _viewWidth;
	int32 _viewHeight;
	float _fov;
	Plane _clipPlanes[6];
	float _aspectScale;
	float _fovScale;
	float _invFovScale;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_CAMERA_H
