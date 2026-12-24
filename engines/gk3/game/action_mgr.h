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

#ifndef GK3_GAME_ACTION_MGR_H
#define GK3_GAME_ACTION_MGR_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/action_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class NounList;
class NounObject;
class Persist;
class ReportScope;
class StateLock;
class Vec3;

class ActionMgr : public GNotifyTarget {
public:
	ActionMgr();
	explicit ActionMgr(int dynamicCtor);
	~ActionMgr() override;

	void onNotifyTarget(int code) override;

	void releaseOwned();
	Notify *makeNotify(Notify *out, uint16 code);
	bool checkOverlap(int noun, int verb, int caseId);
	void cancelAction();
	bool playSheepFunction(const char *function, const char *arguments, bool allowEasySkip, const Notify *externalNotify);
	bool playSheepScript(const char *script, bool allowEasySkip, const Notify *externalNotify);
	static bool compileActionScript(const ActionEntry *entry);
	bool precompileAction(int noun, int verb, int caseId);
	bool hasAction(int noun, int verb);
	bool hasApproachAction(int noun, int verb);
	bool playAction(int noun, int verb, NounObject *object, bool warn, bool allowEasySkip);
	bool canPlayAction();
	bool startAction(const ActionEntry *entry, NounObject *object);
	void beginSequence();
	void approachTarget();
	void runActionScript();
	void endActionScript();
	void finishAction();
	void handleStateNotify(int state);
	void performApproach(Actor *ego);
	void startScript();
	void afterScript();
	void clearAction();
	void saveSnapshot();
	void restoreSnapshot();
	NounList *getTopNounList();
	void pushNounList(NounList *nounList);
	void popNounList(NounList *nounList);
	void startFloorClickAction(const Vec3 *position);
	void acquireSkipLock();
	void releaseSkipLock();
	static void resetLock(StateLock **lock, StateLock *newLock);

	bool loadTriggerLists(const char *nounFile, const char *verbFile);
	void advanceTriggers();
	void setTriggerLogPath();
	void runTriggers();
	void dumpState(const ReportScope *parent);
	void verifyActions();

	const ActionEntry *getCurrentAction() const { return &_currentAction; }
	uint32 getCurrentState() const { return _currentState; }
	NounObject *getCurrentObject() const { return _currentObject; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ActionMgr *object, Persist *persist, int version);
	static ActionMgr *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	NounObject *findTopNoun(int noun);
	static bool persistLock(Persist *persist, const char *name, StateLock **lock, int state);
	static bool persistNounDeque(Persist *persist, const char *name, StdDeque<int> *deque, int32 kind);
	static bool persistVerbDeque(Persist *persist, const char *name, StdDeque<int> *deque, int32 kind);
	static bool persistDequeIterator(Persist *persist, const char *name, uint32 *index, uint32 count);

	int16 _actionId;
	uint32 _currentState;
	ActionEntry _currentAction;
	Snapshot _snapshot;
	StateLock *_actionLock;
	StateLock *_skipLock;
	StdDeque<NounList *> _currentNouns;
	NounObject *_currentObject;
	Notify _extNotify;
	NounObject *_sheepCommandNoun;
	Common::String _triggerLogPath;
	StdDeque<int> _triggerNouns;
	uint32 _triggerNounIndex;
	StdDeque<int> _triggerVerbs;
	uint32 _triggerVerbIndex;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTION_MGR_H
