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
#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/gizmos.h"
#include "gk3/dev/primitive_system.h"
#include "gk3/dev/report_system.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/camera.h"
#include "gk3/game/collision.h"
#include "gk3/game/scene.h"
#include "gk3/game/trigger.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const char *const kGizmoKindNames[4] = {
	"Position", "Camera Angle", "Walker Boundary", "Global Light"
};

static const int kCameraAngleGizmoPrimaryColors[5] = {
	0x969696, 0x009696, 0x961E96, 0x009600, 0x960000
};

static const int kCameraAngleGizmoSecondaryColors[5] = {
	0xD2D2D2, 0x00D2D2, 0xD232D2, 0x00D200, 0xD20000
};

GizmoBase::GizmoBase() : Observer(), Subject(), PrimitiveOwner() {
	ClassInfo::registerObject("GizmoBase", this);
}

GizmoBase::GizmoBase(bool dynamicCtor) : Observer(dynamicCtor), Subject(dynamicCtor), PrimitiveOwner(dynamicCtor) {
	ClassInfo::registerObject("GizmoBase", this);
}

GizmoBase::~GizmoBase() {
	ClassInfo::unregisterObject("GizmoBase", this);
}

ClassInfo *GizmoBase::initClassInfo() {
	static const char *const parents[] = {"Observer", "Subject", "PrimitiveOwner"};

	return new ClassInfo("GizmoBase", 1, 72, 500, nullptr, nullptr, nullptr, 3, parents);
}

void GizmoBase::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

Gizmo::Gizmo(const char *name, int kind) : GizmoBase(), BroadcastTarget(), _name(name), _type(kind), _dataSubject(nullptr) {
	ClassInfo::registerObject("Gizmo", this);
}

Gizmo::Gizmo(int kind) : GizmoBase(), BroadcastTarget(), _type(kind), _dataSubject(nullptr) {
	ClassInfo::registerObject("Gizmo", this);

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
	ClassInfo::registerObject("Gizmo", this);
}

Gizmo::~Gizmo() {
	deleteAllPrimitives();

	ClassInfo::unregisterObject("Gizmo", this);
}

ClassInfo *Gizmo::initClassInfo() {
	static const char *const parents[] = {"GizmoBase", "BroadcastTarget"};

	return new ClassInfo("Gizmo", 1, 128, 500, reinterpret_cast<CreateInstanceFunction>(&Gizmo::createInstance), reinterpret_cast<PersistCallbackFunction>(&Gizmo::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&Gizmo::serializeStatics), 2, parents);
}

void *Gizmo::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Gizmo", kInstanceKindHeap);
}

void Gizmo::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

KillGizmo::KillGizmo(bool dynamicCtor) : Callback(), _gizmo(nullptr) {
	ClassInfo::registerObject("KillGizmo", this);
}

KillGizmo::KillGizmo(Gizmo *gizmo) : Callback(), _gizmo(gizmo) {
	ClassInfo::registerObject("KillGizmo", this);
}

KillGizmo::~KillGizmo() {
	ClassInfo::unregisterObject("KillGizmo", this);
}

ClassInfo *KillGizmo::initClassInfo() {
	static const char *const parents[] = {"Callback"};

	return new ClassInfo("KillGizmo", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&KillGizmo::createInstance), reinterpret_cast<PersistCallbackFunction>(&KillGizmo::serializeFieldsCallback), nullptr, 1, parents);
}

void *KillGizmo::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "KillGizmo", kInstanceKindHeap);
}

void KillGizmo::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

PositionGizmo::PositionGizmo() : Gizmo(0), GNotifyTarget(), _primitive(nullptr), _position(nullptr), _isIllegal(false), _flash(false) {
	ClassInfo::registerObject("PositionGizmo", this);

	initFromMainCamera();
}

PositionGizmo::PositionGizmo(const char *positionName) : Gizmo(positionName, 0), GNotifyTarget(), _primitive(nullptr), _position(nullptr), _isIllegal(false), _flash(false) {
	ClassInfo::registerObject("PositionGizmo", this);

	init(positionName);
}

