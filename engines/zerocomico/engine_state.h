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
	char name[32];
	char alias[32];
	uint8 scanCode;
	uint8 wasDown;
	uint8 unk66[3];

	KeyAction();
};

class KeyInput {
public:
	ZeroComicoEngine *engine;
	uint8 keyState[256];
	uint8 keyEdgeTable[256];
	KeyAction actions[41];
	uint8 attractKeyState[256];
	int lastKeyCode;
	int skipKeyWasDown;
	int snapshotKeyWasDown;
	int pauseKeyWasDown;
	int gamePaused;
	int interfaceKeyWasDown;
	int recordKeyF10WasDown;
	int recordKeyF7WasDown;
	int consoleEnterWasDown;
	int consoleActive;
	int consoleTabWasDown;
	int consoleInsertKeyWasDown;
	int consoleOverwriteMode;
	char inputRecordHeader[145];
	char inputRecordBuffer[26033];
	int32 inputRecordSize;
	int32 inputRecordReadPos;
	int32 inputRecordFileOffset;
	int32 inputRecordLength;
	int edgeTableDirty;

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
	ZeroComicoEngine *engine;
	double frameDelta;
	int timeFrozenFlag;
	double cpuFrequency;
	double lastTimeStamp;
	double lastFrameSeconds;
	double targetRate;
	double ticksPerFrame;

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

	ZeroComicoEngine *engine;
	int debugEnabled;
	int warningEnabled;
	int errorEnabled;
	int debugLogFlags;
	int fatalErrorOccurred;
	void (*fatalErrorCallback)();
	void (*fatalExitHandler)();
	char logFormatBuffer[kBufferSize];
	char logMessageBuffer[kBufferSize];
	char logFormatBufferSecond[kBufferSize];
	char fatalErrorText[kBufferSize];
	char fatalErrorFullText[3 * kBufferSize];

	DebugLog(ZeroComicoEngine *engine);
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
