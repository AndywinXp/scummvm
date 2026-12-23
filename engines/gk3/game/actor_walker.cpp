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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/character_data.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/trigger.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_morph.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

static const float kPi = 3.1415927f;
static const float kInitialTurnSpeed = 0.0031415927f;
static const float kWalkSpeedThreshold = 39.0f;
static const int kHeadingModelNoun = 79;

void ActorWalker::initFields() {
	_clownShoes = false;
	_parent = nullptr;
	_curPos = Vec3::zero;
	_curHeading = kPi;
	_lastFloorPos.x = 0.0f;
	_lastFloorPos.y = -100000.0f;
	_lastFloorPos.z = 0.0f;
	_savedPos = _curPos;
	_savedHeading = kPi;
	_curWalkAnimType = kWalkAnimNone;
	_curWalkState = kWalkStateDone;
	_curWalkAnim = nullptr;
	_modelAnim = nullptr;
	_modelAnimFlag = false;
	_defaultTurnSpeed = kInitialTurnSpeed;
	_turnSpeed = kInitialTurnSpeed;
	_headingAtAnimStart = kPi;
	_headingAdjustedSinceAnimStart = 0.0f;
	_collisionRadius = 18.0f;
	_useBoundary = true;
	_scheduleResume = nullptr;
	_stateStopRotate = true;
	_stateCollisionPausedTime = 0;
	_lastUpdateWalkTime = 0;
	_havePendingWalkTo = false;
	_floorClamp = 1;
	_lastTrigger = nullptr;
	_walkerAvoidList = new AvoidList();

	for (int i = 0; i < 5; i++)
		_anims[i] = nullptr;

	_handsOffTicket[0] = 0;
	_handsOffTicket[1] = 0;
	memset(_walkErrorInfo, 0, sizeof(_walkErrorInfo));
	Common::strlcpy(_walkErrorInfo, "Init", sizeof(_walkErrorInfo));
}

ActorWalker::ActorWalker(Actor *actor, const RefPtr<CharacterData> &characterData) : GNotifyTarget() {
	_notify.setAutoSend(true);
	initFields();
	_parent = actor;
	_characterData = characterData;
	_notify.setAutoSend(false);
}

ActorWalker::ActorWalker(int dynamicCtor) : GNotifyTarget(dynamicCtor), _notify(dynamicCtor) {
	_notify.setAutoSend(true);
	initFields();
}

ActorWalker::~ActorWalker() {
	if (_clownShoes)
		setClownShoes(false);

	delete _modelAnim;
	delete _walkerAvoidList;

	if (_animHi.headingModel)
		_animHi.headingModel->unlock();

	if (_scheduleResume)
		_scheduleResume->destroy();

	for (int i = 0; i < 5; i++) {
		if (_anims[i])
			_anims[i]->unlock();
	}

	_notify.postAndAssign(nullptr);
}

