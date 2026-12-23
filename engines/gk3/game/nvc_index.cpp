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
#include "gk3/game/noun_node.h"
#include "gk3/game/nvc_index.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

NVCIndex::NVCIndex(ActionData *actions) {
	initMembers();
	build(actions);
}

NVCIndex::NVCIndex(int dynamicCtor) {
	initMembers();
}

NVCIndex::~NVCIndex() {
	clear();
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

} // End of namespace Gk3
