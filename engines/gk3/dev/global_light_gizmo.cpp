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

#include "common/system.h"
#include "common/ustr.h"

#include "gk3/gk3.h"
#include "gk3/base/point.h"
#include "gk3/base/vector3.h"
#include "gk3/dev/basic_constrainer.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/global_light_gizmo.h"
#include "gk3/dev/primitive.h"
#include "gk3/dev/report_scope.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

GlobalLightGizmo::GlobalLightGizmo() : Gizmo(getDefaultName(), 3), GNotifyTarget(), _primitive(nullptr) {
	init(getDefaultName());
}

GlobalLightGizmo::GlobalLightGizmo(int dynamicCtor) : Gizmo(false), GNotifyTarget(dynamicCtor), _primitive(nullptr) {
}

GlobalLightGizmo::~GlobalLightGizmo() {
}

GlobalLightGizmo *GlobalLightGizmo::createInstance() {
	return new GlobalLightGizmo(0);
}

void GlobalLightGizmo::serializeFieldsCallback(GlobalLightGizmo *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GlobalLightGizmo::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mPrimitive", (void **)&_primitive, ClassInfo::findByName("Subject"));
}

const char *GlobalLightGizmo::getDefaultName() {
	return "Global Light";
}

void GlobalLightGizmo::update(uint32 now) {
	updatePrimitiveFromLight();
}

Menu *GlobalLightGizmo::createMenu(const MenuSpec *spec, Primitive *primitive) {
	Point origin(0, 0);
	Menu *menu = new Menu(&origin, spec, nullptr, true);
	int handle = GNotifyTarget::getHandle();

	menu->addNotifyItem("Dump to Console", handle, 0, -1);
	menu->addNotifyItem("Copy to Clipboard", handle, 1, -1);
	menu->addSeparator(-1);
	menu->addNotifyItem("Inspect as Text", handle, 2, -1);
	return menu;
}

Common::String GlobalLightGizmo::getNormalText() {
	const Vec3 *light = g_engine->getLightPosition();
	return Common::String::format("X %.2f Y %.2f Z %.2f", light->x, light->y, light->z);
}

Common::String GlobalLightGizmo::getFullText() {
	return _name + "\n" + getNormalText();
}

void GlobalLightGizmo::onNotifyTarget(int code) {
	if ((code & 0xFFFF) == 0) {
		const Vec3 *light = g_engine->getLightPosition();
		ReportScope scope(__FILE__, __LINE__, 3, nullptr);

		scope.print("Global Light = %.2f, %.2f, %.2f\n", light->x, light->y, light->z);
	} else if ((code & 0xFFFF) == 1) {
		Common::String text = "globalLight,pos={";

		text += Gk3Engine::toString(g_engine->getLightPosition());
		text += "}";
		g_system->setTextInClipboard(Common::U32String(text.c_str(), Common::kWindows1252));
	} else if ((code & 0xFFFF) == 2) {
		g_engine->getApp()->getDevControl()->createTextIndicator(this);
	}
}

void GlobalLightGizmo::onPrimitiveChanged(Primitive *primitive, int index) {
	updateLightFromPrimitive();
}

void GlobalLightGizmo::onDataSubjectChanged(Subject *subject) {
	updatePrimitiveFromLight();
}

void GlobalLightGizmo::init(const char *name) {
	_primitive = new Primitive(1);
	_primitive->addObserver(this);
	_primitive->setOwner(this);
	_primitive->setPrimaryColors(13158600, 0xFFFFFF, 1.4f, true, false);
	_primitive->setVisible(true);

	BasicConstrainer *constrainer = new BasicConstrainer();

	constrainer->addPinConstraintXYZ(16, 1.0f);
	constrainer->addPinConstraint(8, 0.0f);
	constrainer->addPinConstraint(9, 0.0f);
	constrainer->addPinConstraint(10, 1.5707964f);
	_primitive->setConstrainer(constrainer);
	addPrimitive(_primitive);
	updatePrimitiveFromLight();

	if (_primitive->applyConstrainer())
		_primitive->updateTransform(true);
}

void GlobalLightGizmo::updateLightFromPrimitive() {
	g_engine->setGlobalLight(_primitive->getPosition());
}

void GlobalLightGizmo::updatePrimitiveFromLight() {
	const Vec3 *light = g_engine->getLightPosition();
	Vector3 current(_primitive->getPosition()->x, _primitive->getPosition()->y, _primitive->getPosition()->z);

	if (!current.approxEquals(&light->x)) {
		*_primitive->getPosition() = *light;
		_primitive->updateTransform(true);
	}
}

} // End of namespace Gk3
