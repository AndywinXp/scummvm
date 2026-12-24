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

#ifndef GK3_GAME_ACTOR_FACE_PARTS_H
#define GK3_GAME_ACTOR_FACE_PARTS_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/game/action_nodes.h"
#include "gk3/game/actor_face_events.h"
#include "gk3/game/event_queue.h"
#include "gk3/game/sub_sprite_sheet.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/graphics/surface_processors.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class Actor;
class ActorFaceEyes;
class BlitFx;
class CharacterDataMgr;
class ClassInfo;
class ConfigFile;
class FaceData;
class GAnim;
class GAnimEventsX;
class GSurface;
class LookTarget;

struct ActorFaceEyeSpec {
	ActorFaceEyeSpec() : grid(0, 0), upsample(false) {}

	Point grid;
	bool upsample;
	RefPtr<SubSpriteSheet> sheet;
};

class ActorFaceEyeSpecMap : public Common::StableMap<Common::String, ActorFaceEyeSpec, StringLessNoCase> {
};

class ActorFaceEyesLookQueue : public EventQueue {
public:
	explicit ActorFaceEyesLookQueue(ActorFaceEyes *eyes);
	~ActorFaceEyesLookQueue() override;

	void onNotifyTarget(int code) override;
	void updateTime(uint32 time) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

private:
	ActorFaceEyes *_eyes;
};

class ActorFaceStateSet {
public:
	ActorFaceStateSet();
	~ActorFaceStateSet();

	int animHandle;
	RefPtr<GAnim> eyes;
	RefPtr<GAnim> forehead;
	RefPtr<GAnim> eyelids;
	RefPtr<GAnim> mouth;
	RefPtr<GAnim> face;
};

class FaceEyelidsData {
public:
	FaceEyelidsData();

	void reset();
	void load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name);
	Common::String pickBlinkAnim() const;
	int32 getRandomBlinkDelay() const;

	Common::String eyelidsName;
	Point eyelidsOffset;
	BlitFx eyelidsBlitFx;
	Common::Array<Common::Pair<Common::String, int32> > blinkAnims;
	int32 totalBlinkWeight;
	Point blinkFrequency;
};

class FaceEyesData {
public:
	FaceEyesData();

	void reset();
	void load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name);
	int32 getRandomJitterDelay() const;

	Common::String leftEyeName;
	Common::String rightEyeName;
	Point leftEyeOffset;
	Point rightEyeOffset;
	Vec2 leftEyeBias;
	Vec2 rightEyeBias;
	Vec2 maxLookDistance;
	Point jitterFrequency;
	Point maxJitterDistance;
	Vec2 eyeFieldOfView;
	Vec2 eyeShortFieldOfView;
	float eyeSeparation;
	float headRadius;
	Vec3 headCenterOffset;
};

class FaceForeheadData {
public:
	FaceForeheadData();

	void reset();
	void load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name);

	Common::String foreheadName;
	Point foreheadOffset;
};

typedef Common::StableMap<Common::String, RefPtr<FaceData>, StringLessNoCase> CharacterFaceMap;

class FaceLoader {
public:
	FaceLoader(CharacterDataMgr *characterMgr, ConfigFile *config, CharacterFaceMap *faceMap, const RefPtr<FaceData> &defaultFace);

	void operator()(const Common::String &sectionName);

private:
	CharacterDataMgr *_characterMgr;
	ConfigFile *_config;
	CharacterFaceMap *_faceMap;
	RefPtr<FaceData> _defaultFace;
};

class FaceMouthData {
public:
	FaceMouthData();

	void reset();
	void load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name);

	Rect mouthRect;
};

class FaceData {
public:
	FaceData();

	void reset();
	void load(ConfigFile *config, const RefPtr<FaceData> &defaults, const char *name);

	Common::String faceName;
	FaceEyesData eyes;
	FaceForeheadData forehead;
	FaceEyelidsData eyelids;
	FaceMouthData mouth;
};

class ActorFaceComponent : public SpriteNode, public EventQueue {
public:
	ActorFaceComponent(int16 type, int flags);
	~ActorFaceComponent() override;

