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

#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_look_target.h"

namespace Gk3 {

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

} // End of namespace Gk3
