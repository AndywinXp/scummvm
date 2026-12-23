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
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_lookit.h"
#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_spec.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/character_data.h"
#include "gk3/game/face_data.h"
#include "gk3/game/head_turn.h"
#include "gk3/game/model_object.h"
#include "gk3/game/position.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_model.h"
#include "gk3/interface/app.h"
#include "gk3/interface/game_layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

const float Actor::kCameraAngleDegrees = 90.0f;

Actor::Actor(const ActorSpec *spec) : AnimProp(&static_cast<const ModelSpec &>(spec->toModelSpec()), 0, true), _fidgetMgr(nullptr), _walkerMgr(nullptr), _state(0), _nextState(0), _lastUpdateTime(0), _head(nullptr), _face(nullptr), _lookit(nullptr) {
	ClassInfo::registerObject("Actor", this);

	_initIdleFidget = spec->idleAnim;
	_initTalkFidget = spec->talkAnim;
	_initListenFidget = spec->listenAnim;
}

Actor::Actor(int dynamicCtor) : AnimProp(dynamicCtor), _fidgetMgr(nullptr), _walkerMgr(nullptr), _state(0), _nextState(0), _lastUpdateTime(0), _head(nullptr), _face(nullptr), _lookit(nullptr) {
	ClassInfo::registerObject("Actor", this);
}

Actor::~Actor() {
	ClassInfo::unregisterObject("Actor", this);

	stopAllActivity();

	delete _head;
	_head = nullptr;
	delete _face;
	_face = nullptr;
	delete _lookit;
	_lookit = nullptr;
	delete _walkerMgr;
	_walkerMgr = nullptr;
	delete _fidgetMgr;
	_fidgetMgr = nullptr;
}

void *Actor::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Actor", kInstanceKindHeap);
}

ClassInfo *Actor::initClassInfo() {
	static const char *const parents[] = {"AnimProp"};

	return new ClassInfo("Actor", 4, 216, 501, reinterpret_cast<CreateInstanceFunction>(&Actor::createInstance), reinterpret_cast<PersistCallbackFunction>(&Actor::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&Actor::serializeStatics), 1, parents);
}

Actor *Actor::createInstance() {
	return new Actor(0);
}

void Actor::serializeStatics(Persist *persist) {
	const float defaultZeroFloat = 0.0f;

	Persist::persistValue(persist, "footMinDist", g_engine->getActorFootMinDist(), &defaultZeroFloat);
	Persist::persistValue(persist, "footMaxDist", g_engine->getActorFootMaxDist(), &defaultZeroFloat);
}

void Actor::serializeFieldsCallback(Actor *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Actor::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	void *const defaultModelRefNone = nullptr;
	void *model = nullptr;
	Vec3 eyePos;
	float heading = 0.0f;

	persist->persistInstanceReference("mpFidgetMgr", (void **)&_fidgetMgr, ClassInfo::findByName("ActorFidget"));
	persist->persistInstanceReference("mpWalkerMgr", (void **)&_walkerMgr, ClassInfo::findByName("ActorWalker"));
	Persist::persistString(persist, "mInitIdleFidget", &_initIdleFidget);
	Persist::persistString(persist, "mInitTalkFidget", &_initTalkFidget);
	Persist::persistString(persist, "mInitListenFidget", &_initListenFidget);
	Persist::persistValue(persist, "mState", &_state, &defaultZeroInt);
	Persist::persistValue(persist, "mNextState", &_nextState, &defaultZeroInt);
	Persist::persistValue(persist, "mLastUpdateTime", &_lastUpdateTime, &defaultZeroInt);
	Persist::persistString(persist, "mClothesAnm", &_clothesAnm);
	Persist::persistString(persist, "mShoeType", &_shoeType);

	if (persist->isSaving()) {
		model = _walkerMgr->getAnimHi()->model;
		getEyePos(&eyePos);
		heading = _walkerMgr->getCurHeading();
	}

	persist->persistModelRefText("initModel", &model, &defaultModelRefNone);
	Persist::persistVec3(persist, "initEyePos", &eyePos);
	Persist::persistValue(persist, "initHeading", &heading);

	if (!persist->isSaving()) {
		_characterData = g_engine->getApp()->getStageMgr()->findCharacter(getName());
		_faceData = g_engine->getApp()->getStageMgr()->findFace(getName());
		createFace();
		createHead((GModel *)model, &eyePos.x, heading);
		createLookit();
	}
}

