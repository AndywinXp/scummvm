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

#ifndef GK3_GAME_ACTOR_FACE_EVENTS_H
#define GK3_GAME_ACTOR_FACE_EVENTS_H

#include "common/scummsys.h"

#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ActorFaceEyes;
class ActorFaceMouth;
class GAnim;
class LookTarget;

enum ActorFaceEventType {
	kActorFaceEventPair = 0,
	kActorFaceEventAnim = 1,
	kActorFaceEventBlink = 2,
	kActorFaceEventMouthShape = 3,
	kActorFaceEventGlance = 4,
	kHeadTurnEventTurn = 5,
	kActorFaceEventLookAtOffset = 6,
	kHeadTurnEventLookAt = 7,
	kActorFaceEventLookAt = 8,
	kHeadTurnEventLookAngle = 8
};

class ActorFaceEvent {
public:
	static const int kNotifyCodeBase = 0x1000;

	explicit ActorFaceEvent(int32 type);
	virtual ~ActorFaceEvent();

	virtual int32 updateTime(int32 time);

	int32 getType() const { return _type; }
	int getNotifyCode() const { return _notifyCode; }

protected:
	int32 _type;
	int _notifyCode;
};

class ActorFaceBlinkEvent : public ActorFaceEvent {
public:
	explicit ActorFaceBlinkEvent(int animHandle);
	~ActorFaceBlinkEvent() override;

	int getAnimHandle() const { return _animHandle; }
	void clearAnimHandle() { _animHandle = 0; }

private:
	int _animHandle;
};

class ActorFaceEyesEvent : public ActorFaceEvent {
public:
	explicit ActorFaceEyesEvent(int32 type);
	~ActorFaceEyesEvent() override;

	int32 updateTime(int32 time) override;

	virtual void finish();

	void assignFrom(const ActorFaceEyesEvent *other);

	int32 getDuration() const { return _duration; }
	void setDuration(int32 duration) { _duration = duration; }
	void setEndTime(int32 endTime) { _endTime = endTime; }
	const Notify *getNotify() const { return &_notify; }
	void setNotify(const Notify *notify) { _notify = *notify; }

protected:
	int32 _endTime;
	int32 _duration;
	Notify _notify;
};

class ActorFaceEyesGlanceEvent : public ActorFaceEyesEvent {
public:
	ActorFaceEyesGlanceEvent();
	~ActorFaceEyesGlanceEvent() override;

	void setLooks(const Vec2 *left, const Vec2 *right);

	Vec2 leftLook;
	Vec2 rightLook;
};

class ActorFaceEyesLookAtEvent : public ActorFaceEvent {
public:
	explicit ActorFaceEyesLookAtEvent(ActorFaceEyes *eyesComponent);
	~ActorFaceEyesLookAtEvent() override;

	int32 updateTime(int32 time) override;

	void assignFrom(const ActorFaceEyesLookAtEvent *other);

	RefPtr<LookTarget> target;
	ActorFaceEyes *eyes;
	Vec2 lookRatio;
	bool suppressLimitWarning;
};

class ActorFaceEyesLookAtOffsetEvent : public ActorFaceEyesEvent {
public:
	explicit ActorFaceEyesLookAtOffsetEvent(ActorFaceEyes *eyesComponent);
	~ActorFaceEyesLookAtOffsetEvent() override;

	int32 updateTime(int32 time) override;

	void assignFrom(const ActorFaceEyesLookAtOffsetEvent *other);

	RefPtr<LookTarget> target;
	ActorFaceEyes *eyes;
	Vec2 lookRatio;
	bool suppressLimitWarning;
};

class ActorFaceMouthShapeEvent : public ActorFaceEvent {
public:
	ActorFaceMouthShapeEvent(ActorFaceMouth *mouth, int spriteHandle);
	~ActorFaceMouthShapeEvent() override;

	int32 updateTime(int32 time) override;

	int getSpriteHandle() const { return _spriteHandle; }
	void setSpriteHandle(int spriteHandle) { _spriteHandle = spriteHandle; }
	void resetStartTime() { _startTime = 0; }

private:
	ActorFaceMouth *_mouth;
	int _spriteHandle;
	int32 _startTime;
};

class ActorFaceTimedEvent : public ActorFaceEvent {
public:
	explicit ActorFaceTimedEvent(int32 type);

	int32 updateTime(int32 time) override;

	virtual int32 advance(int32 elapsed) = 0;

protected:
	int32 _lastTime;
};

class ActorFaceAnimEvent : public ActorFaceTimedEvent {
public:
	ActorFaceAnimEvent();
	~ActorFaceAnimEvent() override;

	int32 advance(int32 elapsed) override;

	void setAnim(const RefPtr<GAnim> &anim);
	const RefPtr<GAnim> &getAnim() const { return _anim; }

private:
	RefPtr<GAnim> _anim;
};

class ActorFacePairEvent : public ActorFaceTimedEvent {
public:
	ActorFacePairEvent();
	~ActorFacePairEvent() override;

	int32 advance(int32 elapsed) override;

	bool equals(const ActorFacePairEvent *other) const;

	void setAnims(const RefPtr<GAnim> &first, const RefPtr<GAnim> &second);
	const RefPtr<GAnim> &getFirstAnim() const { return _animA; }
	const RefPtr<GAnim> &getSecondAnim() const { return _animB; }
	bool isFirstAnimDone() const { return _firstAnimDone; }
	void setFirstAnimDone(bool done) { _firstAnimDone = done; }

private:
	RefPtr<GAnim> _animA;
	RefPtr<GAnim> _animB;
	bool _firstAnimDone;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FACE_EVENTS_H
