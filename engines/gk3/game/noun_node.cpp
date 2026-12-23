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
#include "gk3/game/case_node.h"
#include "gk3/game/noun_node.h"
#include "gk3/game/verb_node.h"
#include "gk3/interface/counted_progress_screen.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

NounNode::NounNode(int keyNoun, int sourceNoun, int verbId, int caseNumber, const ActionParams *actionParams) {
	noun = keyNoun;
	verbList = new VerbNode(sourceNoun, verbId, caseNumber, actionParams);
	next = nullptr;
	latestVerb = 0;
}

NounNode::NounNode(int dynamicCtor) {
	noun = 0;
	verbList = nullptr;
	next = nullptr;
	latestVerb = 0;
}

NounNode::~NounNode() {
	while (verbList) {
		VerbNode *node = verbList;

		verbList = node->next;
		delete node;
	}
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

} // End of namespace Gk3
