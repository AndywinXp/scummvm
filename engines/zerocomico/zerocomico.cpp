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
#include "common/system.h"
#include "common/textconsole.h"
#include "common/ustr.h"
#include "gui/error.h"

#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/hw_device.h"
#include "zerocomico/jfx_stream.h"
#include "zerocomico/savegame.h"
#include "zerocomico/sound_driver.h"

namespace ZeroComico {

namespace {

const char *const kExeName = "Zero Comico.exe";
const int kGameDirDepth = 5;
const int kProgressBarPeriod = 400;
const float kProgressBarImageWidth = 800.0f;
const int kProgressBarImageHeight = 22;
const float kProgressBarTopRatio = 0.96329999f;
const int kMainplaceCount = 6;
const int kControlMain = 0;
const int kControlSecondary = 1;
const uint32 kRoomRandomSeed = 123456;
const uint kFrameLimit = 60;
const int kResolutionDefault = 1;
const int kResolutionNative = 3;
const int32 kNativeMinWidth = 640;
const int32 kNativeMinHeight = 480;
const uint32 kNativeResizeDelay = 150;

const char *const mainplaceNames[] = { "Mp0", "Mp1", "Mp2", "Mp3", "Mp4", "Mp5", nullptr };
const char *const loadListSceneRoomChar[] = { "scene", "room", "char", nullptr };
const char *const loadListEventsCamera[] = { "events.gsc", "camera.gsc", nullptr };
const char *const loadListDialogPuzzle[] = { "dialog", "puzzle", nullptr };

struct Resolution {
	int32 width;
	int32 height;
};

const Resolution kResolutions[] = { { 640, 480 }, { 800, 600 }, { 1024, 768 } };

int32 wallClockSeconds() {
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

} // End of anonymous namespace

ZeroComicoEngine *g_engine;

ZeroComicoEngine::ZeroComicoEngine(OSystem *syst, const ADGameDescription *gameDesc) : Engine(syst),
	_gameDescription(gameDesc), _randomSource("ZeroComico") {
	g_engine = this;
	_e3d = nullptr;
	_hwFactory = nullptr;
	_progressBarDeadline = 0;
	_progressBarRunning = false;
	lastCharCode = 0;
	lastKeyCode = 0;
	currentFilm = nullptr;
	_startWidth = 0;
	_startHeight = 0;
	_nativeResolution = false;
	mainplaceSelection = 0;
	resolutionSelection = 0;
	audioDisabled = 0;
	gameStartFlag = 0;
	gameFlagCleared = 0;
	gameFinished = 0;
	shutdownStarted = 0;
	audioSystemOpen = 0;
	debugLogFlags = 0;
	toolPointerEntity = nullptr;
	overlayFontSmall = nullptr;
	overlayFontLarge = nullptr;
	vec3TextBuffer[0] = 0;
	unk0 = 0;
	creditsTextTable = nullptr;
	creditsLine[0] = 0;
	creditsLineIndex = 0;
	creditsHold = 0;
	creditsFrameCount = 0;
	secondConsoleActive = 0;
	ifMenuIfaceVariable = nullptr;
	ifEscVariable = nullptr;
	moveRecFileName[0] = 0;
	moveRecCharacterName[0] = 0;
	memset(unk2ADC, 0, sizeof(unk2ADC));
	unk2CF8 = 0;
	startTime = 0;
	inputRecordMode = 0;
	memset(unk2D04, 0, sizeof(unk2D04));
	toolMode = 0;
	speechTracing = 0;
	speechTracingOnlyCutScene = 0;
	speechTestMode = 0;
	speechEnumeration = 0;
	skipPressed = 0;
	mouseX = 0;
	mouseY = 0;
	mouseButtonA = 0;
	mouseButtonB = 0;
	attractIdleTicks = 0;
	loopPauseOverride = 0;
	unk2D40 = 0;
	unk2D44 = 0;
	unk2D48 = 0;
	unk2D4C = 0;
	doorSequenceRunning = 0;
	unk2D54 = 0;
	memset(unk2D58, 0, sizeof(unk2D58));
	gamePath[0] = 0;
	mainplaceName[0] = 0;
	startDirectory[0] = 0;
	allInRoot = 0;
	mainplaceChangePending = 0;
	pendingMainplaceName[0] = 0;
	skipSceneLoad = 0;
	cameraModeLocked = 0;
	unk3D7C = 0;
	topCameraHeight = 0.0f;
	unk3D90 = 0;
	portalsEnabled = 0;
	memset(unk3D98, 0, sizeof(unk3D98));
	spotCameraHeight = 0.0f;
	spotCameraDistance = 0.0f;
	spotCameraArg2 = 0.0f;
	spotCameraArg5 = 0.0f;
	spotCameraArg4 = 0.0f;
	unk3DBC = 0;
	unk3DC0 = 0;
	busyThisTick = 0;
	scriptExtension[0] = 0;
	unk3DF0 = 0;
	nextMpCodeText[0] = 0;
	interfaceDisabled = 0;
	statusMessage[0] = 0;
	statusMessageFrames = 0;
	progressCounter = 0;
	progressTotal = 0;
	progressShown = 0;
	progressStop = 0;
	combatMusicDisabled = 0;
	configWriteTime = 0;
	timerLogEnabled = 0;
	timerLogTime = 0;
	verboseParsing = 0;
	fixCameraEnabled = 0;
	ticksPerSecond = 0.0f;
	memset(lastWallEdge, 0, sizeof(lastWallEdge));
	lookAtDefaultForward = Vec3(0.0f, 0.0f, -100.0f);
	lookAtDefaultEyeOffset = Vec3(0.0f, 100.0f, 0.0f);
	globalScaling = 0.0f;
	globalScalingInverse = 0.0f;

	createServices();

	skipPressed = 0;
	globalScaling = 0.55000001f;
	globalScalingInverse = 1.0f / globalScaling;
	world.clear();
	mainplaceChangePending = 0;
	pendingMainplaceName[0] = 0;
	fatalExitRequested = 0;
	Common::strlcpy(nextMpCodeText, "", sizeof(nextMpCodeText));
	loadState = 0;
	Common::strlcpy(pendingSaveFileName, "", sizeof(pendingSaveFileName));
	reset();
	loadSlotRequested = 0;
	saveSlotRequested = 0;
	saveSlotIndex = 0;
	combatMusicActive = 0;
	memset(unk47CC, 0, sizeof(unk47CC));
	cutRunningPrevTick = 0;
	cutRunningThisTick = 0;
	audioEnabled = 1;
	audioDeviceIndex = 0;
	audioQuality = 0;
	videoDeviceIndex = 0;
	videoResolutionIndex = -1;
	shadowsType = 1;
	antialiasSetting = 0;
	shadowsQuality = 1;
	consoleEnabled = 0;
	aviFromCd = 1;
	musicVolumeSetting = 25;
	runningCut = 0;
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
	lucifer = new Lucifer(this);
	scriptEngine = new ScriptEngine(this);
	keyInput = new KeyInput(this);
	frameTiming = new FrameTiming(this);
	debugLog = new DebugLog(this);
	gameTick = new GameTick(this);
	gameTick->ticksPerSecond = 70.0f;
	cutList = new CutList();
	speech = new Speech(this);
	interfaceSpan = new InterfaceSpan(this);
	textOverlay = new TextOverlay(this);
	textOverlay->logLineSeconds = 0.8f;
	saveGame = new SaveGame(this);
	saveManager = new SaveManager(this);
	characterCombat = new CharacterCombat(this);
	cameraSystem = new CameraSystem(this);
	display = new Display(this);
	textContext = new TextStreamContext(this);
	soundDriver = new SoundDriver();
	audioManager = new AudioManager();
	audioManager->engine = this;
	audioManager->driver = soundDriver;
}

void ZeroComicoEngine::destroyServices() {
	delete audioManager;
	audioManager = nullptr;
	delete soundDriver;
	soundDriver = nullptr;
	delete textContext;
	textContext = nullptr;
	delete display;
	display = nullptr;
	delete cameraSystem;
	cameraSystem = nullptr;
	delete characterCombat;
	characterCombat = nullptr;
	delete saveManager;
	saveManager = nullptr;
	delete saveGame;
	saveGame = nullptr;
	delete textOverlay;
	textOverlay = nullptr;
	delete interfaceSpan;
	interfaceSpan = nullptr;
	delete speech;
	speech = nullptr;
	delete cutList;
	cutList = nullptr;
	delete gameTick;
	gameTick = nullptr;
	delete debugLog;
	debugLog = nullptr;
	delete frameTiming;
	frameTiming = nullptr;
	delete keyInput;
	keyInput = nullptr;
	delete scriptEngine;
	scriptEngine = nullptr;
	delete lucifer;
	lucifer = nullptr;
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
		resolutionSelection = ConfMan.getInt("resolution");
	} else {
		resolutionSelection = kResolutionDefault;
	}

