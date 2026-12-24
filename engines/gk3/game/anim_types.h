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

#ifndef GK3_GAME_ANIM_TYPES_H
#define GK3_GAME_ANIM_TYPES_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/anim/anim.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/game/model_object.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class Actor;
class AnimBlendEntry;
class AutoScript;
class ClassInfo;
class GAnimAction;
class GAnimActionList;
class GAnimEventList;
class GAnimEventsX;
class GMesh;
class GModel;
class GModelAction;
class ModelSpec;
class Notify;
class Persist;
class ReportScope;

class AnimBase : public GAnim {
public:
	AnimBase(const char *name, int factoryId, int allowedEventMask, const char *extension);
	AnimBase(void *unused, const char *name, int factoryId, int allowedEventMask, const char *extension);
	AnimBase(AnimBase *source, const char *name, int typeMask);
	~AnimBase() override;

	static ClassInfo *initClassInfo();
	static void serializeStatics(Persist *persist);
	static void registerAnimTypes();
	static GAnim *create(const char *name, int type, bool persistConstructor, void *extra);
	static GAnimEventsX *createEventFromEntry(int32 frame, const char *section, const char *keyword, char *rest, int allowedMask, const char *extension);
	static bool collectLipSynchEvent(GAnimEventsX *event, void *list);
	static bool eventLess(const GAnimEventsX *first, const GAnimEventsX *second);
	static void sortEventList(GAnimEventList *list);
	static void sortActionList(GAnimActionList *list);

	GAnim *clone(const char *name, int typeMask) override;
	int load() override;
	void addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) override;
	int checkSection(const char *sectionName) override;
	int parseSectionLine(int32 frame, const char *sectionName, const char *rest) override;

	virtual bool isKnownSection(const char *sectionName);
	virtual bool parseEntry(int32 frame, const char *section, const char *keyword, char *rest);

	int32 getMorphFrames() const { return _morphFrames; }

protected:
	int _allowedEventMask;
	int32 _morphFrames;

private:
	void buildMouthEvents();
	static void sortPointers(GAnimEventsX **first, int32 count);
	static void introSortPointers(GAnimEventsX **first, GAnimEventsX **last);
	static void insertionSortPointers(GAnimEventsX **first, GAnimEventsX **last);
	static GAnimEventsX *medianOfThree(GAnimEventsX *first, GAnimEventsX *second, GAnimEventsX *third);
	static GAnimEventsX **partitionPointers(GAnimEventsX **first, GAnimEventsX **last, GAnimEventsX *pivot);
};

class AnimBlend : public AnimBase {
public:
	explicit AnimBlend(const char *name);
	~AnimBlend() override;

	static AnimBlend *create(const char *name, bool loadNow);

	const char *getTypeName() override;
	void resume() override;

	void setModel(GModel *model);
	void lockEntries();
	void unlockEntries();
	float getYawChange(int8 part);
	float getPitchChange(int8 part);
	float getMaxYawChange();
	float getMaxPitchChange();
	void setTargetFrame(int32 frame, const Notify *notify);
	void resetBlend(const Notify *notify);
	void finishBlend();
	void advance(int32 elapsed);
	void visitEntriesNop();
	void applyFrame(int32 frame);

	int32 getCurrentFrame() const { return _currentFrame; }
	int32 getTargetFrame() const { return _targetFrame; }

private:
	void postAndSetNotify(const Notify *notify);

	GModel *_model;
	GModelAction *_action;
	int32 _elapsedMs;
	int32 _targetFrame;
	int32 _currentFrame;
	int32 _entryCount;
	AnimBlendEntry *_entries;
	Notify _pendingNotify;
};

class AnimBlendEntry {
public:
	AnimBlendEntry();
	~AnimBlendEntry();

	void lockModel();
	void unlockModel();
	bool init(GModel *model, int32 part, AnimBlend *blend);
	void visit();
	void applyFrame(int32 frame);

	int32 getPart() const { return _part; }
	GMesh *getMesh() const { return _mesh; }

private:
	int32 _part;
	GMesh *_mesh;
	Matrix4x3 *_frameTransforms;
	Matrix4x3 _baseTransform;
	bool _locked;
	bool _reloadBase;
};

class AnimProp : public ModelObject {
public:
	AnimProp(const ModelSpec *spec, int scene, bool isActor);
	explicit AnimProp(int dynamicCtor);
	~AnimProp() override;

	static ClassInfo *initClassInfo();

	virtual void play();
	virtual void onSlot3();
	virtual void callToAttention(const Notify *notify) = 0;
	virtual int update(int time);
	virtual int returnThree();
	virtual float *returnZeroVector3(float *out);
};

class AnimGasProp : public AnimProp, public GNotifyTarget {
public:
	AnimGasProp(const ModelSpec *spec, int scene);
	explicit AnimGasProp(int dynamicCtor);
	~AnimGasProp() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimGasProp *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static AnimGasProp *createInstance();
	static ClassInfo *initClassInfo();

	void callToAttention(const Notify *notify) override;
	void play() override;
	void onNotifyTarget(int code) override;

	void setPropGas(const char *name, const Notify *notify, bool start);
	void clearPropGas(const Notify *notify);
	void stop(const Notify *notify, bool immediate);

	AutoScript *getPropScript() const { return _propScript; }

private:
	bool checkNotifyPending(Notify *notify);

	AutoScript *_propScript;
	Common::String _setFilename;
	Notify _extNotify;
	int32 _notifyCount;
};

class AnimGk3 : public AnimBase {
public:
	explicit AnimGk3(const char *name);
	AnimGk3(void *unused, const char *name);
	~AnimGk3() override;

	const char *getTypeName() override;
	void addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) override;

