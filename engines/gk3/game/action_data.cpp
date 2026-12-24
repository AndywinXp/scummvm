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

#include "common/array.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/game/action_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/verb.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/resources/streams.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const int32 kNvcLineBufferSize = 5000;

ActionParams::ActionParams() {
	egoApproach = 0;
	talker = 0;
	isDefault = false;
}

bool ActionParams::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = persistFields(persist);

	persist->endObject();
	return result;
}

bool ActionParams::persistFields(Persist *persist) {
	const int defaultApproach = 0;
	const int defaultNoun = 0;
	const bool defaultFalse = false;

	bool result = Persist::persistString(persist, "egoTarget", &egoTarget);

	if (!persist->persistApproachText("egoApproach", &egoApproach, &defaultApproach))
		result = false;

	if (!Persist::persistString(persist, "action", &action))
		result = false;

	if (!persist->persistNounText("talker", &talker, &defaultNoun))
		result = false;

	if (!Persist::persistBool(persist, "isDefault", &isDefault, &defaultFalse))
		return false;

	return result;
}

ActionInfo::ActionInfo() {
	noun = 0;
	verb = 0;
	caseId = 0;
}

bool ActionInfo::hasNoNoun() const {
	return noun == 0;
}

bool ActionInfo::operator==(const ActionInfo &other) const {
	return noun == other.noun && verb == other.verb && caseId == other.caseId;
}

Common::String ActionInfo::toString() const {
	return Common::String::format("ActionInfo %s:%s:%s", Gk3Engine::nounToString(noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseId));
}

ActionEntry::ActionEntry() {
	allowEasySkip = false;
}

ActionEntry::ActionEntry(int nounId, int verbId, int caseNumber, const ActionParams &actionParams, bool easySkip) : params(actionParams) {
	noun = nounId;
	verb = verbId;
	caseId = caseNumber;
	allowEasySkip = easySkip;
}

