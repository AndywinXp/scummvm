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

#include "common/config-manager.h"
#include "common/events.h"
#include "common/savefile.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"
#include "graphics/cursorman.h"
#include "graphics/framelimiter.h"

#include "gui/message.h"

#include "gk3/gk3.h"
#include "gk3/anim/anim.h"
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/console.h"
#include "gk3/dev/report_system.h"
#include "gk3/engine/engine_notify_target.h"
#include "gk3/engine/pause_cookie.h"
#include "gk3/engine/render_options.h"
#include "gk3/events/events.h"
#include "gk3/game/anim_types.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene.h"
#include "gk3/game/verb.h"
#include "gk3/graphics/bitmap8.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_camera.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/model_x.h"
#include "gk3/graphics/mouse_painter.h"
#include "gk3/graphics/resource.h"
#include "gk3/graphics/sprite.h"
#include "gk3/graphics/texture.h"
#include "gk3/graphics/viewports.h"
#include "gk3/host/mouse.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/game_loader.h"
#include "gk3/persist/game_saver.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sound/gd_sound.h"
#include "gk3/sound/sound.h"

namespace Gk3 {

static const int32 kReportFormatLength = 5999;

static const char *const kReportTypeNames[26] = {
	"Unknown", "Fatal", "SeriousError", "ResTrack", "Generic", "GEngine", "Warning", "Error", "Dump", "Status",
	"Debugger", "MessageBox", "Actions", "BarnFileMgr", "Console", "GameLogic", "PathFileMgr", "SheepCompilerInfo",
	"SheepCompilerWarning", "SheepCompilerError", "SheepCompilerFatal", "SheepMachine", "SheepEngine", "SheepScript",
	"SheepSysCalls", "Unknown"
};

static const uint32 kMinimumDetailMemory = 32 * 1024 * 1024;
static const uint32 kMediumDetailMemory = 128 * 1024 * 1024;
static const uint32 kMaximumDetailMemory = 512 * 1024 * 1024;

Common::Error Gk3Engine::run() {
	setDebugger(new Gk3Debugger());

	if (isDeveloperMode()) {
		GUI::MessageDialog dialog(Common::U32String("Developer mode is active.\n\nSaved games are written in the debug format and may not be compatible with the original game executable.\n\nThe developer tools are enabled: the console (tilde key), Construction Mode (Tab) and the debug keys."));

		dialog.runModal();
	}

	initialize();
	_soundMgr = new GDSoundMgr();
	ClassInfo::findByName("GSoundMgr")->registerHeapInstance(_soundMgr, kInstanceKindCore);
	initDisplayState();
	initGraphics();
	onStartup();

	pumpMessages();
	_initialized = true;
	postStartupMessage();
	deactivate(false);

	Graphics::FrameLimiter limiter(g_system, 60);

	while (true) {
		limiter.startFrame();

		if (pumpMessages())
			break;

		onNativeWindowResized();

		if (_nativeResizePending && g_system->getMillis() - _nativeResizeTime >= 400)
			applyNativeResize();

		if (_restartRetryPending && g_system->getMillis() - _restartRetryTime >= 400) {
			_restartRetryPending = false;
			postRestartMessage();
		}

		if (getDebugger())
			getDebugger()->onFrame();

		limiter.delayBeforeSwap();
	}

	Common::Event pendingEvent;

	while (g_system->getEventManager()->pollEvent(pendingEvent)) {
	}

	destroy();
	return Common::kNoError;
}

void Gk3Engine::initialize() {
	static_assert(sizeof(EngineNotifyTarget) <= sizeof(_notifyTargetStorage), "The notify target storage is too small");

	_notifyTarget = ::new ((void *)_notifyTargetStorage) EngineNotifyTarget();
	if (isChineseBuild())
		loadHzk13();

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
	_languageLetter = _registry->getLanguageLetter();
	initResourceManagers();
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

		if (isDeveloperMode()) {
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
	}

	applyRegistrySettings();
	_app = new App();
	_app->initialize();
	initGraphicsResources();
	applyKeymapConfig(true);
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

		if (_nativeResolution) {
			_restartRetryPending = true;
			_restartRetryTime = g_system->getMillis();
		}

		return;
	}

	_restartRetryPending = false;

	Common::String temporaryName = "restart-temp";
	Common::OutSaveFile *temporaryFile = g_system->getSavefileManager()->openForSaving(GameSaver::makeSaveFilePath(temporaryName), false);

