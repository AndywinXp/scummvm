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

#ifndef GK3_GAME_NOUN_H
#define GK3_GAME_NOUN_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/script_record.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ActionData;
class ActionEntry;
class ActionParams;
class ClassInfo;
class CountedProgressScreen;
class NounNode;
class Persist;

class NounObject {
public:
	NounObject(int nounId, const Common::String &nounName, int defaultVerb);
	explicit NounObject(int dynamicCtor);
	~NounObject();

	bool operator==(const NounObject &other) const;

	void setMyScript(NounNode *script);
	int nextVerb();
	bool hasMyScript() const;
	bool hasActiveAction();
	bool hasActiveTopicAction();
	void resetVerbCursor();
	bool getNextAction(ActionEntry *entry);
	bool findAction(int verb, ActionEntry *entry);
	bool findActionByCase(int verb, int caseId, ActionEntry *entry);
	bool hasAction(int verb);
	int getDefaultVerb();
	int32 collectScripts(ScriptRecordMap *scripts);
	void verifyScripts(CountedProgressScreen *progress, ScriptRecordMap *scripts);
	Common::String toString() const;

	int getId() const { return _noun; }
	const char *getName() const { return _name.c_str(); }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(NounObject *object, Persist *persist, int version);
	static NounObject *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	NounNode *_myScript;
	Common::String _name;
	int _noun;
	int _defaultVerb;
};

template<>
struct StdDequeCompare<NounObject *> {
	static bool same(NounObject *first, NounObject *second) {
		return *first == *second;
	}
};

template<>
struct StdDequeDescribe<NounObject *> {
	static Common::String describe(NounObject *const &value) {
		return value->toString();
	}
};

class NounList {
public:
	NounList();
	explicit NounList(int dynamicCtor);
	~NounList();

	int addNoun(int noun, const char *name, int defaultVerb = 0);
	int addDynamicNoun(const char *name, int defaultVerb = 0);
	void setNounScript(int noun, NounNode *script);
	void setCurrentNounScript(NounNode *script);
	int getCurrentNounId();
	int getCurrentDefaultVerb();
	void nextNoun();
	int32 getCount();
	void resetCursor();
	int getNounIdByName(const char *name);
	NounObject *findNounByName(const Common::String &name);
	NounObject *findNounById(int noun);
	int32 collectScripts(ScriptRecordMap *scripts);
	void verifyScripts(CountedProgressScreen *progress, ScriptRecordMap *scripts);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(NounList *object, Persist *persist, int version);
	static NounList *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int _current;
	int _lastNoun;
	StdDeque<NounObject *> _nounList;
};

class NVMapKey {
public:
	NVMapKey();

	bool operator<(const NVMapKey &other) const;
	bool persist(Persist *persist, const char *name);

	int noun;
	int verb;
	bool egoIsGabe;
};

class NVCIndex {
public:
	explicit NVCIndex(ActionData *actions);
	explicit NVCIndex(int dynamicCtor);
	~NVCIndex();

	void build(ActionData *actions);
	NounNode *findNounNode(int noun);
	void addAction(int keyNoun, int sourceNoun, int verb, int caseId, const ActionParams *params);
	void clear();
	bool persist(Persist *persist, const char *name);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(NVCIndex *object, Persist *persist, int version);
	static NVCIndex *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	void initMembers();

	NounNode *_nounList;
};

} // End of namespace Gk3

#endif // GK3_GAME_NOUN_H
