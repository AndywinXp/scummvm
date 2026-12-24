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
#include "gk3/anim/g_anim_action.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/vector3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/events/game_progress_event.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_hi.h"
#include "gk3/game/anim_record.h"
#include "gk3/game/animator.h"
#include "gk3/game/character_data.h"
#include "gk3/game/collision.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_flag_scope.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/trigger.h"
#include "gk3/graphics/g_mesh.h"
#include "gk3/graphics/g_mesh_group.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_morph.h"
#include "gk3/graphics/model_draw_state.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

static const float kPi = 3.1415927f;
static const float kTwoPi = 6.2831855f;
static const float kInitialTurnSpeed = 0.0031415927f;
static const float kWalkSpeedThreshold = 39.0f;
static const int kHeadingModelNoun = 79;
static const float kRadiansToDegrees = 57.295776f;
static const float kUnsetHeading = 2147483648.0f;
static const uint32 kClownShoeColor = 2039778;
static const float kClownShoesScaleX = 1.5f;
static const float kClownShoesScaleY = 2.2f;
static const float kClownShoesScaleZ = 1.5f;

AnimHi::AnimHi() {
	reset();
}

void AnimHi::reset() {
	headingAdjust = 0.0f;
	headingModelAdjust = 0.0f;
	model = nullptr;
	referencePointGroupIndex = 0;
	referencePointVertexIndex = 0;
	headingModelUsed = false;
	headingModel = nullptr;
	headingModelReferencePoint = 0;
	headingModelReferencePoint2 = 1;
	curWalkAnimModelList.clear();
	startWalkFrame0Pos = Vec3::zero;
	startWalkFrame0Dir = 0.0f;
}

bool AnimHi::persist(Persist *persist, const char *name) {
	void *const defaultModelRefNone = nullptr;
	const float defaultZeroFloat = 0.0f;
	const int32 defaultZeroInt = 0;
	const bool defaultBoolFalse = false;

	persist->beginObject(name);

	bool result = persist->persistModelRefText("mModel", (void **)&model, &defaultModelRefNone);

	if (!Persist::persistValue(persist, "mReferencePointGroupIndex", &referencePointGroupIndex))
		result = false;

	if (!Persist::persistValue(persist, "mReferencePointVertexIndex", &referencePointVertexIndex))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingAdjust", &headingAdjust, &defaultZeroFloat))
		result = false;

	if (!Persist::persistBool(persist, "mHeadingModelUsed", &headingModelUsed, &defaultBoolFalse))
		result = false;

	if (!persist->persistModelRefText("mHeadingModel", (void **)&headingModel, &defaultModelRefNone))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingModelReferencePoint", &headingModelReferencePoint, &defaultZeroInt))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingModelReferencePoint2", &headingModelReferencePoint2, &defaultZeroInt))
		result = false;

	if (!Persist::persistValue(persist, "mHeadingModelAdjust", &headingModelAdjust, &defaultZeroFloat))
		result = false;

	{
		PersistScope scope(persist, "mCurWalkAnimModelList", 3);
		int32 count = (int32)curWalkAnimModelList.size();
		Common::String countKey = scope.getName() + "-count";
		bool listResult = Persist::persistInt(persist, countKey.c_str(), &count, &count);

		if (count < 0) {
			warning("AnimHi::persist(): negative count %d", count);
			count = 0;
		}

		curWalkAnimModelList.resize(count, nullptr);

		if (count && !persist->persistModelRefRange((void **)&curWalkAnimModelList[0], (void **)&curWalkAnimModelList[0] + count, &scope))
			listResult = false;

		if (!listResult)
			result = false;
	}

	if (!Persist::persistVec3(persist, "mStartWalkFrame0Pos", &startWalkFrame0Pos, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "mStartWalkFrame0Dir", &startWalkFrame0Dir, &defaultZeroFloat))
		result = false;

	persist->endObject();
	return result;
}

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
	ClassInfo::registerObject("ActorWalker", this);

	_notify.setAutoSend(true);
	initFields();
	_parent = actor;
	_characterData = characterData;
	_notify.setAutoSend(false);
}

ActorWalker::ActorWalker(int dynamicCtor) : GNotifyTarget(dynamicCtor), _notify(dynamicCtor) {
	ClassInfo::registerObject("ActorWalker", this);

	_notify.setAutoSend(true);
	initFields();
}

ActorWalker::~ActorWalker() {
	ClassInfo::unregisterObject("ActorWalker", this);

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

void *ActorWalker::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActorWalker", kInstanceKindHeap);
}

ClassInfo *ActorWalker::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("ActorWalker", 12, 988, 502, reinterpret_cast<CreateInstanceFunction>(&ActorWalker::createInstance), reinterpret_cast<PersistCallbackFunction>(&ActorWalker::serializeFieldsCallback), nullptr, 1, parents);
}