PositionGizmo::PositionGizmo(bool dynamicCtor) : Gizmo(dynamicCtor), GNotifyTarget(dynamicCtor), _primitive(nullptr), _position(nullptr), _isIllegal(false), _flash(false) {
	ClassInfo::registerObject("PositionGizmo", this);
}

PositionGizmo::~PositionGizmo() {
	ClassInfo::unregisterObject("PositionGizmo", this);
}

ClassInfo *PositionGizmo::initClassInfo() {
	static const char *const parents[] = {"Gizmo", "GNotifyTarget"};

	return new ClassInfo("PositionGizmo", 1, 204, 500, reinterpret_cast<CreateInstanceFunction>(&PositionGizmo::createInstance), reinterpret_cast<PersistCallbackFunction>(&PositionGizmo::serializeFieldsCallback), nullptr, 2, parents);
}

void *PositionGizmo::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PositionGizmo", kInstanceKindHeap);
}

void PositionGizmo::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

CameraAngleGizmo::CameraAngleGizmo(const char *angleName) : Gizmo(angleName, 1), GNotifyTarget(), _primitive(nullptr), _cameraAngle(nullptr), _bounds(0), _flash(false) {
	ClassInfo::registerObject("CameraAngleGizmo", this);

	init(angleName);
}

CameraAngleGizmo::CameraAngleGizmo(int cameraAngleType) : Gizmo(1), GNotifyTarget(), _primitive(nullptr), _cameraAngle(nullptr), _bounds(0), _flash(false) {
	ClassInfo::registerObject("CameraAngleGizmo", this);

	initFromMainCamera(cameraAngleType);
}

CameraAngleGizmo::CameraAngleGizmo(bool dynamicCtor) : Gizmo(dynamicCtor), GNotifyTarget(dynamicCtor), _primitive(nullptr), _cameraAngle(nullptr), _bounds(0), _flash(false) {
	ClassInfo::registerObject("CameraAngleGizmo", this);
}

CameraAngleGizmo::~CameraAngleGizmo() {
	ClassInfo::unregisterObject("CameraAngleGizmo", this);
}

ClassInfo *CameraAngleGizmo::initClassInfo() {
	static const char *const parents[] = {"Gizmo", "GNotifyTarget"};

	return new ClassInfo("CameraAngleGizmo", 3, 208, 500, reinterpret_cast<CreateInstanceFunction>(&CameraAngleGizmo::createInstance), reinterpret_cast<PersistCallbackFunction>(&CameraAngleGizmo::serializeFieldsCallback), nullptr, 2, parents);
}

void *CameraAngleGizmo::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CameraAngleGizmo", kInstanceKindHeap);
}

void CameraAngleGizmo::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

CameraAngleGizmo *CameraAngleGizmo::createInstance() {
	return new CameraAngleGizmo(false);
}