	if (resolutionSelection < 0 || resolutionSelection > kResolutionNative) {
		warning("ZeroComicoEngine::readLauncherOptions(): resolution %d is out of range", resolutionSelection);
		resolutionSelection = kResolutionDefault;
	}

	if (ConfMan.hasKey("audio_quality")) {
		audioQuality = ConfMan.getInt("audio_quality");
	}

	if (audioQuality < 0 || audioQuality > 2) {
		warning("ZeroComicoEngine::readLauncherOptions(): audio quality %d is out of range", audioQuality);
		audioQuality = 0;
	}

	if (ConfMan.hasKey("audio_enabled")) {
		audioDisabled = ConfMan.getBool("audio_enabled") ? 0 : 1;
	}

	if (ConfMan.hasKey("shadows_type")) {
		shadowsType = ConfMan.getInt("shadows_type");
	}

	if (ConfMan.hasKey("shadows_quality")) {
		shadowsQuality = ConfMan.getInt("shadows_quality");
	}

	if (ConfMan.hasKey("music_volume")) {
		musicVolumeSetting = ConfMan.getInt("music_volume");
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

	if (lucifer && lucifer->api && !lucifer->api->paths.currentDirectory.empty() && !path.empty() && path[0] != '/') {
		Common::String directory(lucifer->api->paths.currentDirectory);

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

	int fixedResolution = resolutionSelection;

	if (resolutionSelection == kResolutionNative) {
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
	_e3d->displayFramework.hwDeviceFactory = _hwFactory;
	lucifer->api = _e3d;
	_startWidth = width;
	_startHeight = height;

	setDebugger(new Console());

	int saveSlot = ConfMan.getInt("save_slot");

	if (saveSlot != -1) {
		(void)loadGameState(saveSlot);
	}

	debugLog->fatalExitHandler = faultHandler;
	lucifer->loadEngine();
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
	if (busyThisTick) {
		if (msg) {
			*msg = Common::U32String("Can't save now!");
		}

		return false;
	}

	return saveManager->isStateStable();
}

bool ZeroComicoEngine::canLoadGameStateCurrently(Common::U32String *msg) {
	return saveManager->isStateStable();
}

Common::Error ZeroComicoEngine::saveGameState(int slot, const Common::String &desc, bool isAutosave) {
	if (slot < 0 || slot >= SaveGame::kSlotCount) {
		return Common::kWritingFailed;
	}

	if (!saveGame->save(getSaveStateName(slot).c_str())) {
		return Common::kWritingFailed;
	}

	saveGame->saveScreenSnapshot(slot);

	return Common::kNoError;
}

Common::Error ZeroComicoEngine::loadGameState(int slot) {
	if (!saveManager->requestLoad(slot)) {
		return Common::kReadingFailed;
	}

	return Common::kNoError;
}

float ZeroComicoEngine::metersToUnits(float meters) {
	return meters * 100.0f * globalScalingInverse;
}

float ZeroComicoEngine::frand() {
	return (float)crtRandom.nextScaled(0.00003051944088384301);
}

void ZeroComicoEngine::initTicksPerSecond() {
	ticksPerSecond = gameTick->ticksPerSecond;
}

void ZeroComicoEngine::runGame() {
	textOverlay->logLineSeconds = 2.5f;
	Common::strlcpy(gamePath, "/", sizeof(gamePath));
	Common::strlcpy(startDirectory, lucifer->api->paths.getCurrentDirectory(), sizeof(startDirectory));
	startTime = wallClockSeconds();
	keyInput->initActionTable();
	readConfig("Config.gsc", 0);
	readLauncherOptions();

	for (int i = 0; mainplaceNames[i]; ++i) {
		if (scumm_stricmp(mainplaceName, mainplaceNames[i]) == 0) {
			mainplaceSelection = i;
		}
	}

	if (ConfMan.hasKey("chapter")) {
		mainplaceSelection = ConfMan.getInt("chapter");

		if (mainplaceSelection < 0 || mainplaceSelection >= kMainplaceCount) {
			warning("ZeroComicoEngine::runGame(): chapter %d is out of range", mainplaceSelection);
			mainplaceSelection = 0;
		}
	}

	if (!initEngine()) {
		lucifer->closeDisplay();
		debugLog->fatalError("Error initializing the Game Engine");
	}

	writeConfig();
	configWriteTime = wallClockSeconds();
	Common::strlcpy(scriptExtension, ".isc", sizeof(scriptExtension));
	runMainplaces();
	shutdown();
	debugLog->logError("----------------------------------- end game engine");
}

void ZeroComicoEngine::startProgressBar() {
	progressStop = 0;
	_progressBarRunning = true;
	_progressBarDeadline = g_system->getMillis() + kProgressBarPeriod;
	_e3d->progressHook = ZeroComicoEngine::progressHook;
}

void ZeroComicoEngine::progressHook() {
	g_engine->updateProgressBar();
}

void ZeroComicoEngine::updateProgressBar() {
	if (!_progressBarRunning) {
		return;
	}

	if (progressStop) {
		_progressBarRunning = false;
		_e3d->progressHook = nullptr;

		return;
	}

	uint32 now = g_system->getMillis();

	if (now < _progressBarDeadline) {
		return;
	}

	_progressBarDeadline = now + kProgressBarPeriod;

	if (progressCounter) {
		int32 current = progressCounter;

		if (current > progressTotal) {
			current = progressTotal;
		}

		GameImage *image = world.progressBarImage;

		if (image && current <= progressTotal) {
			if (progressTotal == 0) {
				warning("ZeroComicoEngine::updateProgressBar(): progress total is zero");

				return;
			}

			if (current == progressTotal) {
				progressStop = 1;
			}

			float shown = (float)progressShown;
			float shownFraction = (float)(shown / (double)progressTotal);
			float currentFraction = (float)((double)current / (double)progressTotal);
			int left = (int)(int64)floor(shownFraction * kProgressBarImageWidth);
			int right = (int)(int64)ceil(currentFraction * kProgressBarImageWidth);
			int barLeft = (int)(int64)floor((double)(int)(int64)((float)lucifer->displayWidth * shownFraction));
			int barTop = (int)(int64)((float)lucifer->displayHeight * kProgressBarTopRatio);
			int barRight = (int)(int64)ceil((double)(int)(int64)((float)lucifer->displayWidth * currentFraction));
			int barBottom = lucifer->displayHeight;

			image->setRect(left, 0, right, kProgressBarImageHeight, 1);
			image->setRect(barLeft, barTop, barRight, barBottom, 0);
			image->blit(0);
			lucifer->presentDisplay();
			image->blit(0);
			lucifer->presentDisplay();
			lucifer->pumpEvents();
			progressShown = current;
		}
	}
}

void ZeroComicoEngine::pollNativeResize() {
	if (!_nativeResolution) {
		return;
	}

	_e3d->updateWindowSize();

	if (!_e3d->screenChangePending || g_system->getMillis() < _e3d->screenChangeTime + kNativeResizeDelay) {
		return;
	}

	int32 width;
	int32 height;

	fitNativeSize(_e3d->screenWidth, _e3d->screenHeight, &width, &height);

	if (width == lucifer->displayWidth && height == lucifer->displayHeight) {
		_e3d->screenChangePending = false;

		return;
	}

	if (keyInput->gamePaused || !saveManager->isResizeSafe()) {
		return;
	}

	_e3d->screenChangePending = false;
	rebuildDisplay(width, height);
}

void ZeroComicoEngine::rebuildDisplay(int32 width, int32 height) {
	int32 oldWidth = lucifer->displayWidth;
	int32 oldHeight = lucifer->displayHeight;

	if (!lucifer->resizeDisplay(width, height)) {
		warning("ZeroComicoEngine::rebuildDisplay(): the display cannot be resized to %d x %d", width, height);

		return;
	}

	for (NamedNode *node = imageList.first; node; node = node->next) {
		static_cast<GameImage *>(node)->resizeToDisplay(oldWidth, oldHeight);
	}

	GameImage *worldImages[3] = { world.progressBarImage, world.showImage, world.cdWarningImage };

	for (int i = 0; i < 3; ++i) {
		if (worldImages[i]) {
			worldImages[i]->resizeToDisplay(oldWidth, oldHeight);
		}
	}

	if (scriptEngine->fixedImageObject) {
		scriptEngine->fixedImageObject->resizeToDisplay(oldWidth, oldHeight);
	}

	textOverlay->textOverlayReady = 0;

	delete overlayFontSmall;
	delete overlayFontLarge;
	overlayFontSmall = textOverlay->createFont("times", 6.0f);
	overlayFontLarge = textOverlay->createFont("times", 10.0f);

	delete console.font;
	console.font = nullptr;
	delete debugConsole.font;
	debugConsole.font = nullptr;

	if (display->captureSurface) {
		display->captureSurface->free();
		delete display->captureSurface;
		display->captureSurface = nullptr;
	}

	for (Character *character = static_cast<Character *>(world.characters.first); character; character = static_cast<Character *>(character->next)) {
		if (character->sayTicks > 0 && character->sayShownText) {
			character->drawSayOverlay();
		}
	}
}

bool ZeroComicoEngine::runMainplaces() {
	initAudioAndMovie();
	logTimer("Initialization Resources");

	int firstTime = 1;

	audioManager->classVolume[0] = (float)((double)musicVolumeSetting * 4.0);
	audioManager->volumeDirtyToken = -1.0f;

	while (mainplaceChangePending || firstTime) {
		lucifer->pumpEvents();

		if (!lucifer->pollInput(&lastCharCode, &lastKeyCode, &mouseX, &mouseY, &mouseButtonA, &mouseButtonB)) {
			break;
		}

		progressCounter = 0;
		lucifer->setProgressCounter(&progressCounter);
		lucifer->setTimeScale(0.0f);

		if (!firstTime) {
			clear();
		}

		firstTime = 0;
		world.clear();
		scriptEngine->compileId = 0;

		if (!mainplaceChangePending) {
			Common::strlcpy(mainplaceName, mainplaceNames[mainplaceSelection], sizeof(mainplaceName));
		} else {
			Common::strlcpy(mainplaceName, pendingMainplaceName, sizeof(mainplaceName));
		}

		lucifer->setLogFlags(debugLogFlags);
		speech->resetSpeakers();
		mainplaceChangePending = 0;
		++progressCounter;
		scriptEngine->loadScriptFiles(const_cast<char **>(loadListSceneRoomChar), scriptExtension);
		++progressCounter;
		scriptEngine->loadScriptFiles(const_cast<char **>(loadListEventsCamera), nullptr);
		++progressCounter;
		world.mainCharacter = nullptr;

		Character *secondary = nullptr;
		bool failed = false;

		for (Character *character = static_cast<Character *>(world.characters.first); character; character = static_cast<Character *>(character->next)) {
			if (character->controlType == kControlMain) {
				if (world.mainCharacter) {
					debugLog->showMessage("Can't define another main character (look at file char.esc)");
					failed = true;
					break;
				}

				world.mainCharacter = character;
			}

			if (character->controlType == kControlSecondary && !secondary) {
				secondary = character;
			}
		}

		if (failed) {
			return false;
		}

		if (!world.mainCharacter) {
			world.mainCharacter = secondary;
		}

		if (!world.mainCharacter) {
			warning("ZeroComicoEngine::runMainplaces(): no main character defined");

			return false;
		}

		world.mainCharacter->controlType = kControlMain;
		world.mainCharacter->unk52E0 = 0;
		scriptEngine->loadScriptFiles(const_cast<char **>(loadListDialogPuzzle), scriptExtension);
		world.mainCharacter->flags |= 4;
		gameStartFlag = 0;

		if (toolMode) {
			toolPointerEntity = world.scene->findEntity("Pietro");

			if (!toolPointerEntity) {
				debugLog->logError("Can't find pointer entity");

				return false;
			}

			toolPointerEntity->playAnim(0, 0);
		} else {
			toolPointerEntity = nullptr;
		}

		Room *startRoom = world.findRoom(world.startPlaceName);

		world.mainCharacter->setPlace(startRoom);
		world.enterRoomByName(world.startPlaceName, 0);
		world.updateCamera(world.mainCharacter, 0);
		world.otherEntities = new EntitySet("OtherEntities");
		GameImage::loadPointerBitmap("cursor.bmp");
		GameImage::loadNamedImage(const_cast<char *>("cursor.bmp"));
		GameImage::loadNamedImage(const_cast<char *>("info.bmp"));
		crtRandom.seed(kRoomRandomSeed);
		placeRandomObjects(startTime);

		if (!scriptEngine->resolvePendingScripts(&world)) {
			debugLog->showMessage("Error Post Compiling Scripts");

			return false;
		}

		world.bindInterfaceSpans();
		world.enterRoom(world.currentRoom, 0);
		world.mainCharacter->setPlace(world.currentRoom);
		world.runInitialScripts();
		world.clearAnimSetEntityFlags();

		for (Character *character = static_cast<Character *>(world.characters.first); character; character = static_cast<Character *>(character->next)) {
			if (character->entity) {
				character->entity->playAnim(0, 1);
				character->entity->getVector(&character->startPosition, 0);
			}
		}

		lucifer->stepSceneTimed(nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0);
		++progressCounter;

		for (Room *room = static_cast<Room *>(world.rooms.first); room; room = static_cast<Room *>(room->next)) {
			for (Portal *portal = static_cast<Portal *>(room->portals.first); portal; portal = static_cast<Portal *>(portal->next)) {
				portal->targetRoom = static_cast<Room *>(world.rooms.find(portal->targetRoomName));

				if (!portal->targetRoom) {
					debugLog->showMessage("Error in portal %s, can't find room %s", portal->name, portal->targetRoomName);
				}

				Portal *copy = new Portal(portal->name);

				if (!copy) {
					debugLog->showMessage("Error in portal %s", portal->name);
				}

				*copy = *portal;

				if (portal->targetRoom) {
					portal->targetRoom->unk44.append(copy, nullptr);
				}
			}
		}

		if (world.startPlaceShape) {
			world.mainCharacter->placeAlongVector(world.startPlaceShape);
		}

		world.scene->runScript(" NoPickableMeshes ", 0);
		world.mainCharacter->entity->getVector(&topCameraPosition, 0);
		gameFlagCleared = 0;
		lucifer->setTimeScale(gameTick->ticksPerSecond);
		world.scene->runScript(" SpecialClipFront 10.0 ", 0);

		if (loadState) {
			loadState = 2;
		}

		logTimer("Tempo complessivo, dalla inizializzazione all'inizio rendering");
		debugLog->logError("PBarStatus: %d", progressCounter);
		progressStop = 1;
		world.prepareShadowMapping();
		world.addPortalLightsToRoomSets();

		Graphics::FrameLimiter limiter(g_system, kFrameLimit, false);

		limiter.initialize();

		while (!mainplaceChangePending) {
			lucifer->pumpEvents();

			if (!lucifer->pollInput(&lastCharCode, &lastKeyCode, &mouseX, &mouseY, &mouseButtonA, &mouseButtonB) || fatalExitRequested) {
				break;
			}

			pollNativeResize();
			limiter.startFrame();

			if (!loopPauseOverride) {
				gameTick->frame(&world);
			}

			limiter.delayBeforeSwap();
		}

		Door::destroyDoorSet();
		cutList->clear(&world);
		world.scene->destroy();
		textContext->resetMacroState();
		memset(keyInput->keyState, 0, sizeof(keyInput->keyState));
	}

	writeConfig();
	gameFinished = 1;
	shutdown();

	return true;
}

double ZeroComicoEngine::logTimer(const char *text) {
	timerLogTime = wallClockSeconds();

	double elapsed = (double)(timerLogTime - configWriteTime);

	if (timerLogEnabled) {
		debugLog->logDebug("\ngTIMER: \"%s\"  in  %6.0f seconds.\n", text, elapsed);
	}

	return elapsed;
}

int ZeroComicoEngine::resetGlobals() {
	for (TextTable *table = static_cast<TextTable *>(textTableList.first); table;) {
		TextTable *following = static_cast<TextTable *>(table->NamedNode::next);

		table->freeLines();
		delete table;
		table = following;
	}

	textTableList.clear();

	for (NamedNode *node = scriptEngine->pendingScriptList.first; node;) {
		NamedNode *following = node->next;

		delete node;
		node = following;
	}

	scriptEngine->pendingScriptList.clear();
	speech->clearSpeakers();
	characterCombat->hitPartCacheStarted = 0;
	characterCombat->hitPartsParticles1 = nullptr;
	characterCombat->hitPartsParticles2 = nullptr;
	characterCombat->hitSkizzoForce = nullptr;
	memset(interfaceSpan->panelSpans, 0, sizeof(interfaceSpan->panelSpans));
	interfaceSpan->panelSpanCount = 0;
	memset(interfaceSpan->iconSpans, 0, sizeof(interfaceSpan->iconSpans));
	interfaceSpan->iconSpanCount = 0;
	toolPointerEntity = nullptr;

	return 0;
}

int ZeroComicoEngine::reset() {
	resetGlobals();
	unk2CF8 = 0;
	startTime = 0;
	doorSequenceRunning = 0;
	namedSaveRequested = 0;
	inputRecordMode = 0;
	attractIdleTicks = 0;
	loopPauseOverride = 0;
	unk2D40 = 1;
	unk2D48 = 0;
	unk2D4C = 1;
	unk2D44 = 1;
	unk2D54 = 0;
	Common::strlcpy(mainplaceName, "", sizeof(mainplaceName));
	allInRoot = 0;
	skipSceneLoad = 0;
	cameraModeLocked = 0;
	toolMode = 0;
	speechTracing = 0;
	speechTracingOnlyCutScene = 1;
	speechTestMode = 0;
	speechEnumeration = 0;
	portalsEnabled = 1;
	unk3D7C = 0;
	topCameraHeight = 3.0f;
	unk3D90 = 1;
	spotCameraHeight = metersToUnits(0.69999999f);
	spotCameraDistance = metersToUnits(3.5f);
	spotCameraArg5 = 30.0f;
	spotCameraArg4 = metersToUnits(0.25f);
	spotCameraArg2 = metersToUnits(0.30000001f);
	unk3DBC = 1;
	unk3DC0 = 1;
	memset(scriptEngine->normalThreads, 0, sizeof(scriptEngine->normalThreads));
	memset(scriptEngine->renderThreads, 0, sizeof(scriptEngine->renderThreads));
	memset(scriptEngine->triggerThreads, 0, sizeof(scriptEngine->triggerThreads));
	textTableList = NamedList();
	lucifer->enabled3D = 1;
	busyThisTick = 0;
	cutRunningPrevTick = 0;
	cutRunningThisTick = 0;
	unk3DF0 = 0;
	mpCode.clear();
	interfaceDisabled = 0;
	combatMusicDisabled = 0;
	progressCounter = 0;
	progressShown = 0;
	progressTotal = 0;
	progressStop = 0;
	ifMenuIfaceVariable = 0;
	ifEscVariable = 0;

	return 0;
}

int ZeroComicoEngine::clear() {
	if (creditsTextTable) {
		delete creditsTextTable;
		creditsTextTable = nullptr;
	}

	for (NamedNode *node = imageList.first; node;) {
		NamedNode *following = node->next;
		GameImage *image = static_cast<GameImage *>(node);

		image->release();
		delete image;
		node = following;
	}

	imageList.clear();
	audioManager->destroyMusic();

	int result = reset();

	audioManager->classVolume[0] = (float)((double)musicVolumeSetting * 4.0);
	audioManager->volumeDirtyToken = -1.0f;

	return result;
}

int ZeroComicoEngine::handleCameraKeys(World *gameWorld) {
	Character *player = gameWorld->mainCharacter;
	int result = 0;

	if (!player->interfaceObject || !player->interfaceObject->isOpen) {
		if (player->state != 29 && (!gameWorld->menuInterface || !gameWorld->menuInterface->isOpen) && !cutRunningPrevTick) {
			if (!cameraModeLocked && !busyThisTick) {
				if ((keyInput->keyState[keyInput->actions[19].scanCode] & 0x80) != 0) {
					result = gameWorld->updateCamera(player, 0);
				}

				if ((keyInput->keyState[keyInput->actions[20].scanCode] & 0x80) != 0) {
					result = gameWorld->updateCamera(player, 1);
				}

				if ((keyInput->keyState[keyInput->actions[21].scanCode] & 0x80) != 0) {
					gameWorld->cameraChangedFlag = 1;

					return gameWorld->updateCamera(player, 2);
				}
			}
		}
	}

	return result;
}

void ZeroComicoEngine::placeRandomObjects(uint32 seed) {
	EntitySet *set = world.scene->newEntitySet(1, "Rnd_*", "createdset", 0, 0);

	if (!set || !set->liveCount) {
		return;
	}

	int32 liveCount = set->liveCount;
	Entity **list = new Entity *[liveCount + 1];
	Entity **cursor = list;

	set->beginIterate(0, 0);

	do {
		*cursor = set->next();
	} while (*cursor++);

	cursor = list;
	crtRandom.seed(seed);

	for (NamedNode *node = world.mainCharacter->objects.first; node; node = node->next) {
		GameObject *object = static_cast<GameObject *>(node);

		if ((object->flags & 0x20) != 0) {
			if (liveCount <= 0) {
				if (verboseParsing) {
					debugLog->logError("End sets of random positions");
				}

				break;
			}

			int index = crtRandom.next() % liveCount;
			Entity *picked = cursor[index];

			cursor[index] = *cursor;
			++cursor;
			--liveCount;

			if (!picked->animTable) {
				picked->animTable = picked->buildAnimTable(nullptr, nullptr, 0);
			}

			Vec3 position;
			Vec3 unused;
			Matrix3 matrix;

			picked->getVector(&unused, 0);
			position = picked->animTable->startPosition;
			matrix = picked->animTable->startMatrix;
			object->entity->setFlag(0x2000000, 1);
			object->entity->setVector(&position, 0);
			object->entity->setMatrix(3, &matrix);

			const char *roomName = picked->getName() + 7;
			Room *room = static_cast<Room *>(world.rooms.find(roomName));

			if (room) {
				if (!room->objectSet) {
					room->objectSet = new EntitySet("Objects");
				}

				room->objectSet->add(object->entity);
			}
		}
	}

	delete[] list;
	delete set;
}

int ZeroComicoEngine::readConfig(const char *fileName, int fromMemory) {
	TextStream stream(textContext);
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];

	if (fromMemory) {
		stream.openMemory(fileName, -1);
	} else if (!stream.openFile(fileName)) {
		return debugLog->logError("e3d: Cant open config file!");
	}

	bool finished = false;

	while (!finished && stream.getToken(token) >= 0) {
		if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "GamePath:") == 0) {
			int32 result = stream.getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(gamePath, value, sizeof(gamePath));
		} else if (scumm_stricmp(token, "StartMainplace:") == 0) {
			int32 result = stream.getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Common::strlcpy(mainplaceName, value, sizeof(mainplaceName));
		} else if (scumm_stricmp(token, "ToolMode") == 0) {
			toolMode = 1;
		} else if (scumm_stricmp(token, "SpeechTracing") == 0) {
			speechTracing = 1;
			speechTracingOnlyCutScene = 0;
		} else if (scumm_stricmp(token, "SpeechTracingOnlyCutScene") == 0) {
			speechTracing = 1;
			speechTracingOnlyCutScene = 1;
		} else if (scumm_stricmp(token, "SpeechTestMode") == 0) {
			speechTestMode = 1;
		} else if (scumm_stricmp(token, "SpeechEnumeration") == 0) {
			speechEnumeration = 1;
		} else if (scumm_stricmp(token, "AllInRoot") == 0) {
			allInRoot = 1;
		} else if (scumm_stricmp(token, "Skip_scn_load") == 0) {
			skipSceneLoad = 1;
		} else if (scumm_stricmp(token, "GlobalScaling:") == 0) {
			stream.readFloat(&globalScaling, 0);
			globalScalingInverse = 1.0f / globalScaling;
			spotCameraHeight = metersToUnits(0.69999999f);
			spotCameraDistance = metersToUnits(3.5f);
			spotCameraArg5 = 30.0f;
			spotCameraArg4 = metersToUnits(0.25f);
			spotCameraArg2 = metersToUnits(0.30000001f);
		} else if (scumm_stricmp(token, "Audio:") == 0) {
			stream.readInt(&audioEnabled, 0);
		} else if (scumm_stricmp(token, "AudioDevice:") == 0) {
			stream.readInt(&audioDeviceIndex, 0);
		} else if (scumm_stricmp(token, "AudioQuality:") == 0) {
			stream.readInt(&audioQuality, 0);
		} else if (scumm_stricmp(token, "VideoDevice:") == 0) {
			stream.readInt(&videoDeviceIndex, 0);
		} else if (scumm_stricmp(token, "VideoResolution:") == 0) {
			stream.readInt(&videoResolutionIndex, 0);
		} else if (scumm_stricmp(token, "ShadowsType:") == 0) {
			stream.readInt(&shadowsType, 0);
		} else if (scumm_stricmp(token, "ShadowsQuality:") == 0) {
			stream.readInt(&shadowsQuality, 0);
		} else if (scumm_stricmp(token, "MusicVolume:") == 0) {
			stream.readInt(&musicVolumeSetting, 0);
		} else if (scumm_stricmp(token, "Console:") == 0) {
			stream.readInt(&consoleEnabled, 0);
		} else if (scumm_stricmp(token, "AviFromCD:") == 0) {
			stream.readInt(&aviFromCd, 0);
		}
	}

