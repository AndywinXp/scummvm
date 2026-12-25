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

class World;
class ZeroComicoEngine;

class CameraSystem {
public:
	ZeroComicoEngine *engine;
	Vec3 spotCameraDesiredPosition;
	Vec3 spotCameraPreviousPosition;
	bool spotCameraPreviousValid;
	float orbitCameraAngle;

	CameraSystem(ZeroComicoEngine *engine);
	int updateVisibleZones();
	float *spotCameraStep(float, int, int, float *);
	float *orbitCameraStep(int, int, uint32 *, float *, uint32 *);
};

class CutEvent {
public:
	int type;
	char text[64];
	int unk44;
	int unk48;
	int unk4C;
	int unk50;
	void *buffer;
	ScriptCode code;

	CutEvent();
	~CutEvent();
};

class Cut : public NamedNode {
public:
	int mode;
	int unk30;
	int currentEvent;
	int32 eventCount;
	int tick;
	int unk40;
	int unk44;
	int paused;
	CutEvent events[64];
	EntitySet *bodySet;
	Entity *mainBody;
	int unk2054;
	int unk2058;
	uint8 unk205C[4];
	char pathName[128];

	Cut();
	~Cut();
	void loadSamples(int);
	void unloadSamples(int);
	int close(World *);
	int parseEvents(char *, int);
	int load3d(World *, char *, int);
	static int attachExtraLinks(Cut *);
	static void detachExtraLinks();
	static void start(Cut *, ScriptInstruction *, int, int);
	static ScriptInstruction *run(Cut *, ScriptInstruction *, int, int);
};

class CutList {
public:
	NamedList list;

	int clear(World *);
	int loadFile(World *, char *, int, int);
	void afterLoad(World *);
};

class GameTick {
public:
	ZeroComicoEngine *engine;
	float ticksPerSecond;

	GameTick(ZeroComicoEngine *engine);
	void cameraCallback();
	void logicTickBeforeAnimation();
	void emptyCallback();
	void logicTickAfterAnimation();
	void frame(World *);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_CUTSCENE_H
