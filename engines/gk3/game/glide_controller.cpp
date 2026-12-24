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
#include "gk3/base/math_types.h"
#include "gk3/base/timers.h"
#include "gk3/game/camera.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const double kPiDouble = 3.141592653589793;
static const double kTwoPiDouble = 6.283185307179586;
static const double kMaxWrapInput = 1000000000.0;
static const float kPi = 3.1415927f;
static const float kTwoPi = 6.2831855f;
static const float kMinusPi = -3.1415927f;
static const float kTenDegrees = 0.17453292f;
static const double kStuckDistance = 6.0;
static const int kSkipGlideKey = 13;

GlideController::GlideController(const CameraAngle *angle, const Notify *notify, float steps) : CameraController("GlideController"), _notify(notify), _done(false), _steps(steps), _maxDistanceError(0.0f) {
	ClassInfo::registerObject("GlideController", this);

	Camera *camera = g_engine->getApp()->getCamera();

	_canAbort = true;
	_startAngle.copySpecFrom(&camera->_currentAngle);
	wrapAngles(&_startAngle);
	_targetAngle.copySpecFrom(angle);
	wrapAngles(&_targetAngle);

	float difference = _targetAngle.spec.horizAngle - _startAngle.spec.horizAngle;
	if (difference > kPi) {
		_targetAngle.spec.horizAngle = _targetAngle.spec.horizAngle - kTwoPi;
		_targetAngle.notifyObservers();
	} else if (difference < kMinusPi) {
		_targetAngle.spec.horizAngle = _targetAngle.spec.horizAngle + kTwoPi;
		_targetAngle.notifyObservers();
	}

	if (_startAngle.spec.fov == 0.0f)
		_startAngle.setFov(_startAngle.spec.getEffectiveFov(), true);

	if (_targetAngle.spec.fov == 0.0f)
		_targetAngle.setFov(_targetAngle.spec.getEffectiveFov(), true);

	_currentAngle.copySpecFrom(&_startAngle);
	_previousAngle.copySpecFrom(&_startAngle);
	setCursorByName("c_playaction");

	if (_targetAngle.spec == camera->_currentAngle.spec)
		finish();

	if (!_done)
		computeRates();
}

GlideController::GlideController(int dynamicCtor) : CameraController(dynamicCtor), _startAngle(dynamicCtor), _targetAngle(dynamicCtor), _currentAngle(dynamicCtor), _rateAngle(dynamicCtor), _previousAngle(dynamicCtor), _done(false), _steps(0.0f), _maxDistanceError(0.0f) {
	ClassInfo::registerObject("GlideController", this);
}

GlideController::~GlideController() {
	ClassInfo::unregisterObject("GlideController", this);
}

void *GlideController::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GlideController", kInstanceKindHeap);
}

void GlideController::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *GlideController::initClassInfo() {
	static const char *const parents[] = {"CameraController"};

	return new ClassInfo("GlideController", 2, 524, 500, reinterpret_cast<CreateInstanceFunction>(&GlideController::createInstance), reinterpret_cast<PersistCallbackFunction>(&GlideController::serializeFieldsCallback), nullptr, 1, parents);
}

GlideController *GlideController::createInstance() {
	return new GlideController(0);
}

void GlideController::serializeFieldsCallback(GlideController *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GlideController::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;

	if (Gk3Engine::isDeveloperMode()) {
		for (int i = 0; i < 5; i++)
			persist->comment("member: type=%s, owner type=%s", "CameraAngle", "GlideController");
	}

	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistBool(persist, "mDone", &_done, &defaultFalse);
	Persist::persistValue(persist, "mSteps", &_steps, &defaultZeroFloat);
	Persist::persistValue(persist, "mMaxDistanceError", &_maxDistanceError, &defaultZeroFloat);
}

void GlideController::wrapAngles(CameraAngle *angle) {
	float upperBound = (float)kPiDouble;
	float lowerBound = -(float)kPiDouble;
	double vert = angle->spec.vertAngle;
	double horiz = angle->spec.horizAngle;
	if (fabs(vert) >= kMaxWrapInput || fabs(horiz) >= kMaxWrapInput) {
		warning("GlideController::wrapAngles(): angle out of range (%f, %f)", horiz, vert);
		return;
	}

	if (vert >= upperBound) {
		do {
			vert = vert - kTwoPiDouble;
		} while (vert >= upperBound);
	}

	if (vert <= lowerBound) {
		do {
			vert = vert + kTwoPiDouble;
		} while (vert <= lowerBound);
	}

	if (horiz >= upperBound) {
		do {
			horiz = horiz - kTwoPiDouble;
		} while (horiz >= upperBound);
	}

	if (horiz <= lowerBound) {
		do {
			horiz = horiz + kTwoPiDouble;
		} while (horiz <= lowerBound);
	}

	angle->spec.horizAngle = (float)horiz;
	angle->spec.vertAngle = (float)vert;
	angle->notifyObservers();
}

void GlideController::invalidate() {
}

