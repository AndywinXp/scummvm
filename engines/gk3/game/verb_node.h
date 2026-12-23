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

#ifndef GK3_GAME_VERB_NODE_H
#define GK3_GAME_VERB_NODE_H

#include "common/scummsys.h"

namespace Gk3 {

class ActionEntry;
class ActionParams;
class CaseNode;
class ClassInfo;
class Persist;

class VerbNode {
public:
	VerbNode(int nounId, int verbId, int caseNumber, const ActionParams *actionParams);
	explicit VerbNode(int dynamicCtor);
	~VerbNode();

	bool hasActiveCase();
	void addCase(int nounId, int caseNumber, const ActionParams *actionParams);
	bool getActiveCase(ActionEntry *entry);
	bool getCase(int caseNumber, ActionEntry *entry);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(VerbNode *object, Persist *persist, int version);
	static VerbNode *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	int noun;
	int verb;
	CaseNode *caseList;
	VerbNode *next;
};

} // End of namespace Gk3

#endif // GK3_GAME_VERB_NODE_H