void ActorWalker::serializeFieldsCallback(ActorWalker *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ActorWalker::serializeFields(Persist *persist, int version) {
	const float defaultZeroFloat = 0.0f;
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;
	const bool defaultBoolFalse = false;
	void *const defaultAnimRefNone = nullptr;
	const Common::String emptyDefault;

	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("Actor"));
	_animHi.persist(persist, "mAnimHi");

	{
		PersistScope scope(persist, "mAnimsPtr", 1);

		persist->persistAnimRefRange((void **)_anims, (void **)_anims + 5, &scope);
	}

	Persist::persistVec3(persist, "mCurPos", &_curPos, &Vec3::zero);
	Persist::persistValue(persist, "mCurHeading", &_curHeading, &defaultZeroFloat);
	Persist::persistVec3(persist, "mSavedPos", &_savedPos, &Vec3::zero);
	Persist::persistValue(persist, "mSavedHeading", &_savedHeading, &defaultZeroFloat);
	Persist::persistValue(persist, "mCurWalkAnimType", &_curWalkAnimType, &defaultZeroInt);
	Persist::persistValue(persist, "mCurWalkState", &_curWalkState, &defaultZeroInt);
	persist->persistAnimRefText("mCurWalkAnimPtr", (void **)&_curWalkAnim, &defaultAnimRefNone);

	for (int vectorIndex = 0; vectorIndex < 2; vectorIndex++) {
		Common::Array<Vec3> *positions = vectorIndex == 0 ? &_startOriginPositions : &_contOriginPositions;
		PersistScope scope(persist, vectorIndex == 0 ? "mStartOriginPositions" : "mContOriginPositions", 3);
		int32 count = (int32)positions->size();
		Common::String countKey = scope.getName() + "-count";

		Persist::persistInt(persist, countKey.c_str(), &count, &count);

		if (count < 0) {
			warning("ActorWalker::serializeFields(): negative count %d", count);
			count = 0;
		}

		positions->resize(count);

		if (count)
			persist->persistVec3Range(&(*positions)[0], &(*positions)[0] + count, &scope);
	}

	Persist::persistValue(persist, "mDefaultTurnSpeed", &_defaultTurnSpeed, &defaultZeroFloat);
	Persist::persistValue(persist, "mTurnSpeed", &_turnSpeed, &defaultZeroFloat);
	Persist::persistValue(persist, "mHeadingAtAnimStart", &_headingAtAnimStart, &defaultZeroFloat);
	Persist::persistValue(persist, "mHeadingAdjustedSinceAnimStart", &_headingAdjustedSinceAnimStart, &defaultZeroFloat);
	Persist::persistValue(persist, "mCollisionRadius", &_collisionRadius, &defaultZeroFloat);
	Persist::persistBool(persist, "mbUseBoundary", &_useBoundary, &defaultBoolFalse);
	persist->persistInstanceReference("mScheduleResume", (void **)&_scheduleResume, ClassInfo::findByName("ActorSchedule"));
	Persist::persistBool(persist, "mStateStopRotate", &_stateStopRotate, &defaultBoolFalse);
	Persist::persistValue(persist, "mStateCollisionPausedTime", &_stateCollisionPausedTime, &defaultZeroUnsigned);

	{
		PersistScope scope(persist, "*mWalkerAvoidList", 1);
		int32 count = (int32)_walkerAvoidList->size();
		Common::String countKey = scope.getName() + "-count";

		Persist::persistInt(persist, countKey.c_str(), &count, &count);

		if (count < 0) {
			warning("ActorWalker::serializeFields(): negative count %d", count);
			count = 0;
		}

		_walkerAvoidList->resize(count);

		if (count)
			persist->persistAvoidEntryRange(&(*_walkerAvoidList)[0], &(*_walkerAvoidList)[0] + count, &scope);
	}

	persist->comment("member: type=%s, owner type=%s", "PathWalker", "ActorWalker");
	Persist::persistValue(persist, "mLastUpdateWalkTime", &_lastUpdateWalkTime, &defaultZeroUnsigned);

	{
		PersistScope scope(persist, "mSpecialMapPoints", 1);
		int32 count = (int32)_specialMapPoints.size();
		Common::String countKey = scope.getName() + "-count";

		Persist::persistInt(persist, countKey.c_str(), &count, &count);

		if (count < 0) {
			warning("ActorWalker::serializeFields(): negative count %d", count);
			count = 0;
		}

		while ((int32)_specialMapPoints.size() > count)
			_specialMapPoints.pop_back();

		while ((int32)_specialMapPoints.size() < count)
			_specialMapPoints.push_back(Vec3::zero);

		persist->persistVec3ListNodes(_specialMapPoints.begin(), _specialMapPoints.end(), &scope);
	}

	if (Gk3Engine::isDeveloperMode())
		persist->persistCharBuffer("mWalkErrorInfo", _walkErrorInfo, 100, false);

	_notify.persist(persist, "mNotify");
	_currWalkToInfo.persist(persist, "currWalkToInfo");
	_pendingWalkToInfo.persist(persist, "pendingWalkToInfo");
	Persist::persistBool(persist, "mHavePendingWalkTo", &_havePendingWalkTo);
	Persist::persistValue(persist, "mFloorClamp", &_floorClamp);
	Persist::persistString(persist, "mCurFloorName", &_curFloorName, &emptyDefault);
	_fidgetWaitWalkInfo.persist(persist, "mFidgetWaitWalkInfo");
	persist->persistInstanceReference("mLastTrigger", (void **)&_lastTrigger, ClassInfo::findByName("Trigger"));

	bool savedClownShoes = _clownShoes;

	Persist::persistBool(persist, "clownShoes", &savedClownShoes);

	if (!persist->isSaving()) {
		_characterData = g_engine->getApp()->getStageMgr()->findCharacter(_parent->getName());
		_modelAnim = nullptr;
		_modelAnimFlag = false;
		_clownShoes = false;

		if (savedClownShoes)
			setClownShoes(true);
	}
}