void GlideController::onEnable(int value) {
	_isActive = true;

	if (g_engine->getCurrentScene())
		g_engine->getCurrentScene()->onCameraMotionBegin();
}

void GlideController::onDisable(int value) {
	_isActive = false;

	if (g_engine->getCurrentScene())
		g_engine->getCurrentScene()->onCameraMotionEnd();
}

void GlideController::update(uint32 now) {
	if (!_done) {
		advance(now);
		checkArrival();
	}
}

int GlideController::onKeyDown(int key, int modifiers) {
	UITranslator *translator = g_engine->getApp()->getInterfaceMgr()->getUITranslator();
	if (key == translator->getKeyBinding(kSkipGlideKey)) {
		completeNow();
		return 1;
	}

	return 0;
}

void GlideController::onGameProgressEvent(int value) {
	if (value == 12)
		finish();
}

void GlideController::advanceComponent(float *current, float target, float *rate, bool reciprocal) {
	if (*rate != 0.0f) {
		if (reciprocal && (*current == 0.0f || target == 0.0f)) {
			warning("GlideController::advanceComponent(): reciprocal of zero");
			return;
		}

		float remaining;

		if (reciprocal)
			remaining = chopSub(chopDiv(1.0f, *current), chopDiv(1.0f, target));
		else
			remaining = chopSub(*current, target);

		if (remaining < 0.0f)
			remaining = -remaining;

		float step = *rate;
		if (step < 0.0f)
			step = -step;

		if (remaining >= step) {
			if (reciprocal)
				*current = chopDiv(1.0f, chopAdd(chopDiv(1.0f, *current), *rate));
			else
				*current = chopAdd(*current, *rate);
		} else {
			*current = target;
			*rate = 0.0f;
		}
	}
}

void GlideController::computeRate(float from, float to, float *out, float steps, bool reciprocal) {
	float rate = 0.0f;

	if (fabs(steps) >= kApproxEqualTolerance) {
		float delta;

		if (reciprocal && (from == 0.0f || to == 0.0f)) {
			warning("GlideController::computeRate(): reciprocal of zero");
			*out = 0.0f;
			return;
		}

		if (reciprocal)
			delta = chopSub(chopDiv(1.0f, to), chopDiv(1.0f, from));
		else
			delta = chopSub(to, from);

		rate = chopDiv(delta, steps);
	}

	*out = rate;
}

double GlideController::stepsNeeded(float from, float to, float maxRate) {
	if (fabs(maxRate) >= kApproxEqualTolerance)
		return chopDiv(fabs(chopSub(to, from)), maxRate);

	return 1.0;
}

void GlideController::checkArrival() {
	Camera *camera = g_engine->getApp()->getCamera();
	if (_targetAngle.spec == camera->_currentAngle.spec) {
		finish();
		return;
	}

	Vector3 offset;

	Vector3::subtract(&offset.x, &_currentAngle.spec.target.x, &camera->_currentAngle.spec.target.x);

	float error = (float)offset.length();
	if (_previousAngle.spec == _currentAngle.spec || error > _maxDistanceError) {
		Vec3 cameraPosition;
		Vec3 targetPosition;

		camera->_currentAngle.spec.getPosition(&cameraPosition.x);
		_targetAngle.spec.getPosition(&targetPosition.x);

		Vector3 target(targetPosition.x, targetPosition.y, targetPosition.z);
		if (target.distanceTo(&cameraPosition.x) > kStuckDistance) {
			if (Gk3Engine::isDeveloperMode())
				warning("GlideController::checkArrival(): camera glide is stuck... using cutTo()");

			camera->cutTo(&_targetAngle, false, true);
			camera->_lastInspectCut = true;
		}

		finish();
	}
}

void GlideController::advance(uint32 now) {
	_previousAngle.copySpecFrom(&_currentAngle);
	advanceComponent(&_currentAngle.spec.horizAngle, _targetAngle.spec.horizAngle, &_rateAngle.spec.horizAngle, false);
	advanceComponent(&_currentAngle.spec.vertAngle, _targetAngle.spec.vertAngle, &_rateAngle.spec.vertAngle, false);
	advanceComponent(&_currentAngle.spec.target.x, _targetAngle.spec.target.x, &_rateAngle.spec.target.x, false);
	advanceComponent(&_currentAngle.spec.target.y, _targetAngle.spec.target.y, &_rateAngle.spec.target.y, false);
	advanceComponent(&_currentAngle.spec.target.z, _targetAngle.spec.target.z, &_rateAngle.spec.target.z, false);
	advanceComponent(&_currentAngle.spec.distance, _targetAngle.spec.distance, &_rateAngle.spec.distance, false);
	advanceComponent(&_currentAngle.spec.fov, _targetAngle.spec.getEffectiveFov(), &_rateAngle.spec.fov, true);
	_currentAngle.notifyObservers();
	_rateAngle.notifyObservers();
	g_engine->getApp()->getCamera()->moveToAngle(&_currentAngle);
}

