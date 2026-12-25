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

#include "zerocomico/audio_film.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace ZeroComico {

class World;
class ZeroComicoEngine;

class CameraSystem {
public:
	ZeroComicoEngine *engine;
	Vec3 spotCameraDesiredPosition;
	Vec3 spotCameraPreviousPosition;
	bool spotCameraPreviousValid;
	float orbitCameraAngle;

	CameraSystem(ZeroComicoEngine *owner);
	int updateVisibleZones();
	static void spotCameraStep(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
	static void orbitCameraStep(void *userData, float *parentMatrix, float *parentPosition, float *matrix, float *position, int time, int frames);
};

class CutEvent {
public:
	int type;
	char text[64];
	int param;
	SpeechEntry *speechEntries;
	Sound *sample;
	int frame;
	void *buffer;
	ScriptCode code;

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

	int mode;
	int flags;
	int currentEvent;
	int32 eventCount;
	int tick;
	int unk40;
	int cameraEventCount;
	int paused;
	CutEvent events[kMaxEvents];
	EntitySet *bodySet;
	Entity *mainBody;
	Entity *hiddenEntity;
	Entity *replacementEntity;
	uint8 unk205C[4];
	char pathName[128];

	Cut();
	~Cut();
	void loadSamples(World *world);
	void unloadSamples(World *world);
	int close(World *world);
	int parseEvents(void *source, int fromMemory);
	int load3d(World *world, char *path, int skipMask);
	static int attachExtraLinks(Cut *cut);
	static void detachExtraLinks();
	static void start(Cut *cut, ScriptInstruction *instr, int loop, int keepSpeech);
	static ScriptInstruction *run(Cut *cut, ScriptInstruction *instr, int repeat, int forceEnd);
};

class CutList {
public:
	NamedList list;
	int starting;

	CutList();
	int clear(World *world);
	int loadFile(World *world, char *source, int fromMemory, int loadNow);
	void afterLoad(World *world);
};

class GameTick {
public:
	ZeroComicoEngine *engine;
	float ticksPerSecond;

	GameTick(ZeroComicoEngine *owner);
	static void cameraCallback(int unused);
	static void logicTickBeforeAnimation(int unused);
	static void emptyCallback(int unused);
	static void logicTickAfterAnimation(int unused);
	void frame(World *world);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_CUTSCENE_H