bool ActorWalker::loadWalkAnimation(int animType, const char *name) {
	if (!name || !*name)
		return true;

	int handle = g_engine->loadAnimHandle(name, -1, 1);
	GAnim *anim = g_engine->getAnim(handle);
	if (!anim)
		return false;

	if (anim->findActionEvent(_animHi.model)) {
		if (_anims[animType]) {
			_anims[animType]->unlock();
			_anims[animType] = nullptr;
		}

		anim->lock();
		anim->setFlags(anim->getFlags() | 0x20);
		_anims[animType] = anim;
	}

	return true;
}

bool ActorWalker::loadWalkAnimations(const char *startAnim, const char *contAnim, const char *startTurnLeftAnim, const char *startTurnRightAnim) {
	bool result = loadWalkAnimation(kWalkAnimStart, startAnim)
		&& loadWalkAnimation(kWalkAnimCont, contAnim)
		&& loadWalkAnimation(kWalkAnimStartTurnLeft, startTurnLeftAnim)
		&& loadWalkAnimation(kWalkAnimStartTurnRight, startTurnRightAnim);

	if (!_anims[kWalkAnimCont])
		error("Actor '%s' could not load ContWalk animation '%s'", _characterData->modelName.c_str(), contAnim);

	if (!_anims[kWalkAnimStart])
		error("Actor '%s' could not load StartWalk animation '%s'", _characterData->modelName.c_str(), startAnim);

	initAnimHi(_anims[kWalkAnimStart], &_animHi, true);

	if (_parent->getNoun() == kHeadingModelNoun) {
		GAnim *startAnimation = _anims[kWalkAnimStart];

		startAnimation->touch();

		int32 frameCount = startAnimation->getNumFrames();

		_startOriginPositions.reserve(frameCount + 1);
		startAnimation->play(0, nullptr);

		for (int32 frame = 0; frame < frameCount; frame++) {
			Vec3 position;
			float heading;

			startAnimation->advanceToFrame(frame, -2);
			getAnimHiPositionAndHeading(&_animHi, &position.x, &heading);
			_startOriginPositions.push_back(position);
		}

		_startOriginPositions.push_back(_startOriginPositions[0]);
		startAnimation->stop(65534, 0);

		GAnim *contAnimation = _anims[kWalkAnimCont];

		contAnimation->touch();
		frameCount = contAnimation->getNumFrames();
		_contOriginPositions.reserve(frameCount + 1);
		contAnimation->play(0, nullptr);

		for (int32 frame = 0; frame < frameCount; frame++) {
			Vec3 position;
			float heading;

			contAnimation->advanceToFrame(frame, -2);
			getAnimHiPositionAndHeading(&_animHi, &position.x, &heading);
			_contOriginPositions.push_back(position);
		}

		_contOriginPositions.push_back(_contOriginPositions[0]);
		contAnimation->stop(65534, 0);
	}

	return result;
}

