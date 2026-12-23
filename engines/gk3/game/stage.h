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

#ifndef GK3_GAME_STAGE_H
#define GK3_GAME_STAGE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/std_deque.h"

namespace Gk3 {

class ActionData;
class ClassInfo;
class ConversationMgr;
class Inset;
class InsetData;
class NounList;
class NVCIndex;
class Persist;
class ReportScope;
class Scene;
class SifData;

class Stage {
public:
	Stage(int location, int timeblock);
	explicit Stage(int dynamicCtor);
	~Stage();

	void attachNounNodes();
	bool showInset(const char *name);
	bool hideInset();
	void reportInsets(const ReportScope *parent);

	ConversationMgr *getConversationMgr() const { return _conversations; }
	Common::String getFloorName() const;
	NounList *getNouns() const { return _nouns; }
	ActionData *getActions() const { return _actions; }
	SifData *getSifData() const { return _sifData; }
	NVCIndex *getNVCIndex() const { return _nvcIndex; }
	Scene *getScene() const { return _scene; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Stage *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static Stage *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	NounList *_nouns;
	ActionData *_actions;
	ConversationMgr *_conversations;
	SifData *_sifData;
	NVCIndex *_nvcIndex;
	Scene *_scene;
	Inset *_inset;
	StdDeque<InsetData *> _insetColl;
};

} // End of namespace Gk3

#endif // GK3_GAME_STAGE_H
