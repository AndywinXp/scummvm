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
#include "gk3/anim/anim.h"
#include "gk3/base/math_types.h"
#include "gk3/dev/report_system.h"
#include "gk3/game/action_nodes.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/character_data.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AnimRecord::AnimRecord(int handle, bool moveAllowed, bool loop, bool fromAutoscript, const Notify *notify) : _handle(0) {
	ClassInfo::registerObject("AnimRecord", this);

	init(handle, notify);
	_moveAllowed = moveAllowed;
	_loop = loop;
	_isMorph = false;
	_fromAutoscript = fromAutoscript;
}

AnimRecord::AnimRecord(int handle, int animStartFrame, int morphFrames, const Notify *notify) : _handle(0) {
	ClassInfo::registerObject("AnimRecord", this);

	init(handle, notify);
	_animStartFrame = animStartFrame;
	_isMorph = true;
	_morphFrames = morphFrames;
}

AnimRecord::AnimRecord(int dynamicCtor) : _id(0), _handle(0), _waitState(0), _waitFidgets(0), _isMorph(false), _moveAllowed(false), _loop(false), _fromAutoscript(false), _animStartFrame(0), _morphFrames(0) {
	ClassInfo::registerObject("AnimRecord", this);
}

AnimRecord::~AnimRecord() {
	ClassInfo::unregisterObject("AnimRecord", this);

	_extNotify.postAndAssign(nullptr);

	if (_modelNames.getOwnsItems())
		_modelNames.deleteAll();
}

void *AnimRecord::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AnimRecord", kInstanceKindHeap);
}

void AnimRecord::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *AnimRecord::initClassInfo() {
	return new ClassInfo("AnimRecord", 2, 140, 200, reinterpret_cast<CreateInstanceFunction>(&AnimRecord::createInstance), reinterpret_cast<PersistCallbackFunction>(&AnimRecord::serializeFieldsCallback), nullptr, 0, nullptr);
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

AnimRecordArray::AnimRecordArray() : PtrArray(20) {
	setOwnsItems(true);
}

AnimRecordArray::~AnimRecordArray() {
	if (getOwnsItems())
		deleteAll();
}

void AnimRecordArray::deleteItem(void *item) {
	delete static_cast<AnimRecord *>(item);
}

int AnimRecordArray::indexOfHandle(int handle) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->getHandle() == handle)
			return i;
	}

	return -1;
}

int AnimRecordArray::indexOfHandleAndType(int handle, bool isMorph) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->getHandle() == handle && record->isMorph() == isMorph)
			return i;
	}

	return -1;
}

int AnimRecordArray::indexOfId(int id) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->getId() == id)
			return i;
	}

	return -1;
}

int AnimRecordArray::indexOfActor(Actor *actor) {
	return indexOfModelName(actor->getName());
}

int AnimRecordArray::indexOfModelName(const char *modelName) {
	for (int32 i = 0; i < getCount(); i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*elementAt(i));
		if (record && record->hasModelName(modelName))
			return i;
	}

	return -1;
}

Animator::Animator() : GNotifyTarget(), BroadcastTarget() {
	ClassInfo::registerObject("Animator", this);
}

Animator::Animator(int dynamicCtor) : GNotifyTarget(dynamicCtor), BroadcastTarget(dynamicCtor) {
	ClassInfo::registerObject("Animator", this);
}

Animator::~Animator() {
	ClassInfo::unregisterObject("Animator", this);

	_actors.clear();
}

void *Animator::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Animator", kInstanceKindHeap);
}

void Animator::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *Animator::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget", "BroadcastTarget"};

	return new ClassInfo("Animator", 1, 96, 500, reinterpret_cast<CreateInstanceFunction>(&Animator::createInstance), reinterpret_cast<PersistCallbackFunction>(&Animator::serializeFieldsCallback), nullptr, 2, parents);
}

Animator *Animator::createInstance() {
	return new Animator(0);
}