bool ActorWalker::validateReferencePoint(GModel *model, int mesh, int group, int vertex, const char *description) {
	bool result = false;

	if (mesh < 0 || (model->touch(), mesh >= model->getMeshCount())) {
		model->touch();

		if (Gk3Engine::isDeveloperMode())
			warning("Illegal mesh index of %d (max index is %d) for '%s'.", mesh, model->getMeshCount(), description);
	} else if (group < 0 || group >= model->getMeshGroupCount(mesh)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Illegal mesh group index of %d (max index is %d) for '%s' in mesh %d.", group, model->getMeshGroupCount(mesh), description, mesh);
	} else if (vertex < 0 || vertex >= model->getMeshGroupVertexCount(mesh, group)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Illegal vertex index of %d (max index is %d) for '%s' in mesh %d group %d.", vertex, model->getMeshGroupVertexCount(mesh, group), description, mesh, group);
	} else {
		result = true;
	}

	return result;
}

bool ActorWalker::init() {
	const char *name = _characterData->modelName.c_str();
	int handle = g_engine->findOrCreateModel(name, -1, 1);

	_animHi.model = g_engine->getModel(handle);
	if (validateReferencePoint(_animHi.model, _characterData->hipAxesMeshIndex, _characterData->hipAxesGroupIndex, _characterData->hipAxesPointIndex, "hip axes")
		&& validateReferencePoint(_animHi.model, _characterData->lShoeAxesMeshIndex, _characterData->lShoeAxesGroupIndex, _characterData->lShoeAxesPointIndex, "left shoe")
		&& validateReferencePoint(_animHi.model, _characterData->rShoeAxesMeshIndex, _characterData->rShoeAxesGroupIndex, _characterData->rShoeAxesPointIndex, "right shoe")) {
		char path[260];
		Common::String headingName = Common::String::format("dor_%s.mod", name);
		if (g_engine->getFileMgr()->findResourcePath(headingName.c_str(), path, 260)) {
			headingName = Common::String::format("dor_%s", name);

			int headingHandle = g_engine->findOrCreateModel(headingName.c_str(), -1, 1);

			_animHi.headingModel = g_engine->getModel(headingHandle);
			_animHi.headingModel->lock();
		}

		loadWalkAnimations(_characterData->startAnim.c_str(), _characterData->contAnim.c_str(), _characterData->startTurnLeftAnim.c_str(), _characterData->startTurnRightAnim.c_str());

		float speed = calcWalkSpeed(_anims[kWalkAnimCont], _animHi.model);
		if (speed < 0.0f)
			speed = -speed;

		if (speed > kWalkSpeedThreshold)
			_defaultTurnSpeed = speed / kWalkSpeedThreshold * _defaultTurnSpeed;

		gotoDefaultPose();
		updateFloorHeight(true);
		_collisionRadius = calcCollisionRadius(_animHi.model);
		_clownShoes = false;
		return true;
	}

	error("Unable to initialize actor %s", name);
	return false;
}

void ActorWalker::setNotify(const Notify *notify) {
	Notify param(notify);

	_notify.postAndClear();

	Notify moved(&param);
	Notify ticket(_handsOffTicket[0], _handsOffTicket[1]);

	_notify.postAndAssign(&moved);
	g_engine->postNotify(&ticket);
	_handsOffTicket[0] = 0;
	_handsOffTicket[1] = 0;
	param.postAndAssign(nullptr);
}

void ActorWalker::setHandsOffNotify(const Notify *notify) {
	if (notify) {
		_handsOffTicket[0] = notify->getTarget();
		_handsOffTicket[1] = notify->getCode();
	} else {
		_handsOffTicket[0] = 0;
		_handsOffTicket[1] = 0;
	}
}

void ActorWalker::onNotifyTarget(int code) {
	if (code == 0) {
		if (_fidgetWaitWalkInfo.waiting) {
			_fidgetWaitWalkInfo.waiting = false;
			startWalkRequest(&_fidgetWaitWalkInfo, false);
		}
	}
}

} // End of namespace Gk3
