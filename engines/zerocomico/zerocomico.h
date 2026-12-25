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

#ifndef ZEROCOMICO_H
#define ZEROCOMICO_H

#include "common/scummsys.h"
#include "common/system.h"
#include "common/error.h"
#include "common/formats/winexe_pe.h"
#include "common/fs.h"
#include "common/hash-str.h"
#include "common/random.h"
#include "common/util.h"
#include "engines/engine.h"
#include "engines/savestate.h"
#include "graphics/surface.h"

#include "zerocomico/detection.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"

namespace ZeroComico {

namespace E3d {
class HwDeviceFactory;
}

class CameraSystem;
class CharacterCombat;
class Cut;
class CutList;
class GameTick;
class SaveGame;
class SaveManager;
class SoundDriver;
class TextStreamContext;

class ZeroComicoEngine : public Engine, public TextFileSource {
private:
	const ADGameDescription *_gameDescription;
	Common::RandomSource _randomSource;
	Common::FSNode _gameDir;
	Common::PEResources _exeResources;
	E3d::E3dApi *_e3d;
	E3d::HwDeviceFactory *_hwFactory;
	uint32 _progressBarDeadline;
	bool _progressBarRunning;
	int32 _startWidth;
	int32 _startHeight;
	bool _nativeResolution;

	static Common::FSNode findChild(const Common::FSNode &parent, const Common::String &name, bool wantDirectory);
	bool findGameDirectory(const Common::FSNode &baseDir);
	void addSearchDirectories(const Common::FSNode &baseDir);
	void readLauncherOptions();
	static void fitNativeSize(int32 windowWidth, int32 windowHeight, int32 *fittedWidth, int32 *fittedHeight);
	void createServices();
	void destroyServices();
	void updateProgressBar();
	static void progressHook();
protected:
	// Engine APIs
	Common::Error run() override;
public:
	ZeroComicoEngine(OSystem *syst, const ADGameDescription *gameDesc);
	~ZeroComicoEngine() override;

	Common::SeekableReadStream *openTextFile(const char *name) override;

	uint32 getFeatures() const;

	/**
	 * Returns the game Id
	 */
	Common::String getGameId() const;

	const Common::FSNode &getGameDir() const {
		return _gameDir;
	}

	Common::PEResources &getExeResources() {
		return _exeResources;
	}

	/**
	 * Gets a random number
	 */
	uint32 getRandomNumber(uint maxNum) {
		return _randomSource.getRandomNumber(maxNum);
	}

	bool hasFeature(EngineFeature f) const override {
		return
		    (f == kSupportsLoadingDuringRuntime) ||
		    (f == kSupportsSavingDuringRuntime) ||
		    (f == kSupportsReturnToLauncher) ||
		    (f == kSupportsArbitraryResolutions && _nativeResolution);
	};

	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	Common::Error loadGameState(int slot) override;
	Common::Error saveGameState(int slot, const Common::String &desc, bool isAutosave = false) override;
	Common::String getSaveStateName(int slot) const override;
	Common::String getSaveFileName(const char *name) const;

	int getAutosaveSlot() const override {
		return -1;
	}

