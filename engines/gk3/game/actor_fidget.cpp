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
#include "gk3/base/math_types.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face_parts.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/character_data.h"
#include "gk3/game/head_turn.h"
#include "gk3/game/look_targets.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kPi = 3.1415927f;
static const float kTwoPi = 6.2831855f;
static const float kLookitTurnThresholdRadians = 0.10471976f;

ActorFidget::ActorFidget(const char *idleName, const char *talkName, const char *listenName, Actor *actor) : GNotifyTarget(), _idleScript(nullptr), _talkScript(nullptr), _listenScript(nullptr), _extNotify((const Notify *)nullptr) {
	ClassInfo::registerObject("ActorFidget", this);

	_extNotify.setAutoSend(true);
	_parent = actor;
	_nextFidgetState = kFidgetNone;
	_fidgetState = kFidgetNone;
	_attSentCount = 0;

	bool loaded = false;

	if (idleName && *idleName && strlen(idleName) > 1) {
		_idleScript = new AutoScript(_parent);
		loaded = _idleScript->loadScript(idleName, false);
	}

	if (!loaded) {
		delete _idleScript;
		_idleScript = nullptr;
	}

	loaded = false;

	if (talkName && *talkName && strlen(talkName) > 1) {
		_talkScript = new AutoScript(_parent);
		loaded = _talkScript->loadScript(talkName, false);
	}

	if (!loaded) {
		delete _talkScript;
		_talkScript = nullptr;
	}

	loaded = false;

	if (!listenName || !*listenName) {
		if (strlen(talkName) > 1) {
			_listenScript = new AutoScript(_parent);
			loaded = _listenScript->loadScript(talkName, false);
		}
	} else if (strlen(listenName) > 1) {
		_listenScript = new AutoScript(_parent);
		loaded = _listenScript->loadScript(listenName, false);
	}

	if (!loaded) {
		delete _listenScript;
		_listenScript = nullptr;
	}

	_extNotify.setAutoSend(false);
}

ActorFidget::ActorFidget(int dynamicCtor) : GNotifyTarget(dynamicCtor), _fidgetState(0), _nextFidgetState(0), _idleScript(nullptr), _talkScript(nullptr), _listenScript(nullptr), _parent(nullptr), _extNotify(dynamicCtor), _attSentCount(0) {
	ClassInfo::registerObject("ActorFidget", this);

	_extNotify.setAutoSend(true);
}

ActorFidget::~ActorFidget() {
	ClassInfo::unregisterObject("ActorFidget", this);

	_extNotify.postAndAssign(nullptr);
	delete _listenScript;
	delete _talkScript;
	delete _idleScript;
}

void *ActorFidget::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActorFidget", kInstanceKindHeap);
}

void ActorFidget::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ActorFidget::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("ActorFidget", 3, 68, 500, reinterpret_cast<CreateInstanceFunction>(&ActorFidget::createInstance), reinterpret_cast<PersistCallbackFunction>(&ActorFidget::serializeFieldsCallback), nullptr, 1, parents);
}

ActorFidget *ActorFidget::createInstance() {
	return new ActorFidget(0);
}

void ActorFidget::serializeFieldsCallback(ActorFidget *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ActorFidget::serializeFields(Persist *persist, int version) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;

	Persist::persistValue(persist, "mFidgetState", &_fidgetState);
	Persist::persistValue(persist, "mNextFidgetState", &_nextFidgetState, &defaultZeroUnsigned);
	persist->persistInstanceReference("mpIdleScr", (void **)&_idleScript, ClassInfo::findByName("AutoScript"));
	persist->persistInstanceReference("mpTalkScr", (void **)&_talkScript, ClassInfo::findByName("AutoScript"));
	persist->persistInstanceReference("mpListenScr", (void **)&_listenScript, ClassInfo::findByName("AutoScript"));
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("Actor"));
	_extNotify.persist(persist, "mExtNotify");
	Persist::persistValue(persist, "mAttSentCount", &_attSentCount, &defaultZeroInt);
	Persist::persistString(persist, "msSetFilename", &_setFilename);
}

