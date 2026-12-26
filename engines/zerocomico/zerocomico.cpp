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

#include "zerocomico/zerocomico.h"
#include "graphics/framelimiter.h"
#include "zerocomico/detection.h"
#include "zerocomico/console.h"
#include "common/scummsys.h"
#include "common/archive.h"
#include "common/array.h"
#include "common/config-manager.h"
#include "common/debug-channels.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/path.h"
#include "common/savefile.h"
#include "common/stream.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/ustr.h"
#include "gui/error.h"

#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/hw_device.h"
#include "zerocomico/jfx_stream.h"
#include "zerocomico/savegame.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/sound_driver.h"
#include "zerocomico/sound/speech.h"
#include "zerocomico/video.h"

namespace ZeroComico {

static const char *const kExeName = "Zero Comico.exe";
static const int kGameDirDepth = 5;
static const int kProgressBarPeriod = 400;
static const float kProgressBarImageWidth = 800.0f;
static const int kProgressBarImageHeight = 22;
static const float kProgressBarTopRatio = 0.96329999f;
static const int kMainplaceCount = 6;
static const int kControlMain = 0;
static const int kControlSecondary = 1;
static const uint32 kRoomRandomSeed = 123456;
static const uint kFrameLimit = 60;
static const int kResolutionDefault = 1;
static const int kResolutionNative = 3;
static const int32 kNativeMinWidth = 640;
static const int32 kNativeMinHeight = 480;
static const uint32 kNativeResizeDelay = 150;
static const int kStatusMessageFrames = 140;

static const char *const mainplaceNames[] = { "Mp0", "Mp1", "Mp2", "Mp3", "Mp4", "Mp5", nullptr };
static const char *const loadListSceneRoomChar[] = { "scene", "room", "char", nullptr };
static const char *const loadListEventsCamera[] = { "events.gsc", "camera.gsc", nullptr };
static const char *const loadListDialogPuzzle[] = { "dialog", "puzzle", nullptr };

struct Resolution {
	int32 width;
	int32 height;
};

static const Resolution kResolutions[] = { { 640, 480 }, { 800, 600 }, { 1024, 768 } };

int32 ZeroComicoEngine::wallClockSeconds() {
	TimeDate now;

	g_system->getTimeAndDate(now);

	int32 year = now.tm_year + 1900;
	static const int32 daysBeforeMonth[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	bool leapYear = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
	int32 dayOfYear = daysBeforeMonth[now.tm_mon] + now.tm_mday - 1;

	if (leapYear && now.tm_mon > 1) {
		dayOfYear++;
	}

	int32 days = (year - 1970) * 365 + (year - 1969) / 4 - (year - 1901) / 100 + (year - 1601) / 400 + dayOfYear;

	return ((days * 24 + now.tm_hour) * 60 + now.tm_min) * 60 + now.tm_sec;
}

ZeroComicoEngine *g_engine;

ZeroComicoEngine::ZeroComicoEngine(OSystem *syst, const ADGameDescription *gameDesc) : Engine(syst),
	_gameDescription(gameDesc), _randomSource("ZeroComico"), _world(this), _console(this), _debugConsole(this) {
	g_engine = this;
	_e3d = nullptr;
	_hwFactory = nullptr;
	_progressBarDeadline = 0;
	_progressBarRunning = false;
	_lastCharCode = 0;
	_lastKeyCode = 0;
	_currentFilm = nullptr;
	_startWidth = 0;
	_startHeight = 0;
	_nativeResolution = false;
	_mainplaceSelection = 0;
	_resolutionSelection = 0;
	_audioDisabled = 0;
	_gameStartFlag = 0;
	_gameFlagCleared = 0;
	_gameFinished = 0;
	_shutdownStarted = 0;
	_audioSystemOpen = 0;
	_debugLogFlags = 0;
	_toolPointerEntity = nullptr;
	_overlayFontSmall = nullptr;
	_overlayFontLarge = nullptr;
	_vec3TextBuffer[0] = 0;
	_creditsTextColor = 0;
	_creditsTextTable = nullptr;
	_creditsLine[0] = 0;
	_creditsLineIndex = 0;
	_creditsHold = 0;
	_creditsFrameCount = 0;
	_secondConsoleActive = 0;
	_ifMenuIfaceVariable = nullptr;
	_ifEscVariable = nullptr;
	_moveRecFileName[0] = 0;
	_moveRecCharacterName[0] = 0;
	_startTime = 0;
	_inputRecordMode = 0;
	_toolMode = 0;
	_speechTracing = 0;
	_speechTracingOnlyCutScene = 0;
	_speechTestMode = 0;
	_speechEnumeration = 0;
	_skipPressed = 0;
	_mouseX = 0;
	_mouseY = 0;
	_mouseButtonLeft = 0;
	_mouseButtonRight = 0;
	_attractIdleTicks = 0;
	_loopPauseOverride = 0;
	_doorSequenceRunning = 0;
	_gamePath[0] = 0;
	_mainplaceName[0] = 0;
	_startDirectory[0] = 0;
	_allInRoot = 0;
	_mainplaceChangePending = 0;
	_pendingMainplaceName[0] = 0;
	_skipSceneLoad = 0;
	_cameraModeLocked = 0;
	_topCameraHeight = 0.0f;
	_portalsEnabled = 0;
	_spotCameraHeight = 0.0f;
	_spotCameraDistance = 0.0f;
	_spotCameraRaise = 0.0f;
	_spotCameraSmoothing = 0.0f;
	_spotCameraPullback = 0.0f;
	_busyThisTick = 0;
	_scriptExtension[0] = 0;
	_nextMpCodeText[0] = 0;
	_interfaceDisabled = 0;
	_statusMessage[0] = 0;
	_statusMessageFrames = 0;
	_progressCounter = 0;
	_progressTotal = 0;
	_progressShown = 0;
	_progressStop = 0;
	_combatMusicDisabled = 0;
	_configWriteTime = 0;
	_timerLogEnabled = 0;
	_timerLogTime = 0;
	_verboseParsing = 0;
	_fixCameraEnabled = 0;
	_ticksPerSecond = 0.0f;
	memset(_lastWallEdge, 0, sizeof(_lastWallEdge));
	_lookAtDefaultForward = Vec3(0.0f, 0.0f, -100.0f);
	_lookAtDefaultEyeOffset = Vec3(0.0f, 100.0f, 0.0f);
	_globalScaling = 0.0f;
	_globalScalingInverse = 0.0f;

	createServices();

	_skipPressed = 0;
	_globalScaling = 0.55000001f;
	_globalScalingInverse = 1.0f / _globalScaling;
	_world.clear();
	_mainplaceChangePending = 0;
	_pendingMainplaceName[0] = 0;
	_fatalExitRequested = 0;
	Common::strlcpy(_nextMpCodeText, "", sizeof(_nextMpCodeText));
	_loadState = 0;
	Common::strlcpy(_pendingSaveFileName, "", sizeof(_pendingSaveFileName));
	reset();
	_loadSlotRequested = 0;
	_saveSlotRequested = 0;
	_saveSlotIndex = 0;
	_combatMusicActive = 0;
	_cutRunningPrevTick = 0;
	_cutRunningThisTick = 0;
	_audioEnabled = 1;
	_audioDeviceIndex = 0;
	_audioQuality = 0;
	_videoDeviceIndex = 0;
	_videoResolutionIndex = -1;
	_shadowsType = 1;
	_antialiasSetting = 0;
	_shadowsQuality = 1;
	_consoleEnabled = 0;
	_aviFromCd = 1;
	_musicVolumeSetting = 25;
	_runningCut = 0;
	initTicksPerSecond();
}

ZeroComicoEngine::~ZeroComicoEngine() {
	if (_e3d) {
		_e3d->shutdown();
	}

	destroyServices();
	delete _e3d;
	_e3d = nullptr;
	delete _hwFactory;
	_hwFactory = nullptr;
}

void ZeroComicoEngine::createServices() {
	_lucifer = new Lucifer(this);
	_scriptEngine = new ScriptEngine(this);
	_keyInput = new KeyInput(this);
	_frameTiming = new FrameTiming(this);
	_debugLog = new DebugLog(this);
	_gameTick = new GameTick(this);
	_gameTick->_ticksPerSecond = 70.0f;
	_cutList = new CutList(this);
	_speech = new Speech(this);
	_interfaceSpan = new InterfaceSpan(this);
	_textOverlay = new TextOverlay(this);
	_textOverlay->_logLineSeconds = 0.8f;
	_saveGame = new SaveGame(this);
	_saveManager = new SaveManager(this);
	_characterCombat = new CharacterCombat(this);
	_cameraSystem = new CameraSystem(this);
	_display = new Display(this);
	_textContext = new TextStreamContext(this);
	_soundDriver = new SoundDriver();
	_audioManager = new AudioManager(this);
	_audioManager->_driver = _soundDriver;
}

void ZeroComicoEngine::destroyServices() {
	delete _audioManager;
	_audioManager = nullptr;
	delete _soundDriver;
	_soundDriver = nullptr;
	delete _textContext;
	_textContext = nullptr;
	delete _display;
	_display = nullptr;
	delete _cameraSystem;
	_cameraSystem = nullptr;
	delete _characterCombat;
	_characterCombat = nullptr;
	delete _saveManager;
	_saveManager = nullptr;
	delete _saveGame;
	_saveGame = nullptr;
	delete _textOverlay;
	_textOverlay = nullptr;
	delete _interfaceSpan;
	_interfaceSpan = nullptr;
	delete _speech;
	_speech = nullptr;
	delete _cutList;
	_cutList = nullptr;
	delete _gameTick;
	_gameTick = nullptr;
	delete _debugLog;
	_debugLog = nullptr;
	delete _frameTiming;
	_frameTiming = nullptr;
	delete _keyInput;
	_keyInput = nullptr;
	delete _scriptEngine;
	_scriptEngine = nullptr;
	delete _lucifer;
	_lucifer = nullptr;
}

uint32 ZeroComicoEngine::getFeatures() const {
	return _gameDescription->flags;
}

Common::String ZeroComicoEngine::getGameId() const {
	return _gameDescription->gameId;
}

Common::FSNode ZeroComicoEngine::findChild(const Common::FSNode &parent, const Common::String &name, bool wantDirectory) {
	Common::FSList children;
	if (!parent.isDirectory() || !parent.getChildren(children, Common::FSNode::kListAll))
		return Common::FSNode();

	for (uint32 i = 0; i < children.size(); i++) {
		if (children[i].isDirectory() == wantDirectory && children[i].getName().equalsIgnoreCase(name))
			return children[i];
	}

	return Common::FSNode();
}

bool ZeroComicoEngine::findGameDirectory(const Common::FSNode &baseDir) {
	static const char *const installedPath[] = { "program files", "Medusa Games", "Zero Comico" };
	const int componentCount = ARRAYSIZE(installedPath);

	for (int first = componentCount; first >= 0; first--) {
		Common::FSNode dir = baseDir;

		for (int i = first; i < componentCount; i++)
			dir = findChild(dir, installedPath[i], true);

		if (findChild(dir, kExeName, false).exists()) {
			_gameDir = dir;
			return true;
		}
	}

	return false;
}

void ZeroComicoEngine::addSearchDirectories(const Common::FSNode &baseDir) {
	SearchMan.addDirectory(_gameDir, 0, kGameDirDepth);

	Common::FSNode discMovies = findChild(baseDir, "Data", true);
	if (discMovies.isDirectory())
		SearchMan.add("zerocomico-disc-data", new Common::FSDirectory(Common::Path("Data"), discMovies, 1), 0, true);

	if (!ConfMan.hasKey("extrapath"))
		return;

	Common::FSNode extraDir(ConfMan.getPath("extrapath"));
	Common::FSNode extraMovies = extraDir;

	if (extraDir.isDirectory() && !extraDir.getName().equalsIgnoreCase("Data"))
		extraMovies = findChild(extraDir, "Data", true);

	if (extraMovies.isDirectory())
		SearchMan.add("zerocomico-extra-data", new Common::FSDirectory(Common::Path("Data"), extraMovies, 1), 0, true);
}

void ZeroComicoEngine::readLauncherOptions() {
	if (ConfMan.hasKey("resolution")) {
		_resolutionSelection = ConfMan.getInt("resolution");
	} else {
		_resolutionSelection = kResolutionDefault;
	}

	if (_resolutionSelection < 0 || _resolutionSelection > kResolutionNative) {
		warning("ZeroComicoEngine::readLauncherOptions(): resolution %d is out of range", _resolutionSelection);
		_resolutionSelection = kResolutionDefault;
	}

	if (ConfMan.hasKey("audio_quality")) {
		_audioQuality = ConfMan.getInt("audio_quality");
	}

	if (_audioQuality < 0 || _audioQuality > 2) {
		warning("ZeroComicoEngine::readLauncherOptions(): audio quality %d is out of range", _audioQuality);
		_audioQuality = 0;
	}

	if (ConfMan.hasKey("audio_enabled")) {
		_audioDisabled = ConfMan.getBool("audio_enabled") ? 0 : 1;
	}

	if (ConfMan.hasKey("shadows_type")) {
		_shadowsType = ConfMan.getInt("shadows_type");
	}

	if (ConfMan.hasKey("shadows_quality")) {
		_shadowsQuality = ConfMan.getInt("shadows_quality");
	}

	if (ConfMan.hasKey("music_volume")) {
		_musicVolumeSetting = ConfMan.getInt("music_volume");
	}
}

void ZeroComicoEngine::fitNativeSize(int32 windowWidth, int32 windowHeight, int32 *fittedWidth, int32 *fittedHeight) {
	int32 width = windowWidth;
	int32 height = width * 3 / 4;

	if (height > windowHeight) {
		height = windowHeight;
		width = height * 4 / 3;
	}

	width &= ~3;

	if (width < kNativeMinWidth) {
		width = kNativeMinWidth;
	}

	*fittedWidth = width;
	*fittedHeight = width * 3 / 4;
}

Common::SeekableReadStream *ZeroComicoEngine::openTextFile(const char *name) {
	updateProgressBar();

	Common::String path(name);

	for (uint i = 0; i < path.size(); i++) {
		if (path[i] == '\\') {
			path.setChar('/', i);
		}
	}

	if (_lucifer && _lucifer->_api && !_lucifer->_api->_paths._currentDirectory.empty() && !path.empty() && path[0] != '/') {
		Common::String directory(_lucifer->_api->_paths._currentDirectory);

		for (uint i = 0; i < directory.size(); i++) {
			if (directory[i] == '\\') {
				directory.setChar('/', i);
			}
		}

		path = directory + "/" + path;
	}

	while (!path.empty() && path[0] == '/') {
		path.deleteChar(0);
	}

	return JfxStream::loadFile(Common::Path(path, '/').normalize());
}

Common::Error ZeroComicoEngine::run() {
	const Common::FSNode baseDir(ConfMan.getPath("path"));

	if (!findGameDirectory(baseDir)) {
		return Common::Error(Common::kNoGameDataFoundError, kExeName);
	}

	addSearchDirectories(baseDir);

	if (!_exeResources.loadFromEXE(Common::Path(kExeName))) {
		return Common::Error(Common::kReadingFailed, kExeName);
	}

	readLauncherOptions();

	E3d::HwBackEnd backEnd = E3d::kHwBackEndNone;

	if (!E3d::selectHwBackEnd(&backEnd)) {
		return Common::Error(Common::kUnsupportedColorMode, "No renderer available");
	}

	int fixedResolution = _resolutionSelection;

	if (_resolutionSelection == kResolutionNative) {
		int32 overlayWidth = g_system->getOverlayWidth();
		int32 overlayHeight = g_system->getOverlayHeight();

		fixedResolution = kResolutionDefault;

		if (backEnd != E3d::kHwBackEndOpenGl) {
			warning("ZeroComicoEngine::run(): the native resolution needs the OpenGL renderer, the game runs at %d x %d", kResolutions[fixedResolution].width, kResolutions[fixedResolution].height);
		} else if (overlayWidth > 0 && overlayHeight > 0 && (overlayWidth < kNativeMinWidth || overlayHeight < kNativeMinHeight)) {
			warning("ZeroComicoEngine::run(): the window is smaller than %d x %d, the game runs at %d x %d", kNativeMinWidth, kNativeMinHeight, kResolutions[fixedResolution].width, kResolutions[fixedResolution].height);
		} else {
			_nativeResolution = true;
		}
	}

	int32 width = kResolutions[fixedResolution].width;
	int32 height = kResolutions[fixedResolution].height;

	if (_nativeResolution) {
		width = kNativeMinWidth;
		height = kNativeMinHeight;
	}

	if (!E3d::initHwGraphics(backEnd, width, height)) {
		return Common::Error(Common::kUnsupportedColorMode, "Cannot initialize the 3D graphics");
	}

	if (g_system->hasFeature(OSystem::kFeatureFilteringMode)) {
		g_system->beginGFXTransaction();
		g_system->setFeatureState(OSystem::kFeatureFilteringMode, false);
		g_system->endGFXTransaction();
	}

	if (_nativeResolution) {
		fitNativeSize(g_system->getWidth(), g_system->getHeight(), &width, &height);
	}

	_hwFactory = E3d::createHwDeviceFactory(backEnd);

	if (!_hwFactory) {
		return Common::Error(Common::kUnsupportedColorMode, "Cannot create the 3D device");
	}

	_e3d = new E3d::E3dApi();
	_e3d->_displayFramework._hwDeviceFactory = _hwFactory;
	_lucifer->_api = _e3d;
	_startWidth = width;
	_startHeight = height;

	setDebugger(new Console(this));

	int saveSlot = ConfMan.getInt("save_slot");

	if (saveSlot != -1) {
		loadGameState(saveSlot);
	}

	_debugLog->_fatalExitHandler = faultHandler;
	_lucifer->loadEngine();
	runGame();

	return Common::kNoError;
}

Common::String ZeroComicoEngine::getSaveFileName(const char *name) const {
	return SaveGame::makeFileName(_targetName, name);
}

Common::String ZeroComicoEngine::getSaveStateName(int slot) const {
	return getSaveFileName(SaveGame::slotName(slot).c_str());
}

bool ZeroComicoEngine::canSaveGameStateCurrently(Common::U32String *msg) {
	if (_busyThisTick) {
		if (msg) {
			*msg = Common::U32String("Can't save now!");
		}

		return false;
	}

	return _saveManager->isStateStable();
}

bool ZeroComicoEngine::canLoadGameStateCurrently(Common::U32String *msg) {
	return _saveManager->isStateStable();
}

Common::Error ZeroComicoEngine::saveGameState(int slot, const Common::String &desc, bool isAutosave) {
	if (slot < 0 || slot >= SaveGame::kSlotCount) {
		return Common::kWritingFailed;
	}

	if (!_saveGame->save(getSaveStateName(slot).c_str())) {
		return Common::kWritingFailed;
	}

	_saveGame->saveScreenSnapshot(slot);

	return Common::kNoError;
}

Common::Error ZeroComicoEngine::loadGameState(int slot) {
	if (!_saveManager->requestLoad(slot)) {
		return Common::kReadingFailed;
	}

	return Common::kNoError;
}

float ZeroComicoEngine::metersToUnits(float meters) {
	return meters * 100.0f * _globalScalingInverse;
}

float ZeroComicoEngine::frand() {
	return (float)_crtRandom.nextScaled(0.00003051944088384301);
}

void ZeroComicoEngine::initTicksPerSecond() {
	_ticksPerSecond = _gameTick->_ticksPerSecond;
}

void ZeroComicoEngine::runGame() {
	_textOverlay->_logLineSeconds = 2.5f;
	Common::strlcpy(_gamePath, "/", sizeof(_gamePath));
	Common::strlcpy(_startDirectory, _lucifer->_api->_paths.getCurrentDirectory(), sizeof(_startDirectory));
	_startTime = wallClockSeconds();
	_keyInput->initActionTable();
	readConfig("Config.gsc", 0);
	readLauncherOptions();

	for (int i = 0; mainplaceNames[i]; ++i) {
		if (scumm_stricmp(_mainplaceName, mainplaceNames[i]) == 0) {
			_mainplaceSelection = i;
		}
	}

	if (ConfMan.hasKey("chapter")) {
		_mainplaceSelection = ConfMan.getInt("chapter");

		if (_mainplaceSelection < 0 || _mainplaceSelection >= kMainplaceCount) {
			warning("ZeroComicoEngine::runGame(): chapter %d is out of range", _mainplaceSelection);
			_mainplaceSelection = 0;
		}
	}

	if (!initEngine()) {
		_lucifer->closeDisplay();
		_debugLog->fatalError("Error initializing the Game Engine");
	}

	writeConfig();
	_configWriteTime = wallClockSeconds();
	Common::strlcpy(_scriptExtension, ".isc", sizeof(_scriptExtension));
	runMainplaces();
	shutdown();
	_debugLog->logError("----------------------------------- end game engine");
}

void ZeroComicoEngine::startProgressBar() {
	_progressStop = 0;
	_progressBarRunning = true;
	_progressBarDeadline = g_system->getMillis() + kProgressBarPeriod;
	_e3d->_progressHook = ZeroComicoEngine::progressHook;
}

void ZeroComicoEngine::progressHook() {
	g_engine->updateProgressBar();
}

void ZeroComicoEngine::updateProgressBar() {
	if (!_progressBarRunning) {
		return;
	}

	if (_progressStop) {
		_progressBarRunning = false;
		_e3d->_progressHook = nullptr;

		return;
	}

	uint32 now = g_system->getMillis();

	if (now < _progressBarDeadline) {
		return;
	}

	_progressBarDeadline = now + kProgressBarPeriod;

	if (_progressCounter) {
		int32 current = _progressCounter;

		if (current > _progressTotal) {
			current = _progressTotal;
		}

		GameImage *image = _world._progressBarImage;

		if (image && current <= _progressTotal) {
			if (_progressTotal == 0) {
				warning("ZeroComicoEngine::updateProgressBar(): progress total is zero");

				return;
			}

			if (current == _progressTotal) {
				_progressStop = 1;
			}

			float shown = (float)_progressShown;
			float shownFraction = (float)(shown / (double)_progressTotal);
			float currentFraction = (float)((double)current / (double)_progressTotal);
			int left = (int)(int64)floor(shownFraction * kProgressBarImageWidth);
			int right = (int)(int64)ceil(currentFraction * kProgressBarImageWidth);
			int barLeft = (int)(int64)floor((double)(int)(int64)((float)_lucifer->_displayWidth * shownFraction));
			int barTop = (int)(int64)((float)_lucifer->_displayHeight * kProgressBarTopRatio);
			int barRight = (int)(int64)ceil((double)(int)(int64)((float)_lucifer->_displayWidth * currentFraction));
			int barBottom = _lucifer->_displayHeight;

			image->setRect(left, 0, right, kProgressBarImageHeight, 1);
			image->setRect(barLeft, barTop, barRight, barBottom, 0);
			image->blit(0);
			_lucifer->presentDisplay();
			image->blit(0);
			_lucifer->presentDisplay();
			_lucifer->pumpEvents();
			_progressShown = current;
		}
	}
}

void ZeroComicoEngine::pollNativeResize() {
	if (!_nativeResolution) {
		return;
	}

	_e3d->updateWindowSize();

	if (!_e3d->_screenChangePending || g_system->getMillis() < _e3d->_screenChangeTime + kNativeResizeDelay) {
		return;
	}

	int32 width;
	int32 height;

	fitNativeSize(_e3d->_screenWidth, _e3d->_screenHeight, &width, &height);

	if (width == _lucifer->_displayWidth && height == _lucifer->_displayHeight) {
		_e3d->_screenChangePending = false;

		return;
	}

	if (_keyInput->_gamePaused || !_saveManager->isResizeSafe()) {
		return;
	}

	_e3d->_screenChangePending = false;
	rebuildDisplay(width, height);
}

void ZeroComicoEngine::rebuildDisplay(int32 width, int32 height) {
	int32 oldWidth = _lucifer->_displayWidth;
	int32 oldHeight = _lucifer->_displayHeight;

	if (!_lucifer->resizeDisplay(width, height)) {
		warning("ZeroComicoEngine::rebuildDisplay(): the display cannot be resized to %d x %d", width, height);

		return;
	}

	for (NamedNode *node = _imageList._first; node; node = node->_next) {
		static_cast<GameImage *>(node)->resizeToDisplay(oldWidth, oldHeight);
	}

	GameImage *worldImages[3] = { _world._progressBarImage, _world._showImage, _world._cdWarningImage };

	for (int i = 0; i < 3; ++i) {
		if (worldImages[i]) {
			worldImages[i]->resizeToDisplay(oldWidth, oldHeight);
		}
	}

	if (_scriptEngine->_fixedImageObject) {
		_scriptEngine->_fixedImageObject->resizeToDisplay(oldWidth, oldHeight);
	}

	_textOverlay->_textOverlayReady = 0;

	delete _overlayFontSmall;
	delete _overlayFontLarge;
	_overlayFontSmall = _textOverlay->createFont("times", 6.0f);
	_overlayFontLarge = _textOverlay->createFont("times", 10.0f);

	delete _console._font;
	_console._font = nullptr;
	delete _debugConsole._font;
	_debugConsole._font = nullptr;

	if (_display->_captureSurface) {
		_display->_captureSurface->free();
		delete _display->_captureSurface;
		_display->_captureSurface = nullptr;
	}

	for (Character *character = static_cast<Character *>(_world._characters._first); character; character = static_cast<Character *>(character->_next)) {
		if (character->_sayTicks > 0 && character->_sayShownText) {
			character->drawSayOverlay();
		}
	}
}

bool ZeroComicoEngine::runMainplaces() {
	initAudioAndMovie();
	logTimer("Initialization Resources");

	int firstTime = 1;

	_audioManager->_classVolume[0] = (float)((double)_musicVolumeSetting * 4.0);
	_audioManager->_volumeDirtyToken = -1.0f;

	while (_mainplaceChangePending || firstTime) {
		_lucifer->pumpEvents();

		if (!_lucifer->pollInput(&_lastCharCode, &_lastKeyCode, &_mouseX, &_mouseY, &_mouseButtonLeft, &_mouseButtonRight)) {
			break;
		}

		_progressCounter = 0;
		_lucifer->setProgressCounter(&_progressCounter);
		_lucifer->setTimeScale(0.0f);

		if (!firstTime) {
			clear();
		}

		firstTime = 0;
		_world.clear();
		_scriptEngine->_compileId = 0;

		if (!_mainplaceChangePending) {
			Common::strlcpy(_mainplaceName, mainplaceNames[_mainplaceSelection], sizeof(_mainplaceName));
		} else {
			Common::strlcpy(_mainplaceName, _pendingMainplaceName, sizeof(_mainplaceName));
		}

		_lucifer->setLogFlags(_debugLogFlags);
		_speech->resetSpeakers();
		_mainplaceChangePending = 0;
		++_progressCounter;
		_scriptEngine->loadScriptFiles(const_cast<char **>(loadListSceneRoomChar), _scriptExtension);
		++_progressCounter;
		_scriptEngine->loadScriptFiles(const_cast<char **>(loadListEventsCamera), nullptr);
		++_progressCounter;
		_world._mainCharacter = nullptr;

		Character *secondary = nullptr;
		bool failed = false;

		for (Character *character = static_cast<Character *>(_world._characters._first); character; character = static_cast<Character *>(character->_next)) {
			if (character->_controlType == kControlMain) {
				if (_world._mainCharacter) {
					_debugLog->showMessage("Can't define another main character (look at file char.esc)");
					failed = true;
					break;
				}

				_world._mainCharacter = character;
			}

			if (character->_controlType == kControlSecondary && !secondary) {
				secondary = character;
			}
		}

		if (failed) {
			return false;
		}

		if (!_world._mainCharacter) {
			_world._mainCharacter = secondary;
		}

		if (!_world._mainCharacter) {
			warning("ZeroComicoEngine::runMainplaces(): no main character defined");

			return false;
		}

		_world._mainCharacter->_controlType = kControlMain;
		_scriptEngine->loadScriptFiles(const_cast<char **>(loadListDialogPuzzle), _scriptExtension);
		_world._mainCharacter->_flags |= 4;
		_gameStartFlag = 0;

		if (_toolMode) {
			_toolPointerEntity = _world._scene->findEntity("Pietro");

			if (!_toolPointerEntity) {
				_debugLog->logError("Can't find pointer entity");

				return false;
			}

			_toolPointerEntity->playAnim(0, 0);
		} else {
			_toolPointerEntity = nullptr;
		}

		Room *startRoom = _world.findRoom(_world._startPlaceName);

		_world._mainCharacter->setPlace(startRoom);
		_world.enterRoomByName(_world._startPlaceName, 0);
		_world.updateCamera(_world._mainCharacter, 0);
		_world._otherEntities = new EntitySet("OtherEntities", this);
		GameImage::loadPointerBitmap("cursor.bmp");
		GameImage::loadNamedImage(const_cast<char *>("cursor.bmp"));
		GameImage::loadNamedImage(const_cast<char *>("info.bmp"));
		_crtRandom.seed(kRoomRandomSeed);
		placeRandomObjects(_startTime);

		if (!_scriptEngine->resolvePendingScripts(&_world)) {
			_debugLog->showMessage("Error Post Compiling Scripts");

			return false;
		}

		_world.bindInterfaceSpans();
		_world.enterRoom(_world._currentRoom, 0);
		_world._mainCharacter->setPlace(_world._currentRoom);
		_world.runInitialScripts();
		_world.clearAnimSetEntityFlags();

		for (Character *character = static_cast<Character *>(_world._characters._first); character; character = static_cast<Character *>(character->_next)) {
			if (character->_entity) {
				character->_entity->playAnim(0, 1);
				character->_entity->getVector(&character->_startPosition, 0);
			}
		}

		_lucifer->stepSceneTimed(nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0);
		++_progressCounter;

		for (Room *room = static_cast<Room *>(_world._rooms._first); room; room = static_cast<Room *>(room->_next)) {
			for (Portal *portal = static_cast<Portal *>(room->_portals._first); portal; portal = static_cast<Portal *>(portal->_next)) {
				portal->_targetRoom = static_cast<Room *>(_world._rooms.find(portal->_targetRoomName));

				if (!portal->_targetRoom) {
					_debugLog->showMessage("Error in portal %s, can't find room %s", portal->_name, portal->_targetRoomName);
				}

				Portal *copy = new Portal(portal->_name);

				if (!copy) {
					_debugLog->showMessage("Error in portal %s", portal->_name);
				}

				*copy = *portal;

				if (portal->_targetRoom) {
					portal->_targetRoom->_incomingPortals.append(copy, nullptr);
				}
			}
		}

		if (_world._startPlaceShape) {
			_world._mainCharacter->placeAlongVector(_world._startPlaceShape);
		}

		_world._scene->runScript(" NoPickableMeshes ");
		_world._mainCharacter->_entity->getVector(&_topCameraPosition, 0);
		_gameFlagCleared = 0;
		_lucifer->setTimeScale(_gameTick->_ticksPerSecond);
		_world._scene->runScript(" SpecialClipFront 10.0 ");

		if (_loadState) {
			_loadState = 2;
		}

		logTimer("Tempo complessivo, dalla inizializzazione all'inizio rendering");
		_debugLog->logError("PBarStatus: %d", _progressCounter);
		_progressStop = 1;
		_world.prepareShadowMapping();
		_world.addPortalLightsToRoomSets();

		Graphics::FrameLimiter limiter(g_system, kFrameLimit, false);

		limiter.initialize();

		while (!_mainplaceChangePending) {
			_lucifer->pumpEvents();

			if (!_lucifer->pollInput(&_lastCharCode, &_lastKeyCode, &_mouseX, &_mouseY, &_mouseButtonLeft, &_mouseButtonRight) || _fatalExitRequested) {
				break;
			}

			pollNativeResize();
			limiter.startFrame();

			if (!_loopPauseOverride) {
				_gameTick->frame(&_world);
			}

			limiter.delayBeforeSwap();
		}

		Door::destroyDoorSet();
		_cutList->clear(&_world);
		_world._scene->destroy();
		_textContext->resetMacroState();
		memset(_keyInput->_keyState, 0, sizeof(_keyInput->_keyState));
	}

	writeConfig();
	_gameFinished = 1;
	shutdown();

	return true;
}

double ZeroComicoEngine::logTimer(const char *text) {
	_timerLogTime = wallClockSeconds();

	double elapsed = (double)(_timerLogTime - _configWriteTime);

	if (_timerLogEnabled) {
		_debugLog->logDebug("\ngTIMER: \"%s\"  in  %6.0f seconds.\n", text, elapsed);
	}

	return elapsed;
}

int ZeroComicoEngine::resetGlobals() {
	for (TextTable *table = static_cast<TextTable *>(_textTableList._first); table;) {
		TextTable *following = static_cast<TextTable *>(table->NamedNode::_next);

		table->freeLines();
		delete table;
		table = following;
	}

	_textTableList.clear();

	for (NamedNode *node = _scriptEngine->_pendingScriptList._first; node;) {
		NamedNode *following = node->_next;

		delete node;
		node = following;
	}

	_scriptEngine->_pendingScriptList.clear();
	_speech->clearSpeakers();
	_characterCombat->_hitPartCacheStarted = 0;
	_characterCombat->_hitPartsParticles1 = nullptr;
	_characterCombat->_hitPartsParticles2 = nullptr;
	_characterCombat->_hitSkizzoForce = nullptr;
	memset((void *)_interfaceSpan->_panelSpans, 0, sizeof(_interfaceSpan->_panelSpans));
	_interfaceSpan->_panelSpanCount = 0;
	memset((void *)_interfaceSpan->_iconSpans, 0, sizeof(_interfaceSpan->_iconSpans));
	_interfaceSpan->_iconSpanCount = 0;
	_toolPointerEntity = nullptr;

	return 0;
}

int ZeroComicoEngine::reset() {
	resetGlobals();
	_startTime = 0;
	_doorSequenceRunning = 0;
	_namedSaveRequested = 0;
	_inputRecordMode = 0;
	_attractIdleTicks = 0;
	_loopPauseOverride = 0;
	Common::strlcpy(_mainplaceName, "", sizeof(_mainplaceName));
	_allInRoot = 0;
	_skipSceneLoad = 0;
	_cameraModeLocked = 0;
	_toolMode = 0;
	_speechTracing = 0;
	_speechTracingOnlyCutScene = 1;
	_speechTestMode = 0;
	_speechEnumeration = 0;
	_portalsEnabled = 1;
	_topCameraHeight = 3.0f;
	_spotCameraHeight = metersToUnits(0.69999999f);
	_spotCameraDistance = metersToUnits(3.5f);
	_spotCameraSmoothing = 30.0f;
	_spotCameraPullback = metersToUnits(0.25f);
	_spotCameraRaise = metersToUnits(0.30000001f);
	memset(_scriptEngine->_normalThreads, 0, sizeof(_scriptEngine->_normalThreads));
	memset(_scriptEngine->_renderThreads, 0, sizeof(_scriptEngine->_renderThreads));
	memset(_scriptEngine->_triggerThreads, 0, sizeof(_scriptEngine->_triggerThreads));
	_textTableList = NamedList();
	_lucifer->_enabled3D = 1;
	_busyThisTick = 0;
	_cutRunningPrevTick = 0;
	_cutRunningThisTick = 0;
	_mpCode.clear();
	_interfaceDisabled = 0;
	_combatMusicDisabled = 0;
	_progressCounter = 0;
	_progressShown = 0;
	_progressTotal = 0;
	_progressStop = 0;
	_ifMenuIfaceVariable = 0;
	_ifEscVariable = 0;

	return 0;
}

int ZeroComicoEngine::clear() {
	if (_creditsTextTable) {
		delete _creditsTextTable;
		_creditsTextTable = nullptr;
	}

	for (NamedNode *node = _imageList._first; node;) {
		NamedNode *following = node->_next;
		GameImage *image = static_cast<GameImage *>(node);

		image->release();
		delete image;
		node = following;
	}

	_imageList.clear();
	_audioManager->destroyMusic();

	int result = reset();

	_audioManager->_classVolume[0] = (float)((double)_musicVolumeSetting * 4.0);
	_audioManager->_volumeDirtyToken = -1.0f;

	return result;
}

int ZeroComicoEngine::handleCameraKeys(World *gameWorld) {
	Character *player = gameWorld->_mainCharacter;
	int result = 0;

	if (!player->_interfaceObject || !player->_interfaceObject->_isOpen) {
		if (player->_state != 29 && (!gameWorld->_menuInterface || !gameWorld->_menuInterface->_isOpen) && !_cutRunningPrevTick) {
			if (!_cameraModeLocked && !_busyThisTick) {
				if ((_keyInput->_keyState[_keyInput->_actions[19]._scanCode] & 0x80) != 0) {
					result = gameWorld->updateCamera(player, 0);
				}

				if ((_keyInput->_keyState[_keyInput->_actions[20]._scanCode] & 0x80) != 0) {
					result = gameWorld->updateCamera(player, 1);
				}

				if ((_keyInput->_keyState[_keyInput->_actions[21]._scanCode] & 0x80) != 0) {
					gameWorld->_cameraChangedFlag = 1;

					return gameWorld->updateCamera(player, 2);
				}
			}
		}
	}

	return result;
}

void ZeroComicoEngine::placeRandomObjects(uint32 seed) {
	EntitySet *set = _world._scene->newEntitySet(1, "Rnd_*", "createdset", 0, 0);

	if (!set || !set->_liveCount) {
		return;
	}

	int32 liveCount = set->_liveCount;
	Entity **list = new Entity *[liveCount + 1];
	Entity **cursor = list;

	set->beginIterate(0, 0);

	do {
		*cursor = set->next();
	} while (*cursor++);

	cursor = list;
	_crtRandom.seed(seed);

	for (NamedNode *node = _world._mainCharacter->_objects._first; node; node = node->_next) {
		GameObject *object = static_cast<GameObject *>(node);

		if ((object->_flags & 0x20) != 0) {
			if (liveCount <= 0) {
				if (_verboseParsing) {
					_debugLog->logError("End sets of random positions");
				}

				break;
			}

			int index = _crtRandom.next() % liveCount;
			Entity *picked = cursor[index];

			cursor[index] = *cursor;
			++cursor;
			--liveCount;

			if (!picked->_animTable) {
				picked->_animTable = picked->buildAnimTable(nullptr, nullptr, 0);
			}

			Vec3 position;
			Vec3 pickedPosition;
			Matrix3 matrix;

			picked->getVector(&pickedPosition, 0);
			position = picked->_animTable->startPosition;
			matrix = picked->_animTable->startMatrix;
			object->_entity->setFlag(0x2000000, 1);
			object->_entity->setVector(&position, 0);
			object->_entity->setMatrix(3, &matrix);

			const char *roomName = picked->getName() + 7;
			Room *room = static_cast<Room *>(_world._rooms.find(roomName));

			if (room) {
				if (!room->_objectSet) {
					room->_objectSet = new EntitySet("Objects", this);
				}

				room->_objectSet->add(object->_entity);
			}
		}
	}

	delete[] list;
	delete set;
}

int ZeroComicoEngine::readConfig(const char *fileName, int fromMemory) {
	TextStream stream(_textContext);
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];

	if (fromMemory) {
		stream.openMemory(fileName, -1);
	} else if (!stream.openFile(fileName)) {
		return _debugLog->logError("e3d: Cant open config file!");
	}

	bool finished = false;

	while (!finished && stream.getToken(token) >= 0) {
		if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "GamePath:") == 0) {
			int32 result = stream.getToken(value);

			if (result < 0) {
				return _debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(_gamePath, value, sizeof(_gamePath));
		} else if (scumm_stricmp(token, "StartMainplace:") == 0) {
			int32 result = stream.getToken(value);

			if (result < 0) {
				return _debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(_mainplaceName, value, sizeof(_mainplaceName));
		} else if (scumm_stricmp(token, "ToolMode") == 0) {
			_toolMode = 1;
		} else if (scumm_stricmp(token, "SpeechTracing") == 0) {
			_speechTracing = 1;
			_speechTracingOnlyCutScene = 0;
		} else if (scumm_stricmp(token, "SpeechTracingOnlyCutScene") == 0) {
			_speechTracing = 1;
			_speechTracingOnlyCutScene = 1;
		} else if (scumm_stricmp(token, "SpeechTestMode") == 0) {
			_speechTestMode = 1;
		} else if (scumm_stricmp(token, "SpeechEnumeration") == 0) {
			_speechEnumeration = 1;
		} else if (scumm_stricmp(token, "AllInRoot") == 0) {
			_allInRoot = 1;
		} else if (scumm_stricmp(token, "Skip_scn_load") == 0) {
			_skipSceneLoad = 1;
		} else if (scumm_stricmp(token, "GlobalScaling:") == 0) {
			stream.readFloat(&_globalScaling, 0);
			_globalScalingInverse = 1.0f / _globalScaling;
			_spotCameraHeight = metersToUnits(0.69999999f);
			_spotCameraDistance = metersToUnits(3.5f);
			_spotCameraSmoothing = 30.0f;
			_spotCameraPullback = metersToUnits(0.25f);
			_spotCameraRaise = metersToUnits(0.30000001f);
		} else if (scumm_stricmp(token, "Audio:") == 0) {
			stream.readInt(&_audioEnabled, 0);
		} else if (scumm_stricmp(token, "AudioDevice:") == 0) {
			stream.readInt(&_audioDeviceIndex, 0);
		} else if (scumm_stricmp(token, "AudioQuality:") == 0) {
			stream.readInt(&_audioQuality, 0);
		} else if (scumm_stricmp(token, "VideoDevice:") == 0) {
			stream.readInt(&_videoDeviceIndex, 0);
		} else if (scumm_stricmp(token, "VideoResolution:") == 0) {
			stream.readInt(&_videoResolutionIndex, 0);
		} else if (scumm_stricmp(token, "ShadowsType:") == 0) {
			stream.readInt(&_shadowsType, 0);
		} else if (scumm_stricmp(token, "ShadowsQuality:") == 0) {
			stream.readInt(&_shadowsQuality, 0);
		} else if (scumm_stricmp(token, "MusicVolume:") == 0) {
			stream.readInt(&_musicVolumeSetting, 0);
		} else if (scumm_stricmp(token, "Console:") == 0) {
			stream.readInt(&_consoleEnabled, 0);
		} else if (scumm_stricmp(token, "AviFromCD:") == 0) {
			stream.readInt(&_aviFromCd, 0);
		}
	}

	stream.close();

	return 1;
}

int ZeroComicoEngine::writeConfig() {
	ConfMan.setInt("audio_quality", _audioQuality);
	ConfMan.setInt("resolution", _resolutionSelection);
	ConfMan.setInt("shadows_type", _shadowsType);
	ConfMan.setInt("shadows_quality", _shadowsQuality);
	ConfMan.setInt("music_volume", _musicVolumeSetting);
	ConfMan.flushToDisk();

	return 1;
}

void ZeroComicoEngine::fatalExit() {
	_fatalExitRequested = 1;
	_gameFinished = 1;
	ConfMan.setBool("confirm_exit", false, Common::ConfigManager::kTransientDomain);
	quitGame();
}

void ZeroComicoEngine::setStatusMessage(const char *text) {
	Common::strlcpy(_statusMessage, text, sizeof(_statusMessage));
	_statusMessageFrames = kStatusMessageFrames;
}

int ZeroComicoEngine::initEngine() {
	memset(_keyInput->_keyState, 0, sizeof(_keyInput->_keyState));
	_debugLog->setDebugEnabled(_debugLogFlags);
	_debugLog->setErrorEnabled(_debugLogFlags);
	_debugLog->setWarningEnabled(_debugLogFlags);
	_lucifer->setQuitCallback(ZeroComicoEngine::requestQuit);

	if (!_lucifer->openDisplay(0, _startWidth, _startHeight, -1)) {
		return 0;
	}

	if (_nativeResolution) {
		_e3d->startWindowTracking(g_system->getWidth(), g_system->getHeight());
	}

	_overlayFontSmall = _textOverlay->createFont("times", 6.0f);
	_overlayFontLarge = _textOverlay->createFont("times", 10.0f);

	return 1;
}

int ZeroComicoEngine::initAudioAndMovie() {
	if (_audioEnabled && _audioDeviceIndex >= 0 && !_audioDisabled) {
		_audioSystemOpen = _audioManager->initSystem(_audioDeviceIndex, _audioQuality) != 0;
	}

	return 1;
}

void ZeroComicoEngine::shutdown() {
	ZeroComicoEngine *engine = g_engine;

	if (engine->_shutdownStarted) {
		return;
	}

	engine->_shutdownStarted = 1;
	engine->resetGlobals();
	Door::destroyDoorSet();
	engine->_cutList->clear(&engine->_world);

	if (engine->_world._scene) {
		engine->_world._scene->destroy();
	}

	engine->_textContext->resetMacroState();
	engine->_world.clear();

	if (engine->_currentFilm) {
		Film::close(engine->_currentFilm);
		engine->_currentFilm = nullptr;
	}

	for (NamedNode *node = engine->_imageList._first; node; node = node->_next) {
		static_cast<GameImage *>(node)->release();
	}

	if (engine->_display->_captureSurface) {
		engine->_display->_captureSurface->free();
		delete engine->_display->_captureSurface;
		engine->_display->_captureSurface = nullptr;
	}

	if (engine->_audioSystemOpen) {
		engine->_audioManager->destroyMusic();
	}

	engine->_audioManager->closeSystem();

	if (!engine->shouldQuit()) {
		ConfMan.setBool("confirm_exit", false, Common::ConfigManager::kTransientDomain);
		engine->quitGame();
	}
}

void ZeroComicoEngine::requestQuit() {
	if (!g_engine->shouldQuit()) {
		g_engine->quitGame();
	}
}

void ZeroComicoEngine::faultHandler() {
	g_engine->_debugLog->logDebug("osi: UserMain Fault Handler");
	g_engine->_debugLog->logDebug("osi: UserMain end&exit(1)");
	error("Zero Comico stopped after a fatal error");
}

KeyAction::KeyAction() {
	memset(_name, 0, sizeof(_name));
	memset(_alias, 0, sizeof(_alias));
	_scanCode = 0;
	_wasDown = 0;
}

KeyInput::KeyInput(ZeroComicoEngine *owner) {
	_engine = owner;
	memset(_keyState, 0, sizeof(_keyState));
	memset(_keyEdgeTable, 0, sizeof(_keyEdgeTable));
	memset(_attractKeyState, 0, sizeof(_attractKeyState));
	_lastKeyCode = 0;
	_skipKeyWasDown = 0;
	_snapshotKeyWasDown = 0;
	_pauseKeyWasDown = 0;
	_gamePaused = 0;
	_interfaceKeyWasDown = 0;
	_recordKeyF10WasDown = 0;
	_recordKeyF7WasDown = 0;
	_consoleEnterWasDown = 0;
	_consoleActive = 0;
	_consoleTabWasDown = 0;
	_consoleInsertKeyWasDown = 0;
	_consoleOverwriteMode = 0;
	memset(_inputRecordHeader, 0, sizeof(_inputRecordHeader));
	memset(_inputRecordBuffer, 0, sizeof(_inputRecordBuffer));
	_inputRecordSize = 0;
	_inputRecordReadPos = 0;
	_inputRecordFileOffset = 0;
	_inputRecordLength = 0;
	_edgeTableDirty = 1;
	constructActions();
}

void KeyInput::initActionTable() {
	setAction(0, "Examine", 57, "SPACE");
	setAction(1, "Do", 28, "OPERATE");
	setAction(33, "Abort", 1, "ABORT");
	setAction(35, "Help", 35, "HELP");
	setAction(36, "Skip", 211, "SKIP");
	setAction(37, "Yes", 31, "YES");
	setAction(38, "No", 49, "NO");
	setAction(2, "Camera Up", 201, nullptr);
	setAction(3, "Camera Down", 209, nullptr);
	setAction(4, "Camera Reset", 207, nullptr);
	setAction(5, "Turn left", 203, "LEFT");
	setAction(6, "Turn right", 205, "RIGHT");
	setAction(7, "Strafe left", 79, "SLEFT");
	setAction(8, "Strafe right", 80, "SRIGHT");
	setAction(9, "Additional strafe left", 75, nullptr);
	setAction(10, "Additional strafe right", 76, nullptr);
	setAction(11, "Walk", 200, "UP");
	setAction(12, "Backstep", 208, "DOWN");
	setAction(13, "Run", 42, "RUN");
	setAction(14, "Other run key", 54, nullptr);
	setAction(15, "Jump", 29, nullptr);
	setAction(17, "ShowHide inventory", 23, "INVETORY");
	setAction(34, "ShowHide Interface", 1, "MENU");
	setAction(19, "Placed camera", 2, nullptr);
	setAction(20, "Subjective camera", 3, nullptr);
	setAction(21, "Spot camera", 4, nullptr);
	setAction(18, "Special", 32, nullptr);
	setAction(22, "Attacco alto", 200, nullptr);
	setAction(23, "Attacco medio", 205, nullptr);
	setAction(24, "Attacco basso", 208, nullptr);
	setAction(25, "Parata", 203, nullptr);
	setAction(31, "Salta indietro", 29, nullptr);
	setAction(32, "Combattimento", 157, nullptr);
	setAction(27, "Turn left in combat state", 203, nullptr);
	setAction(26, "Turn right in combat state", 205, nullptr);
	setAction(28, "One step front in combat state", 200, nullptr);
	setAction(29, "One step back in combat state", 208, nullptr);
	setAction(30, "One step back in combat state", 54, nullptr);
	setAction(39, "Up key", 200, nullptr);
	setAction(40, "Down key", 208, nullptr);
}

int KeyInput::anyKeyDown(uint8 *buffer) {
	int sum = 0;

	for (int i = 0; i < 64; ++i) {
		sum += (int)(READ_LE_UINT32(buffer + 4 * i) & 0x80808080);
	}

	return sum;
}

int KeyInput::readKeys(uint8 *buffer, int mode) {
	Common::SaveFileManager *saves = g_system->getSavefileManager();

	switch (mode) {
	case 0:
		return _engine->_lucifer->readKeyboard(buffer);

	case 4:
	case 6: {
		if (mode == 4) {
			_inputRecordFileOffset = 0;
		}

		_inputRecordReadPos = 0;

		Common::InSaveFile *file = saves->openForLoading(_engine->_moveRecFileName);

		if (!file) {
			_engine->_debugLog->logError("Can't open file to load keyboard status");

			return 0;
		}

		int32 fileSize = file->size();

		if (fileSize > _inputRecordFileOffset) {
			char characterName[32];
			char roomName[32];
			char mainPlaceName[32];
			Vec3 position;
			Matrix3 matrix;

			file->seek(_inputRecordFileOffset);
			file->read(characterName, 32);

			Character *character = static_cast<Character *>(_engine->_world._characters.find(characterName));

			file->read(mainPlaceName, 32);
			file->read(roomName, 32);
			character->_room = static_cast<Room *>(_engine->_world._rooms.find(roomName));
			character->setPlace(character->_room);
			_engine->_world.enterRoom(character->_room, 0);
			_engine->_world._scene->setCamera(_engine->_world._currentRoom->_cameraEntity);
			file->read(&position, 12);
			file->read(&matrix, 36);
			character->_entity->setVector(&position, 0);
			character->_position = position;
			character->_entity->setMatrix(3, &matrix);
			_inputRecordSize = 0;
			_inputRecordLength = (int32)file->readUint32LE();

			if (_inputRecordLength < 0 || _inputRecordLength >= (int32)sizeof(_inputRecordBuffer)) {
				warning("KeyInput::readKeys(): record length %d does not fit", _inputRecordLength);
				_inputRecordLength = 0;
			}

			file->read(_inputRecordBuffer, _inputRecordLength);
			_inputRecordBuffer[_inputRecordLength] = (char)-1;
			_inputRecordFileOffset = (int32)file->pos();
		} else {
			_engine->_inputRecordMode = 0;
			_inputRecordSize = 0;
			_inputRecordFileOffset = 0;
		}

		delete file;

		return 1;
	}

	case 1: {
		_engine->_lucifer->readKeyboard(buffer);

		int pressed = 0;

		++_inputRecordSize;

		for (int i = 0; i < 256; ++i) {
			if ((i < 63 || i > 70) && (_keyState[i] & 0x80) != 0) {
				if (_inputRecordSize >= (int32)sizeof(_inputRecordBuffer) - 1) {
					warning("KeyInput::readKeys(): the input record buffer is full");
					break;
				}

				++pressed;
				_inputRecordBuffer[_inputRecordSize++] = (char)i;
			}
		}

		_inputRecordBuffer[_inputRecordSize - pressed - 1] = (char)pressed;

		return 1;
	}

	case 2: {
		uint8 count = (uint8)_inputRecordBuffer[_inputRecordReadPos++];

		if (count == 255) {
			_engine->_inputRecordMode = 0;

			return 1;
		}

		_engine->_lucifer->readKeyboard(buffer);

		for (int j = 0; j < 256; ++j) {
			if (j < 63 || j > 70) {
				buffer[j] = 0;
			}
		}

		for (int j = 0; j < count; ++j) {
			buffer[(uint8)_inputRecordBuffer[_inputRecordReadPos++]] = 0x80;
		}

		return 1;
	}

	case 3: {
		Common::Array<byte> previous;

		if (_inputRecordHeader[0] == 5) {
			Common::InSaveFile *existing = saves->openForLoading(_engine->_moveRecFileName);

			if (existing) {
				previous.resize(existing->size());
				existing->read(previous.data(), previous.size());
				delete existing;
			}
		}

		Common::OutSaveFile *file = saves->openForSaving(_engine->_moveRecFileName, false);

		if (!file) {
			_engine->_debugLog->logError("Can't open file to save keyboard status");

			return 0;
		}

		if (!previous.empty()) {
			file->write(previous.data(), previous.size());
		}

		file->write(&_inputRecordHeader[1], 0x90);
		file->writeUint32LE((uint32)_inputRecordSize);
		file->write(_inputRecordBuffer, _inputRecordSize);
		file->finalize();
		delete file;
		_engine->_inputRecordMode = 0;

		return 1;
	}

	case 5:
	case 7: {
		Vec3 position;
		Matrix3 matrix;
		Character *character = static_cast<Character *>(_engine->_world._characters.find(_engine->_moveRecCharacterName));

		character->_entity->getVector(&position, 0);
		character->_entity->getMatrix(&matrix);
		_inputRecordHeader[0] = (char)mode;

		int offset = 1;

		memcpy(&_inputRecordHeader[1], character->_name, 32);
		offset += 32;
		memcpy(&_inputRecordHeader[offset], _engine->_world._mainPlaceName, 32);
		offset += 32;
		memcpy(&_inputRecordHeader[offset], character->_room->_name, 32);
		offset += 32;
		memcpy(&_inputRecordHeader[offset], &position, 12);
		memcpy(&_inputRecordHeader[offset + 12], &matrix, 36);
		_inputRecordSize = 0;

		return 1;
	}

	default:
		return 0;
	}
}

void KeyInput::constructActions() {
	for (int i = 0; i < 41; i++) {
		_actions[i] = KeyAction();
	}
}

char *KeyInput::setAction(int index, const char *name, uint8 scanCode, const char *alias) {
	_actions[index]._scanCode = scanCode;
	Common::strlcpy(_actions[index]._name, name, sizeof(_actions[index]._name));

	if (!alias) {
		alias = name;
	}

	Common::strlcpy(_actions[index]._alias, alias, sizeof(_actions[index]._alias));

	return _actions[index]._alias;
}

void KeyInput::drawRecordPlaybackStatus() {
	if (_engine->_inputRecordMode) {
		if (_engine->_inputRecordMode == 1) {
			_engine->_textOverlay->drawText(0.0f, 50.0f, 0xFF0000, "RECORDING");
		}

		if (_engine->_inputRecordMode == 2) {
			_engine->_textOverlay->drawText(0.0f, 50.0f, 0xFF0000, "PLAYBACK");
		}
	}
}

int KeyInput::updateKeyEdge(uint8 key) {
	if (_edgeTableDirty) {
		memset(_keyEdgeTable, 0, sizeof(_keyEdgeTable));
		_edgeTableDirty = 0;
	}

	if (_keyEdgeTable[key] && (_keyState[key] & 0x80) != 0) {
		_keyState[key] = 0;
	} else {
		_keyEdgeTable[key] = 1;

		if ((_keyState[key] & 0x80) == 0) {
			_keyEdgeTable[key] = 0;
		}
	}

	return key;
}

int KeyInput::findAction(const char *name) {
	for (int i = 0; i < 41; ++i) {
		if (scumm_stricmp(name, _actions[i]._alias) == 0 || scumm_stricmp(name, _actions[i]._name) == 0) {
			return i;
		}
	}

	return -1;
}

int KeyInput::endFrame() {
	Character *player = _engine->_world._mainCharacter;

	if (!player->_timerHook) {
		return 0;
	}

	if ((uint32)_engine->_display->_frameCount <= (uint32)player->_timerHook) {
		GameImage::drawNamedImage(const_cast<char *>("work.bmp"));
	} else {
		player->_timerHook = 0;
	}

	memset(_keyState, 0, sizeof(_keyState));

	return 1;
}

FrameTiming::FrameTiming(ZeroComicoEngine *owner) {
	_engine = owner;
	_frameDelta = 0.0;
	_timeFrozenFlag = 0;
	_cpuFrequency = 0.0;
	_lastTimeStamp = -1.0;
	_lastFrameSeconds = 1.0;
	_targetRate = 70.0;
	_ticksPerFrame = 1000000.0;
}

double FrameTiming::readTimeStamp() {
	return (double)g_system->getMillis();
}

double FrameTiming::calibrateCpuFrequency() {
	_cpuFrequency = 1000.0;
	_engine->_debugLog->logDebug("CPU Freq: %f mhz", _cpuFrequency * 0.000001);

	return _cpuFrequency;
}

double FrameTiming::getFramesPerSecond() {
	if (_lastFrameSeconds == 0.0) {
		warning("FrameTiming::getFramesPerSecond(): the last frame time is zero");

		return 0.0;
	}

	return 1.0 / _lastFrameSeconds;
}

void FrameTiming::setTargetRate(double rate) {
	_targetRate = rate;

	if (rate <= 1.0) {
		_ticksPerFrame = 0.0;
	} else {
		_ticksPerFrame = _cpuFrequency / rate;
	}

	_lastTimeStamp = -1.0;
}

double FrameTiming::getFrameDelta() {
	double stamp = readTimeStamp();
	double result;

	if (_lastTimeStamp < 0.0 || _ticksPerFrame == 0.0) {
		_lastFrameSeconds = 1.0;
		result = 1.0;
		_lastTimeStamp = stamp;
	} else {
		double elapsed = stamp - _lastTimeStamp;

		_lastFrameSeconds = elapsed / _cpuFrequency;
		result = elapsed / _ticksPerFrame;
		_lastTimeStamp = stamp;
	}

	return result;
}

DebugLog::DebugLog(ZeroComicoEngine *owner) {
	_engine = owner;
	_debugEnabled = 0;
	_warningEnabled = 0;
	_errorEnabled = 0;
	_debugLogFlags = 0;
	_fatalErrorOccurred = 0;
	_fatalErrorCallback = nullptr;
	_fatalExitHandler = defaultFatalHandler;
	_logFormatBuffer[0] = 0;
	_logMessageBuffer[0] = 0;
	_logFileLine[0] = 0;
	_fatalErrorText[0] = 0;
	_fatalErrorFullText[0] = 0;
}

int DebugLog::parseErrorCode(int32 tokenResult) {
	double converted = (double)(float)tokenResult;
	uint64 bits;

	memcpy(&bits, &converted, sizeof(bits));

	return (int)(uint32)bits;
}

void DebugLog::copyBounded(char *destination, uint32 size, const char *source, const char *what) {
	if (strlen(source) >= size) {
		warning("%s '%s' does not fit in %u bytes", what, source, size);
	}

	Common::strlcpy(destination, source, size);
}

void DebugLog::drawFrameOverlay() {
	_engine->_keyInput->drawRecordPlaybackStatus();

	if ((_engine->_keyInput->_keyState[54] & 0x80) != 0 && (_engine->_keyInput->_keyState[42] & 0x80) != 0 && (_engine->_keyInput->_keyState[19] & 0x80) != 0 && _engine->_world._mainCharacter) {
		if (_engine->_world._mainCharacter->_room) {
			_engine->_textOverlay->drawText(0.0f, 40.0f, 16776963, "Current Room: %s", _engine->_world._mainCharacter->_room->_name);
		}
	}
}

int DebugLog::appendToFile(const char *fileName, const char *text) {
	if (scumm_stricmp(fileName, "debug.txt") == 0) {
		debug("%s", text);
	} else {
		warning("%s", text);
	}

	return 0;
}

int DebugLog::removeOldLogs() {
	return 0;
}

void *DebugLog::appendLine(const char *fileName, const char *text) {
	appendToFile(fileName, text);

	return nullptr;
}

int DebugLog::logError(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(_logFormatBuffer, text.c_str(), kBufferSize);

	if (_errorEnabled) {
		snprintf(_logMessageBuffer, kBufferSize, "%s", _logFormatBuffer);
		appendLine("error.txt", _logMessageBuffer);
	}

	return 0;
}

int DebugLog::logWarning(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(_logFormatBuffer, text.c_str(), kBufferSize);

	if (_warningEnabled) {
		snprintf(_logFileLine, kBufferSize, "%s", _logFormatBuffer);
		appendLine("warning.txt", _logFileLine);
	}

	return 0;
}

int DebugLog::logDebug(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(_logFormatBuffer, text.c_str(), kBufferSize);

	if (_debugEnabled) {
		snprintf(_logFileLine, kBufferSize, "%s", _logFormatBuffer);
		appendLine("debug.txt", _logFileLine);
	}

	return 0;
}

int DebugLog::setDebugEnabled(int enabled) {
	_debugEnabled = enabled;

	if (enabled) {
		return logDebug("FIRST DEBUG LINE! %s // %s ................", "Sep 28 2001", "11:05:55");
	}

	return enabled;
}

int DebugLog::setErrorEnabled(int enabled) {
	_errorEnabled = enabled;

	if (enabled) {
		return logError("FIRST ERROR LINE! %s // %s ................", "Sep 28 2001", "11:05:55");
	}

	return enabled;
}

int DebugLog::setWarningEnabled(int enabled) {
	_warningEnabled = enabled;

	if (enabled) {
		return logWarning("FIRST WARNING LINE! %s // %s ................", "Sep 28 2001", "11:05:55");
	}

	return enabled;
}

void DebugLog::defaultFatalHandler() {
	g_engine->_debugLog->logError("osi: Default Error Handler");
	error("Zero Comico stopped after a fatal error");
}

void *DebugLog::fatalError(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(_logFormatBuffer, text.c_str(), kBufferSize);
	snprintf(_fatalErrorText, kBufferSize, "FatalError: %s", _logFormatBuffer);
	logDebug("osi:FatalError: Call to ShutDown Callback!");
	snprintf(_fatalErrorFullText, sizeof(_fatalErrorFullText), "%s, %s, %s", _fatalErrorText, _logMessageBuffer, _logFileLine);
	_fatalErrorOccurred = 1;
	GUIErrorMessage(Common::U32String(_fatalErrorFullText));

	if (_fatalErrorCallback) {
		_fatalErrorCallback();
	}

	if (_fatalExitHandler) {
		_fatalExitHandler();
	}

	return nullptr;
}

int DebugLog::showMessage(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(_logFormatBuffer, text.c_str(), kBufferSize);
	snprintf(_logMessageBuffer, kBufferSize, "E3D: %s", _logFormatBuffer);
	GUIErrorMessage(Common::U32String(_logMessageBuffer));
	logWarning("ShowMessage: %s", _logMessageBuffer);

	return 0;
}

} // End of namespace ZeroComico
