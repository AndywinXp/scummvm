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

#ifndef GK3_GAME_ANIMATOR_H
#define GK3_GAME_ANIMATOR_H

#include "common/scummsys.h"

#include "gk3/base/broadcast_target.h"
#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/game/anim_record_array.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class Actor;
class AnimRecord;
class ClassInfo;
class Persist;
class ReportScope;

class Animator : public GNotifyTarget, public BroadcastTarget {
public:
	Animator();
	explicit Animator(int dynamicCtor);
	~Animator() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Animator *object, Persist *persist, int version);
	static void *operator new(size_t size);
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

#endif // GK3_GAME_ANIMATOR_H