void ActorFidget::attention(const Notify *notify, bool unusedFlag, bool puppetCleanup, int cleanupCode) {
	Notify param(notify);

	if (_fidgetState == kFidgetIdle) {
		Notify moved(&param);

		_parent->setState(3);
		_idleScript->requestFinish(&moved);
	} else if (_fidgetState == kFidgetIdleComplex) {
		if (_attSentCount) {
			if (!_setFilename.empty()) {
				Notify moved(&param);

				_extNotify.postAndAssign(&moved);
			}
		} else {
			_attSentCount = 1;

			Notify moved(&param);

			_extNotify.postAndAssign(&moved);

			Notify cleanup(static_cast<GNotifyTarget *>(this), cleanupCode);
			Notify empty((const Notify *)nullptr);

			_idleScript->attention(&empty, &cleanup, unusedFlag, puppetCleanup);
		}
	} else if (_fidgetState == kFidgetTalk) {
		if (_talkScript->isComplexScript()) {
			if (_attSentCount) {
				if (!_setFilename.empty()) {
					Notify moved(&param);

					_extNotify.postAndAssign(&moved);
				}
			} else {
				_attSentCount = 1;

				Notify moved(&param);

				_extNotify.postAndAssign(&moved);

				Notify cleanup(static_cast<GNotifyTarget *>(this), cleanupCode);
				Notify empty((const Notify *)nullptr);

				_talkScript->attention(&empty, &cleanup, unusedFlag, puppetCleanup);
			}
		} else {
			Notify moved(&param);

			_parent->setState(3);
			_talkScript->requestFinish(&moved);
		}
	} else if (_fidgetState == kFidgetListen) {
		if (!_listenScript->isComplexScript()) {
			Notify moved(&param);

			_parent->setState(3);
			_listenScript->requestFinish(&moved);
		} else if (!_attSentCount) {
			_attSentCount = 1;

			Notify moved(&param);

			_extNotify.postAndAssign(&moved);

			Notify cleanup(static_cast<GNotifyTarget *>(this), cleanupCode);
			Notify empty((const Notify *)nullptr);

			_listenScript->attention(&empty, &cleanup, unusedFlag, puppetCleanup);
		} else if (!_setFilename.empty()) {
			Notify moved(&param);

			_extNotify.postAndAssign(&moved);
		}
	}

	param.postAndAssign(nullptr);
}

void ActorFidget::requestIdleFidget(const char *name) {
	_setFilename = name;
	_attSentCount++;

	Notify notify(getHandle(), 4);

	g_engine->postNotify(&notify);
}

