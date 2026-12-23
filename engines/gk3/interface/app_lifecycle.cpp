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
#include "gk3/base/callback_mgr.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/mini_console.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/x_sheep_engine.h"

namespace Gk3 {

App::App() : _isClosing(false), _fastQuit(false), _mainReady(false), _actionMgr(nullptr), _animator(nullptr),
	_callbackMgr(nullptr), _camera(nullptr), _cameraAngleMgr(nullptr), _cursorMgr(nullptr), _dialogueMgr(nullptr),
	_flagMgr(nullptr), _gameState(nullptr), _generics(nullptr), _interfaceMgr(nullptr), _layerMgr(nullptr),
	_miniConsole(nullptr), _reportMgr(nullptr), _scoreMgr(nullptr), _sheepEngine(nullptr), _soundTrackMgr(nullptr),
	_stageMgr(nullptr), _staticConfig(nullptr), _debugMgr(nullptr), _devControl(nullptr), _primitiveMgr(nullptr) {
	_staticConfig = new StaticConfig();
	_callbackMgr = new CallbackMgr();
	_reportMgr = new ReportMgr();
	_interfaceMgr = new InterfaceMgr();
	_cursorMgr = new CursorMgr();
	_layerMgr = new LayerMgr();

	if (Gk3Engine::isDeveloperMode())
		_debugMgr = new DebugMgr();

	_gameState = new GameState();
	_generics = new Generics();
	_sheepEngine = new SheepEngine();
	_stageMgr = new StageMgr();
	_soundTrackMgr = new SoundTrackMgr();
	fireCallbacks(1);
}

App::App(int dynamicCtor) : EventHandler(dynamicCtor), GNotifyTarget(dynamicCtor), _isClosing(false), _fastQuit(false), _mainReady(false),
	_actionMgr(nullptr), _animator(nullptr), _callbackMgr(nullptr), _camera(nullptr), _cameraAngleMgr(nullptr),
	_cursorMgr(nullptr), _dialogueMgr(nullptr), _flagMgr(nullptr), _gameState(nullptr), _generics(nullptr),
	_interfaceMgr(nullptr), _layerMgr(nullptr), _miniConsole(nullptr), _reportMgr(nullptr), _scoreMgr(nullptr),
	_sheepEngine(nullptr), _soundTrackMgr(nullptr), _stageMgr(nullptr), _staticConfig(nullptr), _debugMgr(nullptr),
	_devControl(nullptr), _primitiveMgr(nullptr) {
}

App::~App() {
	fireCallbacks(5);

	delete _scoreMgr;
	_scoreMgr = nullptr;
	delete _soundTrackMgr;
	_soundTrackMgr = nullptr;
	delete _flagMgr;
	_flagMgr = nullptr;
	delete _dialogueMgr;
	_dialogueMgr = nullptr;
	delete _cameraAngleMgr;
	_cameraAngleMgr = nullptr;
	delete _camera;
	_camera = nullptr;
	delete _animator;
	_animator = nullptr;
	delete _actionMgr;
	_actionMgr = nullptr;
	delete _stageMgr;
	_stageMgr = nullptr;
	delete _sheepEngine;
	_sheepEngine = nullptr;
	delete _generics;
	_generics = nullptr;
	delete _gameState;
	_gameState = nullptr;
	delete _devControl;
	_devControl = nullptr;
	delete _primitiveMgr;
	_primitiveMgr = nullptr;
	delete _debugMgr;
	_debugMgr = nullptr;
	delete _miniConsole;
	_miniConsole = nullptr;
	delete _layerMgr;
	_layerMgr = nullptr;
	delete _cursorMgr;
	_cursorMgr = nullptr;
	delete _interfaceMgr;
	_interfaceMgr = nullptr;
	delete _reportMgr;
	_reportMgr = nullptr;
	delete _callbackMgr;
	_callbackMgr = nullptr;
	delete _staticConfig;
	_staticConfig = nullptr;
}

void App::initialize() {
	_interfaceMgr->init();
	_reportMgr->init();

	if (_debugMgr)
		_debugMgr->initialize();

	_soundTrackMgr->init();
	_interfaceMgr->getGlobalLayer()->addEventHandlerFirst(this, true);
	_interfaceMgr->getPausingGlobalLayer()->addBroadcastTargetFirst(_soundTrackMgr, true);
	fireCallbacks(2);
}

void App::initMainManagers() {
	if (_mainReady)
		return;

	_mainReady = true;
	_actionMgr = new ActionMgr();
	_animator = new Animator();
	_camera = new Camera();
	_cameraAngleMgr = new CameraAngleMgr();
	_dialogueMgr = new DialogueMgr(g_engine->getRegistry()->getLanguageLetter());
	_flagMgr = new FlagMgr();
	_scoreMgr = new ScoreMgr();

	if (Gk3Engine::isDeveloperMode()) {
		_primitiveMgr = new PrimitiveMgr();
		_devControl = new DevControl();
	}

	initAnimator();
	initCamera();

	if (_devControl)
		initDevControl();

	_soundTrackMgr->stopAllTracks();
	g_engine->getRegistry()->incrementRunCount();
	fireCallbacks(3);
}

void App::initAnimator() {
	g_engine->getSceneLayer()->addBroadcastTargetFirst(_animator, true);
}

void App::initCamera() {
	_camera->setSmoothMotion(g_engine->getRegistry()->getCameraGlide());
	_camera->captureCurrentView();
	_camera->setViewRect(g_engine->getScreenRectCopy3(), true);
}

void App::initDevControl() {
	_devControl->createMenu();
	_devControl->addEngineControl();
	_devControl->setVisible(true);
}

void App::shutdown() {
	if (_animator)
		shutdownAnimator();

	if (_camera)
		shutdownCamera();

	if (_stageMgr) {
		_stageMgr->leaveScene();
		_stageMgr->resetState();
	}

	if (_soundTrackMgr)
		_soundTrackMgr->destroyAllTracks();

	if (_sheepEngine)
		_sheepEngine->getEngine()->killAllThreads();

	if (_generics)
		_generics->_timers.deleteAll();

	if (_actionMgr)
		_actionMgr->releaseOwned();

	if (_primitiveMgr)
		_primitiveMgr->closeContextMenu();

	if (_reportMgr)
		_reportMgr->shutdown();

	fireCallbacks(4);
}

void App::shutdownAnimator() {
	g_engine->getSceneLayer()->removeBroadcastTarget(_animator);
	_animator->stopAllAnims(0xFFFF, 0);
	_animator->stopAllMorphs(0);
}

void App::shutdownCamera() {
	_camera->popAllControllers();
}

} // End of namespace Gk3