	virtual bool attach(Actor *owner, const RefPtr<FaceData> &faceData);
	virtual bool isAttached();
	virtual void setTexture(int id, const char *name, const BlitFx *colorKey) = 0;
	virtual void resetTexture(int id) = 0;
	virtual void preloadTexture(const char *name);
	virtual void acquireTexture(const char *name);
	virtual void releaseTexture(const char *name);
	virtual void setMood(const RefPtr<GAnim> &on, const RefPtr<GAnim> &off);
	virtual void playExpression(const RefPtr<GAnim> &anim);

	void onNotifyTarget(int code) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void stopEvent(const RefPtr<ActorFaceEvent> &event, int mode);
	const RefPtr<FaceData> &getFaceDataRef() const { return _faceData; }
	Actor *getOwner() const { return _owner; }

protected:
	Actor *_owner;
	RefPtr<FaceData> _faceData;
};

class ActorFaceEyelids : public ActorFaceComponent {
public:
	ActorFaceEyelids(int16 type, int flags);
	~ActorFaceEyelids() override;

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;

	void updateTime(uint32 time) override;
	void onNotifyTarget(int code) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void resetBlinkTimer();
	void blink(int animHandle, bool immediate);
	void stopEvent(const RefPtr<ActorFaceEvent> &event, int mode);

private:
	int _defaultSpriteHandle;
	uint32 _nextBlinkTime;
};

class ActorFaceEyes : public ActorFaceComponent {
public:
	ActorFaceEyes(int16 type, int flags);
	~ActorFaceEyes() override;

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	void adjustHideCount(bool enable) override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;
	void preloadTexture(const char *name) override;
	void acquireTexture(const char *name) override;
	void releaseTexture(const char *name) override;

	void updateTime(uint32 time) override;
	void onNotifyTarget(int code) override;
	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void resetJitterTimer();
	bool checkLookLimits(const float *direction, const float *fov, Vec2 *outOvershoot);
	void directionToEyeAngles(const float *direction, Vec2 *outLeft, Vec2 *outRight);
	bool computeEyeAngles(const float *direction, Vec2 *outLeft, Vec2 *outRight, const Vec2 *ratio);
	static double clampScaleRange(bool *inRange, float value, float maxLook, float scale, float low, float high);
	void setJitterDisabled(bool disabled);
	void jitter(bool reset);
	void glance(int32 x, int32 y, int32 durationMs, int priority, const Notify *notify);
	void glance(const int32 *left, const int32 *right, int32 durationMs, int priority, const Notify *notify);
	void lookAt(const RefPtr<LookTarget> &target, bool lowPriority, int priority);
	void cancelLookAt();
	void setSprites(const char *left, const char *right);
	void setLook(const Vec2 *left, const Vec2 *right, bool force);
	static RefPtr<SubSpriteSheet> loadEyeSprite(const char *name);
	void applyLook(const Vec2 *left, const Vec2 *right);
	void positionEyeSprites(int32 leftX, int32 leftY, int32 leftCellX, int32 leftCellY, int32 rightX, int32 rightY, int32 rightCellX, int32 rightCellY);
	void refreshLook();
	void getLook(Vec2 *left, Vec2 *right);
	bool checkEyeFieldOfView(const float *direction, Vec2 *outOvershoot);
	bool checkEyeShortFieldOfView(const float *direction, Vec2 *outOvershoot);

	ActorFaceEyesLookQueue *getLookQueue() { return &_lookQueue; }

private:
	ActorFaceEyesLookQueue _lookQueue;
	Vector3 _leftEyePos;
	Vector3 _rightEyePos;
	Vec2 _leftLook;
	Vec2 _rightLook;
	Point _jitterOffset;
	bool _jitterDisabled;
	uint32 _nextJitterTime;
	SpriteNode _leftEyeSprite;
	SpriteNode _rightEyeSprite;
	RefPtr<SubSpriteSheet> _leftEyeSpec;
	RefPtr<SubSpriteSheet> _rightEyeSpec;
};