void ActorFidget::setFidget(const char *name, int type, const Notify *notify) {
	Notify param(notify);

	if (!name || !*name) {
		Notify moved(&param);

		clearFidget(type, &moved);
		param.postAndAssign(nullptr);
		return;
	}

	if (type == 0) {
		if (!_attSentCount)
			_setFilename = name;

		bool finished = false;

		if (_idleScript && _idleScript->getRunning()) {
			if (_idleScript->isComplexScript()) {
				if (_attSentCount) {
					if (Gk3Engine::isDeveloperMode())
						warning("Attempted SetActorFidget(%s) when %s came through first.", name, _setFilename.c_str());
				} else {
					Notify moved(&param);

					attention(&moved, true, false, 1);
				}

				finished = true;
			} else {
				Notify empty((const Notify *)nullptr);

				_idleScript->stop(&empty);
			}
		}

		if (!finished) {
			delete _idleScript;
			_idleScript = new AutoScript(_parent);
			_idleScript->loadScript(_setFilename.c_str(), false);
			_setFilename.clear();

			if (!_parent->getState()) {
				if (_fidgetState != kFidgetTalk && _fidgetState != kFidgetListen) {
					uint32 state = _idleScript->isComplexScript() ? 1 : 0;

					_fidgetState = state;
					_nextFidgetState = state;
					_idleScript->start();
				}
			}
		}
	} else if (type == 1) {
		bool same = _listenScript && _listenScript->getFileName().equalsIgnoreCase(name);
		if (!same) {
			if (_listenScript) {
				if (_listenScript->isComplexScript() && _listenScript->getRunning() && Gk3Engine::isDeveloperMode())
					warning("SetFidget attempted to stop a complex listen Gas - error, not supported.");

				Notify empty((const Notify *)nullptr);

				_listenScript->stop(&empty);
			}

			delete _listenScript;
			_listenScript = new AutoScript(_parent);
			_listenScript->loadScript(name, false);

			if (!_parent->getState() && _fidgetState == kFidgetListen) {
				_fidgetState = kFidgetListen;
				_nextFidgetState = kFidgetListen;
				_listenScript->start();
			}
		}
	} else if (type == 2) {
		bool same = _talkScript && _talkScript->getFileName().equalsIgnoreCase(name);
		if (!same) {
			if (_talkScript) {
				if (_talkScript->isComplexScript() && _talkScript->getRunning() && Gk3Engine::isDeveloperMode())
					warning("SetFidget attempted to stop a complex talk Gas - error, not supported.");

				Notify empty((const Notify *)nullptr);

				_talkScript->stop(&empty);
			}

			delete _talkScript;
			_talkScript = new AutoScript(_parent);
			_talkScript->loadScript(name, false);

			if (!_parent->getState() && _fidgetState == kFidgetTalk) {
				_fidgetState = kFidgetTalk;
				_nextFidgetState = kFidgetTalk;
				_talkScript->start();
			}
		}
	}

	param.postAndAssign(nullptr);
}

void ActorFidget::clearFidget(uint32 type, const Notify *notify) {
	Notify param(notify);

	if ((type || _fidgetState >= kFidgetTalk) && (type != 1 || _fidgetState != kFidgetListen) && (type != 2 || _fidgetState != kFidgetTalk)) {
		if (type == 0) {
			delete _idleScript;
			_idleScript = nullptr;
		} else if (type == 1) {
			delete _listenScript;
			_listenScript = nullptr;
		} else if (type == 2) {
			delete _talkScript;
			_talkScript = nullptr;
		}
	} else {
		Notify moved(&param);

		stopFidget(true, false, &moved);
	}

	param.postAndAssign(nullptr);
}

void ActorFidget::callToAttention(const Notify *notify, bool puppetCleanup) {
	Notify param(notify);

	_fidgetState = kFidgetIdleComplex;

	Notify moved(&param);

	attention(&moved, true, puppetCleanup, 0);
	_idleScript->start();
	param.postAndAssign(nullptr);
}

