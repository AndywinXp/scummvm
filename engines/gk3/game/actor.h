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

#ifndef GK3_GAME_ACTOR_H
#define GK3_GAME_ACTOR_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/model_support.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ActorFace;
class ActorFidget;
class ActorLookit;
class ActorSpec;
class ActorWalker;
class CameraAngle;
class CharacterData;
class ClassInfo;
class FaceData;
class GModel;
class HeadTurn;
class LookTarget;
class ModelObject;
class Persist;
class ReportScope;

class Actor : public AnimProp {
public:
	explicit Actor(const ActorSpec *spec);
	explicit Actor(int dynamicCtor);
	~Actor() override;

	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();
	static Actor *createInstance();
	static void serializeStatics(Persist *persist);
	static void serializeFieldsCallback(Actor *object, Persist *persist, int version);
	void serializeFields(Persist *persist, int version);

	void callToAttention(const Notify *notify) override;
	int update(int time) override;
	void fillInspectCameraAngle(CameraAngle *angle) override;

	void init();
	void loadCharacterData(const char *name);
	int createFace();
	int createHead(GModel *model, const float *eyePos, float heading);
	int createLookit();
	void toHeadAndBodySpace(float *headSpace, float *bodySpace);
	bool isFaceAttached();
	void turnHead(int horizontal, int vertical, int duration);
	bool isHeadTurning();
	void disableHeadTurn();
	void enableHeadTurn();
	Vec3 *getEyePos(Vec3 *out);
	float *getEyeBasePos(float *out);
	bool getHeadTurnAngles(float *headPosition, float *yaw, float *pitch);
	void updateHeadTurn(int time);
	void refreshFaceTexture();
	void callToAttention(const Notify *notify, bool allowCleanupWalk, bool fromDialogue = false);
	void lookAt(int eyesMode, int headMode, int bodyMode, const RefPtr<LookTarget> &target, int duration, int priority);
	void cancelLookit();
	void getSoundParams(float *position, float *heading, float *minDistance, float *maxDistance);
	int facePosition(const char *label);
	void stopAllActivity();
	int getFidgetState();
	void setFidget(const char *name, int type, const Notify *notify);
	void clearFidget(uint32 type, const Notify *notify);
	void stopFidget(bool deleteScript, bool requestFinish, const Notify *notify);
	void startFidget(int type, const Notify *notify);
	void pauseFidget();
	void resumeFidget();
	void queueFidget(int type);
	bool startQueuedFidget();
	int playFootstepSound();
	int playFootscuffSound();
	void startClothesAnim();
	bool inView(int noun, float maxAngle, float maxDistance);
	void dumpWalker(const ReportScope *parent);
	bool walkToPosition(const Vec3 *position, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);
	bool walkToPointWithHeading(const float *position, float heading, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk);
	bool walkToClearRegion(int regionId, const char *exitPosition, float destAccuracy, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);
	void stopWalkingWithNotify(const Notify *notify);
	float *getWalkerPosXZ(float *out);
	Vec2 *getWalkerPosXZ(Vec2 *out);
	void gotoDefaultPose();
	void clearMood();

	bool approachWalkTo(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);
	bool approachRegion(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);
	bool approachAnim(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);
	bool approachNear(const char *name, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);
	bool approachNearModel(ModelObject *model, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);
	void approachTurnToModel(ModelObject *model, const Notify *notify, bool startIdle);
	bool approachWalkToSee(ModelObject *model, const Notify *notify, bool startIdle, bool skipToView, bool autoScriptWalk);

	ActorWalker *getWalkerMgr() const { return _walkerMgr; }
	ActorWalker *getWalker() const { return _walkerMgr; }
	ActorFidget *getFidgetMgr() const { return _fidgetMgr; }
	ActorFace *getFace() const { return _face; }
	HeadTurn *getHead() const { return _head; }
	ActorLookit *getLookit() const { return _lookit; }
	int getState() const { return _state; }
	void setState(int state) { _state = state; }
	const Common::String &getInitIdleFidget() const { return _initIdleFidget; }
	const Common::String &getInitTalkFidget() const { return _initTalkFidget; }
	const Common::String &getInitListenFidget() const { return _initListenFidget; }
	const RefPtr<CharacterData> &getCharacterData() const { return _characterData; }
	const Common::String &getShoeType() const { return _shoeType; }
	void setShoeType(const Common::String &shoeType);

private:
	static const float kCameraAngleDegrees;

	ActorFidget *_fidgetMgr;
	ActorWalker *_walkerMgr;
	Common::String _initIdleFidget;
	Common::String _initTalkFidget;
	Common::String _initListenFidget;
	RefPtr<CharacterData> _characterData;
	RefPtr<FaceData> _faceData;
	Common::String _clothesAnm;
	Common::String _shoeType;
	int _state;
	int _nextState;
	int _lastUpdateTime;
	HeadTurn *_head;
	ActorFace *_face;
	ActorLookit *_lookit;
};

template<>
struct StdDequeCompare<Actor *> {
	static bool same(Actor *const &first, Actor *const &second);
};

class ActorSchedule : public Timer {
public:
	ActorSchedule(ActorWalker *walker, int period);
	explicit ActorSchedule(int dynamicCtor);
	~ActorSchedule() override;

	void onExpired(uint32 nextUpdate, uint32 now) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ActorSchedule *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ActorSchedule *createInstance();
	static ClassInfo *initClassInfo();

private:
	ActorWalker *_walker;
};

class ActorSpec {
public:
	ActorSpec();

	bool persist(Persist *persist, const char *name);
	ModelSpec toModelSpec() const;
	bool preload();
	bool operator==(const ActorSpec &other) const;
	Common::String describe() const;

	Common::String model;
	int noun;
	Common::String posLabel;
	Common::String idleAnim;
	Common::String talkAnim;
	Common::String listenAnim;
	bool hidden;
	bool ego;
	bool fixedLight;
	Vec3 fullLight;
	float ambientRange;
	float swAmbientRange;
	bool shadow;
	Common::String shadowTexture;
	Common::String initAnim;
};

template<>
struct StdDequeDescribe<ActorSpec> {
	static Common::String describe(const ActorSpec &value) {
		return value.describe();
	}
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_H