	stream.close();

	return 1;
}

int ZeroComicoEngine::writeConfig() {
	ConfMan.setInt("audio_quality", audioQuality);
	ConfMan.setInt("resolution", resolutionSelection);
	ConfMan.setInt("shadows_type", shadowsType);
	ConfMan.setInt("shadows_quality", shadowsQuality);
	ConfMan.setInt("music_volume", musicVolumeSetting);
	ConfMan.flushToDisk();

	return 1;
}

void ZeroComicoEngine::fatalExit() {
	fatalExitRequested = 1;
	gameFinished = 1;
	quitGame();
}

int ZeroComicoEngine::initEngine() {
	memset(keyInput->keyState, 0, sizeof(keyInput->keyState));
	debugLog->setDebugEnabled(debugLogFlags);
	debugLog->setErrorEnabled(debugLogFlags);
	debugLog->setWarningEnabled(debugLogFlags);
	lucifer->setQuitCallback(ZeroComicoEngine::requestQuit);

	if (!lucifer->openDisplay(0, _startWidth, _startHeight, -1)) {
		return 0;
	}

	if (_nativeResolution) {
		_e3d->startWindowTracking(g_system->getWidth(), g_system->getHeight());
	}

	overlayFontSmall = textOverlay->createFont("times", 6.0f);
	overlayFontLarge = textOverlay->createFont("times", 10.0f);

	return 1;
}

int ZeroComicoEngine::initAudioAndMovie() {
	if (audioEnabled && audioDeviceIndex >= 0 && !audioDisabled) {
		audioSystemOpen = audioManager->initSystem(audioDeviceIndex, audioQuality, nullptr) != 0;
	}

	return 1;
}

void ZeroComicoEngine::shutdown() {
	ZeroComicoEngine *engine = g_engine;

	if (engine->shutdownStarted) {
		return;
	}

	engine->shutdownStarted = 1;
	engine->resetGlobals();
	Door::destroyDoorSet();
	engine->cutList->clear(&engine->world);

	if (engine->world.scene) {
		engine->world.scene->destroy();
	}

	engine->textContext->resetMacroState();
	engine->world.clear();

	if (engine->currentFilm) {
		Film::close(engine->currentFilm);
		engine->currentFilm = nullptr;
	}

	for (NamedNode *node = engine->imageList.first; node; node = node->next) {
		static_cast<GameImage *>(node)->release();
	}

	if (engine->display->captureSurface) {
		engine->display->captureSurface->free();
		delete engine->display->captureSurface;
		engine->display->captureSurface = nullptr;
	}

	if (engine->audioSystemOpen) {
		engine->audioManager->destroyMusic();
	}

	engine->audioManager->closeSystem();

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
	g_engine->debugLog->logDebug("osi: UserMain Fault Handler");
	g_engine->debugLog->logDebug("osi: UserMain end&exit(1)");
	error("Zero Comico stopped after a fatal error");
}

KeyAction::KeyAction() {
	memset(name, 0, sizeof(name));
	memset(alias, 0, sizeof(alias));
	scanCode = 0;
	wasDown = 0;
	memset(unk66, 0, sizeof(unk66));
}

KeyInput::KeyInput(ZeroComicoEngine *owner) {
	engine = owner;
	memset(keyState, 0, sizeof(keyState));
	memset(keyEdgeTable, 0, sizeof(keyEdgeTable));
	memset(attractKeyState, 0, sizeof(attractKeyState));
	lastKeyCode = 0;
	skipKeyWasDown = 0;
	snapshotKeyWasDown = 0;
	pauseKeyWasDown = 0;
	gamePaused = 0;
	interfaceKeyWasDown = 0;
	recordKeyF10WasDown = 0;
	recordKeyF7WasDown = 0;
	consoleEnterWasDown = 0;
	consoleActive = 0;
	consoleTabWasDown = 0;
	consoleInsertKeyWasDown = 0;
	consoleOverwriteMode = 0;
	memset(inputRecordHeader, 0, sizeof(inputRecordHeader));
	memset(inputRecordBuffer, 0, sizeof(inputRecordBuffer));
	inputRecordSize = 0;
	inputRecordReadPos = 0;
	inputRecordFileOffset = 0;
	inputRecordLength = 0;
	edgeTableDirty = 1;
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
		return engine->lucifer->readKeyboard(buffer);

	case 4:
	case 6: {
		if (mode == 4) {
			inputRecordFileOffset = 0;
		}

		inputRecordReadPos = 0;

		Common::InSaveFile *file = saves->openForLoading(engine->moveRecFileName);

		if (!file) {
			engine->debugLog->logError("Can't open file to load keyboard status");

			return 0;
		}

		int32 fileSize = file->size();

		if (fileSize > inputRecordFileOffset) {
			char characterName[32];
			char roomName[32];
			char unusedName[32];
			Vec3 position;
			Matrix3 matrix;

			file->seek(inputRecordFileOffset);
			file->read(characterName, 32);

			Character *character = static_cast<Character *>(engine->world.characters.find(characterName));

			file->read(unusedName, 32);
			file->read(roomName, 32);
			character->room = static_cast<Room *>(engine->world.rooms.find(roomName));
			character->setPlace(character->room);
			engine->world.enterRoom(character->room, 0);
			engine->world.scene->setCamera(engine->world.currentRoom->cameraEntity, 1111490560);
			file->read(&position, 12);
			file->read(&matrix, 36);
			character->entity->setVector(&position, 0);
			character->position = position;
			character->entity->setMatrix(3, &matrix);
			inputRecordSize = 0;
			inputRecordLength = (int32)file->readUint32LE();

			if (inputRecordLength < 0 || inputRecordLength >= (int32)sizeof(inputRecordBuffer)) {
				warning("KeyInput::readKeys(): record length %d does not fit", inputRecordLength);
				inputRecordLength = 0;
			}

			file->read(inputRecordBuffer, inputRecordLength);
			inputRecordBuffer[inputRecordLength] = (char)-1;
			inputRecordFileOffset = (int32)file->pos();
		} else {
			engine->inputRecordMode = 0;
			inputRecordSize = 0;
			inputRecordFileOffset = 0;
		}

		delete file;

		return 1;
	}

	case 1: {
		engine->lucifer->readKeyboard(buffer);

		int pressed = 0;

		++inputRecordSize;

		for (int i = 0; i < 256; ++i) {
			if ((i < 63 || i > 70) && (keyState[i] & 0x80) != 0) {
				if (inputRecordSize >= (int32)sizeof(inputRecordBuffer) - 1) {
					warning("KeyInput::readKeys(): the input record buffer is full");
					break;
				}

				++pressed;
				inputRecordBuffer[inputRecordSize++] = (char)i;
			}
		}

		inputRecordBuffer[inputRecordSize - pressed - 1] = (char)pressed;

		return 1;
	}

	case 2: {
		uint8 count = (uint8)inputRecordBuffer[inputRecordReadPos++];

		if (count == 255) {
			engine->inputRecordMode = 0;

			return 1;
		}

		engine->lucifer->readKeyboard(buffer);

		for (int j = 0; j < 256; ++j) {
			if (j < 63 || j > 70) {
				buffer[j] = 0;
			}
		}

		for (int j = 0; j < count; ++j) {
			buffer[(uint8)inputRecordBuffer[inputRecordReadPos++]] = 0x80;
		}

		return 1;
	}

	case 3: {
		Common::Array<byte> previous;

		if (inputRecordHeader[0] == 5) {
			Common::InSaveFile *existing = saves->openForLoading(engine->moveRecFileName);

			if (existing) {
				previous.resize(existing->size());
				existing->read(previous.data(), previous.size());
				delete existing;
			}
		}

		Common::OutSaveFile *file = saves->openForSaving(engine->moveRecFileName, false);

		if (!file) {
			engine->debugLog->logError("Can't open file to save keyboard status");

			return 0;
		}

		if (!previous.empty()) {
			file->write(previous.data(), previous.size());
		}

		file->write(&inputRecordHeader[1], 0x90);
		file->writeUint32LE((uint32)inputRecordSize);
		file->write(inputRecordBuffer, inputRecordSize);
		file->finalize();
		delete file;
		engine->inputRecordMode = 0;

		return 1;
	}

	case 5:
	case 7: {
		Vec3 position;
		Matrix3 matrix;
		Character *character = static_cast<Character *>(engine->world.characters.find(engine->moveRecCharacterName));

		character->entity->getVector(&position, 0);
		character->entity->getMatrix(&matrix);
		inputRecordHeader[0] = (char)mode;

		int offset = 1;

		memcpy(&inputRecordHeader[1], character->name, 32);
		offset += 32;
		memcpy(&inputRecordHeader[offset], engine->world.mainPlaceName, 32);
		offset += 32;
		memcpy(&inputRecordHeader[offset], character->room->name, 32);
		offset += 32;
		memcpy(&inputRecordHeader[offset], &position, 12);
		memcpy(&inputRecordHeader[offset + 12], &matrix, 36);
		inputRecordSize = 0;

		return 1;
	}

	default:
		return 0;
	}
}

