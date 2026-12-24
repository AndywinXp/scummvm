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

#ifndef GK3_GAME_ACTOR_FIDGET_H
#define GK3_GAME_ACTOR_FIDGET_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/walk_to_info.h"

namespace Gk3 {

class Actor;
class AutoScript;
class ClassInfo;
class Persist;

class ActorFidget : public GNotifyTarget {
public:
	enum FidgetState {
		kFidgetIdle = 0,
		kFidgetIdleComplex = 1,
		kFidgetTalk = 2,
		kFidgetListen = 3,
		kFidgetNone = 4
	};

	ActorFidget(const char *idleName, const char *talkName, const char *listenName, Actor *actor);
	explicit ActorFidget(int dynamicCtor);
	~ActorFidget() override;

	void onNotifyTarget(int code) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ActorFidget *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ActorFidget *createInstance();
	static ClassInfo *initClassInfo();

	void attention(const Notify *notify, bool unusedFlag, bool puppetCleanup, int cleanupCode);
	void requestIdleFidget(const char *name);
	void setFidget(const char *name, int type, const Notify *notify);
	void clearFidget(uint32 type, const Notify *notify);
	void callToAttention(const Notify *notify, bool puppetCleanup);
	void stopFidget(bool deleteScript, bool requestFinish, const Notify *notify);
	void startFidget(int type, const Notify *notify);
	void walkToCleanupPosition(const Notify *notify, bool useAlt);
	bool hasCleanupEndAnim(bool useAlt);
	void queueFidget(int type);
	bool startQueuedFidget();
	void abortFidget();

	uint32 getFidgetState() const { return _fidgetState; }
	void setFidgetStates(uint32 state) { _fidgetState = state; _nextFidgetState = state; }
	int getAttSentCount() const { return _attSentCount; }
	AutoScript *getIdleScript() const { return _idleScript; }
	AutoScript *getTalkScript() const { return _talkScript; }
	AutoScript *getListenScript() const { return _listenScript; }

private:
	uint32 _fidgetState;
	uint32 _nextFidgetState;
	AutoScript *_idleScript;
	AutoScript *_talkScript;
	AutoScript *_listenScript;
	Actor *_parent;
	Notify _extNotify;
	int _attSentCount;
	Common::String _setFilename;
};

struct FidgetWaitWalkInfo : public WalkToInfo {
	FidgetWaitWalkInfo();

	bool persist(Persist *persist, const char *name);

	bool waiting;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_FIDGET_H