void GlideController::completeNow() {
	g_engine->getApp()->getCamera()->cutTo(&_targetAngle, false, true);
	finish();
}

void GlideController::computeRates() {
	if (_steps <= 0.0f) {
		float needed;

		_steps = 5.0f;

		needed = (float)stepsNeeded(_startAngle.spec.horizAngle, _targetAngle.spec.horizAngle, kTenDegrees);
		if (_steps < needed)
			_steps = needed;

		needed = (float)stepsNeeded(_startAngle.spec.vertAngle, _targetAngle.spec.vertAngle, kTenDegrees);
		if (_steps < needed)
			_steps = needed;

		needed = (float)stepsNeeded(_startAngle.spec.target.x, _targetAngle.spec.target.x, 12.0f);
		if (_steps < needed)
			_steps = needed;

		needed = (float)stepsNeeded(_startAngle.spec.target.y, _targetAngle.spec.target.y, 12.0f);
		if (_steps < needed)
			_steps = needed;

		needed = (float)stepsNeeded(_startAngle.spec.target.z, _targetAngle.spec.target.z, 12.0f);
		if (_steps < needed)
			_steps = needed;

		needed = (float)stepsNeeded(_startAngle.spec.distance, _targetAngle.spec.distance, 1.0f);
		if (_steps < needed)
			_steps = needed;

		needed = (float)stepsNeeded(_startAngle.spec.getEffectiveFov(), _targetAngle.spec.getEffectiveFov(), 0.5f);
		if (_steps < needed)
			_steps = needed;
	}

	computeRate(_startAngle.spec.horizAngle, _targetAngle.spec.horizAngle, &_rateAngle.spec.horizAngle, _steps, false);
	computeRate(_startAngle.spec.vertAngle, _targetAngle.spec.vertAngle, &_rateAngle.spec.vertAngle, _steps, false);
	computeRate(_startAngle.spec.target.x, _targetAngle.spec.target.x, &_rateAngle.spec.target.x, _steps, false);
	computeRate(_startAngle.spec.target.y, _targetAngle.spec.target.y, &_rateAngle.spec.target.y, _steps, false);
	computeRate(_startAngle.spec.target.z, _targetAngle.spec.target.z, &_rateAngle.spec.target.z, _steps, false);
	computeRate(_startAngle.spec.distance, _targetAngle.spec.distance, &_rateAngle.spec.distance, _steps, false);
	computeRate(_startAngle.spec.getEffectiveFov(), _targetAngle.spec.getEffectiveFov(), &_rateAngle.spec.fov, _steps, true);
	float rateSquared = chopAdd(chopAdd(chopMul(_rateAngle.spec.target.x, _rateAngle.spec.target.x), chopMul(_rateAngle.spec.target.y, _rateAngle.spec.target.y)), chopMul(_rateAngle.spec.target.z, _rateAngle.spec.target.z));

	_maxDistanceError = chopMul((float)sqrt((double)rateSquared), 5.0f);
	_rateAngle.notifyObservers();
}

void GlideController::finish() {
	if (!_done) {
		App *app = g_engine->getApp();

		_done = true;
		_notify.postAndClear();

		CameraControllerPopper *popper = new CameraControllerPopper(this);

		app->getCamera()->addControllerPopper(popper);

		Notify notify(app->getCallbackMgr()->getHandle(), app->getCallbackMgr()->addCallback(popper));

		g_engine->postNotify(&notify);
	}
}

InspectGlideController::InspectGlideController(const CameraAngle *angle, ModelObject *object, const Notify *notify) : GlideController(angle, notify, 0.0f), _target(object) {
	ClassInfo::registerObject("InspectGlideController", this);
}

InspectGlideController::InspectGlideController(int dynamicCtor) : GlideController(dynamicCtor), _target(nullptr) {
	ClassInfo::registerObject("InspectGlideController", this);
}

InspectGlideController::~InspectGlideController() {
	ClassInfo::unregisterObject("InspectGlideController", this);
}

void *InspectGlideController::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "InspectGlideController", kInstanceKindHeap);
}

void InspectGlideController::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *InspectGlideController::initClassInfo() {
	static const char *const parents[] = {"GlideController"};

	return new ClassInfo("InspectGlideController", 1, 528, 500, reinterpret_cast<CreateInstanceFunction>(&InspectGlideController::createInstance), reinterpret_cast<PersistCallbackFunction>(&InspectGlideController::serializeFieldsCallback), nullptr, 1, parents);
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

InspectCamSpec::InspectCamSpec() {
	noun = 0;
}

bool InspectCamSpec::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;

	persist->beginObject(name);
	spec.persistFields(persist);

	bool result = persist->persistNounText("noun", &noun, &defaultNoun);

	if (!Persist::persistString(persist, "model", &model))
		result = false;

	persist->endObject();
	return result;
}

bool InspectCamSpec::operator==(const InspectCamSpec &other) const {
	return spec == other.spec;
}

} // End of namespace Gk3
