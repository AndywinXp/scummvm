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

#ifndef GK3_GAME_HEAD_TURN_H
#define GK3_GAME_HEAD_TURN_H

#include "common/scummsys.h"

#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/actor_face_events.h"
#include "gk3/game/character_data.h"
#include "gk3/game/event_queue.h"
#include "gk3/game/model_object.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Actor;
class ActorFace;
class AnimBlend;
class ClassInfo;
class GModel;
class LookTarget;

class HeadTurn : public EventQueue {
public:
	HeadTurn();
	~HeadTurn() override;

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static void assignAnimBlend(AnimBlend **slot, AnimBlend *blend);

	bool init(GModel *model, const RefPtr<CharacterData> &character, const Vec3 *headOffset, float scale);
	void clear() override;
	Vec2 *computeLookAngles(Vec2 *out, const float *target);
	bool checkLookLimits(const Vec2 *delta, const Vec4 *limits, Vec2 *outOvershoot);
	void setLookAtTarget(const RefPtr<LookTarget> &target, const Notify *notify);
	void setPendingNotify(const Notify *notify);
	void turn(int32 horizontalPercent, int32 verticalPercent, int32 duration, int priority, const Notify *notify);
	void clearTarget(const Notify *notify);
	void setAnglesAndQueueIdle(const Vec2 *angles, int priority, int deadline, const Notify *notify);
	void turnByOffset(const Vec2 *delta, int priority, int deadline, const Notify *notify);
	void lookAtAngles(const Vec2 *angles, bool lowPriority, int priority, bool noHorizontalLimit);
	void stopLookAt();

	void onNotifyTarget(int code) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void update(int32 elapsed);
	void finishUpdate();
	void setHorizontalFrames(int32 frames);
	void setVerticalFrames(int32 frames);
	void setTargetAngles(const Vec2 *angles, const Notify *notify);
	void applyTarget();
	void setEyePosAndHeading(const float *eyePos, float heading);
	void getHeadPosition(Vec3 *out);
	void getCurrentTurn(Vec3 *headPosition, float *yaw, float *pitch);
	int32 horizontalFramesNegative(float angle);
	int32 horizontalFramesPositive(float angle);
	int32 verticalFramesNegative(float angle);
	int32 verticalFramesPositive(float angle);
	void disable();
	void enable();

	float getAngleHoriz() const { return _angleHoriz; }
	float getAngleVert() const { return _angleVert; }
	const Vec4 *getTurnLimits() const { return &_turnLimits; }
	const Vec4 *getLookLimits() const { return &_lookLimits; }
	bool isTurning() const { return _curAnimHoriz || _curAnimVert; }

private:
	AnimBlend *_animHorizNeg;
	AnimBlend *_animHorizPos;
	AnimBlend *_animVertNeg;
	AnimBlend *_animVertPos;
	AnimBlend *_curAnimHoriz;
	AnimBlend *_curAnimVert;
	float _angleHoriz;
	float _angleVert;
	bool _dirty;
	bool _disabled;
	ModelTransformList _nodeTransforms;
	float _framesPerRadHorizNeg;
	float _framesPerRadVertNeg;
	float _framesPerRadHorizPos;
	float _framesPerRadVertPos;
	Vec4 _turnLimits;
	Vec4 _lookLimits;
	int _mode;
	RefPtr<LookTarget> _targetRef;
	Vector3 _targetPos;
	Vec3 _headOffset;
	float _scale;
	Vector3 _eyePos;
	float _heading;
	GModel *_model;
	int _vertexMesh;
	int _flag4Group;
	int32 _flag4VertexCount;
	int _forwardGroup;
	int _forwardVertex;
	Notify _pendingNotify;
};

class ActorLookit : public EventQueue {
public:
	ActorLookit();
	~ActorLookit() override;

	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

	void onNotifyTarget(int code) override;
	void updateTime(uint32 time) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void setActor(Actor *actor);
	void lookAt(int eyesMode, int headMode, int bodyMode, const RefPtr<LookTarget> &target, int duration, int priority);
	void cancelLookAt();
	void setTimeout(int duration);
	void cancelLookEvent(const RefPtr<ActorFaceEvent> &event, int mode);

	bool isTimeoutActive() const { return _timeoutActive; }

private:
	Actor *_actor;
	bool _timeoutActive;
	int32 _timeoutDuration;
	int32 _timeoutDeadline;
};

class ActorLookitEvent : public ActorFaceEyesEvent {
public:
	explicit ActorLookitEvent(ActorLookit *lookitQueue);
	~ActorLookitEvent() override;

	int32 updateTime(int32 time) override;

	RefPtr<LookTarget> target;
	int priority;
	bool lowPriority;
	Actor *actor;
	ActorLookit *lookit;
	ActorFace *face;
	int eyesMode;
	HeadTurn *head;
	int headMode;
	int bodyMode;
};

class HeadTurnLookAngleEvent : public ActorFaceEvent {
public:
	explicit HeadTurnLookAngleEvent(HeadTurn *headTurn);
	~HeadTurnLookAngleEvent() override;

	float horizAngle;
	float vertAngle;
	HeadTurn *owner;
};

class HeadTurnLookAtEvent : public ActorFaceEyesEvent {
public:
	explicit HeadTurnLookAtEvent(HeadTurn *headTurn);
	~HeadTurnLookAtEvent() override;

	void assignFrom(const HeadTurnLookAtEvent *other);

	RefPtr<LookTarget> target;
	HeadTurn *owner;
};

class HeadTurnTurnEvent : public ActorFaceEyesEvent {
public:
	explicit HeadTurnTurnEvent(HeadTurn *headTurn);
	~HeadTurnTurnEvent() override;

	float turnHoriz;
	float turnVert;
	HeadTurn *owner;
};

} // End of namespace Gk3

#endif // GK3_GAME_HEAD_TURN_H
