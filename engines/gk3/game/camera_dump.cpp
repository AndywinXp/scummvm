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
#include "gk3/dev/report_scope.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/camera_angle_spec.h"

namespace Gk3 {

static const float kRadiansToDegrees = 57.295776f;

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
