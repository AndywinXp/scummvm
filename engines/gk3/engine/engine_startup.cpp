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

#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "graphics/cursorman.h"

#include "gk3/gk3.h"
#include "gk3/base/event_handler.h"
#include "gk3/config/config_file.h"
#include "gk3/config/g_config_file.h"
#include "gk3/engine/engine_notify_target.h"
#include "gk3/engine/g_pause_cookie.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/events/cursor_time_event.h"
#include "gk3/game/anim_base.h"
#include "gk3/game/generics.h"
#include "gk3/game/verb_table.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/host/g_mouse.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/game_loader.h"
#include "gk3/persist/game_saver.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/path_file_mgr.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

void Gk3Engine::initialize() {
	_notifyTarget = new EngineNotifyTarget();
	initMembers();
	initResources();
	applyCommandLine();
	_registry->setDisplayConfig(_displayConfig.rendererType, _displayConfig.width, _displayConfig.height, _displayConfig.fullScreen);
}

void Gk3Engine::initMembers() {
	_startupFlags = 0;
	_timeMultiplier = 1.0;
	_startupComplete = false;
	_app = nullptr;
	_languageLetter = 'E';
	_incrementalRendering = false;
	_ignoreSceneChanged = false;
	_skipFramesLeft = 0;
	_lastSkipFrames = 0;
	_redrawFramesLeft = 0;
	_baseSystemTime = 0;
	_currentDisc = 0;
	_stringsConfig = nullptr;
	_discMapConfig = nullptr;
	_customPathMgr = nullptr;
	_barnFileMgr = nullptr;
	_defaultPathMgr = nullptr;
	_currentBuffer = 0;
	_previousBuffer = 0;
	_fontMgr = new FontMgr();
	_registry = new Registry();
	resetMouseState();
	_mouseSmoothingEnabled = false;
	_mouseSmoothingAllowed = _registry->getSmoothMouse();
}

void Gk3Engine::initResources() {
	_engineFlags = _registry->getGEngineDebugFlags(_engineFlags);
	initResourceManagers();
	_languageLetter = _registry->getLanguageLetter();
	loadStrings();
	_discMapConfig = new GConfigFile("discmap.cfg");
	_discMapConfig->load(nullptr);
	_displayConfig = _registry->getDisplayConfig();
	AnimBase::registerAnimTypes();
	GModelX::registerFactory();
}

void Gk3Engine::loadStrings() {
	Common::String baseName = Common::String(_languageLetter) + "strings";
	Common::String fileName = baseName + ".txt";

	_stringsConfig = new ConfigFile(fileName.c_str(), baseName.c_str());
	if (!_stringsConfig->load(true) && isDeveloperMode())
		warning("Unable to find/load/read strings config file '%s'. Localized strings will not be available.", "strings");

	if (isDeveloperMode()) {
		for (int verb = 0; verb <= 345; verb++) {
			if (VerbTable::hasIcon(verb)) {
				Common::String key = Common::String("V_") + verbToString(verb);
				if (!hasStringMapping("ToolTips", key.c_str()))
					warning("No tooltip '%s' exists for verb '%s'. Check the strings file.", key.c_str(), verbToString(verb));
			}
		}
	}
}

void Gk3Engine::initDisplayState() {
	_currentBuffer = 0;
	_previousBuffer = 0;
	_displayConfig = _registry->getDisplayConfig();
}

void Gk3Engine::onStartup() {
	initScreenMetrics();
	_randomSource.setSeed((uint32)getTime());
	_soundMgr->setSampleRate(_registry->getSoundDataRate());

	if (_soundMgr->tryInitialize()) {
		_soundMgr->setMaxVoices(_registry->getSoundMax());

		int soundMax3D = _registry->getSoundMax3D();
		if (soundMax3D >= 0) {
			if (soundMax3D <= _soundMgr->getMaxVoices())
				_soundMgr->setFreeHardware3DBuffers(soundMax3D);
			else
				_soundMgr->setFreeHardware3DBuffers(_soundMgr->getMaxVoices());
		} else {
			_soundMgr->setFreeHardware3DBuffers(0);
		}
	}

	applyRegistrySettings();
	_app = new App();
	_app->initialize();
	initGraphicsResources();
}

