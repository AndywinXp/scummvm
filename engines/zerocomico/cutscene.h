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

#ifndef ZEROCOMICO_CUTSCENE_H
#define ZEROCOMICO_CUTSCENE_H

#include "common/scummsys.h"

#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace ZeroComico {

class Sound;
class World;
class ZeroComicoEngine;
struct SpeechEntry;

class CameraSystem {
public:
	ZeroComicoEngine *_engine;
	Vec3 _spotCameraDesiredPosition;
	Vec3 _spotCameraPreviousPosition;
	bool _spotCameraPreviousValid;
	float _orbitCameraAngle;

	CameraSystem(ZeroComicoEngine *owner);
	int updateVisibleZones();
	static void spotCameraStep(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
	static void orbitCameraStep(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
};

class CutEvent {
public:
	int _type;
	char _text[64];
	int _param;
	SpeechEntry *_speechEntries;
	Sound *_sample;
	int _frame;
	void *_buffer;
	ScriptCode _code;

	CutEvent();
	~CutEvent();
};

class Cut : public NamedNode {
public:
	enum {
		kMaxEvents = 64,
		kFlagCode = 1,
		kFlagSamples = 2,
		kFlagText = 4,
		kFlagSamplesLoaded = 8,
		kModeNormal = 1,
		kModeOpen = 2
	};

	ZeroComicoEngine *_engine;
	int _mode;
	int _flags;
	int _currentEvent;
	int32 _eventCount;
	int _tick;
	int _cameraEventCount;
	int _paused;
	CutEvent _events[kMaxEvents];
	EntitySet *_bodySet;
	Entity *_mainBody;
	Entity *_hiddenEntity;
	Entity *_replacementEntity;
	char _pathName[128];

	Cut(ZeroComicoEngine *engine);
	~Cut() override;
	void loadSamples();
	void unloadSamples();
	int close(World *world);
	int parseEvents(void *source, int fromMemory);
	int load3d(World *world, char *path, int skipMask);
	static int attachExtraLinks(Cut *cut);
	static void detachExtraLinks();
	static void start(Cut *cut, ScriptInstruction *instr, int loop, int keepSpeech);
	static ScriptInstruction *run(Cut *cut, ScriptInstruction *instr, int repeat, int forceEnd);

private:
	bool hasEventSlot() const;
};

class CutList {
public:
	ZeroComicoEngine *_engine;
	NamedList _list;
	int _starting;

	CutList(ZeroComicoEngine *engine);
	int clear(World *world);
	int loadFile(World *world, char *source, int fromMemory, int loadNow);
	void afterLoad(World *world);
};

class GameTick {
public:
	ZeroComicoEngine *_engine;
	float _ticksPerSecond;

	GameTick(ZeroComicoEngine *owner);
	static void cameraCallback(int argument);
	static void logicTickBeforeAnimation(int argument);
	static void emptyCallback(int argument);
	static void logicTickAfterAnimation(int argument);
	void frame(World *world);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_CUTSCENE_H