void KeyInput::constructActions() {
	for (int i = 0; i < 41; i++) {
		actions[i] = KeyAction();
	}
}

char *KeyInput::setAction(int index, const char *name, uint8 scanCode, const char *alias) {
	actions[index].scanCode = scanCode;
	Common::strlcpy(actions[index].name, name, sizeof(actions[index].name));

	if (!alias) {
		alias = name;
	}

	Common::strlcpy(actions[index].alias, alias, sizeof(actions[index].alias));

	return actions[index].alias;
}

void KeyInput::drawRecordPlaybackStatus() {
	if (engine->inputRecordMode) {
		if (engine->inputRecordMode == 1) {
			engine->textOverlay->drawText(0.0f, 50.0f, 0xFF0000, "RECORDING");
		}

		if (engine->inputRecordMode == 2) {
			engine->textOverlay->drawText(0.0f, 50.0f, 0xFF0000, "PLAYBACK");
		}
	}
}

int KeyInput::updateKeyEdge(uint8 key) {
	if (edgeTableDirty) {
		memset(keyEdgeTable, 0, sizeof(keyEdgeTable));
		edgeTableDirty = 0;
	}

	if (keyEdgeTable[key] && (keyState[key] & 0x80) != 0) {
		keyState[key] = 0;
	} else {
		keyEdgeTable[key] = 1;

		if ((keyState[key] & 0x80) == 0) {
			keyEdgeTable[key] = 0;
		}
	}

	return key;
}