protected:
	AnimGk3(const char *name, int factoryId, int allowedEventMask, const char *extension);
	AnimGk3(void *unused, const char *name, int factoryId, int allowedEventMask, const char *extension);
};

struct AnimHi {
	AnimHi();

	void reset();
	bool persist(Persist *persist, const char *name);

	GModel *model;
	int32 referencePointGroupIndex;
	int32 referencePointVertexIndex;
	float headingAdjust;
	bool headingModelUsed;
	GModel *headingModel;
	int32 headingModelReferencePoint;
	int32 headingModelReferencePoint2;
	float headingModelAdjust;
	Common::Array<GModel *> curWalkAnimModelList;
	Vec3 startWalkFrame0Pos;
	float startWalkFrame0Dir;
};

class AnimMom : public AnimGk3 {
public:
	static const int kAllowedEventMask = 0x8D4F;

	explicit AnimMom(const char *name);
	AnimMom(void *unused, const char *name);
	~AnimMom() override;

	const char *getTypeName() override;
};

class AnimRecord {
public:
	AnimRecord(int handle, bool moveAllowed, bool loop, bool fromAutoscript, const Notify *notify);
	AnimRecord(int handle, int animStartFrame, int morphFrames, const Notify *notify);
	explicit AnimRecord(int dynamicCtor);
	~AnimRecord();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnimRecord *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static AnimRecord *createInstance();
	static ClassInfo *initClassInfo();

	void start(bool waitForFidgets);
	void clearActors();
	void stop(bool fireNotify);
	void finishAnim();
	void handleNotify();
	void dump(const ReportScope *parent);
	void signalNotify();
	void stopActorFidgets();
	void startPlayback();
	void stopConflictingAnims();
	void saveActorPositions();
	void resetModelTransforms();
	void restoreActorPositions();

	int getId() const { return _id; }
	int getHandle() const { return _handle; }
	uint32 getWaitState() const { return _waitState; }
	bool isMorph() const { return _isMorph; }
	int32 getModelNameCount() const { return _modelNames.getCount(); }
	const char *getModelName(int32 index);
	bool hasModelName(const char *name);

private:
	class NameArray : public PtrArray {
	public:
		NameArray() : PtrArray(20) {}

		void deleteItem(void *item) override { delete[] static_cast<char *>(item); }
	};

	class TypeArray : public PtrArray {
	public:
		TypeArray() : PtrArray(20) {}

		void deleteItem(void *item) override {}
	};

	void init(int handle, const Notify *notify);

	int _id;
	int _handle;
	uint32 _waitState;
	int32 _waitFidgets;
	NameArray _modelNames;
	StdDeque<Actor *> _actors;
	TypeArray _animTypes;
	bool _isMorph;
	Notify _extNotify;
	bool _moveAllowed;
	bool _loop;
	bool _fromAutoscript;
	int32 _animStartFrame;
	int32 _morphFrames;
};

class AnimRecordArray : public PtrArray {
public:
	AnimRecordArray();
	~AnimRecordArray() override;

	void deleteItem(void *item) override;

	int indexOfHandle(int handle);
	int indexOfHandleAndType(int handle, bool isMorph);
	int indexOfId(int id);
	int indexOfActor(Actor *actor);
	int indexOfModelName(const char *modelName);
};

class AnimYak : public AnimBase {
public:
	static const int kAllowedEventMask = 0x182BF;

	explicit AnimYak(const char *name);
	AnimYak(void *unused, const char *name);
	~AnimYak() override;

	const char *getTypeName() override;
	void addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) override;

private:
	static bool hasAnimator();
};

class Animator : public GNotifyTarget, public BroadcastTarget {
public:
	Animator();
	explicit Animator(int dynamicCtor);
	~Animator() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Animator *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static Animator *createInstance();
	static ClassInfo *initClassInfo();

	void update(uint32 now) override;
	void onNotifyTarget(int code) override;

	static bool isAnimRecordRunning(const AnimRecord *record);

	void stopAllAndClearActors();
	void stopAllAndClearRecordActors();
	bool startAnim(int handle, bool loop, const Notify *notify, bool moveAllowed, bool waitForFidgets, bool fromAutoscript);
	bool startAnimByName(const char *animName, bool loop, const Notify *notify, bool moveAllowed, bool waitForFidgets, bool fromAutoscript);
	void stopAnim(int handle, int skipMask, int fireNotify);
	void stopAnimByName(const char *animName, int skipMask, int fireNotify);
	void stopAnimByActor(Actor *actor, int skipMask, int fireNotify);
	void stopAllAnims(int skipMask, int fireNotify);
	bool startMorph(int handle, int animStartFrame, int morphFrames, const Notify *notify);
	void stopMorph(int handle, int fireNotify);
	void stopAllMorphs(int fireNotify);
	void stopRecord(AnimRecord *record, int skipMask, int fireNotify);
	bool startActorMorph(Actor *actor, int frames);
	bool isActorAnimating(Actor *actor);
	bool isModelAnimating(const char *modelName);
	void addActor(Actor *actor);
	void clearActors();
	void clearRecordActors();
	Actor *findActorByName(const char *name);
	Actor *findActorById(int id);
	Actor *getNextActor(Actor *actor);
	Actor *getPrevActor(Actor *actor);
	AnimRecord *findRecordByActor(Actor *actor);
	AnimRecord *findRecordByModelName(const char *modelName);
	AnimRecord *findRecordByHandle(int handle);
	void dump(const ReportScope *parent);
	void destroyRecord(AnimRecord *record);
	void stopAnimOrMorph(bool isMorph, int handle, int skipMask, bool fireNotify);

private:
	AnimRecordArray _curAnims;
	StdDeque<Actor *> _actors;
};

} // End of namespace Gk3

#endif // GK3_GAME_ANIM_TYPES_H