ActorWalker *ActorWalker::createInstance() {
	return new ActorWalker(0);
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

	for (int vectorIndex = 0; vectorIndex < (g_engine->isChineseBuild() ? 0 : 2); vectorIndex++) {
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
		if (_parent)
			_characterData = g_engine->getApp()->getStageMgr()->findCharacter(_parent->getName());
		else
			warning("ActorWalker::serializeFields(): the walker has no parent actor");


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

	if (!g_engine->isChineseBuild() && _parent->getNoun() == kHeadingModelNoun) {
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

void ActorWalker::initAnimHi(GAnim *anim, AnimHi *info, bool computeHeading) {
	GModel *savedModel = info->model;
	GModel *savedHeadingModel = info->headingModel;

	createWalkerCopies(anim, info);

	if (computeHeading)
		updateAnimHiReference(info);

	getAnimHiPositionAndHeading(info, &info->startWalkFrame0Pos.x, &info->startWalkFrame0Dir);

	for (uint32 i = 0; i < info->curWalkAnimModelList.size(); i++)
		delete info->curWalkAnimModelList[i];

	info->curWalkAnimModelList.clear();
	info->model = savedModel;
	info->headingModel = savedHeadingModel;
	rebuildAnimHiModelList(anim, info);
}

void ActorWalker::updateAnimHiReference(AnimHi *info) {
	info->model->findForwardVertex(_characterData->hipAxesMeshIndex, &info->referencePointGroupIndex, &info->referencePointVertexIndex);

	bool used = info->headingModelUsed;

	info->headingModelUsed = false;
	info->headingAdjust = getAnimHiHeading(info);
	info->headingModelUsed = used;
	updateHeadingModelAdjust(info);
}

void ActorWalker::updateHeadingModelAdjust(AnimHi *info) {
	if (info->headingModel) {
		if (info->headingModelUsed) {
			findDoritoReferenceVertex(info);
			info->headingModelAdjust = getAnimHiHeading(info);
		}
	}
}

float ActorWalker::getAnimHiHeading(AnimHi *info) {
	float position[3];
	float heading;

	getAnimHiReferencePoint(info, position, &heading);

	float result = chopSub(kPi, heading);
	while (result < -kPi)
		result = chopAdd(result, kTwoPi);

	while (result > kPi)
		result = chopSub(result, kTwoPi);

	return result;
}

float *ActorWalker::getAnimHiReferencePoint(AnimHi *info, float *outPosition, float *outHeading) {
	float heading;

	info->model->getMeshGroupVertices(_characterData->hipAxesMeshIndex, _characterData->hipAxesGroupIndex, (Vec3 *)outPosition, _characterData->hipAxesPointIndex, 1, true);

	if (info->headingModelUsed) {
		Vec3 points[3];

		info->headingModel->getMeshGroupVertices(0, 0, points, 0, 3, true);

		Vector3 from(points[info->headingModelReferencePoint2].x, points[info->headingModelReferencePoint2].y, points[info->headingModelReferencePoint2].z);

		heading = from.headingTo(&points[info->headingModelReferencePoint].x);
	} else {
		Vec3 target;
		Vector3 start(outPosition[0], outPosition[1], outPosition[2]);

		info->model->getMeshGroupVertices(_characterData->hipAxesMeshIndex, info->referencePointGroupIndex, &target, info->referencePointVertexIndex, 1, true);
		heading = start.headingTo(&target.x);
	}

	*outHeading = heading;
	return outHeading;
}

void ActorWalker::getAnimHiPositionAndHeading(AnimHi *info, float *outPosition, float *outHeading) {
	getAnimHiReferencePoint(info, outPosition, outHeading);

	float adjust = info->headingModelUsed ? info->headingModelAdjust : info->headingAdjust;

	*outHeading = chopAdd(adjust, *outHeading);
	if (*outHeading < 0.0f) {
		do {
			*outHeading = chopAdd(*outHeading, kTwoPi);
		} while (*outHeading < 0.0f);
	}

	if (*outHeading > kTwoPi) {
		do {
			*outHeading = chopSub(*outHeading, kTwoPi);
		} while (*outHeading > kTwoPi);
	}
}

void ActorWalker::findDoritoReferenceVertex(AnimHi *info) {
	GModel *model = info->headingModel;

	model->touch();

	bool single = model->getMeshCount() == 1;
	if (single) {
		model->touch();

		GMesh *mesh = model->getMesh(0);

		single = mesh && mesh->getGroupCount() == 1 && mesh->getGroupVertexCount(0) == 3;
	}

	if (!single && Gk3Engine::isDeveloperMode())
		warning("ActorWalker: Actor(%s) Dorito is not a single polygon with 3 vertices", _characterData->modelName.c_str());

	Vec3 points[3];

	model->getMeshGroupVertices(0, 0, points, 0, 3, true);

	Vector3 first(points[0].x, points[0].y, points[0].z);
	Vector3 second(points[1].x, points[1].y, points[1].z);
	float distance01 = first.distanceTo(&points[1].x);
	float distance02 = first.distanceTo(&points[2].x);
	float distance12 = second.distanceTo(&points[2].x);
	float smallest = distance12;
	if (smallest >= distance02)
		smallest = distance02;

	if (smallest >= distance01)
		smallest = distance01;

	if (smallest == distance01) {
		info->headingModelReferencePoint = 2;
	} else {
		if (smallest == distance02) {
			info->headingModelReferencePoint = 1;
			info->headingModelReferencePoint2 = 0;
			return;
		}

		info->headingModelReferencePoint = 0;
	}

	info->headingModelReferencePoint2 = 1;
}

void ActorWalker::createWalkerCopies(GAnim *anim, AnimHi *info) {
	GModel *savedModel = info->model;
	GModel *savedHeadingModel = info->headingModel;

	info->headingModelUsed = false;
	info->model = nullptr;
	info->headingModel = nullptr;
	info->curWalkAnimModelList.clear();
	anim->touch();

	for (int32 i = 0; i < anim->getActionCount(); i++) {
		GAnimAction *action = anim->getAction(i);
		GModelAction *modelAction = action->getModelAction();
		GModel *source = modelAction->getModel();
		GModelAction *copyAction = modelAction->clone("WalkerCopy");
		GModel *copy = source->clone("WalkerCopy");

		if (source == savedModel) {
			info->model = copy;
		} else if (source == savedHeadingModel) {
			info->headingModel = copy;
			info->headingModelUsed = true;
		}

		info->curWalkAnimModelList.push_back(copy);

		if (action->hasTransform())
			copy->setTransform(action->getTransform(), -1);
		else
			copy->setTransform(&Matrix4x3::identity, -1);

		copyAction->setModel(copy);
		copyAction->applyFrame(0);
		delete copyAction;
	}
}

bool ActorWalker::appendAnimModel(GAnimEventsX *event, void *list) {
	Common::Array<GModel *> *models = static_cast<Common::Array<GModel *> *>(list);
	GAnimAction *action = static_cast<GAnimAction *>(event);

	models->push_back(action->getModelAction()->getModel());
	return true;
}

void ActorWalker::rebuildAnimHiModelList(GAnim *anim, AnimHi *info) {
	info->curWalkAnimModelList.clear();
	info->headingModelUsed = false;

	if (anim) {
		anim->forEachEvent(appendAnimModel, 1, &info->curWalkAnimModelList);

		if (info->headingModel)
			info->headingModelUsed = anim->findActionEvent(info->headingModel) != nullptr;
	} else {
		info->curWalkAnimModelList.push_back(info->model);
	}
}

float ActorWalker::getHeadingFromTransform(const Matrix4x3 *transform) {
	float source[3];
	float destination[3];

	source[0] = 0.0f;
	source[1] = 1.0f;
	source[2] = 0.0f;
	transform->transformPoints(destination, source, 1, 12);
	destination[0] = chopSub(destination[0], transform->translateX);
	destination[1] = chopSub(destination[1], transform->translateY);
	destination[2] = chopSub(destination[2], transform->translateZ);
	return atan2(destination[0], destination[2]);
}

bool ActorWalker::hasValidSceneData() {
	Scene *scene = g_engine->getCurrentScene();
	return scene && scene->getSceneData();
}

bool ActorWalker::isPositionWalkable(const float *position) {
	Collision *collision = g_engine->getCurrentScene()->getCollision();
	if (!collision)
		return true;

	return collision->isWalkable(position);
}

bool ActorWalker::isAngleNearZero(float angle) {
	return fabs(angle) < 0.0099999998f || fabs(chopSub(angle, kTwoPi)) < 0.0099999998f;
}

float ActorWalker::calcCollisionRadius(GModel *model) {
	BoundingBox *bounds = model->getBounds();
	Vector3 pair[2];

	pair[0].x = bounds->min.x;
	pair[0].y = bounds->min.y;
	pair[0].z = bounds->min.z;
	pair[1].x = bounds->max.x;
	pair[1].y = bounds->max.y;
	pair[1].z = bounds->max.z;

	float span[3];
	float half[3];

	pair[0].spanOfPair(span);
	Vector3::multiply(half, span, 0.5f);

	double result = sqrt((double)half[2] * half[2] + (double)half[0] * half[0]);
	if (result > 36.0)
		return 36.0f;

	return (float)result;
}

void ActorWalker::resetTurnSpeed() {
	_turnSpeed = _defaultTurnSpeed;
}

void ActorWalker::adjustTurnSpeed(float distance) {
	if (distance < 16.0f) {
		if (distance > 3.0f) {
			if (distance > 6.0f) {
				if (distance <= 12.0f)
					_turnSpeed = chopMul(_defaultTurnSpeed, 3.5f);
				else
					_turnSpeed = chopAdd(_defaultTurnSpeed, _defaultTurnSpeed);
			} else {
				_turnSpeed = chopMul(_defaultTurnSpeed, 5.0f);
			}
		} else {
			_turnSpeed = chopMul(_defaultTurnSpeed, 6.0f);
		}
	}
}

void ActorWalker::getShoePosition(bool right, float *destination) {
	if (right)
		_animHi.model->getMeshGroupVertices(_characterData->rShoeAxesMeshIndex, _characterData->rShoeAxesGroupIndex, (Vec3 *)destination, _characterData->rShoeAxesPointIndex, 1, true);
	else
		_animHi.model->getMeshGroupVertices(_characterData->lShoeAxesMeshIndex, _characterData->lShoeAxesGroupIndex, (Vec3 *)destination, _characterData->lShoeAxesPointIndex, 1, true);
}

void ActorWalker::updateFloorHeight(bool clamp) {
	float rightShoe[3];
	float leftShoe[3];

	getAnimHiPositionAndHeading(&_animHi, &_curPos.x, &_curHeading);
	getShoePosition(true, rightShoe);
	getShoePosition(false, leftShoe);

	uint32 floorClamp = _floorClamp;
	if (floorClamp != 5 || !_animHi.headingModelUsed) {
		float lowest = rightShoe[1];

		if (rightShoe[1] >= leftShoe[1])
			lowest = leftShoe[1];

		_curPos.y = lowest - _characterData->shoeThickness;
	}

	const Common::String &floorName = g_engine->getCurrentScene()->getSceneData()->getFloorName();
	const char *filter = floorName.empty() ? "" : floorName.c_str();

	_lastFloorPos = _curPos;

	if (clamp && floorClamp) {
		float y = _curPos.y;

		if (floorClamp == 5 && _animHi.headingModelUsed && (g_engine->isChineseBuild() || _parent->getNoun() == kHeadingModelNoun)) {
			float point[3];

			if (findFloor(&_curPos.x, filter, point, &_curFloorName)) {
				bool resolved = false;

				if (g_engine->isChineseBuild()) {
					y = point[1] + _animHi.startWalkFrame0Pos.y;
					resolved = true;
				} else {
					point[1] = point[1] - _characterData->shoeThickness;
				}

				if (!resolved && !_modelAnimFlag && _curWalkAnim) {
					Common::Array<Vec3> *origins = nullptr;

					if (_curWalkAnimType == kWalkAnimStart)
						origins = &_startOriginPositions;
					else if (_curWalkAnimType == kWalkAnimCont)
						origins = &_contOriginPositions;

					if (origins) {
						int32 frame = _curWalkAnim->getCurFrame();
						int32 count = (int32)origins->size();
						if (frame >= 0 && frame + 1 < count) {
							y = ((*origins)[frame + 1].y - (*origins)[frame].y) * _curWalkAnim->getInterp() + (*origins)[frame].y + point[1];
							resolved = true;
						} else if (count >= frame) {
							warning("ActorWalker::updateFloorHeight(): frame %d is outside the %d cached origin positions", frame, count);
						}
					}
				}

				if (!resolved)
					y = point[1] + _animHi.startWalkFrame0Pos.y;
			}
		} else {
			Common::String rightName;
			Common::String leftName;
			float rightFloor[3];
			float leftFloor[3];

			bool foundRight = findFloor(rightShoe, filter, rightFloor, &rightName);
			bool foundLeft = findFloor(leftShoe, filter, leftFloor, &leftName);
			if (!foundRight && !foundLeft) {
				foundRight = findFloor(rightShoe, nullptr, rightFloor, &rightName);
				foundLeft = findFloor(leftShoe, nullptr, leftFloor, &leftName);
			}

			if (foundRight) {
				if (foundLeft) {
					if (_floorClamp == 1) {
						if (rightFloor[1] <= leftFloor[1]) {
							_curFloorName = leftName;
							y = leftFloor[1];
						} else {
							_curFloorName = rightName;
							y = rightFloor[1];
						}
					} else if (_floorClamp != 2) {
						_curFloorName = rightName;
						y = (leftFloor[1] + rightFloor[1]) * 0.5f;
					} else if (rightFloor[1] >= leftFloor[1]) {
						_curFloorName = leftName;
						y = leftFloor[1];
					} else {
						_curFloorName = rightName;
						y = rightFloor[1];
					}
				} else {
					y = rightFloor[1];
					_curFloorName = rightName;
				}
			} else if (foundLeft) {
				y = leftFloor[1];
				_curFloorName = leftName;
			} else {
				y = 0.0f;
			}
		}

		float difference = y - _curPos.y;
		if (fabs(difference) >= 0.000001f) {
			_curPos.y = y;
			translateModelsY(difference);
		}
	}
}

bool ActorWalker::findFloor(const float *position, const char *filter, float *outPoint, Common::String *outName) {
	bool found = false;

	if (hasValidSceneData()) {
		Vec3 start;
		Vec3 end;
		char textureName[32];

		start.x = position[0];
		start.y = _characterData->walkerHeight + position[1];
		start.z = position[2];
		end.x = start.x;
		end.y = position[1] - 2147483648.0f;
		end.z = position[2];
		textureName[0] = 0;

		bool saved = g_engine->swapIgnoreSceneChanged(true);

		{
			SceneFlagScope scope;

			if (filter && *filter)
				scope.set(filter, 1, 0);

			int scene = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();

			found = g_engine->traceSceneRay(scene, &start, &end, nullptr, 31, (Vec3 *)outPoint, filter, nullptr, nullptr, textureName) != 0;
			*outName = textureName;

			if (found)
				outPoint[1] = _characterData->shoeThickness + outPoint[1];
		}

		g_engine->swapIgnoreSceneChanged(saved);
	} else {
		outPoint[0] = position[0];
		outPoint[1] = position[1];
		outPoint[2] = position[2];
		outPoint[1] = 0.0f;
		outName->clear();
	}

	return found;
}

const char *ActorWalker::getFloorName() {
	if (_curWalkState == kWalkStateDone && !_curWalkAnimType) {
		float point[3];

		findFloor(&_curPos.x, nullptr, point, &_curFloorName);
	}

	return _curFloorName.c_str();
}

void ActorWalker::moveBy(const float *offset, float angle, bool floorUpdate) {
	moveModels(offset, angle);
	updateFloorHeight(floorUpdate);
}

void ActorWalker::moveModels(const float *offset, float angle) {
	for (uint32 i = 0; i < _animHi.curWalkAnimModelList.size(); i++)
		moveModel(_animHi.curWalkAnimModelList[i], offset, angle);
}

void ActorWalker::moveModel(GModel *model, const float *offset, float angle) {
	Matrix4x3 transform;

	model->getTransform(&transform, -1);

	if (angle == 0.0f) {
		transform.translateBy(offset);
	} else {
		Vector3 current(_curPos.x, _curPos.y, _curPos.z);
		float negated[3];
		float sum[3];

		current.negated(negated);
		transform.translateBy(negated);
		transform.rotateY(angle);
		Vector3::add(sum, &_curPos.x, offset);
		transform.translateBy(sum);
	}

	model->setTransform(&transform, -1);
}

void ActorWalker::translateModelsY(float offset) {
	for (uint32 i = 0; i < _animHi.curWalkAnimModelList.size(); i++) {
		GModel *model = _animHi.curWalkAnimModelList[i];
		Matrix4x3 transform;
		float translation[3];

		model->getTransform(&transform, -1);
		translation[0] = 0.0f;
		translation[1] = offset;
		translation[2] = 0.0f;
		transform.translateBy(translation);
		model->setTransform(&transform, -1);
	}
}

void ActorWalker::setModelTransforms(const Matrix4x3 *matrix) {
	if (_animHi.curWalkAnimModelList.size()) {
		for (uint32 i = 0; i < _animHi.curWalkAnimModelList.size(); i++)
			_animHi.curWalkAnimModelList[i]->setTransform(matrix, -1);
	} else {
		_animHi.model->setTransform(matrix, -1);
	}
}

void ActorWalker::resetModelTransforms() {
	setModelTransforms(&Matrix4x3::identity);
}

void ActorWalker::advanceWalkAnimation(int elapsed) {
	if (_modelAnimFlag) {
		if (_modelAnim)
			_modelAnim->advance(elapsed);
	} else if (_curWalkAnim) {
		_curWalkAnim->advance(elapsed, 0);
	}

	updateFloorHeight(true);
}

void ActorWalker::stopWalkAnimation() {
	if (_modelAnimFlag) {
		if (_modelAnim) {
			_modelAnim->finish(0);
			delete _modelAnim;
		}
	} else if (_curWalkAnim) {
		_curWalkAnim->stop(0xFFFF, 0);
	}

	_curWalkAnimType = kWalkAnimNone;
	_curWalkAnim = nullptr;
	_modelAnim = nullptr;
	_modelAnimFlag = false;
	rebuildAnimHiModelList(nullptr, &_animHi);
}

void ActorWalker::finishWalkState() {
	stopWalkAnimation();
	updateFloorHeight(true);
	_havePendingWalkTo = false;
	_curWalkState = kWalkStateDone;
	Gk3Engine::sendEventToInterface(GameProgressEvent::create(15));
	setNotify(nullptr);
}

void ActorWalker::finishWalkAndSetActorOther() {
	finishWalkState();
	_parent->setState(3);
}

void ActorWalker::finishWalkAndGotoDefaultPose() {
	if (_curWalkState != kWalkStateDone) {
		finishWalkAndSetActorOther();
		gotoDefaultPose();
	}
}

void ActorWalker::gotoDefaultPose() {
	playWalkAnim(kWalkAnimStart, 0, false);
	stopWalkAnimation();
}

void ActorWalker::playWalkAnim(int animType, int frame, bool morph) {
	GAnim *anim = _anims[animType];

	stopWalkAnimation();

	if (_animHi.headingModel) {
		Matrix4x3 transform;

		_animHi.model->getTransform(&transform, -1);
		_animHi.headingModel->setTransform(&transform, -1);
	}

	if (morph) {
		bool headTurning = _parent->isHeadTurning();
		if (headTurning)
			_parent->disableHeadTurn();

		Matrix4x3 transform = Matrix4x3::identity;
		float offset[3];

		offset[0] = -_animHi.startWalkFrame0Pos.x;
		offset[1] = 0.0f;
		offset[2] = -_animHi.startWalkFrame0Pos.z;
		transform.translateBy(offset);
		transform.rotateY(_curHeading - _animHi.startWalkFrame0Dir);
		transform.translateBy(&_curPos.x);
		_modelAnim = g_engine->playMorph(anim, frame, 4, &transform, nullptr);
		_modelAnimFlag = true;

		if (headTurning)
			_parent->enableHeadTurn();
	} else {
		_curWalkAnim = anim;
		anim->play(0, nullptr);
		_curWalkAnim->setFlags(_curWalkAnim->getFlags() | 0x20);
		_curWalkAnim->advance(0, 0);
		_curWalkAnim->advance(0, 0);

		if (frame)
			anim->advanceToFrame(frame, -2);
	}

	rebuildAnimHiModelList(anim, &_animHi);
	resetModelTransforms();

	if (_animHi.headingModelUsed)
		updateHeadingModelAdjust(&_animHi);

	_curWalkAnimType = animType;
	_lastUpdateWalkTime = g_engine->getTime();
	_headingAtAnimStart = _curHeading;
	_headingAdjustedSinceAnimStart = 0.0f;
	updatePositionFromAnimHi();
}

void ActorWalker::updatePositionFromAnimHi() {
	Vec3 previousPosition = _curPos;
	float previousHeading = _curHeading;
	float offset[3];

	getAnimHiPositionAndHeading(&_animHi, &_curPos.x, &_curHeading);
	previousHeading = chopSub(previousHeading, _curHeading);
	Vector3::subtract(offset, &previousPosition.x, &_curPos.x);
	moveBy(offset, previousHeading, true);
}

void ActorWalker::skipToViewIfWalking() {
	if (_curWalkState < kWalkStateStop)
		skipToView(false);
}

void ActorWalker::restartCurrentWalk() {
	if (_curWalkState != kWalkStateDone)
		startWalk(&_currWalkToInfo, false);
}

void ActorWalker::setSavedPosition(bool save) {
	if (_curWalkState != kWalkStateDone)
		finishWalkAndSetActorOther();

	if (save) {
		updateFloorHeight(false);
		_savedPos = _curPos;
		_savedHeading = _curHeading;
	} else {
		_savedPos.y = 2147483648.0f;
	}
}

void ActorWalker::restoreSavedPosition() {
	if (_savedPos.y != 2147483648.0f) {
		float offset[3];

		updateFloorHeight(false);
		Vector3::subtract(offset, &_savedPos.x, &_curPos.x);
		moveBy(offset, Gk3Engine::angleDifference(_savedHeading, _curHeading), false);
	}
}

void ActorWalker::setPositionAndHeading(const float *position, float heading) {
	if (_curWalkState != kWalkStateDone)
		finishWalkAndSetActorOther();

	int state = _parent->getState();
	if (state && state != 2 && !g_engine->getApp()->getAnimator()->isActorAnimating(_parent))
		gotoDefaultPose();

	updateFloorHeight(false);

	bool valid = hasValidSceneData();
	float delta = heading - _curHeading;
	float offset[3];

	Vector3::subtract(offset, position, &_curPos.x);
	moveBy(offset, delta, valid);
	_savedPos = _curPos;
	_savedHeading = _curHeading;
	static_cast<GModelX *>(_animHi.model)->updateLightFromFloor();
}

void ActorWalker::setPositionAndHeading(const Vec3 &position, float heading) {
	setPositionAndHeading(&position.x, heading);
}

GAnim *ActorWalker::getEgoAnimation() {
	Animator *animator = g_engine->getApp()->getAnimator();

	if (_parent->getNoun() == g_engine->getApp()->getStageMgr()->getEgo() && _parent->getFidgetState() != 1) {
		AnimRecord *record = animator->findRecordByActor(_parent);
		if (record && record->getHandle())
			return g_engine->getAnim(record->getHandle());
	}

	return nullptr;
}

void ActorWalker::setInterpolationEnabled(bool enabled) {
	for (int i = 0; i < 5; i++) {
		if (_anims[i])
			_anims[i]->setInterpolationEnabled(enabled);
	}
}

float *ActorWalker::getCurrentAnimReferencePoint(float *outPosition, float *outHeading) {
	return getAnimHiReferencePoint(&_animHi, outPosition, outHeading);
}

bool ActorWalker::isPositionVisible(const float *position) {
	float radius = _characterData->walkerHeight * 0.5f;
	float source[3];
	Vec3 destination;

	source[0] = position[0];
	source[2] = position[2];
	source[1] = position[1] + radius;
	g_engine->getModelDrawState()->viewMatrix.transformPoints(&destination.x, source, 1, 12);
	return Gk3Engine::isSphereInFrustum(&destination, radius);
}

void ActorWalker::setDestHeading(float heading) {
	_currWalkToInfo.destHeading = heading;
}

float ActorWalker::calcWalkSpeed(GAnim *anim, GModel *model) {
	float travel[3];

	anim->touch();

	int32 frames = anim->getNumFrames();
	int32 duration = frames * anim->getFrameRate();
	return chopMul(chopDiv(calcAnimTravel(travel, anim, model, frames - 1)[2], duration), 1000.0f);
}

float *ActorWalker::calcAnimTravel(float *out, GAnim *anim, GModel *model, int frame) {
	float startPosition[3];
	float startHeading;
	float endPosition[3];
	float endHeading;
	float difference[3];

	getAnimStateAtFrame(anim, model, 0, startPosition, &startHeading);
	getAnimStateAtFrame(anim, model, frame, endPosition, &endHeading);
	Vector3::subtract(difference, endPosition, startPosition);

	float depth = difference[2];
	if (depth < 0.0f)
		depth = -depth;

	out[0] = difference[0];
	out[1] = difference[1];
	out[2] = depth;
	return out;
}

void ActorWalker::getAnimStateAtFrame(GAnim *anim, GModel *model, int frame, float *outPosition, float *outHeading) {
	if (anim) {
		Matrix4x3 transform = Matrix4x3::identity;
		int mesh = 0;

		if (model == _animHi.model)
			mesh = _characterData->hipAxesMeshIndex;

		anim->getModelActionTransform(&transform, model, frame, mesh);
		outPosition[0] = transform.translateX;
		outPosition[1] = transform.translateY;
		outPosition[2] = transform.translateZ;

		float heading = getHeadingFromTransform(&transform);

		*outHeading = heading;

		if (model == _animHi.model)
			*outHeading = heading + _animHi.headingAdjust + 3.1415927f;

		if (*outHeading < 0.0f) {
			do {
				*outHeading = *outHeading + kTwoPi;
			} while (*outHeading < 0.0f);
		}

		if (*outHeading > kTwoPi) {
			do {
				*outHeading = *outHeading - kTwoPi;
			} while (*outHeading > kTwoPi);
		}
	} else {
		outPosition[0] = Vec3::zero.x;
		outPosition[1] = Vec3::zero.y;
		outPosition[2] = Vec3::zero.z;
		*outHeading = 0.0f;
	}
}

void ActorWalker::saveOrRestoreMeshPair(bool save, GMeshGroup *group, void **savedTexture, uint32 *savedColor) {
	if (save) {
		*savedColor = group->_color;
		*savedTexture = group->_texture;
		group->_texture = nullptr;
		group->_color = kClownShoeColor;
	} else {
		group->_color = *savedColor;
		group->_texture = (GTexture *)*savedTexture;
	}
}

void ActorWalker::saveOrRestoreMeshBlock(bool save, GMesh *mesh, MeshBackup *backup) {
	int32 count = mesh->_groupCount;

	if (save) {
		backup->transform = mesh->_matrix;
		backup->savedMeshPointers.resize(count);
		backup->savedMeshValues.resize(count);
	} else {
		mesh->_matrix = backup->transform;

		if ((int32)backup->savedMeshPointers.size() < count || (int32)backup->savedMeshValues.size() < count) {
			warning("ActorWalker::saveOrRestoreMeshBlock(): the backup holds %d groups, the mesh has %d", (int)backup->savedMeshPointers.size(), count);
			return;
		}
	}

	for (int32 i = 0; i < count; i++)
		saveOrRestoreMeshPair(save, mesh->_groups[i], &backup->savedMeshPointers[i], &backup->savedMeshValues[i]);
}

void ActorWalker::setClownShoes(bool enable) {
	if (_clownShoes != enable) {
		GModel *model = _animHi.model;

		model->touch();
		saveOrRestoreMeshBlock(enable, model->getMesh(_characterData->rShoeAxesMeshIndex), &_rightShoeBackup);
		model = _animHi.model;
		model->touch();
		saveOrRestoreMeshBlock(enable, model->getMesh(_characterData->lShoeAxesMeshIndex), &_leftShoeBackup);
		_clownShoes = enable;

		if (enable)
			_parent->setShoeType(Common::String("Clown"));
		else
			_parent->setShoeType(Common::String("Default"));
	}
}

void ActorWalker::applyClownShoesScale() {
	if (!_clownShoes)
		return;

	const float scale[3] = { kClownShoesScaleX, kClownShoesScaleY, kClownShoesScaleZ };

	for (int shoe = 0; shoe < 2; shoe++) {
		int meshIndex = shoe == 0 ? _characterData->rShoeAxesMeshIndex : _characterData->lShoeAxesMeshIndex;
		GModel *model = _animHi.model;

		model->touch();

		GMesh *mesh = model->getMesh(meshIndex);
		Matrix4x3 matrix = *mesh->getMatrix();
		float scaleFactors[3];
		float rotation[4];
		float translation[3];

		matrix.decompose(scaleFactors, rotation, translation);

		if (fabs(scaleFactors[0] - scale[0]) >= 0.1f || fabs(scaleFactors[1] - scale[1]) >= 0.1f || fabs(scaleFactors[2] - scale[2]) >= 0.1f) {
			translation[2] = scale[2] * _characterData->shoeThickness + translation[2];
			matrix.compose(scale, rotation, translation);
			mesh->_matrix = matrix;
			mesh->_flags |= 2;
			mesh->_totalFlags |= 2;
		}
	}
}

const char *ActorWalker::walkStateToString(int state) {
	static const char *const kNames[6] = { "kWalkStateMorphToStart", "kWalkStateTakeOff", "kWalkStateWalking", "kWalkStateStop", "kWalkStateCollision", "kWalkStateDone" };

	if (state > 5)
		return "Bogus WalkState";

	return kNames[state];
}

const char *ActorWalker::walkAnimTypeToString(int type) {
	static const char *const kNames[5] = { "kWalkAnimNone", "kWalkAnimStart", "kWalkAnimStartTurnLeft", "kWalkAnimStartTurnRight", "kWalkAnimCont" };

	if (type >= 5)
		return "Bogus anim type";

	return kNames[type];
}

void ActorWalker::dumpWalkToInfo(ReportScope *dump, const WalkToInfo *info) {
	dump->print("   Destination Pos:       (%5.1f, %5.1f, %5.1f)\n", info->destPos.x, info->destPos.y, info->destPos.z);

	if (info->destHeading == kUnsetHeading)
		dump->print("Destination Dir:       any\n");
	else
		dump->print("   Destination Dir:       %5.1f)\n", info->destHeading * kRadiansToDegrees);

	dump->print("   User walk:             %d\n", info->userWalk);
	dump->print("   Auto Script walk:      %d\n", info->autoScriptWalk);
	dump->print("   Dest must be exact:    %d\n", info->destPosMustBeExact);

	if (info->stopType == 1)
		dump->print("   Stop when we can see model(%s) at(%5.1f, %5.1f, %5.1f)\n", info->modelName, info->modelPos.x, info->modelPos.y, info->modelPos.z);
}

void ActorWalker::dump(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("Actor(%s) Pos(%5.1f, %5.1f, %5.1f) Dir(%5.1f)\n", _characterData->modelName.c_str(), _curPos.x, _curPos.y, _curPos.z, _curHeading * kRadiansToDegrees);
	scope.print("State: %s\n", walkStateToString(_curWalkState));

	if (_modelAnimFlag) {
		scope.print("Currently morphing\n");
	} else {
		int frame = 0;

		if (_curWalkAnim)
			frame = _curWalkAnim->getCurFrame();

		scope.print("Current Animation(frame): %s(%d)\n", walkAnimTypeToString(_curWalkAnimType), frame);
	}

	scope.print("Start          WalkAnim(%s)\n", _characterData->startAnim.c_str());
	scope.print("Continue       WalkAnim(%s)\n", _characterData->contAnim.c_str());
	scope.print("StartTurnLeft  WalkAnim(%s)\n", _characterData->startTurnLeftAnim.c_str());
	scope.print("StartTurnRight WalkAnim(%s)\n", _characterData->startTurnRightAnim.c_str());
	scope.print("Standing on floor type(%s)\n", _curFloorName.c_str());
	scope.print("Collision radius %5.1f\n", _collisionRadius);

	if (_curWalkState != kWalkStateDone) {
		scope.print("Currently walking:\n");
		dumpWalkToInfo(&scope, &_currWalkToInfo);
	}

	if (_havePendingWalkTo) {
		scope.print("Pending:\n");
		dumpWalkToInfo(&scope, &_pendingWalkToInfo);
	}

	if (_fidgetWaitWalkInfo.waiting) {
		scope.print("Waiting for fidgeter:\n");
		dumpWalkToInfo(&scope, &_fidgetWaitWalkInfo);
	}
}

} // End of namespace Gk3
