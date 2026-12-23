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
#include "common/textconsole.h"
#include "common/ustr.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/dev/basic_constrainer.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/position_gizmo.h"
#include "gk3/dev/primitive.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/collision.h"
#include "gk3/game/position.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

PositionGizmo::PositionGizmo() : Gizmo(0), GNotifyTarget(), _primitive(nullptr), _position(nullptr), _isIllegal(false), _flash(false) {
	initFromMainCamera();
}

PositionGizmo::PositionGizmo(const char *positionName) : Gizmo(positionName, 0), GNotifyTarget(), _primitive(nullptr), _position(nullptr), _isIllegal(false), _flash(false) {
	init(positionName);
}

PositionGizmo::PositionGizmo(bool dynamicCtor) : Gizmo(dynamicCtor), GNotifyTarget(dynamicCtor), _primitive(nullptr), _position(nullptr), _isIllegal(false), _flash(false) {
}

PositionGizmo::~PositionGizmo() {
}

PositionGizmo *PositionGizmo::createInstance() {
	return new PositionGizmo(false);
}

void PositionGizmo::serializeFieldsCallback(PositionGizmo *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void PositionGizmo::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	persist->persistInstanceReference("mPrimitive", (void **)&_primitive, ClassInfo::findByName("Subject"));
	persist->persistPosition("mPosition", &_position);
	persist->comment("member: type=%s, owner type=%s", "Timer", "PositionGizmo");
	Persist::persistBool(persist, "mIsIllegal", &_isIllegal, &defaultFalse);
	Persist::persistBool(persist, "mFlash", &_flash, &defaultFalse);
}

void PositionGizmo::update(uint32 now) {
	_flashTimer.update(now);
}

Menu *PositionGizmo::createMenu(const MenuSpec *spec, Primitive *primitive) {
	Point origin(0, 0);
	Menu *menu = new Menu(&origin, spec, nullptr, true);
	int handle = GNotifyTarget::getHandle();

	menu->addNotifyItem("Dump to Console (Long)", handle, 1, -1);
	menu->addNotifyItem("Dump to Console (Short)", handle, 2, -1);
	menu->addNotifyItem("Copy to Clipboard", handle, 3, -1);
	menu->addSeparator(-1);
	menu->addNotifyItem("Inspect as Text", handle, 4, -1);

	StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
	if (actors.size()) {
		int walkMenuIndex = menu->addSubMenu("Walk Actor Here", -1);
		Menu *walkMenu = menu->getSubMenu(walkMenuIndex);

		for (uint32 i = 0; i < actors.size(); i++)
			walkMenu->addNotifyItem(Gk3Engine::nounToString(actors[i]->getNoun()).c_str(), handle, (int)((i << 16) | 5), -1);

		int moveMenuIndex = menu->addSubMenu("Move Actor Here", -1);
		Menu *moveMenu = menu->getSubMenu(moveMenuIndex);

		for (uint32 i = 0; i < actors.size(); i++)
			moveMenu->addNotifyItem(Gk3Engine::nounToString(actors[i]->getNoun()).c_str(), handle, (int)((i << 16) | 6), -1);
	}

	return menu;
}

Common::String PositionGizmo::getMinimumText() {
	return Common::String::format("X %.2f Y %.2f Z %.2f H %.2f", _position->getPosition().x, _position->getPosition().y, _position->getPosition().z, _position->getHeading() * 57.295776f);
}

Common::String PositionGizmo::getNormalText() {
	Common::String camera = "<none>";

	if (!_position->getCamera().empty())
		camera = _position->getCamera();

	return getMinimumText() + "\nCamera: " + camera;
}

Common::String PositionGizmo::getFullText() {
	return _name + "\n" + getNormalText();
}

void PositionGizmo::onNotifyTarget(int code) {
	switch (code & 0xFFFF) {
	case 0:
		_flash = !_flash;
		updateBoundsAndColor(false);
		break;
	case 1:
		_position->dump(nullptr);
		break;
	case 2:
		_position->dumpBrief(nullptr);
		break;
	case 3: {
		Common::String text = _name + ", " + _position->toString();

		g_system->setTextInClipboard(Common::U32String(text.c_str(), Common::kWindows1252));
		break;
	}
	case 4:
		g_engine->getApp()->getDevControl()->createTextIndicator(this);
		break;
	case 5: {
		uint32 index = (uint32)code >> 16;
		StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
		if (index >= actors.size()) {
			warning("PositionGizmo::onNotifyTarget(): actor index %u is outside the %u actors", index, actors.size());
			break;
		}

		Actor *actor = actors[index];
		bool isEgo = actor == g_engine->getCurrentScene()->getEgo();
		Notify notify;

		actor->approachWalkTo(_name.c_str(), &notify, true, isEgo, false);
		break;
	}
	case 6: {
		uint32 index = (uint32)code >> 16;
		StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
		if (index >= actors.size()) {
			warning("PositionGizmo::onNotifyTarget(): actor index %u is outside the %u actors", index, actors.size());
			break;
		}

		actors[index]->getWalker()->setPositionAndHeading(_position->getPosition(), _position->getHeading());
		break;
	}
	default:
		break;
	}
}

