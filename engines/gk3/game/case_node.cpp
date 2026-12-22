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
#include "gk3/game/case_node.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CaseNode::CaseNode(int nounId, int verbId, int caseNumber, const ActionParams *actionParams) {
	noun = nounId;
	verb = verbId;
	caseId = caseNumber;
	priority = Gk3Engine::getCasePriority(caseNumber);
	act = *actionParams;
	next = nullptr;
}

CaseNode::CaseNode(int dynamicCtor) {
	noun = 0;
	verb = 0;
	caseId = 0;
	priority = 0;
	next = nullptr;
}

CaseNode::~CaseNode() {
}

CaseNode *CaseNode::createInstance() {
	return new CaseNode(0);
}

void CaseNode::serializeFieldsCallback(CaseNode *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CaseNode::serializeFields(Persist *persist, int version) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const int defaultCase = 0;
	const int32 defaultZero = 0;

	persist->persistNounText("mNoun", &noun, &defaultNoun);
	persist->persistVerbText("mVerb", &verb, &defaultVerb);
	persist->persistCaseText("mCase", &caseId, &defaultCase);
	act.persist(persist, "mAct");
	Persist::persistValue(persist, "mPri", &priority, &defaultZero);
	persist->persistInstanceReference("mpNext", (void **)&next, ClassInfo::findByName("CaseNode"));
}

} // End of namespace Gk3
