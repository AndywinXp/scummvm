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

#ifndef GK3_GAME_CAMERA_ANGLE_H
#define GK3_GAME_CAMERA_ANGLE_H

#include "common/scummsys.h"

#include "gk3/base/subject.h"
#include "gk3/game/camera_angle_spec.h"

namespace Gk3 {

class ClassInfo;

class CameraAngle : public Subject {
public:
	CameraAngle();
	explicit CameraAngle(const CameraAngleSpec &angleSpec);
	CameraAngle(float horiz, float vert, const float *targetPosition, float cameraDistance, float cameraFov, int angleType);
	explicit CameraAngle(int dynamicCtor);
	~CameraAngle() override;

	static void *operator new(size_t size);
	static CameraAngle *createInstance();
	static ClassInfo *initClassInfo();

	void setTarget(const float *targetPosition, bool notify);
	void setDistance(float cameraDistance, bool notify);
	void setFov(float cameraFov, bool notify);
	CameraAngle *copySpecFrom(const CameraAngle *other);

	CameraAngleSpec spec;
};

} // End of namespace Gk3

#endif // GK3_GAME_CAMERA_ANGLE_H