void CameraAngleGizmo::serializeFieldsCallback(CameraAngleGizmo *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraAngleGizmo::serializeFields(Persist *persist, int version) {
	const uint32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->persistInstanceReference("mPrimitive", (void **)&_primitive, ClassInfo::findByName("Subject"));
	persist->persistPointer("mCameraAngle", &_cameraAngle);
	persist->comment("member: type=%s, owner type=%s", "Timer", "CameraAngleGizmo");
	Persist::persistValue(persist, "mBounds", &_bounds, &defaultZero);
	Persist::persistBool(persist, "mFlash", &_flash, &defaultFalse);
}

void CameraAngleGizmo::update(uint32 now) {
	_flashTimer.update(now);
}

Menu *CameraAngleGizmo::createMenu(const MenuSpec *spec, Primitive *primitive) {
	Point origin(0, 0);
	Menu *menu = new Menu(&origin, spec, nullptr, true);
	int handle = GNotifyTarget::getHandle();

	menu->addNotifyItem("Dump to Console (Long)", handle, 1, -1);
	menu->addNotifyItem("Dump to Console (Short)", handle, 2, -1);
	menu->addNotifyItem("Copy to Clipboard", handle, 3, -1);
	menu->addSeparator(-1);
	menu->addNotifyItem("Cut-to", handle, 4, -1);
	menu->addNotifyItem("Glide-to", handle, 5, -1);
	menu->addNotifyItem("Copy from Main Camera", handle, 6, -1);
	menu->addNotifyItem("Inspect in Viewport", handle, 7, -1);
	menu->addNotifyItem("Inspect as Text", handle, 8, -1);
	return menu;
}

Common::String CameraAngleGizmo::describe(Primitive *primitive) {
	return _name + "\n" + Gk3Engine::cameraAngleTypeToString(_cameraAngle->spec.type) + " Camera Angle";
}

Common::String CameraAngleGizmo::getName() {
	return _name + " (" + Gk3Engine::cameraAngleTypeToString(_cameraAngle->spec.type) + ")";
}

Common::String CameraAngleGizmo::getMinimumText() {
	const CameraAngleSpec &spec = _cameraAngle->spec;
	return Common::String::format("H %.2f V %.2f FOV %.2f\nX %.2f Y %.2f Z %.2f", spec.horizAngle * 57.295776f, spec.vertAngle * 57.295776f, spec.getEffectiveFov() * 57.295776f, spec.target.x, spec.target.y, spec.target.z);
}

Common::String CameraAngleGizmo::getNormalText() {
	Common::String distance = Common::String::format("Dist %.2f Type %s", _cameraAngle->spec.distance, Gk3Engine::cameraAngleTypeToString(_cameraAngle->spec.type));
	return getMinimumText() + "\n" + distance;
}

Common::String CameraAngleGizmo::getFullText() {
	return _name + "\n" + getNormalText();
}

void CameraAngleGizmo::onNotifyTarget(int code) {
	Camera *camera = g_engine->getApp()->getCamera();

	switch (code) {
	case 0:
		_flash = !_flash;
		updateBoundsStatus(false);
		break;
	case 1:
		_cameraAngle->spec.dump(nullptr);
		break;
	case 2:
		_cameraAngle->spec.dumpShort(nullptr);
		break;
	case 3: {
		Common::String text = _name + ", " + _cameraAngle->spec.toSifString();

		g_system->setTextInClipboard(Common::U32String(text.c_str(), Common::kWindows1252));
		break;
	}
	case 4:
		camera->cutTo(_cameraAngle, false, true);
		break;
	case 5:
		camera->glideTo(_cameraAngle, nullptr, false, 0.0f, true);
		break;
	case 6: {
		int type = _cameraAngle->spec.type;

		_cameraAngle->copySpecFrom(&camera->getCurrentAngle());

		if (g_engine->getCurrentScene()->getSceneData()->getDefaultFov() == _cameraAngle->spec.fov)
			_cameraAngle->spec.fov = 0.0f;

		_cameraAngle->spec.type = type;
		_cameraAngle->notifyObservers();
		break;
	}
	case 7:
		g_engine->getApp()->getDevControl()->createViewportIndicator(this);
		break;
	case 8:
		g_engine->getApp()->getDevControl()->createTextIndicator(this);
		break;
	default:
		break;
	}
}

void CameraAngleGizmo::onPrimitiveChanged(Primitive *primitive, int index) {
	updateAngleFromPrimitive();
}

void CameraAngleGizmo::onDataSubjectChanged(Subject *subject) {
	updatePrimitiveFromAngle();
}

void CameraAngleGizmo::init(const char *angleName) {
	_cameraAngle = g_engine->getApp()->getCameraAngleMgr()->getAngle(angleName);
	if (!_cameraAngle) {
		warning("CameraAngleGizmo::init(): the camera angle '%s' does not exist", angleName);
		return;
	}

	_dataSubject = _cameraAngle;
	_cameraAngle->addObserver(this);
	_flashTimer.enable();
	_flashTimer.setPeriod(1000);
	_flashTimer.setAutoRestart(true);

	Notify notify(GNotifyTarget::getHandle(), 0);

	_flashTimer.getNotify()->assignFrom(&notify);
	_flash = false;
	_bounds = 0;
	_primitive = new Primitive(1);
	_primitive->addObserver(this);
	_primitive->setOwner(this);
	_primitive->setVisible(true);

	BasicConstrainer *constrainer = new BasicConstrainer();
	float defaultFov = g_engine->getCurrentScene()->getSceneData()->getDefaultFov();

	constrainer->addConstraint(16, 0.08726646f / defaultFov);
	constrainer->addConstraint(20, 2.0943952f / defaultFov);
	constrainer->addPinConstraint(17, 1.0f);
	constrainer->addPinConstraint(18, 1.0f);
	constrainer->addConstraint(10, 0.017453292f - 1.5707964f);
	constrainer->addConstraint(14, 1.5707964f - 0.017453292f);
	constrainer->addConstraintNoValue(96);
	constrainer->addConstraintNoValue(128);
	_primitive->setConstrainer(constrainer);
	addPrimitive(_primitive);
	updatePrimitiveFromAngle();
}

void CameraAngleGizmo::initFromMainCamera(int cameraAngleType) {
	CameraAngle angle;

	angle.copySpecFrom(&g_engine->getApp()->getCamera()->getCurrentAngle());
	angle.spec.type = cameraAngleType;
	angle.notifyObservers();
	g_engine->getApp()->getCameraAngleMgr()->addAngle(_name.c_str(), &angle);
	init(_name.c_str());
}

void CameraAngleGizmo::updateAngleFromPrimitive() {
	float defaultFov = g_engine->getCurrentScene()->getSceneData()->getDefaultFov();

	getIgnoreChanges().push_back(_cameraAngle);
	_cameraAngle->spec.horizAngle = _primitive->getRotation()->y + 1.5707964f;
	_cameraAngle->spec.vertAngle = -_primitive->getRotation()->z;
	_cameraAngle->spec.distance = 1.0f;
	_cameraAngle->spec.setTargetFromPosition(&_primitive->getPosition()->x);
	_cameraAngle->spec.fov = defaultFov * _primitive->getScale()->x;
	_cameraAngle->notifyObservers();
	updateBoundsStatus(true);
	getIgnoreChanges().clear();
}

void CameraAngleGizmo::updatePrimitiveFromAngle() {
	getIgnoreChanges().push_back(_primitive);

	float position[3];

	_cameraAngle->spec.getPosition(position);
	_primitive->getPosition()->x = position[0];
	_primitive->getPosition()->y = position[1];
	_primitive->getPosition()->z = position[2];

	Vec3 angles;

	angles.x = 0.0f;
	angles.y = _cameraAngle->spec.horizAngle - 1.5707964f;
	angles.z = -_cameraAngle->spec.vertAngle;
	_primitive->setRotation(&angles, false, true);

	float defaultFov = g_engine->getCurrentScene()->getSceneData()->getDefaultFov();
	float effectiveFov = _cameraAngle->spec.getEffectiveFov();

	_primitive->getScale()->x = effectiveFov / defaultFov;
	_primitive->getScale()->y = 1.0f;
	_primitive->getScale()->z = 1.0f;
	_primitive->updateTransform(true);
	updateBoundsStatus(true);
	getIgnoreChanges().clear();
}

void CameraAngleGizmo::updateBoundsStatus(bool updateBounds) {
	int index = _cameraAngle->spec.type + 1;
	if (index < 0 || index > 4) {
		warning("CameraAngleGizmo::updateBoundsStatus(): camera angle type %d has no gizmo colors", _cameraAngle->spec.type);
		index = 0;
	}

	int primary = kCameraAngleGizmoPrimaryColors[index];
	int secondary = kCameraAngleGizmoSecondaryColors[index];

	if (updateBounds) {
		uint32 bounds = 0;
		float position[3];

		_cameraAngle->spec.getPosition(position);

		if (!g_engine->getApp()->getCamera()->isPositionInBounds(position)) {
			_cameraAngle->spec.getPosition(position);
			bounds = (g_engine->getApp()->getCamera()->isPathInBounds(position) == 0) + 1;
		}

		if (_bounds != bounds) {
			_bounds = bounds;

			if (bounds == 2) {
				_flashTimer.start();
			} else {
				_flashTimer.stop();
				_flash = false;
			}
		}
	}

	if (_bounds == 1) {
		secondary = 140;
		primary = 100;
	} else if (_bounds == 2) {
		if (_flash) {
			primary = 140;
			secondary = 180;
		} else {
			primary = 190;
			secondary = 250;
		}
	}

	_primitive->setPrimaryColors(primary, secondary, 1.4f, true, false);
}

GlobalLightGizmo::GlobalLightGizmo() : Gizmo(getDefaultName(), 3), GNotifyTarget(), _primitive(nullptr) {
	ClassInfo::registerObject("GlobalLightGizmo", this);

	init(getDefaultName());
}

GlobalLightGizmo::GlobalLightGizmo(int dynamicCtor) : Gizmo(false), GNotifyTarget(dynamicCtor), _primitive(nullptr) {
	ClassInfo::registerObject("GlobalLightGizmo", this);
}

GlobalLightGizmo::~GlobalLightGizmo() {
	ClassInfo::unregisterObject("GlobalLightGizmo", this);
}

ClassInfo *GlobalLightGizmo::initClassInfo() {
	static const char *const parents[] = {"Gizmo", "GNotifyTarget"};

	return new ClassInfo("GlobalLightGizmo", 1, 144, 500, reinterpret_cast<CreateInstanceFunction>(&GlobalLightGizmo::createInstance), reinterpret_cast<PersistCallbackFunction>(&GlobalLightGizmo::serializeFieldsCallback), nullptr, 2, parents);
}

void *GlobalLightGizmo::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GlobalLightGizmo", kInstanceKindHeap);
}

