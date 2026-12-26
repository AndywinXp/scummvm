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
class SensorDef;
class Shape;
class Sound;
class TextStream;
class World;
class ZeroComicoEngine;
struct SpeechEntry;

class FighterBase {
public:
	FighterBase();
	virtual ~FighterBase() {}
};

class Fighter : public FighterBase {
public:
	float _experience;
	float _power;
	float _weaponSkill;
	float _agility;
	float _money;
	int32 _gainCounterA;
	int32 _gainCounterB;
	int32 _powerCounter;
	int32 _counter;
	Character *_owner;

	Fighter(Character *fighterOwner);
	static Fighter *create(Character *fighterOwner);
	int awardOne();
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
};

class FighterAux : public FighterAuxBase {
public:
	float _power;
	float _money;
	float _strength;
	GameObject *_owner;

	FighterAux(GameObject *auxOwner);
	static FighterAux *create(GameObject *auxOwner);
};

class FightArbiterBase {
public:
	FightArbiterBase();
	virtual ~FightArbiterBase() {}
	virtual Character *resolve(Character *characterA, Character *characterB) = 0;
};

class FightArbiter : public FightArbiterBase {
public:
	void *_owner;
	Character *_winner;

	FightArbiter(void *arbiterOwner);
	static FightArbiter *create(void *arbiterOwner);
	Character *resolve(Character *characterA, Character *characterB) override;

private:
	ZeroComicoEngine *_engine;
};

class EnergySample {
public:
	float _level = 0.0f;
	Sound *_sample = nullptr;
	float _intervalFrom = 0.0f;
	float _intervalTo = 0.0f;
};

class EnergySampleList {
public:
	EnergySample _samples[8];
	int32 _count;
	int32 _tickCounter;
	int32 _intervalTicks;
	Sound *_currentSample;
	float _lastEnergy;

	EnergySampleList();
};

class Character : public NamedNode {
public:
	char _nickname[32];
	uint32 _flags;
	Entity *_entity;
	AnimTableEntry *_animRecords;
	Layer *_faceLayer;
	Layer *_bodyLayer;
	E3d::FlcPlayer *_filmTextures[8];
	int _filmFrames[8];
	int _faceIndex;
	GenericArray *_faceSequence;
	GenericArray *_faceSequences[16];
	int _faceSelected;
	int _morphIndex;
	int32 _morphCountdown;
	int _morphDuration;
	int _morphFrom;
	int _morphTo;
	GenericArray *_morphSequence;
	GenericArray *_morphSequences[16];
	int _morphSelected;
	SpeechPanel *_speechPanel;
	SpeechIcon *_speechIcon;
	int _state;
	int _startAnimIndex;
	AnimSlot *_slots;
	Vec3 _position;
	Vec3 _lastGoodPosition;
	Vec3 _previousPosition;
	Vec3 _snapshotPosition;
	float _breath;
	int _controlType;
	NamedList _animSets;
	Fighter *_fighter;
	Room *_room;
	NamedList _objects;
	GameObject *_roomObjects;
	GameObject *_currentObject;
	GameObject *_usedObject;
	int _idleTicks;
	int _waypointIndex;
	int32 _waypointCount;
	FighterAux *_fighterAux;
	Vec3 *_waypoints;
	AnimSet *_animSet;
	AnimSet *_pendingAnimSet;
	Vec3 _tickStartPosition;
	Vec3 _combatPosition;
	int _pushing;
	Vec3 _combatVector;
	int _autoWalk;
	float _energy;
	float _maxEnergy;
	float _healthCriticalLevel;
	int _lastAnimIndex;
	int32 _sampleCount;
	Sound *_samples[16];
	int32 _sayCount;
	int _sayReadIndex;
	int _sayWriteIndex;
	char _sayText[20][1024];
	int _sayArg[20];
	int _faceFilm;
	int _lastStepKey;
	char *_sayCurrentText;
	char *_sayShownText;
	SpeechEntry *_sayEntries;
	int _sayTicks;
	uint32 _speechColor;
	float _speechScale;
	TextTable _textTable;
	Interface *_interfaceObject;
	NamedList _dialogs;
	Dialog *_currentDialog;
	int _dialogHidden;
	int *_dialogTicksRef;
	DialogSentence *_currentSentence;
	Inventory _inventory;
	ScriptCode _initializeCode;
	int _timerHook;
	int _specialStandbyIndex;
	Entity *_lightOnTop;
	float _takeABreathStart;
	float _takeABreathMax;
	float _takeABreathIncRun;
	float _takeABreathIncRest;
	SensorDef *_lastHitSensor;
	SensorDef *_lastTargetSensor;
	int _sensorState;
	Polygon *_pathPoly;
	int _sensorAnimIndex;
	NamedList _triggerList;
	int32 _triggerCount;
	GameObject *_triggerObjects[256];
	int _objectScriptRunning;
	int _triggerScriptRunning;
	float _sensorAngle;
	AnimSet *_lastParsedAnimSet;
	float _cameraFactor;
	float _distanceToMain;
	ScriptCode _controlCode;
	int _walkSlot;
	int _seesMain;
	int _turnPending;
	Vec3 _walkTarget;
	int _nextState;
	int32 _attackPauseCounter;
	int32 _attackDelayCounter;
	int32 _jumpDelayCounter;
	int _attackPauseMin;
	int _attackPauseMax;
	int32 _attackPauseLengthMin;
	int32 _attackPauseLengthMax;
	int _attackDelayMin;
	int _attackDelayMax;
	int _attackJumpMin;
	int _attackJumpMax;
	int _jumpDelayMin;
	int _jumpDelayMax;
	float _addJumpRange;
	float _jumpLength;
	float _baseJumpLength;
	Vec3 _lastPosition;
	float _powerMul;
	Character *_lastAttacker;
	Vec3 _clickPoint;
	float _collisionRange;
	float _attackRange;
	float _pathRange;
	float _runPathIncAngle;
	int _inMainRoomZone;
	int _pushFrames;
	float _pushStep;
	Vec3 _pushDirection;
	int _deadTimer;
	Vec3 _backstep;
	int32 _pushingCount;
	Vec3 _pushAccumulated;
	EnergySampleList *_energyLevels;
	float _addEnergy;
	int _addEnergyTicks;
	int _attackKeyAccepted;
	int _attackReactionLimit;
	int _noJump;
	int _standbyTicksMin;
	int _standbyTicksRange;
	int _nextStandbyTime;
	int _aggressive;
	Vec3 _startPosition;
	float _skipHitSample;
	float _skipHitJump;
	int _noCameraReset;