void ActorFidget::stopFidget(bool deleteScript, bool requestFinish, const Notify *notify) {
	Notify param(notify);

	if (_parent->getState() != 3) {
		if (_fidgetState == kFidgetIdle) {
			Notify moved(&param);

			if (requestFinish) {
				_idleScript->requestFinish(&moved);
			} else {
				_idleScript->stop(&moved);
				_nextFidgetState = kFidgetNone;
				_fidgetState = kFidgetNone;
				_parent->setState(3);

				if (deleteScript) {
					delete _idleScript;
					_idleScript = nullptr;
				}
			}
		} else if (_fidgetState == kFidgetIdleComplex) {
			Notify moved(&param);

			attention(&moved, true, false, 0);
		} else if (_fidgetState == kFidgetTalk) {
			if (_talkScript->isComplexScript()) {
				Notify moved(&param);

				attention(&moved, true, false, 0);
			} else {
				Notify moved(&param);

				if (requestFinish) {
					_talkScript->requestFinish(&moved);
				} else {
					_talkScript->stop(&moved);
					_nextFidgetState = kFidgetNone;
					_fidgetState = kFidgetNone;
					_parent->setState(3);

					if (deleteScript) {
						delete _talkScript;
						_talkScript = nullptr;
					}
				}
			}
		} else if (_fidgetState == kFidgetListen) {
			if (_listenScript->isComplexScript()) {
				Notify moved(&param);

				attention(&moved, true, false, 0);
			} else {
				Notify moved(&param);

				if (requestFinish) {
					_listenScript->requestFinish(&moved);
				} else {
					_listenScript->stop(&moved);
					_nextFidgetState = kFidgetNone;
					_fidgetState = kFidgetNone;
					_parent->setState(3);

					if (deleteScript) {
						delete _listenScript;
						_listenScript = nullptr;
					}
				}
			}
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Warning: StopFidget called twice on %s or when Actor state was kActorOther.", _parent->getWalkerMgr()->getCharacterData()->modelName.c_str());
	}

	param.postAndAssign(nullptr);
}

void ActorFidget::startFidget(int type, const Notify *notify) {
	Notify param(notify);
	AutoScript *script = nullptr;
	bool checkScript = true;

	if (type == 0)
		script = _idleScript;
	else if (type == 1)
		script = _listenScript;
	else if (type == 2)
		script = _talkScript;
	else
		checkScript = false;

	if (checkScript && (!script || script->getRunning())) {
		param.postAndAssign(nullptr);
		return;
	}

	if (_parent->getWalkerMgr()->getCurWalkState() != ActorWalker::kWalkStateDone) {
		Notify empty((const Notify *)nullptr);

		_parent->stopWalkingWithNotify(&empty);
	}

	if (_fidgetState == kFidgetIdleComplex) {
		Notify empty((const Notify *)nullptr);

		attention(&empty, false, false, type == 2 ? 2 : 3);
		param.postAndAssign(nullptr);
		return;
	}

	if (_fidgetState != kFidgetNone) {
		Notify empty((const Notify *)nullptr);

		stopFidget(false, false, &empty);
	}

	if (type == 0) {
		if (_idleScript) {
			_fidgetState = _idleScript->isComplexScript() ? 1 : 0;
			_parent->setState(0);
			_nextFidgetState = _fidgetState;
			_idleScript->start();
		}
	} else if (type == 1) {
		if (_listenScript) {
			_fidgetState = kFidgetListen;
			_parent->setState(0);
			_nextFidgetState = _fidgetState;
			_listenScript->start();
		}
	} else if (type == 2 && _talkScript) {
		_fidgetState = kFidgetTalk;
		_parent->setState(0);
		_nextFidgetState = _fidgetState;
		_talkScript->start();
	}

	param.postAndAssign(nullptr);
}

void ActorFidget::walkToCleanupPosition(const Notify *notify, bool useAlt) {
	Notify param(notify);

	if (_attSentCount == 0) {
		_attSentCount = 1;

		Notify moved(&param);

		_extNotify.postAndAssign(&moved);

		Notify cleanup(static_cast<GNotifyTarget *>(this), 0);

		_idleScript->walkToCleanupPosition(&cleanup, useAlt);
	}

	param.postAndAssign(nullptr);
}

bool ActorFidget::hasCleanupEndAnim(bool useAlt) {
	return _idleScript && _idleScript->hasCleanupEndAnim(useAlt);
}

void ActorFidget::queueFidget(int type) {
	Animator *animator = g_engine->getApp()->getAnimator();
	bool queue = false;

	if (_parent->getWalkerMgr()->getCurWalkState() != ActorWalker::kWalkStateDone) {
		queue = true;
	} else if (_fidgetState != kFidgetNone) {
		if (!animator->isActorAnimating(_parent))
			return;

		queue = true;
	}

	if (queue) {
		if (type) {
			if (type == 2)
				_nextFidgetState = kFidgetTalk;
			else
				_nextFidgetState = kFidgetListen;
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Fidget Queue attempted an idle transition.");
		}

		return;
	}

	if (!animator->findRecordByActor(_parent)) {
		if (_parent->getWalkerMgr()->getCurWalkState() == ActorWalker::kWalkStateDone) {
			Notify empty((const Notify *)nullptr);

			startFidget(type, &empty);
		}
	}
}

bool ActorFidget::startQueuedFidget() {
	if (_parent->getWalkerMgr()->getCurWalkState() != ActorWalker::kWalkStateDone)
		return false;

	if (_fidgetState < kFidgetTalk)
		return false;

	if (_fidgetState == kFidgetNone)
		return false;

	if (_idleScript && _idleScript->isComplexScript())
		return false;

	if (_nextFidgetState == _fidgetState)
		return false;

	Notify empty((const Notify *)nullptr);

	startFidget(_nextFidgetState == kFidgetTalk ? 2 : 1, &empty);
	return true;
}

void ActorFidget::abortFidget() {
	AutoScript *script;

	if (_fidgetState <= kFidgetIdleComplex) {
		script = _idleScript;
	} else if (_fidgetState == kFidgetTalk) {
		script = _talkScript;
	} else {
		if (_fidgetState != kFidgetListen)
			return;

		script = _listenScript;
	}

	script->halt();
	_fidgetState = kFidgetNone;
	_parent->setState(3);
	_nextFidgetState = _fidgetState;
}

void ActorFidget::onNotifyTarget(int code) {
	_attSentCount--;

	if (code == 0) {
		_fidgetState = kFidgetNone;
		_parent->setState(3);
		_extNotify.postAndClear();

		if (_idleScript)
			_idleScript->halt();
	} else if (code == 1) {
		_fidgetState = kFidgetNone;

		Notify moved(&_extNotify);
		Common::String filename = _setFilename;

		setFidget(filename.c_str(), 0, &moved);
	} else if (code == 2) {
		_fidgetState = kFidgetNone;

		Notify moved(&_extNotify);

		startFidget(2, &moved);
	} else if (code == 3) {
		_fidgetState = kFidgetNone;

		Notify moved(&_extNotify);

		startFidget(1, &moved);
	} else if (code == 4) {
		Notify empty((const Notify *)nullptr);
		Common::String filename = _setFilename;

		setFidget(filename.c_str(), 0, &empty);
	}
}

ActorLookit::ActorLookit() : EventQueue(), _actor(nullptr), _timeoutActive(false), _timeoutDuration(0), _timeoutDeadline(0) {
	ClassInfo::registerObject("ActorLookit", this);
}

ActorLookit::~ActorLookit() {
	ClassInfo::unregisterObject("ActorLookit", this);
}

void *ActorLookit::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActorLookit", kInstanceKindTransient);
}

