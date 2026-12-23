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

#include "gk3/game/camera_angle.h"

namespace Gk3 {

CameraAngle::CameraAngle() : Subject(), spec() {
}

CameraAngle::CameraAngle(const CameraAngleSpec &angleSpec) : Subject(), spec(angleSpec) {
}

CameraAngle::CameraAngle(float horiz, float vert, const float *targetPosition, float cameraDistance, float cameraFov, int angleType) : Subject(), spec(horiz, vert, targetPosition, cameraDistance, cameraFov, angleType) {
}

CameraAngle::CameraAngle(int dynamicCtor) : Subject(dynamicCtor), spec(dynamicCtor) {
}

CameraAngle::~CameraAngle() {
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

} // End of namespace Gk3
