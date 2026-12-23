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

#ifndef GK3_GAME_ACTOR_WALKER_H
#define GK3_GAME_ACTOR_WALKER_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/matrix4x3.h"
#include "gk3/base/notify.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/game/anim_hi.h"
#include "gk3/game/avoid_list.h"
#include "gk3/game/fidget_wait_walk_info.h"
#include "gk3/game/path_walker.h"
#include "gk3/game/walk_to_info.h"
#include "gk3/graphics/mesh_backup.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Actor;
class ActorSchedule;
class CharacterData;
class ClassInfo;
class GAnim;
class GAnimEventsX;
class GMesh;
class GMeshGroup;
class GModel;
class GMorph;
class ModelObject;
class Persist;
class ReportScope;
class Trigger;

class ActorWalker : public GNotifyTarget {
public:
	enum WalkState {
		kWalkStateMorphToStart = 0,
		kWalkStateTakeOff = 1,
		kWalkStateWalking = 2,
		kWalkStateStop = 3,
		kWalkStateCollision = 4,
		kWalkStateDone = 5
	};

	enum WalkAnimType {
		kWalkAnimNone = 0,
		kWalkAnimStart = 1,
		kWalkAnimStartTurnLeft = 2,
		kWalkAnimStartTurnRight = 3,
		kWalkAnimCont = 4
	};

