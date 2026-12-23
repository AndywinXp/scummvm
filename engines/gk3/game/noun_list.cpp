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
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

NounList::NounList() : _current(0), _lastNoun(0) {
}

NounList::NounList(int dynamicCtor) : _current(0), _lastNoun(0) {
}

NounList::~NounList() {
	for (uint32 i = 0; i < _nounList.size(); i++)
		delete _nounList[i];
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

} // End of namespace Gk3
