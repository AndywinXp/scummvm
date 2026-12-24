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
#include "gk3/game/anim_types.h"
#include "gk3/game/auto_script.h"
#include "gk3/graphics/model_support.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimProp::AnimProp(const ModelSpec *spec, int scene, bool isActor) : ModelObject(spec, scene, isActor) {
	ClassInfo::registerObject("AnimProp", this);
}

AnimProp::AnimProp(int dynamicCtor) : ModelObject(dynamicCtor) {
	ClassInfo::registerObject("AnimProp", this);
}

AnimProp::~AnimProp() {
	ClassInfo::unregisterObject("AnimProp", this);
}

ClassInfo *AnimProp::initClassInfo() {
	static const char *const parents[] = {"ModelObject"};

	return new ClassInfo("AnimProp", 1, 92, 500, nullptr, nullptr, nullptr, 1, parents);
}

void AnimProp::play() {
}

void AnimProp::onSlot3() {
}

int AnimProp::update(int time) {
	return 0;
}

int AnimProp::returnThree() {
	return 3;
}

float *AnimProp::returnZeroVector3(float *out) {
	out[0] = 0.0f;
	out[1] = 0.0f;
	out[2] = 0.0f;
	return out;
}

AnimGasProp::AnimGasProp(const ModelSpec *spec, int scene) : AnimProp(spec, scene, false), GNotifyTarget(), _propScript(nullptr), _notifyCount(0) {
	ClassInfo::registerObject("AnimGasProp", this);

	_extNotify.setAutoSend(false);

	if (!spec->gasFile.empty()) {
		delete _propScript;
		_propScript = new AutoScript(static_cast<AnimProp *>(this));
		if (!_propScript->loadScript(spec->gasFile.c_str(), true)) {
			delete _propScript;
			_propScript = nullptr;
		}
	}
}

AnimGasProp::AnimGasProp(int dynamicCtor) : AnimProp(dynamicCtor), GNotifyTarget(dynamicCtor), _propScript(nullptr), _extNotify(dynamicCtor), _notifyCount(0) {
	ClassInfo::registerObject("AnimGasProp", this);
}

AnimGasProp::~AnimGasProp() {
	ClassInfo::unregisterObject("AnimGasProp", this);

	_extNotify.postAndAssign(nullptr);
	delete _propScript;
}

void *AnimGasProp::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AnimGasProp", kInstanceKindHeap);
}

void AnimGasProp::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *AnimGasProp::initClassInfo() {
	static const char *const parents[] = {"AnimProp", "GNotifyTarget"};

	return new ClassInfo("AnimGasProp", 2, 140, 500, reinterpret_cast<CreateInstanceFunction>(&AnimGasProp::createInstance), reinterpret_cast<PersistCallbackFunction>(&AnimGasProp::serializeFieldsCallback), nullptr, 2, parents);
}

AnimGasProp *AnimGasProp::createInstance() {
	return new AnimGasProp(0);
}

void AnimGasProp::serializeFieldsCallback(AnimGasProp *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimGasProp::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;

	persist->persistInstanceReference("mpPropScr", (void **)&_propScript, ClassInfo::findByName("AutoScript"));
	Persist::persistString(persist, "mpSetFilename", &_setFilename);
	_extNotify.persist(persist, "mExtNotify");
	Persist::persistValue(persist, "mNotifyCount", &_notifyCount, &defaultZeroInt);
}

void AnimGasProp::callToAttention(const Notify *notify) {
	Notify param(notify);

	param.postAndAssign(nullptr);
}

void AnimGasProp::setPropGas(const char *name, const Notify *notify, bool start) {
	Notify param(notify);

	if (name && *name) {
		if (checkNotifyPending(&param)) {
			if (_propScript) {
				_setFilename = name;
				_notifyCount++;

				Notify finish(static_cast<GNotifyTarget *>(this), start ? 4 : 2);

				_propScript->requestFinish(&finish);
			} else {
				delete _propScript;
				_propScript = new AutoScript(static_cast<AnimProp *>(this));
				if (_propScript->loadScript(name, true)) {
					if (start)
						play();
				} else {
					delete _propScript;
					_propScript = nullptr;
				}
			}
		}
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("SetPropGas called w/o filename. Use ClearPropGas to clear a current script.");

		Notify moved(&param);

		clearPropGas(&moved);
	}

	param.postAndAssign(nullptr);
}

void AnimGasProp::clearPropGas(const Notify *notify) {
	Notify param(notify);

	if (_propScript) {
		if (checkNotifyPending(&param)) {
			if (param.getTarget()) {
				Notify source(&param);

				_extNotify.postAndAssign(&source);
			}

			_notifyCount++;

			Notify finish(static_cast<GNotifyTarget *>(this), 3);

			_propScript->requestFinish(&finish);
		}
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Clear called on a Gas prop that wasn't Gassed.");
	}

	param.postAndAssign(nullptr);
}

void AnimGasProp::play() {
	if (_propScript) {
		if (_propScript->getRunning()) {
			if (Gk3Engine::isDeveloperMode())
				warning("Play called on a Gas prop that was already playing.");
		} else {
			_propScript->start();
		}
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Play called on a Gas prop that wasn't Gassed.");
	}
}

void AnimGasProp::stop(const Notify *notify, bool immediate) {
	Notify param(notify);

	if (_propScript) {
		if (_propScript->getRunning()) {
			if (checkNotifyPending(&param)) {
				if (param.getTarget()) {
					Notify source(&param);

					_extNotify.postAndAssign(&source);
				}

				int handle = GNotifyTarget::getHandle();

				_notifyCount++;

				Notify finish(handle, 1);

				if (immediate)
					_propScript->requestFinish(&finish);
				else
					_propScript->stop(&finish);
			}
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Stop called on a Gas prop that wasn't running.");
		}
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Stop called on a Gas prop that wasn't Gassed.");
	}

	param.postAndAssign(nullptr);
}

bool AnimGasProp::checkNotifyPending(Notify *notify) {
	if (!_notifyCount)
		return true;

	if (Gk3Engine::isDeveloperMode())
		warning("More than one notify was sent to gas prop %s", _name.c_str());

	notify->postAndClear();
	return false;
}

void AnimGasProp::onNotifyTarget(int code) {
	if (_notifyCount-- != 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("More than one notify was sent to gas prop %s", _name.c_str());
	}

	switch (code) {
	case 1:
		_extNotify.postAndClear();
		return;

	case 2:
		delete _propScript;
		_propScript = new AutoScript(static_cast<AnimProp *>(this));
		if (!_propScript->loadScript(_setFilename.c_str(), true)) {
			delete _propScript;
			_propScript = nullptr;
		}

		_extNotify.postAndClear();
		return;

	case 3:
		_extNotify.postAndClear();
		delete _propScript;
		_propScript = nullptr;
		return;

	default:
		break;
	}

	if (code != 4) {
		if (Gk3Engine::isDeveloperMode())
			warning("Stopping or finishing a Gas prop occured when prop wasn't Gassed.");

		_extNotify.postAndClear();
		return;
	}

	delete _propScript;
	_propScript = new AutoScript(static_cast<AnimProp *>(this));
	if (!_propScript->loadScript(_setFilename.c_str(), true)) {
		delete _propScript;
		_propScript = nullptr;
		return;
	}

	_extNotify.postAndClear();
	play();
}

} // End of namespace Gk3
