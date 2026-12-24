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

#ifndef GK3_GAME_ACTION_DATA_H
#define GK3_GAME_ACTION_DATA_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/config.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class ActionParams {
public:
	ActionParams();

	bool persist(Persist *persist, const char *name);
	bool persistFields(Persist *persist);

	Common::String egoTarget;
	int egoApproach;
	Common::String action;
	int talker;
	bool isDefault;
};

class ActionInfo {
public:
	ActionInfo();

	bool hasNoNoun() const;
	bool operator==(const ActionInfo &other) const;
	Common::String toString() const;

	int noun;
	int verb;
	int caseId;
};

class ActionEntry : public ActionInfo {
public:
	ActionEntry();
	ActionEntry(int nounId, int verbId, int caseNumber, const ActionParams &actionParams, bool easySkip);

	bool persist(Persist *persist, const char *name);
	void reset();

	ActionParams params;
	bool allowEasySkip;
};

class CaseSpec {
public:
	CaseSpec();

	bool operator==(const CaseSpec &other) const;
	bool persist(Persist *persist, const char *name);
	Common::String toString() const;

	int caseId;
	Common::String evalString;
};

template<>
struct StdDequeDescribe<ActionEntry> {
	static Common::String describe(const ActionEntry &value) {
		return value.toString();
	}
};

template<>
struct StdDequeDescribe<CaseSpec> {
	static Common::String describe(const CaseSpec &value) {
		return value.toString();
	}
};

class ActionData {
public:
	ActionData();
	explicit ActionData(int dynamicCtor);
	~ActionData();

	void readNvcFiles(const StdDeque<Common::String> *files);
	bool readNvcFile(const char *fileName);
	bool readLogicLine(char *text);
	bool addAction(int noun, int verb, int caseId, const ActionParams *params, bool allowEasySkip);
	int getCurrentNoun();
	int getCurrentVerb();
	int getCurrentCase();
	ActionParams getCurrentParams();
	void advanceCurrent();
	int32 getActionCount();
	void resetCurrent();
	StdDeque<CaseSpec> *getCases() { return &_cases; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ActionData *object, Persist *persist, int version);
	static ActionData *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	bool persistApproaches(Persist *persist, const char *name, int32 kind);

	int _current;
	Common::StableMap<Common::String, int, StringLessNoCase> _approaches;
	StdDeque<ActionEntry> _actions;
	StdDeque<CaseSpec> _cases;
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTION_DATA_H
