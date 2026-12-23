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

#include "common/stablemap.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_record.h"
#include "gk3/game/animator.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimRecord::AnimRecord(int handle, bool moveAllowed, bool loop, bool fromAutoscript, const Notify *notify) : _handle(0) {
	init(handle, notify);
	_moveAllowed = moveAllowed;
	_loop = loop;
	_isMorph = false;
	_fromAutoscript = fromAutoscript;
}

AnimRecord::AnimRecord(int handle, int animStartFrame, int morphFrames, const Notify *notify) : _handle(0) {
	init(handle, notify);
	_animStartFrame = animStartFrame;
	_isMorph = true;
	_morphFrames = morphFrames;
}

AnimRecord::AnimRecord(int dynamicCtor) : _id(0), _handle(0), _waitState(0), _waitFidgets(0), _isMorph(false), _moveAllowed(false), _loop(false), _fromAutoscript(false), _animStartFrame(0), _morphFrames(0) {
}

AnimRecord::~AnimRecord() {
	_extNotify.postAndAssign(nullptr);

	if (_modelNames.getOwnsItems())
		_modelNames.deleteAll();
}

AnimRecord *AnimRecord::createInstance() {
	return new AnimRecord(0);
}

void AnimRecord::serializeFieldsCallback(AnimRecord *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimRecord::serializeFields(Persist *persist, int version) {
	const int defaultAnimRef = 0;
	const bool defaultFalse = false;
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mID", &_id);
	persist->persistAnimHandle("mHandle", &_handle, &defaultAnimRef);
	Persist::persistValue(persist, "mWaitState", &_waitState);
	Persist::persistValue(persist, "mWaitFidgets", &_waitFidgets);
	persist->persistPtrArray("mModelNames", &_modelNames, 1);
	persist->persistPointerDeque("mActors", &_actors, false, "Actor");
	persist->persistIntArray("mAnimTypes", &_animTypes, true);
	Persist::persistBool(persist, "mbIsMorph", &_isMorph, &defaultFalse);
	_extNotify.persist(persist, "mExtNotify");
	Persist::persistBool(persist, "mbMoveAllowed", &_moveAllowed, &defaultFalse);
	Persist::persistBool(persist, "mbLoop", &_loop, &defaultFalse);
	Persist::persistBool(persist, "mbFromAutoscr", &_fromAutoscript, &defaultFalse);
	Persist::persistValue(persist, "mAnimStartFrame", &_animStartFrame, &defaultZeroInt);
	Persist::persistValue(persist, "mMorphFrames", &_morphFrames, &defaultZeroInt);
}

const char *AnimRecord::getModelName(int32 index) {
	return static_cast<const char *>(*_modelNames.elementAt(index));
}

bool AnimRecord::hasModelName(const char *name) {
	for (int32 i = 0; i < _modelNames.getCount(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(getModelName(i), name))
			return true;
	}

	return false;
}

void AnimRecord::init(int handle, const Notify *notify) {
	_id = ++g_engine->getAnimRecordIdCounter();
	_waitState = 0;
	_handle = handle;
	_waitFidgets = 0;
	_modelNames.setOwnsItems(true);
	_isMorph = false;
	_extNotify.postAndAssign(notify);
	_extNotify.setAutoSend(false);
	_moveAllowed = false;
	_loop = false;
	_fromAutoscript = false;
	_morphFrames = 0;
	_animStartFrame = 0;

	g_engine->getAnimActionTargets(handle, &_modelNames, &_animTypes);

	Common::StableMap<Common::String, int> models;

	for (int32 i = 0; i < _modelNames.getCount(); i++) {
		Common::String name = getModelName(i);
		int type = (int)(intptr)*_animTypes.elementAt(i);
		Common::StableMap<Common::String, int>::iterator found = models.find(name);
		if (found == models.end()) {
			models[name] = type;
		} else if ((found->second == 0) != (type == 0)) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: animation '%s' contains both relative and absolute actions for the same model '%s'.", g_engine->getAnim(handle)->getName(), name.c_str());
		}
	}

	_modelNames.deleteAll();
	_animTypes.deleteAll();

	for (Common::StableMap<Common::String, int>::iterator it = models.begin(); it != models.end(); ++it) {
		uint32 size = it->first.size() + 1;
		char *copy = new char[size];

		Common::strlcpy(copy, it->first.c_str(), size);
		_modelNames.add(copy);
		_animTypes.add((void *)(intptr)it->second);
	}

	int32 count = _modelNames.getCount();

	_actors.resize(count);

	for (int32 i = 0; i < count; i++)
		_actors[i] = g_engine->getApp()->getAnimator()->findActorByName(getModelName(i));
}

