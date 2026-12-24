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
#include "gk3/base/callback_mgr.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/mini_console.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/engine/engine_message.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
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
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/x_sheep_engine.h"

namespace Gk3 {

static const int kConsoleKeyIndex = 11;
static const int kMovieLayer = 12;
static const int kSceneLayer = 15;
static const int kConfirmQuitLayer = 3;

bool Gk3Engine::hasApp() {
	return g_engine && g_engine->_app;
}

InterfaceMgr *Gk3Engine::getInterfaceMgr() {
	if (!hasApp()) {
		warning("Gk3Engine::getInterfaceMgr(): there is no application object");
		return nullptr;
	}

	return g_engine->_app->getInterfaceMgr();
}

bool Gk3Engine::hasInterfaceMgr() {
	return hasApp() && g_engine->_app->getInterfaceMgr();
}

bool Gk3Engine::hasLayerMgr() {
	return hasApp() && g_engine->_app->getLayerMgr();
}

bool Gk3Engine::hasCaptionMgr() {
	return hasLayerMgr() && g_engine->_app->getLayerMgr()->hasCaptionMgr();
}

int32 Gk3Engine::getLayerTime() {
	int32 currentTime = getTime();
	InterfaceMgr *interfaceMgr = getInterfaceMgr();
	if (!interfaceMgr) {
		warning("Gk3Engine::getLayerTime(): there is no interface manager");
		return currentTime;
	}

	return interfaceMgr->getTopLayerTime(currentTime);
}

App::App() : _isClosing(false), _fastQuit(false), _mainReady(false), _actionMgr(nullptr), _animator(nullptr),
	_callbackMgr(nullptr), _camera(nullptr), _cameraAngleMgr(nullptr), _cursorMgr(nullptr), _dialogueMgr(nullptr),
	_flagMgr(nullptr), _gameState(nullptr), _generics(nullptr), _interfaceMgr(nullptr), _layerMgr(nullptr),
	_miniConsole(nullptr), _reportMgr(nullptr), _scoreMgr(nullptr), _sheepEngine(nullptr), _soundTrackMgr(nullptr),
	_stageMgr(nullptr), _staticConfig(nullptr), _debugMgr(nullptr), _devControl(nullptr), _primitiveMgr(nullptr) {
	ClassInfo::registerObject("App", this);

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
	ClassInfo::registerObject("App", this);
}

App::~App() {
	ClassInfo::unregisterObject("App", this);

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

ClassInfo *App::initClassInfo() {
	static const char *const parents[] = {"EventHandler", "GNotifyTarget"};

	return new ClassInfo("App", 7, 116, 90, reinterpret_cast<CreateInstanceFunction>(&App::createInstance), reinterpret_cast<PersistCallbackFunction>(&App::serializeFieldsCallback), nullptr, 2, parents);
}

void *App::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "App", kInstanceKindHeap);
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