void Actor::setShoeType(const Common::String &shoeType) {
	if (shoeType.equalsIgnoreCase("Default"))
		_shoeType = _characterData->shoeType;
	else
		_shoeType = shoeType;
}

void Actor::init() {
	loadCharacterData(getName());
	_state = 3;
	_nextState = 3;
	_lastUpdateTime = g_engine->getSceneLayer()->getTime();
	_shoeType = _characterData->shoeType;
	delete _walkerMgr;
	_walkerMgr = new ActorWalker(this, _characterData);
	_walkerMgr->init();
	createFace();

	float heading = _walkerMgr->getCurHeading();
	GModel *model = _walkerMgr->getAnimHi()->model;
	Vec3 eyePos;

	getEyePos(&eyePos);
	createHead(model, &eyePos.x, heading);
	createLookit();
	delete _fidgetMgr;
	_fidgetMgr = new ActorFidget(_initIdleFidget.c_str(), _initTalkFidget.c_str(), _initListenFidget.c_str(), this);
}

void Actor::loadCharacterData(const char *name) {
	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();

	_characterData = stageMgr->findCharacter(name);
	_faceData = stageMgr->findFace(name);

	if (_characterData.get()) {
		Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator found = _characterData->clothes.find(Common::String("default"));
		if (found != _characterData->clothes.end())
			_clothesAnm = found->second;

		int currentTime = stageMgr->getCurrentTime();
		for (int i = 0; i <= currentTime; i++) {
			Common::String key = Common::String("Clothes") + Gk3Engine::timeblockToCode(i);

			found = _characterData->clothes.find(key);
			if (found != _characterData->clothes.end())
				_clothesAnm = found->second;
		}
	} else {
		error("Couldn't find %s in characters.txt", name);
	}
}

int Actor::createFace() {
	if (_faceData.get()) {
		delete _face;
		_face = new ActorFace();
		if (!_face->attach(this, _faceData)) {
			delete _face;
			_face = nullptr;

			if (Gk3Engine::isDeveloperMode())
				warning("Error: there was a problem creating the face for actor '%s'\n", getName());
		}
	}

	return 0;
}

int Actor::createHead(GModel *model, const float *eyePos, float heading) {
	if (_characterData->headMeshIndex != -1) {
		Vec3 headOffset = Vec3::zero;
		float scale = 5.0f;

		if (_faceData.get()) {
			headOffset = _faceData->eyes.headCenterOffset;
			scale = _faceData->eyes.headRadius;
		}

		delete _head;
		_head = new HeadTurn();
		if (_head->init(model, _characterData, &headOffset, scale)) {
			_head->setEyePosAndHeading(eyePos, heading);
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: unable to initialize head for actor '%s'\n", getName());

			delete _head;
			_head = nullptr;
		}
	}

	return 0;
}

int Actor::createLookit() {
	if (isFaceAttached() || _head) {
		delete _lookit;
		_lookit = new ActorLookit();
		_lookit->setActor(this);
	}

	return 0;
}

