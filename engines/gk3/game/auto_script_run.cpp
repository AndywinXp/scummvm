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
#include "gk3/anim/g_anim.h"
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/animator.h"
#include "gk3/game/anim_node.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/choose_walk_node.h"
#include "gk3/game/cleanup_script.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/dlg_node.h"
#include "gk3/game/expression_node.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/glance_node.h"
#include "gk3/game/goto_node.h"
#include "gk3/game/if_node.h"
#include "gk3/game/location_node.h"
#include "gk3/game/look_at_node.h"
#include "gk3/game/math_node.h"
#include "gk3/game/new_idle_node.h"
#include "gk3/game/one_of_node.h"
#include "gk3/game/reset_ipos_node.h"
#include "gk3/game/set_mood_node.h"
#include "gk3/game/turn_head_node.h"
#include "gk3/game/wait_node.h"
#include "gk3/game/walk_to_node.h"
#include "gk3/interface/app.h"

namespace Gk3 {

bool AutoScript::isAnimMissingFromMap(int animHandle, const CleanupState *state) {
	Common::String name = g_engine->getAnim(animHandle)->getName();
	return state->_animMap.find(name) == state->_animMap.end();
}

int AutoScript::runStep(int step) {
	int result = 2;
	bool compare = false;
	Animator *animator = g_engine->getApp()->getAnimator();

	if (_actorParent && !_actorParent->isVisible()) {
		Notify empty(0, 0);

		stop(&empty);
		_actorParent->setState(3);
		return 2;
	}

	if (step) {
		if (_finishing)
			forceStop();

		return 2;
	}

	ScrNode *current = _current;
	if (current->_nodeType == kScrNodeNewIdle && _doCleanup) {
		startCleanup();
		return 3;
	}

	ScrNode *node = current->_next;
	int curAnim = _curAnim;

	_current = node;

	if (curAnim)
		_prevAnim = curAnim;

	_curAnim = 0;

	if (_checkView)
		checkWhenInView();

	if (_viewTarget) {
		node = _viewTarget;
		_viewTarget = nullptr;
	}

	if (_checkNear)
		checkWhenNear();

	if (_nearTarget) {
		node = _nearTarget;
		_nearTarget = nullptr;
	}

	if (_checkNotNear)
		checkWhenNoLongerNear();

	if (_notNearTarget) {
		node = _notNearTarget;
		_notNearTarget = nullptr;
	}

	bool reachedAction = false;
	while (!reachedAction) {
		if (!node) {
			warning("AutoScript::runStep(): the script %s jumps to a missing node", _fileName.c_str());
			forceStop();
			return 3;
		}

		switch (node->_nodeType) {
		case kScrNodeClearMood:
			_actorParent->clearMood();
			node = node->_next;
			break;

		case kScrNodeExpression: {
			ExpressionNode *expression = static_cast<ExpressionNode *>(node);

			if (_actorParent->isFaceAttached())
				_actorParent->getFace()->playExpression(expression->_expression.c_str());

			node = node->_next;
			break;
		}

		case kScrNodeGlance: {
			GlanceNode *glance = static_cast<GlanceNode *>(node);
			if (glance->_x == -99999) {
				if (_actorParent->isFaceAttached())
					_actorParent->getFace()->getEyes()->glance(&glance->_left.x, &glance->_right.x, glance->_duration, 1, nullptr);
			} else {
				if (_actorParent->isFaceAttached())
					_actorParent->getFace()->getEyes()->glance(glance->_x, glance->_y, glance->_duration, 1, nullptr);
			}

			node = node->_next;
			break;
		}

		case kScrNodeGoto: {
			GotoNode *go = static_cast<GotoNode *>(node);
			ScrNode *target = go->_target;
			if (!target)
				target = findLabelNode(go->_label.c_str());

			node = target;
			break;
		}

		case kScrNodeHdr:
			forceStop();
			reachedAction = true;
			break;

		case kScrNodeIf: {
			IfNode *conditional = static_cast<IfNode *>(node);
			int value = _registers[conditional->_reg];

			if (conditional->_comparison == 0) {
				compare = value > conditional->_value;
			} else if (conditional->_comparison == 1) {
				compare = value == conditional->_value;
			} else if (conditional->_comparison == 2) {
				compare = value < conditional->_value;
			}

			if (!compare)
				node = node->_next;
			else
				node = conditional->_target;

			break;
		}

		case kScrNodeLabel:
			node = node->_next;
			break;

		case kScrNodeLocation: {
			int actorIndex;

			Gk3Engine::findActorByNoun(_actorParent->getNoun(), &actorIndex);
			g_engine->getApp()->getFlagMgr()->setActorLocation(actorIndex, static_cast<LocationNode *>(node)->_location);
			node = node->_next;
			break;
		}

		case kScrNodeLookAt: {
			LookAtNode *lookAt = static_cast<LookAtNode *>(node);
			Common::String actorName = Gk3Engine::nounToString(_actorParent->getNoun());

			g_engine->getApp()->getGenerics()->lookitNoun(actorName.c_str(), lookAt->_noun.c_str(), lookAt->_lookSpec.c_str(), lookAt->_duration, 0);
			node = node->_next;
			break;
		}

		case kScrNodeLoop:
			node = _hdr->_next;
			break;

		case kScrNodeNewIdle:
			_actorParent->getFidgetMgr()->requestIdleFidget(static_cast<NewIdleNode *>(node)->_script.c_str());
			_state = -1;
			_current = node;
			setWakeDelay(1);
			return 2;

		case kScrNodeResetIPos:
			if (_puppetCleanup && _altCleanupExists)
				_altCleanup._interruptPosName = static_cast<ResetIPOSNode *>(node)->_position;
			else
				_cleanup._interruptPosName = static_cast<ResetIPOSNode *>(node)->_position;

			node = node->_next;
			break;

		case kScrNodeSetMood:
			if (_actorParent->isFaceAttached())
				_actorParent->getFace()->setMood(static_cast<SetMoodNode *>(node)->_mood.c_str());

			node = node->_next;
			break;

		case kScrNodeStopLookAt: {
			Common::String actorName = Gk3Engine::nounToString(_actorParent->getNoun());

			g_engine->getApp()->getGenerics()->lookitCancel(actorName.c_str());
			node = node->_next;
			break;
		}

		case kScrNodeTurnHead: {
			TurnHeadNode *turn = static_cast<TurnHeadNode *>(node);

			_actorParent->turnHead(turn->_x, turn->_y, turn->_durationMs);
			node = node->_next;
			break;
		}

		case kScrNodeDec:
			_registers[static_cast<MathNode *>(node)->_reg]--;
			node = node->_next;
			break;

		case kScrNodeInc:
			_registers[static_cast<MathNode *>(node)->_reg]++;
			node = node->_next;
			break;

		case kScrNodeSet: {
			MathNode *math = static_cast<MathNode *>(node);

			_registers[math->_reg] = math->_value;
			node = node->_next;
			break;
		}

		default:
			reachedAction = true;
			break;
		}
	}

	_current = node;

	if (_doCleanup) {
		startCleanup();
		return 3;
	}

	if (_actorParent)
		_stopRequested = _actorParent->startQueuedFidget();

	if (_stopRequested) {
		_state = 0;
		setWakeDelay(1);
		return 3;
	}

	_state = -1;
	_prevNodeToAffectModel = node;

	Notify empty(0, 0);
	AnimNode *anim = nullptr;

	switch (node->_nodeType) {
	case kScrNodeAnim:
		anim = static_cast<AnimNode *>(node);
		break;

	case kScrNodeChooseWalk: {
		if (!_actorParent) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a ChooseWalk in fidget script with %s.", _parent->getName());

			return 1;
		}

		_prevAnim = 0;

		const Common::String *position = static_cast<ChooseWalkNode *>(node)->pickPosition();
		if (position)
			_actorParent->approachWalkTo(position->c_str(), &empty, 0, 0, 1);

		return result;
	}

	case kScrNodeDlg: {
		Notify scriptNotify;

		getNotifyHandle(&scriptNotify);
		g_engine->getApp()->getDialogueMgr()->playDialogue(static_cast<DlgNode *>(node)->_dialogue.c_str(), &scriptNotify, 1, 0);
		return result;
	}

	case kScrNodeOneOf: {
		OneOfNode *oneOf = static_cast<OneOfNode *>(node);
		if (oneOf->_numNodes == 0) {
			warning("AutoScript::runStep(): the ONEOF node has no animations");
			setWakeDelay(1);
			return result;
		}

		int choice = g_engine->getRandomValue() % oneOf->_numNodes;
		ScrNode *chosen = oneOf->_nodeList;

		while (choice > 0) {
			chosen = chosen->_next;
			choice--;
		}

		anim = static_cast<AnimNode *>(chosen);
		break;
	}

	case kScrNodeWait: {
		WaitNode *wait = static_cast<WaitNode *>(node);
		if (g_engine->getRandomValue() % 100 < wait->_randFreq) {
			_curAnim = 0;

			if (wait->_timerMax) {
				int range = wait->_timerMax - wait->_timerMin + wait->_timerMin;
				if (range == 0) {
					warning("AutoScript::runStep(): the wait range is zero");
					setWakeDelaySeconds((uint16)wait->_timerMin);
				} else {
					setWakeDelaySeconds((uint16)(wait->_timerMin + g_engine->getRandomValue() % range));
				}
			} else {
				setWakeDelaySeconds((uint16)wait->_timerMin);
			}

			return result;
		}

		setWakeDelay(1);
		return result;
	}

	case kScrNodeWalkTo: {
		if (!_actorParent) {
			if (Gk3Engine::isDeveloperMode())
				warning("Attempted a WalkTo in fidget script with %s.", _parent->getName());

			return 1;
		}

		WalkToNode *walkTo = static_cast<WalkToNode *>(node);

		_prevAnim = 0;

		if (walkTo->_position.empty())
			_actorParent->walkToPosition(&walkTo->_point, &empty, 0, 0, 1);
		else
			_actorParent->approachWalkTo(walkTo->_position.c_str(), &empty, 0, 0, 1);

		return result;
	}

	default:
		result = 3;

		if (Gk3Engine::isDeveloperMode())
			warning("Non-Looping gas file!");

		return result;
	}

