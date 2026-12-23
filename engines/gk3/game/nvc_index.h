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

#ifndef GK3_GAME_NVC_INDEX_H
#define GK3_GAME_NVC_INDEX_H

#include "common/scummsys.h"

namespace Gk3 {

class ActionData;
class ActionParams;
class ClassInfo;
class NounNode;
class Persist;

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

private:
	void initMembers();

	NounNode *_nounList;
};

} // End of namespace Gk3

#endif // GK3_GAME_NVC_INDEX_H