int KeyInput::findAction(const char *name) {
	for (int i = 0; i < 41; ++i) {
		if (scumm_stricmp(name, actions[i].alias) == 0 || scumm_stricmp(name, actions[i].name) == 0) {
			return i;
		}
	}

	return -1;
}

int KeyInput::endFrame() {
	Character *player = engine->world.mainCharacter;

	if (!player->timerHook) {
		return 0;
	}

	if ((uint32)engine->display->frameCount <= (uint32)player->timerHook) {
		GameImage::drawNamedImage(const_cast<char *>("work.bmp"));
	} else {
		player->timerHook = 0;
	}

	memset(keyState, 0, sizeof(keyState));

	return 1;
}

FrameTiming::FrameTiming(ZeroComicoEngine *owner) {
	engine = owner;
	frameDelta = 0.0;
	timeFrozenFlag = 0;
	cpuFrequency = 0.0;
	lastTimeStamp = -1.0;
	lastFrameSeconds = 1.0;
	targetRate = 70.0;
	ticksPerFrame = 1000000.0;
}

double FrameTiming::readTimeStamp() {
	return (double)g_system->getMillis();
}

double FrameTiming::calibrateCpuFrequency() {
	cpuFrequency = 1000.0;
	engine->debugLog->logDebug("CPU Freq: %f mhz", cpuFrequency * 0.000001);

	return cpuFrequency;
}

