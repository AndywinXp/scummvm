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

#ifndef GK3_GAME_CONVERSATION_H
#define GK3_GAME_CONVERSATION_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/game/camera.h"
#include "gk3/game/listener_spec.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class Actor;
class ClassInfo;
class ConversationData;
class DialogueSeq;
class Notify;
class Persist;
class SifData;

class Conversation : public GNotifyTarget {
public:
	explicit Conversation(ConversationData *data);
	explicit Conversation(int dynamicCtor);
	~Conversation() override;

	void onNotifyTarget(int code) override;

	void begin(const Notify *notify);
	void end(const Notify *notify);
	void finishBegin();
	void finishEnd();

	ConversationData *getData() const { return _data; }
	int getNotifyCount() const { return _notifyCount; }
	bool isEntering() const { return _entering; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Conversation *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static Conversation *createInstance();
	static ClassInfo *initClassInfo();

private:
	ConversationData *_data;
	int _notifyCount;
	bool _entering;
	bool _pending;
	Notify _beginNotify;
	Notify _endNotify;
};

class ConversationData {
public:
	explicit ConversationData(const Common::String &label);
	explicit ConversationData(int dynamicCtor);
	~ConversationData();

	void addCamera(const DialogueCamSpec &spec);
	void addListener(const ListenerSpec &spec);
	uint32 getCameraNames(StdDeque<Common::String> *names);

	const Common::String &getLabel() const { return _label; }
	const Common::String &getFinalCam() const { return _finalCam; }
	const Common::String &getInitialCam() const { return _initialCam; }
	StdDeque<DialogueCamSpec> *getCameras() { return &_cameras; }
	StdDeque<ListenerSpec> *getListeners() { return &_listeners; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConversationData *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ConversationData *createInstance();
	static ClassInfo *initClassInfo();

private:
	Common::String _label;
	Common::String _finalCam;
	Common::String _initialCam;
	StdDeque<DialogueCamSpec> _cameras;
	StdDeque<ListenerSpec> _listeners;
};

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
	static void operator delete(void *block);
	static ConversationMgr *createInstance();
	static ClassInfo *initClassInfo();

private:
	static bool persistConversationMap(Persist *persist, const char *name, ConversationDataMap *map, int32 kind);

	Conversation *_currentConversation;
	ConversationDataMap _conversations;
	StdDeque<Common::String> _dialogueCameras;
};

class ConversationNotifyCode {
public:
	ConversationNotifyCode(uint32 actorNounId, bool isBegin);
	explicit ConversationNotifyCode(int rawCode);

	uint32 code;
};

class DialogueKey {
public:
	DialogueKey();
	DialogueKey(int nounId, int verbId, int caseNumber, bool ego);

	bool persist(Persist *persist, const char *name);
	bool operator==(const DialogueKey &other) const;
	bool operator<(const DialogueKey &other) const;

	int noun;
	int verb;
	int caseId;
	bool egoIsGabe;
};

class DialogueLine : public GNotifyTarget {
public:
	DialogueLine(const Common::String &lineId, const Notify *externalNotify, bool doFidgets);
	explicit DialogueLine(int dynamicCtor);
	~DialogueLine() override;

	void onNotifyTarget(int code) override;

	bool start();
	void stop();
	void sendExternalNotify();
	void setSpeaker(int noun, Actor *actor);
	void setCaption(const char *text);
	bool isSameLine(const DialogueLine *other) const;

	const Common::String &getLine() const { return _line; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DialogueLine *object, Persist *persist, int version);
	static DialogueLine *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _line;
	Actor *_actor;
	int _noun;
	bool _doFidgets;
	Notify _externalNotify;
	uint32 _captionHandle;
};

class DialogueMap {
public:
	DialogueMap();

	bool persist(Persist *persist, const char *name);
	int addLine(const char *lineId);

	char licensePlate[16];
	int current;
	uint32 lines;
};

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
	static void operator delete(void *block);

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

class DialogueSeq : public GNotifyTarget {
public:
	DialogueSeq(const Common::String &lineId, const Notify *externalNotify, int linesLeft, bool doFidgets);
	explicit DialogueSeq(int dynamicCtor);
	~DialogueSeq() override;

	void onNotifyTarget(int code) override;

	bool start();
	void stop();
	bool isSameSequence(const DialogueSeq *other) const;

	int getLinesLeft() const { return _linesLeft; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DialogueSeq *object, Persist *persist, int version);
	static DialogueSeq *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _line;
	int _linesLeft;
	bool _doFidgets;
	Notify _externalNotify;
};

} // End of namespace Gk3

#endif // GK3_GAME_CONVERSATION_H