	if (g_engine->getRandomValue() % 100 >= anim->_randFreq) {
		if (anim->_reg >= 0)
			_registers[anim->_reg] = 0;

		setWakeDelay(1);
		return result;
	}

	if (anim->_reg >= 0)
		_registers[anim->_reg] = 1;

	int32 frames;

	g_engine->getAnimFrame(anim->_anim, &frames);

	if (!frames) {
		if (Gk3Engine::isDeveloperMode())
			warning("Zero frame animation: %s", g_engine->getAnim(anim->_anim)->getName());

		setWakeDelay(1);
		return result;
	}

	_curAnim = anim->_anim;

	Notify scriptNotify;

	getNotifyHandle(&scriptNotify);
	animator->startAnim(anim->_anim, false, &scriptNotify, anim->_allowMove, false, true);
	return result;
}

int AutoScript::runCleanupStep(int step, bool isNormal) {
	int result = 2;
	CleanupState *state = &_cleanup;
	Animator *animator = g_engine->getApp()->getAnimator();
	bool fromNewIdle = false;

	if (!isNormal)
		state = &_altCleanup;

	switch (step) {
	case 0: {
		int nodeType = _current->_nodeType;
		bool immediate = false;
		bool endStep = false;
		bool afterAnim = false;
		bool afterWait = false;

		if (nodeType == kScrNodeNewIdle) {
			fromNewIdle = true;

			if (!_prevNodeToAffectModel)
				immediate = true;
			else
				nodeType = _prevNodeToAffectModel->_nodeType;
		}

		if (!immediate) {
			if (nodeType == kScrNodeAnim || nodeType == kScrNodeDlg || nodeType == kScrNodeOneOf)
				afterAnim = true;
			else if (nodeType == kScrNodeChooseWalk || nodeType == kScrNodeWalkTo)
				immediate = true;
			else if (nodeType == kScrNodeWait)
				afterWait = true;
			else
				endStep = true;
		}

		if (endStep)
			break;

		if (afterAnim) {
			if (!_prevAnim) {
				immediate = true;
			} else if (isAnimMissingFromMap(_prevAnim, state)) {
				_cleanupScript->_state = 1;
				_cleanupScript->setWakeDelay(1);
				break;
			} else if (fromNewIdle) {
				_cleanupStateId = 0;
				_cleanupScript->setWakeDelay(1);
				break;
			} else {
				Common::String name = g_engine->getAnim(_prevAnim)->getName();
				Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator entry = state->_animMap.find(name);
				if (entry != state->_animMap.end()) {
					_cleanupStateId = 1;
					_curAnim = g_engine->loadAnimHandle(entry->second.c_str(), -1, 0);
				}

				_cleanupScript->setWakeDelay(1);
				break;
			}
		}

		if (afterWait) {
			if (!_prevAnim || isAnimMissingFromMap(_prevAnim, state)) {
				immediate = true;
			} else {
				_cleanupStateId = 0;
				_cleanupScript->setWakeDelay(1);
				break;
			}
		}

		if (immediate) {
			_cleanupScript->_state = 1;
			_cleanupScript->setWakeDelay(1);
		}

		break;
	}

	case 1: {
		int selected;
		Common::String key;

		if (_cleanupStateId == 0)
			selected = _prevAnim;
		else if (_cleanupStateId == 1)
			selected = _curAnim;
		else if (_cleanupStateId == 2)
			selected = _nextAnim;
		else
			selected = 0;

		if (_cleanupStateId <= 2 && selected)
			key = g_engine->getAnim(selected)->getName();

		Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator entry = state->_animMap.find(key);
		if (entry == state->_animMap.end()) {
			if (_nextAnim)
				_curAnim = _nextAnim;

			_nextAnim = 0;

			if (!_curAnim) {
				_cleanupScript->setWakeDelay(1);
				break;
			}

			Notify notify;

			_cleanupScript->getNotifyHandle(&notify);
			animator->startAnim(_curAnim, false, &notify, true, false, true);
			break;
		}

		_cleanupScript->_state = 0;
		_nextAnim = g_engine->loadAnimHandle(entry->second.c_str(), -1, 0);

		int previousState = _cleanupStateId;

		_curAnim = g_engine->loadAnimHandle(key.c_str(), -1, 0);
		_cleanupStateId = 2;

		if (!previousState) {
			_cleanupScript->setWakeDelay(1);
			break;
		}

		Notify notify;

		_cleanupScript->getNotifyHandle(&notify);
		animator->startAnim(_curAnim, false, &notify, true, false, true);
		_curAnim = 0;
		break;
	}

	case 2:
		if (state->_endAtIPos && state->_iPosExists) {
			if (!state->_interruptPosName.empty()) {
				Notify notify;

				_cleanupScript->getNotifyHandle(&notify);
				_actorParent->approachWalkTo(state->_interruptPosName.c_str(), &notify, 0, 0, 1);
				break;
			}

			Vector3 zero(0.0f, 0.0f, 0.0f);
			Vector3 position(state->_interruptPos.x, state->_interruptPos.y, state->_interruptPos.z);
			if (!position.approxEquals(&zero.x)) {
				Notify notify;

				_cleanupScript->getNotifyHandle(&notify);
				_actorParent->walkToPosition(&state->_interruptPos, &notify, 0, 0, 1);
				break;
			}
		}

		_cleanupScript->setWakeDelay(1);
		break;

	case 3:
		if (state->_endAnim) {
			Notify notify;

			_cleanupScript->getNotifyHandle(&notify);
			animator->startAnim(state->_endAnim, false, &notify, true, false, true);
			break;
		}

		_cleanupScript->setWakeDelay(1);
		break;

	case 4:
		_prevAnim = 0;
		_running = 0;
		result = 3;

		if (state->_setFlag != -1)
			g_engine->getApp()->getFlagMgr()->setFlag(state->_setFlag, true);

		if (state->_clearFlag != -1)
			g_engine->getApp()->getFlagMgr()->setFlag(state->_clearFlag, false);

		if (state->_clearMood)
			_actorParent->clearMood();

		if (!state->_newIdle.empty())
			_actorParent->getFidgetMgr()->requestIdleFidget(state->_newIdle.c_str());

		break;

	default:
		break;
	}

	return result;
}

} // End of namespace Gk3