double FrameTiming::getFramesPerSecond() {
	if (lastFrameSeconds == 0.0) {
		warning("FrameTiming::getFramesPerSecond(): the last frame time is zero");

		return 0.0;
	}

	return 1.0 / lastFrameSeconds;
}

void FrameTiming::setTargetRate(double rate) {
	targetRate = rate;

	if (rate <= 1.0) {
		ticksPerFrame = 0.0;
	} else {
		ticksPerFrame = cpuFrequency / rate;
	}

	lastTimeStamp = -1.0;
}

double FrameTiming::getFrameDelta() {
	double stamp = readTimeStamp();
	double result;

	if (lastTimeStamp < 0.0 || ticksPerFrame == 0.0) {
		lastFrameSeconds = 1.0;
		result = 1.0;
		lastTimeStamp = stamp;
	} else {
		double elapsed = stamp - lastTimeStamp;

		lastFrameSeconds = elapsed / cpuFrequency;
		result = elapsed / ticksPerFrame;
		lastTimeStamp = stamp;
	}

	return result;
}

DebugLog::DebugLog(ZeroComicoEngine *owner) {
	engine = owner;
	debugEnabled = 0;
	warningEnabled = 0;
	errorEnabled = 0;
	debugLogFlags = 0;
	fatalErrorOccurred = 0;
	fatalErrorCallback = nullptr;
	fatalExitHandler = defaultFatalHandler;
	logFormatBuffer[0] = 0;
	logMessageBuffer[0] = 0;
	logFormatBufferSecond[0] = 0;
	fatalErrorText[0] = 0;
	fatalErrorFullText[0] = 0;
}