void Animator::serializeFieldsCallback(Animator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Animator::serializeFields(Persist *persist, int version) {
	persist->persistPtrList("mCurAnims", &_curAnims, false);
	persist->persistPointerDeque("mActors", &_actors, false, "Actor");
}

bool Animator::isAnimRecordRunning(const AnimRecord *record) {
	return record && !g_engine->isAnimStopped(record->getHandle());
}

void Animator::stopAllAndClearActors() {
	stopAllAnims(0xFFFF, 0);
	stopAllMorphs(0);
	clearActors();
}

void Animator::stopAllAndClearRecordActors() {
	stopAllAnims(0xFFFF, 0);
	stopAllMorphs(0);
	clearRecordActors();
}

bool Animator::startAnim(int handle, bool loop, const Notify *notify, bool moveAllowed, bool waitForFidgets, bool fromAutoscript) {
	Notify param(notify);
	bool result = true;
	int32 frames;

	g_engine->getAnimFrame(handle, &frames);

	if (frames) {
		Notify moved(&param);
		AnimRecord *record = new AnimRecord(handle, moveAllowed, loop, fromAutoscript, &moved);

		record->start(waitForFidgets);
		_curAnims.add(record);
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Zero frame animation: '%s'.", g_engine->getAnim(handle)->getName());

		result = false;
	}

	param.postAndAssign(nullptr);
	return result;
}

bool Animator::startAnimByName(const char *animName, bool loop, const Notify *notify, bool moveAllowed, bool waitForFidgets, bool fromAutoscript) {
	Notify param(notify);
	Notify moved(&param);
	int handle = g_engine->loadAnimHandle(animName, -1, 0);
	bool started = startAnim(handle, loop, &moved, moveAllowed, waitForFidgets, fromAutoscript);

	param.postAndAssign(nullptr);
	return started;
}

void Animator::stopAnim(int handle, int skipMask, int fireNotify) {
	stopAnimOrMorph(false, handle, skipMask, fireNotify != 0);
}

void Animator::stopAnimByName(const char *animName, int skipMask, int fireNotify) {
	int handle = g_engine->loadAnimHandle(animName, -1, 0);

	stopAnim(handle, skipMask, fireNotify);
}

void Animator::stopAnimByActor(Actor *actor, int skipMask, int fireNotify) {
	int index = _curAnims.indexOfActor(actor);
	if (index != -1) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));

		stopAnim(record->getHandle(), skipMask, fireNotify);
	}
}

void Animator::stopAllAnims(int skipMask, int fireNotify) {
	int32 index = 0;
	bool warned = false;

	while (index < _curAnims.getCount()) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));
		if (!record->isMorph()) {
			int32 before = _curAnims.getCount();

			stopAnim(record->getHandle(), skipMask, fireNotify);

			if (_curAnims.getCount() >= before)
				index++;
		} else {
			if (!warned) {
				warning("Animator::stopAllAnims(): a morph record stops the loop of the original");
				warned = true;
			}

			index++;
		}
	}
}

bool Animator::startMorph(int handle, int animStartFrame, int morphFrames, const Notify *notify) {
	Notify param(notify);
	Notify moved(&param);
	AnimRecord *record = new AnimRecord(handle, animStartFrame, morphFrames, &moved);

	record->start(false);
	_curAnims.add(record);
	param.postAndAssign(nullptr);
	return true;
}

void Animator::stopMorph(int handle, int fireNotify) {
	stopAnimOrMorph(true, handle, 0, fireNotify != 0);
}

void Animator::stopAllMorphs(int fireNotify) {
	int32 index = 0;
	bool warned = false;

	while (index < _curAnims.getCount()) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));
		if (record->isMorph()) {
			int32 before = _curAnims.getCount();

			stopMorph(record->getHandle(), fireNotify);

			if (_curAnims.getCount() >= before)
				index++;
		} else {
			if (!warned) {
				warning("Animator::stopAllMorphs(): an animation record stops the loop of the original");
				warned = true;
			}

			index++;
		}
	}
}

void Animator::stopRecord(AnimRecord *record, int skipMask, int fireNotify) {
	if (record->isMorph())
		stopMorph(record->getHandle(), fireNotify);
	else
		stopAnim(record->getHandle(), skipMask, fireNotify);
}

bool Animator::startActorMorph(Actor *actor, int frames) {
	if (actor) {
		AnimRecord *record = findRecordByActor(actor);
		if (record) {
			GAnim *anim = g_engine->getAnim(record->getHandle());
			if ((anim->getFlags() & kAnimFlagPlaying) != 0) {
				int32 simpleFrames = static_cast<AnimBase *>(anim)->getMorphFrames();
				if (simpleFrames > 0) {
					int32 count = frames;

					if (frames == -1)
						count = simpleFrames;

					anim->touch();

					if (anim->getNumFrames() - anim->getCurFrame() - 1 > count) {
						Notify notify(anim->getNotify());

						anim->stop(0xFFFF, 0);
						anim->touch();
						g_engine->startMorph(record->getHandle(), anim->getNumFrames() - 1, count, &notify);
					}
				}
			}
		}
	}

	return false;
}

bool Animator::isActorAnimating(Actor *actor) {
	return isModelAnimating(actor->getName());
}

bool Animator::isModelAnimating(const char *modelName) {
	AnimRecord *record = g_engine->getApp()->getAnimator()->findRecordByModelName(modelName);
	return isAnimRecordRunning(record);
}

void Animator::addActor(Actor *actor) {
	if (!_actors.appendReportingDuplicate(actor, true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted to insert duplicate actor: %s", actor->getName());
	}

	if (!actor->getType())
		g_engine->getCurrentScene()->setEgo(actor);
}

void Animator::clearActors() {
	clearRecordActors();
	_actors.clear();
}

void Animator::clearRecordActors() {
	for (int32 i = 0; i < _curAnims.getCount(); i++)
		static_cast<AnimRecord *>(*_curAnims.elementAt(i))->clearActors();
}

Actor *Animator::findActorByName(const char *name) {
	for (uint32 i = 0; i < _actors.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_actors[i]->getWalker()->getCharacterData()->modelName.c_str(), name))
			return _actors[i];
	}

	return nullptr;
}