void AnimRecord::start(bool waitForFidgets) {
	if (waitForFidgets)
		stopActorFidgets();

	if (_waitFidgets <= 0) {
		stopConflictingAnims();
		_waitState = 2;
		startPlayback();
	} else {
		_waitState = 1;
	}
}

void AnimRecord::clearActors() {
	_actors.clear();
}

void AnimRecord::stop(bool fireNotify) {
	if (fireNotify) {
		signalNotify();
	} else {
		_extNotify.setTarget(0);
		_extNotify.setCode(0);
	}

	finishAnim();
}

void AnimRecord::finishAnim() {
	restoreActorPositions();
	_waitState = 3;
}

void AnimRecord::handleNotify() {
	if (_waitState == 1) {
		if (_waitFidgets-- == 1) {
			startPlayback();
			_waitState++;
		}
	} else if (_waitState == 2) {
		signalNotify();

		if (_isMorph || !_loop)
			finishAnim();
	}
}

void AnimRecord::dump(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	Common::String animName = g_engine->getAnimName(_handle);
	const char *waitState = "<unknown>";

	scope.print("name: %s, id #%d, handle 0x%X\n", animName.c_str(), _id, _handle);

	switch (_waitState) {
	case 0:
		waitState = "kWaitNone";
		break;

	case 1:
		waitState = "kWaitFidgetStop";
		break;

	case 2:
		waitState = "kWaitAnimDone";
		break;

	case 3:
		waitState = "kWaitDone";
		break;

	default:
		break;
	}

	scope.print("wait state is %s\n", waitState);

	if (_waitState == 1)
		scope.print("waiting for %d fidgets to complete\n", _waitFidgets);

	scope.print("models involved in this animation:\n");
	scope.indent();

	int32 modelCount = _modelNames.getCount();
	for (int32 i = 0; i < modelCount; i++) {
		if (*_modelNames.elementAt(i))
			scope.print("%s\n", getModelName(i));
	}

	scope.unindent();
	scope.print("actors involved in this animation:\n");
	scope.indent();

	for (uint32 i = 0; i < _actors.size(); i++) {
		if (_actors[i])
			scope.print("%s\n", _actors[i]->getName());
	}

	scope.unindent();
	scope.print("types of model actions:\n");
	scope.indent();

	int32 typeCount = _animTypes.getCount();
	for (int32 i = 0; i < typeCount; i++) {
		const char *typeName = "relative";
		int type = (int)(intptr)*_animTypes.elementAt(i);
		if (type == 1)
			typeName = "absolute (with transform)";
		else if (type == 2)
			typeName = "absolute (no transform)";

		scope.print("%s\n", typeName);
	}

	scope.unindent();
	scope.print("external notify target is %s\n", _extNotify.getTarget() ? "valid" : "empty");

	if (_isMorph)
		scope.print("record is for morph anim, anim start frame = %d, morph frames = %d\n", _animStartFrame, _morphFrames);
	else
		scope.print("record is for normal anim, move allowed = %s, loop = %s, started by autoscript = %s\n", Gk3Engine::boolToYesNo(_moveAllowed), Gk3Engine::boolToYesNo(_loop), Gk3Engine::boolToYesNo(_fromAutoscript));
}