void GlobalLightGizmo::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

Constrainer::Constrainer() {
	ClassInfo::registerObject("Constrainer", this);
}

Constrainer::Constrainer(int dynamicCtor) {
	ClassInfo::registerObject("Constrainer", this);
}

Constrainer::~Constrainer() {
	ClassInfo::unregisterObject("Constrainer", this);
}

ClassInfo *Constrainer::initClassInfo() {
	return new ClassInfo("Constrainer", 1, 4, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

BasicConstrainer::BasicConstrainer() : _maxTries(1), _model(0) {
	ClassInfo::registerObject("BasicConstrainer", this);
}

BasicConstrainer::BasicConstrainer(int dynamicCtor) : Constrainer(dynamicCtor), _maxTries(0), _model(0) {
	ClassInfo::registerObject("BasicConstrainer", this);
}

BasicConstrainer::~BasicConstrainer() {
	ClassInfo::unregisterObject("BasicConstrainer", this);
}

ClassInfo *BasicConstrainer::initClassInfo() {
	static const char *const parents[] = {"Constrainer"};

	return new ClassInfo("BasicConstrainer", 1, 48, 500, reinterpret_cast<CreateInstanceFunction>(&BasicConstrainer::createInstance), reinterpret_cast<PersistCallbackFunction>(&BasicConstrainer::serializeFieldsCallback), nullptr, 1, parents);
}

void *BasicConstrainer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "BasicConstrainer", kInstanceKindHeap);
}

