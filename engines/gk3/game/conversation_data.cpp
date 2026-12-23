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
#include "gk3/game/conversation_data.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const uint32 kMaxConversationCameras = 6;

ConversationData::ConversationData(const Common::String &label) {
	_label = label;
}

ConversationData::ConversationData(int dynamicCtor) {
}

ConversationData::~ConversationData() {
}

ConversationData *ConversationData::createInstance() {
	return new ConversationData(0);
}

void ConversationData::serializeFieldsCallback(ConversationData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConversationData::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mLabel", &_label);
	Persist::persistString(persist, "mFinalCam", &_finalCam);
	Persist::persistString(persist, "mInitialCam", &_initialCam);
	persist->persistDeque("mCameras", &_cameras, 1);
	persist->persistDeque("mListeners", &_listeners, 1);
}

void ConversationData::addCamera(const DialogueCamSpec &spec) {
	if (_cameras.size() >= kMaxConversationCameras) {
		if (Gk3Engine::isDeveloperMode())
			warning("ConversationData::addCamera(): attempted to add excess camera %s to conversation %s", spec.spec.label.c_str(), spec.dialogue.c_str());

		return;
	}

	if (_cameras.appendReportingDuplicate(spec, false)) {
		if (spec.isFinal)
			_finalCam = spec.spec.label;

		if (spec.isInitial)
			_initialCam = spec.spec.label;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("ConversationData::addCamera(): attempted to insert duplicate camera %s to conversation %s", spec.spec.label.c_str(), spec.dialogue.c_str());
	}
}

void ConversationData::addListener(const ListenerSpec &spec) {
	if (!_listeners.appendReportingDuplicate(spec, false) && Gk3Engine::isDeveloperMode())
		warning("ConversationData::addListener(): attempted to insert duplicate listener %s in dialogue %s", Gk3Engine::nounToString(spec.actor).c_str(), spec.dialogue.c_str());
}

} // End of namespace Gk3