void Actor::toHeadAndBodySpace(float *headSpace, float *bodySpace) {
	float heading = _walkerMgr->getCurHeading();
	Vec3 headPosition;
	float yaw;
	float pitch;

	if (!_head || !getHeadTurnAngles(&headPosition.x, &yaw, &pitch)) {
		headPosition = *_walkerMgr->getCurPos();
		yaw = heading;
		headPosition.y = (_characterData->walkerHeight - 5.0f) + headPosition.y;
		pitch = 0.0f;
	} else {
		GModel *model = g_engine->getModel(getHandle());
		if (memcmp(model->getTransformPtr(-1), &Matrix4x3::identity, sizeof(Matrix4x3))) {
			headPosition.x = headPosition.x + _walkerMgr->getCurPos()->x;
			headPosition.y = headPosition.y + _walkerMgr->getCurPos()->y;
			headPosition.z = headPosition.z + _walkerMgr->getCurPos()->z;
		}

		yaw = yaw + heading;
	}

	if (bodySpace) {
		bodySpace[0] = headSpace[0];
		bodySpace[1] = headSpace[1];
		bodySpace[2] = headSpace[2];
	}

	Matrix4x3 matrix = Matrix4x3::identity;
	Vector3 head(headPosition.x, headPosition.y, headPosition.z);
	float negated[3];

	matrix.translateBy(head.negated(negated));
	matrix.rotateY(-yaw);
	matrix.rotateX(pitch);

	if (isFaceAttached()) {
		Vector3 offset(_faceData->eyes.headCenterOffset.x, _faceData->eyes.headCenterOffset.y, _faceData->eyes.headCenterOffset.z);

		matrix.translateBy(offset.negated(negated));
	}

	matrix.transformPoints(headSpace, headSpace, 1, 12);

	if (bodySpace) {
		matrix = Matrix4x3::identity;
		matrix.translateBy(head.negated(negated));
		matrix.rotateY(-heading);

		if (isFaceAttached()) {
			Vector3 offset(_faceData->eyes.headCenterOffset.x, _faceData->eyes.headCenterOffset.y, _faceData->eyes.headCenterOffset.z);

			matrix.translateBy(offset.negated(negated));
		}

		matrix.transformPoints(bodySpace, bodySpace, 1, 12);
	}
}

bool Actor::isFaceAttached() {
	return _face && _face->isAttached();
}

void Actor::turnHead(int horizontal, int vertical, int duration) {
	if (_head)
		_head->turn(horizontal, vertical, duration, 1, nullptr);
}

bool Actor::isHeadTurning() {
	return _head && _head->isTurning();
}

void Actor::disableHeadTurn() {
	if (_head)
		_head->disable();
}

void Actor::enableHeadTurn() {
	if (_head)
		_head->enable();
}

Vec3 *Actor::getEyePos(Vec3 *out) {
	float base[3];

	getEyeBasePos(base);
	out->x = base[0];
	out->z = base[2];
	out->y = base[1] + 3.0f;
	return out;
}

float *Actor::getEyeBasePos(float *out) {
	const Vec3 *position = _walkerMgr->getCurPos();

	out[0] = position->x;
	out[2] = position->z;
	out[1] = _characterData->walkerHeight - 6.0f + position->y;
	return out;
}

bool Actor::getHeadTurnAngles(float *headPosition, float *yaw, float *pitch) {
	float headPositionSink[3];
	float yawSink;
	float pitchSink;

	if (!headPosition)
		headPosition = headPositionSink;

	if (!yaw)
		yaw = &yawSink;

	if (!pitch)
		pitch = &pitchSink;

	if (!_head)
		return false;

	_head->getCurrentTurn((Vec3 *)headPosition, yaw, pitch);
	return true;
}

void Actor::updateHeadTurn(int time) {
	if (_head) {
		float heading = _walkerMgr->getCurHeading();
		Vec3 eyePos;

		getEyePos(&eyePos);
		_head->setEyePosAndHeading(&eyePos.x, heading);
		_head->update(time);
		_head->finishUpdate();
	}
}

int Actor::update(int now) {
	int elapsed = now - _lastUpdateTime;

	_walkerMgr->update(elapsed);

	if (isVisible()) {
		updateHeadTurn(elapsed);

		if (isFaceAttached())
			_face->updateTime(now);

		if (_lookit)
			_lookit->updateTime(now);
	}

	_lastUpdateTime = now;
	return 0;
}