void DebugLog::drawFrameOverlay() {
	engine->keyInput->drawRecordPlaybackStatus();

	if ((engine->keyInput->keyState[54] & 0x80) != 0 && (engine->keyInput->keyState[42] & 0x80) != 0 && (engine->keyInput->keyState[19] & 0x80) != 0 && engine->world.mainCharacter) {
		if (engine->world.mainCharacter->room) {
			engine->textOverlay->drawText(0.0f, 40.0f, 16776963, "Current Room: %s", engine->world.mainCharacter->room->name);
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
	Common::strlcpy(logFormatBuffer, text.c_str(), kBufferSize);

	if (errorEnabled) {
		snprintf(logMessageBuffer, kBufferSize, "%s", logFormatBuffer);
		appendLine("error.txt", logMessageBuffer);
	}

	return 0;
}

int DebugLog::logWarning(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(logFormatBuffer, text.c_str(), kBufferSize);

	if (warningEnabled) {
		snprintf(logFormatBufferSecond, kBufferSize, "%s", logFormatBuffer);
		appendLine("warning.txt", logFormatBufferSecond);
	}

	return 0;
}

int DebugLog::logDebug(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(logFormatBuffer, text.c_str(), kBufferSize);

	if (debugEnabled) {
		snprintf(logFormatBufferSecond, kBufferSize, "%s", logFormatBuffer);
		appendLine("debug.txt", logFormatBufferSecond);
	}

	return 0;
}

int DebugLog::setDebugEnabled(int enabled) {
	debugEnabled = enabled;

	if (enabled) {
		return logDebug("FIRST DEBUG LINE! %s // %s ................", "Sep 28 2001", "11:05:55");
	}

	return enabled;
}

int DebugLog::setErrorEnabled(int enabled) {
	errorEnabled = enabled;

	if (enabled) {
		return logError("FIRST ERROR LINE! %s // %s ................", "Sep 28 2001", "11:05:55");
	}

	return enabled;
}

int DebugLog::setWarningEnabled(int enabled) {
	warningEnabled = enabled;

	if (enabled) {
		return logWarning("FIRST WARNING LINE! %s // %s ................", "Sep 28 2001", "11:05:55");
	}

	return enabled;
}

void DebugLog::defaultFatalHandler() {
	g_engine->debugLog->logError("osi: Default Error Handler");
	error("Zero Comico stopped after a fatal error");
}

void *DebugLog::fatalError(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(logFormatBuffer, text.c_str(), kBufferSize);
	snprintf(fatalErrorText, kBufferSize, "FatalError: %s", logFormatBuffer);
	logDebug("osi:FatalError: Call to ShutDown Callback!");
	snprintf(fatalErrorFullText, sizeof(fatalErrorFullText), "%s, %s, %s", fatalErrorText, logMessageBuffer, logFormatBufferSecond);
	fatalErrorOccurred = 1;
	GUIErrorMessage(Common::U32String(fatalErrorFullText));

	if (fatalErrorCallback) {
		fatalErrorCallback();
	}

	if (fatalExitHandler) {
		fatalExitHandler();
	}

	return nullptr;
}

int DebugLog::showMessage(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	Common::strlcpy(logFormatBuffer, text.c_str(), kBufferSize);
	snprintf(logMessageBuffer, kBufferSize, "E3D: %s", logFormatBuffer);
	GUIErrorMessage(Common::U32String(logMessageBuffer));
	logWarning("ShowMessage: %s", logMessageBuffer);

	return 0;
}

} // End of namespace ZeroComico