	uint32 unk0;
	TextTable *creditsTextTable;
	char creditsLine[256];
	int creditsLineIndex;
	int creditsHold;
	int creditsFrameCount;
	int secondConsoleActive;
	char moveRecFileName[32];
	char moveRecCharacterName[32];
	World world;
	TextConsole console;
	NamedList imageList;
	uint8 unk2ADC[4];
	TextConsole debugConsole;
	int unk2CF8;
	int32 startTime;
	int inputRecordMode;
	uint8 unk2D04[4];
	int toolMode;
	int speechTracing;
	int speechTracingOnlyCutScene;
	int speechTestMode;
	int speechEnumeration;
	int skipPressed;
	int mouseX;
	int mouseY;
	int mouseButtonA;
	int mouseButtonB;
	int attractIdleTicks;
	int loopPauseOverride;
	int unk2D40;
	int unk2D44;
	int unk2D48;
	int unk2D4C;
	int doorSequenceRunning;
	int unk2D54;
	uint8 unk2D58[8];
	char gamePath[1024];
	char mainplaceName[1024];
	char startDirectory[1024];
	int allInRoot;
	int mainplaceChangePending;
	char pendingMainplaceName[1024];
	Vec3 topCameraPosition;
	int skipSceneLoad;
	int cameraModeLocked;
	int unk3D7C;
	Vec3 walkTargetPosition;
	float topCameraHeight;
	int unk3D90;
	int portalsEnabled;
	uint8 unk3D98[8];
	float spotCameraHeight;
	float spotCameraDistance;
	float spotCameraArg2;
	float spotCameraArg5;
	float spotCameraArg4;
	float globalScaling;
	float globalScalingInverse;
	int unk3DBC;
	int unk3DC0;
	AudioManager *audioManager;
	int busyThisTick;
	char scriptExtension[32];
	int fatalExitRequested;
	int unk3DF0;
	ScriptCode mpCode;
	char nextMpCodeText[2048];
	int interfaceDisabled;
	int loadState;
	int namedSaveRequested;
	char pendingSaveFileName[128];
	char statusMessage[256];
	int statusMessageFrames;
	int32 progressCounter;
	int32 progressTotal;
	int progressShown;
	int progressStop;
	int loadSlotRequested;
	int saveSlotRequested;
	int saveSlotIndex;
	int combatMusicActive;
	uint8 unk47CC[4];
	int cutRunningPrevTick;
	int cutRunningThisTick;
	Cut *runningCut;
	int audioEnabled;
	int audioDeviceIndex;
	int audioQuality;
	int videoDeviceIndex;
	int videoResolutionIndex;
	int shadowsType;
	int shadowsQuality;
	int musicVolumeSetting;
	int antialiasSetting;
	int consoleEnabled;
	int aviFromCd;
	ScriptVariable *ifMenuIfaceVariable;
	ScriptVariable *ifEscVariable;
	int combatMusicDisabled;
	int32 configWriteTime;
	Lucifer *lucifer;
	ScriptEngine *scriptEngine;
	KeyInput *keyInput;
	FrameTiming *frameTiming;
	DebugLog *debugLog;
	GameTick *gameTick;
	CutList *cutList;
	Speech *speech;
	InterfaceSpan *interfaceSpan;
	TextOverlay *textOverlay;
	SaveGame *saveGame;
	SaveManager *saveManager;
	CharacterCombat *characterCombat;
	CameraSystem *cameraSystem;
	Display *display;
	TextStreamContext *textContext;
	SoundDriver *soundDriver;
	DoorSequenceState doorSequence;
	int verboseParsing;
	int timerLogEnabled;
	int32 timerLogTime;
	int fixCameraEnabled;
	E3d::CrtRandom crtRandom;
	Vec3 lookAtDefaultEyeOffset;
	Vec3 lookAtDefaultForward;
	double lastWallEdge[4];

	int lastCharCode;
	int lastKeyCode;
	NamedList textTableList;
	Film *currentFilm;
	int mainplaceSelection;
	int gameStartFlag;
	int gameFlagCleared;
	int gameFinished;
	int shutdownStarted;
	int audioSystemOpen;
	int debugLogFlags;
	int resolutionSelection;
	int audioDisabled;
	float ticksPerSecond;
	char vec3TextBuffer[128];
	Entity *toolPointerEntity;
	TextFont *overlayFontSmall;
	TextFont *overlayFontLarge;

	float metersToUnits(float meters);
	float frand();
	void initTicksPerSecond();
	void runGame();
	void startProgressBar();
	void pollNativeResize();
	void rebuildDisplay(int32 width, int32 height);
	bool runMainplaces();
	double logTimer(const char *text);
	int resetGlobals();
	int reset();
	int clear();
	int handleCameraKeys(World *gameWorld);
	void placeRandomObjects(uint32 seed);
	int readConfig(const char *fileName, int fromMemory);
	int writeConfig();
	void fatalExit();
	int initEngine();
	int initAudioAndMovie();
	static void shutdown();
	static void requestQuit();
	static void faultHandler();
};

extern ZeroComicoEngine *g_engine;
#define SHOULD_QUIT ::ZeroComico::g_engine->shouldQuit()

} // End of namespace ZeroComico

#endif // ZEROCOMICO_H