void Gk3Engine::postStartupMessage() {
	postMessage(kMessageStartup, 0, 0);
}

void Gk3Engine::postRestartMessage() {
	postMessage(kMessageRestart, 0, 0);
}

void Gk3Engine::postLoadGame(const char *name) {
	_pendingLoadFileName = name;
	postMessage(kMessageLoadPending, 0, 0);
}

bool Gk3Engine::saveGame(const char *fileName, const char *description, bool binary, int timeBlockOverride) {
	GameSaver saver;
	return saver.saveGame(&_executableJournal, fileName, description, binary, timeBlockOverride);
}

bool Gk3Engine::loadGame(const char *fileName) {
	GameLoader loader;
	return loader.loadGame(&_lastLoadJournal, fileName);
}

void Gk3Engine::runStartup() {
	CursorMan.showMouse(false);

	bool loaded = !_startupLoadGame.empty();
	if (loaded) {
		if (!loadGame(_startupLoadGame.c_str()))
			loaded = false;

		_startupLoadGame.clear();
	}

	if (!loaded) {
		if ((getButtonAndModifierState(1) & 8) != 0) {
			if (isDeveloperMode())
				warning("Skipping Autoexec.shp (you held down the shift key)...");
		} else {
			SheepEngine *sheepEngine = _app->getSheepEngine();
			int sheep = sheepEngine->loadSheep("autoexec", true, nullptr);
			if (sheep != -1) {
				bool printErrors = sheepEngine->getPrintErrors();

				sheepEngine->setPrintErrors(false);
				sheepEngine->runFunction(sheep, nullptr, nullptr, _app->getInterfaceMgr()->getGlobalLayer());
				sheepEngine->setPrintErrors(printErrors);
			}
		}

		_startupComplete = true;
	}

	if (isDeveloperMode()) {
		_app->getGenerics()->clearConsoleBuffer();
		_app->getGenerics()->dumpBuildInfo();
		_app->getGenerics()->dumpDriverInfo();
	}

	if (!loaded)
		_app->getLayerMgr()->push(18, 0);

	if (!_startupSheep.empty())
		_app->getSheepEngine()->runCommand("Startup", _startupSheep.c_str(), nullptr, nullptr);

	if (_suspended > 0) {
		onPause();
		activate();
	}

	CursorMan.showMouse(false);
}

void Gk3Engine::restart() {
	int topLayer = _app->getLayerMgr()->getTopLayerIndex();
	if (!UITranslator::canQuickSave(topLayer)) {
		if (isDeveloperMode())
			warning("Cannot restart GK3 from here!");

		return;
	}

	Common::String temporaryName = "restart-temp";

	redrawWithWaitCursor(0, 0);

	HideCursor hideCursor(true);
	WaitCursor waitCursor;

	if (saveGame(temporaryName.c_str(), "temporary save file", true, 0)) {
		clearViewport(0, 1, 1);
		redrawWithWaitCursor(0, 1);
		_startupComplete = false;
		shutdown();
		delete _fontMgr;
		_fontMgr = nullptr;
		delete _registry;
		_registry = nullptr;
		_fontMgr = new FontMgr();
		_registry = new Registry();
		reinitGraphics();

		if (_softwareRenderer || hasGammaControl())
			_renderOptions->setGamma(_registry->getGamma(), true);

		initScreenMetrics();
		applyGraphicsSettings();
		applyMemorySettings();
		loadGame(temporaryName.c_str());
		g_system->getSavefileManager()->removeSavefile(GameSaver::makeSaveFilePath(temporaryName));
		applySceneSettings();
	}
}

void Gk3Engine::shutdown() {
	stopAllMorphs(0);
	stopAllAnims(0xFFFF, 0);

	if (_app)
		_app->shutdown();

	delete _app;
	_app = nullptr;
	GMouse::instance().setCursorVisible(false);
	resetMouseState();

	GResource *shadow = _textureTable->findByName("shadow", nullptr);
	if (shadow)
		shadow->unlock();

	shutdownBase();
}

