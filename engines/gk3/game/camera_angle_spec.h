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

#ifndef GK3_GAME_CAMERA_ANGLE_SPEC_H
#define GK3_GAME_CAMERA_ANGLE_SPEC_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/vec3.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class ReportScope;

class CameraAngleSpec {
public:
	CameraAngleSpec();
	CameraAngleSpec(float horiz, float vert, const float *targetPosition, float cameraDistance, float cameraFov, int angleType);
	explicit CameraAngleSpec(int dynamicCtor);
	~CameraAngleSpec();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CameraAngleSpec *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static CameraAngleSpec *createInstance();
	static ClassInfo *initClassInfo();

	Common::String toSifString() const;
	void getPosition(float *out) const;
	float getEffectiveFov() const;
	void setTargetFromPosition(const float *position);
	bool operator==(const CameraAngleSpec &other) const;

	void dump(const ReportScope *parent) const;
	void dumpShort(const ReportScope *parent) const;

	float horizAngle;
	float vertAngle;
	Vec3 target;
	float distance;
	float fov;
	int type;
};

} // End of namespace Gk3

#endif // GK3_GAME_CAMERA_ANGLE_SPEC_H
