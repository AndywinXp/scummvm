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

class AudioManager;
class CameraSystem;
class CharacterCombat;
class Cut;
class CutList;
class Film;
class GameTick;
class SaveGame;
class SaveManager;
class SoundDriver;
class Speech;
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
	static int32 wallClockSeconds();
protected:
	Common::Error run() override;
public:
	ZeroComicoEngine(OSystem *syst, const ADGameDescription *gameDesc);
	~ZeroComicoEngine() override;

	Common::SeekableReadStream *openTextFile(const char *name) override;

	uint32 getFeatures() const;

	Common::String getGameId() const;

	const Common::FSNode &getGameDir() const {
		return _gameDir;
	}

	Common::PEResources &getExeResources() {
		return _exeResources;
	}

	uint32 getRandomNumber(uint maxNum) {
		return _randomSource.getRandomNumber(maxNum);
	}

	bool hasFeature(EngineFeature feature) const override {
		return
		    (feature == kSupportsLoadingDuringRuntime) ||
		    (feature == kSupportsSavingDuringRuntime) ||
		    (feature == kSupportsReturnToLauncher) ||
		    (feature == kSupportsArbitraryResolutions && _nativeResolution);
	}

	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	Common::Error loadGameState(int slot) override;
	Common::Error saveGameState(int slot, const Common::String &desc, bool isAutosave = false) override;
	Common::String getSaveStateName(int slot) const override;
	Common::String getSaveFileName(const char *name) const;

	int getAutosaveSlot() const override {
		return -1;
	}

	uint32 _creditsTextColor;
	TextTable *_creditsTextTable;
	char _creditsLine[256];
	int _creditsLineIndex;
	int _creditsHold;
	int _creditsFrameCount;
	int _secondConsoleActive;
	char _moveRecFileName[32];
	char _moveRecCharacterName[32];
	World _world;
	TextConsole _console;
	NamedList _imageList;
	TextConsole _debugConsole;
	int32 _startTime;
	int _inputRecordMode;
	int _toolMode;
	int _speechTracing;
	int _speechTracingOnlyCutScene;
	int _speechTestMode;
	int _speechEnumeration;
	int _skipPressed;
	int _mouseX;
	int _mouseY;
	int _mouseButtonLeft;
	int _mouseButtonRight;
	int _attractIdleTicks;
	int _loopPauseOverride;
	int _doorSequenceRunning;
	char _gamePath[1024];
	char _mainplaceName[1024];
	char _startDirectory[1024];
	int _allInRoot;
	int _mainplaceChangePending;
	char _pendingMainplaceName[1024];
	Vec3 _topCameraPosition;
	int _skipSceneLoad;
	int _cameraModeLocked;
	Vec3 _walkTargetPosition;
	float _topCameraHeight;
	int _portalsEnabled;
	float _spotCameraHeight;
	float _spotCameraDistance;
	float _spotCameraRaise;
	float _spotCameraSmoothing;
	float _spotCameraPullback;
	float _globalScaling;
	float _globalScalingInverse;
	AudioManager *_audioManager;
	int _busyThisTick;
	char _scriptExtension[32];
	int _fatalExitRequested;
	ScriptCode _mpCode;
	char _nextMpCodeText[2048];
	int _interfaceDisabled;
	int _loadState;
	int _namedSaveRequested;
	char _pendingSaveFileName[128];
	char _statusMessage[256];
	int _statusMessageFrames;
	int32 _progressCounter;
	int32 _progressTotal;
	int _progressShown;
	int _progressStop;
	int _loadSlotRequested;
	int _saveSlotRequested;
	int _saveSlotIndex;
	int _combatMusicActive;
	int _cutRunningPrevTick;
	int _cutRunningThisTick;
	Cut *_runningCut;
	int _audioEnabled;
	int _audioDeviceIndex;
	int _audioQuality;
	int _videoDeviceIndex;
	int _videoResolutionIndex;
	int _shadowsType;
	int _shadowsQuality;
	int _musicVolumeSetting;
	int _antialiasSetting;
	int _consoleEnabled;
	int _aviFromCd;
	ScriptVariable *_ifMenuIfaceVariable;
	ScriptVariable *_ifEscVariable;
	int _combatMusicDisabled;
	int32 _configWriteTime;
	Lucifer *_lucifer;
	ScriptEngine *_scriptEngine;
	KeyInput *_keyInput;
	FrameTiming *_frameTiming;
	DebugLog *_debugLog;
	GameTick *_gameTick;
	CutList *_cutList;
	Speech *_speech;
	InterfaceSpan *_interfaceSpan;
	TextOverlay *_textOverlay;
	SaveGame *_saveGame;
	SaveManager *_saveManager;
	CharacterCombat *_characterCombat;
	CameraSystem *_cameraSystem;
	Display *_display;
	TextStreamContext *_textContext;
	SoundDriver *_soundDriver;
	DoorSequenceState _doorSequence;
	int _verboseParsing;
	int _timerLogEnabled;
	int32 _timerLogTime;
	int _fixCameraEnabled;
	E3d::CrtRandom _crtRandom;
	Vec3 _lookAtDefaultEyeOffset;
	Vec3 _lookAtDefaultForward;
	double _lastWallEdge[4];

	int _lastCharCode;
	int _lastKeyCode;
	NamedList _textTableList;
	Film *_currentFilm;
	int _mainplaceSelection;
	int _gameStartFlag;
	int _gameFlagCleared;
	int _gameFinished;
	int _shutdownStarted;
	int _audioSystemOpen;
	int _debugLogFlags;
	int _resolutionSelection;
	int _audioDisabled;
	float _ticksPerSecond;
	char _vec3TextBuffer[128];
	Entity *_toolPointerEntity;
	TextFont *_overlayFontSmall;
	TextFont *_overlayFontLarge;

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
	void setStatusMessage(const char *text);
	int initEngine();
	int initAudioAndMovie();
	static void shutdown();
	static void requestQuit();
	static void faultHandler();
};

extern ZeroComicoEngine *g_engine;

} // End of namespace ZeroComico

#endif // ZEROCOMICO_H
