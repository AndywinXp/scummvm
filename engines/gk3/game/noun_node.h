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

#ifndef GK3_GAME_NOUN_NODE_H
#define GK3_GAME_NOUN_NODE_H

#include "common/scummsys.h"

#include "gk3/game/script_record.h"

namespace Gk3 {

class ActionEntry;
class ActionParams;
class ClassInfo;
class CountedProgressScreen;
class Persist;
class VerbNode;

class NounNode {
public:
	NounNode(int keyNoun, int sourceNoun, int verbId, int caseNumber, const ActionParams *actionParams);
	explicit NounNode(int dynamicCtor);
	~NounNode();

	void addAction(int sourceNoun, int verbId, int caseNumber, const ActionParams *actionParams);
	void resetCursor();
	int nextVerb();
	int getNextVerbWithAction();
	bool getNextAction(ActionEntry *entry);
	bool findAction(int verbId, ActionEntry *entry);
	bool findActionByCase(int verbId, int caseNumber, ActionEntry *entry);
	int32 collectScripts(ScriptRecordMap *scripts);
	void verifyScripts(CountedProgressScreen *progress, ScriptRecordMap *scripts);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(NounNode *object, Persist *persist, int version);
	static NounNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	int noun;
	VerbNode *verbList;
	NounNode *next;
	int latestVerb;
};

} // End of namespace Gk3

#endif // GK3_GAME_NOUN_NODE_H
