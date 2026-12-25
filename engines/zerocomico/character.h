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

#include "zerocomico/audio_film.h"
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
class SensorDef;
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

	Fighter(Character *fighterOwner);
	static Fighter *create(Character *fighterOwner);
	int awardOne(GameObject *object);
	int awardTwoAndCounter(GameObject *object);
	int levelUp(float amount);
	int addExperience(float amount);
	int addPower(float amount);
	int addCounter(float amount);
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

	FighterAux(GameObject *auxOwner);
	static FighterAux *create(GameObject *auxOwner);
};

class FightArbiterBase {
public:
	int unk0004;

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

	FightArbiter(void *arbiterOwner);
	static FightArbiter *create(void *arbiterOwner);
	Character *resolve(Character *a, Character *b);
};

class EnergySample {
public:
	float level;
	Sound *sample;
	float intervalFrom;
	float intervalTo;
};

class EnergySampleList {
public:
	EnergySample samples[8];
	int32 count;
	int32 tickCounter;
	int32 intervalTicks;
	Sound *currentSample;
	float lastEnergy;

	EnergySampleList();
};

class Character : public NamedNode {
public:
	char nickname[32];
	uint32 flags;
	Entity *entity;
	AnimTableEntry *animRecords;
	Layer *faceLayer;
	Layer *bodyLayer;
	E3d::FlcPlayer *filmTextures[8];
	int filmFrames[8];
	int faceIndex;
	GenericArray *faceSequence;
	GenericArray *faceSequences[16];
	int faceSelected;
	int morphIndex;
	int32 morphCountdown;
	int morphDuration;
	int morphFrom;
	int morphTo;
	GenericArray *morphSequence;
	GenericArray *morphSequences[16];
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
	SpeechEntry *sayEntries;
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
	SensorDef *sensorCounterA;
	SensorDef *sensorCounterB;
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
	int parseFromText(void *engineWorld, const char *text);
	int matchesFlagKeywords(const char *keywords);
	float distanceToTargetPosition(Character *other);
	int parse(World *world, void *source, const char *characterName, int isNew, int fromMemory);
	void setFlag(int mask, int set);
	int updateStepEvents();
	int collidesWithCharacters();
	int collidesWithObjectRanges();
	int isPointInsideRoom(Vec3 pos);
	int collide(int *blockedByRange);
	void updateControl(int unused);
	void updateControlAfterAnimation();
	void updateSensorSetVisibility(NamedList *events, int limit);
	void hideSensorSet(NamedList *events);
	int turnToward(float x, float y, float z);
	int walkToward(int slot, float x, float y, float z);
	int turnTowardLimited(float x, float y, float z, float limit);
	int startPath(float x, float y, float z, int extraPoints);
	int startPathFromPolygon(Polygon *polygon);
	int canSee(Character *other);
	int setPlace(Room *newRoom);
	int scanObjects(int unused);
	void selectMorphList(int index);
	void selectFaceList(int index);
	void stopSay();
	int clearSayQueue(int keepOverlay);
	int say(char *text, int unused, int force, int arg);
	void drawSayOverlay();
	int examineOrOperateObject(GameObject *object, int examine, int unused);
	int runTriggerScripts(int unused);
	int setAnimSet(AnimSet *newAnimSet);
	int placeAlongVector(Shape *shape);
	int setYInterpolatedOnVector(Shape *shape);
	int setYFromShape(Shape *shape);
	int setPosition(float x, float y, float z, int useAnimStart);
	void updateEnergy();
	int sideTowards(Character *other);
	int playFirstAnim();
	void destroyOwnedObjects();
	int startPushAway();
	GameObject *findObject(const char *objectName);
	int startDialog(char *dialogName);
	int setDialogTextFromTextTable(char *dialogName, int index, char *tableName, int line);
	Vec3 *getDialogLookPoint(Vec3 *out, int *flag);
	Dialog *runDialog(World *world);
	static void crossPortal(Character *character);
};

class CharacterCombat {
public:
	ZeroComicoEngine *engine;
	E3d::ParticleSystem *hitPartsParticles1;
	E3d::ParticleSystem *hitPartsParticles2;
	E3d::Vec3 *hitSkizzoForce;
	int hitPartCacheStarted;
	int collisionEnabled;
	Layer *sayOverlay;
	TextTable *textTableStandBy;
	TextTable *textTableNullExamineDo;
	TextTable *textTableNullExamineWithObj;
	int idleTicks;
	int prevExamineKey;
	int prevDoKey;
	int prevWeaponKey;
	int prevMouseButton;
	int dialogStartPending;
	float dialogKeyboardMode;
	int dialogKeyboardActive;
	int dialogSelection;
	int dialogPrevUpKey;
	int dialogPrevDownKey;

	CharacterCombat(ZeroComicoEngine *owner);
	int findHitParts();
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_CHARACTER_H