void BasicConstrainer::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

BasicConstrainer *BasicConstrainer::createInstance() {
	return new BasicConstrainer(0);
}

void BasicConstrainer::serializeFieldsCallback(BasicConstrainer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void BasicConstrainer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const int defaultModel = 0;

	Persist::persistValue(persist, "mMaxTries", &_maxTries, &defaultZero);
	persist->persistVector("mConstraints", &_constraints, 1);
	persist->persistVector("mData", &_data, 1);
	persist->persistModelHandle("mModel", &_model, &defaultModel);
}

int BasicConstrainer::addPinConstraint(int flags, float value) {
	addConstraint(flags, value);
	return addConstraint(flags | 4, value);
}

int BasicConstrainer::addConstraint(int flags, float value) {
	uint32 word = (uint32)flags | ((uint32)_data.size() << 16);

	_constraints.push_back(word);
	_data.push_back(value);
	return (int)_constraints.size() - 1;
}

int BasicConstrainer::addPinConstraintXYZ(int flags, float value) {
	addPinConstraint(flags, value);
	addPinConstraint(flags | 1, value);
	return addPinConstraint(flags | 2, value);
}

int BasicConstrainer::addConstraintNoValue(int flags) {
	uint32 word = (uint32)flags | 0xFFFF0000;

	_constraints.push_back(word);
	return (int)_constraints.size() - 1;
}

