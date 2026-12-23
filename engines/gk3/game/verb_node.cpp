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
#include "gk3/game/case_node.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/verb_node.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

VerbNode::VerbNode(int nounId, int verbId, int caseNumber, const ActionParams *actionParams) {
	noun = nounId;
	verb = verbId;
	caseList = new CaseNode(nounId, verbId, caseNumber, actionParams);
	next = nullptr;
}

VerbNode::VerbNode(int dynamicCtor) {
	noun = 0;
	verb = 0;
	caseList = nullptr;
	next = nullptr;
}

VerbNode::~VerbNode() {
	while (caseList) {
		CaseNode *node = caseList;

		caseList = node->next;
		delete node;
	}
}

VerbNode *VerbNode::createInstance() {
	return new VerbNode(0);
}

void VerbNode::serializeFieldsCallback(VerbNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void VerbNode::serializeFields(Persist *persist, int version) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;

	persist->persistNounText("mNoun", &noun, &defaultNoun);
	persist->persistVerbText("mVerb", &verb, &defaultVerb);
	persist->persistInstanceReference("mpCaseList", (void **)&caseList, ClassInfo::findByName("CaseNode"));
	persist->persistInstanceReference("mpNext", (void **)&next, ClassInfo::findByName("VerbNode"));
}

bool VerbNode::hasActiveCase() {
	CaseNode *current = caseList;
	if (!current)
		return false;

	do {
		if (g_engine->getApp()->getFlagMgr()->evaluateCase(current->noun, verb, current->caseId))
			break;

		current = current->next;
	} while (current);

	return current != nullptr;
}

void VerbNode::addCase(int nounId, int caseNumber, const ActionParams *actionParams) {
	CaseNode *previous = nullptr;
	CaseNode *current = caseList;
	int priority = Gk3Engine::getCasePriority(caseNumber);

	while (current) {
		if (current->priority <= priority && (current->priority != priority || current->caseId >= caseNumber))
			break;

		previous = current;
		current = current->next;
	}

	if (current && current->caseId == caseNumber) {
		if (current->act.isDefault || actionParams->isDefault) {
			if (current->act.isDefault)
				current->act = *actionParams;
		} else if (Gk3Engine::isDeveloperMode()) {
			if (nounId == current->noun)
				warning("VerbNode::addCase(): duplicate NVC found: %s:%s:%s", Gk3Engine::nounToString(current->noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseNumber));
			else
				warning("VerbNode::addCase(): conflicting NVC found: (%s/%s):%s:%s", Gk3Engine::nounToString(nounId).c_str(), Gk3Engine::nounToString(current->noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseNumber));
		}

		return;
	}

	CaseNode *node = new CaseNode(nounId, verb, caseNumber, actionParams);

	if (previous)
		previous->next = node;
	else
		caseList = node;

	node->next = current;
}

bool VerbNode::getActiveCase(ActionEntry *entry) {
	CaseNode *current = caseList;
	if (!current)
		return false;

	do {
		if (g_engine->getApp()->getFlagMgr()->evaluateCase(current->noun, current->verb, current->caseId))
			break;

		current = current->next;
	} while (current);

	if (!current)
		return false;

	entry->noun = current->noun;
	entry->verb = current->verb;
	entry->caseId = current->caseId;
	entry->params = current->act;
	return true;
}

bool VerbNode::getCase(int caseNumber, ActionEntry *entry) {
	CaseNode *current = caseList;
	if (!current)
		return false;

	do {
		if (current->caseId == caseNumber)
			break;

		current = current->next;
	} while (current);

	if (!current)
		return false;

	entry->noun = current->noun;
	entry->verb = current->verb;
	entry->caseId = current->caseId;
	entry->params = current->act;
	return true;
}

} // End of namespace Gk3