Actor *Animator::findActorById(int id) {
	for (uint32 i = 0; i < _actors.size(); i++) {
		if (_actors[i]->getNoun() == id)
			return _actors[i];
	}

	return nullptr;
}

Actor *Animator::getNextActor(Actor *actor) {
	uint32 index = 0;
	while (index < _actors.size() && _actors[index] != actor)
		index++;

	if (index >= _actors.size()) {
		warning("Animator::getNextActor(): the actor is not in the list");
		return _actors.empty() ? nullptr : _actors[0];
	}

	index++;

	if (index == _actors.size())
		index = 0;

	return _actors[index];
}

Actor *Animator::getPrevActor(Actor *actor) {
	if (_actors.empty()) {
		warning("Animator::getPrevActor(): the actor list is empty");
		return nullptr;
	}

	uint32 index = 0;
	while (index < _actors.size() && _actors[index] != actor)
		index++;

	if (index == 0 || index >= _actors.size())
		index = _actors.size();

	return _actors[index - 1];
}

AnimRecord *Animator::findRecordByActor(Actor *actor) {
	int index = _curAnims.indexOfActor(actor);
	if (index == -1)
		return nullptr;

	return static_cast<AnimRecord *>(*_curAnims.elementAt(index));
}

AnimRecord *Animator::findRecordByModelName(const char *modelName) {
	int index = _curAnims.indexOfModelName(modelName);
	if (index == -1)
		return nullptr;

	return static_cast<AnimRecord *>(*_curAnims.elementAt(index));
}

AnimRecord *Animator::findRecordByHandle(int handle) {
	int index = _curAnims.indexOfHandle(handle);
	if (index == -1)
		return nullptr;

	return static_cast<AnimRecord *>(*_curAnims.elementAt(index));
}

void Animator::dump(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("current actors:\n");
	scope.indent();

	for (uint32 i = 0; i < _actors.size(); i++)
		scope.print("%s\n", _actors[i]->getName());

	scope.unindent();
	scope.print("currently active animations:\n");

	int32 count = _curAnims.getCount();
	for (int32 i = 0; i < count; i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(i));
		if (record) {
			scope.print("%d:\n", i);
			scope.indent();
			record->dump(parent);
			scope.unindent();
		}
	}
}

void Animator::update(uint32 now) {
	for (uint32 i = 0; i < _actors.size(); i++)
		_actors[i]->update(now);
}

void Animator::onNotifyTarget(int code) {
	int index = _curAnims.indexOfId(code);
	if (index == -1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: unknown notify code %d in animator.", code);
	} else {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));

		record->handleNotify();

		if (record->getWaitState() == 3)
			destroyRecord(record);
	}
}

void Animator::destroyRecord(AnimRecord *record) {
	delete record;
	_curAnims.removeElement(record);
}

void Animator::stopAnimOrMorph(bool isMorph, int handle, int skipMask, bool fireNotify) {
	if (isMorph)
		g_engine->stopMorph(handle, 0);
	else
		g_engine->stopAnim(handle, skipMask, 0);

	int index = _curAnims.indexOfHandleAndType(handle, isMorph);
	if (index >= 0) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));

		record->stop(fireNotify);

		Notify notify(static_cast<GNotifyTarget *>(this), record->getId());

		g_engine->cancelNotify(&notify);
		destroyRecord(record);
	}
}

AnimNode::AnimNode(const char *animName, int randFreq, bool allowMove, int reg) : ScrNode(kScrNodeAnim), _anim(0) {
	ClassInfo::registerObject("AnimNode", this);

	_anim = g_engine->loadAnimHandle(animName, -1, 1);
	_randFreq = randFreq;
	_allowMove = allowMove;
	_reg = reg;
}

AnimNode::AnimNode(uint32 dynamicCtor) : ScrNode(dynamicCtor), _anim(0), _randFreq(0), _allowMove(false), _reg(0) {
	ClassInfo::registerObject("AnimNode", this);
}

AnimNode::~AnimNode() {
	ClassInfo::unregisterObject("AnimNode", this);
}

void *AnimNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AnimNode", kInstanceKindHeap);
}

void AnimNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *AnimNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("AnimNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&AnimNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&AnimNode::serializeFieldsCallback), nullptr, 1, parents);
}

AnimNode *AnimNode::createInstance() {
	return new AnimNode(0u);
}

void AnimNode::serializeFieldsCallback(AnimNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AnimNode::serializeFields(Persist *persist, int version) {
	const int defaultAnimRef = 0;
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	persist->persistAnimHandle("mhAnim", &_anim, &defaultAnimRef);
	Persist::persistValue(persist, "mRandFreq", &_randFreq, &defaultZeroInt);
	Persist::persistBool(persist, "mbAllowMove", &_allowMove, &defaultFalse);
	Persist::persistValue(persist, "mReg", &_reg, &defaultZeroInt);
}

} // End of namespace Gk3
