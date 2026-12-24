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
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/action_nodes.h"
#include "gk3/game/camera.h"
#include "gk3/game/control_nodes.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun.h"
#include "gk3/game/verb.h"
#include "gk3/interface/app.h"
#include "gk3/interface/load_save.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

NounList::NounList() : _current(0), _lastNoun(0) {
	ClassInfo::registerObject("NounList", this);
}

NounList::NounList(int dynamicCtor) : _current(0), _lastNoun(0) {
	ClassInfo::registerObject("NounList", this);
}

NounList::~NounList() {
	ClassInfo::unregisterObject("NounList", this);

	for (uint32 i = 0; i < _nounList.size(); i++)
		delete _nounList[i];
}

ClassInfo *NounList::initClassInfo() {
	return new ClassInfo("NounList", 1, 56, 500, reinterpret_cast<CreateInstanceFunction>(&NounList::createInstance), reinterpret_cast<PersistCallbackFunction>(&NounList::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *NounList::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "NounList", kInstanceKindHeap);
}

void NounList::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

NounList *NounList::createInstance() {
	return new NounList(0);
}

void NounList::serializeFieldsCallback(NounList *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void NounList::serializeFields(Persist *persist, int version) {
	const int32 defaultCurrentIndex = 0;
	const int32 defaultZero = 0;

	Persist::persistInt(persist, "Current", &_current, &defaultCurrentIndex);
	Persist::persistValue(persist, "LastNoun", &_lastNoun, &defaultZero);
	persist->persistPointerDeque("vNounList", &_nounList, false, "NounObject");
}

int NounList::addNoun(int noun, const char *name, int defaultVerb) {
	NounObject *object = new NounObject(noun, name, defaultVerb);
	if (!_nounList.appendReportingDuplicate(object, false) && Gk3Engine::isDeveloperMode())
		warning("NounList::addNoun(): attempted to insert duplicate noun %s (%s) into noun list", Gk3Engine::nounToString(noun).c_str(), name);

	int group = g_engine->nextNounGroup(noun);
	while (group) {
		NounObject *groupObject = new NounObject(group, name, defaultVerb);
		if (!_nounList.appendReportingDuplicate(groupObject, false) && Gk3Engine::isDeveloperMode())
			warning("NounList::addNoun(): attempted to insert duplicate noun %s (%s) into noun list", Gk3Engine::nounToString(group).c_str(), name);

		group = g_engine->nextNounGroup(0);
	}

	return noun;
}

int NounList::addDynamicNoun(const char *name, int defaultVerb) {
	int noun = _lastNoun + 1363;

	_lastNoun++;

	NounObject *object = new NounObject(noun, name, defaultVerb);
	if (!_nounList.appendReportingDuplicate(object, false) && Gk3Engine::isDeveloperMode())
		warning("NounList::addDynamicNoun(): attempted to insert duplicate noun #%d (%s) into noun list", noun, name);

	return noun;
}

void NounList::setNounScript(int noun, NounNode *script) {
	for (uint32 i = 0; i < _nounList.size(); i++) {
		if (_nounList[i]->getId() == noun)
			_nounList[i]->setMyScript(script);
	}
}

void NounList::setCurrentNounScript(NounNode *script) {
	if ((uint32)_current >= _nounList.size()) {
		warning("NounList::setCurrentNounScript(): the cursor is outside the list");
		return;
	}

	_nounList[_current]->setMyScript(script);
}

int NounList::getCurrentNounId() {
	if ((uint32)_current == _nounList.size())
		return 0;

	return _nounList[_current]->getId();
}

int NounList::getCurrentDefaultVerb() {
	if ((uint32)_current == _nounList.size())
		return 0;

	return _nounList[_current]->getDefaultVerb();
}

void NounList::nextNoun() {
	_current++;

	if ((uint32)_current > _nounList.size())
		_current = (int)_nounList.size();
}

int32 NounList::getCount() {
	return (int32)_nounList.size();
}

void NounList::resetCursor() {
	_current = 0;
}

int NounList::getNounIdByName(const char *name) {
	for (uint32 i = 0; i < _nounList.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_nounList[i]->getName(), name))
			return _nounList[i]->getId();
	}

	return 0;
}

NounObject *NounList::findNounByName(const Common::String &name) {
	for (uint32 i = 0; i < _nounList.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_nounList[i]->getName(), name.c_str()))
			return _nounList[i];
	}

	return nullptr;
}

NounObject *NounList::findNounById(int noun) {
	for (uint32 i = 0; i < _nounList.size(); i++) {
		if (_nounList[i]->getId() == noun)
			return _nounList[i];
	}

	return nullptr;
}

