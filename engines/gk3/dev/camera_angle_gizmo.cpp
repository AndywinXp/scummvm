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
#include "gk3/dev/camera_angle_gizmo.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/primitive.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int kCameraAngleGizmoPrimaryColors[5] = {
	0x969696, 0x009696, 0x961E96, 0x009600, 0x960000
};

static const int kCameraAngleGizmoSecondaryColors[5] = {
	0xD2D2D2, 0x00D2D2, 0xD232D2, 0x00D200, 0xD20000
};

CameraAngleGizmo::CameraAngleGizmo(const char *angleName) : Gizmo(angleName, 1), GNotifyTarget(), _primitive(nullptr), _cameraAngle(nullptr), _bounds(0), _flash(false) {
	init(angleName);
}

CameraAngleGizmo::CameraAngleGizmo(int cameraAngleType) : Gizmo(1), GNotifyTarget(), _primitive(nullptr), _cameraAngle(nullptr), _bounds(0), _flash(false) {
	initFromMainCamera(cameraAngleType);
}

CameraAngleGizmo::CameraAngleGizmo(bool dynamicCtor) : Gizmo(dynamicCtor), GNotifyTarget(dynamicCtor), _primitive(nullptr), _cameraAngle(nullptr), _bounds(0), _flash(false) {
}

CameraAngleGizmo::~CameraAngleGizmo() {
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

} // End of namespace Gk3
