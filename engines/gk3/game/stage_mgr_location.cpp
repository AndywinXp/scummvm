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

#include "common/events.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/events/action_event.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/animator.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_callback.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/stage_timer.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/layer_transition.h"
#include "gk3/interface/time_block_layer.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

void StageMgr::sendActionEvent(int eventId) {
	RefPtr<ActionEvent> event = ActionEvent::create(eventId);

	if (Gk3Engine::hasInterfaceMgr())
		Gk3Engine::getInterfaceMgr()->dispatchEvent(event);
}

void StageMgr::snapshotScreenForTransition() {
	HideCursor hideCursor(false);

	g_engine->doFrame(0, 0, 0);

	GAutoSprite sprite;
	Point zero(0, 0);

	sprite.create("SceneTransitioner", g_engine->getScreenWidth(), g_engine->getScreenHeight(), 0);
	g_engine->blitSprite(sprite.getHandle(), g_engine->getPrimarySprite(), &zero, nullptr, nullptr);
	g_engine->fillSpriteRectFactor(sprite.getHandle(), 0x1E000A, nullptr, 0.3f);

	Point position(zero.x + g_engine->getWindowOrigin()->x, zero.y + g_engine->getWindowOrigin()->y);

	g_engine->blitSprite(g_engine->getSecondarySprite(), sprite.getHandle(), &position, nullptr, nullptr);
	g_engine->blitSprite(g_engine->getPrimarySprite(), sprite.getHandle(), &zero, nullptr, nullptr);
	sprite.release();
}

int StageMgr::startNewGame(const Notify *notify) {
	g_engine->setCurrentDisc(1, 0);

	Notify startNotify(getHandle(), 0x20000);

	g_engine->postNotify(&startNotify);
	return setLocation(30, 1, true, notify);
}

int StageMgr::setLocation(int location, int timeblock, bool force, const Notify *notify) {
	App *app = g_engine->getApp();
	int newTimeblock = timeblock;

	if (!_initialized) {
		_initialized = true;
		app->initMainManagers();

		if (!location)
			location = 30;

		if (!newTimeblock)
			newTimeblock = 1;
	}

	bool needTransition = false;

	if (force) {
		needTransition = newTimeblock != _currentTime;
	} else if (newTimeblock != _currentTime) {
		needTransition = true;
	} else if (app->getFlagMgr()->canAdvanceTimeblock(&location, _currentLocation, newTimeblock, true)) {
		needTransition = true;

		do {
			newTimeblock++;
		} while (app->getFlagMgr()->canAdvanceTimeblock(&location, _currentLocation, newTimeblock, true));
	}

	bool showButtons = true;

	if (_currentTime == 0) {
		showButtons = false;
		needTransition = true;
	}

	if (Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(22)) {
		needTransition = false;
		setDiscForTimeblock(newTimeblock);
	}

	if (!needTransition)
		return changeLocation(location, newTimeblock, force, notify, true);

	StageCallbackData data;

	data.location = location;
	data.timeblock = newTimeblock;
	data.force = force;

	if (notify) {
		data.notify.setTarget(notify->getTarget());
		data.notify.setCode(notify->getCode());
	}

	StageCallback *callback = new StageCallback(this, &data);
	TimeBlockLayer *layer = static_cast<TimeBlockLayer *>(*app->getLayerMgr()->getLayerSlot(17, true));

	layer->startTransition(callback, _currentTime, newTimeblock, showButtons);
	return 0;
}

int StageMgr::changeLocationFromCallback(const StageCallbackData *data) {
	Notify notify(data->notify.getTarget(), data->notify.getCode());
	return changeLocation(data->location, data->timeblock, data->force, &notify, false);
}

