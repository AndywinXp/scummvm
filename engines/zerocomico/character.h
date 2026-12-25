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

#ifndef ZEROCOMICO_CHARACTER_H
#define ZEROCOMICO_CHARACTER_H

#include "common/scummsys.h"

#include "zerocomico/interface.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/script_engine.h"

namespace ZeroComico {

class AnimSet;
class AnimSlot;
class Character;
class GameObject;
class Polygon;
class Room;
class Shape;
class Sound;
class TextStream;
class World;
class ZeroComicoEngine;

class FighterBase {
public:
	FighterBase();
	virtual ~FighterBase() {}
	virtual int returnOneStub6();
	virtual int returnOneStub7();
	virtual int returnZeroStub1();
};

class Fighter : public FighterBase {
public:
	uint8 unk0004[4];
	float experience;
	float power;
	float weaponSkill;
	float agility;
	float money;
	int32 gainCounterA;
	int32 gainCounterB;
	int32 powerCounter;
	int32 counter;
	Character *owner;

	Fighter(Character *);
	static Fighter *create(Character *);
	int awardOne(GameObject *object);
	int awardTwoAndCounter(GameObject *object);
	int levelUp(float);
	int addExperience(float);
	int addPower(float);
	int addCounter(float);
	int awardDraw();
	float getTotal();
};

class FighterAuxBase {
public:
	FighterAuxBase();
	virtual ~FighterAuxBase() {}
	virtual void *returnZeroStub2(void *);
};

class FighterAux : public FighterAuxBase {
public:
	uint8 unk0004[4];
	float power;
	float money;
	float strength;
	int unk0014;
	GameObject *owner;

	FighterAux(GameObject *);
	static FighterAux *create(GameObject *);
};

class FightArbiterBase {
public:
	FightArbiterBase();
	virtual ~FightArbiterBase() {}
	virtual Character *resolve(Character *a, Character *b) = 0;
};

class FightArbiter : public FightArbiterBase {
public:
	void *owner;
	Character *winner;
	int unk0010;
	int unk0014;
	int unk0018;

	FightArbiter(void *);
	static FightArbiter *create(void *);
	Character *resolve(Character *a, Character *b);
};

class EnergySample {
public:
	float level;
	Sound *sample;
	float unk08;
	float unk0C;
};

class EnergySampleList {
public:
	EnergySample samples[8];
	int32 count;
	int unk84;
	int unk88;
	int unk8C;
	float unk90;