void ActorLookit::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *ActorLookit::initClassInfo() {
	return new ClassInfo("ActorLookit", 1, 68, 500, nullptr, nullptr, nullptr, 0, nullptr);
}

void ActorLookit::setActor(Actor *actor) {
	_actor = actor;
}

void ActorLookit::lookAt(int eyesMode, int headMode, int bodyMode, const RefPtr<LookTarget> &target, int duration, int priority) {
	RefPtr<ActorLookitEvent> event(new ActorLookitEvent(this));
	bool queueEventNeeded = false;

	event->setEndTime(0);
	event->setDuration(duration);

	Notify eventNotify(static_cast<EventQueue *>(this), event->getNotifyCode());

	event->setNotify(&eventNotify);
	event->target = target;
	event->priority = priority;
	event->lowPriority = priority < 1;
	event->actor = _actor;
	event->face = nullptr;
	event->eyesMode = 0;
	event->head = nullptr;
	event->headMode = 0;
	event->bodyMode = bodyMode;

	if (_actor->isFaceAttached() && eyesMode) {
		ActorFace *face = _actor->getFace();
		ActorFaceEyes *eyes = face->getEyes();

		event->face = face;
		event->eyesMode = eyesMode;

		switch (eyesMode) {
		case 1:
			queueEventNeeded = true;
			break;

		case 2: {
			Vec2 left;
			Vec2 right;

			eyes->getLook(&left, &right);
			eyes->getLookQueue()->queueIdleEvent(duration, 2, nullptr);
			eyes->setLook(&left, &right, false);
			break;
		}

		case 3:
			eyes->getLookQueue()->queueIdleEvent(duration, 2, nullptr);
			eyes->setLook(&Vec2::zero, &Vec2::zero, false);
			break;

		case 4:
			eyes->getLookQueue()->stopIdleEvent();
			break;

		default:
			break;
		}
	}

	HeadTurn *head = _actor->getHead();
	if (head && headMode) {
		event->head = head;
		event->headMode = headMode;

		switch (headMode) {
		case 1:
			queueEventNeeded = true;
			break;

		case 2:
			head->turnByOffset(&Vec2::zero, duration, 2, nullptr);
			break;

		case 3:
			head->setAnglesAndQueueIdle(&Vec2::zero, duration, 2, nullptr);
			break;

		case 4:
			head->stopIdleEvent();
			break;

		default:
			break;
		}
	}

	if (bodyMode == 1) {
		queueEventNeeded = true;
	} else if (bodyMode > 1) {
		if (bodyMode <= 3)
			setTimeout(duration);
		else if (bodyMode == 4)
			_timeoutActive = false;
	}

	if (queueEventNeeded)
		queueEvent(event, priority, 0, 0, 0);
}

