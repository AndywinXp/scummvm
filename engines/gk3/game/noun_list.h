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

#ifndef GK3_GAME_NOUN_LIST_H
#define GK3_GAME_NOUN_LIST_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/noun_object.h"
#include "gk3/game/script_record.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class CountedProgressScreen;
class NounNode;
class Persist;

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

private:
	int _current;
	int _lastNoun;
	StdDeque<NounObject *> _nounList;
};

} // End of namespace Gk3

#endif // GK3_GAME_NOUN_LIST_H
