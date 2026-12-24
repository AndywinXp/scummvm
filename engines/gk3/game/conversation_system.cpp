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
#include "gk3/base/notify_targets.h"
#include "gk3/events/events.h"
#include "gk3/game/actor.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/camera.h"
#include "gk3/game/conversation.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/verb.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const uint32 kMaxConversationCameras = 6;
static const uint32 kMaxDialogueCameras = 6;

ConversationNotifyCode::ConversationNotifyCode(uint32 actorNounId, bool isBegin) {
	code = actorNounId;

	if (isBegin)
		code = actorNounId | 0x80000000;
}

ConversationNotifyCode::ConversationNotifyCode(int rawCode) {
	code = (uint32)rawCode;
}

ConversationData::ConversationData(const Common::String &label) {
	ClassInfo::registerObject("ConversationData", this);

	_label = label;
}

ConversationData::ConversationData(int dynamicCtor) {
	ClassInfo::registerObject("ConversationData", this);
}

ConversationData::~ConversationData() {
	ClassInfo::unregisterObject("ConversationData", this);
}

void *ConversationData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConversationData", kInstanceKindHeap);
}

void ConversationData::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ConversationData::initClassInfo() {
	return new ClassInfo("ConversationData", 2, 144, 500, reinterpret_cast<CreateInstanceFunction>(&ConversationData::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConversationData::serializeFieldsCallback), nullptr, 0, nullptr);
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

uint32 ConversationData::getCameraNames(StdDeque<Common::String> *names) {
	uint32 count = 0;

	for (uint32 i = 0; i < _cameras.size(); i++) {
		names->push_back(_cameras[i].spec.label);
		count++;
	}

	return count;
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

Conversation::Conversation(ConversationData *data) {
	ClassInfo::registerObject("Conversation", this);

	_data = data;
	_notifyCount = 0;
	_entering = false;
	_pending = false;
	_beginNotify.setAutoSend(false);
	_endNotify.setAutoSend(false);
}

Conversation::Conversation(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("Conversation", this);

	_data = nullptr;
	_notifyCount = 0;
	_entering = false;
	_pending = false;
}

Conversation::~Conversation() {
	ClassInfo::unregisterObject("Conversation", this);

	_endNotify.postAndAssign(nullptr);
	_beginNotify.postAndAssign(nullptr);
}

void *Conversation::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Conversation", kInstanceKindHeap);
}

void Conversation::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *Conversation::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("Conversation", 2, 48, 500, reinterpret_cast<CreateInstanceFunction>(&Conversation::createInstance), reinterpret_cast<PersistCallbackFunction>(&Conversation::serializeFieldsCallback), nullptr, 1, parents);
}

Conversation *Conversation::createInstance() {
	return new Conversation(0);
}

void Conversation::serializeFieldsCallback(Conversation *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Conversation::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	persist->persistInstanceReference("conData", (void **)&_data, ClassInfo::findByName("ConversationData"));
	Persist::persistValue(persist, "mNotifyCount", &_notifyCount, &defaultZeroInt);
	Persist::persistBool(persist, "mbEntering", &_entering, &defaultFalse);
	Persist::persistBool(persist, "mPending", &_pending, &defaultFalse);
	_beginNotify.persist(persist, "mBeginNotify");
	_endNotify.persist(persist, "mEndNotify");
}

void Conversation::begin(const Notify *notify) {
	Notify pendingNotify(notify);
	App *app = g_engine->getApp();

	if (_entering) {
		if (_notifyCount != 0) {
			pendingNotify.postAndAssign(nullptr);
			return;
		}
	} else if (_notifyCount != 0) {
		_pending = true;
		pendingNotify.postAndAssign(nullptr);
		return;
	}

	_entering = true;

	Notify moved(&pendingNotify);
	_beginNotify.postAndAssign(&moved);
	_notifyCount = 0;

	StdDeque<ListenerSpec> *listeners = _data->getListeners();
	for (uint32 i = 0; i < listeners->size(); i++) {
		const ListenerSpec &listener = (*listeners)[i];
		Actor *actor = app->getAnimator()->findActorById(listener.actor);
		if (actor) {
			_notifyCount++;

			ConversationNotifyCode code((uint32)listener.actor, true);
			Notify listenerNotify(this, (int)code.code);

			if (!listener.enter.empty())
				app->getAnimator()->startAnimByName(listener.enter.c_str(), false, &listenerNotify, true, true, false);
			else
				actor->callToAttention(&listenerNotify, true, true);
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Conversation::begin(): noun(%d) involved in a conversation(%s) cannot be converted to an actor", listener.actor, _data->getLabel().c_str());
		}
	}

	if (!_data->getInitialCam().empty())
		app->getCameraAngleMgr()->cutTo(_data->getInitialCam().c_str(), true, true);
	else if (!_data->getFinalCam().empty())
		app->getCameraAngleMgr()->cutTo(_data->getFinalCam().c_str(), true, true);

	if (_notifyCount == 0)
		finishBegin();

	pendingNotify.postAndAssign(nullptr);
}

