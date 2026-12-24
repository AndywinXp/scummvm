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

#ifndef GK3_GAME_FLAG_MGR_H
#define GK3_GAME_FLAG_MGR_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/game/noun.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class ReportScope;

class FlagMgr {
public:
	enum {
		kChatCountSize = 1363,
		kFlagWordCount = 6,
		kActorCount = 34,
		kLocationCount = 85,
		kTimeblockCount = 18,
		kIntVarCount = 48,
		kInvItemCount = 142,
		kInvalidSheepHandle = -1
	};

	FlagMgr();
	explicit FlagMgr(int dynamicCtor);
	~FlagMgr();

	static bool isEgoGabe();

	void setFlag(int flag, bool value);
	bool isFlagSet(int flag) const;
	void setFlagTrue(int flag);
	void setFlagFalse(int flag);

	uint8 getNVCount(int noun, int verb);
	void incNVCount(int noun, int verb);
	uint8 getNVMapCount(int noun, int verb);
	void incNVMapCount(int noun, int verb);
	void setNVMapCount(int noun, int verb, uint8 value);
	void incNVMapCountBoth(int noun, int verb);
	void setNVMapCountBoth(int noun, int verb, uint8 value);
	uint8 getTopicCount(int noun, int verb);
	void setTopicCount(int noun, int verb, uint8 value);
	uint8 getNounVerbCount(int noun, int verb);
	void incNounVerbCount(int noun, int verb);
	void setNounVerbCount(int noun, int verb, uint8 value);
	void incNounVerbCountBoth(int noun, int verb);
	void setNounVerbCountBoth(int noun, int verb, uint8 value);
	uint8 getChatCount(int noun);
	void incChatCount(int noun);
	void setChatCount(int noun, uint8 value);

	void freeCaseLogic();
	bool addCaseLogic(int caseId, const char *expression);
	void endCaseLogic();
	void compileCaseLogic();
	bool evaluateCase(int noun, int verb, int caseId);
	bool canAdvanceTimeblock(int *location, int unusedLocation, int timeblock, bool commit);
	void reset();

	bool egoHasItem(int item);
	void setInvStatus(int item, int status, bool refreshInventory);
	int getEgoItem();
	void setEgoItem(int item);

	int getGlobalIntVar(int var) const { return _globalIntVars[var]; }
	void setGlobalIntVar(int var, int value) { _globalIntVars[var] = value; }
	int getActorLocation(int actor) const { return _actorLocations[actor]; }
	void setActorLocation(int actor, int location) { _actorLocations[actor] = location; }
	bool isActorOnMap(int actor) const { return _actorOnMap[actor] != 0; }
	void setActorOnMap(int actor, bool onMap) { _actorOnMap[actor] = onMap; }
	int getEgoLocationCount(int location, int timeblock) const { return _egoLocationCounts[location][timeblock]; }
	void setEgoLocationCount(int location, int timeblock, int count) { _egoLocationCounts[location][timeblock] = count; }
	void incEgoLocationCount(int location, int timeblock) { _egoLocationCounts[location][timeblock]++; }
	bool wasEgoInLocation(int location) const { return _egoLocationVisited[location] != 0; }
	void setEgoLocationVisited(int location) { _egoLocationVisited[location] = 1; }
	int getInvStatus(int item) const { return _invStatus[item]; }
	int getAdvancedTo() const { return _advancedTo; }
	int getSheepContext() const { return _sheepContext; }
	void printCaseLogic(const ReportScope *parent);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(FlagMgr *object, Persist *persist, int version);
	static FlagMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	friend class StageMgr;

	void initStorage();
	bool runCaseSheep(int noun, int verb, int caseId, bool *outFlag);
	bool nounHasActiveTopicAction(int noun);
	static Common::String makeCaseFunctionName(int caseId);

	static uint8 getChatCountForPersist(int noun);
	static void setChatCountForPersist(int noun, uint8 value);
	static bool getFlagForPersist(int flag);
	static void setFlagForPersist(int flag, bool value);
	static int getActorLocationForPersist(int actor);
	static void setActorLocationForPersist(int actor, int location);
	static uint8 getActorOnMapForPersist(int actor);
	static void setActorOnMapForPersist(int actor, uint8 onMap);
	static uint8 getEgoLocationVisitedForPersist(int location);
	static void setEgoLocationVisitedForPersist(int location, uint8 visited);
	static int getGlobalIntVarForPersist(int var);
	static void setGlobalIntVarForPersist(int var, int value);
	static int getInvStatusForPersist(int item);
	static void setInvStatusForPersist(int item, int status);

	static int persistedLocationToInternal(int location);
	static bool persistChatArray(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, uint8 (*getter)(int), void (*setter)(int, uint8));
	static bool persistFlagArray(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, bool (*getter)(int), void (*setter)(int, bool));
	static bool persistActorLocations(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int (*getter)(int), void (*setter)(int, int));
	static bool persistActorOnMap(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, uint8 (*getter)(int), void (*setter)(int, uint8));
	static bool persistEgoLocationHistory(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, uint8 (*getter)(int), void (*setter)(int, uint8));
	static bool persistGlobalIntVars(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int (*getter)(int), void (*setter)(int, int));
	static bool persistInvStatus(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int (*getter)(int), void (*setter)(int, int));
	static bool persistEgoLocationCounts(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int location);

	int _sheepContext;
	Common::String _sheepCode;
	Common::Array<uint8> _chatCounts;
	uint32 _flags[kFlagWordCount] = {};
	int _actorLocations[kActorCount] = {};
	uint8 _actorOnMap[kActorCount] = {};
	int _egoLocationCounts[kLocationCount][kTimeblockCount] = {};
	uint8 _egoLocationVisited[kLocationCount] = {};
	int _globalIntVars[kIntVarCount] = {};
	Common::StableMap<NVMapKey, uint8> _nvMap;
	int _invStatus[kInvItemCount] = {};
	int _gabeItem;
	int _graceItem;
	int _advancedTo;
};

} // End of namespace Gk3

#endif // GK3_GAME_FLAG_MGR_H