void Gk3Engine::shutdownBase() {
	delete _pauseCookie;
	_pauseCookie = nullptr;
	delete _camera;
	_camera = nullptr;
	stopAllMorphs(0);
	stopAllAnims(0xFFFF, 0);
	_effectTable->deleteAll();
	_animTable->deleteAll();
	_sceneTable->deleteAll();
}

void Gk3Engine::onDestroy() {
	_startupComplete = false;

	GResource *shadow = _textureTable->findByName("shadow", nullptr);
	if (shadow)
		shadow->unlock();

	stopAllAnims(0xFFFF, 0);

	if (!_inFatalError && _primarySprite && _zBufferSprite) {
		fillRects(0, nullptr, 0);
		clearViewport(0, 1, 1);
	}

	if (_app)
		_app->shutdown();

	delete _app;
	_app = nullptr;
	delete _fontMgr;
	_fontMgr = nullptr;
	delete _registry;
	_registry = nullptr;
	delete _stringsConfig;
	_stringsConfig = nullptr;
	delete _discMapConfig;
	_discMapConfig = nullptr;
}

void Gk3Engine::releaseManagers() {
	delete _defaultPathMgr;
	_defaultPathMgr = nullptr;
	delete _barnFileMgr;
	_barnFileMgr = nullptr;
	delete _customPathMgr;
	_customPathMgr = nullptr;
	delete _fileMgr;
	_fileMgr = nullptr;
}

void Gk3Engine::destroy() {
	deactivate(true);
	onDestroy();
}

void Gk3Engine::activate() {
	if (!_initialized || _suspended != 1)
		return;

	_suspended = 0;
	resumeTime();
	GMouse::instance().showCursor(true);

	if (!_inFatalError) {
		resumeAnimsAndSounds(_pauseCookie);
		onResume();
	}

	invalidateScreen();
}

void Gk3Engine::deactivate(bool flag) {
	if (!_initialized || _suspended)
		return;

	_suspended = 1;
	pauseTime();

	if (!_inFatalError)
		pauseAnimsAndSounds(_pauseCookie);

	if (!_inFatalError)
		onPause();

	GMouse::instance().showCursor(false);
}

void Gk3Engine::onPause() {
	if (_startupComplete && hasInterfaceMgr())
		getInterfaceMgr()->dispatchEvent(CursorTimeEvent::create(1025, getTime()));
}

void Gk3Engine::onResume() {
	if (_startupComplete && hasInterfaceMgr())
		getInterfaceMgr()->dispatchEvent(CursorTimeEvent::create(1024, getTime()));
}

bool Gk3Engine::hasReportMgr() {
	return hasApp() && g_engine->_app->getReportMgr();
}

int Gk3Engine::onWindowMessage(uint32 message, uint16 wParamLow, int32 lParam) {
	if ((!_startupComplete || !hasInterfaceMgr() || _pauseCount > 0) && message >= 0x100 && (message <= kMessageKeyLast || (message > 0x1FF && message <= kMessageMouseLast)))
		return 1;

	switch (message) {
	case kMessageActivate:
	case kMessageActivateApp:
		setRedrawFrames(2);
		_buttonState = getButtonAndModifierState(1) & 0xF8;

		if (_dragging) {
			_dragging = false;
			_app->getInterfaceMgr()->dispatchMouseButtonEvent(&_mousePos, _buttonState, &EventHandler::onDragEnd);
		}

		return 0;
	case kMessageClose:
		return _app->handleCloseInput();
	case kMessageCommand:
		return _app->onCommand(wParamLow);
	case kMessageStartup:
		runStartup();
		return 1;
	case kMessageLoadPending:
		loadGame(_pendingLoadFileName.c_str());
		return 1;
	case kMessageRestart:
		restart();
		return 1;
	default:
		break;
	}

	return 0;
}

} // End of namespace Gk3
