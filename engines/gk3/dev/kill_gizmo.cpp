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
#include "gk3/dev/dev_control.h"
#include "gk3/dev/gizmo.h"
#include "gk3/dev/kill_gizmo.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

KillGizmo::KillGizmo(bool dynamicCtor) : Callback(), _gizmo(nullptr) {
}

KillGizmo::KillGizmo(Gizmo *gizmo) : Callback(), _gizmo(gizmo) {
}

KillGizmo::~KillGizmo() {
}

KillGizmo *KillGizmo::createInstance() {
	return new KillGizmo(false);
}

void KillGizmo::serializeFieldsCallback(KillGizmo *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void KillGizmo::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mGizmo", (void **)&_gizmo, ClassInfo::findByName("Gizmo"));
}

void KillGizmo::execute() {
	g_engine->getApp()->getDevControl()->removeGizmo(_gizmo);
}

} // End of namespace Gk3