void Actor::refreshFaceTexture() {
	if (isVisible() && isFaceAttached())
		_face->refreshTexture();
}

void Actor::callToAttention(const Notify *notify) {
	callToAttention(notify, true, false);
}

void Actor::callToAttention(const Notify *notify, bool allowCleanupWalk, bool fromDialogue) {
	Notify param(notify);

	if (_state != 3) {
		if (_fidgetMgr->getAttSentCount()) {
			if (Gk3Engine::isDeveloperMode()) {
				if (fromDialogue)
					warning("Actor %s was called to Attention from dialogue manager when they were already in the process of cleaning up. Explicitly wait StopFidget before SetConversation or StartDialogue.", getName());
				else
					warning("Actor %s was called to Attention when they were already in the process of cleaning up. Explicitly wait StopFidget before SetConversation or StartDialogue.", getName());
			}
		} else {
			bool finished = false;

			if (_state == 1) {
				AutoScript *idleScript = _fidgetMgr->getIdleScript();
				if (!idleScript || !idleScript->isComplexScript()) {
					Notify moved(&param);

					_walkerMgr->stopWalk(&moved);
					_state = 3;
					finished = true;
				} else {
					Notify empty;

					_walkerMgr->stopWalk(&empty);
					_state = 0;

					Notify moved(&param);

					_fidgetMgr->callToAttention(&moved, fromDialogue);
				}
			}

			if (!finished) {
				Notify moved(&param);

				if (_state == 2 && !_fidgetMgr->hasCleanupEndAnim(fromDialogue) && allowCleanupWalk)
					_fidgetMgr->walkToCleanupPosition(&moved, fromDialogue);
				else
					_fidgetMgr->attention(&moved, allowCleanupWalk, fromDialogue, 0);
			}
		}
	}

	param.postAndAssign(nullptr);
}

void Actor::lookAt(int eyesMode, int headMode, int bodyMode, const RefPtr<LookTarget> &target, int duration, int priority) {
	if (_lookit)
		_lookit->lookAt(eyesMode, headMode, bodyMode, target, duration, priority);
}

void Actor::cancelLookit() {
	if (_lookit)
		_lookit->cancelLookAt();
}

void Actor::getSoundParams(float *position, float *heading, float *minDistance, float *maxDistance) {
	float base[3];

	getEyeBasePos(base);
	position[0] = base[0];
	position[1] = base[1];
	position[2] = base[2];
	*heading = _walkerMgr->getCurHeading();

	float minimum = _characterData->soundMinDistance;
	float maximum = _characterData->soundMaxDistance;

	if (minimum != 1000000000.0f)
		*minDistance = minimum;

	if (maximum != 1000000000.0f)
		*maxDistance = maximum;
}

int Actor::facePosition(const char *label) {
	Position *position = g_engine->getCurrentScene()->findPosition(label);
	if (position) {
		Vector3 current(_walkerMgr->getCurPos()->x, _walkerMgr->getCurPos()->y, _walkerMgr->getCurPos()->z);

		_walkerMgr->setDestHeading(current.headingTo(&position->getPosition().x));
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Position label %s not found in a FacePosition call.", label);
	}

	return 0;
}

void Actor::stopAllActivity() {
	if (_walkerMgr)
		_walkerMgr->finishWalkAndGotoDefaultPose();

	if (_fidgetMgr)
		_fidgetMgr->abortFidget();

	if (isFaceAttached())
		_face->detach();
}

int Actor::getFidgetState() {
	return _fidgetMgr->getFidgetState();
}

void Actor::setFidget(const char *name, int type, const Notify *notify) {
	_fidgetMgr->setFidget(name, type, notify);
}

void Actor::clearFidget(uint32 type, const Notify *notify) {
	_fidgetMgr->clearFidget(type, notify);
}

void Actor::stopFidget(bool deleteScript, bool requestFinish, const Notify *notify) {
	_fidgetMgr->stopFidget(deleteScript, requestFinish, notify);
}

