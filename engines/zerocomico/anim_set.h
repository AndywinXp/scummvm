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

	SensorBinding(Character *owner, SensorDef *definition);
};

class SensorDef : public NamedNode {
public:
	EntityFilm *film;
	float power;
	int type;
	int zoneMask;
	int continues;
	ScriptCode inCode;
	ScriptCode runCode;
	ScriptCode outCode;
	int state;
	int flags;

	SensorDef(const char *sensorName);
	~SensorDef();
	void freeSensorSet();
	int parse(const char *sensorName, Character *character, AnimSet *animSet, void *stream, int fromMemory);
};

class SensorEvent : public NamedNode {
public:
	SensorDef *sensorDef;
	int frame;
	int enabled;

	SensorEvent(const char *eventName);
	int parse(const char *eventName, Character *character, AnimSet *animSet, void *stream, int fromMemory);
};

class Sensor {
public:
	static void onHit(Entity *attacker, void *userData, Entity *target, void *targetUserData, int event);
};

class StepEventTable {
public:
	enum {
		kMaxEvents = 16
	};

	Entity *entity;
	int32 animCount;
	int currentAnim;
	AnimTableEntry *animRecords;
	int **eventFrames;
	int **eventSamples;
	int tick;
	int eventIndex;

	StepEventTable();
	~StepEventTable();
	int parse(Entity *owner, TextStream *stream);
	int seek(int animIndex, int newTick);
	int nextSample(int *frame);
};

class AnimSet : public NamedNode {
public:
	enum {
		kSlotCount = 100
	};

	AnimSlot slots[kSlotCount];
	Entity *entity;
	AnimTableEntry *animRecords;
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

	AnimSet(const char *setName);
	~AnimSet();
	int parse(const char *entityName, Character *character, void *stream, int fromMemory);
};

class LookAt {
public:
	uint32 flags;
	int posed;
	int settled;
	int unk0C;
	Entity *entity;
	Vec3 target;
	Vec3 lastDirection;
	Matrix3 lastMatrix;
	float fovX;
	float fovY;
	float blend;
	float blendSpeed;
	int unk60;
	int unk64;
	float unk68;
	Vec3 eye;

	int solveHeadRotation(Vec3 toTarget, Vec3 forward, Matrix3 *result);
	static void updateCallback(E3d::BodyPart *part, int time, int frames);
	static int getStatePtr(LookAt *lookAt);
	static uint32 *setFlag(uint32 *flagsPointer, int mask, int set);
	static int setTarget(LookAt *lookAt, Vec3 *point, int unused1, int unused2);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_ANIM_SET_H
