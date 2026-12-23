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

#ifndef GK3_GAME_CONVERSATION_MGR_H
#define GK3_GAME_CONVERSATION_MGR_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/string_less_no_case.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Conversation;
class ConversationData;
class Notify;
class Persist;
class SifData;

class ConversationMgr {
public:
	typedef Common::StableMap<Common::String, ConversationData *, StringLessNoCase> ConversationDataMap;

	ConversationMgr();
	explicit ConversationMgr(int dynamicCtor);
	~ConversationMgr();

	void loadSifConversations(SifData *sifData);
	bool startConversation(const Common::String &label, const Notify *notify);
	void endConversation(const Notify *notify);
	void clearCurrentConversation(Conversation *conversation);
	uint32 getDialogueCameraCount();
	uint32 getDialogueCameraNames(StdDeque<Common::String> *names);
	void addDialogueCamera(const Common::String &name);
	void clearDialogueCameras();
	bool hasPendingNotifies();

	Conversation *getCurrentConversation() const { return _currentConversation; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConversationMgr *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static ConversationMgr *createInstance();
	static ClassInfo *initClassInfo();

private:
	static bool persistConversationMap(Persist *persist, const char *name, ConversationDataMap *map, int32 kind);

	Conversation *_currentConversation;
	ConversationDataMap _conversations;
	StdDeque<Common::String> _dialogueCameras;
};

} // End of namespace Gk3

#endif // GK3_GAME_CONVERSATION_MGR_H
