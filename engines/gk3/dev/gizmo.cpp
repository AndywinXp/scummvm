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
#include "gk3/base/callback_mgr.h"
#include "gk3/base/notify.h"
#include "gk3/dev/gizmo.h"
#include "gk3/dev/kill_gizmo.h"
#include "gk3/dev/primitive.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const char *const kGizmoKindNames[4] = {
	"Position", "Camera Angle", "Walker Boundary", "Global Light"
};

Gizmo::Gizmo(const char *name, int kind) : GizmoBase(), BroadcastTarget(), _name(name), _type(kind), _dataSubject(nullptr) {
}

Gizmo::Gizmo(int kind) : GizmoBase(), BroadcastTarget(), _type(kind), _dataSubject(nullptr) {
	if (kind < 0 || kind >= kKindCount) {
		warning("Gizmo::Gizmo(): kind %d is outside the 4 gizmo kinds", kind);
		kind = 0;
		_type = 0;
	}

	int32 *counters = g_engine->getGizmoInstanceCounters();
	int32 counter = counters[kind];

	counters[kind] = counter + 1;
	_name = Common::String::format("%s:%d", kGizmoKindNames[kind], counter);
}

Gizmo::Gizmo(bool dynamicCtor) : GizmoBase(dynamicCtor), BroadcastTarget(dynamicCtor), _type(0), _dataSubject(nullptr) {
}

Gizmo::~Gizmo() {
	deleteAllPrimitives();
}

Gizmo *Gizmo::createInstance() {
	return new Gizmo(false);
}

void Gizmo::serializeStatics(Persist *persist) {
	int32 *counters = g_engine->getGizmoInstanceCounters();

	persist->serializeIntVectorRange("msInstances", counters, counters + kKindCount, 2);
}

void Gizmo::serializeFieldsCallback(Gizmo *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Gizmo::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;

	Persist::persistString(persist, "mName", &_name);
	Persist::persistValue(persist, "mType", &_type, &defaultZero);
	persist->persistVector("mPrimitives", &_primitives, false);
	persist->persistInstanceReference("mDataSubject", (void **)&_dataSubject, ClassInfo::findByName("Subject"));
}

Menu *Gizmo::createMenu(const MenuSpec *spec, Primitive *primitive) {
	return nullptr;
}

Common::String Gizmo::describe(Primitive *primitive) {
	return getDisplayName();
}

Common::String Gizmo::getName() {
	return _name;
}

Common::String Gizmo::getMinimumText() {
	return getNormalText();
}

Common::String Gizmo::getNormalText() {
	return getFullText();
}

Common::String Gizmo::getFullText() {
	return describe(nullptr);
}

void Gizmo::onPrimitiveChanged(Primitive *primitive, int index) {
}

void Gizmo::onDataSubjectChanged(Subject *subject) {
}

void Gizmo::addPrimitive(Primitive *primitive) {
	_primitives.push_back(primitive);
	g_engine->getApp()->getPrimitiveMgr()->addPrimitive(primitive, false);
}

Common::String Gizmo::getDisplayName() {
	const char *kindName = "";

	if (_type < kKindCount)
		kindName = kGizmoKindNames[_type];
	else
		warning("Gizmo::getDisplayName(): kind %u is outside the 4 gizmo kinds", _type);

	return _name + " (" + kindName + ")";
}

Common::String Gizmo::describe() {
	return getDisplayName();
}

bool Gizmo::isSameGizmo(const Gizmo *other) const {
	return Gk3Engine::stringsEqualIgnoreCase(other->_name.c_str(), _name.c_str()) && _type == other->_type;
}

void Gizmo::onSubjectUpdate(Subject *subject) {
	notifyObservers();
	Observer::onSubjectUpdate(subject);
}

void Gizmo::onSubjectChanged(Subject *subject) {
	uint32 index = 0;
	while (index < _primitives.size() && static_cast<Subject *>(_primitives[index]) != subject)
		index++;

	if (index == _primitives.size())
		onDataSubjectChanged(subject);
	else
		onPrimitiveChanged(_primitives[index], index);
}

void Gizmo::onSubjectDestroyed(Subject *subject) {
	if (subject == _dataSubject) {
		hideAllPrimitives(&_primitives);

		CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
		Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(new KillGizmo(this)));

		g_engine->postNotify(&notify);
	}
}

void Gizmo::hideAllPrimitives(Common::Array<Primitive *> *primitives) {
	for (uint32 i = 0; i < primitives->size(); i++)
		(*primitives)[i]->setVisible(false);
}

void Gizmo::deleteAllPrimitives() {
	for (uint32 i = 0; i < _primitives.size(); i++)
		deletePrimitive(_primitives[i]);
}

void Gizmo::deletePrimitive(Primitive *primitive) {
	PrimitiveMgr *primitiveMgr = g_engine->getApp()->getPrimitiveMgr();
	if (primitiveMgr)
		primitiveMgr->removePrimitive(primitive);
	else
		warning("Gizmo::deletePrimitive(): there is no primitive manager");

	delete primitive;
}

} // End of namespace Gk3
