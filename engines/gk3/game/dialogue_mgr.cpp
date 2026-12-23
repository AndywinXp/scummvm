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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/dialogue_line.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/dialogue_seq.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

static const char *const kLineIdAlphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const int kGabrielNoun = 507;

DialogueMgr::DialogueMgr(char language) {
	_language = language;
	_sequencePlaying = false;
	g_engine->getApp()->getInterfaceMgr()->_globalLayer->addBroadcastTargetLast(this, true);
}

DialogueMgr::DialogueMgr(int dynamicCtor) : BroadcastTarget(dynamicCtor) {
	_language = 0;
	_sequencePlaying = false;
}

DialogueMgr::~DialogueMgr() {
	g_engine->getApp()->getInterfaceMgr()->_globalLayer->removeBroadcastTarget(this);

	for (uint32 i = 0; i < _seqs.size(); i++)
		delete _seqs[i];

	for (uint32 i = 0; i < _lines.size(); i++)
		delete _lines[i];

	_lines.clear();
	_seqs.clear();
}

DialogueMgr *DialogueMgr::createInstance() {
	return new DialogueMgr(0);
}

void DialogueMgr::serializeFieldsCallback(DialogueMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DialogueMgr::serializeFields(Persist *persist, int version) {
	const char defaultDialogueLanguage = 0;
	const bool defaultFalse = false;

	Persist::persistString(persist, "mLine", &_line);
	Persist::persistValue(persist, "mLanguage", &_language, &defaultDialogueLanguage);
	Persist::persistString(persist, "mCurrentConversation", &_currentConversation);
	persist->persistDeque("mDialogueCams", &_dialogueCams, 1);
	persist->persistDeque("mListeners", &_listeners, 1);
	_dlgKey.persist(persist, "mDlgKey");
	persistLinesPlayed(persist, "mLinesPlayed", &_linesPlayed, 1);
	persist->persistPointerDeque("mSeqs", &_seqs, false, "DialogueSeq");
	persist->persistPointerDeque("mLines", &_lines, false, "DialogueLine");
	Persist::persistBool(persist, "mSequencePlaying", &_sequencePlaying, &defaultFalse);
}

bool DialogueMgr::persistLinesPlayed(Persist *persist, const char *name, LinesPlayedMap *map, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultCurrentIndex = 0;
	Common::String countKey = scope.getName() + "-count";
	DialogueKey key;
	DialogueMap value;

	if (persist->isSaving()) {
		int32 count = map->size();
		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		int32 index = 0;

		for (LinesPlayedMap::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			key = it->first;
			if (!key.persist(persist, (base + "-key").c_str()))
				result = false;

			if (!it->second.persist(persist, (base + "-value").c_str()))
				result = false;

			index++;
		}
	} else {
		int32 count = 0;
		if (!Persist::persistCurrentIndex(persist, countKey.c_str(), &count))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			if (!key.persist(persist, (base + "-key").c_str()))
				result = false;

			if (!value.persist(persist, (base + "-value").c_str()))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

Common::String DialogueMgr::makeLineId(const char *lineId) {
	uint32 length = strlen(lineId);
	if (length != 10 && length != 11 && Gk3Engine::isDeveloperMode())
		warning("DialogueMgr::makeLineId(): invalid dialogue format: %s", lineId);

	if (length == 11) {
		if (toupper(_language) != toupper(lineId[0]) && Gk3Engine::isDeveloperMode())
			warning("DialogueMgr::makeLineId(): attempting to use localized dialogue of a different language: %s", lineId);

		return Common::String(lineId);
	}

	return Common::String(_language) + lineId;
}

bool DialogueMgr::advanceLineId(Common::String *lineId, int delta) {
	if (lineId->empty())
		return false;

	uint32 last = lineId->size() - 1;
	const char *found = strchr(kLineIdAlphabet, toupper((*lineId)[last]));
	if (!found) {
		warning("DialogueMgr::advanceLineId(): the last character of '%s' is not a line number", lineId->c_str());
		(*lineId)[last] = '\0';
		return true;
	}

	int32 position = (int32)(found - kLineIdAlphabet) + delta;
	if (position < 0 || position >= 37)
		(*lineId)[last] = '\0';
	else
		(*lineId)[last] = kLineIdAlphabet[position];

	return true;
}

void DialogueMgr::playDialogue(const char *lineId, const Notify *notify, int numLines, bool doFidgets) {
	Notify pendingNotify(notify);
	App *app = g_engine->getApp();

	_line = makeLineId(lineId);

	const ActionEntry *action = app->getActionMgr()->getCurrentAction();

	_dlgKey.noun = action->noun;
	_dlgKey.verb = action->verb;
	_dlgKey.caseId = action->caseId;
	_dlgKey.egoIsGabe = app->getStageMgr()->getEgo() == kGabrielNoun;

	if (_dlgKey.noun != 0)
		_linesPlayed[_dlgKey] = DialogueMap();

	Notify moved(&pendingNotify);
	DialogueSeq *seq = new DialogueSeq(_line, &moved, numLines, doFidgets);
	if (addSeq(seq)) {
		if (seq->start())
			advanceLineId(&_line, numLines);
		else
			removeSeq(seq);
	} else {
		delete seq;
	}

	pendingNotify.postAndAssign(nullptr);
}

void DialogueMgr::continueDialogue(const Notify *notify, int numLines, bool doFidgets) {
	Notify pendingNotify(notify);

	if (_line.empty()) {
		if (Gk3Engine::isDeveloperMode())
			warning("DialogueMgr::continueDialogue(): no dialogue specified for ContinueDialogue()");
	} else {
		Notify moved(&pendingNotify);
		DialogueSeq *seq = new DialogueSeq(_line, &moved, numLines, doFidgets);
		if (addSeq(seq)) {
			if (seq->start())
				advanceLineId(&_line, numLines);
			else
				removeSeq(seq);
		} else {
			delete seq;
		}
	}

	pendingNotify.postAndAssign(nullptr);
}

bool DialogueMgr::startConversation(const Common::String &conversationName, const Notify *notify) {
	Notify pendingNotify(notify);
	Notify moved(&pendingNotify);
	Stage *stage = g_engine->getApp()->getStageMgr()->getStage();
	bool started = stage->getConversationMgr()->startConversation(conversationName, &moved);

	pendingNotify.postAndAssign(nullptr);
	return started;
}

void DialogueMgr::endConversation(const Notify *notify) {
	Notify pendingNotify(notify);

	_line.clear();

	Notify moved(&pendingNotify);
	Stage *stage = g_engine->getApp()->getStageMgr()->getStage();

	stage->getConversationMgr()->endConversation(&moved);
	pendingNotify.postAndAssign(nullptr);
}

void DialogueMgr::recordLinePlayed(const char *lineId) {
	if (_dlgKey.noun != 0) {
		LinesPlayedMap::iterator it = _linesPlayed.find(_dlgKey);
		if (it != _linesPlayed.end())
			it->second.addLine(lineId);
	}
}

void DialogueMgr::setSpeakerActor(const char *lineId, Actor *actor) {
	setSpeaker(lineId, 0, actor);
}

void DialogueMgr::setSpeakerNoun(const char *lineId, int noun) {
	setSpeaker(lineId, noun, nullptr);
}

void DialogueMgr::clearSpeaker(const char *lineId) {
	setSpeaker(lineId, 0, nullptr);
}

void DialogueMgr::setSpeaker(const char *lineId, int noun, Actor *actor) {
	DialogueLine *line = findLine(lineId);
	if (line)
		line->setSpeaker(noun, actor);
	else if (Gk3Engine::isDeveloperMode())
		warning("DialogueMgr::setSpeaker(): cannot set speaker. Line %s not currently playing", lineId);
}

void DialogueMgr::setCaption(const char *lineId, const char *text) {
	DialogueLine *line = findLine(lineId);
	if (line)
		line->setCaption(text);
	else if (Gk3Engine::isDeveloperMode())
		warning("DialogueMgr::setCaption(): cannot set caption. Line %s not currently playing", lineId);
}

void DialogueMgr::performCue(const char *lineId) {
	DialogueLine *line = findLine(lineId);
	if (line)
		line->sendExternalNotify();
	else if (Gk3Engine::isDeveloperMode())
		warning("DialogueMgr::performCue(): cannot perform cue. Line %s not currently playing", lineId);
}

bool DialogueMgr::addSeq(DialogueSeq *seq) {
	for (uint32 i = 0; i < _seqs.size(); i++) {
		if (_seqs[i]->isSameSequence(seq))
			return false;
	}

	_seqs.push_back(seq);
	return true;
}

bool DialogueMgr::addLine(DialogueLine *line) {
	for (uint32 i = 0; i < _lines.size(); i++) {
		if (_lines[i]->isSameLine(line))
			return false;
	}

	_lines.push_back(line);
	return true;
}

void DialogueMgr::removeSeq(DialogueSeq *seq) {
	for (uint32 i = 0; i < _seqs.size(); i++) {
		if (_seqs[i] == seq) {
			delete _seqs[i];
			_seqs.remove_at(i);
			break;
		}
	}
}

void DialogueMgr::removeLine(DialogueLine *line) {
	for (uint32 i = 0; i < _lines.size(); i++) {
		if (_lines[i] == line) {
			delete _lines[i];
			_lines.remove_at(i);
			break;
		}
	}
}

void DialogueMgr::deleteAllLines() {
	for (uint32 i = 0; i < _lines.size(); i++)
		delete _lines[i];

	_lines.clear();
}

DialogueLine *DialogueMgr::findLine(const char *lineId) {
	for (uint32 i = 0; i < _lines.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(lineId, _lines[i]->getLine().c_str()))
			return _lines[i];
	}

	return nullptr;
}

bool DialogueMgr::hasLinePlayed(int noun, int verb, int caseId, bool egoIsGabe) {
	DialogueKey key(noun, verb, caseId, egoIsGabe);
	return _linesPlayed.find(key) != _linesPlayed.end();
}

void DialogueMgr::clearLinesPlayed() {
	_linesPlayed.clear();
}

void DialogueMgr::onGameEvent(int value) {
	if (value == 4) {
		if (_lines.size() != 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("DialogueMgr::onGameEvent(): error in script. Scene Exit before dialogue completed");

			for (uint32 i = 0; i < _seqs.size(); i++)
				_seqs[i]->stop();

			for (uint32 i = 0; i < _lines.size(); i++)
				_lines[i]->stop();

			for (uint32 i = 0; i < _seqs.size(); i++)
				delete _seqs[i];

			for (uint32 i = 0; i < _lines.size(); i++)
				delete _lines[i];

			_seqs.clear();
			_lines.clear();
			_sequencePlaying = false;
		}
	} else if (value == 8) {
		for (uint32 i = 0; i < _seqs.size(); i++) {
			if (_seqs[i]->getLinesLeft() != 0) {
				if (Gk3Engine::isDeveloperMode())
					warning("DialogueMgr::onGameEvent(): error in script. Action ended before dialogue completed");

				break;
			}
		}
	}
}

} // End of namespace Gk3