void ActorLookit::cancelLookAt() {
	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getType() == kActorFaceEventLookAt)
		stop(0, nullptr);
}

void ActorLookit::setTimeout(int duration) {
	_timeoutDeadline = 0;
	_timeoutActive = true;
	_timeoutDuration = duration;
}

void ActorLookit::updateTime(uint32 time) {
	if (_timeoutActive) {
		if (_timeoutDeadline != -1) {
			if (!_timeoutDeadline)
				_timeoutDeadline = time + _timeoutDuration;

			if (time >= (uint32)_timeoutDeadline || !_timeoutDuration)
				_timeoutActive = false;
		}
	}

	EventQueue::updateTime(time);
}

void ActorLookit::onSlot10(const RefPtr<ActorFaceEvent> &event, int mode) {
	if (event->getType() == kActorFaceEventLookAt)
		cancelLookEvent(event, mode);
}

void ActorLookit::onSlot11(const RefPtr<ActorFaceEvent> &event, int unused, int mode) {
	if (event->getType() == kActorFaceEventLookAt)
		cancelLookEvent(event, mode);
}

void ActorLookit::startEvent(const RefPtr<ActorFaceEvent> &event) {
	ActorLookitEvent *lookEvent = static_cast<ActorLookitEvent *>(event.get());
	if (lookEvent->getType() == kActorFaceEventLookAt) {
		if (lookEvent->eyesMode)
			lookEvent->face->lookAt(lookEvent->target, lookEvent->lowPriority, lookEvent->priority);

		if (lookEvent->headMode) {
			Vec2 angles;

			lookEvent->head->computeLookAngles(&angles, lookEvent->target.get()->getPosition());
			lookEvent->head->lookAtAngles(&angles, lookEvent->lowPriority, lookEvent->priority, true);
		}
	}
}

void ActorLookit::onNotifyTarget(int code) {
	EventQueue::onNotifyTarget(code);

	RefPtr<ActorFaceEvent> current = getCurrentOrNextEvent();
	if (current.get() && current->getNotifyCode() == code && current->getType() == kActorFaceEventLookAt)
		cancelLookEvent(current, 0);
}