void AnimRecord::signalNotify() {
	_extNotify.postAndClear();
}

void AnimRecord::stopActorFidgets() {
	Animator *animator = g_engine->getApp()->getAnimator();

	for (uint32 i = 0; i < _actors.size(); i++) {
		Actor *actor = _actors[i];
		if (actor) {
			uint32 state = actor->getState();
			if (!state || state == 2) {
				Notify notify(static_cast<GNotifyTarget *>(animator), _id);

				actor->stopFidget(false, false, &notify);
				_waitFidgets++;
			}
		}
	}
}

void AnimRecord::startPlayback() {
	saveActorPositions();

	Notify notify(static_cast<GNotifyTarget *>(g_engine->getApp()->getAnimator()), _id);

	if (!_isMorph)
		g_engine->playAnim(_handle, _loop, &notify);
	else
		g_engine->startMorph(_handle, _animStartFrame, _morphFrames, &notify);

	resetModelTransforms();
}

void AnimRecord::stopConflictingAnims() {
	Animator *animator = g_engine->getApp()->getAnimator();
	AnimRecord *record = animator->findRecordByHandle(_handle);
	while (record) {
		if (Gk3Engine::isDeveloperMode())
			warning("New animation request %s is already running. Stopping old anim...", g_engine->getAnim(_handle)->getName());

		animator->stopRecord(record, 0xFFFF, 1);
		record = animator->findRecordByHandle(_handle);
	}

	for (int32 i = 0; i < _modelNames.getCount(); i++) {
		const char *name = getModelName(i);

		record = animator->findRecordByModelName(name);
		if (record && Animator::isAnimRecordRunning(record)) {
			if (Gk3Engine::isDeveloperMode()) {
				warning("New animation request %s has at least one model (%s) that collides with animation %s that is already running. Stopping old animation... This will affect the following models:", g_engine->getAnim(_handle)->getName(), name, g_engine->getAnim(record->_handle)->getName());

				for (int32 j = 0; j < record->_modelNames.getCount(); j++)
					warning("%s", record->getModelName(j));
			}

			animator->stopRecord(record, 0xFFFF, 1);
		}
	}
}

void AnimRecord::saveActorPositions() {
	for (uint32 i = 0; i < _actors.size(); i++) {
		Actor *actor = _actors[i];
		if (actor)
			actor->getWalker()->setSavedPosition(*_animTypes.elementAt(i) == nullptr);
	}
}

void AnimRecord::resetModelTransforms() {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene)
		return;

	Matrix4x3 transform = Matrix4x3::identity;

	for (uint32 i = 0; i < _actors.size(); i++) {
		if (!*_animTypes.elementAt(i)) {
			Actor *actor = _actors[i];
			if (actor) {
				actor->getWalker()->restoreSavedPosition();
				g_engine->getModelTransform(actor->getHandle(), &transform, -1);
			}
		}
	}

	const StdDeque<ModelObject *> &models = scene->getSceneData()->getModelObjects();

	for (uint32 i = 0; i < _actors.size(); i++) {
		if (!*_animTypes.elementAt(i) && !_actors[i]) {
			for (uint32 j = 0; j < models.size(); j++) {
				ModelObject *model = models[j];
				if (Gk3Engine::stringsEqualIgnoreCase(model->getName(), getModelName(i)) && model->getType() == 2)
					g_engine->setModelTransform(model->getHandle(), &transform, -1);
			}
		}
	}
}

void AnimRecord::restoreActorPositions() {
	for (uint32 i = 0; i < _actors.size(); i++) {
		Actor *actor = _actors[i];
		if (actor && !*_animTypes.elementAt(i) && !_moveAllowed)
			actor->getWalker()->restoreSavedPosition();
	}
}

} // End of namespace Gk3
