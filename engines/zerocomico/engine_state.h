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

#ifndef ZEROCOMICO_ENGINE_STATE_H
#define ZEROCOMICO_ENGINE_STATE_H

#include "common/scummsys.h"

namespace ZeroComico {

class ZeroComicoEngine;

class KeyAction {
public:
	char _name[32];
	char _alias[32];
	uint8 _scanCode;
	uint8 _wasDown;

	KeyAction();
};

enum {
	kKeyDownMask = 0x80
};

class KeyInput {
public:
	ZeroComicoEngine *_engine;
	uint8 _keyState[256];
	uint8 _keyEdgeTable[256];
	KeyAction _actions[41];
	uint8 _attractKeyState[256];
	int _lastKeyCode;
	int _skipKeyWasDown;
	int _snapshotKeyWasDown;
	int _pauseKeyWasDown;
	int _gamePaused;
	int _interfaceKeyWasDown;
	int _recordKeyF10WasDown;
	int _recordKeyF7WasDown;
	int _consoleEnterWasDown;
	int _consoleActive;
	int _consoleTabWasDown;
	int _consoleInsertKeyWasDown;
	int _consoleOverwriteMode;
	char _inputRecordHeader[145];
	char _inputRecordBuffer[26033];
	int32 _inputRecordSize;
	int32 _inputRecordReadPos;
	int32 _inputRecordFileOffset;
	int32 _inputRecordLength;
	int _edgeTableDirty;

	KeyInput(ZeroComicoEngine *engine);
	void initActionTable();
	int anyKeyDown(uint8 *buffer);
	int readKeys(uint8 *buffer, int mode);
	void constructActions();
	char *setAction(int index, const char *name, uint8 scanCode, const char *alias);
	void drawRecordPlaybackStatus();
	int updateKeyEdge(uint8 key);
	int findAction(const char *name);
	int endFrame();
};

class FrameTiming {
public:
	ZeroComicoEngine *_engine;
	double _frameDelta;
	int _timeFrozenFlag;
	double _cpuFrequency;
	double _lastTimeStamp;
	double _lastFrameSeconds;
	double _targetRate;
	double _ticksPerFrame;

	FrameTiming(ZeroComicoEngine *engine);
	double readTimeStamp();
	double calibrateCpuFrequency();
	double getFramesPerSecond();
	void setTargetRate(double rate);
	double getFrameDelta();
};

class DebugLog {
public:
	enum {
		kBufferSize = 4096
	};

	ZeroComicoEngine *_engine;
	int _debugEnabled;
	int _warningEnabled;
	int _errorEnabled;
	int _debugLogFlags;
	int _fatalErrorOccurred;
	void (*_fatalErrorCallback)();
	void (*_fatalExitHandler)();
	char _logFormatBuffer[kBufferSize];
	char _logMessageBuffer[kBufferSize];
	char _logFileLine[kBufferSize];
	char _fatalErrorText[kBufferSize];
	char _fatalErrorFullText[3 * kBufferSize];

	DebugLog(ZeroComicoEngine *engine);
	static int parseErrorCode(int32 tokenResult);
	static void copyBounded(char *destination, uint32 size, const char *source, const char *what);
	void drawFrameOverlay();
	int appendToFile(const char *fileName, const char *text);
	int removeOldLogs();
	void *appendLine(const char *fileName, const char *text);
	int logError(const char *format, ...);
	int logWarning(const char *format, ...);
	int logDebug(const char *format, ...);
	int setDebugEnabled(int enabled);
	int setErrorEnabled(int enabled);
	int setWarningEnabled(int enabled);
	static void defaultFatalHandler();
	void *fatalError(const char *format, ...);
	int showMessage(const char *format, ...);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_ENGINE_STATE_H