	Character();
	~Character() override;
	void updateCpu();
	int updateCpuAfterAnimation();
	void updatePlayer();
	int updatePlayerAfterAnimation();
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
	void updateControl();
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
	int scanObjects();
	void selectMorphList(int index);
	void selectFaceList(int index);
	void stopSay();
	int clearSayQueue(int keepOverlay);
	int say(char *text, int force, int keepObjectsActive);
	void drawSayOverlay();
	int examineOrOperateObject(GameObject *object, int examine);
	int runTriggerScripts();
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
	Dialog *runDialog();
	static void crossPortal(Character *character);

private:
	ZeroComicoEngine *_engine;

	bool isActionDown(int action);
	void placeDialogCamera(Vec3 *cameraPosition, Vec3 *lookPoint);
	void setSpeechSpritesVisible(int visible);
	void playStateAnim(int animIndex, int newState);
	void playAttackAnim(int slotIndex, bool useByteList);
};

class CharacterCombat {
public:
	ZeroComicoEngine *_engine;
	E3d::ParticleSystem *_hitPartsParticles1;
	E3d::ParticleSystem *_hitPartsParticles2;
	E3d::Vec3 *_hitSkizzoForce;
	int _hitPartCacheStarted;
	int _collisionEnabled;
	Layer *_sayOverlay;
	TextTable *_textTableStandBy;
	TextTable *_textTableNullExamineDo;
	TextTable *_textTableNullExamineWithObj;
	int _idleTicks;
	int _prevExamineKey;
	int _prevDoKey;
	int _prevWeaponKey;
	int _prevMouseButton;
	int _dialogStartPending;
	float _dialogKeyboardMode;
	int _dialogKeyboardActive;
	int _dialogSelection;
	int _dialogPrevUpKey;
	int _dialogPrevDownKey;

	CharacterCombat(ZeroComicoEngine *owner);
	int findHitParts();
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_CHARACTER_H
