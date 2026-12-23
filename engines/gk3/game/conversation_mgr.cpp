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
#include "gk3/base/notify.h"
#include "gk3/game/conversation.h"
#include "gk3/game/conversation_data.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/sif_data.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

static const uint32 kMaxDialogueCameras = 6;

ConversationMgr::ConversationMgr() {
	_currentConversation = nullptr;
}

ConversationMgr::ConversationMgr(int dynamicCtor) {
	_currentConversation = nullptr;
}

ConversationMgr::~ConversationMgr() {
	for (ConversationDataMap::iterator it = _conversations.begin(); it != _conversations.end(); ++it)
		delete it->second;

	_conversations.clear();
	_dialogueCameras.clear();
	delete _currentConversation;
	_currentConversation = nullptr;
}

ConversationMgr *ConversationMgr::createInstance() {
	return new ConversationMgr(0);
}

void ConversationMgr::serializeFieldsCallback(ConversationMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConversationMgr::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mCurrConv", (void **)&_currentConversation, ClassInfo::findByName("Conversation"));
	persistConversationMap(persist, "mConvMap", &_conversations, 1);
	persist->serializeStringVector("mDialogueCameras", &_dialogueCameras, 1);
}

bool ConversationMgr::persistConversationMap(Persist *persist, const char *name, ConversationDataMap *map, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultCurrentIndex = 0;
	const Common::String emptyValue;
	Common::String countKey = scope.getName() + "-count";

	if (persist->isSaving()) {
		int32 count = map->size();
		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		int32 index = 0;

		for (ConversationDataMap::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			if (!persist->persistConversationDataPtr(valueName.c_str(), &it->second))
				result = false;

			index++;
		}
	} else {
		int32 count = 0;
		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			ConversationData *data = nullptr;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key, &emptyValue))
				result = false;

			if (!persist->persistConversationDataPtr(valueName.c_str(), &data))
				result = false;

			(*map)[key] = data;
		}
	}

	return result;
}

void ConversationMgr::loadSifConversations(SifData *sifData) {
	for (uint32 i = 0; i < sifData->_dlgCams.size(); i++) {
		const DialogueCamSpec &camera = sifData->_dlgCams[i];
		ConversationDataMap::iterator it = _conversations.find(camera.dialogue);
		if (it == _conversations.end()) {
			ConversationData *data = new ConversationData(camera.dialogue);
			data->addCamera(camera);
			_conversations[camera.dialogue] = data;
		} else {
			it->second->addCamera(camera);
		}
	}

	for (uint32 i = 0; i < sifData->_listeners.size(); i++) {
		const ListenerSpec &listener = sifData->_listeners[i];
		ConversationDataMap::iterator it = _conversations.find(listener.dialogue);
		if (it == _conversations.end()) {
			ConversationData *data = new ConversationData(listener.dialogue);
			data->addListener(listener);
			_conversations[listener.dialogue] = data;
		} else {
			it->second->addListener(listener);
		}
	}
}

bool ConversationMgr::startConversation(const Common::String &label, const Notify *notify) {
	Notify pendingNotify(notify);
	bool started = false;

	if (_currentConversation) {
		if (Gk3Engine::isDeveloperMode())
			warning("ConversationMgr::startConversation(): attempt to start conversation '%s' without ending previous conversation '%s'", label.c_str(), _currentConversation->getData()->getLabel().c_str());
	} else {
		ConversationDataMap::iterator it = _conversations.find(label);
		if (it == _conversations.end()) {
			if (Gk3Engine::isDeveloperMode())
				warning("ConversationMgr::startConversation(): conversation '%s' not defined", label.c_str());
		} else {
			_currentConversation = new Conversation(it->second);

			Notify moved(&pendingNotify);
			_currentConversation->begin(&moved);
			started = true;
		}
	}

	pendingNotify.postAndAssign(nullptr);
	return started;
}

void ConversationMgr::endConversation(const Notify *notify) {
	Notify pendingNotify(notify);

	if (_currentConversation) {
		Notify moved(&pendingNotify);
		_currentConversation->end(&moved);
	}

	pendingNotify.postAndAssign(nullptr);
}

void ConversationMgr::clearCurrentConversation(Conversation *conversation) {
	if (conversation == _currentConversation) {
		delete _currentConversation;
		_currentConversation = nullptr;
	}
}

uint32 ConversationMgr::getDialogueCameraCount() {
	if (_currentConversation)
		return _currentConversation->getData()->getCameras()->size();

	return _dialogueCameras.size();
}

void ConversationMgr::addDialogueCamera(const Common::String &name) {
	if (_dialogueCameras.size() < kMaxDialogueCameras)
		_dialogueCameras.push_back(name);
	else if (Gk3Engine::isDeveloperMode())
		warning("ConversationMgr::addDialogueCamera(): attempted to add excess camera %s to conversation %s", name.c_str(), name.c_str());
}

void ConversationMgr::clearDialogueCameras() {
	_dialogueCameras.clear();
}

bool ConversationMgr::hasPendingNotifies() {
	return _currentConversation && _currentConversation->getNotifyCount() != 0;
}

} // End of namespace Gk3
