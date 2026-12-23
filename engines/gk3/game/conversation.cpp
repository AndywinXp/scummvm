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
#include "gk3/events/action_event.h"
#include "gk3/game/actor.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/conversation.h"
#include "gk3/game/conversation_data.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/conversation_notify_code.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Conversation::Conversation(ConversationData *data) {
	_data = data;
	_notifyCount = 0;
	_entering = false;
	_pending = false;
	_beginNotify.setAutoSend(false);
	_endNotify.setAutoSend(false);
}

Conversation::Conversation(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	_data = nullptr;
	_notifyCount = 0;
	_entering = false;
	_pending = false;
}

Conversation::~Conversation() {
	_endNotify.postAndAssign(nullptr);
	_beginNotify.postAndAssign(nullptr);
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
	Gk3Engine::sendEventToInterface(ActionEvent::create(5));
}

void Conversation::finishEnd() {
	_endNotify.postAndClear();
	Gk3Engine::sendEventToInterface(ActionEvent::create(6));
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

} // End of namespace Gk3