void Actor::startFidget(int type, const Notify *notify) {
	_fidgetMgr->startFidget(type, notify);
}

void Actor::pauseFidget() {
	AutoScript *idleScript = _fidgetMgr->getIdleScript();

	idleScript->_finishing = false;
	idleScript->_stopRequested = true;

	if (idleScript->_curAnim) {
		g_engine->getApp()->getAnimator()->stopAnim(idleScript->_curAnim, 0xFFFF, 0);
		idleScript->_curAnim = 0;
	}

	idleScript->CScript::pause();
}

void Actor::resumeFidget() {
	AutoScript *idleScript = _fidgetMgr->getIdleScript();

	idleScript->_stopRequested = false;
	idleScript->_finishing = false;
	idleScript->CScript::resume();
}

void Actor::queueFidget(int type) {
	_fidgetMgr->queueFidget(type);
}

bool Actor::startQueuedFidget() {
	return _fidgetMgr->startQueuedFidget();
}

int Actor::playFootstepSound() {
	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();
	Common::String floorName = _walkerMgr->getFloorName();
	const char *floorType = stageMgr->getFloorMap()->getFloorType(floorName.c_str());
	const Common::String &soundName = stageMgr->getFootsteps()->getSoundName(_shoeType, Common::String(floorType));
	return g_engine->getSoundMgr()->playSound3D(1, soundName.c_str(), 100.0f, false, 10, _walkerMgr->getCurPos(), *g_engine->getActorFootMinDist(), *g_engine->getActorFootMaxDist(), nullptr);
}

int Actor::playFootscuffSound() {
	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();
	Common::String floorName = _walkerMgr->getFloorName();
	const char *floorType = stageMgr->getFloorMap()->getFloorType(floorName.c_str());
	const Common::String &soundName = stageMgr->getFootscuffs()->getSoundName(_shoeType, Common::String(floorType));
	return g_engine->getSoundMgr()->playSound3D(1, soundName.c_str(), 100.0f, false, 10, _walkerMgr->getCurPos(), *g_engine->getActorFootMinDist(), *g_engine->getActorFootMaxDist(), nullptr);
}

void Actor::startClothesAnim() {
	if (!_clothesAnm.empty()) {
		Notify empty;

		g_engine->getApp()->getAnimator()->startAnimByName(_clothesAnm.c_str(), false, &empty, false, false, false);
	}
}

bool Actor::inView(int noun, float maxAngle, float maxDistance) {
	const float eyeHeight[3] = { 0.0f, 69.0f, 0.0f };
	float eye[3];

	Vector3::add(eye, &_walkerMgr->getCurPos()->x, eyeHeight);

	if (!noun) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted an InView in with Noun unknown or not in the current scene.\n");

		return false;
	}

	float targetPoint[3];
	Actor *other = g_engine->getApp()->getAnimator()->findActorById(noun);
	if (other) {
		Vector3::add(targetPoint, &other->getWalkerMgr()->getCurPos()->x, eyeHeight);
	} else {
		ModelObject *model = g_engine->getCurrentScene()->getSceneData()->getModelFromNoun(noun);
		if (!model) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted an InView in with Noun unknown or not in the current scene.\n");

			return false;
		}

		BoundingBox sceneBounds;
		BoundingBox *bounds;

		if (model->getType() == 4)
			bounds = g_engine->getSceneModelBounds(&sceneBounds, g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), model->getName());
		else
			bounds = g_engine->getModelBoundingBox(model->getHandle());

		Vector3 pair[2];

		pair[0].x = bounds->min.x;
		pair[0].y = bounds->min.y;
		pair[0].z = bounds->min.z;
		pair[1].x = bounds->max.x;
		pair[1].y = bounds->max.y;
		pair[1].z = bounds->max.z;
		pair[0].midpointOfPair(targetPoint);
	}

	float difference[3];

	Vector3::subtract(difference, eye, targetPoint);

	Vector3 differenceVector(difference[0], difference[1], difference[2]);
	if (maxDistance > fabs(differenceVector.length())) {
		Vector3 direction(difference[0], difference[1], difference[2]);

		direction.normalize();

		float heading = _walkerMgr->getCurHeading();
		float forwardZ = (float)-cos(heading);
		float forwardX = (float)-sin(heading);
		double dot = direction.z * forwardZ + forwardX * direction.x;
		if (cos(maxAngle) <= dot)
			return true;
	}

	return false;
}