	ActorWalker(Actor *actor, const RefPtr<CharacterData> &characterData);
	explicit ActorWalker(int dynamicCtor);
	~ActorWalker() override;

	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ActorWalker *object, Persist *persist, int version);
	static ActorWalker *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	bool loadWalkAnimations(const char *startAnim, const char *contAnim, const char *startTurnLeftAnim, const char *startTurnRightAnim);
	bool loadWalkAnimation(int animType, const char *name);
	bool init();
	void setNotify(const Notify *notify);
	void setHandsOffNotify(const Notify *notify);
	void stopWalkAnimation();
	void finishWalkState();
	void finishWalkAndSetActorOther();
	void beginPathWalk(const WalkToInfo *info, const Common::Array<Vec2> *path, bool morph);
	void findPathUpdatingAvoidList(bool anyStartHeading, WalkToInfo *info, Common::Array<Vec2> *path);
	void updateSpecialMapPoints(const WalkToInfo *info);
	void findPath(bool anyStartHeading, WalkToInfo *info, Common::Array<Vec2> *path);
	void setCurrWalkTo(const WalkToInfo *info, const Common::Array<Vec2> *path);
	void setPendingWalkTo(const WalkToInfo *info);
	void resetTurnSpeed();
	void adjustTurnSpeed(float distance);
	void updateFloorHeight(bool clamp);
	void getShoePosition(bool right, float *destination);
	float limitTurnStep(float delta, int elapsed);
	void moveBy(const float *offset, float angle, bool floorUpdate);
	void moveModels(const float *offset, float angle);
	void moveModel(GModel *model, const float *offset, float angle);
	void advanceWalkAnimation(int elapsed);
	void update(int elapsed);
	bool skipToViewIfRequested();
	bool skipToView(bool checkVisible);
	void beginMorphToStart();
	void takeOff();
	void startWalkCycle(int frame);
	void enterStopState(bool rotate);
	bool isHeadingWithinAccuracy();
	void prepareStop();
	float distanceToPathEnd(const float *position);
	void endWalk(bool snap);
	bool isWalkAnimationDone();
	bool isAtDestModel();
	void checkStopConditions(float movedDistance);
	void updateWalkState();
	void handleCollisions();
	float getPathHeading();
	void updateHeading(int elapsed);
	void turnToward(float heading, int elapsed);
	float calcHeadingDelta(float heading);
	void completeWalk();
	void collectNearbyActors(float range, AvoidList *toAvoid, AvoidList *toCollide);
	Vec2 *getPosXZ(Vec2 *out) const;
	bool applyPlayerPriority(AvoidList *list);
	int detectActorCollisions();
	bool isActorNearPath(Actor *other);
	void enterCollisionStateUnlessDone();
	void enterCollisionState();
	void resumeAfterCollisionWait();
	bool isEnteringNewTrigger(const float *position);
	void updateTrigger(const float *position);
	void translateModelsY(float offset);
	void setModelTransforms(const Matrix4x3 *matrix);
	void resetModelTransforms();
	float calcWalkSpeed(GAnim *anim, GModel *model);
	float *calcAnimTravel(float *out, GAnim *anim, GModel *model, int frame);
	void getAnimStateAtFrame(GAnim *anim, GModel *model, int frame, float *outPosition, float *outHeading);
	void dump(const ReportScope *parent);
	void initAnimHi(GAnim *anim, AnimHi *info, bool computeHeading);
	void updateAnimHiReference(AnimHi *info);
	void updateHeadingModelAdjust(AnimHi *info);
	float getAnimHiHeading(AnimHi *info);
	float *getAnimHiReferencePoint(AnimHi *info, float *outPosition, float *outHeading);
	void getAnimHiPositionAndHeading(AnimHi *info, float *outPosition, float *outHeading);
	void findDoritoReferenceVertex(AnimHi *info);
	bool getWalkDestination(float *outPosition, float *outHeading);
	bool walkNear(const char *positionName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk, float accuracy);
	bool walkNearModel(ModelObject *model, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk, float accuracy);
	bool walkToSeeModel(ModelObject *model, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	bool walkToClearRegion(int regionId, const char *exitPosition, float destAccuracy, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	void getModelInspectInfo(ModelObject *model, float *outCenter, float *outRadius, float *outHeading);
	bool movePointAlongHeadingToWalkable(float *position, float distance, float heading);
	bool faceModel(ModelObject *model, const Notify *notify, int startIdle);
	bool walkToAnim(const char *animName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	bool walkToPosition(const char *positionName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	bool walkToRegion(const char *regionName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	bool walkToPoint(const float *position, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	bool walkToPointWithHeading(const float *position, float heading, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	bool userWalkTo(const Vec3 *position);
	void finishWalkAndGotoDefaultPose();
	void stopWalk(const Notify *notify);
	void updatePositionFromAnimHi();
	void skipToViewIfWalking();
	void gotoDefaultPose();
	void restartCurrentWalk();
	void setSavedPosition(bool save);
	void restoreSavedPosition();
	void setPositionAndHeading(const float *position, float heading);
	void setPositionAndHeading(const Vec3 &position, float heading);
	GAnim *getEgoAnimation();
	void setInterpolationEnabled(bool enabled);
	float *getCurrentAnimReferencePoint(float *outPosition, float *outHeading);
	bool isPositionVisible(const float *position);
	void setDestHeading(float heading);
	bool walk(WalkToInfo *info, const Notify *notify);
	void startWalkRequest(const WalkToInfo *info, bool morph);
	void startWalk(const WalkToInfo *info, bool morph);
	void onPathNotFound(const WalkToInfo *info);
	void snapToDestination(const WalkToInfo *info);
	const char *getFloorName();
	void setFloorClamp(uint32 floorClamp) { _floorClamp = floorClamp; }
	void playWalkAnim(int animType, int frame, bool morph);
	void setClownShoes(bool enable);
	void applyClownShoesScale();
	bool findFloor(const float *position, const char *filter, float *outPoint, Common::String *outName);

	static bool validateReferencePoint(GModel *model, int mesh, int group, int vertex, const char *description);
	static bool hasValidSceneData();
	static bool isPositionWalkable(const float *position);
	static bool isAngleNearZero(float angle);
	static float calcCollisionRadius(GModel *model);
	static void rebuildAnimHiModelList(GAnim *anim, AnimHi *info);
	static void createWalkerCopies(GAnim *anim, AnimHi *info);
	static bool appendAnimModel(GAnimEventsX *event, void *list);
	static float getHeadingFromTransform(const Matrix4x3 *transform);
	static void saveOrRestoreMeshBlock(bool save, GMesh *mesh, MeshBackup *backup);
	static void saveOrRestoreMeshPair(bool save, GMeshGroup *group, void **savedTexture, uint32 *savedColor);
	static const char *walkStateToString(int state);
	static const char *walkAnimTypeToString(int type);
	static void dumpWalkToInfo(ReportScope *dump, const WalkToInfo *info);

	Actor *getParent() const { return _parent; }
	const RefPtr<CharacterData> &getCharacterData() const { return _characterData; }
	AnimHi *getAnimHi() { return &_animHi; }
	int getCurWalkState() const { return _curWalkState; }
	int getCurWalkAnimType() const { return _curWalkAnimType; }
	float getCollisionRadius() const { return _collisionRadius; }
	float getCurHeading() const { return _curHeading; }
	float getHeading() const { return _curHeading; }
	const Vec3 *getCurPos() const { return &_curPos; }
	const Vec3 &getPosition() const { return _curPos; }
	const WalkToInfo *getCurrWalkToInfo() const { return &_currWalkToInfo; }
	bool isUsingBoundary() const { return _useBoundary; }
	void setUseBoundary(bool useBoundary) { _useBoundary = useBoundary; }

private:
	void initFields();

	bool _clownShoes;
	MeshBackup _rightShoeBackup;
	MeshBackup _leftShoeBackup;
	RefPtr<CharacterData> _characterData;
	Actor *_parent;
	AnimHi _animHi;
	GAnim *_anims[5];
	Vec3 _curPos;
	float _curHeading;
	Vec3 _lastFloorPos;
	Vec3 _savedPos;
	float _savedHeading;
	int _curWalkAnimType;
	int _curWalkState;
	GAnim *_curWalkAnim;
	GMorph *_modelAnim;
	bool _modelAnimFlag;
	Common::Array<Vec3> _startOriginPositions;
	Common::Array<Vec3> _contOriginPositions;
	float _defaultTurnSpeed;
	float _turnSpeed;
	float _headingAtAnimStart;
	float _headingAdjustedSinceAnimStart;
	float _collisionRadius;
	bool _useBoundary;
	ActorSchedule *_scheduleResume;
	bool _stateStopRotate;
	uint32 _stateCollisionPausedTime;
	AvoidList *_walkerAvoidList;
	PathWalker _pathWalker;
	uint32 _lastUpdateWalkTime;
	Common::List<Vec3> _specialMapPoints;
	char _walkErrorInfo[100];
	Notify _notify;
	int _handsOffTicket[2];
	WalkToInfo _currWalkToInfo;
	WalkToInfo _pendingWalkToInfo;
	bool _havePendingWalkTo;
	uint32 _floorClamp;
	Common::String _curFloorName;
	FidgetWaitWalkInfo _fidgetWaitWalkInfo;
	Trigger *_lastTrigger;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_WALKER_H