	EnergySampleList();
};

class Character : public NamedNode {
public:
	char nickname[32];
	uint32 flags;
	Entity *entity;
	void *animRecords;
	Layer *faceLayer;
	Layer *bodyLayer;
	void *filmTextures[8];
	int filmFrames[8];
	int faceIndex;
	void *faceSequence;
	void *faceSequences[16];
	int faceSelected;
	int morphIndex;
	int32 morphCountdown;
	int morphDuration;
	int morphFrom;
	int morphTo;
	void *morphSequence;
	void *morphSequences[16];
	int morphSelected;
	SpeechPanel *speechPanel;
	SpeechIcon *speechIcon;
	int state;
	int startAnimIndex;
	AnimSlot *slots;
	Vec3 position;
	Vec3 lastGoodPosition;
	Vec3 previousPosition;
	Vec3 snapshotPosition;
	float breath;
	uint8 unk0190[8];
	int controlType;
	NamedList animSets;
	Fighter *fighter;
	Room *room;
	uint8 unk01B8[4];
	NamedList objects;
	GameObject *roomObjects;
	GameObject *currentObject;
	GameObject *usedObject;
	int idleTicks;
	uint8 unk01E0[4];
	int unk01E4;
	int waypointIndex;
	int32 waypointCount;
	FighterAux *fighterAux;
	Vec3 *waypoints;
	AnimSet *animSet;
	AnimSet *pendingAnimSet;
	Vec3 tickStartPosition;
	Vec3 combatPosition;
	int pushing;
	Vec3 combatVector;
	int autoWalk;
	float energy;
	float maxEnergy;
	float healthCriticalLevel;
	int lastAnimIndex;
	int32 sampleCount;
	Sound *samples[16];
	int32 sayCount;
	int sayReadIndex;
	int sayWriteIndex;
	char sayText[20][1024];
	int sayArg[20];
	int faceFilm;
	int unk52E0;
	int lastStepKey;
	uint8 unk52E8[100];
	int unk534C;
	char *sayCurrentText;
	char *sayShownText;
	int *sayEntries;
	int sayTicks;
	int unk5360;
	uint32 speechColor;
	float speechScale;
	TextTable textTable;
	Interface *interfaceObject;
	NamedList dialogs;
	Dialog *currentDialog;
	int dialogHidden;
	int *dialogTicksRef;
	DialogSentence *currentSentence;
	Inventory inventory;
	ScriptCode initializeCode;
	int timerHook;
	int specialStandbyIndex;
	Entity *lightOnTop;
	float takeABreathStart;
	float takeABreathMax;
	float takeABreathIncRun;
	float takeABreathIncRest;
	int32 sensorCounterA;
	int32 sensorCounterB;
	int sensorState;
	Polygon *pathPoly;
	int sensorAnimIndex;
	NamedList triggerList;
	int32 triggerCount;
	GameObject *triggerObjects[256];
	int objectScriptRunning;
	int triggerScriptRunning;
	float sensorAngle;
	AnimSet *lastParsedAnimSet;
	float cameraFactor;
	float distanceToMain;
	ScriptCode controlCode;
	int walkSlot;
	int seesMain;
	int turnPending;
	Vec3 walkTarget;
	int nextState;
	int unk5A24;
	int32 attackPauseCounter;
	int32 attackDelayCounter;
	int32 jumpDelayCounter;
	int attackPauseMin;
	int attackPauseMax;
	int32 attackPauseLengthMin;
	int32 attackPauseLengthMax;
	int attackDelayMin;
	int attackDelayMax;
	int attackJumpMin;
	int attackJumpMax;
	int jumpDelayMin;
	int jumpDelayMax;
	float addJumpRange;
	float jumpLength;
	float baseJumpLength;
	Vec3 lastPosition;
	float powerMul;
	Character *lastAttacker;
	Vec3 clickPoint;
	float collisionRange;
	float attackRange;
	float pathRange;
	float runPathIncAngle;
	int inMainRoomZone;
	int pushFrames;
	float pushStep;
	Vec3 pushDirection;
	int deadTimer;
	Vec3 backstep;
	int32 pushingCount;
	uint8 unk5AC4[4];
	Vec3 pushAccumulated;
	EnergySampleList *energyLevels;
	float addEnergy;
	int addEnergyTicks;
	int attackKeyAccepted;
	int attackReactionLimit;
	int noJump;
	int standbyTicksMin;
	int standbyTicksRange;
	int nextStandbyTime;
	int aggressive;
	Vec3 startPosition;
	float skipHitSample;
	float skipHitJump;
	int noCameraReset;

	Character();
	~Character();
	void updateCpu();
	int updateCpuAfterAnimation();
	void updatePlayer(int unused);
	int updatePlayerAfterAnimation();
	int alwaysFalse();
	int parseFromText(void *engine, const char *text);
	int matchesFlagKeywords(const char *keywords);
	float distanceToTargetPosition(Character *other);
	int parse(World *world, void *stream, const char *name, int isNew, int fromMemory);
	void setFlag(int mask, int set);
	int updateStepEvents();
	int collidesWithCharacters();
	int collidesWithObjectRanges();
	int isPointInsideRoom(Vec3 pos);
	int collide(int *blockedByRange);
	void updateControl(int);
	void updateControlAfterAnimation();
	void updateSensorSetVisibility(NamedList *, int);
	void hideSensorSet(NamedList *);
	int turnToward(float, float, float);
	int walkToward(int, float, float, float);
	int turnTowardLimited(float, float, float, float);
	int startPath(float, float, float, int);
	int startPathFromPolygon(Polygon *);
	int canSee(Character *);
	int setPlace(Room *);
	int scanObjects(int);
	void selectMorphList(int);
	void selectFaceList(int);
	void stopSay();
	int clearSayQueue(int);
	int say(char *, int, int, int);
	int examineOrOperateObject(GameObject *, int, int);
	int runTriggerScripts(int);
	int setAnimSet(AnimSet *);
	int placeAlongVector(Shape *);
	int setYInterpolatedOnVector(Shape *);
	int setYFromShape(Shape *);
	int setPosition(float, float, float, int);
	void updateEnergy();
	int sideTowards(Character *);
	int playFirstAnim();
	void destroyOwnedObjects();
	int startPushAway();
	GameObject *findObject(const char *name);
	int startDialog(char *);
	int setDialogTextFromTextTable(char *, int, char *, int);
	Vec3 *getDialogLookPoint(Vec3 *out, int *flag);
	Dialog *runDialog(World *world);
	static int crossPortal(Character *);
};

class CharacterCombat {
public:
	ZeroComicoEngine *engine;
	E3d::ParticleSystem *hitPartsParticles1;
	E3d::ParticleSystem *hitPartsParticles2;
	E3d::Vec3 *hitSkizzoForce;
	int hitPartCacheStarted;

	CharacterCombat(ZeroComicoEngine *engine);
	int findHitParts();
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_CHARACTER_H