int StageMgr::changeLocation(int location, int timeblock, bool force, const Notify *notify, bool functor) {
	WaitCursor waitCursor;
	App *app = g_engine->getApp();
	if (location != 47 && location != 0 && app->getLayerMgr()->isOpen(15) && !app->getLayerMgr()->isTop(15)) {
		app->getLayerMgr()->popAboveMode1(15);
		functor = false;
	}

	LayerPush *push = nullptr;

	if (location == 47 || location == 0 || InterfaceMgr::getTopOrPendingLayer() == g_engine->getSceneLayer()) {
		if (functor)
			snapshotScreenForTransition();
	} else {
		g_engine->redrawWithWaitCursor(0, 0);
		app->getGenerics()->setGamma(g_engine->getRegistry()->getGamma(), true, false);

		LayerPush *created = new LayerPush(g_engine->getSceneLayer(), 1);
		if (push != created) {
			delete push;
			push = created;
		}

		push->beginPush();
	}

	endSceneLoad(location, g_engine->getFrameCounter());

	bool changed = false;

	if (force || _currentLocation != location || _currentTime != timeblock) {
		changed = true;
		leaveScene();

		if (_currentTime != timeblock) {
			deleteAllStageTimers();
			_timers.clear();
		}

		if (push)
			push->openLayer();

		if (_currentTime != timeblock)
			clearTimeblockState();

		g_engine->getSoundMgr()->setPauseNewSounds(true);
		_lastLocation = _currentLocation;
		_lastTime = _currentTime;
		_currentLocation = location;
		_currentTime = timeblock;

		if (g_engine->getEngineFlags() & 0x10000000) {
			g_engine->unloadUnreferencedSprites();
			g_engine->unloadUnusedBitmap8s();
			g_engine->unloadAllTextures();
			g_engine->unloadUnlockedModels();
			g_engine->unloadUnlockedScenes();
			g_engine->unloadUnlockedAnims();
		}

		enterScene();
	}

	if (push)
		push->finishPush();
	else if (functor)
		g_engine->invalidateScreen();

	if (changed)
		sendActionEvent(2);

	g_engine->updateResources(0);
	g_engine->updateResources(0);

	if (notify)
		g_engine->postNotify(notify);

	g_engine->setSkipFrames(1);
	g_engine->pauseTime();
	g_engine->flushInputMessages();
	beginSceneLoad(location, g_engine->getFrameCounter());
	delete push;
	return 0;
}

void StageMgr::leaveScene() {
	WaitCursor waitCursor;
	App *app = g_engine->getApp();

	if (Gk3Engine::hasFlagMgr())
		app->getFlagMgr()->freeCaseLogic();

	Common::Array<ParentControl *> keepList;

	keepList.push_back(app->getInterfaceMgr()->_globalLayer);
	keepList.push_back(app->getInterfaceMgr()->_pausingGlobalLayer);
	app->getSheepEngine()->unloadSheepFiltered(nullptr, &keepList);

	if (app->getAnimator())
		app->getAnimator()->stopAllAndClearRecordActors();

	sendActionEvent(3);

	Stage *oldStage = _stage.stage;
	if (oldStage != nullptr) {
		delete oldStage;
		_stage.stage = nullptr;
	}

	sendActionEvent(4);

	if (app->getAnimator())
		app->getAnimator()->stopAllAndClearActors();

	stopSoundsByType(11, 1250);
}

void StageMgr::enterScene() {
	WaitCursor waitCursor;
	App *app = g_engine->getApp();

	_ego = getEgoForTimeblock(_currentTime);

	if (_currentLocation != 47 && _currentLocation) {
		Stage *newStage = new Stage(_currentLocation, _currentTime);
		if (_stage.stage != newStage) {
			delete _stage.stage;
			_stage.stage = newStage;
		}

		refreshEgo();
	}

	int expectedEgo = getEgoForTimeblock(_currentTime);
	if (expectedEgo != _ego && Gk3Engine::isDeveloperMode())
		warning("StageMgr::enterScene(): current ego (%s) is invalid (should be %s)!", Gk3Engine::nounToString(_ego).c_str(), Gk3Engine::nounToString(expectedEgo).c_str());

	app->getFlagMgr()->incEgoLocationCount(_currentLocation, _currentTime);
	app->getFlagMgr()->setEgoLocationVisited(_currentLocation);
	sendActionEvent(1);

	if (_currentLocation != 47 && _currentLocation) {
		if (!Gk3Engine::isDeveloperMode() || !(g_system->getEventManager()->getModifierState() & Common::KBD_SHIFT))
			app->getActionMgr()->playAction(1037, 51, nullptr, 1, 0);
	}

	app->getSoundTrackMgr()->startAllTracks();
}

} // End of namespace Gk3
