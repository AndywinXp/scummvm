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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify_targets.h"
#include "gk3/events/events.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/camera.h"
#include "gk3/game/control_nodes.h"
#include "gk3/game/conversation.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const char *const kLineIdAlphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const int kGabrielNoun = 507;

DialogueCamSpec::DialogueCamSpec() {
	isFinal = false;
	isInitial = false;
}

bool DialogueCamSpec::persist(Persist *persist, const char *name) {
	const bool defaultFalse = false;

	persist->beginObject(name);
	spec.persistFields(persist);

	bool result = Persist::persistString(persist, "dialogue", &dialogue);

	if (!Persist::persistBool(persist, "final", &isFinal, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "initial", &isInitial, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool DialogueCamSpec::operator==(const DialogueCamSpec &other) const {
	return spec == other.spec;
}

DialogueKey::DialogueKey() {
	noun = 0;
	verb = 0;
	caseId = 0;
	egoIsGabe = false;
}

DialogueKey::DialogueKey(int nounId, int verbId, int caseNumber, bool ego) {
	noun = nounId;
	verb = verbId;
	caseId = caseNumber;
	egoIsGabe = ego;
}

bool DialogueKey::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const int defaultCase = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistNounText("n", &noun, &defaultNoun);

	if (!persist->persistVerbText("v", &verb, &defaultVerb))
		result = false;

	if (!persist->persistCaseText("c", &caseId, &defaultCase))
		result = false;

	if (!Persist::persistBool(persist, "egoIsGabe", &egoIsGabe, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool DialogueKey::operator==(const DialogueKey &other) const {
	return noun == other.noun && verb == other.verb && caseId == other.caseId && egoIsGabe == other.egoIsGabe;
}

bool DialogueKey::operator<(const DialogueKey &other) const {
	if (noun >= other.noun) {
		if (noun != other.noun)
			return false;

		if (verb >= other.verb) {
			if (verb != other.verb)
				return false;

			if (caseId >= other.caseId && (caseId != other.caseId || !egoIsGabe || other.egoIsGabe))
				return false;
		}
	}

	return true;
}

DialogueMap::DialogueMap() {
	memset(licensePlate, 0, sizeof(licensePlate));
	current = 0;
	lines = 0;
}

bool DialogueMap::persist(Persist *persist, const char *name) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->beginObject(name);

	bool result = persist->persistCharBuffer("licensePlate", licensePlate, 16, false);

	if (!Persist::persistValue(persist, "current", &current, &defaultZeroInt))
		result = false;

	if (!Persist::persistValue(persist, "lines", &lines, &defaultZeroUnsigned))
		result = false;

	persist->endObject();
	return result;
}

int DialogueMap::addLine(const char *lineId) {
	int32 plateLength = (int32)strlen(licensePlate);
	int32 lineLength = (int32)strlen(lineId);
	bool first = false;

	if (lineLength <= 0) {
		warning("DialogueMap::addLine(): empty line id");
		return 0;
	}

	if (plateLength <= 0) {
		Common::strlcpy(licensePlate, lineId, sizeof(licensePlate));
		plateLength = (int32)strlen(licensePlate);
		first = true;
	} else if (Gk3Engine::isDeveloperMode() && strncmp(licensePlate, lineId, plateLength - 1) != 0) {
		warning("DialogueMap::addLine(): mismatched licence plates in DialogueMap: %s and %s", licensePlate, lineId);
	}

	char last = lineId[lineLength - 1];
	int32 number = (last >= '0' && last <= '9') ? last - '0' : last - 55;

	if (first)
		licensePlate[plateLength - 1] = '\0';

	uint32 bit = 1u << ((number - 1) & 31);

	lines |= bit;
	return (int)bit;
}

DialogueLine::DialogueLine(const Common::String &lineId, const Notify *externalNotify, bool doFidgets) {
	ClassInfo::registerObject("DialogueLine", this);
	_line = lineId;
	_doFidgets = doFidgets;
	_actor = nullptr;
	_noun = 0;
	_externalNotify.assignFrom(externalNotify);
	_externalNotify.setAutoSend(false);
	_captionHandle = 0;
}

DialogueLine::DialogueLine(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("DialogueLine", this);
	_actor = nullptr;
	_noun = 0;
	_doFidgets = false;
	_captionHandle = 0;
}

DialogueLine::~DialogueLine() {
	ClassInfo::unregisterObject("DialogueLine", this);

	if (_actor && _doFidgets)
		_actor->queueFidget(1);

	if (_captionHandle)
		g_engine->getApp()->getLayerMgr()->getCaptionMgr()->startCaptionTimer(_captionHandle, 1000, true);

	_externalNotify.postAndAssign(nullptr);
}

ClassInfo *DialogueLine::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("DialogueLine", 2, 56, 500, reinterpret_cast<CreateInstanceFunction>(&DialogueLine::createInstance), reinterpret_cast<PersistCallbackFunction>(&DialogueLine::serializeFieldsCallback), nullptr, 1, parents);
}

void *DialogueLine::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DialogueLine", kInstanceKindHeap);
}

void DialogueLine::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

DialogueLine *DialogueLine::createInstance() {
	return new DialogueLine(0);
}

void DialogueLine::serializeFieldsCallback(DialogueLine *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DialogueLine::serializeFields(Persist *persist, int version) {
	const int defaultNounNone = 0;
	const bool defaultFalse = false;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistString(persist, "mLine", &_line);
	persist->persistInstanceReference("mActor", (void **)&_actor, ClassInfo::findByName("Actor"));
	persist->persistNounText("mNoun", &_noun, &defaultNounNone);
	Persist::persistBool(persist, "mbDoFidgets", &_doFidgets, &defaultFalse);
	_externalNotify.persist(persist, "mExternalNotify");
	Persist::persistValue(persist, "mCaptionHandle", &_captionHandle, &defaultZeroUnsigned);
}

bool DialogueLine::start() {
	Animator *animator = g_engine->getApp()->getAnimator();
	int anim = g_engine->loadAnimHandle(_line.c_str(), 2, 0);
	Notify lineNotify(this, 1);
	return animator->startAnim(anim, false, &lineNotify, false, false, false);
}

void DialogueLine::stop() {
	int anim = g_engine->loadAnimHandle(_line.c_str(), 2, 0);

	g_engine->getApp()->getAnimator()->stopAnim(anim, 0xFFFF, false);
	_actor = nullptr;
}

void DialogueLine::onNotifyTarget(int code) {
	_externalNotify.postAndClear();
	g_engine->getApp()->getDialogueMgr()->removeLine(this);
}

void DialogueLine::sendExternalNotify() {
	_externalNotify.postAndClear();
}

void DialogueLine::setSpeaker(int noun, Actor *actor) {
	_noun = noun;
	_actor = actor;

	if (actor && _doFidgets)
		actor->queueFidget(2);
}

void DialogueLine::setCaption(const char *text) {
	int speaker = 0;

	if (_actor) {
		speaker = _actor->getNoun();
	} else {
		speaker = _noun;
		if (!speaker)
			speaker = g_engine->getApp()->getStageMgr()->getEgo();
	}

	_captionHandle = g_engine->getApp()->getLayerMgr()->getCaptionMgr()->addCaption(text, speaker);
}

bool DialogueLine::isSameLine(const DialogueLine *other) const {
	return Gk3Engine::stringsEqualIgnoreCase(_line.c_str(), other->_line.c_str());
}

DialogueSeq::DialogueSeq(const Common::String &lineId, const Notify *externalNotify, int linesLeft, bool doFidgets) {
	ClassInfo::registerObject("DialogueSeq", this);
	_line = lineId;
	_linesLeft = linesLeft;
	_doFidgets = doFidgets;
	_externalNotify.assignFrom(externalNotify);
	_externalNotify.setAutoSend(false);
}

DialogueSeq::DialogueSeq(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("DialogueSeq", this);
	_linesLeft = 0;
	_doFidgets = false;
}

DialogueSeq::~DialogueSeq() {
	ClassInfo::unregisterObject("DialogueSeq", this);
	_externalNotify.postAndAssign(nullptr);
}

ClassInfo *DialogueSeq::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("DialogueSeq", 2, 48, 500, reinterpret_cast<CreateInstanceFunction>(&DialogueSeq::createInstance), reinterpret_cast<PersistCallbackFunction>(&DialogueSeq::serializeFieldsCallback), nullptr, 1, parents);
}

void *DialogueSeq::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DialogueSeq", kInstanceKindHeap);
}

void DialogueSeq::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

DialogueSeq *DialogueSeq::createInstance() {
	return new DialogueSeq(0);
}

void DialogueSeq::serializeFieldsCallback(DialogueSeq *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DialogueSeq::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	Persist::persistString(persist, "mLine", &_line);
	Persist::persistValue(persist, "mLinesLeft", &_linesLeft, &defaultZeroInt);
	Persist::persistBool(persist, "mbDoFidgets", &_doFidgets, &defaultFalse);
	_externalNotify.persist(persist, "mExternalNotify");
}

bool DialogueSeq::start() {
	DialogueMgr *dialogueMgr = g_engine->getApp()->getDialogueMgr();
	Notify lineNotify(this, 1);
	DialogueLine *line = new DialogueLine(_line, &lineNotify, _doFidgets);
	if (dialogueMgr->addLine(line)) {
		if (line->start()) {
			dialogueMgr->setSequencePlaying(true);
			Gk3Engine::sendEventToInterface(GameProgressEvent::create(9));
			return true;
		}

		dialogueMgr->removeLine(line);
	} else {
		delete line;
	}

	return false;
}

void DialogueSeq::stop() {
}

void DialogueSeq::onNotifyTarget(int code) {
	DialogueMgr *dialogueMgr = g_engine->getApp()->getDialogueMgr();

	_linesLeft--;

	if (_linesLeft > 0 && DialogueMgr::advanceLineId(&_line, 1)) {
		Notify lineNotify(this, 1);
		DialogueLine *line = new DialogueLine(_line, &lineNotify, _doFidgets);
		if (dialogueMgr->addLine(line)) {
			if (line->start())
				return;

			dialogueMgr->removeLine(line);
		} else {
			delete line;
		}
	}

	_externalNotify.postAndClear();
	dialogueMgr->setSequencePlaying(false);
	Gk3Engine::sendEventToInterface(GameProgressEvent::create(10));
	dialogueMgr->removeSeq(this);
}

bool DialogueSeq::isSameSequence(const DialogueSeq *other) const {
	return _line.equalsIgnoreCase(other->_line);
}

DialogueMgr::DialogueMgr(char language) {
	ClassInfo::registerObject("DialogueMgr", this);
	_language = language;
	_sequencePlaying = false;
	g_engine->getApp()->getInterfaceMgr()->_globalLayer->addBroadcastTargetLast(this, true);
}

DialogueMgr::DialogueMgr(int dynamicCtor) : BroadcastTarget(dynamicCtor) {
	ClassInfo::registerObject("DialogueMgr", this);
	_language = 0;
	_sequencePlaying = false;
}

DialogueMgr::~DialogueMgr() {
	ClassInfo::unregisterObject("DialogueMgr", this);
	g_engine->getApp()->getInterfaceMgr()->_globalLayer->removeBroadcastTarget(this);

	for (uint32 i = 0; i < _seqs.size(); i++)
		delete _seqs[i];

	for (uint32 i = 0; i < _lines.size(); i++)
		delete _lines[i];

	_lines.clear();
	_seqs.clear();
}

ClassInfo *DialogueMgr::initClassInfo() {
	static const char *const parents[] = {"BroadcastTarget"};

	return new ClassInfo("DialogueMgr", 2, 276, 200, reinterpret_cast<CreateInstanceFunction>(&DialogueMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&DialogueMgr::serializeFieldsCallback), nullptr, 1, parents);
}

void *DialogueMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DialogueMgr", kInstanceKindHeap);
}

void DialogueMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

void DialogueMgr::onGameProgressEvent(int value) {
	if (value == 4) {
		if (_lines.size() != 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("DialogueMgr::onGameProgressEvent(): error in script. Scene Exit before dialogue completed");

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
					warning("DialogueMgr::onGameProgressEvent(): error in script. Action ended before dialogue completed");

				break;
			}
		}
	}
}

DlgNode::DlgNode(const char *dialogue) : ScrNode(kScrNodeDlg), _dialogue(dialogue) {
	ClassInfo::registerObject("DlgNode", this);
}

DlgNode::DlgNode(uint32 dynamicCtor) : ScrNode(dynamicCtor) {
	ClassInfo::registerObject("DlgNode", this);
}

DlgNode::~DlgNode() {
	ClassInfo::unregisterObject("DlgNode", this);
}

ClassInfo *DlgNode::initClassInfo() {
	static const char *const parents[] = {"ScrNode"};

	return new ClassInfo("DlgNode", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&DlgNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&DlgNode::serializeFieldsCallback), nullptr, 1, parents);
}

void *DlgNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DlgNode", kInstanceKindHeap);
}

void DlgNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

DlgNode *DlgNode::createInstance() {
	return new DlgNode(0u);
}

void DlgNode::serializeFieldsCallback(DlgNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DlgNode::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mDlg", &_dialogue);
}

} // End of namespace Gk3