void Actor::dumpWalker(const ReportScope *parent) {
	_walkerMgr->dump(parent);
}

bool Actor::walkToPosition(const Vec3 *position, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkToPoint(&position->x, &moved, startIdle, skipToView, autoScriptWalk);

	param.postAndAssign(nullptr);
	return result;
}

bool Actor::walkToPointWithHeading(const float *position, float heading, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkToPointWithHeading(position, heading, &moved, startIdle, skipToView, autoScriptWalk);

	param.postAndAssign(nullptr);
	return result;
}

bool Actor::walkToClearRegion(int regionId, const char *exitPosition, float destAccuracy, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkToClearRegion(regionId, exitPosition, destAccuracy, &moved, startIdle, skipToView, autoScriptWalk);

	param.postAndAssign(nullptr);
	return result;
}

void Actor::stopWalkingWithNotify(const Notify *notify) {
	Notify param(notify);
	Notify moved(&param);

	_walkerMgr->stopWalk(&moved);
	param.postAndAssign(nullptr);
}

float *Actor::getWalkerPosXZ(float *out) {
	out[0] = _walkerMgr->getCurPos()->x;
	out[1] = _walkerMgr->getCurPos()->z;
	return out;
}

Vec2 *Actor::getWalkerPosXZ(Vec2 *out) {
	out->x = _walkerMgr->getCurPos()->x;
	out->y = _walkerMgr->getCurPos()->z;
	return out;
}

void Actor::gotoDefaultPose() {
	if (_state == 3)
		_walkerMgr->gotoDefaultPose();
	else if (Gk3Engine::isDeveloperMode())
		warning("GotoDefaultPose() while actor busy.\n");
}

void Actor::clearMood() {
	if (isFaceAttached())
		_face->setMood(nullptr);
}

bool Actor::approachWalkTo(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkToPosition(name, &moved, startIdle, skipToView, autoScriptWalk);

	param.postAndAssign(nullptr);
	return result;
}

bool Actor::approachRegion(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkToRegion(name, &moved, startIdle, skipToView, autoScriptWalk);

	param.postAndAssign(nullptr);
	return result;
}

bool Actor::approachAnim(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkToAnim(name, &moved, startIdle, skipToView, autoScriptWalk);

	param.postAndAssign(nullptr);
	return result;
}

bool Actor::approachNear(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkNear(name, &moved, startIdle, skipToView, autoScriptWalk, 36.0f);

	param.postAndAssign(nullptr);
	return result;
}

bool Actor::approachNearModel(ModelObject *model, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkNearModel(model, &moved, startIdle, skipToView, autoScriptWalk, -1.5f);

	param.postAndAssign(nullptr);
	return result;
}

void Actor::approachTurnToModel(ModelObject *model, const Notify *notify, bool startIdle) {
	Notify param(notify);
	Notify moved(&param);

	_walkerMgr->faceModel(model, &moved, startIdle);
	param.postAndAssign(nullptr);
}

bool Actor::approachWalkToSee(ModelObject *model, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk) {
	Notify param(notify);
	Notify moved(&param);
	bool result = _walkerMgr->walkToSeeModel(model, &moved, startIdle, skipToView, autoScriptWalk);

	param.postAndAssign(nullptr);
	return result;
}