	if (_actionMgr && !g_engine->isChineseBuild())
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

void App::addCallback(int event, AppCallbackFunction function, bool oneShot) {
	AppCallback callback;

	callback.event = event;
	callback.function = function;
	callback.oneShot = oneShot;
	g_engine->getAppCallbacks().push_back(callback);
}

void App::fireCallbacks(int event) {
	Common::Array<AppCallback> &callbacks = g_engine->getAppCallbacks();
	uint32 count = callbacks.size();
	for (uint32 i = 0; i < count && i < callbacks.size(); i++) {
		if (callbacks[i].event != event)
			continue;

		AppCallbackFunction function = callbacks[i].function;

		if (callbacks[i].oneShot)
			callbacks[i].event = 0;

		function();
	}
}

void App::destroyCallbackList() {
	g_engine->getAppCallbacks().clear();
}

void App::requestClose(bool closing, bool fastQuit) {
	if (closing)
		_isClosing = true;

	if (fastQuit) {
		_isClosing = true;
		_fastQuit = true;
	}

	g_engine->postMessage(kMessageClose, 0, 0);
}

int App::handleCloseInput() {
	int result = 0;

	if (_layerMgr->isTop(kMovieLayer)) {
		_layerMgr->popIfTopMode1(kMovieLayer);
		return 1;
	}

	if (_layerMgr->isOpen(kSceneLayer)) {
		if (_debugMgr && _debugMgr->getFlag(DebugMgr::kFlagFastQuitGame)) {
			_isClosing = true;
			_fastQuit = true;
		}

		if (!_isClosing) {
			if (!_layerMgr->isOpen(kConfirmQuitLayer))
				_layerMgr->push(kConfirmQuitLayer, 0);

			return 1;
		}

		if (!_fastQuit) {
			_isClosing = false;
			return 1;
		}

		_isClosing = true;
		result = 0;
		g_engine->redrawWithWaitCursor(0, 1);
	}

	return result;
}

bool App::handlesClose() {
	return _layerMgr && (_layerMgr->isTop(kMovieLayer) || _layerMgr->isOpen(kSceneLayer));
}

int App::onKeyDown(int key, int modifiers) {
	int result = 0;

	if (key == _interfaceMgr->getUITranslator()->getKeyBinding(kConsoleKeyIndex) && (g_engine->getButtonAndModifierState(0) & 0x38) == (g_engine->isChineseBuild() ? 0x10 : 0x18)) {
		result = 1;

		if (!_miniConsole) {
			_miniConsole = new MiniConsole();
		} else if (_miniConsole->isVisible()) {
			_miniConsole->show(false);
			return result;
		}

		_miniConsole->show(true);
	}

	return result;
}

int App::onCommand(int commandId) {
	if (commandId == kCommandRequestClose) {
		requestClose(false, false);
		return 1;
	}

	return 0;
}

App *App::createInstance() {
	return new App(0);
}

void App::serializeFieldsCallback(App *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void App::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mIsClosing", &_isClosing, &defaultFalse);
	Persist::persistBool(persist, "mFastQuit", &_fastQuit, &defaultFalse);
	Persist::persistBool(persist, "mMainReady", &_mainReady, &defaultFalse);
	persist->persistInstanceReference("mActionMgr", (void **)&_actionMgr, ClassInfo::findByName("ActionMgr"));
	persist->persistInstanceReference("mAnimator", (void **)&_animator, ClassInfo::findByName("Animator"));
	persist->persistInstanceReference("mCallbackMgr", (void **)&_callbackMgr, ClassInfo::findByName("CallbackMgr"));
	persist->persistInstanceReference("mCamera", (void **)&_camera, ClassInfo::findByName("Camera"));
	persist->persistInstanceReference("mCameraAngleMgr", (void **)&_cameraAngleMgr, ClassInfo::findByName("CameraAngleMgr"));
	persist->persistInstanceReference("mCursorMgr", (void **)&_cursorMgr, ClassInfo::findByName("CursorMgr"));
	persist->persistInstanceReference("mDialogueMgr", (void **)&_dialogueMgr, ClassInfo::findByName("DialogueMgr"));
	persist->persistInstanceReference("mFlagMgr", (void **)&_flagMgr, ClassInfo::findByName("FlagMgr"));
	persist->persistInstanceReference("mGameState", (void **)&_gameState, ClassInfo::findByName("GameState"));
	persist->persistInstanceReference("mGenerics", (void **)&_generics, ClassInfo::findByName("Generics"));
	persist->persistInstanceReference("mInterfaceMgr", (void **)&_interfaceMgr, ClassInfo::findByName("InterfaceMgr"));
	persist->persistInstanceReference("mLayerMgr", (void **)&_layerMgr, ClassInfo::findByName("LayerMgr"));
	persist->persistInstanceReference("mReportMgr", (void **)&_reportMgr, ClassInfo::findByName("ReportMgr"));
	persist->persistInstanceReference("mScoreMgr", (void **)&_scoreMgr, ClassInfo::findByName("ScoreMgr"));
	persist->persistInstanceReference("mSheepEngine", (void **)&_sheepEngine, ClassInfo::findByName("SheepEngine"));
	persist->persistInstanceReference("mSoundTrackMgr", (void **)&_soundTrackMgr, ClassInfo::findByName("SoundTrackMgr"));
	persist->persistInstanceReference("mStageMgr", (void **)&_stageMgr, ClassInfo::findByName("StageMgr"));
	persist->persistInstanceReference("mStaticConfig", (void **)&_staticConfig, ClassInfo::findByName("StaticConfig"));
	persist->persistInstanceReference("mMiniConsole", (void **)&_miniConsole, ClassInfo::findByName("MiniConsole"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->persistInstanceReference("mDebugMgr", (void **)&_debugMgr, ClassInfo::findByName("DebugMgr"));
		persist->persistInstanceReference("mDevControl", (void **)&_devControl, ClassInfo::findByName("DevControl"));
		persist->persistInstanceReference("mPrimitiveMgr", (void **)&_primitiveMgr, ClassInfo::findByName("PrimitiveMgr"));
	}

	if (!persist->isSaving()) {
		fireCallbacks(1);
		fireCallbacks(2);

		if (_mainReady)
			fireCallbacks(3);
	}
}

} // End of namespace Gk3
