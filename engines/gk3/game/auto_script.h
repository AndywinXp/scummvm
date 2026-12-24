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

#ifndef GK3_GAME_AUTO_SCRIPT_H
#define GK3_GAME_AUTO_SCRIPT_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"
#include "common/util.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/c_script.h"
#include "gk3/game/cleanup.h"

namespace Gk3 {

class Actor;
class AnimProp;
class ClassInfo;
class ListNode;
class Persist;
class ScrNode;

class AutoScript : public CScript {
public:
	enum {
		kRegisterCount = 15
	};

	explicit AutoScript(AnimProp *owner);
	explicit AutoScript(Actor *actor);
	explicit AutoScript(int dynamicCtor);
	~AutoScript() override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AutoScript *object, Persist *persist, int version);
	static AutoScript *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	using CScript::stop;

	void start() override;
	int runStep(int step) override;
	virtual void stop(const Notify *notify);

	bool loadScript(const char *fileName, bool isProp);
	void requestFinish(const Notify *notify);
	void halt();
	void attention(const Notify *extNotify, const Notify *cleanupNotify, int unused, bool puppetCleanup);
	void walkToCleanupPosition(const Notify *notify, bool useAlt);
	bool hasCleanupEndAnim(bool useAlt);
	void checkWhenNear();
	void checkWhenNoLongerNear();
	void checkWhenInView();
	void startCleanup();
	void forceStop();
	void setExtNotify(const Notify *notify);
	void clearExtNotify();
	int runCleanupStep(int step, bool isNormal);

	ScrNode *appendNode(ScrNode *node);
	ListNode *addLabelListEntry(ScrNode *node);
	ScrNode *addAnimNode(const char *animName, bool canMove, int chance, int reg);
	ScrNode *addChooseWalkNode(const Common::Array<Common::String> *names);
	ScrNode *addClearMoodNode();
	ScrNode *addDlgNode(const char *name);
	ScrNode *addExpressionNode(const char *name);
	ScrNode *addSplitGlanceNode(const int *left, const int *right, int durationMs);
	ScrNode *addGlanceNode(int x, int y, int durationMs);
	ScrNode *addGotoNode(const char *label);
	ScrNode *addIfNode(int reg, int comparison, int value, const char *label);
	ListNode *addLabelNode(const char *label);
	ScrNode *addLocationNode(int location);
	ScrNode *addLookAtNode(const char *noun, const char *lookSpec, const char *duration);
	ScrNode *addLoopNode();
	ScrNode *addMathNode(int reg, int op, int value);
	ScrNode *addNewIdleNode(const char *script);
	ScrNode *addOneOfAnimNode(const char *animName, bool canMove, int chance, int reg);
	ScrNode *addResetIPosNode(const char *position);
	ScrNode *addSetMoodNode(const char *mood);
	ScrNode *addStopLookAtNode();
	ScrNode *addTurnHeadNode(int x, int y, int durationMs);
	ScrNode *addWaitNode(int timerMin, int timerMax, int randFreq);
	ScrNode *addWalkToNode(const char *spec, const char *scriptName, int line);
	ScrNode *findLabelNode(const char *label);
	void resolveLabels(const char *scriptName);
	void reportParseError(int code, const char *scriptName, int line);

	uint32 getRunning() const { return _running; }
	bool isComplexScript() const { return _isComplex; }
	const Common::String &getFileName() const { return _fileName; }
	Actor *getActorParent() const { return _actorParent; }

private:
	friend class CleanupScript;
	friend class Actor;

	typedef Common::StableMap<Common::String, Common::Pair<float, Common::String> > NearEntryMap;

	void initFields();
	static bool isAnimMissingFromMap(int animHandle, const CleanupState *state);
	static int findRegisterSlot(const char *table, char letter);

	Common::String _fileName;
	AnimProp *_parent;
	Actor *_actorParent;
	ScrNode *_hdr;
	ListNode *_labelList;
	ScrNode *_current;
	ScrNode *_prevNodeToAffectModel;
	int32 _registers[kRegisterCount];
	bool _readError;
	int _curAnim;
	bool _stopRequested;
	bool _finishing;
	Notify _extNotify;
	uint32 _running;
	uint32 _cleanupStateId;
	bool _isComplex;
	CleanupState _cleanup;
	CleanupState _altCleanup;
	bool _puppetCleanup;
	bool _altCleanupExists;
	Notify _cleanupNotify;
	CScript *_cleanupScript;
	bool _doCleanup;
	int _prevAnim;
	int _nextAnim;
	NearEntryMap _nearMap;
	ScrNode *_nearTarget;
	bool _checkNear;
	int _nearNounTwo;
	NearEntryMap _notNearMap;
	ScrNode *_notNearTarget;
	bool _checkNotNear;
	int _notNearNounTwo;
	NearEntryMap _viewMap;
	ScrNode *_viewTarget;
	bool _checkView;
	float _viewDistance;
};

} // End of namespace Gk3

#endif // GK3_GAME_AUTO_SCRIPT_H
