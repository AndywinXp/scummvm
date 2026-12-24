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
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/game_state.h"
#include "gk3/game/scene.h"
#include "gk3/interface/action_skipper.h"
#include "gk3/interface/app.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

const GameState::TransitionFunction GameState::kTransitions[25] = {
	nullptr, &GameState::createActionSkipper, nullptr, &GameState::noTransition, &GameState::createHandsOffControl,
	&GameState::destroyActionSkipper, nullptr, &GameState::noTransition, &GameState::noTransition, &GameState::noTransition,
	nullptr, &GameState::noTransition, nullptr, &GameState::noTransition, &GameState::noTransition,
	&GameState::noTransition, &GameState::noTransition, &GameState::noTransition, nullptr, &GameState::noTransition,
	&GameState::destroyHandsOffControl, &GameState::noTransition, &GameState::noTransition, &GameState::noTransition, nullptr
};

GameState::GameState() : _actionSkipper(nullptr), _handsOff(nullptr) {
	ClassInfo::registerObject("GameState", this);
	_stateStack.push_back(0);
}

GameState::GameState(int dynamicCtor) : _actionSkipper(nullptr), _handsOff(nullptr) {
	ClassInfo::registerObject("GameState", this);
}

GameState::~GameState() {
	ClassInfo::unregisterObject("GameState", this);
	delete _actionSkipper;
	_actionSkipper = nullptr;
	delete _handsOff;
	_handsOff = nullptr;
}

ClassInfo *GameState::initClassInfo() {
	return new ClassInfo("GameState", 1, 56, 200, reinterpret_cast<CreateInstanceFunction>(&GameState::createInstance), reinterpret_cast<PersistCallbackFunction>(&GameState::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *GameState::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GameState", kInstanceKindHeap);
}

void GameState::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

GameState *GameState::createInstance() {
	return new GameState(0);
}

void GameState::serializeFieldsCallback(GameState *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameState::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mActionSkipper", (void **)&_actionSkipper, ClassInfo::findByName("ActionSkipper"));
	persist->persistInstanceReference("mHandsOff", (void **)&_handsOff, ClassInfo::findByName("HandsOffControl"));
	persistStateStack(persist, "mStateStack", kScopeMember);
}

bool GameState::persistStateStack(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int defaultStateType = 0;
	int32 count = (int32)_stateStack.size();
	Common::String countKey = scope.getName() + "-count";
	if (!Persist::persistInt(persist, countKey.c_str(), &count, &count))
		result = false;

	if (count < 0) {
		warning("GameState::persistStateStack(): negative count %d", count);
		count = 0;
	}

	_stateStack.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persist->persistGameStateTypeText(key.c_str(), &_stateStack[index], &defaultStateType))
			result = false;
	}

	return result;
}

int GameState::getTopState() {
	if (_stateStack.empty()) {
		warning("GameState::getTopState(): the state stack is empty");
		return 0;
	}

	return _stateStack[_stateStack.size() - 1];
}

bool GameState::isIdleState() {
	return getTopState() == 0;
}

bool GameState::isStateOneOrTwo() {
	int state = getTopState();
	return state == 1 || state == 2;
}

bool GameState::isStateTwo() {
	return getTopState() == 2;
}

bool GameState::isMovieState() {
	return getTopState() == 3;
}

bool GameState::isSidneyState() {
	return getTopState() == 4;
}

void GameState::pushState(int state) {
	int from = getTopState();

	_stateStack.push_back(state);
	doTransition(from, state);
}

void GameState::popState() {
	int from = getTopState();

	if (!_stateStack.empty())
		_stateStack.pop_back();

	doTransition(from, getTopState());
}

void GameState::doTransition(int from, int to) {
	TransitionFunction transition = nullptr;

	if (from >= 0 && from < 5 && to >= 0 && to < 5)
		transition = kTransitions[from * 5 + to];

	if (transition) {
		(this->*transition)();
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("GameState::doTransition(): illegal transition from %d to %d", from, to);
	}
}

void GameState::noTransition() {
}

void GameState::createActionSkipper() {
	_actionSkipper = new ActionSkipper();
}

void GameState::destroyActionSkipper() {
	delete _actionSkipper;
	_actionSkipper = nullptr;
}

void GameState::createHandsOffControl() {
	_handsOff = new HandsOffControl();
}

void GameState::destroyHandsOffControl() {
	delete _handsOff;
	_handsOff = nullptr;
}

void GameState::skipCurrentAction() {
	App *app = g_engine->getApp();
	bool savedIncrementalRendering = g_engine->getIncrementalRendering();

	g_engine->setIncrementalRendering(false, false);

	{
		VolumeScope volumeScope;

		volumeScope.set(1, false, true);
		volumeScope.set(8, false, true);

		bool skipWalk = g_engine->isChineseBuild();

		if (!skipWalk) {
			Layer *sceneLayer = *app->getLayerMgr()->getLayerSlot(15, 1);

			skipWalk = InterfaceMgr::getTopOrPendingLayer() == sceneLayer;
		}

		if (skipWalk) {
			Scene *scene = g_engine->getCurrentScene();
			Actor *ego = scene ? scene->getEgo() : nullptr;
			if (ego)
				ego->getWalkerMgr()->skipToViewIfWalking();
		}

		app->getActionMgr()->acquireSkipLock();

		while (app->getGameState()->isStateTwo())
			g_engine->advanceGameTime(10000);

		if (g_engine->getCurrentScene())
			g_engine->updateAllModelLights();
	}

	g_engine->setIncrementalRendering(savedIncrementalRendering, false);
}

} // End of namespace Gk3
