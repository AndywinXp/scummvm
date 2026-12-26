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

#ifndef ZEROCOMICO_E3D_SYSTEM_H
#define ZEROCOMICO_E3D_SYSTEM_H

#include "common/keyboard.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace ZeroComico {
namespace E3d {

class E3dApi;
class Mesh;

enum KeyboardAction {
	kActionWalk,
	kActionBackstep,
	kActionTurnLeft,
	kActionTurnRight,
	kActionRun,
	kActionExamine,
	kActionOperate,
	kActionLookUp,
	kActionLookDown,
	kActionCameraReset,
	kActionMenu,
	kActionPause,
	kActionHelp,
	kActionHint,
	kActionSnapshot,
	kActionSkip,
	kActionInventory,
	kActionCameraPlaced,
	kActionCameraSubjective,
	kActionCameraSpot,
	kActionStrafeLeft,
	kActionStrafeRight,
	kActionStrafeLeftAlt,
	kActionStrafeRightAlt,
	kActionJump,
	kActionSpecial,
	kActionYes,
	kActionNo,
	kActionCombat,
	kActionCount
};

class InputState {
public:
	bool _keyboardOpened;
	bool _keyboardCreated;
	void *_instance;
	void *_window;
	uint8 _keyState[256];

	InputState();

	int openKeyboard(int mode, void *windowHandle, void *instanceHandle);
	int readKeyboard(int mode, uint8 *buffer);
	int shutdownInput();
	int createKeyboard(void *windowHandle, void *instanceHandle);
	int readKeyboardState(void *windowHandle, uint8 *buffer);
	int releaseKeyboard();

	void keyEvent(const Common::KeyState &key, bool down);
	void actionEvent(int action, bool down);
	static int keyCodeToScanCode(Common::KeyCode code);
	static int keyCodeToVirtualKey(Common::KeyCode code);
};

class DebugLog {
public:
	E3dApi *_api;
	bool _errorLogEnabled;
	bool _warningLogEnabled;
	bool _debugLogEnabled;
	bool _errorHandlerDefault;
	int32 _debugCounterG;
	int32 _debugCounterI;
	int32 _sceneRenderTimer;
	Common::String _logMessageBuffer;
	Common::String _logErrorBuffer;
	Common::String _logWarningBuffer;
	Common::String _fatalErrorFormatBuffer;
	Common::String _fatalErrorTextBuffer;
	Common::String _counterText;

	DebugLog(E3dApi *owner);

	int error(const char *format, ...);
	int warning(const char *format, ...);
	int debug(const char *format, ...);
	int enableDebug(int enable);
	int enableError(int enable);
	int enableWarning(int enable);
	void defaultErrorHandler();
	void fatalError(const char *format, ...);
	int showMessage(const char *format, ...);
	void resetCounters();
	const char *formatCounters();
};

class Timing {
public:
	DebugLog *_debugLog;
	double _cpuFrequency;
	double _lastCycleCount;
	double _targetFps;
	double _cyclesPerFrame;
	double _lastFrameSeconds;

	Timing(DebugLog *debugLogger);

	double readCycleCounter();
	double measureCpuFrequency();
	void resetClock();
	double elapsedSeconds();
	double getFramesPerSecond();
	void setTargetFps(double fps);
	double frameDelta();
	uint32 readTimeStamp();
	void readTimeStampPair(uint32 *high, uint32 *low);
};

class FrameStats {
public:
	int32 _meshCount;
	int32 _vertexCount;
	int32 _faceCount;
	int32 _normalCount;
	int32 _passCounters[8];
	void (*_postDrawCallback)();

	FrameStats();

	void reset();
	void resetPassCounters();
	int addPreparedMesh(Mesh *mesh);
	void addDrawnMesh(Mesh *mesh);
	void addPass(int countsAsPass, int counter6Delta, int counter5Delta, int counter7Delta);

	static void nullStubCallback();
};

class PathTools {
public:
	Common::String _basePath;
	Common::String _resourceDirectory;
	Common::String _mirrorDirectory;
	Common::String _temporaryText;
	Common::String _currentDirectory;

	uint32 setBasePath(const char *path);
	int changeDirectory(const char *path);
	char *getCurrentDirectory();
	char *replaceExtension(const char *path, const char *extension);
	char *slashesToBackslashes(char *path);
	char *getResourceDirectory(const char *path);
	char *getFileName(const char *path);
	const char *getExtension(const char *path);
	void setMirrorDirectory(const char *path);
	bool mirrorFile(const char *path);
	int splitExtension(char *path, char *name, char *extension);
	const char *formatTemp(const char *format, ...);
};

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