bool ActionEntry::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const int defaultCase = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistNounText("mNoun", &noun, &defaultNoun);

	if (!persist->persistVerbText("mVerb", &verb, &defaultVerb))
		result = false;

	if (!persist->persistCaseText("mCase", &caseId, &defaultCase))
		result = false;

	if (!params.persistFields(persist))
		result = false;

	if (!Persist::persistBool(persist, "mAllowEasySkip", &allowEasySkip, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

void ActionEntry::reset() {
	*this = ActionEntry();
}

CaseSpec::CaseSpec() {
	caseId = 0;
}

bool CaseSpec::operator==(const CaseSpec &other) const {
	return other.caseId == caseId;
}

Common::String CaseSpec::toString() const {
	return Common::String("CaseSpec ") + Gk3Engine::getCaseName(caseId);
}

bool CaseSpec::persist(Persist *persist, const char *name) {
	const int defaultCase = 0;

	persist->beginObject(name);

	bool result = persist->persistCaseText("mCase", &caseId, &defaultCase);

	if (!Persist::persistString(persist, "evalString", &evalString))
		result = false;

	persist->endObject();
	return result;
}

ActionData::ActionData() : _current(0) {
	ClassInfo::registerObject("ActionData", this);
}

ActionData::ActionData(int dynamicCtor) : _current(0) {
	ClassInfo::registerObject("ActionData", this);
}

ActionData::~ActionData() {
	ClassInfo::unregisterObject("ActionData", this);
}

void *ActionData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActionData", kInstanceKindHeap);
}

void ActionData::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ActionData::initClassInfo() {
	return new ClassInfo("ActionData", 1, 116, 500, reinterpret_cast<CreateInstanceFunction>(&ActionData::createInstance), reinterpret_cast<PersistCallbackFunction>(&ActionData::serializeFieldsCallback), nullptr, 0, nullptr);
}

ActionData *ActionData::createInstance() {
	return new ActionData(0);
}

void ActionData::serializeFieldsCallback(ActionData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ActionData::serializeFields(Persist *persist, int version) {
	const int32 defaultCurrentIndex = 0;

	Persist::persistInt(persist, "mCurrent", &_current, &defaultCurrentIndex);
	persistApproaches(persist, "mApproaches", 1);
	persist->persistDeque("mActions", &_actions, 1);
	persist->persistDeque("mCases", &_cases, 1);
}

bool ActionData::persistApproaches(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultCurrentIndex = 0;
	const int defaultApproach = 0;
	int32 count = (int32)_approaches.size();
	Common::String countKey = scope.getName() + "-count";

	if (persist->isSaving()) {
		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<Common::String, int, StringLessNoCase>::iterator it = _approaches.begin(); it != _approaches.end(); ++it) {
			Common::String entry = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			if (!Persist::persistString(persist, (entry + "-key").c_str(), &key))
				result = false;

			if (!persist->persistApproachText((entry + "-value").c_str(), &it->second, &defaultApproach))
				result = false;

			index++;
		}
	} else {
		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		_approaches.clear();

		Common::String key;
		int approach = 0;
		const Common::String defaultKey;

		for (int32 index = 0; index < count; index++) {
			Common::String entry = scope.getName() + Gk3Engine::toString(index);
			if (!Persist::persistString(persist, (entry + "-key").c_str(), &key, &defaultKey))
				result = false;

			if (!persist->persistApproachText((entry + "-value").c_str(), &approach, &defaultApproach))
				result = false;

			_approaches[key] = approach;
		}
	}

	return result;
}

int ActionData::getCurrentNoun() {
	if ((uint32)_current == _actions.size())
		return 0;

	return _actions[_current].noun;
}

int ActionData::getCurrentVerb() {
	if ((uint32)_current == _actions.size())
		return 0;

	return _actions[_current].verb;
}

int ActionData::getCurrentCase() {
	if ((uint32)_current == _actions.size())
		return 0;

	return _actions[_current].caseId;
}

ActionParams ActionData::getCurrentParams() {
	if ((uint32)_current == _actions.size())
		return ActionParams();

	return _actions[_current].params;
}

void ActionData::advanceCurrent() {
	_current++;

	if ((uint32)_current > _actions.size())
		_current = (int)_actions.size();
}

int32 ActionData::getActionCount() {
	return (int32)_actions.size();
}

void ActionData::resetCurrent() {
	_current = 0;
}

bool ActionData::addAction(int noun, int verb, int caseId, const ActionParams *params, bool allowEasySkip) {
	ActionEntry entry(noun, verb, caseId, *params, allowEasySkip);

	if (VerbTable::hasIcon(verb)) {
		g_engine->loadSprite(VerbTable::getUpIcon(verb), 0);
		g_engine->loadSprite(VerbTable::getDownIcon(verb), 0);
		g_engine->loadSprite(VerbTable::getHoverIcon(verb), 0);
		g_engine->loadSprite(VerbTable::getDisabledIcon(verb), 0);
	}

	bool replaced = false;

	for (uint32 i = 0; i < _actions.size(); i++) {
		if (_actions[i] == entry && _actions[i].params.isDefault) {
			_actions[i] = entry;
			replaced = true;
			break;
		}
	}

	bool result = true;

	if (!replaced)
		result = _actions.appendReportingDuplicate(entry, true);

	return result;
}

void ActionData::readNvcFiles(const StdDeque<Common::String> *files) {
	int timeblock = g_engine->getApp()->getStageMgr()->getCurrentTime();

	for (uint32 i = 0; i < files->size(); i++) {
		const Common::String &file = (*files)[i];
		Common::String suffix;

		if (file.size() >= 3) {
			if (file.size() >= 7)
				suffix = file.substr(3, file.size() - 7);
			else
				suffix = file.substr(3);
		} else {
			warning("ActionData::readNvcFiles(): the file name '%s' is too short", file.c_str());
		}

		bool skip = false;

		if (Gk3Engine::isDay1Timeblock(timeblock)) {
			skip = suffix.substr(0, 2).equalsIgnoreCase("_2") || suffix.substr(0, 2).equalsIgnoreCase("_3");
		} else if (Gk3Engine::isDay2Timeblock(timeblock)) {
			skip = suffix.equalsIgnoreCase("_1ALL") || suffix.equalsIgnoreCase("_3ALL");
		} else if (Gk3Engine::isDay3Timeblock(timeblock)) {
			skip = suffix.substr(0, 2).equalsIgnoreCase("_1") || suffix.equalsIgnoreCase("_2ALL");
		}

		if (skip)
			continue;

		_approaches["none"] = 0;
		_approaches["walkTo"] = 1;
		_approaches["anim"] = 2;
		_approaches["near"] = 3;
		_approaches["nearModel"] = 4;
		_approaches["region"] = 5;
		_approaches["turnTo"] = 6;
		_approaches["turnToModel"] = 7;
		_approaches["walkToSee"] = 8;

		readNvcFile(file.c_str());
	}
}

bool ActionData::readNvcFile(const char *fileName) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int fileHandle = *fileMgr->open(&handleStorage, fileName, 1);
	if (!fileHandle)
		return false;

	g_engine->setLineSource(fileName, 0);

	GFileStream stream(fileHandle);
	char line[kNvcLineBufferSize];
	char text[Gk3Engine::kLineTokenSize];
	bool failed = false;
	bool inLogic = false;
	int32 lineNumber = 0;
	while (Gk3Engine::readConfigLine(&stream, line, kNvcLineBufferSize, &lineNumber)) {
		g_engine->setLineNumber(lineNumber);

		if (Gk3Engine::isBlankLine(line) || Gk3Engine::isCommentLine(line))
			continue;

		if (Gk3Engine::isSectionLine(line)) {
			inLogic = Gk3Engine::stringsEqualIgnoreCase(line, "[LOGIC]");
			if (!inLogic && Gk3Engine::isDeveloperMode())
				warning("ActionData::readNvcFile(): unknown header %s, line: %d, file: %s", line, g_engine->getLineNumber(), g_engine->getLineFileName());

			break;
		}

		int32 count = 0;
		char *token = g_engine->nextCommaToken(line);
		while (token) {
			if (count >= Gk3Engine::kLineTokenCount) {
				if (Gk3Engine::isDeveloperMode())
					warning("ActionData::readNvcFile(): too many tokens, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

				fileMgr->close(fileHandle);
				return false;
			}

			Common::strlcpy(g_engine->getLineToken(count), token, Gk3Engine::kLineTokenSize);
			count++;
			token = g_engine->nextCommaToken(nullptr);
		}

		if (!g_engine->parseFirstToken(g_engine->getLineToken(0), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("ActionData::readNvcFile(): error reading action, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		int noun = Gk3Engine::parseNoun(text);
		if (!noun) {
			if (Gk3Engine::isDeveloperMode())
				warning("ActionData::readNvcFile(): unknown noun %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			failed = true;
			continue;
		}

		if (!g_engine->parseFirstToken(g_engine->getLineToken(1), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("ActionData::readNvcFile(): error reading action, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		int verb = 0;

		Gk3Engine::stringToVerb(text, &verb);
		if (!verb) {
			if (Gk3Engine::isDeveloperMode())
				warning("ActionData::readNvcFile(): unknown verb %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			failed = true;
			continue;
		}

		if (!g_engine->parseFirstToken(g_engine->getLineToken(2), text)) {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("ActionData::readNvcFile(): error reading action, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

			continue;
		}

		int caseId = 0;

		Gk3Engine::parseCaseName(text, &caseId);
		if (!caseId) {
			if (Gk3Engine::isDeveloperMode())
				warning("ActionData::readNvcFile(): unknown case %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

			failed = true;
			continue;
		}

		ActionParams params;

		for (int32 index = 3; index < count; index++) {
			bool checkFailure = true;

			if (!g_engine->parseFirstToken(g_engine->getLineToken(index), text)) {
				failed = true;
				checkFailure = false;

				if (Gk3Engine::isDeveloperMode())
					warning("ActionData::readNvcFile(): error reading action, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());
			} else if (Gk3Engine::stringsEqualIgnoreCase(text, "script")) {
				bool read = g_engine->parseBracedToken(text);

				failed = !read;

				if (read) {
					params.action = text;
					if (Gk3Engine::isDeveloperMode() && !g_engine->getApp()->getSheepEngine()->checkCommandSyntax(params.action.c_str())) {
						warning("ActionData::readNvcFile(): invalid Sheep syntax detected in action, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());
						failed = true;
					}
				}
			} else if (Gk3Engine::stringsEqualIgnoreCase(text, "target")) {
				bool read = g_engine->parseNextToken(text);

				failed = !read;

				if (read) {
					params.egoTarget = text;

					if (!params.egoApproach)
						params.egoApproach = 1;
				}
			} else if (Gk3Engine::stringsEqualIgnoreCase(text, "talkTo")) {
				bool read = g_engine->parseNextToken(text);

				failed = !read;

				if (read) {
					int talker = Gk3Engine::parseNoun(text);
					if (!talker) {
						if (Gk3Engine::isDeveloperMode())
							warning("ActionData::readNvcFile(): unknown talkTo noun %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

						failed = true;
						checkFailure = false;
					} else {
						params.talker = talker;
					}
				}
			} else if (Gk3Engine::stringsEqualIgnoreCase(text, "approach")) {
				bool read = g_engine->parseNextToken(text);

				failed = !read;

				if (read) {
					Common::StableMap<Common::String, int, StringLessNoCase>::iterator found = _approaches.find(text);
					if (found != _approaches.end()) {
						params.egoApproach = found->second;
					} else {
						if (Gk3Engine::isDeveloperMode())
							warning("ActionData::readNvcFile(): unknown approach %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

						failed = true;
					}
				}
			}

			if (checkFailure && failed) {
				if (Gk3Engine::isDeveloperMode())
					warning("ActionData::readNvcFile(): error reading %s, line: %d, file: %s", text, g_engine->getLineNumber(), g_engine->getLineFileName());

				break;
			}
		}

		if (!addAction(noun, verb, caseId, &params, false) && Gk3Engine::isDeveloperMode())
			warning("ActionData::readNvcFile(): error with duplicate NVC %s:%s:%s, line: %d, file: %s", Gk3Engine::nounToString(noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseId), g_engine->getLineNumber(), g_engine->getLineFileName());
	}

	Common::String logic;
	bool logicComplete = true;

	if (Gk3Engine::readConfigLine(&stream, line, kNvcLineBufferSize, &lineNumber)) {
		do {
			g_engine->setLineNumber(lineNumber);

			if (Gk3Engine::isBlankLine(line) || Gk3Engine::isCommentLine(line))
				continue;

			if (Gk3Engine::isSectionLine(line)) {
				inLogic = Gk3Engine::stringsEqualIgnoreCase(line, "[LOGIC]");
				if (!inLogic && Gk3Engine::isDeveloperMode())
					warning("ActionData::readNvcFile(): unknown header %s, line: %d, file: %s", line, g_engine->getLineNumber(), g_engine->getLineFileName());
			} else if (inLogic) {
				if (logicComplete)
					logic = line;
				else
					logic += line;

				if (!strchr(logic.c_str(), '}')) {
					if (strchr(line, '{')) {
						if (Gk3Engine::isDeveloperMode())
							warning("ActionData::readNvcFile(): missing '}' before '{', line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

						logicComplete = true;
						failed = true;
					} else {
						logicComplete = false;
					}
				} else {
					logicComplete = true;

					Common::Array<char> copy;

					copy.resize(logic.size() + 1);
					Common::strlcpy(&copy[0], logic.c_str(), copy.size());
					readLogicLine(&copy[0]);
				}
			}
		} while (Gk3Engine::readConfigLine(&stream, line, kNvcLineBufferSize, &lineNumber));

		if (!logicComplete)
			failed = true;
	}

	fileMgr->close(fileHandle);
	return !failed;
}

bool ActionData::readLogicLine(char *text) {
	bool failed = true;
	CaseSpec spec;
	char *name = g_engine->splitTokens(text, "=");
	if (name) {
		char *end = name;
		while (*end && !Common::isSpace(*end))
			end++;

		*end = '\0';
		Gk3Engine::parseCaseName(name, &spec.caseId);

		char *rest = nullptr;

		if (spec.caseId)
			rest = g_engine->splitTokens(nullptr, "}");

		if (rest) {
			spec.evalString = rest + 1;
			failed = false;

			if (!_cases.appendReportingDuplicate(spec, true) && Gk3Engine::isDeveloperMode())
				warning("ActionData::readLogicLine(): duplicate entry found for case %s, line: %d, file: %s", Gk3Engine::getCaseName(spec.caseId), g_engine->getLineNumber(), g_engine->getLineFileName());

			return !failed;
		}
	}

	if (Gk3Engine::isDeveloperMode())
		warning("ActionData::readLogicLine(): error reading logic, line: %d, file: %s", g_engine->getLineNumber(), g_engine->getLineFileName());

	return !failed;
}

} // End of namespace Gk3
