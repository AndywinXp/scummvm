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

#include "gk3/gk3.h"
#include "gk3/game/action_data.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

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
}

ActionData::ActionData(int dynamicCtor) : _current(0) {
}

ActionData::~ActionData() {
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

} // End of namespace Gk3
