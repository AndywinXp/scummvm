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

#include "gk3/game/camera_controller.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CameraController::CameraController(const char *name) : ParentControl(), _name(name), _canAbort(false) {
}

CameraController::CameraController(int dynamicCtor) : ParentControl(dynamicCtor), _canAbort(false) {
}

CameraController::~CameraController() {
}

void CameraController::serializeFieldsCallback(CameraController *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraController::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistString(persist, "mName", &_name);
	Persist::persistBool(persist, "mCanAbort", &_canAbort, &defaultFalse);
}

void CameraController::applyRect(const Rect *rect) {
	setRect(rect);
}

bool CameraController::getCanAbort() const {
	return _canAbort;
}

Common::String CameraController::getName() const {
	return _name;
}

void CameraController::onAborted() {
}

} // End of namespace Gk3