void ActorLookit::cancelLookEvent(const RefPtr<ActorFaceEvent> &event, int mode) {
	ActorLookitEvent *lookEvent = static_cast<ActorLookitEvent *>(event.get());
	if (lookEvent->getType() == kActorFaceEventLookAt) {
		if (lookEvent->eyesMode && lookEvent->face->getEyes()->getLookQueue()->containsEvent(kActorFaceEventLookAt))
			lookEvent->face->getEyes()->cancelLookAt();

		if (lookEvent->headMode && lookEvent->head->containsEvent(kActorFaceEventLookAt))
			lookEvent->head->stopLookAt();
	}

	advance();
}

ActorLookitEvent::ActorLookitEvent(ActorLookit *lookitQueue) : ActorFaceEyesEvent(kActorFaceEventLookAt), priority(0), lowPriority(false), actor(nullptr), lookit(lookitQueue), face(nullptr), eyesMode(0), head(nullptr), headMode(0), bodyMode(0) {
}

ActorLookitEvent::~ActorLookitEvent() {
}

int32 ActorLookitEvent::updateTime(int32 time) {
	ActorFaceEyesEvent::updateTime(time);

	const float *worldPosition = target.get()->getPosition();
	float headSpace[3];
	float bodySpace[3];

	headSpace[0] = worldPosition[0];
	headSpace[1] = worldPosition[1];
	headSpace[2] = worldPosition[2];
	actor->toHeadAndBodySpace(headSpace, bodySpace);

	Vec2 overshoot = Vec2::zero;
	bool eyesActive = face && face->getEyes()->getLookQueue()->containsEvent(kActorFaceEventLookAt);
	bool headActive = head && head->containsEvent(kActorFaceEventLookAt);
	bool turnBody = bodyMode == 1 && !lookit->isTimeoutActive() && actor->getWalkerMgr()->getCurWalkState() == ActorWalker::kWalkStateDone;

	if (eyesActive) {
		bool eyesOk;

		if (lowPriority && headActive)
			eyesOk = face->getEyes()->checkEyeShortFieldOfView(headSpace, &overshoot);
		else
			eyesOk = face->getEyes()->checkEyeFieldOfView(worldPosition, &overshoot);

		if (eyesOk)
			return 0;
	}

	if (headActive) {
		if (!eyesActive) {
			Vector3 headVector(headSpace[0], headSpace[1], headSpace[2]);

			overshoot.x = (float)atan2(headSpace[0], headSpace[2]);
			overshoot.y = headVector.getPitch();
			eyesActive = true;
			overshoot.x = overshoot.x - head->getAngleHoriz();
			overshoot.y = overshoot.y - head->getAngleVert();
		}

		const Vec4 *limits;

		if (lowPriority && eyesActive)
			limits = head->getLookLimits();
		else
			limits = head->getTurnLimits();

		bool headOk = head->checkLookLimits(&overshoot, limits, nullptr);
		Vector3 bodyVector(bodySpace[0], bodySpace[1], bodySpace[2]);
		Vec2 bodyAngles;

		bodyAngles.x = (float)atan2(bodySpace[0], bodySpace[2]);
		bodyAngles.y = bodyVector.getPitch();
		head->lookAtAngles(&bodyAngles, lowPriority, priority, !turnBody);

		if (headOk)
			return 0;
	}

	if (turnBody) {
		ActorWalker *walker = actor->getWalkerMgr();
		Vector3 position(walker->getCurPos()->x, walker->getCurPos()->y, walker->getCurPos()->z);
		float heading = position.headingTo(worldPosition);
		float difference = heading - walker->getCurHeading();
		while (difference < -kPi)
			difference = difference + kTwoPi;

		while (difference > kPi)
			difference = difference - kTwoPi;

		if (difference < 0.0f)
			difference = -difference;

		if (difference > kLookitTurnThresholdRadians) {
			Notify empty;

			actor->walkToPointWithHeading(&position.x, heading, &empty, 1, 1, 0);
		}
	}

	return 0;
}

} // End of namespace Gk3