void Actor::fillInspectCameraAngle(CameraAngle *angle) {
	float position[3];

	_inspectCamera.getPosition(position);

	Vector3 positionVector(position[0], position[1], position[2]);
	if (!positionVector.approxEquals(&Vec3::huge.x)) {
		CameraAngle copy(_inspectCamera);

		angle->copySpecFrom(&copy);
		return;
	}

	BoundingBox *bounds = g_engine->getModelBoundingBox(getHandle());
	Vector3 pair[2];

	pair[0].x = bounds->min.x;
	pair[0].y = bounds->min.y;
	pair[0].z = bounds->min.z;
	pair[1].x = bounds->max.x;
	pair[1].y = bounds->max.y;
	pair[1].z = bounds->max.z;

	float center[3];
	float span[3];

	pair[0].midpointOfPair(center);
	pair[0].spanOfPair(span);

	Vector3 spanVector(span[0], span[1], span[2]);
	float radius = (float)(spanVector.length() * 0.5);

	center[1] = _characterData->walkerHeight * 0.25f + center[1];

	if (radius >= 25.0f) {
		if (radius > 200.0f)
			radius = 200.0f;
	} else {
		radius = 25.0f;
	}

	const Vec3 *cameraPosition = g_engine->getCameraPosition();
	float target[3];
	float toCenter[3];

	target[0] = cameraPosition->x;
	target[1] = cameraPosition->y;
	target[2] = cameraPosition->z;
	Vector3::subtract(toCenter, center, target);

	Vector3 direction(toCenter[0], toCenter[1], toCenter[2]);

	direction.normalize();

	Actor *named = g_engine->getApp()->getAnimator()->findActorByName(getName());
	float baseAngle = (float)(named->getWalkerMgr()->getCurHeading() + 3.3161256);

	angle->spec.target.x = center[0];
	angle->spec.target.y = center[1];
	angle->spec.target.z = center[2];
	angle->spec.distance = radius;
	angle->spec.horizAngle = baseAngle;
	angle->spec.vertAngle = 0.08726646f;
	angle->notifyObservers();
	angle->spec.getPosition(target);
	angle->spec.target.x = target[0];
	angle->spec.target.y = target[1];
	angle->spec.target.z = target[2];
	angle->spec.distance = 1.0f;
	angle->notifyObservers();

	Camera *camera = g_engine->getApp()->getCamera();
	if (camera->getUseBoundaries()) {
		int attempt = 1;
		float offset = 0.0f;

		while (true) {
			float candidate[3];

			angle->spec.getPosition(candidate);

			if (camera->isPathInBounds(candidate))
				return;

			if (attempt == 4)
				offset = 0.0f;
			else if ((attempt & 1) != 0)
				offset = kCameraAngleDegrees * 0.017453292f + offset;

			angle->spec.target.x = center[0];
			angle->spec.target.y = center[1];
			angle->spec.target.z = center[2];
			angle->spec.distance = radius;
			angle->spec.horizAngle = offset + baseAngle;
			angle->spec.getPosition(target);
			angle->setTarget(target, false);
			angle->setDistance(1.0f, false);
			angle->notifyObservers();

			int previous = attempt++;

			offset = offset * -1.0f;

			if (previous >= 4)
				return;
		}
	}
}

bool StdDequeCompare<Actor *>::same(Actor *const &first, Actor *const &second) {
	return first->hasSameName(second);
}

ActorSpec::ActorSpec() {
	noun = 0;
	hidden = false;
	ego = false;
	fixedLight = false;
	fullLight = Vec3::huge;
	ambientRange = -1.0f;
	swAmbientRange = -1.0f;
	shadow = true;
}

