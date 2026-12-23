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
#include "gk3/game/camera.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_node.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/verb_node.h"
#include "gk3/game/verb_table.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

NounObject::NounObject(int nounId, const Common::String &nounName, int defaultVerb) : _name(nounName) {
	_myScript = nullptr;
	_noun = nounId;
	_defaultVerb = defaultVerb;
}

NounObject::NounObject(int dynamicCtor) {
	_myScript = nullptr;
	_noun = 0;
	_defaultVerb = 0;
}

NounObject::~NounObject() {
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

} // End of namespace Gk3