int32 NounList::collectScripts(ScriptRecordMap *scripts) {
	int32 count = 0;

	for (uint32 i = 0; i < _nounList.size(); i++)
		count += _nounList[i]->collectScripts(scripts);

	return count;
}

void NounList::verifyScripts(CountedProgressScreen *progress, ScriptRecordMap *scripts) {
	for (uint32 i = 0; i < _nounList.size(); i++)
		_nounList[i]->verifyScripts(progress, scripts);
}

NounObject::NounObject(int nounId, const Common::String &nounName, int defaultVerb) : _name(nounName) {
	ClassInfo::registerObject("NounObject", this);
	_myScript = nullptr;
	_noun = nounId;
	_defaultVerb = defaultVerb;
}

NounObject::NounObject(int dynamicCtor) {
	ClassInfo::registerObject("NounObject", this);
	_myScript = nullptr;
	_noun = 0;
	_defaultVerb = 0;
}

NounObject::~NounObject() {
	ClassInfo::unregisterObject("NounObject", this);
}

ClassInfo *NounObject::initClassInfo() {
	return new ClassInfo("NounObject", 1, 28, 500, reinterpret_cast<CreateInstanceFunction>(&NounObject::createInstance), reinterpret_cast<PersistCallbackFunction>(&NounObject::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *NounObject::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "NounObject", kInstanceKindHeap);
}

void NounObject::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

NounObject *NounObject::createInstance() {
	return new NounObject(0);
}

void NounObject::serializeFieldsCallback(NounObject *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void NounObject::serializeFields(Persist *persist, int version) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;

	persist->persistInstanceReference("mMyScript", (void **)&_myScript, ClassInfo::findByName("NounNode"));
	Persist::persistString(persist, "mName", &_name);
	persist->persistNounText("mNoun", &_noun, &defaultNoun);
	persist->persistVerbText("mDefaultVerb", &_defaultVerb, &defaultVerb);
}

bool NounObject::operator==(const NounObject &other) const {
	if (_noun != other._noun)
		return false;

	return Gk3Engine::stringsEqualIgnoreCase(_name.c_str(), other._name.c_str());
}

Common::String NounObject::toString() const {
	return Common::String::format("NounObject %s (%s)", Gk3Engine::nounToString(_noun).c_str(), _name.c_str());
}

void NounObject::setMyScript(NounNode *script) {
	int defaultVerb = _defaultVerb;

	_myScript = script;

	if (!defaultVerb) {
		if (hasMyScript()) {
			resetVerbCursor();

			int verb = nextVerb();
			if (verb) {
				int count = 0;

				do {
					count++;
					verb = nextVerb();
				} while (verb);

				if (count == 1) {
					resetVerbCursor();
					defaultVerb = nextVerb();
				}
			}
		} else {
			defaultVerb = 108;
		}
	}

	_defaultVerb = defaultVerb;
}

int NounObject::nextVerb() {
	if (!_myScript)
		return 0;

	return _myScript->nextVerb();
}

bool NounObject::hasMyScript() const {
	return _myScript != nullptr;
}

bool NounObject::hasActiveAction() {
	if (!_myScript)
		return false;

	VerbNode *node = _myScript->verbList;
	while (node && !node->hasActiveCase())
		node = node->next;

	return node != nullptr;
}

bool NounObject::hasActiveTopicAction() {
	if (!_myScript)
		return false;

	VerbNode *node = _myScript->verbList;
	while (node && (!VerbTable::isTopic(node->verb) || !node->hasActiveCase()))
		node = node->next;

	return node != nullptr;
}

void NounObject::resetVerbCursor() {
	if (_myScript)
		_myScript->resetCursor();
}

bool NounObject::getNextAction(ActionEntry *entry) {
	if (!_myScript)
		return false;

	entry->noun = _noun;
	return _myScript->getNextAction(entry);
}

bool NounObject::findAction(int verb, ActionEntry *entry) {
	if (!_myScript)
		return false;

	entry->noun = _noun;
	return _myScript->findAction(verb, entry);
}

bool NounObject::findActionByCase(int verb, int caseId, ActionEntry *entry) {
	if (!_myScript)
		return false;

	entry->noun = _noun;
	return _myScript->findActionByCase(verb, caseId, entry);
}

bool NounObject::hasAction(int verb) {
	if (!_myScript)
		return false;

	ActionEntry entry;

	entry.noun = _noun;
	return _myScript->findAction(verb, &entry);
}

int NounObject::getDefaultVerb() {
	if (_defaultVerb != 108)
		return _defaultVerb;

	ModelObject *last = g_engine->getApp()->getCamera()->getLastObject();
	if (!last)
		return _defaultVerb;

	if (Gk3Engine::stringsEqualIgnoreCase(_name.c_str(), last->getName()))
		return 109;

	return _defaultVerb;
}

int32 NounObject::collectScripts(ScriptRecordMap *scripts) {
	if (!_myScript)
		return 0;

	return _myScript->collectScripts(scripts);
}

void NounObject::verifyScripts(CountedProgressScreen *progress, ScriptRecordMap *scripts) {
	if (_myScript)
		_myScript->verifyScripts(progress, scripts);
}

NounNode::NounNode(int keyNoun, int sourceNoun, int verbId, int caseNumber, const ActionParams *actionParams) {
	ClassInfo::registerObject("NounNode", this);
	noun = keyNoun;
	verbList = new VerbNode(sourceNoun, verbId, caseNumber, actionParams);
	next = nullptr;
	latestVerb = 0;
}

NounNode::NounNode(int dynamicCtor) {
	ClassInfo::registerObject("NounNode", this);
	noun = 0;
	verbList = nullptr;
	next = nullptr;
	latestVerb = 0;
}

NounNode::~NounNode() {
	ClassInfo::unregisterObject("NounNode", this);

	while (verbList) {
		VerbNode *node = verbList;

		verbList = node->next;
		delete node;
	}
}

ClassInfo *NounNode::initClassInfo() {
	return new ClassInfo("NounNode", 1, 16, 500, reinterpret_cast<CreateInstanceFunction>(&NounNode::createInstance), reinterpret_cast<PersistCallbackFunction>(&NounNode::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *NounNode::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "NounNode", kInstanceKindHeap);
}

void NounNode::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

NounNode *NounNode::createInstance() {
	return new NounNode(0);
}

void NounNode::serializeFieldsCallback(NounNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void NounNode::serializeFields(Persist *persist, int version) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;

	persist->persistNounText("mNoun", &noun, &defaultNoun);
	persist->persistInstanceReference("mpVerbList", (void **)&verbList, ClassInfo::findByName("VerbNode"));
	persist->persistInstanceReference("mpNext", (void **)&next, ClassInfo::findByName("NounNode"));
	persist->persistVerbText("mLatestVerb", &latestVerb, &defaultVerb);
}

void NounNode::addAction(int sourceNoun, int verbId, int caseNumber, const ActionParams *actionParams) {
	VerbNode *previous = nullptr;
	VerbNode *current = verbList;
	while (current) {
		if (current->verb >= verbId)
			break;

		previous = current;
		current = current->next;
	}

	if (current && current->verb == verbId) {
		current->addCase(sourceNoun, caseNumber, actionParams);
		return;
	}

	VerbNode *node = new VerbNode(sourceNoun, verbId, caseNumber, actionParams);

	if (previous)
		previous->next = node;
	else
		verbList = node;

	node->next = current;
}

void NounNode::resetCursor() {
	latestVerb = 0;
}

int NounNode::nextVerb() {
	VerbNode *node = verbList;

	if (latestVerb) {
		while (node && node->verb != latestVerb)
			node = node->next;

		if (!node) {
			warning("NounNode::nextVerb(): the latest verb is not in the list");
			return 0;
		}

		node = node->next;
		if (!node)
			return 0;
	}

	if (!node) {
		warning("NounNode::nextVerb(): the noun has no verbs");
		return 0;
	}

	latestVerb = node->verb;
	return latestVerb;
}

int NounNode::getNextVerbWithAction() {
	if (!latestVerb) {
		VerbNode *first = verbList;
		if (!first) {
			warning("NounNode::getNextVerbWithAction(): the noun has no verbs");
			return 0;
		}

		latestVerb = first->verb;

		if (first->hasActiveCase())
			return latestVerb;
	}

	VerbNode *current = verbList;
	while (current && current->verb != latestVerb)
		current = current->next;

	if (!current) {
		warning("NounNode::getNextVerbWithAction(): the latest verb is not in the list");
		return 0;
	}

	for (VerbNode *following = current->next; following; following = following->next) {
		if (following->hasActiveCase()) {
			latestVerb = following->verb;
			return latestVerb;
		}
	}

	return 0;
}

bool NounNode::getNextAction(ActionEntry *entry) {
	if (!latestVerb) {
		VerbNode *first = verbList;
		if (!first) {
			warning("NounNode::getNextAction(): the noun has no verbs");
			return false;
		}

		latestVerb = first->verb;

		if (first->hasActiveCase())
			return verbList->getActiveCase(entry);
	}

	VerbNode *current = verbList;
	while (current && current->verb != latestVerb)
		current = current->next;

	if (!current) {
		warning("NounNode::getNextAction(): the latest verb is not in the list");
		return false;
	}

	for (VerbNode *following = current->next; following; following = following->next) {
		if (following->getActiveCase(entry)) {
			latestVerb = following->verb;
			return true;
		}
	}

	return false;
}

bool NounNode::findAction(int verbId, ActionEntry *entry) {
	VerbNode *current = verbList;
	if (!current)
		return false;

	do {
		if (current->verb == verbId)
			break;

		current = current->next;
	} while (current);

	if (!current)
		return false;

	return current->getActiveCase(entry);
}

bool NounNode::findActionByCase(int verbId, int caseNumber, ActionEntry *entry) {
	VerbNode *current = verbList;
	if (!current)
		return false;

	do {
		if (current->verb == verbId)
			break;

		current = current->next;
	} while (current);

	if (!current)
		return false;

	return current->getCase(caseNumber, entry);
}

int32 NounNode::collectScripts(ScriptRecordMap *scripts) {
	int32 count = 0;

	for (VerbNode *verbNode = verbList; verbNode; verbNode = verbNode->next) {
		for (CaseNode *caseNode = verbNode->caseList; caseNode; caseNode = caseNode->next) {
			if (caseNode->act.action.empty())
				continue;

			ScriptRecordList &records = (*scripts)[caseNode->noun];
			ScriptRecordList::iterator it;
			for (it = records.begin(); it != records.end(); ++it) {
				if (it->verb == caseNode->verb && it->caseId == caseNode->caseId)
					break;
			}

			if (it == records.end()) {
				ScriptRecord record;

				record.verb = caseNode->verb;
				record.caseId = caseNode->caseId;
				record.script = caseNode->act.action;
				records.push_back(record);
				count++;
			}
		}
	}

	return count;
}

void NounNode::verifyScripts(CountedProgressScreen *progress, ScriptRecordMap *scripts) {
	for (VerbNode *verbNode = verbList; verbNode; verbNode = verbNode->next) {
		for (CaseNode *caseNode = verbNode->caseList; caseNode; caseNode = caseNode->next) {
			if (caseNode->act.action.empty())
				continue;

			ScriptRecordList &records = (*scripts)[caseNode->noun];
			ScriptRecordList::iterator it;
			for (it = records.begin(); it != records.end(); ++it) {
				if (it->verb == caseNode->verb && it->caseId == caseNode->caseId)
					break;
			}

			if (it == records.end()) {
				ScriptRecord record;

				record.verb = caseNode->verb;
				record.caseId = caseNode->caseId;
				record.script = caseNode->act.action;
				records.push_back(record);
				progress->advance(1);
				Gk3Engine::report(__FILE__, __LINE__, 3, 0, "** Verifying %s:%s:%s\n", Gk3Engine::nounToString(caseNode->noun).c_str(), Gk3Engine::verbToString(caseNode->verb), Gk3Engine::getCaseName(caseNode->caseId));

				ActionEntry entry(caseNode->noun, caseNode->verb, caseNode->caseId, caseNode->act, false);

				ActionMgr::compileActionScript(&entry);
			} else if (!Gk3Engine::stringsEqualIgnoreCase(it->script.c_str(), caseNode->act.action.c_str())) {
				Gk3Engine::report(__FILE__, __LINE__, 6, 0, "Action script mismatch on %s:%s:%s - script 1 = '%s', script 2 = '%s'\n", Gk3Engine::nounToString(caseNode->noun).c_str(), Gk3Engine::verbToString(caseNode->verb), Gk3Engine::getCaseName(caseNode->caseId), caseNode->act.action.c_str(), it->script.c_str());
			}
		}
	}
}

NVCIndex::NVCIndex(ActionData *actions) {
	ClassInfo::registerObject("NVCIndex", this);
	initMembers();
	build(actions);
}

NVCIndex::NVCIndex(int dynamicCtor) {
	ClassInfo::registerObject("NVCIndex", this);
	initMembers();
}

NVCIndex::~NVCIndex() {
	ClassInfo::unregisterObject("NVCIndex", this);
	clear();
}

ClassInfo *NVCIndex::initClassInfo() {
	return new ClassInfo("NVCIndex", 1, 4, 500, reinterpret_cast<CreateInstanceFunction>(&NVCIndex::createInstance), reinterpret_cast<PersistCallbackFunction>(&NVCIndex::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *NVCIndex::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "NVCIndex", kInstanceKindHeap);
}

void NVCIndex::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

void NVCIndex::initMembers() {
	_nounList = nullptr;
}

NVCIndex *NVCIndex::createInstance() {
	return new NVCIndex(0);
}

void NVCIndex::serializeFieldsCallback(NVCIndex *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void NVCIndex::serializeFields(Persist *persist, int version) {
	this->persist(persist, "mpIndex");
}

bool NVCIndex::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = persist->persistInstanceReference("mpNounList", (void **)&_nounList, ClassInfo::findByName("NounNode"));

	persist->endObject();
	return result;
}

void NVCIndex::build(ActionData *actions) {
	if (!actions)
		return;

	actions->resetCurrent();

	while (actions->getCurrentNoun()) {
		int noun = actions->getCurrentNoun();
		ActionParams params = actions->getCurrentParams();

		addAction(noun, noun, actions->getCurrentVerb(), actions->getCurrentCase(), &params);

		bool inspectDefault = false;

		if (actions->getCurrentVerb() == 108)
			inspectDefault = actions->getCurrentParams().isDefault;

		if (actions->getCurrentVerb() != 108 || !inspectDefault) {
			int member = g_engine->nextNounGroupMember(noun);
			while (member) {
				ActionParams memberParams = actions->getCurrentParams();

				addAction(member, noun, actions->getCurrentVerb(), actions->getCurrentCase(), &memberParams);
				member = g_engine->nextNounGroupMember(0);
			}
		}

		actions->advanceCurrent();
	}
}

NounNode *NVCIndex::findNounNode(int noun) {
	for (NounNode *current = _nounList; current; current = current->next) {
		if (current->noun == noun)
			return current;
	}

	return nullptr;
}

void NVCIndex::addAction(int keyNoun, int sourceNoun, int verb, int caseId, const ActionParams *params) {
	NounNode *previous = nullptr;
	NounNode *current = _nounList;
	while (current) {
		if (current->noun >= keyNoun)
			break;

		previous = current;
		current = current->next;
	}

	if (current && current->noun == keyNoun) {
		current->addAction(sourceNoun, verb, caseId, params);
		return;
	}

	NounNode *node = new NounNode(keyNoun, sourceNoun, verb, caseId, params);

	if (previous)
		previous->next = node;
	else
		_nounList = node;

	node->next = current;
}

void NVCIndex::clear() {
	while (_nounList) {
		NounNode *node = _nounList;

		_nounList = node->next;
		delete node;
	}
}

NVMapKey::NVMapKey() {
	noun = 0;
	verb = 0;
	egoIsGabe = false;
}

bool NVMapKey::operator<(const NVMapKey &other) const {
	if (noun != other.noun)
		return noun < other.noun;

	if (verb != other.verb)
		return verb < other.verb;

	return egoIsGabe && !other.egoIsGabe;
}

bool NVMapKey::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistNounText("noun", &noun, &defaultNoun);

	if (!persist->persistVerbText("verb", &verb, &defaultVerb))
		result = false;

	if (!Persist::persistBool(persist, "egoIsGabe", &egoIsGabe, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool Persist::persistNounVerbMap(const char *name, Common::StableMap<NVMapKey, uint8> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	const int32 defaultCurrentIndex = 0;
	const uint8 defaultByteZero = 0;
	int32 count = (int32)map->size();

	if (_isSaving) {
		Common::String countKey = scope.getName() + "-count";
		if (!persistInt(this, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<NVMapKey, uint8>::iterator it = map->begin(); it != map->end(); ++it) {
			NVMapKey key = it->first;
			Common::String entry = scope.getName() + Gk3Engine::toString(index);
			if (!key.persist(this, (entry + "-key").c_str()))
				result = false;

			if (!persistByte(this, (entry + "-value").c_str(), &it->second, &defaultByteZero))
				result = false;

			index++;
		}
	} else {
		Common::String countKey = scope.getName() + "-count";
		if (!persistCurrentIndex(this, countKey.c_str(), &count))
			result = false;

		map->clear();

		NVMapKey key;
		uint8 value = 0;

		for (int32 index = 0; index < count; index++) {
			Common::String entry = scope.getName() + Gk3Engine::toString(index);
			if (!key.persist(this, (entry + "-key").c_str()))
				result = false;

			if (!persistByte(this, (entry + "-value").c_str(), &value, &defaultByteZero))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

} // End of namespace Gk3
