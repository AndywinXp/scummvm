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
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_node.h"
#include "gk3/game/anim_prop.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/cleanup_script.h"
#include "gk3/game/hdr_node.h"
#include "gk3/game/list_node.h"
#include "gk3/game/model_object.h"
#include "gk3/game/one_of_node.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AutoScript::AutoScript(AnimProp *owner) : CScript(0, nullptr, nullptr), _parent(owner), _actorParent(nullptr) {
	_curAnim = 0;
	_cleanupScript = nullptr;
	_prevAnim = 0;
	_nextAnim = 0;
	initFields();
}

AutoScript::AutoScript(Actor *actor) : CScript(0, nullptr, nullptr), _parent(actor), _actorParent(actor) {
	_curAnim = 0;
	_cleanupScript = nullptr;
	_prevAnim = 0;
	_nextAnim = 0;
	initFields();
}

AutoScript::AutoScript(int dynamicCtor) : CScript(dynamicCtor), _parent(nullptr), _actorParent(nullptr), _hdr(nullptr), _labelList(nullptr), _current(nullptr), _prevNodeToAffectModel(nullptr), _readError(false), _curAnim(0), _stopRequested(false), _finishing(false), _running(0), _cleanupStateId(0), _isComplex(false), _puppetCleanup(false), _altCleanupExists(false), _cleanupScript(nullptr), _doCleanup(false), _prevAnim(0), _nextAnim(0), _nearTarget(nullptr), _checkNear(false), _nearNounTwo(0), _notNearTarget(nullptr), _checkNotNear(false), _notNearNounTwo(0), _viewTarget(nullptr), _checkView(false), _viewDistance(0.0f) {
	for (int i = 0; i < kRegisterCount; i++)
		_registers[i] = 0;
}

AutoScript::~AutoScript() {
	if (_hdr) {
		ScrNode *node = _hdr->_next;
		ScrNode *current = node;

		if (node != _hdr) {
			do {
				node = node->_next;

				if (current->_nodeType == kScrNodeOneOf) {
					ScrNode *entry = static_cast<OneOfNode *>(current)->_nodeList;
					while (entry) {
						ScrNode *following = entry->_next;

						delete entry;
						entry = following;
					}
				}

				delete current;
				current = node;
			} while (node != _hdr);
		}

		delete node;
	}

	ListNode *label = _labelList;
	while (label) {
		ListNode *following = static_cast<ListNode *>(label->_next);

		delete label;
		label = following;
	}

	delete _cleanupScript;
	_cleanupNotify.postAndAssign(nullptr);
	_extNotify.postAndAssign(nullptr);
}

AutoScript *AutoScript::createInstance() {
	return new AutoScript(0);
}