class ActorFaceForehead : public ActorFaceComponent {
public:
	ActorFaceForehead(int16 type, int flags);
	~ActorFaceForehead() override;

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;

private:
	int _defaultSpriteHandle;
};

class ActorFaceMouth : public ActorFaceComponent {
public:
	ActorFaceMouth(int16 type, int flags);
	~ActorFaceMouth() override;

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	bool isAttached() override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;

	void onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) override;
	void onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) override;
	void startEvent(const RefPtr<ActorFaceEvent> &event) override;

	void createMouthSprite(GSurface *source);
	int getMouthShapeSprite(const char *shape);
	void setMouthShape(const char *shape);
	void cancelMouthShape();

private:
	GAutoSprite _mouthSprite;
};

struct ActorFaceMoodPair {
	RefPtr<ActorFaceStateSet> on;
	RefPtr<ActorFaceStateSet> off;
};

struct ActorFaceTextureOverride {
	int componentId = 0;
	uint32 mask = 0;
};

typedef Common::StableMap<Common::String, ActorFaceMoodPair, StringLessNoCase> ActorFaceStatePairMap;
typedef Common::StableMap<Common::String, RefPtr<ActorFaceStateSet>, StringLessNoCase> ActorFaceStateMap;

class ActorFace : public ActorFaceComponent {
public:
	ActorFace();
	~ActorFace() override;

	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();
	static void registerFacesInit();
	static void registerFacesFree();
	static void initFaces();
	static void loadEyeSpecs(ConfigFile *config);
	static void purgeUnusedEyeSprites();
	static void freeEyeSpecs();
	static bool onStateSetLoaded(GAnimEventsX *event, void *stateSet);
	static RefPtr<ActorFaceStateSet> loadStateSet(const char *name);

	bool attach(Actor *owner, const RefPtr<FaceData> &faceData) override;
	void setTexture(int id, const char *name, const BlitFx *colorKey) override;
	void resetTexture(int id) override;
	virtual void refreshTexture();

	void updateTime(uint32 time) override;

	void updateTexture(bool force);
	void detach();
	void setMood(const char *name);
	void playExpression(const char *name);
	void pushTextureOverride(int componentId, uint32 extraMask, const char *name, const BlitFx *blitFx);
	void popTextureOverride(int componentId);
	void preloadTexture(int id, const char *name);
	void acquireTexture(int id, const char *name);
	void releaseTexture(int id, const char *name);
	ActorFaceMoodPair *preloadMood(const char *name);
	RefPtr<ActorFaceStateSet> *preloadExpression(const char *name);
	void removeTextureOverride(int index);
	ActorFaceComponent *getComponent(int id);
	ActorFaceMoodPair *findOrLoadMood(const char *name);
	RefPtr<ActorFaceStateSet> *findOrLoadExpression(const char *name);
	void lookAt(const RefPtr<LookTarget> &target, bool lowPriority, int priority);

	using ActorFaceComponent::setMood;
	using ActorFaceComponent::playExpression;
	using ActorFaceComponent::preloadTexture;
	using ActorFaceComponent::acquireTexture;
	using ActorFaceComponent::releaseTexture;

	ActorFaceEyes *getEyes() { return &_eyes; }
	ActorFaceForehead *getForehead() { return &_forehead; }
	ActorFaceEyelids *getEyelids() { return &_eyelids; }
	ActorFaceMouth *getMouth() { return &_mouth; }

private:
	int32 _faceMeshIndex;
	int32 _faceGroupIndex;
	int _baseTexture;
	ActorFaceStatePairMap _moodMap;
	ActorFaceStateMap _expressionMap;
	ActorFaceEyes _eyes;
	ActorFaceForehead _forehead;
	ActorFaceEyelids _eyelids;
	ActorFaceMouth _mouth;
	GAutoSprite _faceSprite;
	GAutoTexture _faceTexture;
	GSurface *_faceSurface;
	Common::Array<ActorFaceTextureOverride> _textureOverrides;
	int _currentTexture;
	int _wantedTexture;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FACE_PARTS_H