	if (!temporaryFile) {
		if (isDeveloperMode())
			warning("Error restarting game - could not generate temp filename.");

		errorBox(toUtf8(getExeString(0x13BC)));
		return;
	}

	delete temporaryFile;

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

		if (!isChineseBuild() && (_softwareRenderer || hasGammaControl()))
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
	_fpsSampleTime = 0;
	_fpsSampleFrames = 0;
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
	delete[] _hzk13;
	_hzk13 = nullptr;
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
	flushSoundConfig();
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
	if ((!_startupComplete || !hasInterfaceMgr() || (!isChineseBuild() && _pauseCount > 0)) && message >= 0x100 && (message <= kMessageKeyLast || (message > 0x1FF && message <= kMessageMouseLast)))
		return 1;

	g_system->getTimeAndDate(_startTime);

	switch (message) {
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

void Gk3Engine::initScreenMetrics() {
	_screenSize = Point(_startupWidth, _startupHeight);
	_screenRect = Rect(0, 0, _startupWidth, _startupHeight);
	_clipRect = _screenRect;
	_screenCenter = Point(_startupWidth / 2, _startupHeight / 2);
	_screenAspect = (float)((double)_startupWidth / (double)_startupHeight);
	_screenInvAspect = (float)((double)_startupHeight / (double)_startupWidth);
	_screenRectCopy = _screenRect;
	_screenRectCopy2 = _screenRect;
	_screenRectCopy3 = _screenRect;
	_screenRectCopy4 = _screenRect;
	_bottomBandRect = Rect(_startupWidth / 2 - 320, _startupHeight - (int32)((double)_startupHeight * 0.25) - 5, _startupWidth / 2 + 320, _startupHeight - 5);
}

int Gk3Engine::getBufferCount() const {
	if (_usePageFlip)
		return _flipBackBufferCount + ((_displayFlags & 8) == 0);

	return 1;
}

Rect Gk3Engine::clientToScreenRect(const Rect *clientRect) const {
	Rect result;

	clientRect->offsetBy(&result, &_windowOrigin);
	return result;
}

Point Gk3Engine::windowToScreen(int32 x, int32 y) const {
	if (!_nativeResolution || !_hwDevice)
		return Point(x, y);

	int32 left;
	int32 top;

	_hwDevice->getPresentOrigin(&left, &top);

	int32 rasterWidth = getRasterWidth();
	int32 rasterHeight = getRasterHeight();
	int32 offsetX = CLIP<int32>(x - left, 0, rasterWidth - 1);
	int32 offsetY = CLIP<int32>(y - top, 0, rasterHeight - 1);

	return Point(CLIP<int32>(offsetX * _startupWidth / rasterWidth, 0, _startupWidth - 1), CLIP<int32>(offsetY * _startupHeight / rasterHeight, 0, _startupHeight - 1));
}

void Gk3Engine::getMouseSubPixel(float *fractionX, float *fractionY) const {
	*fractionX = 0.0f;
	*fractionY = 0.0f;

	if (!_uiComposite || !_hwDevice || _rasterWidth <= 0 || _rasterHeight <= 0)
		return;

	int32 left;
	int32 top;

	_hwDevice->getPresentOrigin(&left, &top);

	Common::Point mouse = g_system->getEventManager()->getMousePos();
	int32 offsetX = mouse.x - left;
	int32 offsetY = mouse.y - top;

	if (offsetX < 0 || offsetY < 0 || offsetX >= _rasterWidth || offsetY >= _rasterHeight)
		return;

	*fractionX = (float)((offsetX * _startupWidth) % _rasterWidth) / (float)_rasterWidth;
	*fractionY = (float)((offsetY * _startupHeight) % _rasterHeight) / (float)_rasterHeight;
}

Point Gk3Engine::screenToWindow(int32 x, int32 y) const {
	if (!_nativeResolution || !_hwDevice)
		return Point(x, y);

	int32 left;
	int32 top;

	_hwDevice->getPresentOrigin(&left, &top);

	int32 rasterWidth = getRasterWidth();
	int32 rasterHeight = getRasterHeight();
	int32 windowX = x;
	int32 windowY = y;

	if (rasterWidth != _startupWidth)
		windowX = x < 0 ? x * rasterWidth / _startupWidth : (x * rasterWidth + _startupWidth - 1) / _startupWidth;

	if (rasterHeight != _startupHeight)
		windowY = y < 0 ? y * rasterHeight / _startupHeight : (y * rasterHeight + _startupHeight - 1) / _startupHeight;

	return Point(windowX + left, windowY + top);
}

Point *Gk3Engine::getMousePosition(Point *position) {
	Common::Point mouse = g_system->getEventManager()->getMousePos();
	Point screen = windowToScreen(mouse.x, mouse.y);

	position->x = screen.x - _windowOrigin.x;
	position->y = screen.y - _windowOrigin.y;
	return position;
}

void Gk3Engine::setMousePosition(const Point *position) {
	Point window = screenToWindow(position->x + _windowOrigin.x, position->y + _windowOrigin.y);

	g_system->warpMouse(window.x, window.y);
}

void Gk3Engine::onSceneChanged(int redraw) {
	if (!_ignoreSceneChanged && _currentScene)
		_currentScene->onGraphicsSceneChanged();
}

bool Gk3Engine::swapIgnoreSceneChanged(bool ignore) {
	bool previous = _ignoreSceneChanged;

	_ignoreSceneChanged = ignore;
	return previous;
}

bool Gk3Engine::getIncrementalRendering() const {
	return _incrementalRendering;
}

void Gk3Engine::setIncrementalRendering(bool enable, bool saveToIni) {
	if (_incrementalRendering != enable) {
		_incrementalRendering = enable;

		if (_currentScene)
			_currentScene->setIncrementalRendering(enable);
	}

	if (saveToIni)
		getRegistry()->setIncrementalRendering(_incrementalRendering);
}

void Gk3Engine::setRedrawFrames(int32 frames) {
	if (_redrawFramesLeft < frames)
		_redrawFramesLeft = frames;
}

void Gk3Engine::updateAllModelLights() {
	forEachModel(Viewport::updateModelLightFromFloor, nullptr);
}

bool Gk3Engine::snapPointToFloor(Vec3 *point, uint32 *colorBytes) {
	return _currentScene->snapPointToFloor(point, colorBytes);
}

void Gk3Engine::createResourceTables() {
	_spriteTable = new GResourceTable(20);
	_textureTable = new GResourceTable(20);
	_bitmap8Table = new GResourceTable(20);
	_modelTable = new GResourceTable(20);
	_animTable = new GResourceTable(20);
	_effectTable = new GResourceTable(20);
	_sceneTable = new GResourceTable(20);
}

void Gk3Engine::freeResourceTables() {
	_sceneTable->deleteAll();
	_effectTable->deleteAll();
	_animTable->deleteAll();
	_modelTable->deleteAll();
	_bitmap8Table->deleteAll();
	_textureTable->deleteAll();
	_spriteTable->deleteAll();

	delete _sceneTable;
	delete _effectTable;
	delete _animTable;
	delete _modelTable;
	delete _bitmap8Table;
	delete _textureTable;
	delete _spriteTable;

	_sceneTable = nullptr;
	_effectTable = nullptr;
	_animTable = nullptr;
	_modelTable = nullptr;
	_bitmap8Table = nullptr;
	_textureTable = nullptr;
	_spriteTable = nullptr;
}

uint32 Gk3Engine::getFrameCounter() const {
	return _frameCounter;
}

void Gk3Engine::advanceFrameCounter() {
	_lastIdleFrameCounter = _frameCounter++;
}

uint32 Gk3Engine::getEngineFlags() const {
	return _engineFlags;
}

void Gk3Engine::setEngineFlags(uint32 flags) {
	_engineFlags = flags;
}

uint32 Gk3Engine::getRenderOptionFlags() const {
	if (!_renderOptions) {
		warning("Gk3Engine::getRenderOptionFlags(): the render options do not exist yet");
		return 0;
	}

	return _renderOptions->getFlags();
}

bool Gk3Engine::isSoftwareRenderer() const {
	return _softwareRenderer;
}

bool Gk3Engine::isHardwareRenderer() const {
	return _hardwareRenderer;
}

void Gk3Engine::setRendererKind(bool software, bool hardware) {
	_softwareRenderer = software;
	_hardwareRenderer = hardware;
}

int32 Gk3Engine::getRandomValue() {
	return _randomSource.getRandomNumber(32767);
}

GResourceTable *Gk3Engine::getSpriteTable() const {
	return _spriteTable;
}

GResourceTable *Gk3Engine::getTextureTable() const {
	return _textureTable;
}

GResourceTable *Gk3Engine::getBitmap8Table() const {
	return _bitmap8Table;
}

int Gk3Engine::makeResourceHandle(const GResource *resource, int32 index) {
	return ((uint32)resource->getSerial() << 16) | (uint16)index;
}

void *Gk3Engine::getHandleObject(GResourceTable *table, int handle, const char *function) {
	int32 index = handle & 0xFFFF;
	if (index >= table->getCount()) {
		warning("Gk3Engine::%s(): handle %d is outside the table of %d entries", function, handle, table->getCount());
		return nullptr;
	}

	void *object = *table->elementAt(index);
	if (!object)
		warning("Gk3Engine::%s(): handle %d refers to an empty slot", function, handle);

	return object;
}

GSprite *Gk3Engine::getSpriteObject(int handle) {
	return (GSprite *)getHandleObject(_spriteTable, handle, "getSpriteObject");
}

GTexture *Gk3Engine::getTexture(int handle) {
	return (GTexture *)getHandleObject(_textureTable, handle, "getTexture");
}

GBitmap8 *Gk3Engine::getBitmap8Object(int handle) {
	return (GBitmap8 *)getHandleObject(_bitmap8Table, handle, "getBitmap8Object");
}

uint32 Gk3Engine::getTotalPhysicalMemory() {
	if (!ConfMan.hasKey("memory_detail"))
		return kMediumDetailMemory;

	Common::String level = ConfMan.get("memory_detail");

	if (level.equalsIgnoreCase("minimum"))
		return kMinimumDetailMemory;

	if (level.equalsIgnoreCase("maximum"))
		return kMaximumDetailMemory;

	if (!level.equalsIgnoreCase("medium"))
		warning("Gk3Engine::getTotalPhysicalMemory(): unknown memory detail level '%s'", level.c_str());

	return kMediumDetailMemory;
}

const char *Gk3Engine::getComputerName() {
	return "(unknown machine)";
}

const char *Gk3Engine::getUserName() {
	return "(unknown user)";
}

int Gk3Engine::reportTypeToIndex(int value) {
	return value + 1;
}

const char *Gk3Engine::reportTypeToString(int value) {
	int index = reportTypeToIndex(value);
	int last = isDeveloperMode() ? 25 : 4;

	if (index < 0 || index > last) {
		warning("Gk3Engine::reportTypeToString(): report type %d out of range", value);
		return kReportTypeNames[0];
	}

	if (last == 4 && index == 4)
		return kReportTypeNames[0];

	return kReportTypeNames[index];
}

bool Gk3Engine::parseReportType(const char *text, int *value) {
	int32 count = isDeveloperMode() ? 24 : 3;
	int index = searchStringTable(&kReportTypeNames[1], count, text, false);

	*value = index;
	return index != -1;
}

void Gk3Engine::reportV(const char *file, int32 line, int reportType, int indent, const char *format, va_list args) {
	if (!isDeveloperMode())
		return;

	if (hasReportMgr() && g_engine->_startupComplete) {
		g_engine->getApp()->getReportMgr()->reportV(file, line, reportType, indent, format, args);
	} else if (reportType == 0) {
		Common::String text = Common::String::vformat(format, args);

		error("%s", text.c_str());
	}
}

void Gk3Engine::reportRaw(const char *file, int32 line, int reportType, int indent, const char *text, int32 length) {
	if (!isDeveloperMode())
		return;

	if (hasReportMgr() && g_engine->_startupComplete) {
		g_engine->getApp()->getReportMgr()->reportRaw(file, line, reportType, indent, text, length);
	} else if (reportType == 0) {
		int32 count = length == -1 ? (int32)strlen(text) : length;

		if (count > kReportFormatLength) {
			warning("Gk3Engine::reportRaw(): fatal report text of %d bytes is truncated", count);
			count = kReportFormatLength;
		}

		error("%s", Common::String(text, count).c_str());
	}
}

void Gk3Engine::report(const char *file, int32 line, int reportType, int indent, const char *format, ...) {
	va_list args;

	va_start(args, format);
	reportV(file, line, reportType, indent, format, args);
	va_end(args);
}

void Gk3Engine::reportRawToStream(const char *file, int32 line, const char *streamName, int indent, const char *text, int32 length) {
	if (!isDeveloperMode())
		return;

	int stream = 3;

	if (hasReportMgr() && g_engine->_startupComplete)
		stream = g_engine->getApp()->getReportMgr()->findOrCreateStream(streamName);

	reportRaw(file, line, stream, indent, text, length);
}

void Gk3Engine::reportToStream(const char *file, int32 line, const char *streamName, int indent, const char *format, ...) {
	va_list args;

	if (!isDeveloperMode())
		return;

	int stream = 3;

	if (hasReportMgr() && g_engine->_startupComplete)
		stream = g_engine->getApp()->getReportMgr()->findOrCreateStream(streamName);

	va_start(args, format);
	reportV(file, line, stream, indent, format, args);
	va_end(args);
}

void Gk3Engine::reportError(const char *format, va_list args) {
	va_list copy;

	scumm_va_copy(copy, args);

	Common::String text = Common::String::vformat(format, copy);

	va_end(copy);
	warning("%s", text.c_str());

	if (_startupComplete && hasReportMgr())
		reportV(__FILE__, __LINE__, 6, 0, format, args);
}

void Gk3Engine::reportErrorf(const char *format, ...) {
	va_list args;

	va_start(args, format);
	reportError(format, args);
	va_end(args);
}

void Gk3Engine::logMessage(const char *format, ...) {
	va_list args;

	if (_startupComplete && hasReportMgr()) {
		va_start(args, format);
		reportV(__FILE__, __LINE__, 4, 0, format, args);
		va_end(args);
	}
}

int Gk3Engine::showMessageBox(const char *text, const char *caption, uint32 type) {
	if (type & 4) {
		GUI::MessageDialog dialog(Common::String(text), "Yes", "No");

		return dialog.runModal() == GUI::kMessageOK ? 6 : 7;
	}

	GUI::MessageDialog dialog((Common::String(text)));

	dialog.runModal();
	return 1;
}

void EngineNotifyTarget::onNotifyTarget(int code) {
	g_engine->onDiscChange(code);
}

int Gk3Engine::getNotifyHandle() const {
	return _notifyTarget->getHandle();
}

void Gk3Engine::onDiscChange(int code) {
	if (code == 0)
		_barnFileMgr->rescanBarns();
}

void Gk3Engine::pauseAnimsAndSounds(GPauseCookie *cookie) {
	if (!cookie)
		return;

	if (_animTable) {
		int32 count = _animTable->getCount();
		for (int32 i = 0; i < count; i++) {
			GAnim *anim = (GAnim *)*_animTable->elementAt(i);
			if (!anim || !anim->isLoaded())
				continue;

			uint32 flags = anim->getFlags();
			if ((flags & kAnimFlagPlaying) == 0 || (flags & (kAnimFlagPaused | kAnimFlagOwnerAdvances)) != 0)
				continue;

			int handle = makeResourceHandle(anim, i);
			if (!cookie->shouldPauseAnim(handle))
				continue;

			if (cookie->getStopInstead())
				anim->stop(0, 0);
			else
				anim->pause();

			cookie->getAnims().push_back(handle);
		}
	}

	if (!_soundMgr)
		return;

	_pausingCookie = cookie;

	if (cookie->getStopInstead())
		_soundMgr->removeMatching(collectPausedSound, 0, false);
	else
		_soundMgr->pauseMatching(collectPausedSound, 0);

	_pausingCookie = nullptr;
	_soundMgr->update();
}

void Gk3Engine::resumeAnimsAndSounds(GPauseCookie *cookie) {
	if (!cookie)
		return;

	Common::Array<int> &anims = cookie->getAnims();
	for (uint32 i = 0; i < anims.size(); i++) {
		if (anims[i] && cookie->shouldResumeAnim(anims[i]))
			resumeAnim((uint16)anims[i]);
	}

	anims.clear();

	Common::Array<int> &sounds = cookie->getPausedSoundHandles();
	for (uint32 i = 0; i < sounds.size(); i++) {
		if (!sounds[i] || !cookie->shouldResumeSound(sounds[i]))
			continue;

		if (!_soundMgr) {
			warning("Gk3Engine::resumeAnimsAndSounds(): there is no sound manager");
			break;
		}

		_soundMgr->resumeSound(sounds[i]);
	}

	sounds.clear();
	setLastUpdateTime(getTime());
}

bool Gk3Engine::collectPausedSound(int soundHandle, int userData) {
	GPauseCookie *cookie = g_engine->_pausingCookie;
	if (!cookie) {
		warning("Gk3Engine::collectPausedSound(): no pause is in progress");
		return false;
	}

	if (g_engine->_soundMgr->isSoundPaused(soundHandle))
		return false;

	if (!cookie->shouldPause(soundHandle))
		return false;

	cookie->getPausedSoundHandles().push_back(soundHandle);
	return true;
}

} // End of namespace Gk3