bool BasicConstrainer::snapPointToFloor(float *point) {
	Vec3 probe;
	bool snapped = false;

	probe.x = point[0];
	probe.y = point[1] + 6.0f;
	probe.z = point[2];

	if (g_engine->getCurrentScene()->snapPointToFloor(&probe, nullptr)) {
		snapped = true;
	} else {
		probe.y = 1073741824.0f;

		if (g_engine->getCurrentScene()->snapPointToFloor(&probe, nullptr))
			snapped = true;
	}

	if (snapped)
		point[1] = probe.y;

	return snapped;
}

bool BasicConstrainer::constrain(float *position, float *rotation, float *scale) {
	bool changed = false;
	float *vector = nullptr;
	float *component = nullptr;
	int tries = _maxTries;

	do {
		bool modified = false;

		if (_constraints.empty())
			return changed;

		for (uint32 index = 0; index < _constraints.size(); index++) {
			uint32 word = _constraints[index];
			uint32 kind = word & 0xE0;
			if (kind == 0x80) {
				Scene *scene = g_engine->getCurrentScene();

				scene->refreshBoundaryBox();

				BoundingBox box = scene->getLastBoundaryBox();
				Vec3 saved;

				saved.x = position[0];
				saved.y = position[1];
				saved.z = position[2];

				Vec3 current = Vec3::maximum(saved, box.min);

				current = Vec3::minimum(current, box.max);
				position[0] = current.x;
				position[1] = current.y;
				position[2] = current.z;

				Vector3 clamped(position[0], position[1], position[2]);

				if (!clamped.approxEquals(&saved.x))
					modified = true;
			} else if (kind == 0x40) {
				if (_model) {
					BoundingBox box = *g_engine->getModelBoundingBox(_model);
					Vec3 point;
					float highest = -2147483648.0f;
					bool found = false;

					point.x = box.min.x;
					point.y = box.max.y;
					point.z = box.min.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					point.x = box.max.x;
					point.y = box.max.y;
					point.z = box.min.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					point.x = box.max.x;
					point.y = box.max.y;
					point.z = box.max.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					point.x = box.min.x;
					point.y = box.max.y;
					point.z = box.max.z;

					if (snapPointToFloor(&point.x)) {
						if (point.y > highest)
							highest = point.y;

						found = true;
					}

					if (found) {
						Vector3 pair[2];
						float span[3];

						modified = true;
						pair[0].x = box.min.x;
						pair[0].y = box.min.y;
						pair[0].z = box.min.z;
						pair[1].x = box.max.x;
						pair[1].y = box.max.y;
						pair[1].z = box.max.z;
						pair[0].spanOfPair(span);
						position[1] = span[1] * 0.5f + highest;
					}
				} else if (snapPointToFloor(position)) {
					modified = true;
				}
			} else if (kind == 0) {
				uint32 dataIndex = word >> 16;
				if (dataIndex >= _data.size()) {
					warning("BasicConstrainer::constrain(): constraint %u refers to missing data %u", index, dataIndex);
					continue;
				}

				float limit = _data[dataIndex];
				uint32 vectorSelect = word & 0x18;
				if (vectorSelect == 0)
					vector = position;
				else if (vectorSelect == 8)
					vector = rotation;
				else if (vectorSelect == 16)
					vector = scale;

				if (!vector) {
					warning("BasicConstrainer::constrain(): constraint %u selects no vector", index);
					continue;
				}

				uint32 componentSelect = word & 3;
				if (componentSelect == 0)
					component = vector;
				else if (componentSelect == 1)
					component = vector + 1;
				else if (componentSelect == 2)
					component = vector + 2;

				if (!component) {
					warning("BasicConstrainer::constrain(): constraint %u selects no component", index);
					continue;
				}

				if ((word & 4) != 0) {
					if (limit < *component) {
						*component = limit;
						modified = true;
					}
				} else if (limit > *component) {
					*component = limit;
					modified = true;
				}
			}
		}

		if (!modified)
			break;

		tries--;
		changed = true;
	} while (tries > 0);

	return changed;
}

} // End of namespace Gk3