void AutoScript::serializeFieldsCallback(AutoScript *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AutoScript::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int defaultAnimRef = 0;
	const int defaultNounNone = 0;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;

	Persist::persistString(persist, "mFileName", &_fileName);
	persist->persistInstanceReference("mpParent", (void **)&_parent, ClassInfo::findByName("AnimProp"));
	persist->persistInstanceReference("mpActorParent", (void **)&_actorParent, ClassInfo::findByName("Actor"));
	persist->persistInstanceReference("mpHdr", (void **)&_hdr, ClassInfo::findByName("ScrNode"));
	persist->persistInstanceReference("mpLabelList", (void **)&_labelList, ClassInfo::findByName("ListNode"));
	persist->persistInstanceReference("mpCurrent", (void **)&_current, ClassInfo::findByName("ScrNode"));
	persist->persistInstanceReference("mpPrevNodeToAffectModel", (void **)&_prevNodeToAffectModel, ClassInfo::findByName("ScrNode"));
	persist->serializeIntVectorRange("miRegisters", _registers, _registers + kRegisterCount, 1);
	Persist::persistBool(persist, "mbReadError", &_readError, &defaultFalse);
	persist->persistAnimHandle("mhCurAnim", &_curAnim, &defaultAnimRef);
	Persist::persistBool(persist, "mStop", &_stopRequested, &defaultFalse);
	Persist::persistBool(persist, "mFinishing", &_finishing, &defaultFalse);
	_extNotify.persist(persist, "mExtNotify");
	Persist::persistValue(persist, "mRunning", &_running, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mCleanupState", &_cleanupStateId, &defaultZeroUnsigned);
	Persist::persistBool(persist, "mbIsComplex", &_isComplex, &defaultFalse);
	_cleanup.persist(persist, "mstCleanup");
	_altCleanup.persist(persist, "mstAltCleanup");
	Persist::persistBool(persist, "mbPuppetCleanup", &_puppetCleanup);
	Persist::persistBool(persist, "mbAltCleanupExists", &_altCleanupExists);
	_cleanupNotify.persist(persist, "mCleanupNotify");
	persist->persistInstanceReference("mCleanUpScr", (void **)&_cleanupScript, ClassInfo::findByName("CScript"));
	Persist::persistBool(persist, "mbDoCleanUp", &_doCleanup);
	persist->persistAnimHandle("mhPrevAnim", &_prevAnim, &defaultAnimRef);
	persist->persistAnimHandle("mhNextAnim", &_nextAnim, &defaultAnimRef);
	persist->serializeMapStringToFloatString("mNearMap", &_nearMap, 1);
	persist->persistInstanceReference("mpNearTarget", (void **)&_nearTarget, ClassInfo::findByName("ScrNode"));
	Persist::persistBool(persist, "mbCheckNear", &_checkNear, &defaultFalse);
	persist->persistNounText("mNearNounTwo", &_nearNounTwo, &defaultNounNone);
	persist->serializeMapStringToFloatString("mNotNearMap", &_notNearMap, 1);
	persist->persistInstanceReference("mpNotNearTarget", (void **)&_notNearTarget, ClassInfo::findByName("ScrNode"));
	Persist::persistBool(persist, "mbCheckNotNear", &_checkNotNear, &defaultFalse);
	persist->persistNounText("mNotNearNounTwo", &_notNearNounTwo, &defaultNounNone);
	persist->serializeMapStringToFloatString("mViewMap", &_viewMap, 1);
	persist->persistInstanceReference("mpViewTarget", (void **)&_viewTarget, ClassInfo::findByName("ScrNode"));
	Persist::persistBool(persist, "mbCheckView", &_checkView, &defaultFalse);
	Persist::persistValue(persist, "mViewDistance", &_viewDistance, &defaultZeroFloat);
}

void AutoScript::initFields() {
	_hdr = new HdrNode();
	_hdr->_next = _hdr;
	_hdr->_prev = _hdr;
	_current = _hdr;
	_labelList = nullptr;
	_prevNodeToAffectModel = nullptr;

	for (int i = 0; i < kRegisterCount; i++)
		_registers[i] = 0;

	_readError = false;
	_curAnim = 0;
	_stopRequested = false;
	_finishing = false;
	_extNotify.setAutoSend(false);
	_running = 0;
	_cleanupStateId = 0;
	_isComplex = false;
	_puppetCleanup = false;
	_altCleanupExists = false;
	_cleanupNotify.setAutoSend(false);
	_doCleanup = false;
	_prevAnim = 0;
	_nextAnim = 0;
	_nearTarget = nullptr;
	_checkNear = false;
	_nearNounTwo = 0;
	_notNearTarget = nullptr;
	_checkNotNear = false;
	_notNearNounTwo = 0;
	_viewTarget = nullptr;
	_checkView = false;
	_viewDistance = 2147483648.0f;
}

void AutoScript::start() {
	_stopRequested = false;
	_finishing = false;
	_current = _hdr;

	for (int i = 0; i < kRegisterCount; i++)
		_registers[i] = 0;

	_running = 1;
	CScript::start();
}

void AutoScript::stop(const Notify *notify) {
	Notify param(notify);
	Animator *animator = g_engine->getApp()->getAnimator();

	_stopRequested = true;

	if (!_isComplex || !_running) {
		if (_curAnim) {
			animator->stopAnim(_curAnim, 0xFFFF, 0);
			_curAnim = 0;
			_finishing = false;
		}

		if (param.getTarget()) {
			Notify moved(&param);

			setExtNotify(&moved);
			forceStop();
		} else {
			_running = 0;
			CScript::stop();
		}
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Stop is calling Attention, error.");

		Notify empty(0, 0);
		Notify moved(&param);

		attention(&moved, &empty, 0, false);
	}

	param.postAndAssign(nullptr);
}

void AutoScript::requestFinish(const Notify *notify) {
	Notify param(notify);
	Animator *animator = g_engine->getApp()->getAnimator();

	_stopRequested = true;
	_finishing = true;

	if (!param.getTarget()) {
		clearExtNotify();
	} else {
		Notify moved(&param);

		setExtNotify(&moved);
	}

	_state = 0;

	if (_actorParent) {
		if (!animator->isActorAnimating(_actorParent))
			setWakeDelay(1);

		animator->startActorMorph(_actorParent, -1);
	} else {
		if (!animator->isModelAnimating(_parent->getName()))
			setWakeDelay(1);
	}

	param.postAndAssign(nullptr);
}

void AutoScript::halt() {
	if (_curAnim) {
		g_engine->getApp()->getAnimator()->stopAnim(_curAnim, 0xFFFF, 0);
		_curAnim = 0;
		_finishing = false;
	}

	if (_cleanupScript)
		_cleanupScript->stop();

	CScript::stop();
	_running = 0;
}

void AutoScript::attention(const Notify *extNotify, const Notify *cleanupNotify, int unused, bool puppetCleanup) {
	Notify extParam(extNotify);
	Notify cleanupParam(cleanupNotify);

	_puppetCleanup = puppetCleanup;

	if (extParam.getTarget()) {
		Notify moved(&extParam);

		setExtNotify(&moved);
	}

	if (cleanupParam.getTarget()) {
		Notify source(&cleanupParam);

		_cleanupNotify.postAndAssign(&source);
	}

	if (_isComplex) {
		_doCleanup = true;
		g_engine->getApp()->getAnimator()->startActorMorph(_actorParent, -1);
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Attention called on a flat file, an error.");

		forceStop();
	}

	extParam.postAndAssign(nullptr);
	cleanupParam.postAndAssign(nullptr);
}

void AutoScript::walkToCleanupPosition(const Notify *notify, bool useAlt) {
	Notify param(notify);
	Notify empty(0, 0);

	_running = 0;
	_curAnim = 0;
	stop(&empty);

	CleanupState *state = &_cleanup;

	if (useAlt && _altCleanupExists)
		state = &_altCleanup;

	Notify moved(&param);

	if (!state->_interruptPosName.empty())
		_actorParent->approachWalkTo(state->_interruptPosName.c_str(), &moved, 0, 0, 1);
	else
		_actorParent->walkToPosition(&state->_interruptPos, &moved, 0, 0, 1);

	param.postAndAssign(nullptr);
}

bool AutoScript::hasCleanupEndAnim(bool useAlt) {
	int endAnim;

	if (useAlt && _altCleanupExists)
		endAnim = _altCleanup._endAnim;
	else
		endAnim = _cleanup._endAnim;

	return endAnim != 0;
}

void AutoScript::startCleanup() {
	CScript::stop();
	_running = 2;
	_doCleanup = false;

	bool isNormal = true;

	if (_puppetCleanup && _altCleanupExists)
		isNormal = false;

	delete _cleanupScript;
	_cleanupScript = new CleanupScript(this, isNormal);
	_cleanupScript->start();
}

void AutoScript::forceStop() {
	if (_actorParent) {
		_actorParent->getFidgetMgr()->setFidgetStates(4);
		_actorParent->setState(3);
	}

	_extNotify.postAndClear();
	_finishing = false;
	_running = 0;

	Notify empty(0, 0);

	stop(&empty);
}

void AutoScript::setExtNotify(const Notify *notify) {
	_extNotify.postAndAssign(notify);
}

void AutoScript::clearExtNotify() {
	_extNotify.postAndAssign(nullptr);
}

} // End of namespace Gk3
