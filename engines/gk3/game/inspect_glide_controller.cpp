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
#include "gk3/game/camera.h"
#include "gk3/game/inspect_glide_controller.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

InspectGlideController::InspectGlideController(const CameraAngle *angle, ModelObject *object, const Notify *notify) : GlideController(angle, notify, 0.0f), _target(object) {
}

InspectGlideController::InspectGlideController(int dynamicCtor) : GlideController(dynamicCtor), _target(nullptr) {
}

InspectGlideController::~InspectGlideController() {
}

InspectGlideController *InspectGlideController::createInstance() {
	return new InspectGlideController(0);
}

void InspectGlideController::serializeFieldsCallback(InspectGlideController *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void InspectGlideController::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mTarget", (void **)&_target, ClassInfo::findByName("ModelObject"));
}

void InspectGlideController::finish() {
	if (!_done) {
		GlideController::finish();
		g_engine->getApp()->getCamera()->_lastObject = _target;
	}
}

} // End of namespace Gk3
