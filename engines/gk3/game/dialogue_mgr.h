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

#ifndef GK3_GAME_DIALOGUE_MGR_H
#define GK3_GAME_DIALOGUE_MGR_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/broadcast_target.h"
#include "gk3/game/dialogue_cam_spec.h"
#include "gk3/game/dialogue_key.h"
#include "gk3/game/dialogue_map.h"
#include "gk3/game/listener_spec.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class DialogueLine;
class DialogueSeq;
class Notify;
class Persist;

class DialogueMgr : public BroadcastTarget {
public:
	typedef Common::StableMap<DialogueKey, DialogueMap> LinesPlayedMap;

	explicit DialogueMgr(char language);
	explicit DialogueMgr(int dynamicCtor);
	~DialogueMgr() override;

	void onGameProgressEvent(int value) override;

	void playDialogue(const char *lineId, const Notify *notify, int numLines, bool doFidgets);
	void continueDialogue(const Notify *notify, int numLines, bool doFidgets);
	static bool startConversation(const Common::String &conversationName, const Notify *notify);
	void endConversation(const Notify *notify);
	void recordLinePlayed(const char *lineId);
	void setSpeakerActor(const char *lineId, Actor *actor);
	void setSpeakerNoun(const char *lineId, int noun);
	void clearSpeaker(const char *lineId);
	void setSpeaker(const char *lineId, int noun, Actor *actor);
	void setCaption(const char *lineId, const char *text);
	void performCue(const char *lineId);
	bool addSeq(DialogueSeq *seq);
	bool addLine(DialogueLine *line);
	void removeSeq(DialogueSeq *seq);
	void removeLine(DialogueLine *line);
	void deleteAllLines();
	DialogueLine *findLine(const char *lineId);
	bool hasLinePlayed(int noun, int verb, int caseId, bool egoIsGabe);
	void clearLinesPlayed();
	Common::String makeLineId(const char *lineId);
	static bool advanceLineId(Common::String *lineId, int delta);

	bool isSequencePlaying() const { return _sequencePlaying; }
	void setSequencePlaying(bool playing) { _sequencePlaying = playing; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DialogueMgr *object, Persist *persist, int version);
	static DialogueMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	static bool persistLinesPlayed(Persist *persist, const char *name, LinesPlayedMap *map, int32 kind);

	Common::String _line;
	char _language;
	Common::String _currentConversation;
	StdDeque<DialogueCamSpec> _dialogueCams;
	StdDeque<ListenerSpec> _listeners;
	DialogueKey _dlgKey;
	LinesPlayedMap _linesPlayed;
	StdDeque<DialogueSeq *> _seqs;
	StdDeque<DialogueLine *> _lines;
	bool _sequencePlaying;
};

} // End of namespace Gk3

#endif // GK3_GAME_DIALOGUE_MGR_H