bool ActorSpec::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "model", &model);

	if (!persist->persistNounText("noun", &noun, &defaultNoun))
		result = false;

	if (!Persist::persistString(persist, "posLabel", &posLabel))
		result = false;

	if (!Persist::persistString(persist, "idle", &idleAnim))
		result = false;

	if (!Persist::persistString(persist, "talk", &talkAnim))
		result = false;

	if (!Persist::persistString(persist, "listen", &listenAnim))
		result = false;

	if (!Persist::persistBool(persist, "hidden", &hidden))
		result = false;

	if (!Persist::persistBool(persist, "ego", &ego, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "fixedLight", &fixedLight, &defaultFalse))
		result = false;

	if (!Persist::persistVec3(persist, "fullLight", &fullLight, &Vec3::zero))
		result = false;

	if (!Persist::persistValue(persist, "ambientRange", &ambientRange, &defaultZeroFloat))
		result = false;

	if (!Persist::persistValue(persist, "swAmbientRange", &swAmbientRange, &defaultZeroFloat))
		result = false;

	if (!Persist::persistBool(persist, "shadow", &shadow, &defaultFalse))
		result = false;

	if (!Persist::persistString(persist, "shadowTexture", &shadowTexture))
		result = false;

	if (!Persist::persistString(persist, "initAnim", &initAnim))
		result = false;

	persist->endObject();
	return result;
}

ModelSpec ActorSpec::toModelSpec() const {
	ModelSpec result;

	result.model = model;
	result.noun = noun;
	result.verb = 345;
	result.type = !ego;
	result.hidden = hidden;
	result.fixedLight = fixedLight;
	result.fullLight = fullLight;
	result.ambientRange = ambientRange;
	result.swAmbientRange = swAmbientRange;
	result.shadow = shadow;
	result.shadowTexture = shadowTexture;
	result.initAnim = initAnim;
	result.gasFile.clear();
	return result;
}

bool ActorSpec::preload() {
	if (!model.empty())
		g_engine->findOrCreateModelHandle(model.c_str(), -1, 1);

	if (!idleAnim.empty())
		g_engine->preloadGenericsFile(idleAnim.c_str(), "");

	if (!talkAnim.empty())
		g_engine->preloadGenericsFile(talkAnim.c_str(), "");

	if (!listenAnim.empty())
		g_engine->preloadGenericsFile(listenAnim.c_str(), "");

	if (!shadowTexture.empty())
		g_engine->loadTexture(shadowTexture.c_str(), 1, 1, 2);

	if (!initAnim.empty())
		g_engine->loadAnimHandle(initAnim.c_str(), -1, 1);

	return true;
}

bool ActorSpec::operator==(const ActorSpec &other) const {
	return model.compareToIgnoreCase(other.model) == 0;
}

Common::String ActorSpec::describe() const {
	return Common::String::format("ActorSpec %s (%s)", model.c_str(), Gk3Engine::nounToString(noun).c_str());
}

ActorSchedule::ActorSchedule(ActorWalker *walker, int period) : Timer(), _walker(walker) {
	ClassInfo::registerObject("ActorSchedule", this);

	_period = period;
	setParentToDefaultTimeSource();
	start();
}

ActorSchedule::ActorSchedule(int dynamicCtor) : Timer(dynamicCtor), _walker(nullptr) {
	ClassInfo::registerObject("ActorSchedule", this);
}

ActorSchedule::~ActorSchedule() {
	ClassInfo::unregisterObject("ActorSchedule", this);
}

void *ActorSchedule::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActorSchedule", kInstanceKindHeap);
}

ClassInfo *ActorSchedule::initClassInfo() {
	static const char *const parents[] = {"Timer"};

	return new ClassInfo("ActorSchedule", 1, 56, 500, reinterpret_cast<CreateInstanceFunction>(&ActorSchedule::createInstance), reinterpret_cast<PersistCallbackFunction>(&ActorSchedule::serializeFieldsCallback), nullptr, 1, parents);
}

ActorSchedule *ActorSchedule::createInstance() {
	return new ActorSchedule(0);
}

void ActorSchedule::serializeFieldsCallback(ActorSchedule *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ActorSchedule::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mWalker", (void **)&_walker, ClassInfo::findByName("ActorWalker"));
}

void ActorSchedule::onExpired(uint32 nextUpdate, uint32 now) {
	_walker->resumeAfterCollisionWait();
}

} // End of namespace Gk3
