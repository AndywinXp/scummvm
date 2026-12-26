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
class ZeroComicoEngine;

class AnimSlot {
public:
	int _animIndex[2];
	int _frameThreshold[2];
	int _current;
	int32 _count;
	char *_byteList;
	char _byteListPos;
	char _byteListLen;
};

class SensorBinding {
public:
	Character *_character;
	SensorDef *_sensorDef;

	SensorBinding(Character *owner, SensorDef *definition);
};

class SensorDef : public NamedNode {
public:
	ZeroComicoEngine *_engine;
	EntityFilm *_film;
	float _power;
	int _type;
	int _zoneMask;
	int _continues;
	ScriptCode _inCode;
	ScriptCode _runCode;
	ScriptCode _outCode;
	int _state;
	int _flags;

	SensorDef(ZeroComicoEngine *engine, const char *sensorName);
	~SensorDef() override;
	void freeSensorSet();
	int parse(const char *sensorName, Character *character, AnimSet *animSet, void *stream, int fromMemory);
};

class SensorEvent : public NamedNode {
public:
	ZeroComicoEngine *_engine;
	SensorDef *_sensorDef;
	int _frame;
	int _enabled;

	SensorEvent(ZeroComicoEngine *engine, const char *eventName);
	int parse(const char *eventName, AnimSet *animSet, void *stream, int fromMemory);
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

	ZeroComicoEngine *_engine;
	Entity *_entity;
	int32 _animCount;
	int _currentAnim;
	AnimTableEntry *_animRecords;
	int **_eventFrames;
	int **_eventSamples;
	int _tick;
	int _eventIndex;

	StepEventTable(ZeroComicoEngine *engine);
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

	ZeroComicoEngine *_engine;
	AnimSlot _slots[kSlotCount];
	Entity *_entity;
	AnimTableEntry *_animRecords;
	Character *_owner;
	void *_morphInfo;
	void *_labialInfo;
	Layer *_faceLayer;
	SpeechPanel *_speechPanel;
	SpeechIcon *_speechIcon;
	int32 _animCount;
	float _turnSpeedStop;
	float _turnSpeedWalk;
	float _turnSpeedRun;
	float _turnSpeedBack;
	char _hideSubObject[32];
	char _unhideSubObject[32];
	StepEventTable _stepEvents;
	NamedList *_animEventLists;
	NamedList _sensorDefs;
	NamedList _defaultEvents;
	char _lookAtName[64];
	LookAt *_lookAt;
	int _takeLowFrame;
	int _takeMidFrame;
	int _takeHighFrame;
	ScriptCode _dieCode;
	int32 _attackCount;
	char _prefix[32];
	int _handicapTick;
	int _handicapWindow;
	int _handicapAttacks;
	int _handicapAllowed;

	AnimSet(const char *setName);
	~AnimSet() override;
	int parse(const char *entityName, Character *character, void *stream, int fromMemory);

private:
	bool assignAnimation(TextStream *input, Character *character, int slot, bool sequence, const char *errorFormat);
};

class LookAt {
public:
	uint32 _flags = 0;
	int _posed = 0;
	int _settled = 0;
	Entity *_entity = nullptr;
	Vec3 _target;
	Vec3 _lastDirection;
	Matrix3 _lastMatrix;
	float _fovX = 0.0f;
	float _fovY = 0.0f;
	float _blend = 0.0f;
	float _blendSpeed = 0.0f;
	Vec3 _eye;

	int solveHeadRotation(Vec3 toTarget, Vec3 forward, Matrix3 *result);
	static void updateCallback(E3d::BodyPart *part, int time, int frames);
	static int getStatePtr(LookAt *lookAt);
	static uint32 *setFlag(uint32 *flagsPointer, int mask, int set);
	static int setTarget(LookAt *lookAt, Vec3 *point);
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_ANIM_SET_H
