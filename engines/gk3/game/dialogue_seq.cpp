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
#include "gk3/events/action_event.h"
#include "gk3/game/dialogue_line.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/dialogue_seq.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DialogueSeq::DialogueSeq(const Common::String &lineId, const Notify *externalNotify, int linesLeft, bool doFidgets) {
	_line = lineId;
	_linesLeft = linesLeft;
	_doFidgets = doFidgets;
	_externalNotify.assignFrom(externalNotify);
	_externalNotify.setAutoSend(false);
}

DialogueSeq::DialogueSeq(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	_linesLeft = 0;
	_doFidgets = false;
}

DialogueSeq::~DialogueSeq() {
	_externalNotify.postAndAssign(nullptr);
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
			Gk3Engine::sendEventToInterface(ActionEvent::create(9));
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
	Gk3Engine::sendEventToInterface(ActionEvent::create(10));
	dialogueMgr->removeSeq(this);
}

bool DialogueSeq::isSameSequence(const DialogueSeq *other) const {
	return _line.equalsIgnoreCase(other->_line);
}

} // End of namespace Gk3
