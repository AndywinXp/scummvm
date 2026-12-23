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
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_events_x_dialogue.h"
#include "gk3/base/notify.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/interface/app.h"

namespace Gk3 {

GAnimEventsXDialogue::GAnimEventsXDialogue(int32 frame, const char *dialogueName) : GAnimEventsXDerived(frame, 0, kAnimEventXDialogue), _dialogueName(dialogueName), _dialogueAnimHandle(0) {
	Common::String lineId = g_engine->getApp()->getDialogueMgr()->makeLineId(dialogueName);

	_dialogueAnimHandle = g_engine->loadAnimHandle(lineId.c_str(), 2, 0);
}

GAnimEventsXDialogue::GAnimEventsXDialogue(const GAnimEventsXDialogue *source) : GAnimEventsXDerived(source->_frame, source->_flags, source->_typeMask), _dialogueName(source->_dialogueName), _dialogueAnimHandle(source->_dialogueAnimHandle) {
}

GAnimEventsX *GAnimEventsXDialogue::clone(GAnim *anim) {
	return new GAnimEventsXDialogue(this);
}

GAnimEventsX *GAnimEventsXDialogue::parse(int32 frame, char *text) {
	return new GAnimEventsXDialogue(frame, text);
}

void GAnimEventsXDialogue::preload() {
	g_engine->getAnim(_dialogueAnimHandle)->load();
}

void GAnimEventsXDialogue::acquire() {
	g_engine->getAnim(_dialogueAnimHandle)->lock();
}

void GAnimEventsXDialogue::release() {
	g_engine->getAnim(_dialogueAnimHandle)->unlock();
}

void GAnimEventsXDialogue::execute(GAnim *anim) {
	Notify notify(0, 0);

	g_engine->getApp()->getDialogueMgr()->playDialogue(_dialogueName.c_str(), &notify, 1, false);
}

} // End of namespace Gk3
