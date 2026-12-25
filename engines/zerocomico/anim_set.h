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

#ifndef ZEROCOMICO_ANIM_SET_H
#define ZEROCOMICO_ANIM_SET_H

#include "common/scummsys.h"

#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace ZeroComico {

class AnimSet;
class Character;
class SensorDef;
class SpeechIcon;
class SpeechPanel;
class TextStream;

class AnimSlot {
public:
	int animIndex[2];
	int frameThreshold[2];
	int current;
	int32 count;
	char *byteList;
	char byteListPos;
	char byteListLen;
};

class SensorBinding {
public:
	Character *character;
	SensorDef *sensorDef;

	SensorBinding(Character *character, SensorDef *sensorDef);
};

class SensorDef : public NamedNode {
public:
	void *film;
	float power;
	int type;
	int zoneMask;
	int continues;
	ScriptCode inCode;
	ScriptCode runCode;
	ScriptCode outCode;
	int state;
	int flags;

	SensorDef(const char *name);
	~SensorDef();
	void freeSensorSet();
	int parse(const char *name, Character *character, AnimSet *animSet, void *stream, int fromMemory);
};

class SensorEvent : public NamedNode {
public:
	SensorDef *sensorDef;
	int frame;
	int enabled;

	SensorEvent(const char *name);
	int parse(const char *name, Character *character, AnimSet *animSet, void *stream, int fromMemory);
};

class Sensor {
public:
	static bool onHit(void *attacker, SensorBinding *binding, void *target, int *hitInfo, int event);
};

class StepEventTable {
public:
	Entity *entity;
	int32 animCount;
	int currentAnim;
	void *animRecords;
	int **eventFrames;
	int **eventSamples;
	int tick;
	int eventIndex;

	StepEventTable();
	~StepEventTable();
	int parse(Entity *, TextStream *);
	int seek(int, int);
	int nextSample(int *);
};

class AnimSet : public NamedNode {
public:
	AnimSlot slots[100];
	Entity *entity;
	void *animRecords;
	Character *owner;
	void *morphInfo;
	void *labialInfo;
	Layer *faceLayer;
	SpeechPanel *speechPanel;
	SpeechIcon *speechIcon;
	int32 animCount;
	float turnSpeedStop;
	float turnSpeedWalk;
	float turnSpeedRun;
	float turnSpeedBack;
	char hideSubObject[32];
	char unhideSubObject[32];
	int unk0C58;
	StepEventTable stepEvents;
	NamedList *animEventLists;
	NamedList sensorDefs;
	NamedList defaultEvents;
	char lookAtName[64];
	LookAt *lookAt;
	int takeLowFrame;
	int takeMidFrame;
	int takeHighFrame;
	ScriptCode dieCode;
	int32 attackCount;
	char prefix[32];
	int handicapTick;
	int handicapWindow;
	int handicapAttacks;
	int handicapAllowed;

	AnimSet(const char *name);
	~AnimSet();
	int parse(const char *entityName, Character *character, void *stream, int fromMemory);
	void destroyLists();
};

class LookAt {
public:
	uint32 flags;
	int unk04;
	int unk08;
	int unk0C;
	Entity *entity;
	int unk14;
	int unk18;
	int unk1C;
	int unk20;
	int unk24;
	int unk28;
	uint8 unk2C[36];
	float fovX;
	float fovY;
	float unk58;
	float blendSpeed;
	int unk60;
	int unk64;
	float unk68;
	Vec3 eye;

	int solveHeadRotation(float, float, float, int, int, int, int, int, int, float *);
	static void updateCallback(E3d::BodyPart *part, int time, int frames);
	static int getStatePtr(LookAt *);
	static uint32 *setFlag(uint32 *, int, int);
	static int setTarget(void *, Vec3 *, int, int);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_ANIM_SET_H