void PositionGizmo::onPrimitiveChanged(Primitive *primitive, int index) {
	updatePositionFromPrimitive();
}

void PositionGizmo::onDataSubjectChanged(Subject *subject) {
	updatePrimitiveFromPosition();
}

void PositionGizmo::init(const char *positionName) {
	_position = g_engine->getCurrentScene()->findPosition(positionName);
	if (!_position) {
		warning("PositionGizmo::init(): the position '%s' does not exist", positionName);
		return;
	}

	_dataSubject = _position;
	_position->addObserver(this);
	_flashTimer.enable();
	_flashTimer.setPeriod(1000);
	_flashTimer.setAutoRestart(true);

	Notify notify(GNotifyTarget::getHandle(), 0);

	_flashTimer.getNotify()->assignFrom(&notify);
	_isIllegal = false;
	_flash = false;
	_primitive = new Primitive(3);
	_primitive->addObserver(this);
	_primitive->setOwner(this);
	_primitive->setVisible(true);

	BasicConstrainer *constrainer = new BasicConstrainer();

	constrainer->addPinConstraintXYZ(16, 1.0f);
	constrainer->addPinConstraint(8, 0.0f);
	constrainer->addPinConstraint(10, 0.0f);
	constrainer->addConstraintNoValue(32);
	constrainer->addConstraintNoValue(64);
	constrainer->addConstraintNoValue(128);
	constrainer->setModel(_primitive->getModelHandle());
	_primitive->setConstrainer(constrainer);
	addPrimitive(_primitive);
	updatePrimitiveFromPosition();

	if (_primitive->applyConstrainer())
		_primitive->updateTransform(true);
}

void PositionGizmo::initFromMainCamera() {
	Position *position = g_engine->getCurrentScene()->getOrCreatePosition(_name.c_str());
	Vec3 cameraPosition;

	g_engine->getApp()->getCamera()->getCurrentAngle().spec.getPosition(&cameraPosition.x);
	position->setPosition(cameraPosition);
	position->notifyObservers();
	position->setHeading(g_engine->getApp()->getCamera()->getCurrentAngle().spec.horizAngle);
	position->notifyObservers();
	init(_name.c_str());
}

void PositionGizmo::updatePositionFromPrimitive() {
	getIgnoreChanges().push_back(_position);
	_position->setPosition(*_primitive->getPosition());
	_position->setHeading(_primitive->getRotation()->y + 1.5707964f);
	_position->notifyObservers();
	updateBoundsAndColor(true);
	getIgnoreChanges().clear();
}

void PositionGizmo::updatePrimitiveFromPosition() {
	getIgnoreChanges().push_back(_primitive);
	*_primitive->getPosition() = _position->getPosition();

	Vec3 angles;

	angles.x = 0.0f;
	angles.y = _position->getHeading() - 1.5707964f;
	angles.z = 0.0f;
	_primitive->setRotation(&angles, false, true);
	_primitive->updateTransform(true);
	updateBoundsAndColor(true);
	getIgnoreChanges().clear();
}

void PositionGizmo::updateBoundsAndColor(bool updateBounds) {
	uint32 primary = 10491030;
	uint32 secondary = 15081170;
	Scene *scene = g_engine->getCurrentScene();
	if (updateBounds && scene->hasCollision()) {
		uint8 cell = scene->getCollision()->getBoundCellAt(&_position->getPosition().x);
		bool illegal = cell == 0xFF;

		if (cell != 0xFF) {
			double ratio = (double)cell * 0.14285715f;
			if (ratio >= 0.0) {
				if (ratio > 1.0)
					ratio = 1.0;
			} else {
				ratio = 0.0;
			}

			double scale = (1.0 - ratio) * 0.4f + 0.4f;

			primary = (uint8)(int64)(scale * 150.0f) | ((uint32)(uint8)(int64)(scale * 20.0f) << 8) | ((uint32)(uint8)(int64)(scale * 160.0f) << 16);
			secondary = (uint8)(int64)(scale * 210.0f) | ((uint32)(uint8)(int64)(scale * 30.0f) << 8) | ((uint32)(uint8)(int64)(scale * 230.0f) << 16);
		}

		if (_isIllegal != illegal) {
			_isIllegal = illegal;

			if (!illegal)
				_flashTimer.stop();
			else
				_flashTimer.start();
		}
	}

	if (_isIllegal) {
		if (_flash) {
			secondary = 140;
			primary = 100;
		} else {
			primary = 150;
			secondary = 210;
		}
	}

	_primitive->setPrimaryColors((int)primary, (int)secondary, 1.4f, true, false);
}

} // End of namespace Gk3