void Conversation::end(const Notify *notify) {
	Notify pendingNotify(notify);
	App *app = g_engine->getApp();

	if (_entering) {
		if (_notifyCount != 0) {
			_pending = true;
			pendingNotify.postAndAssign(nullptr);
			return;
		}
	} else if (_notifyCount != 0) {
		pendingNotify.postAndAssign(nullptr);
		return;
	}

	_entering = false;

	Notify moved(&pendingNotify);
	_endNotify.postAndAssign(&moved);
	_notifyCount = 0;

	if (!_data->getFinalCam().empty())
		app->getCameraAngleMgr()->cutTo(_data->getFinalCam().c_str(), true, true);
	else if (!_data->getInitialCam().empty())
		app->getCameraAngleMgr()->cutTo(_data->getInitialCam().c_str(), true, true);

	StdDeque<ListenerSpec> *listeners = _data->getListeners();
	for (uint32 i = 0; i < listeners->size(); i++) {
		const ListenerSpec &listener = (*listeners)[i];
		Actor *actor = app->getAnimator()->findActorById(listener.actor);
		if (actor) {
			ConversationNotifyCode code((uint32)listener.actor, false);
			_notifyCount++;

			Notify listenerNotify(this, (int)code.code);

			if (listener.exitAnim.empty())
				actor->callToAttention(&listenerNotify, false, false);
			else
				app->getAnimator()->startAnimByName(listener.exitAnim.c_str(), false, &listenerNotify, true, true, false);
		}
	}

	if (_notifyCount == 0)
		finishEnd();

	pendingNotify.postAndAssign(nullptr);
}

void Conversation::finishBegin() {
	_beginNotify.postAndClear();
	Gk3Engine::sendEventToInterface(GameProgressEvent::create(5));
}

void Conversation::finishEnd() {
	_endNotify.postAndClear();
	Gk3Engine::sendEventToInterface(GameProgressEvent::create(6));
	g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr()->clearCurrentConversation(this);
	VerbChooser::closeCurrent();
}

void Conversation::onNotifyTarget(int code) {
	ConversationNotifyCode decoded(code);
	uint32 noun = decoded.code & 0x7FFFFFFF;
	bool isBegin = (decoded.code & 0x80000000) != 0;
	if (isBegin != _entering) {
		if (Gk3Engine::isDeveloperMode()) {
			if (!isBegin)
				warning("Conversation::onNotifyTarget(): received End notify while waiting for Begin");
			else
				warning("Conversation::onNotifyTarget(): received Begin notify while waiting for End");
		}

		return;
	}

	if (!Gk3Engine::isValidNoun((int)noun)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Conversation::onNotifyTarget(): unknown notify code (%d) in Conversation", code);

		return;
	}

	_notifyCount--;

	Actor *actor = g_engine->getApp()->getAnimator()->findActorById((int)noun);
	if (actor) {
		StdDeque<ListenerSpec> *listeners = _data->getListeners();
		for (uint32 i = 0; i < listeners->size(); i++) {
			const ListenerSpec &listener = (*listeners)[i];
			if (listener.actor != (int)noun)
				continue;

			Notify emptyNotify;

			if (_entering) {
				if (!listener.talk.empty())
					actor->setFidget(listener.talk.c_str(), 2, &emptyNotify);

				if (!listener.listen.empty())
					actor->setFidget(listener.listen.c_str(), 1, &emptyNotify);

				actor->startFidget(1, &emptyNotify);
			} else {
				actor->setFidget(actor->getInitTalkFidget().c_str(), 2, &emptyNotify);
				actor->setFidget(actor->getInitListenFidget().c_str(), 1, &emptyNotify);
				actor->startFidget(0, &emptyNotify);
			}
		}
	}

	if (_entering) {
		if (_notifyCount == 0)
			finishBegin();
	} else if (_notifyCount == 0) {
		finishEnd();
	}
}

ConversationMgr::ConversationMgr() {
	ClassInfo::registerObject("ConversationMgr", this);

	_currentConversation = nullptr;
}

ConversationMgr::ConversationMgr(int dynamicCtor) {
	ClassInfo::registerObject("ConversationMgr", this);

	_currentConversation = nullptr;
}

ConversationMgr::~ConversationMgr() {
	ClassInfo::unregisterObject("ConversationMgr", this);

	for (ConversationDataMap::iterator it = _conversations.begin(); it != _conversations.end(); ++it)
		delete it->second;

	_conversations.clear();
	_dialogueCameras.clear();
	delete _currentConversation;
	_currentConversation = nullptr;
}

void *ConversationMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConversationMgr", kInstanceKindHeap);
}

void ConversationMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ConversationMgr::initClassInfo() {
	return new ClassInfo("ConversationMgr", 3, 68, 500, reinterpret_cast<CreateInstanceFunction>(&ConversationMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConversationMgr::serializeFieldsCallback), nullptr, 0, nullptr);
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

uint32 ConversationMgr::getDialogueCameraNames(StdDeque<Common::String> *names) {
	uint32 count = 0;

	if (_currentConversation)
		return _currentConversation->getData()->getCameraNames(names);

	for (uint32 i = 0; i < _dialogueCameras.size(); i++) {
		names->push_back(_dialogueCameras[i]);
		count++;
	}

	return count;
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
