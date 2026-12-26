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

#include "common/scummsys.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "zerocomico/anim_set.h"
#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

static const double kWalkEpsilon = 0.001;
static const double kPi = 3.141592653589793;
static const float kFloatPi = 3.14159265f;
static const double kHalfPi = (double)1.5707964f;

enum KeyActionIndex {
	kActionExamine = 0,
	kActionOperate = 1,
	kActionCameraUp = 2,
	kActionCameraDown = 3,
	kActionCameraReset = 4,
	kActionTurnLeft = 5,
	kActionTurnRight = 6,
	kActionStrafeLeft = 7,
	kActionStrafeRight = 8,
	kActionAdditionalStrafeLeft = 9,
	kActionAdditionalStrafeRight = 10,
	kActionWalk = 11,
	kActionBackstep = 12,
	kActionRun = 13,
	kActionRunOther = 14,
	kActionInventory = 17,
	kActionAttackUp = 22,
	kActionAttackMid = 23,
	kActionAttackDown = 24,
	kActionParry = 25,
	kActionTurnRightCombat = 26,
	kActionTurnLeftCombat = 27,
	kActionStepFrontCombat = 28,
	kActionStepBackCombat = 29,
	kActionStepBackCombatOther = 30,
	kActionCombat = 32,
	kActionHelp = 35
};

enum CharacterFlag {
	kFlagLookAt = 0x1,
	kFlagCollision = 0x2,
	kFlagAlive = 0x4,
	kFlagCastShadows = 0x8,
	kFlagVisible = 0x10,
	kFlagDie = 0x20,
	kFlagFixed = 0x40,
	kFlagStayCombat = 0x80
};

static const int kObjectScanAutoCameraOnly = 0;
static const int kDialogAnswerRepeatable = 1;
static const int kDialogAnswerEndsDialog = 2;
static const int kDialogAnswerUsed = 4;
static const int kDialogAnswerColor = 2662650;
static const int kDialogAnswerSelectedColor = 0xFFFFFF;

bool Character::isActionDown(int action) {
	KeyInput *keys = _engine->_keyInput;

	return (keys->_keyState[keys->_actions[action]._scanCode] & kKeyDownMask) != 0;
}

static void playStateAnim(Character *character, int animIndex, int newState) {
	Vec3 current;

	character->_entity->playAnim(animIndex, 0);
	character->_state = newState;
	character->_lastStepKey = -1;
	character->_entity->getVector(&current, 0);
	current._y = character->_position._y + character->_combatVector._y;
	character->_entity->setVector(&current, 0);
	character->_lastPosition = current;
}

static void playAttackAnim(Character *character, int slotIndex, bool useByteList) {
	AnimSlot *slot = &character->_slots[slotIndex];
	int which;

	if (useByteList && slot->_byteListLen) {
		which = slot->_byteList[(int)slot->_byteListPos];

		if (which < 0 || which >= 2) {
			warning("Character::updatePlayer(): attack list entry %d is out of range", which);

			which = 0;
		}

		playStateAnim(character, slot->_animIndex[which], slotIndex);

		if (slot->_byteListPos + 1 >= slot->_byteListLen) {
			slot->_byteListPos = 0;
		} else {
			++slot->_byteListPos;
		}

		return;
	}

	which = slot->_current;

	if (which < 0 || which >= 2) {
		warning("Character::updatePlayer(): attack animation %d is out of range", which);

		which = 0;
	}

	playStateAnim(character, slot->_animIndex[which], slotIndex);

	if (slot->_current + 1 >= slot->_count) {
		slot->_current = 0;
	} else {
		++slot->_current;
	}
}

void Character::placeDialogCamera(Vec3 *cameraPosition, Vec3 *lookPoint) {
	World *world = &_engine->_world;

	world->_dialogCameraEntity->setVector(cameraPosition, 0);
	world->_dialogCameraEntity->setVector(lookPoint, 1);
	world->_currentCameraEntity = world->_dialogCameraEntity;
	world->_scene->setCamera(world->_dialogCameraEntity);
	world->updateCamera(world->_mainCharacter, 3);
}

void Character::setSpeechSpritesVisible(int visible) {
	if (_animSet && _animSet->_speechPanel) {
		_animSet->_speechPanel->setVisible(visible);
	} else if (!_animSet && _speechPanel) {
		_speechPanel->setVisible(visible);
	}

	if (_animSet && _animSet->_speechIcon) {
		if (visible) {
			_engine->_interfaceSpan->updateIconSprites();
		}

		_animSet->_speechIcon->setVisible(visible);
	} else if (!_animSet && _speechIcon) {
		if (visible) {
			_engine->_interfaceSpan->updateIconSprites();
		}

		_speechIcon->setVisible(visible);
	}
}

FighterBase::FighterBase() {
}

Fighter::Fighter(Character *fighterOwner) : _experience(1.0f), _power(1.0f), _weaponSkill(1.0f), _agility(1.0f), _money(5.0f), _gainCounterA(0), _gainCounterB(0), _powerCounter(0), _counter(0), _owner(fighterOwner) {
}

Fighter *Fighter::create(Character *fighterOwner) {
	return new Fighter(fighterOwner);
}

int Fighter::awardOne() {
	addExperience(1.0f);

	return 1;
}

int Fighter::awardTwoAndCounter(GameObject *object) {
	addExperience(2.0f);

	if (object->_fighterAux->_power != 0.0f) {
		addCounter(1.0f);
	}

	return 1;
}

int Fighter::levelUp(float amount) {
	addExperience(amount);
	addPower(amount);
	_weaponSkill = amount + _weaponSkill;
	_agility = amount + _agility;

	return 1;
}

int Fighter::addExperience(float amount) {
	_experience = amount + _experience;

	if (amount >= 0.0f) {
		_gainCounterA = (int32)(int64)(float)((double)_gainCounterA + amount);
		_gainCounterB = (int32)(int64)(float)((double)_gainCounterB + amount);

		if (_gainCounterA > 10) {
			_gainCounterA -= 10;
			levelUp(1.0f);
		}

		if (_gainCounterB >= 30) {
			_gainCounterB -= 30;
			levelUp(5.0f);
		}
	}

	return 1;
}

int Fighter::addPower(float amount) {
	_power = amount + _power;
	_powerCounter = (int32)(int64)(float)((double)_powerCounter + amount);

	if (_powerCounter >= 10) {
		_powerCounter -= 10;
		_agility = _agility + 2.0f;
	}

	return 1;
}

int Fighter::addCounter(float amount) {
	_counter = (int32)(int64)(float)((double)_counter + amount);

	if (_counter >= 50) {
		_powerCounter -= 50;
		_weaponSkill = _weaponSkill + 1.0f;
	}

	return 1;
}

int Fighter::awardDraw() {
	addExperience(5.0f);
	_weaponSkill = _weaponSkill + 3.0f;

	return 1;
}

float Fighter::getTotal() {
	return _experience + _power + _weaponSkill + _agility;
}

FighterAuxBase::FighterAuxBase() {
}

FighterAux::FighterAux(GameObject *auxOwner) : _power(0.0f), _money(0.0f), _strength(0.0f), _owner(auxOwner) {
}

FighterAux *FighterAux::create(GameObject *auxOwner) {
	return new FighterAux(auxOwner);
}

FightArbiterBase::FightArbiterBase() {
}

FightArbiter::FightArbiter(void *arbiterOwner) : _owner(arbiterOwner), _winner(nullptr), _engine(g_engine) {
}

FightArbiter *FightArbiter::create(void *arbiterOwner) {
	return new FightArbiter(arbiterOwner);
}

Character *FightArbiter::resolve(Character *characterA, Character *characterB) {
	if (!characterA || !characterB) {
		return nullptr;
	}

	Fighter *fighterA = characterA->_fighter;
	Fighter *fighterB = characterB->_fighter;
	float totalA = fighterA->getTotal();
	float totalB = fighterB->getTotal();
	Character *winnerCharacter;
	Character *loserCharacter;

	if (totalA == totalB) {
		winnerCharacter = nullptr;
		loserCharacter = nullptr;
	} else if (totalA <= totalB) {
		winnerCharacter = characterB;
		loserCharacter = characterA;
	} else {
		winnerCharacter = characterA;
		loserCharacter = characterB;
	}

	if (winnerCharacter || loserCharacter) {
		_engine->_world._fightArbiter->_winner = winnerCharacter;

		return winnerCharacter;
	}

	fighterA->awardDraw();
	fighterB->awardDraw();
	_engine->_world._fightArbiter->_winner = nullptr;

	return nullptr;
}

EnergySampleList::EnergySampleList() : _count(0), _tickCounter(0), _intervalTicks(70), _currentSample(nullptr), _lastEnergy(1.0e37f) {
	for (int i = 0; i < 8; ++i) {
		_samples[i]._level = 0.0f;
		_samples[i]._sample = nullptr;
		_samples[i]._intervalFrom = 0.0f;
		_samples[i]._intervalTo = 0.0f;
	}
}

CharacterCombat::CharacterCombat(ZeroComicoEngine *owner) : _engine(owner), _hitPartsParticles1(nullptr), _hitPartsParticles2(nullptr), _hitSkizzoForce(nullptr), _hitPartCacheStarted(0), _collisionEnabled(1),
	_sayOverlay(nullptr), _textTableStandBy(nullptr), _textTableNullExamineDo(nullptr), _textTableNullExamineWithObj(nullptr), _idleTicks(0), _prevExamineKey(0), _prevDoKey(0), _prevWeaponKey(0), _prevMouseButton(0),
	_dialogStartPending(1), _dialogKeyboardMode(-1.0f), _dialogKeyboardActive(0), _dialogSelection(0), _dialogPrevUpKey(0), _dialogPrevDownKey(0) {
}

int CharacterCombat::findHitParts() {
	if (!_hitPartCacheStarted) {
		_hitPartsParticles1 = _engine->_world._scene->findParticlesByName("hit_HumanParts01");

		if (!_hitPartsParticles1) {
			return 0;
		}

		_hitPartsParticles2 = _engine->_world._scene->findParticlesByName("hit_HumanParts02");

		if (!_hitPartsParticles2) {
			return 0;
		}

		_hitSkizzoForce = _engine->_world._scene->findPhysicsForce("hit_Skizzo");

		if (!_hitSkizzoForce) {
			return 0;
		}

		_hitPartCacheStarted = 1;
	}

	return _hitPartCacheStarted;
}

Character::Character() : _engine(g_engine) {
	_nickname[0] = 0;
	_name[0] = 0;
	_flags = kFlagAlive | kFlagVisible;
	_entity = nullptr;
	_animRecords = nullptr;
	_faceLayer = nullptr;
	_bodyLayer = nullptr;
	memset(_filmTextures, 0, sizeof(_filmTextures));
	memset(_filmFrames, 0, sizeof(_filmFrames));
	_faceIndex = 0;
	_faceSequence = nullptr;
	memset(_faceSequences, 0, sizeof(_faceSequences));
	_faceSelected = 0;
	_morphIndex = 0;
	_morphCountdown = 0;
	_morphDuration = 0;
	_morphFrom = 0;
	_morphTo = 0;
	_morphSequence = nullptr;
	memset(_morphSequences, 0, sizeof(_morphSequences));
	_morphSelected = 0;
	_speechPanel = nullptr;
	_speechIcon = nullptr;
	_state = 0;
	_startAnimIndex = -1;
	_slots = nullptr;
	_breath = 0.0f;
	_controlType = 2;
	_fighter = Fighter::create(this);
	_room = nullptr;
	_roomObjects = nullptr;
	_currentObject = nullptr;
	_usedObject = nullptr;
	_idleTicks = 0;
	_waypointIndex = 0;
	_waypointCount = 0;
	_fighterAux = nullptr;
	_waypoints = nullptr;
	_animSet = nullptr;
	_pendingAnimSet = nullptr;
	_tickStartPosition = Vec3(0.0f, 0.0f, 0.0f);
	_pushing = 0;
	_combatVector = Vec3(0.0f, 0.0f, 0.0f);
	_autoWalk = 0;
	_maxEnergy = 100.0f;
	_energy = _maxEnergy;
	_healthCriticalLevel = 0.30000001f;
	_lastAnimIndex = -1;
	_sampleCount = 0;

	for (int i = 0; i < 16; ++i) {
		_samples[i] = nullptr;
	}

	_sayCount = 0;
	_sayReadIndex = -1;
	_sayWriteIndex = -1;
	memset(_sayText, 0, sizeof(_sayText));
	memset(_sayArg, 0, sizeof(_sayArg));
	_faceFilm = 2;
	_lastStepKey = -1;
	_sayCurrentText = nullptr;
	_sayShownText = nullptr;
	_sayEntries = nullptr;
	_sayTicks = 0;
	_speechColor = 16776960;
	_speechScale = 0.0f;
	_interfaceObject = nullptr;
	_currentDialog = nullptr;
	_dialogHidden = 0;
	_dialogTicksRef = nullptr;
	_currentSentence = nullptr;
	_timerHook = 0;
	_specialStandbyIndex = 0;
	_lightOnTop = nullptr;
	_takeABreathStart = 0.0f;
	_takeABreathMax = 0.0f;
	_takeABreathIncRun = 0.0f;
	_takeABreathIncRest = 0.0f;
	_lastHitSensor = 0;
	_lastTargetSensor = 0;
	_sensorState = -1;
	_pathPoly = nullptr;
	_sensorAnimIndex = 0;
	_triggerCount = 0;
	memset(_triggerObjects, 0, sizeof(_triggerObjects));
	_objectScriptRunning = 0;
	_triggerScriptRunning = 0;
	_sensorAngle = 0.0f;
	_lastParsedAnimSet = nullptr;
	_cameraFactor = 0.51999998f;
	_distanceToMain = 0.0f;
	_walkSlot = 10;
	_seesMain = 0;
	_turnPending = 1;
	_nextState = -1;
	_attackPauseCounter = 0;
	_attackDelayCounter = 0;
	_jumpDelayCounter = 0;
	_attackPauseMin = 4;
	_attackPauseMax = 7;
	_attackPauseLengthMin = 50;
	_attackPauseLengthMax = 110;
	_attackDelayMin = 10;
	_attackDelayMax = 20;
	_attackJumpMin = 1;
	_attackJumpMax = 1;
	_jumpDelayMin = 0;
	_jumpDelayMax = 350;
	_addJumpRange = 0.0f;
	_jumpLength = 0.34999999f;
	_baseJumpLength = 0.094999999f;
	_powerMul = 1.0f;
	_lastAttacker = nullptr;
	_collisionRange = 0.28f;
	_attackRange = 0.69999999f;
	_pathRange = 3.0f;
	_runPathIncAngle = 0.06981317f;
	_inMainRoomZone = 0;
	_pushFrames = 0;
	_pushStep = 1.0f;
	_deadTimer = 0;
	_pushingCount = 0;
	_energyLevels = nullptr;
	_addEnergy = -1.0f;
	_addEnergyTicks = 0;
	_attackKeyAccepted = 0;
	_attackReactionLimit = 3;
	_noJump = 0;
	_standbyTicksMin = (int)(int64)(float)(11.0 * _engine->_gameTick->_ticksPerSecond);
	_standbyTicksRange = (int)(int64)(float)(6.0 * _engine->_gameTick->_ticksPerSecond);
	_nextStandbyTime = (int)(int64)(float)(_engine->frand() * (double)_standbyTicksRange) + _standbyTicksMin;
	_aggressive = 0;
	_skipHitSample = 2.0f;
	_skipHitJump = -1.0f;
	_noCameraReset = 0;
}

Character::~Character() {
}

int Character::parseFromText(void *engineWorld, const char *text) {
	return parse(static_cast<World *>(engineWorld), const_cast<char *>(text), nullptr, 0, 1);
}

int Character::matchesFlagKeywords(const char *keywords) {
	static const struct {
		const char *keyword;
		uint32 mask;
	} flagKeywords[] = {
		{ "LookAt", kFlagLookAt },
		{ "Collision", kFlagCollision },
		{ "Alive", kFlagAlive },
		{ "CastShadows", kFlagCastShadows },
		{ "Visible", kFlagVisible },
		{ "Die", kFlagDie },
		{ "Fixed", kFlagFixed },
		{ "StayCombat", kFlagStayCombat },
		{ "!LookAt", kFlagLookAt },
		{ "!Collision", kFlagCollision },
		{ "!Alive", kFlagAlive },
		{ "!CastShadows", kFlagCastShadows },
		{ "!Visible", kFlagVisible },
		{ "!Die", kFlagDie },
		{ "!Fixed", kFlagFixed },
		{ "!StayCombat", kFlagStayCombat }
	};

	TextStream memoryStream(_engine->_textContext);
	char token[1024];
	int result = 0;

	memoryStream.openMemory(keywords, -1);

	while (memoryStream.getToken(token) >= 0) {
		for (uint i = 0; i < ARRAYSIZE(flagKeywords); ++i) {
			if (scumm_stricmp(token, flagKeywords[i].keyword) == 0) {
				if (i < 8) {
					result |= _flags & flagKeywords[i].mask;
				} else {
					result |= (_flags & flagKeywords[i].mask) == 0;
				}

				break;
			}
		}
	}

	return result;
}

float Character::distanceToTargetPosition(Character *other) {
	if (!other) {
		return -1.0f;
	}

	Vec3 ownPosition;
	Vec3 otherPosition;
	Vec3 difference;

	_entity->getVector(&ownPosition, 0);
	otherPosition = other->_lastPosition;
	ownPosition._y = otherPosition._y;

	return (float)Vec3::length(Vec3::subtract(&difference, &ownPosition, &otherPosition));
}

void Character::setFlag(int mask, int set) {
	if (set) {
		_flags |= mask;
	} else {
		_flags &= ~mask;
	}
}

int Character::updateStepEvents() {
	if (_engine->_lucifer->_enabled3D) {
		if (_entity && !_entity->testFlag(32)) {
			return 0;
		}

		int unusedFrame;
		int animPosition = _entity->getAnimPosition(&unusedFrame);

		if (_lastAnimIndex != animPosition) {
			_animSet->_stepEvents.seek(animPosition, 0);
			_lastAnimIndex = animPosition;
			unusedFrame = 0;
		}

		int sampleSlot;
		int nextSample = _animSet->_stepEvents.nextSample(&sampleSlot);

		if (nextSample == -2) {
			_lastAnimIndex = -1;
		} else if (nextSample != -1 && nextSample >= 0 && nextSample < 16 && _samples[nextSample]) {
			_samples[nextSample]->playPositioned(0, 2, _entity);
		}
	}

	return 1;
}

int Character::collidesWithCharacters() {
	World *world = &_engine->_world;
	Vec3 ownPosition;
	int blocked = 0;

	_entity->getVector(&ownPosition, 0);

	for (Character *other = static_cast<Character *>(world->_characters._first); other; other = static_cast<Character *>(other->_next)) {
		if (other->_state != 31 && other->_state != 88 && other != this && (other->_room == _room || (this == world->_mainCharacter && other->_inMainRoomZone)) && (other->_flags & kFlagAlive) != 0 && other->_state != 64 && other->_collisionRange != 0.0f && _collisionRange != 0.0f) {
			Vec3 otherPosition;
			Vec3 difference;

			otherPosition = other->_lastGoodPosition;
			ownPosition._y = otherPosition._y;
			difference = *Vec3::subtract(&difference, &ownPosition, &otherPosition);

			float distance = (float)Vec3::length(&difference);
			float meters = other->_collisionRange + _collisionRange;

			if (_engine->metersToUnits(meters) >= distance) {
				if (other != world->_mainCharacter) {
					++_pushingCount;
					_pushAccumulated.addAssign(&otherPosition);
				}

				blocked = 1;
			}
		}
	}

	return blocked;
}

int Character::collidesWithObjectRanges() {
	Vec3 ownPosition;

	_entity->getVector(&ownPosition, 0);

	for (GameObject *object = _roomObjects; object; object = object->_nextActive) {
		if (_entity != object->_entity && (object->_flags & 1) == 0 && object->_operateRange != 0.0f && (object->_flags & 2) != 0) {
			Vec3 objectPosition;
			Vec3 difference;

			object->_entity->getVector(&objectPosition, 0);
			objectPosition._y = ownPosition._y;

			double distance = Vec3::length(Vec3::subtract(&difference, &ownPosition, &objectPosition));

			if (distance <= object->_operateRange) {
				return 1;
			}
		}
	}

	return 0;
}

int Character::isPointInsideRoom(Vec3 pos) {
	if (!_room || !_room->_currentMap) {
		warning("Character::isPointInsideRoom(): character has no room map");

		return 0;
	}

	RoomShape *outline = _room->_currentMap->getOutline();

	if (!outline->_outline.size()) {
		return 0;
	}

	Point2 point(pos._x, pos._z);

	return _room->_currentMap->_bsp.containsPoint(&point, kWalkEpsilon) == 0;
}

int Character::collide(int *blockedByRange) {
	World *world = &_engine->_world;

	if (_engine->_portalsEnabled && world->_mainCharacter == this) {
		crossPortal(this);
	}

	if (!_engine->_characterCombat->_collisionEnabled) {
		return 0;
	}

	if ((_state == 31 || _state == 88) && !_pushFrames) {
		return 0;
	}

	if (!_room || !_room->_currentMap) {
		warning("Character::collide(): character has no room map");

		*blockedByRange = collidesWithObjectRanges();

		if (collidesWithCharacters() + *blockedByRange) {
			return 1;
		}

		_entity->getVector(&_lastGoodPosition, 0);

		return 0;
	}

	RoomShape *outline = _room->_currentMap->getOutline();

	if (!outline->_outline.size()) {
		*blockedByRange = collidesWithObjectRanges();

		if (collidesWithCharacters() + *blockedByRange) {
			return 1;
		}

		_entity->getVector(&_lastGoodPosition, 0);

		return 0;
	}

	AnimTableEntry *records = static_cast<AnimTableEntry *>(_animRecords);
	float stepLength = records[_entity->getCurrentAnimIndex()].distance;

	if (stepLength == 0.0f && !_pushing && !_pushFrames) {
		return 0;
	}

	Vec3 origin;
	Vec3 forward;
	Vec3 target;
	Vec3 scaled;
	Vec3 scratch;

	_entity->getVector(&origin, 0);
	_entity->getForwardVector(&forward);

	if (isActionDown(kActionBackstep)) {
		target = *Vec3::subtract(&scratch, &origin, Vec3::scale(&scaled, &forward, _engine->metersToUnits(0.055f)));
	} else if (isActionDown(kActionRun) || isActionDown(kActionRunOther)) {
		target = *Vec3::add(&scratch, &origin, Vec3::scale(&scaled, &forward, _engine->metersToUnits(0.055f)));
	} else {
		target = *Vec3::add(&scratch, &origin, Vec3::scale(&scaled, &forward, _engine->metersToUnits(0.16500001f)));
	}

	if (_pushing) {
		if (isActionDown(kActionBackstep)) {
			target = *Vec3::subtract(&scratch, &origin, Vec3::scale(&scaled, &forward, _engine->metersToUnits(0.495f)));
		} else if (isActionDown(kActionRun) || isActionDown(kActionRunOther)) {
			target = *Vec3::add(&scratch, &origin, Vec3::scale(&scaled, &forward, _engine->metersToUnits(0.27500001f)));
		} else {
			target = *Vec3::add(&scratch, &origin, Vec3::scale(&scaled, &forward, _engine->metersToUnits(0.495f)));
		}
	}

	Point2 startPoint(origin._x, origin._z);
	Point2 endPoint(target._x, target._z);
	Segment2 movement(&startPoint, &endPoint);
	Bsp *bsp = &_room->_currentMap->_bsp;

	if (world->_mainCharacter != this) {
		return 1;
	}

	movement.computeNormal();
	Bsp::setLastWallEdge(0.0f, 0.0f, 0.0f, 0.0f);

	int wallState = bsp->classify(&movement, kWalkEpsilon);
	int insideObjects = 0;
	int hitObjectEdge = 0;

	for (GameObject *object = _roomObjects; object; object = object->_nextActive) {
		if ((!object->_owner || (object->_owner->_flags & kFlagAlive) != 0) && object->_polygon && (object->_flags & GameObject::kFlagCollision) != 0) {
			insideObjects += object->_polygon->containsXZ(origin._x, origin._y, origin._z);
		}
	}

	if (_state == 11 || _state == 10) {
		float limit = 1.0e37f;

		if (!insideObjects) {
			for (GameObject *object = _roomObjects; object; object = object->_nextActive) {
				if ((!object->_owner || (object->_owner->_flags & kFlagAlive) != 0) && object->_polygon && (object->_flags & GameObject::kFlagCollision) != 0) {
					Polygon *polygon = object->_polygon;

					for (int k = 0; k < polygon->_pointCount; ++k) {
						Vec3 edgeStart = polygon->_points[k];
						Vec3 edgeEnd = polygon->_points[(k + 1) % polygon->_pointCount];
						Point2 edgeStart2(edgeStart._x, edgeStart._z);
						Point2 edgeEnd2(edgeEnd._x, edgeEnd._z);
						Segment2 edge(&edgeStart2, &edgeEnd2);

						edge.computeNormal();

						int classification = movement.classifySegment(&edge, kWalkEpsilon);

						if (classification == 2) {
							int unusedParallel;
							double along = movement.intersectParam(&edge, &unusedParallel, nullptr, kWalkEpsilon);

							if (along >= 0.0 && along <= 1.0) {
								if (edge.isFront(&startPoint, kWalkEpsilon)) {
									Vec3 hit;
									Vec3 hitStart;
									Vec3 span;
									Vec3 spanScaled;

									hit =*Vec3::add(&scratch, &edgeStart, Vec3::scale(&spanScaled, Vec3::subtract(&span, &edgeEnd, &edgeStart), (float)along));
									hitStart._x = origin._x;
									hitStart._z = origin._z;
									hitStart._y = 0.0f;
									hit._y = 0.0f;

									float hitDistance = Vec3::distance(&hitStart, &hit);

									if (hitDistance < limit) {
										Bsp::setLastWallEdge(edgeEnd._x, edgeEnd._z, edgeStart._x, edgeStart._z);
										hitObjectEdge = 1;
										limit = hitDistance;
									}
								}
							}
						}
					}
				}
			}
		}

		if (wallState == 2) {
			PathGraph::nearestWallHit(_room->_currentMap, movement, limit);
		}

		if ((wallState == 2 || hitObjectEdge) && !insideObjects) {
			Segment2 lastEdge;
			Segment2 wallEdge(Bsp::copyLastWallEdge(&lastEdge));

			wallEdge.computeNormal();

			Vec3 wallNormal((float)wallEdge._normal._x, 0.0f, (float)wallEdge._normal._y);
			Vec3 facing;
			Vec3 normalized;

			_entity->getForwardVector(&facing);
			facing._y = 0.0f;
			facing = *Vec3::normalize(&normalized, &facing);
			wallNormal = *Vec3::normalize(&normalized, &wallNormal);

			float angle = (float)acos((double)Vec3::dot(&wallNormal, &facing));
			if (angle <= 0.34906584f) {
				if (_state == 10 || _state == 11) {
					_pushing = 1;
				}
			} else {
				_pushing = 0;

				if ((float)(kHalfPi - angle) > 0.08726646f) {
					angle = 1.4835298f;
				}

				Vec3 side;

				side = *Vec3::cross(&scratch, &wallNormal, &facing);
				side = *Vec3::normalize(&normalized, &side);

				if (side._y <= 0.0f) {
					if (!isActionDown(kActionTurnRight)) {
						_entity->rotate(2, 0.0f, -(float)(kHalfPi - angle), 0.0f, 0.0f);
					}
				} else if (!isActionDown(kActionTurnLeft)) {
					_entity->rotate(2, 0.0f, (float)(kHalfPi - angle), 0.0f, 0.0f);
				}
			}

			return 1;
		}

		if (!wallState && !insideObjects && isPointInsideRoom(origin)) {
			*blockedByRange = collidesWithObjectRanges();

			if (collidesWithCharacters() + *blockedByRange) {
				return 1;
			}

			_entity->getVector(&_lastGoodPosition, 0);
			_lastGoodPosition._y = _position._y + _combatVector._y;

			return 0;
		}

		return 1;
	}

	_pushing = 0;

	Vec3 current;

	_entity->getVector(&current, 0);

	if (wallState || insideObjects || !isPointInsideRoom(current)) {
		return 1;
	}

	*blockedByRange = collidesWithObjectRanges();

	if (collidesWithCharacters() + *blockedByRange) {
		return 1;
	}

	_entity->getVector(&_lastGoodPosition, 0);
	_lastGoodPosition._y = _position._y + _combatVector._y;

	return 0;
}

void Character::crossPortal(Character *character) {
	World *world = &character->_engine->_world;
	Vec3 current;

	character->_entity->getVector(&current, 0);

	Point2 currentPoint(current._x, current._z);
	Point2 previousPoint(character->_previousPosition._x, character->_previousPosition._z);
	Segment2 movement(&previousPoint, &currentPoint);

	movement.computeNormal();

	for (NamedNode *node = world->_currentRoom->_portals._first; node; node = node->_next) {
		Portal *portal = static_cast<Portal *>(node);
		Vec3 middle;
		Vec3 sum;
		float halfSum[3];

		Vec3::add(&sum, &portal->_pointA, &portal->_pointB);
		Vec3::divide(halfSum, &sum._x, 2.0f);
		middle = Vec3(halfSum[0], halfSum[1], halfSum[2]);
		middle._y = current._y;

		Vec3 flatA;
		Vec3 flatB;

		flatA = portal->_pointA;
		flatB = portal->_pointB;
		flatB._y = 0.0f;
		flatA._y = 0.0f;

		float distanceToMiddle = Vec3::distance(&middle, &current);

		if (Vec3::distance(&flatA, &flatB) / 2.0f >= distanceToMiddle) {
			Point2 portalStart(portal->_pointA._x, portal->_pointA._z);
			Point2 portalEnd(portal->_pointB._x, portal->_pointB._z);
			Segment2 portalSegment(&portalStart, &portalEnd);

			portalSegment.computeNormal();

			int classification = movement.classifySegment(&portalSegment, kWalkEpsilon);

			if (classification == 2) {
				int unusedParallel;
				double along = movement.intersectParam(&portalSegment, &unusedParallel, nullptr, kWalkEpsilon);

				if (along >= 0.0 && along <= 1.0) {
					if (portalSegment.isFront(&currentPoint, kWalkEpsilon)) {
						Room *target = static_cast<Room *>(world->_rooms.find(portal->_targetRoomName));

						if (target) {
							if (world->_mainCharacter == character) {
								Entity *cameraEntity = world->_currentRoom->_cameraEntity;

								character->setPlace(target);
								world->enterRoom(target, 0);

								for (NamedNode *other = world->_currentRoom->_portals._first; other; other = other->_next) {
									static_cast<Portal *>(other)->_crossed = 0;
								}

								world->_mainCharacter->_room = target;
								world->_currentRoom->_cameraEntity = cameraEntity;

								if (character->_engine->_portalsEnabled) {
									character->_engine->_cameraSystem->updateVisibleZones();
								}
							} else {
								character->setPlace(target);
							}
						}
					}
				}
			}
		}
	}

	character->_previousPosition._x = current._x;
	character->_previousPosition._y = current._y;
	character->_previousPosition._z = current._z;
}

void Character::updateControl() {
	if (_controlType == 0) {
		updatePlayer();
	} else if (_controlType == 2) {
		updateCpu();
	} else if (_controlType != 1) {
		_engine->_debugLog->logError("Unable to execute control mode for character %s", _name);
	}

	int sameRoom = 1;

	if (_entity) {
		if (!_engine->_world._mainCharacter) {
			warning("Character::updateControl(): no main character");

			sameRoom = 0;
		} else {
			sameRoom = _room == _engine->_world._mainCharacter->_room;
		}
	}

	if (_faceSequence && (sameRoom || _faceSelected > 0)) {
		if (_faceIndex < 0 || _faceIndex >= GenericArray::kMaxValues) {
			warning("Character::updateControl(): face sequence index %d is out of range", _faceIndex);

			_faceIndex = 0;
		}

		int frame = _faceSequence->_values[_faceIndex++];

		if (frame < 0) {
			_faceIndex = 0;
			frame = _faceSequence->_values[_faceIndex++];
		}

		if (_animSet->_faceLayer) {
			_animSet->_faceLayer->setState(1, frame);
		}
	}

	if (_morphSequence && (sameRoom || _morphSelected > 0)) {
		if (_morphCountdown <= 0) {
			if (_morphIndex < 0 || _morphIndex >= GenericArray::kMaxValues - 1) {
				warning("Character::updateControl(): morph sequence index %d is out of range", _morphIndex);

				_morphIndex = 0;
			}

			_morphCountdown = _morphDuration;
			_morphFrom = _morphSequence->_values[_morphIndex++];

			if (_morphFrom < 0) {
				_morphIndex = 0;
				_morphFrom = _morphSequence->_values[_morphIndex++];
			}

			_morphTo = _morphSequence->_values[_morphIndex];

			if (_morphTo < 0) {
				_morphTo = _morphSequence->_values[1];
			}
		}

		--_morphCountdown;

		MorphInfo *info = static_cast<MorphInfo *>(_animSet->_morphInfo);

		if (!info) {
			warning("Character::updateControl(): character %s has a morph sequence without morph info", _name);
		} else if (_morphFrom < 0 || _morphFrom >= 16 || _morphTo < 0 || _morphTo >= 16) {
			warning("Character::updateControl(): morph frames %d, %d are out of range", _morphFrom, _morphTo);
		} else if (!info->cutSceneOnly || _engine->_cutRunningPrevTick) {
			double weight;

			if (_morphDuration == 0) {
				warning("Character::updateControl(): morph duration is zero");

				weight = 1.0;
			} else {
				weight = (double)(float)(1.0 - (double)(float)((double)_morphCountdown / (double)_morphDuration));
			}

			_engine->_world._scene->setMeshMorph(info->payloads[0], info->payloads[_morphFrom], info->payloads[_morphTo], weight);
		}
	}
}

void Character::updateControlAfterAnimation() {
	if (_controlType == 0) {
		updatePlayerAfterAnimation();
	} else if (_controlType == 2) {
		updateCpuAfterAnimation();
	} else if (_controlType != 1) {
		_engine->_debugLog->logError("Unable to execute control mode after animation for character %s", _name);
	}
}

void Character::updateSensorSetVisibility(NamedList *events, int limit) {
	if (!events->_count) {
		return;
	}

	for (NamedNode *node = events->_first; node; node = node->_next) {
		SensorEvent *event = static_cast<SensorEvent *>(node);

		if (limit > event->_frame) {
			SensorDef *definition = event->_sensorDef;
			EntityFilm *film = static_cast<EntityFilm *>(definition->_film);

			if ((definition->_flags & 1) != 0 && event->_enabled == 1) {
				film->setEnable(0, 1);
				definition->_state |= 1;
			}

			if (!event->_enabled || (definition->_flags & 1) == 0) {
				film->setEnable(0, 0);
				definition->_state &= ~1;
			}
		}
	}
}

void Character::hideSensorSet(NamedList *events) {
	if (!events->_count) {
		return;
	}

	for (NamedNode *node = events->_first; node; node = node->_next) {
		SensorEvent *event = static_cast<SensorEvent *>(node);
		SensorDef *definition = event->_sensorDef;

		static_cast<EntityFilm *>(definition->_film)->setEnable(0, 0);
		definition->_state &= ~1;
		definition->_flags |= 1;
	}
}

int Character::turnToward(float x, float y, float z) {
	Vec3 target(x, y, z);
	Vec3 current;
	Vec3 toTarget;
	Vec3 facing;
	Vec3 scratch;

	_entity->getVector(&current, 0);
	toTarget = *Vec3::subtract(&scratch, &target, &current);
	current._y = 0.0f;
	toTarget._y = 0.0f;
	_entity->getForwardVector(&facing);
	facing._y = 0.0f;
	facing = *Vec3::normalize(&scratch, &facing);
	toTarget = *Vec3::normalize(&scratch, &toTarget);

	float angle = Vec3::dot(&toTarget, &facing);

	if (angle >= 1.0f || angle <= -1.0f) {
		return 0;
	}

	angle = (float)acos((double)angle);

	Vec3 side;

	side = *Vec3::cross(&scratch, &facing, &toTarget);
	side = *Vec3::normalize(&scratch, &side);

	if (side._y <= 0.0f) {
		_entity->rotate(2, 0.0f, -angle, 0.0f, 0.0f);
	} else {
		_entity->rotate(2, 0.0f, angle, 0.0f, 0.0f);
	}

	return 1;
}

int Character::walkToward(int slot, float x, float y, float z) {
	Vec3 target(x, y, z);
	Vec3 current;

	_entity->getVector(&current, 0);
	y = current._y;

	if (_turnPending) {
		Vec3 toTarget;
		Vec3 flatCurrent;
		Vec3 facing;
		Vec3 scratch;

		_entity->getVector(&flatCurrent, 0);
		toTarget = *Vec3::subtract(&scratch, &target, &flatCurrent);
		flatCurrent._y = 0.0f;
		toTarget._y = 0.0f;
		_entity->getForwardVector(&facing);
		facing._y = 0.0f;
		facing = *Vec3::normalize(&scratch, &facing);
		toTarget = *Vec3::normalize(&scratch, &toTarget);

		float angle = Vec3::dot(&toTarget, &facing);
		float fullAngle = 0.0f;

		if (angle > 1.0f) {
			angle = 1.0f;
		}

		if (angle < -1.0f) {
			angle = -1.0f;
		}

		angle = (float)acos((double)angle);

		Vec3 side;

		side = *Vec3::cross(&scratch, &facing, &toTarget);
		side = *Vec3::normalize(&scratch, &side);
		fullAngle = angle;

		if (angle > _runPathIncAngle) {
			angle = _runPathIncAngle;
		}

		if (side._y <= 0.0f) {
			_entity->rotate(2, 0.0f, -angle, 0.0f, 0.0f);
		} else {
			_entity->rotate(2, 0.0f, angle, 0.0f, 0.0f);
		}

		_entity->playAnim(0, 0);

		if (fullAngle > _runPathIncAngle) {
			return 1;
		}

		_walkTarget._x = x;
		_walkTarget._y = y;
		_walkTarget._z = z;
		_turnPending = 0;
	}

	int started = _entity->startPathAnim(_slots[slot]._animIndex[0], &_walkTarget._x, 1);

	if (!started) {
		_turnPending = 1;
	}

	return started;
}

int Character::turnTowardLimited(float x, float y, float z, float limit) {
	Vec3 target(x, y, z);
	Vec3 current;
	Vec3 toTarget;
	Vec3 facing;
	Vec3 scratch;

	_entity->getVector(&current, 0);
	toTarget = *Vec3::subtract(&scratch, &target, &current);
	current._y = 0.0f;
	toTarget._y = 0.0f;
	_entity->getForwardVector(&facing);
	facing._y = 0.0f;
	facing = *Vec3::normalize(&scratch, &facing);
	toTarget = *Vec3::normalize(&scratch, &toTarget);

	float angle = Vec3::dot(&toTarget, &facing);

	if (angle >= 1.0f || angle <= -1.0f) {
		return 0;
	}

	angle = (float)acos((double)angle);

	Vec3 side;

	side = *Vec3::cross(&scratch, &facing, &toTarget);
	side = *Vec3::normalize(&scratch, &side);

	if (angle > limit) {
		angle = limit;
	}

	if (side._y <= 0.0f) {
		_entity->rotate(2, 0.0f, -angle, 0.0f, 0.0f);
	} else {
		_entity->rotate(2, 0.0f, angle, 0.0f, 0.0f);
	}

	return angle > limit;
}

int Character::startPath(float x, float y, float z, int extraPoints) {
	Vec3 current;

	_entity->getVector(&current, 0);

	Point2 from(current._x, current._z);
	Point2 to(x, z);

	if (!_room || !_room->_currentMap) {
		warning("Character::startPath(): character has no room map");

		return 0;
	}

	Point2List *path = _room->_currentMap->findPath(&from, &to);

	if (!path) {
		warning("Character::startPath(): the room map has no path graph");

		return 0;
	}

	int32 pointCount = 0;

	for (Point2List::iterator it = path->begin(); it != path->end(); ++it) {
		++pointCount;
	}

	delete[] _waypoints;

	_waypoints = new Vec3[extraPoints + pointCount];
	pointCount = 0;

	for (Point2List::iterator it = path->begin(); it != path->end(); ++it) {
		_waypoints[pointCount]._x = (float)it->_x;
		_waypoints[pointCount]._z = (float)it->_y;
		_waypoints[pointCount]._y = 0.0f;
		++pointCount;
	}

	delete path;

	_waypointCount = pointCount;
	_waypointIndex = 1;
	--_waypointCount;

	return 1;
}

int Character::startPathFromPolygon(Polygon *polygon) {
	delete[] _waypoints;

	int32 pointCount = polygon->_pointCount;

	if (pointCount < 0) {
		warning("Character::startPathFromPolygon(): polygon %s has a negative point count", polygon->_name);

		pointCount = 0;
	}

	_waypoints = new Vec3[pointCount];

	int i;

	for (i = 0; i < polygon->_pointCount; ++i) {
		_waypoints[i]._x = polygon->_points[i]._x;
		_waypoints[i]._z = polygon->_points[i]._z;
		_waypoints[i]._y = 0.0f;
	}

	_waypointCount = i;
	_waypointIndex = 0;

	return 1;
}

int Character::canSee(Character *other) {
	if (other->_room != _room) {
		return 0;
	}

	if (!_room || !_room->_currentMap) {
		warning("Character::canSee(): character has no room map");

		return 0;
	}

	if (!_room->_currentMap->getOutline()->_outline.size()) {
		return 0;
	}

	if (!_engine->_world._mainCharacter) {
		warning("Character::canSee(): no main character");

		return 0;
	}

	Vec3 own;
	Vec3 main;

	_entity->getVector(&own, 0);
	_engine->_world._mainCharacter->_entity->getVector(&main, 0);

	Point2 ownPoint(own._x, own._z);
	Point2 mainPoint(main._x, main._z);
	Segment2 sight(&ownPoint, &mainPoint);
	Bsp *bsp = &_room->_currentMap->_bsp;

	sight.computeNormal();

	return bsp->classify(&sight, kWalkEpsilon) == 0;
}

int Character::setPlace(Room *newRoom) {
	World *world = &_engine->_world;
	DebugLog *debugLog = _engine->_debugLog;

	_roomObjects = nullptr;

	if (_engine->_verboseParsing) {
		debugLog->logError("Lista oggetti interessanti per %s in %s :", _name, newRoom ? newRoom->_name : "ROOM VUOTA");
	}

	for (GameObject *object = static_cast<GameObject *>(_objects._first); object; object = static_cast<GameObject *>(object->_next)) {
		Entity *found = nullptr;

		if (!newRoom) {
			warning("Character::setPlace(): no room for object %s of character %s", object->_name, _name);

			continue;
		}

		if (!object->_rangeShape || object->_entity) {
			if (newRoom->_backgroundSet) {
				found = newRoom->_backgroundSet->find(object->_name);
			}

			Vec3 center;

			if (found) {
				found->getVector(&center, 0);

				if (_engine->_verboseParsing) {
					debugLog->logError("Added %s in lista ActiveObjects (Background)", found->getName());
				}

				object->_nextActive = _roomObjects;
				_roomObjects = object;
				object->_flags &= ~GameObject::kFlagInside;
			} else if (!object->_polygon || object->_entity) {
				if (newRoom->_objectSet) {
					found = newRoom->_objectSet->find(object->_name);
				}

				if (found) {
					if (_engine->_verboseParsing) {
						debugLog->logError("Added %s in lista ActiveObjects (%s) (Objects)", found->getName(), center.toString());
					}

					object->_nextActive = _roomObjects;
					_roomObjects = object;
					object->_flags &= ~GameObject::kFlagInside;
				} else {
					for (Character *other = static_cast<Character *>(world->_characters._first); other; other = static_cast<Character *>(other->_next)) {
						for (NamedNode *node = other->_animSets._first; node; node = node->_next) {
							AnimSet *set = static_cast<AnimSet *>(node);

							if (set->_entity) {
								if (scumm_stricmp(object->_name, set->_entity->getName()) == 0 && other->_room == newRoom) {
									found = set->_entity;

									if (_engine->_verboseParsing) {
										debugLog->logError("Added %s in lista ActiveObjects (Character)", found->getName());
									}

									object->_nextActive = _roomObjects;
									_roomObjects = object;

									break;
								}
							}
						}
					}
				}
			} else {
				const char *prefix = NamedNode::namePrefix(object->_name);

				if (scumm_stricmp(prefix, newRoom->_prefix) == 0 || (object->_roomScope[0] && !TextStream::matchesAnyPatternNoCase(_engine->_textContext, object->_roomScope, newRoom->_prefix))) {
					if (_engine->_verboseParsing) {
						debugLog->logError("Added %s in lista ActiveObjects (Polygon)", object->_name);
					}

					object->_nextActive = _roomObjects;
					_roomObjects = object;
					object->_flags &= ~GameObject::kFlagInside;
				}
			}
		} else {
			const char *prefix = NamedNode::namePrefix(object->_name);

			if (scumm_stricmp(prefix, newRoom->_prefix) == 0 || (object->_roomScope[0] && !TextStream::matchesAnyPatternNoCase(_engine->_textContext, object->_roomScope, newRoom->_prefix))) {
				if (_engine->_verboseParsing) {
					debugLog->logError("Added %s in lista ActiveObjects (RangeShape)", object->_name);
				}

				object->_nextActive = _roomObjects;
				_roomObjects = object;
				object->_flags &= ~GameObject::kFlagInside;
			}
		}
	}

	if (_engine->_verboseParsing) {
		debugLog->logError("Dopo assegna oggetti");
	}

	_room = newRoom;

	if (_entity && this == world->_mainCharacter) {
		Vec3 current;

		_entity->getVector(&current, 0);
		_position._x = current._x;
		_position._z = current._z;
		_lastGoodPosition._x = _position._x;
		_lastGoodPosition._y = _position._y;
		_lastGoodPosition._z = _position._z;
		_flags &= ~kFlagCollision;
		_snapshotPosition._x = _position._x;
		_snapshotPosition._y = _position._y;
		_snapshotPosition._z = _position._z;
	}

	if (world->_mainCharacter == this && _engine->_verboseParsing) {
		debugLog->logError("Play music!!!");
	}

	if (this == world->_mainCharacter) {
		for (Character *other = static_cast<Character *>(world->_characters._first); other; other = static_cast<Character *>(other->_next)) {
			if (other != this) {
				other->setPlace(other->_room);
			}
		}
	}

	if (_engine->_verboseParsing) {
		debugLog->logError("End char->setplace");
	}

	return 1;
}

int Character::scanObjects() {
	if (!_entity) {
		return 1;
	}

	Vec3 ownPosition;

	_entity->getVector(&ownPosition, 0);

	if (_roomObjects) {
		setFlag(1, 1);
	} else {
		setFlag(1, 0);
	}

	if (_triggerScriptRunning || _state == 29 || _currentDialog || !_animSet->_lookAt || (_flags & kFlagLookAt) == 0) {
		if (_animSet->_lookAt) {
			LookAt::setFlag(&_animSet->_lookAt->_flags, 1, 0);
		}
	} else {
		Vec3 objectCenter;
		Vec3 difference;
		Vec3 target;
		GameObject *nearest = nullptr;
		float nearestDistance = 1000000.0f;

		_triggerCount = 0;

		for (GameObject *object = _roomObjects; object; object = object->_nextActive) {
			if (!object->_owner || (object->_owner->_flags & kFlagAlive) != 0) {
				object->_state = 0;

				int wasInside = object->setInside(-1);

				object->testPoint(ownPosition._x, ownPosition._y, ownPosition._z);

				if ((object->_flags & GameObject::kFlagEnabled) != 0 && (!kObjectScanAutoCameraOnly || (object->_flags & GameObject::kFlagAutoCamera) != 0)) {
					if (object->setInside(-1)) {
						object->_state = 1;
					}

					if (!wasInside && object->setInside(-1)) {
						object->_state = 2;
					}

					if (wasInside && !object->setInside(-1)) {
						object->_state = 3;
					}

					if (object->_state && !object->_entity) {
						if (_triggerCount >= 256) {
							warning("Character::scanObjects(): too many trigger objects for character %s", _name);
						} else {
							_triggerObjects[_triggerCount++] = object;
						}
					}
				}

				if ((object->_flags & GameObject::kFlagAutoCamera) == 0 && (object->_flags & GameObject::kFlagExaminable) != 0 && ((object->_entity && !object->_entity->queryState(4)) || object->_rangeShape) && (!object->_polygon || object->_state == 1 || object->_state == 2)) {
					float radius;

					object->centerRadius(&objectCenter, &radius);
					objectCenter._y = ownPosition._y;
					difference = *Vec3::subtract(&difference, &ownPosition, &objectCenter);

					float distance = (float)Vec3::length(&difference);

					if (distance < radius && distance < nearestDistance) {
						nearestDistance = distance;
						nearest = object;
						target = objectCenter;
					}
				}
			}
		}

		LookAt::setFlag(&_animSet->_lookAt->_flags, 1, 1);

		if (_state && (_state < 12 || _state >= 28) && _controlType == 2) {
			nearest = nullptr;
		}

		if (!nearest) {
			Vec3 scaled;
			Vec3 sum;

			_entity->getForwardVector(&target);
			target = *Vec3::add(&sum, &ownPosition, Vec3::scale(&scaled, &target, -200.0f));
		}

		LookAt::setTarget(_animSet->_lookAt, &target);

		if (nearest && (LookAt::getStatePtr(_animSet->_lookAt) & 1) != 0) {
			_currentObject = nearest;

			if (_triggerCount >= 256) {
				warning("Character::scanObjects(): too many trigger objects for character %s", _name);
			} else {
				_triggerObjects[_triggerCount++] = _currentObject;
			}
		} else {
			_currentObject = nullptr;
		}
	}

	for (int i = 0; i < 2; ++i) {
		Layer *layer = i == 0 ? _faceLayer : _bodyLayer;

		if (layer && layer->_player) {
			layer->tick();
		}
	}

	return 1;
}

void Character::selectMorphList(int index) {
	if (index > 0 && _morphSequences[2]) {
		if (_morphSelected == 1) {
			index = 1;
		} else {
			index = 2;
		}

		_morphSelected = index;
	}

	_morphSequence = _morphSequences[index];
	_morphIndex = 0;
}

void Character::selectFaceList(int index) {
	if (index > 0 && _faceSequences[2]) {
		if (_faceSelected == 1) {
			index = 1;
		} else {
			index = 2;
		}

		_faceSelected = index;
	}

	_faceSequence = _faceSequences[index];
	_faceIndex = 0;
}

void Character::stopSay() {
	CharacterCombat *combat = _engine->_characterCombat;

	_sayCount = 0;
	_sayTicks = 0;
	_sayWriteIndex = -1;
	_sayReadIndex = -1;
	selectFaceList(0);
	selectMorphList(0);

	if (_faceLayer && _filmTextures[0]) {
		_faceLayer->setTexture(_filmTextures[0], _filmFrames[0]);
	}

	if (_sayEntries) {
		_engine->_speech->freeEntryList(_sayEntries);
		_sayEntries = nullptr;
	}

	if (combat->_sayOverlay) {
		combat->_sayOverlay->fillRect(0.0f, 0.0f, 100.0f, 100.0f);
		combat->_sayOverlay->setState(0, 0);
		setSpeechSpritesVisible(0);
	}
}

int Character::clearSayQueue(int keepOverlay) {
	CharacterCombat *combat = _engine->_characterCombat;

	_sayCount = 0;
	_sayWriteIndex = -1;
	_sayReadIndex = -1;
	_sayTicks = 0;

	if (combat->_sayOverlay && !keepOverlay) {
		combat->_sayOverlay->setState(0, 0);
		setSpeechSpritesVisible(0);
	}

	if (_sayEntries) {
		_engine->_speech->freeEntryList(_sayEntries);
		_sayEntries = nullptr;
	}

	selectFaceList(0);
	selectMorphList(0);

	return 1;
}

void Character::drawSayOverlay() {
	CharacterCombat *combat = _engine->_characterCombat;

	if (!combat->_sayOverlay) {
		return;
	}

	float iconWidth = 0.0f;
	float iconHeight = 0.0f;

	combat->_sayOverlay->fillRect(0.0f, 0.0f, 100.0f, 100.0f);

	SpeechIcon *icon = nullptr;

	if (_animSet && _animSet->_speechIcon) {
		icon = _animSet->_speechIcon;
	} else if (!_animSet && _speechIcon) {
		icon = _speechIcon;
	}

	if (icon) {
		if (_engine->_lucifer->_displayHeight == 0) {
			warning("Character::drawSayOverlay(): display height is zero");
		} else {
			if (_engine->_lucifer->_displayWidth <= 800) {
				iconWidth = icon->_rect[2];
			} else {
				iconWidth = (float)((double)(float)((double)(float)(icon->_rect[2] * 800.0) * (double)_engine->_lucifer->_api->_uiScale) / (double)_engine->_lucifer->_displayHeight);
			}

			iconHeight = (float)((double)(float)((double)_engine->_lucifer->_displayWidth * iconWidth) / (double)_engine->_lucifer->_displayHeight);
		}

		icon->setRect(0.0f, 0.0f, iconWidth, iconHeight);
	}

	SpeechPanel *panel = nullptr;

	if (_animSet && _animSet->_speechPanel) {
		panel = _animSet->_speechPanel;
	} else if (!_animSet && _speechPanel) {
		panel = _speechPanel;
	}

	if (panel) {
		float textY = 1.0f;
		float textX = 15.0f;

		Layer::printfAt(combat->_sayOverlay, &textX, &textY, _sayCurrentText);
		textY = (float)((double)(float)((double)(float)((double)textY / 100.0) * 33.0) + 5.0);

		if (iconHeight + 2.0f > textY) {
			textY = iconHeight + 2.0f;
		}

		panel->setRect(0.0f, 0.0f, 100.0f, textY);
	}

	Layer::printfColored(combat->_sayOverlay, 15.0f, 1.0f, (int)_speechColor, _sayCurrentText);
}

int Character::say(char *text, int force, int keepObjectsActive) {
	CharacterCombat *combat = _engine->_characterCombat;
	World *world = &_engine->_world;

	if (!combat->_sayOverlay) {
		combat->_sayOverlay = world->_scene->getLayer("overlay_saytextscreen", 10, &combat->_sayOverlay);

		if (combat->_sayOverlay) {
			combat->_sayOverlay->setFont("font_base", -1.0f, -1.0f);
			combat->_sayOverlay->setRect(1, 0.0f, 0.0f, 100.0f, 33.0f);
		}
	}

	if (text && _sayCount < 19 && (_sayTicks <= 0 || !_sayCurrentText || scumm_stricmp(text, _sayCurrentText))) {
		_sayWriteIndex = (_sayWriteIndex + 1) % 20;

		if (strlen(text) >= sizeof(_sayText[0])) {
			warning("Character::say(): text of character %s is too long", _name);
		}

		Common::strlcpy(_sayText[_sayWriteIndex], text, sizeof(_sayText[_sayWriteIndex]));
		_sayArg[_sayWriteIndex] = keepObjectsActive;
		++_sayCount;
	}

	if (_sayTicks <= 0 || force) {
		if (_sayReadIndex == _sayWriteIndex && !_sayCount) {
			_sayWriteIndex = -1;
			_sayReadIndex = -1;
			_sayCount = 0;

			return 1;
		}

		--_sayCount;
		_sayReadIndex = (_sayReadIndex + 1) % 20;
		_sayCurrentText = _sayText[_sayReadIndex];
		_sayShownText = nullptr;

		if (_sayEntries) {
			_engine->_speech->freeEntryList(_sayEntries);
			_sayEntries = nullptr;
		}

		_sayCurrentText = reinterpret_cast<char *>(_engine->_speech->playTextSample(_name, reinterpret_cast<uint8 *>(_sayCurrentText), &_sayEntries, 1));

		drawSayOverlay();

		if (_sayEntries && _sayEntries->sample) {
			_sayTicks = _sayEntries->sample->getLength();
		} else {
			_sayTicks = (int)(int64)(float)((double)(float)((double)strlen(_sayCurrentText) * _speechScale) * _engine->_gameTick->_ticksPerSecond);

			if (_sayTicks <= 210) {
				_sayTicks = 210;
			}
		}

		selectFaceList(1);
		selectMorphList(1);

		if (_faceLayer && _filmTextures[1]) {
			_faceLayer->setTexture(_filmTextures[1], _filmFrames[1]);
		}

		if (this == world->_mainCharacter) {
			for (Character *other = static_cast<Character *>(world->_characters._first); other; other = static_cast<Character *>(other->_next)) {
				if (other != this) {
					other->clearSayQueue(0);
				}
			}
		}
	} else if (_sayTicks > 0) {
		if (combat->_sayOverlay) {
			combat->_sayOverlay->setState(0, 1);
			setSpeechSpritesVisible(1);
		}

		_sayShownText = _sayCurrentText;

		if (_sayEntries && _sayEntries->sample) {
			_sayTicks = _sayEntries->sample->isPlaying();
		} else {
			_sayTicks -= _engine->_display->_framesSinceReset;
		}

		if (_sayTicks <= 0) {
			selectFaceList(0);
			selectMorphList(0);

			if (_faceLayer && _filmTextures[0]) {
				_faceLayer->setTexture(_filmTextures[0], _filmFrames[0]);
			}

			if (combat->_sayOverlay) {
				combat->_sayOverlay->setState(0, 0);
				setSpeechSpritesVisible(0);
			}

			if (_sayEntries) {
				_engine->_speech->freeEntryList(_sayEntries);
				_sayEntries = nullptr;
			}
		}
	}

	if (_engine->_skipPressed && (!_engine->_cutRunningPrevTick || (world->_mainCharacter && world->_mainCharacter->_currentDialog))) {
		_engine->_skipPressed = 0;
		_sayTicks = 0;

		if (combat->_sayOverlay) {
			combat->_sayOverlay->setState(0, 0);
			setSpeechSpritesVisible(0);
		}

		if (_sayEntries) {
			_engine->_speech->freeEntryList(_sayEntries);
			_sayEntries = nullptr;
		}

		selectFaceList(0);
		selectMorphList(0);

		if (_faceLayer && _filmTextures[0]) {
			_faceLayer->setTexture(_filmTextures[0], _filmFrames[0]);
		}
	}

	return 1;
}

int Character::examineOrOperateObject(GameObject *object, int examine) {
	CharacterCombat *combat = _engine->_characterCombat;

	if (object) {
		_usedObject = object;
	} else {
		object = _usedObject;
	}

	if (!object) {
		return 0;
	}

	if (examine) {
		if (object->_examineCode._first) {
			if (!_objectScriptRunning) {
				clearSayQueue(0);
			}

			_state = 29;
			_objectScriptRunning = 1;

			if (_faceLayer && _filmTextures[0]) {
				_faceLayer->setTexture(_filmTextures[0], _filmFrames[0]);
			}

			if (!object->_examineCode.run()) {
				_state = 30;
				_objectScriptRunning = 0;
				_usedObject = nullptr;
			}
		} else {
			if (object->_examineText._lineCount <= 0) {
				if (combat->_textTableNullExamineDo && _sayTicks <= 0 && !_sayCount) {
					say(combat->_textTableNullExamineDo->next(), 0, 1);
				}
			} else {
				clearSayQueue(1);
				say(object->_examineText.next(), 0, 1);
			}

			_state = 30;
			_objectScriptRunning = 0;
			_usedObject = nullptr;
		}

		object->_flags |= GameObject::kFlagExaminated;
	} else if (object->_operateCode._first) {
		if (!_objectScriptRunning) {
			clearSayQueue(0);
		}

		_state = 29;
		_objectScriptRunning = 1;

		if (_faceLayer && _filmTextures[0]) {
			_faceLayer->setTexture(_filmTextures[0], _filmFrames[0]);
		}

		if (!object->_operateCode.run()) {
			_state = 30;
			_objectScriptRunning = 0;
			_usedObject = nullptr;
		}

		object->_flags |= GameObject::kFlagOperated;
	} else {
		if (object->_examineText._lineCount <= 0) {
			if (combat->_textTableNullExamineDo && _sayTicks <= 0 && !_sayCount) {
				say(combat->_textTableNullExamineDo->next(), 0, 1);
			}
		} else {
			clearSayQueue(0);
			say(object->_examineText.next(), 0, 1);
		}

		_state = 30;
		object->_flags |= GameObject::kFlagOperated;
		_objectScriptRunning = 0;
		_usedObject = nullptr;
	}

	return 1;
}

int Character::runTriggerScripts() {
	_triggerScriptRunning = 0;

	for (int i = 0; i < _triggerCount; ++i) {
		GameObject *object = _triggerObjects[i];

		if (object) {
			if (object->_state == 2 && object->_inCode._first) {
				_triggerScriptRunning = 1;

				if (object->_inCode.run()) {
					_state = 29;

					float keptY = _position._y;
					Vec3 current;

					_entity->getVector(&current, 0);
					_position = current;
					_position._y = keptY;
					object->_flags |= GameObject::kFlagOperated;
				} else {
					if (_state == 29) {
						_state = 30;
					}

					object->_state = 0;
				}
			}

			if (object->_state == 3 && object->_outCode._first) {
				_triggerScriptRunning = 1;

				if (object->_outCode.run()) {
					_state = 29;

					float keptY = _position._y;
					Vec3 current;

					_entity->getVector(&current, 0);
					_position = current;
					_position._y = keptY;
					object->_flags |= GameObject::kFlagOperated;
				} else {
					if (_state == 29) {
						_state = 30;
					}

					object->_state = 0;
				}
			}

			if (object->_state == 1) {
				_triggerScriptRunning = 0;

				if (object->_runCode._first) {
					object->_runCode.run();
					object->_flags |= GameObject::kFlagOperated;
				}
			}
		}
	}

	return 1;
}

int Character::setAnimSet(AnimSet *newAnimSet) {
	World *world = &_engine->_world;

	if (!newAnimSet) {
		return 0;
	}

	if (!_animSet) {
		warning("Character::setAnimSet(): character %s has no current animation set", _name);
	} else {
		hideSensorSet(&_animSet->_defaultEvents);
		hideSensorSet(&_animSet->_animEventLists[_sensorAnimIndex]);
	}

	Vec3 currentPosition;
	Matrix3 currentMatrix;

	_entity->getVector(&currentPosition, 0);
	_entity->getMatrix(&currentMatrix);
	_entity = newAnimSet->_entity;
	_entity->setVector(&currentPosition, 0);
	_entity->setMatrix(3, &currentMatrix);
	_slots = newAnimSet->_slots;
	_animRecords = static_cast<AnimTableEntry *>(newAnimSet->_animRecords);
	setPlace(_room);
	_animSet = newAnimSet;

	if (scumm_stricmp(newAnimSet->_hideSubObject, "")) {
		_entity->setChildFlags(newAnimSet->_hideSubObject, 4, 1);
	}

	if (scumm_stricmp(newAnimSet->_unhideSubObject, "")) {
		_entity->setChildFlags(newAnimSet->_unhideSubObject, 4, 0);
	}

	world->_scene->resetTransient();
	world->enterRoom(_room, 1);

	for (NamedNode *node = world->_currentRoom->_portals._first; node; node = node->_next) {
		static_cast<Portal *>(node)->_crossed = 0;
	}

	_sensorAnimIndex = 0;

	if (_engine->_portalsEnabled) {
		_engine->_cameraSystem->updateVisibleZones();
	}

	return 1;
}

int Character::placeAlongVector(Shape *shape) {
	World *world = &_engine->_world;

	if (!_entity->_animTable) {
		_entity->_animTable = _entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 animStart;

	if (_animSet->_slots[0]._animIndex[0] >= 0) {
		animStart = _entity->_animTable[_animSet->_slots[0]._animIndex[0]].startPosition;
	} else {
		animStart = _entity->_animTable[0].startPosition;
	}

	Vec3 startPoint = shape->_pointA;
	Vec3 endPoint = shape->_pointB;
	Vec3 direction;
	Vec3 scratch;

	direction = *Vec3::subtract(&scratch, &endPoint, &startPoint);
	direction = *Vec3::normalize(&scratch, &direction);

	Vec3 forward(0.0f, 0.0f, -1.0f);
	float angle = (float)acos((double)Vec3::dot(&forward, &direction));

	Vec3 side;

	side = *Vec3::cross(&scratch, &forward, &direction);
	side = *Vec3::normalize(&scratch, &side);
	direction._x = 0.0f;
	direction._z = 0.0f;

	if (side._y >= 0.0f) {
		direction._y = angle;
	} else {
		direction._y = -angle;
	}

	Vec3 placed = startPoint;
	Vec3 scale;

	_entity->getPosition(&scale);
	placed._y = animStart._y * scale._y + placed._y;
	_entity->setVector(&placed, 0);
	_entity->rotateByVector(3, &direction, 0.0f);
	_position = placed;
	_snapshotPosition = placed;
	_lastGoodPosition = placed;
	_tickStartPosition = placed;
	_startPosition = placed;

	if (this == world->_mainCharacter) {
		world->_cameraChangedFlag = 1;
	}

	return 1;
}

int Character::setYInterpolatedOnVector(Shape *shape) {
	if (!_entity->_animTable) {
		_entity->_animTable = _entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 animStart;

	if (_animSet->_slots[0]._animIndex[0] >= 0) {
		animStart = _entity->_animTable[_animSet->_slots[0]._animIndex[0]].startPosition;
	} else {
		animStart = _entity->_animTable[0].startPosition;
	}

	Vec3 startPoint = shape->_pointA;
	Vec3 endPoint = shape->_pointB;
	Vec3 direction;
	Vec3 scratch;
	Vec3 current;
	Vec3 ahead;
	Vec3 scaled;

	direction = *Vec3::normalize(&scratch, Vec3::subtract(&scratch, &endPoint, &startPoint));

	float directionX = direction._x;

	direction._x = -direction._z;
	direction._z = directionX;
	direction._y = 0.0f;
	_entity->getVector(&current, 0);
	current._y = 0.0f;
	ahead = *Vec3::add(&scratch, &current, Vec3::scale(&scaled, &direction, 100.0f));

	Point2 shapeStart(startPoint._x, startPoint._z);
	Point2 shapeEnd(endPoint._x, endPoint._z);
	Segment2 shapeSegment(&shapeStart, &shapeEnd);

	shapeSegment.computeNormal();

	Point2 currentPoint(current._x, current._z);
	Point2 aheadPoint(ahead._x, ahead._z);
	Segment2 probe(&currentPoint, &aheadPoint);

	probe.computeNormal();
	_entity->getVector(&current, 0);

	int classification = probe.classifySegment(&shapeSegment, kWalkEpsilon);

	if (classification == 2) {
		int unusedParallel;
		double along = shapeSegment.intersectParam(&probe, &unusedParallel, nullptr, kWalkEpsilon);

		float rise = endPoint._y - startPoint._y;

		current._y = startPoint._y + (float)((double)rise * along);

		Vec3 scale;

		_entity->getPosition(&scale);

		Vec3 placed;

		placed._x = current._x;
		placed._z = current._z;
		placed._y = animStart._y * scale._y + current._y;
		_entity->setVector(&placed, 0);
		_position = placed;
		_snapshotPosition = placed;
		_lastGoodPosition = placed;
		_tickStartPosition = placed;
		_startPosition = placed;
	}

	return classification;
}

int Character::setYFromShape(Shape *shape) {
	if (!_entity->_animTable) {
		_entity->_animTable = _entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 animStart;

	if (_animSet->_slots[0]._animIndex[0] >= 0) {
		animStart = _entity->_animTable[_animSet->_slots[0]._animIndex[0]].startPosition;
	} else {
		animStart = _entity->_animTable[0].startPosition;
	}

	Vec3 shapePoint = shape->_pointA;
	Vec3 current;

	_entity->getVector(&current, 0);
	current._y = shapePoint._y;

	Vec3 scale;
	Vec3 placed;

	_entity->getPosition(&scale);
	placed._x = current._x;
	placed._z = current._z;
	placed._y = animStart._y * scale._y + current._y;
	_entity->setVector(&placed, 0);
	_position = placed;
	_snapshotPosition = placed;
	_lastGoodPosition = placed;
	_tickStartPosition = placed;
	_startPosition = placed;

	return 1;
}

int Character::setPosition(float x, float y, float z, int useAnimStart) {
	World *world = &_engine->_world;

	if (useAnimStart && !_entity->_animTable) {
		_entity->_animTable = _entity->buildAnimTable(nullptr, nullptr, 0);
	}

	if (useAnimStart) {
		Vec3 animStart;

		if (_animSet->_slots[0]._animIndex[0] >= 0) {
			animStart = _entity->_animTable[_animSet->_slots[0]._animIndex[0]].startPosition;
		} else {
			animStart = _entity->_animTable[0].startPosition;
		}

		Vec3 scale;

		_entity->getPosition(&scale);
		y = animStart._y * scale._y + y;
	}

	Vec3 placed(x, y, z);

	_entity->setVector(&placed, 0);
	_position = placed;
	_snapshotPosition = placed;
	_lastGoodPosition = placed;
	_tickStartPosition = placed;

	if (this == world->_mainCharacter) {
		world->_cameraChangedFlag = 1;
	}

	return 1;
}

void Character::updateEnergy() {
	World *world = &_engine->_world;

	if ((!world->_menuInterface || world->_menuInterface->_isOpen != 1) && _state != 29 && _state != 64) {
		if (_addEnergy != -1.0f && (double)++_addEnergyTicks > _engine->_gameTick->_ticksPerSecond) {
			_addEnergyTicks = 0;
			_energy = _energy + _addEnergy;

			if (_energy > _maxEnergy) {
				_energy = _maxEnergy;
			}
		}

		if (_energyLevels) {
			if (_energyLevels->_count && _energyLevels->_lastEnergy != _energy) {
				_energyLevels->_lastEnergy = _energy;

				for (int i = 0; i < _energyLevels->_count; ++i) {
					if (_energy >= 0.0f && (1.0f - _energyLevels->_samples[i]._level) * _maxEnergy >= _energy) {
						float nextLevel;

						if (_maxEnergy == 0.0f) {
							warning("Character::updateEnergy(): maximum energy of character %s is zero", _name);

							break;
						}

						_energyLevels->_currentSample = _energyLevels->_samples[i]._sample;

						if (i + 1 >= _energyLevels->_count) {
							nextLevel = 1.0f;
						} else {
							nextLevel = _energyLevels->_samples[i + 1]._level;
						}

						float fraction = 1.0f - _energy / _maxEnergy;
						float intervalFrom = _energyLevels->_samples[i]._intervalFrom;
						float level = _energyLevels->_samples[i]._level;

						if (nextLevel - level == 0.0f) {
							warning("Character::updateEnergy(): energy levels of character %s have the same level", _name);

							break;
						}

						_energyLevels->_intervalTicks = (int32)(int64)((_energyLevels->_samples[i]._intervalTo - intervalFrom) * ((fraction - level) / (nextLevel - level)) + intervalFrom);
						_energyLevels->_intervalTicks = 70 * _energyLevels->_intervalTicks / 1000;
					}
				}
			}

			if (_energy >= 0.0f && ++_energyLevels->_tickCounter > _energyLevels->_intervalTicks) {
				_energyLevels->_tickCounter -= _energyLevels->_intervalTicks;

				if (_energyLevels->_currentSample) {
					_energyLevels->_currentSample->playPositioned(0, 2, nullptr);
				}
			}
		}
	}
}

int Character::sideTowards(Character *other) {
	Vec3 forward;
	Vec3 difference;

	_entity->getForwardVector(&forward);

	if (!other) {
		return -1;
	}

	Vec3 ownForward;
	Vec3 otherForward;
	Vec3 scratch;

	_entity->getForwardVector(&ownForward);
	other->_entity->getForwardVector(&otherForward);
	difference = *Vec3::normalize(&scratch, Vec3::subtract(&scratch, &otherForward, &ownForward));
	difference._y = 0.0f;
	forward._y = 0.0f;

	Vec3 side;

	side = *Vec3::cross(&scratch, &forward, &difference);
	side = *Vec3::normalize(&scratch, &side);

	return side._y <= 0.0f;
}

int Character::playFirstAnim() {
	return _entity->playAnim(_slots->_animIndex[0], 0);
}

void Character::destroyOwnedObjects() {
	delete _fighter;
	_fighter = nullptr;
	delete _interfaceObject;
	_interfaceObject = nullptr;
	delete[] _waypoints;
	_waypoints = nullptr;

	AnimSet *nextSet;

	for (AnimSet *set = static_cast<AnimSet *>(_animSets._first); set; set = nextSet) {
		nextSet = static_cast<AnimSet *>(set->_next);
		delete set;
	}

	_animSets.clear();

	GameObject *nextObject;

	for (GameObject *object = static_cast<GameObject *>(_objects._first); object; object = nextObject) {
		nextObject = static_cast<GameObject *>(object->_next);
		delete object;
	}

	_objects.clear();

	Dialog *nextDialog;

	for (Dialog *dialog = static_cast<Dialog *>(_dialogs._first); dialog; dialog = nextDialog) {
		nextDialog = static_cast<Dialog *>(dialog->_next);
		dialog->freeLists();
		delete dialog;
	}

	_dialogs.clear();
}

int Character::startPushAway() {
	World *world = &_engine->_world;

	if (!_entity) {
		return 0;
	}

	Vec3 ownPosition;
	Vec3 otherLastGood;
	int found = 0;

	_entity->getVector(&ownPosition, 0);

	for (Character *other = static_cast<Character *>(world->_characters._first); other; other = static_cast<Character *>(other->_next)) {
		if (_autoWalk && _state != 31 && _state != 88 && other != this && (other->_room == _room || (this == world->_mainCharacter && other->_inMainRoomZone)) && (_flags & kFlagAlive) != 0 && _state != 64 && other->_collisionRange != 0.0f && _collisionRange != 0.0f) {
			Vec3 otherPosition;
			Vec3 difference;

			other->_entity->getVector(&otherPosition, 0);
			ownPosition._y = otherPosition._y;
			difference = *Vec3::subtract(&difference, &ownPosition, &otherPosition);

			float distance = (float)Vec3::length(&difference);
			float meters = other->_collisionRange + _collisionRange;

			if (_engine->metersToUnits(meters) >= distance) {
				otherLastGood = other->_lastGoodPosition;
				found = 1;
			}
		}
	}

	if (!found) {
		return 0;
	}

	_pushFrames = 10;
	_pushStep = (float)((double)_engine->metersToUnits(0.2f) / (double)_pushFrames);

	Vec3 away;
	Vec3 scratch;

	_entity->getVector(&away, 0);
	away = *Vec3::subtract(&scratch, &away, &otherLastGood);
	away._y = 0.0f;
	away = *Vec3::normalize(&scratch, &away);
	_pushDirection = *Vec3::scale(&scratch, &away, -1.0f);

	return 1;
}

GameObject *Character::findObject(const char *objectName) {
	return static_cast<GameObject *>(_objects.find(objectName));
}

int Character::startDialog(char *dialogName) {
	Dialog *dialog = static_cast<Dialog *>(_dialogs.find(dialogName));

	if (dialog) {
		_currentDialog = dialog;
		_dialogTicksRef = &_sayTicks;
		_currentSentence = static_cast<DialogSentence *>(_currentDialog->_sentences._first);
		_currentDialog->_otherSpeaker = nullptr;
		_currentDialog->_lastAnswer = nullptr;

		for (DialogSentence *sentence = _currentSentence; sentence && !_currentDialog->_otherSpeaker; sentence = static_cast<DialogSentence *>(sentence->_next)) {
			if (sentence->_speaker != this) {
				_currentDialog->_otherSpeaker = sentence->_speaker;
			}
		}

		return 1;
	}

	_engine->_debugLog->logError("non trovo il dialog %s per il char %s", dialogName, _name);
	_currentDialog = nullptr;

	return 0;
}

int Character::setDialogTextFromTextTable(char *dialogName, int index, char *tableName, int line) {
	Dialog *dialog = static_cast<Dialog *>(_dialogs.find(dialogName));
	TextTable *table = static_cast<TextTable *>(_engine->_textTableList.find(tableName));

	if (!dialog) {
		_engine->_debugLog->logError("Non trovo il dialog %s per il char %s", dialogName, _name);

		return 0;
	}

	if (!table) {
		_engine->_debugLog->logError("Non trovo la textable %s", tableName);

		return 0;
	}

	DialogSentence *sentence = static_cast<DialogSentence *>(dialog->_sentences.getWrapped(index));

	if (!sentence) {
		warning("Character::setDialogTextFromTextTable(): dialog %s has no sentences", dialogName);

		return 0;
	}

	const char *text = table->getLine(line);

	if (!text) {
		warning("Character::setDialogTextFromTextTable(): text table %s has no line %d", tableName, line);

		return 0;
	}

	if (strlen(text) > (size_t)sentence->_textLength) {
		warning("Character::setDialogTextFromTextTable(): line %d of text table %s does not fit in the sentence", line, tableName);
	}

	Common::strlcpy(sentence->_text, text, sentence->_textLength + 1);

	return 1;
}

int Character::parse(World *world, void *source, const char *characterName, int isNew, int fromMemory) {
	static const struct {
		const char *keyword;
		uint32 mask;
	} flagKeywords[] = {
		{ "LookAt", kFlagLookAt },
		{ "Collision", kFlagCollision },
		{ "Alive", kFlagAlive },
		{ "CastShadows", kFlagCastShadows },
		{ "Visible", kFlagVisible },
		{ "Die", kFlagDie },
		{ "Fixed", kFlagFixed },
		{ "StayCombat", kFlagStayCombat }
	};

	DebugLog *debugLog = _engine->_debugLog;
	CharacterCombat *combat = _engine->_characterCombat;
	TextStream memoryStream(_engine->_textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool finished = false;
	int32 result;
	float ticksPerSecond = _engine->_gameTick->_ticksPerSecond;

	if (!_name[0] && characterName) {
		Common::strlcpy(_name, characterName, sizeof(_name));
		Common::strlcpy(_nickname, characterName, sizeof(_nickname));
	}

	if (fromMemory) {
		stream->openMemory(static_cast<const char *>(source), -1);
	} else {
		stream = static_cast<TextStream *>(source);
	}

	while (!finished) {
		result = stream->getToken(token);

		if (result < 0) {
			break;
		}

		_engine->_progressCounter += 4;

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;

			continue;
		}

		if (scumm_stricmp(token, "{") == 0) {
			continue;
		}

		bool isFlag = false;

		for (uint i = 0; i < ARRAYSIZE(flagKeywords); ++i) {
			if (scumm_stricmp(token, flagKeywords[i].keyword) == 0) {
				isFlag = true;
				result = stream->getToken(value);

				if (result < 0) {
					return debugLog->logError("Errore nel parsing %d", result);
				}

				if (scumm_stricmp(value, "FALSE") != 0 && scumm_stricmp(value, "0") != 0) {
					_flags |= flagKeywords[i].mask;
				} else {
					_flags &= ~flagKeywords[i].mask;
				}

				break;
			}
		}

		if (isFlag) {
			continue;
		}

		if (scumm_stricmp(token, "speaker") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Character *target = static_cast<Character *>(world->_characters.find(value));

			if (!target) {
				return debugLog->logError("Can't find character %s to assign nick name", value);
			}

			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (strlen(value) >= sizeof(target->_nickname)) {
				warning("Character::parse(): nick name %s is too long", value);
			}

			Common::strlcpy(target->_nickname, value, sizeof(target->_nickname));

			int32 red;
			int32 green;
			int32 blue;

			stream->readInt(&red, 0);
			stream->readInt(&green, 0);
			stream->readInt(&blue, 0);
			stream->readFloat(&target->_speechScale, 0);
			target->_speechColor = (red << 16) | (green << 8) | blue | 0xFF000000;
		} else if (scumm_stricmp(token, "sample:") == 0) {
			int32 slot;

			++_engine->_progressCounter;
			stream->readInt(&slot, 0);
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Sound *sample = _engine->_audioManager->findSample(value, 0);

			if (sample) {
				if (slot < 0 || slot >= 16) {
					warning("Character::parse(): sample slot %d of character %s is out of range", slot, _name);
				} else {
					_samples[slot] = sample;
				}

				++_sampleCount;
			} else {
				debugLog->logError("Can't find sample %s in scene", value);
			}
		} else if (scumm_stricmp(token, "MainPlayer") == 0) {
			_controlType = 0;
		} else if (scumm_stricmp(token, "CPUPlayer") == 0) {
			_controlType = 2;
		} else if (scumm_stricmp(token, "NetPlayer") == 0) {
			_controlType = 1;
		} else if (scumm_stricmp(token, "AutoWalk") == 0) {
			_autoWalk = 1;
		} else if (scumm_stricmp(token, "ge_Character") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}
		} else if (scumm_stricmp(token, "dialog") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Dialog *dialog = new Dialog(_engine);

			_dialogs.append(dialog, value);

			if (!dialog->parse(world, this, stream)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "entity:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			_entity = world->_scene->findEntity(value);

			if (!_entity) {
				return debugLog->logError("Can't find Entity %s", value);
			}

			_entity->playAnim(0, 0);
			_animRecords = _entity->buildAnimTable(nullptr, nullptr, 0);
		} else if (scumm_stricmp(token, "AnimSet") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			AnimSet *set = static_cast<AnimSet *>(_animSets.find(value));

			if (!set) {
				set = new AnimSet(value);
				_animSets.append(set, nullptr);
			}

			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!set->parse(value, this, stream, 0)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "InitialAnimSet:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			AnimSet *set = static_cast<AnimSet *>(_animSets.find(value));

			if (!set) {
				return debugLog->logError("Can't find AnimSet %s", value);
			}

			_entity = set->_entity;
			_slots = set->_slots;
			_animRecords = static_cast<AnimTableEntry *>(set->_animRecords);
			_animSet = set;
		} else if (scumm_stricmp(token, "start:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			_startAnimIndex = _entity->findAnimIndex(value);

			if (_startAnimIndex < 0) {
				return debugLog->logError("Cant enum anim %s in character %s", value, token);
			}
		} else if (scumm_stricmp(token, "LabialSequence:") == 0) {
			int32 index;

			stream->readInt(&index, 0);
			stream->getToken(value);

			if (index < 0 || index >= 16) {
				warning("Character::parse(): sequence index %d of character %s is out of range", index, _name);
			} else {
				_faceSequences[index] = static_cast<GenericArray *>(world->_genericArrays.find(value));
			}
		} else if (scumm_stricmp(token, "MorphSequence:") == 0) {
			int32 index;

			stream->readInt(&index, 0);
			stream->getToken(value);

			if (index < 0 || index >= 16) {
				warning("Character::parse(): sequence index %d of character %s is out of range", index, _name);
			} else {
				_morphSequences[index] = static_cast<GenericArray *>(world->_genericArrays.find(value));
			}
		} else if (scumm_stricmp(token, "TextureFILM:") == 0) {
			int32 index;
			int32 frames;

			stream->readInt(&index, 0);
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if ((uint32)index < 8) {
				if (!_faceLayer) {
					warning("Character::parse(): character %s has no face layer for a film texture", _name);
				} else {
					_filmTextures[index] = _faceLayer->loadTexture(value, 1, 1);
				}
			}

			stream->readInt(&frames, 0);

			if ((uint32)index < 8) {
				_filmFrames[index] = frames;
			} else {
				warning("Character::parse(): film texture index %d of character %s is out of range", index, _name);
			}
		} else if (scumm_stricmp(token, "TextureFace:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			_faceLayer = world->_scene->getLayer(value, 8, &_faceLayer);
		} else if (scumm_stricmp(token, "TextureBody:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			_bodyLayer = world->_scene->getLayer(value, 8, &_bodyLayer);
		} else if (scumm_stricmp(token, "place:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			_room = world->findRoom(value);
		} else if (scumm_stricmp(token, "object") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			GameObject *object = findObject(value);

			if (!object) {
				object = new GameObject(_engine, value);
				_objects.append(object, nullptr);
			}

			if (!object->parse(this, stream, 0)) {
				return 0;
			}

			for (NamedNode *node = world->_characters._first; node; node = node->_next) {
				Character *other = static_cast<Character *>(node);

				if (object->_entity && object->_entity == other->_entity) {
					object->_owner = other;
				}
			}
		} else if (scumm_stricmp(token, "interface") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			_interfaceObject = new Interface(value, _engine);

			if (!_interfaceObject->parse(world, this, stream)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "initialize:") == 0) {
			_initializeCode.clear();

			if (!_initializeCode.compile(stream, &_engine->_world, this, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "LightOnTop") == 0) {
			_lightOnTop = world->_scene->findEntity("ge_LightOnTop");

			if (!_lightOnTop) {
				return debugLog->logError("Can't find Shadow on top entity %s", "ge_LightOnTop");
			}
		} else if (scumm_stricmp(token, "TakeABreathStart:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			_takeABreathStart = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "TakeABreathMax:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			_takeABreathMax = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "TakeABreathIncRun:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			_takeABreathIncRun = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "TakeABreathIncRest:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			_takeABreathIncRest = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "Energy:") == 0) {
			stream->readFloat(&_maxEnergy, 0);
			_energy = _maxEnergy;
		} else if (scumm_stricmp(token, "HealthCriticalLevel:") == 0) {
			stream->readFloat(&_healthCriticalLevel, 0);
		} else if (scumm_stricmp(token, "PathPoly:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel caricare il path polygon %d", result);
			}

			_pathPoly = static_cast<Polygon *>(world->_polygons.find(value));

			if (!_pathPoly) {
				debugLog->logError("Can't enum path polygon %s for character %s", value, _name);
			}
		} else if (scumm_stricmp(token, "CloneEntityFrom:") == 0) {
			_engine->_progressCounter += 100;
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Entity *sourceEntity = world->_scene->findEntity(value);

			if (!sourceEntity) {
				return debugLog->logError("Can't find source entity to clone in character %s", _name);
			}

			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!world->_scene->findEntity(value)) {
				const char *prefix = NamedNode::namePrefix(value);

				if (!world->_scene->createObject(sourceEntity->_dllObject, prefix, nullptr)) {
					return debugLog->logError("Can't clone entity %s with new prefix %s in character %s", sourceEntity->getName(), prefix, _name);
				}
			}
		} else if (scumm_stricmp(token, "AttackDelay:") == 0) {
			stream->readInt(&_attackDelayMin, 0);
			stream->readInt(&_attackDelayMax, 0);
		} else if (scumm_stricmp(token, "AttackJump:") == 0) {
			stream->readInt(&_attackJumpMin, 0);
			stream->readInt(&_attackJumpMax, 0);
		} else if (scumm_stricmp(token, "AttackPause:") == 0) {
			stream->readInt(&_attackPauseMin, 0);
			stream->readInt(&_attackPauseMax, 0);
		} else if (scumm_stricmp(token, "AttackPauseLength:") == 0) {
			stream->readInt(&_attackPauseLengthMin, 0);
			stream->readInt(&_attackPauseLengthMax, 0);
		} else if (scumm_stricmp(token, "AddJumpRange:") == 0) {
			stream->readFloat(&_addJumpRange, 0);
		} else if (scumm_stricmp(token, "JumpLength:") == 0) {
			stream->readFloat(&_jumpLength, 0);
		} else if (scumm_stricmp(token, "BaseJumpLength:") == 0) {
			stream->readFloat(&_baseJumpLength, 0);
		} else if (scumm_stricmp(token, "JumpDelay:") == 0) {
			stream->readInt(&_jumpDelayMin, 0);
			stream->readInt(&_jumpDelayMax, 0);
		} else if (scumm_stricmp(token, "PowerMul:") == 0) {
			stream->readFloat(&_powerMul, 0);
		} else if (scumm_stricmp(token, "ControlCode:") == 0) {
			_controlCode.clear();

			if (!_controlCode.compile(stream, &_engine->_world, this, "end", 2)) {
				return debugLog->logError("Error compiling control code for character %s", _name);
			}
		} else if (scumm_stricmp(token, "CollisionRange:") == 0) {
			stream->readFloat(&_collisionRange, 0);
		} else if (scumm_stricmp(token, "AttackRange:") == 0) {
			stream->readFloat(&_attackRange, 0);
		} else if (scumm_stricmp(token, "PathRange:") == 0) {
			stream->readFloat(&_pathRange, 0);
		} else if (scumm_stricmp(token, "RunPathIncAngle:") == 0) {
			float degrees;

			stream->readFloat(&degrees, 0);
			_runPathIncAngle = (float)((double)(float)((double)degrees * 3.141592653589793) / 180.0);
		} else if (scumm_stricmp(token, "EnergyLevel") == 0) {
			if (!_energyLevels) {
				_energyLevels = new EnergySampleList();
			}

			EnergySample overflowSample;
			EnergySample *levelSample = &overflowSample;

			if (_energyLevels->_count < 8) {
				levelSample = &_energyLevels->_samples[_energyLevels->_count];
			} else {
				warning("Character::parse(): too many energy levels for character %s", _name);
			}

			stream->readFloat(&levelSample->_level, 0);
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (scumm_stricmp(value, "none") != 0) {
				levelSample->_sample = _engine->_audioManager->findSample(value, 0);

				if (!levelSample->_sample) {
					debugLog->logError("Can't find sample %s for character %s", value, _name);
				}
			} else {
				levelSample->_sample = nullptr;
			}

			stream->readFloat(&levelSample->_intervalFrom, 0);
			stream->readFloat(&levelSample->_intervalTo, 0);

			if (_energyLevels->_count < 8) {
				++_energyLevels->_count;
			}
		} else if (scumm_stricmp(token, "AddEnergy:") == 0) {
			stream->readFloat(&_addEnergy, 0);
		} else if (scumm_stricmp(token, "NoJump") == 0) {
			_noJump = 1;
		} else if (scumm_stricmp(token, "StandbyTicks:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			_standbyTicksMin = (int)(int64)(float)((double)seconds * (double)ticksPerSecond);
			stream->readFloat(&seconds, 0);
			_standbyTicksRange = (int)(int64)(float)((double)seconds * (double)ticksPerSecond);
			_nextStandbyTime = (int)(int64)(float)(_engine->frand() * (double)_standbyTicksRange) + _standbyTicksMin;
		} else if (scumm_stricmp(token, "SkipHitSample:") == 0) {
			stream->readFloat(&_skipHitSample, 0);
		} else if (scumm_stricmp(token, "SkipHitJump:") == 0) {
			stream->readFloat(&_skipHitJump, 0);
		}
	}

	if (isNew) {
		world->_characters.append(this, nullptr);

		if (!_controlType || _controlType == 2) {
			_flags |= kFlagAlive;
		}

		if (_engine->_verboseParsing) {
			for (NamedNode *node = _animSets._first; node; node = node->_next) {
				AnimSet *set = static_cast<AnimSet *>(node);
				AnimTableEntry *records = static_cast<AnimTableEntry *>(set->_animRecords);

				if (!records) {
					return 1;
				}

				debugLog->logError("CHARACTER %s ANIM TABLE", _name);

				for (int i = 0; records[i].animation; ++i) {
					debugLog->logError("[%d] %s frames %d len %f / %s ", i, records[i].animation->_name, records[i].frameCount, (double)records[i].distance, records[i].direction.toString());
					debugLog->logError("\topos: %s ", records[i].startPosition.toString());
					debugLog->logError("\torot: %s ", records[i].forward.toString());
				}
			}
		}

		if (_startAnimIndex >= 0) {
			AnimTableEntry *record = &static_cast<AnimTableEntry *>(_animRecords)[_startAnimIndex];

			_position._x = record->startPosition._x;
			_position._y = record->startPosition._y;
			_position._z = record->startPosition._z;
			_entity->setVector(&record->startPosition, 0);
			_entity->setMatrix(3, &record->startMatrix);
		}

		setPlace(_room);
		combat->_textTableStandBy = static_cast<TextTable *>(_engine->_textTableList.find("STAND_BY"));

		if (combat->_textTableStandBy) {
			combat->_textTableStandBy->rewind();
		}

		combat->_textTableNullExamineDo = static_cast<TextTable *>(_engine->_textTableList.find("NULLEXAMINEDO"));

		if (combat->_textTableNullExamineDo) {
			combat->_textTableNullExamineDo->rewind();
		}

		combat->_textTableNullExamineWithObj = static_cast<TextTable *>(_engine->_textTableList.find("NULLEXAMINEWITHOBJ"));

		if (combat->_textTableNullExamineWithObj) {
			combat->_textTableNullExamineWithObj->rewind();
		}
	}

	return 1;
}

Vec3 *Character::getDialogLookPoint(Vec3 *out, int *flag) {
	Vec3 point;

	*flag = _animSet && _animSet->_lookAtName[0];

	if (*flag) {
		_entity->getChildVector(_animSet->_lookAtName, &point);
	} else {
		_entity->getVector(&point, 0);
		point._y = _engine->metersToUnits(0.69999999f) + point._y;
	}

	*out = point;

	return out;
}

void Character::updateCpu() {
	World *world = &_engine->_world;
	Character *mainCharacter = world->_mainCharacter;

	if (!_entity) {
		return;
	}

	if ((_flags & kFlagAlive) == 0) {
		_aggressive = 0;

		return;
	}

	if (!mainCharacter) {
		warning("Character::updateCpu(): no main character");

		_aggressive = 0;

		return;
	}

	if (_room != mainCharacter->_room && !_inMainRoomZone) {
		_aggressive = 0;

		return;
	}

	if (_inMainRoomZone) {
		if (_state != 64 && _state != 31 && _entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		return;
	}

	int frame;
	int animPosition = _entity->getAnimPosition(&frame);

	if (_sensorState != _state) {
		_sensorState = -1;
		_lastHitSensor = 0;
		_lastTargetSensor = 0;
	}

	_distanceToMain = distanceToTargetPosition(mainCharacter);

	if (_distanceToMain == -1.0f) {
		return;
	}

	if (animPosition != _sensorAnimIndex) {
		hideSensorSet(&_animSet->_defaultEvents);
		hideSensorSet(&_animSet->_animEventLists[_sensorAnimIndex]);
		_sensorAnimIndex = animPosition;
	}

	if (_state != 64 && _state != 31) {
		updateSensorSetVisibility(&_animSet->_defaultEvents, frame);
		updateSensorSetVisibility(&_animSet->_animEventLists[animPosition], frame);
	}

	if ((_interfaceObject && _interfaceObject->_isOpen) || (world->_menuInterface && world->_menuInterface->_isOpen)) {
		return;
	}

	if (_controlCode._first) {
		while (_controlCode.run()) {
		}
	}

	_pushingCount = 0;
	_pushAccumulated._x = 0.0f;
	_pushAccumulated._y = 0.0f;
	_pushAccumulated._z = 0.0f;

	if (_pushFrames) {
		--_pushFrames;
	}

	_seesMain = canSee(mainCharacter);

	if (_state) {
		_idleTicks = 0;
	}

	if (_state == 64 || _state == 31 || _engine->metersToUnits(2.0f) <= _distanceToMain || !_autoWalk) {
		if (_state == 64 || _state == 31 || _engine->metersToUnits(4.0f) < _distanceToMain || !_autoWalk) {
			_aggressive = 0;
		}
	} else {
		_aggressive = 1;
	}

	if (_autoWalk && mainCharacter->_attackKeyAccepted && _state != 64 && _state != 31) {
		if (_attackKeyAccepted > _attackReactionLimit) {
			float jumpReach = _attackRange + _addJumpRange;

			if (_engine->metersToUnits(jumpReach) > _distanceToMain) {
				_attackKeyAccepted = 0;
				_pushFrames = 15;
				_pushStep = (float)((double)_engine->metersToUnits(_jumpLength) / (double)_pushFrames);

				Vec3 forward;
				Vec3 scratch;

				_entity->getForwardVector(&forward);
				_pushDirection = *Vec3::scale(&scratch, &forward, -1.0f);

				int attackIndex = (int)(int64)(float)(_engine->frand() * (double)_animSet->_attackCount);

				_attackDelayCounter = (int32)(int64)(float)(_engine->frand() * (double)(_attackDelayMax - _attackDelayMin)) + _attackDelayMin;

				if (attackIndex + 92 >= 100) {
					warning("Character::updateCpu(): attack animation %d of character %s is out of range", attackIndex, _name);
				} else {
					playStateAnim(this, _slots[attackIndex + 92]._animIndex[0], attackIndex + 92);
				}
			}
		}

		++_attackKeyAccepted;
	}

	if (_jumpDelayCounter > 0) {
		--_jumpDelayCounter;
	}

	switch (_state) {
	case 0:
		if (_autoWalk) {
			if (_engine->metersToUnits(_pathRange) <= _distanceToMain || _engine->metersToUnits(_attackRange) >= _distanceToMain) {
				if (_engine->metersToUnits(_pathRange) <= _distanceToMain && _pathPoly) {
					if (!_pathPoly->_pointCount) {
						break;
					}

					float pathX = _pathPoly->_points[0]._x;
					float pathY = _pathPoly->_points[0]._y;
					float pathZ = _pathPoly->_points[0]._z;

					_walkSlot = 10;
					_state = 88;
					_turnPending = 1;
					_nextState = 91;
					_entity->playAnim(0, 0);
					startPath(pathX, pathY, pathZ, 0);
				}
			} else if (_seesMain) {
				_state = 10;
			} else {
				Vec3 mainPosition;
				Vec3 ownPosition;

				mainCharacter->_entity->getVector(&mainPosition, 0);
				_entity->getVector(&ownPosition, 0);

				if (isPointInsideRoom(mainPosition) && isPointInsideRoom(ownPosition)) {
					_walkSlot = 10;
					_state = 88;
					_turnPending = 1;
					_entity->playAnim(0, 0);
					startPath(mainPosition._x, mainPosition._y, mainPosition._z, 0);
				}
			}
		}

		if (_autoWalk) {
			if (_engine->metersToUnits(_attackRange) >= _distanceToMain) {
				if (mainCharacter->_state == 64) {
					if (_entity->getAnimStatus() != 2) {
						playStateAnim(this, _slots->_animIndex[0], 0);
					}
				} else {
					Vec3 mainPosition;

					mainCharacter->_entity->getVector(&mainPosition, 0);

					float turnLimit = (float)((double)(float)(_animSet->_turnSpeedStop * 3.141592653589793) / 180.0);

					turnTowardLimited(mainPosition._x, mainPosition._y, mainPosition._z, turnLimit);

					if (_attackDelayCounter > 0) {
						--_attackDelayCounter;
					}

					if (_attackPauseCounter) {
						if (_entity->getAnimStatus() != 2) {
							playStateAnim(this, _slots->_animIndex[0], 0);
						}

						if (--_attackPauseCounter < 0) {
							_attackPauseCounter = 0;
						}
					} else if ((_attackDelayCounter <= 1 || _slots->_animIndex[0] == -1) && !_engine->_busyThisTick && (_animSet->_attackCount || _slots[82]._animIndex[0] != -1)) {
						int pause = (int)(int64)(float)(_engine->frand() * (double)(_attackPauseMax - _attackPauseMin)) + _attackPauseMin;

						if (pause == _attackPauseMin) {
							playStateAnim(this, _slots->_animIndex[0], 0);
							_attackPauseCounter = (int32)(int64)(float)(_engine->frand() * (double)(_attackPauseLengthMax - _attackPauseLengthMin)) + _attackPauseLengthMin;
						} else {
							int attackIndex = (int)(int64)(float)(_engine->frand() * (double)_animSet->_attackCount);

							_attackDelayCounter = (int32)(int64)(float)(_engine->frand() * (double)(_attackDelayMax - _attackDelayMin)) + _attackDelayMin;

							if (attackIndex + 92 >= 100) {
								warning("Character::updateCpu(): attack animation %d of character %s is out of range", attackIndex, _name);
							} else {
								playStateAnim(this, _slots[attackIndex + 92]._animIndex[0], attackIndex + 92);
							}

							if (_baseJumpLength > 0.0f && !_noJump) {
								Vec3 forward;
								Vec3 scratch;

								_pushFrames = 10;
								_pushStep = (float)((double)_engine->metersToUnits(_baseJumpLength) / (double)_pushFrames);
								_entity->getForwardVector(&forward);
								_pushDirection = *Vec3::scale(&scratch, &forward, -1.0f);
							}
						}
					} else if (_entity->getAnimStatus() != 2) {
						playStateAnim(this, _slots->_animIndex[0], 0);
					}
				}
			}
		} else {
			++_idleTicks;

			if (_slots->_animIndex[0] == -1) {
				_nextStandbyTime = (int)(int64)(float)(_engine->frand() * (double)_standbyTicksRange) + _standbyTicksMin;

				if (_slots[_specialStandbyIndex + 12]._animIndex[0] == -1) {
					playStateAnim(this, _slots->_animIndex[0], 0);
				} else {
					playStateAnim(this, _slots[_specialStandbyIndex + 12]._animIndex[0], _specialStandbyIndex + 12);
				}

				if (++_specialStandbyIndex + 12 >= 28 || _slots[_specialStandbyIndex + 12]._animIndex[0] == -1) {
					_specialStandbyIndex = 0;
				}
			} else if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}
		}

		break;

	case 10: {
		Vec3 mainPosition;

		mainCharacter->_entity->getVector(&mainPosition, 0);

		float turnLimit = (float)((double)(float)(_animSet->_turnSpeedWalk * 3.141592653589793) / 180.0);

		turnTowardLimited(mainPosition._x, mainPosition._y, mainPosition._z, turnLimit);

		if (!_seesMain) {
			playStateAnim(this, _slots->_animIndex[0], 0);

			break;
		}

		if (_noJump || _jumpDelayCounter) {
			if (_engine->metersToUnits(_attackRange) > _distanceToMain) {
				playStateAnim(this, _slots->_animIndex[0], 0);

				break;
			}
		} else {
			float jumpReach = _attackRange + _addJumpRange;

			if (_engine->metersToUnits(jumpReach) > _distanceToMain) {
				Vec3 forward;
				Vec3 scratch;

				_jumpDelayCounter = (int32)(int64)(float)(_engine->frand() * (double)(_jumpDelayMax - _jumpDelayMin)) + _jumpDelayMin;
				_pushFrames = 15;
				_pushStep = (float)((double)_engine->metersToUnits(_jumpLength) / (double)_pushFrames);
				_entity->getForwardVector(&forward);
				_pushDirection = *Vec3::scale(&scratch, &forward, -1.0f);

				int attackIndex = (int)(int64)(float)(_engine->frand() * (double)_animSet->_attackCount);

				_attackDelayCounter = (int32)(int64)(float)(_engine->frand() * (double)(_attackDelayMax - _attackDelayMin)) + _attackDelayMin;

				if (attackIndex + 92 >= 100) {
					warning("Character::updateCpu(): attack animation %d of character %s is out of range", attackIndex, _name);
				} else {
					playStateAnim(this, _slots[attackIndex + 92]._animIndex[0], attackIndex + 92);
				}

				break;
			}
		}

		_entity->playSequence(_slots[10]._animIndex[0], nullptr);
		_state = 10;
		_entity->getVector(&_lastPosition, 0);

		break;
	}

	case 12:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
	case 20:
	case 21:
	case 22:
	case 23:
	case 24:
	case 25:
	case 26:
	case 27:
	case 28:
		_idleTicks = 0;

		if (_slots->_animIndex[0] == -1) {
			if (_entity->getAnimStatus() != 2) {
				_state = 0;
			}
		} else if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 31:
	case 77:
	case 78:
		break;

	case 63:
	case 65:
	case 66:
	case 67:
	case 68:
	case 69:
	case 70:
	case 71:
	case 72:
	case 73:
	case 74:
	case 75:
	case 76:
		if ((_flags & kFlagStayCombat) != 0) {
			if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots[39]._animIndex[0], 39);
			}
		} else if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 64:
		if (_entity->getAnimStatus() != 2) {
			if (!_deadTimer) {
				_deadTimer = 420;
			}

			if (!--_deadTimer) {
				_flags &= ~kFlagAlive;
				world->_scene->hide(_entity);
			}
		}

		break;

	case 81:
		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots[82]._animIndex[0], 82);
		}

		break;

	case 82:
		if (_entity->getAnimStatus() != 2) {
			int roll = (int)(int64)(float)(_engine->frand() * 3.0);

			if (roll == 1) {
				playStateAnim(this, _slots[83]._animIndex[0], 83);
			} else {
				playStateAnim(this, _slots[82]._animIndex[0], 82);
			}
		}

		break;

	case 83:
		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 88:
		if (_seesMain && _engine->metersToUnits(_pathRange) > _distanceToMain) {
			_state = 90;
		} else {
			if (!_waypoints || _waypointIndex < 0) {
				warning("Character::updateCpu(): character %s has no waypoint %d", _name, _waypointIndex);

				_state = 0;

				break;
			}

			Vec3 *waypoint = &_waypoints[_waypointIndex];

			if (!walkToward(_walkSlot, waypoint->_x, waypoint->_y, waypoint->_z)) {
				++_waypointIndex;
				--_waypointCount;
				_entity->playAnim(0, 0);

				if (!_waypointCount) {
					if (_nextState == -1) {
						_state = 0;
					} else {
						_state = _nextState;
						_nextState = -1;
					}
				}
			}
		}

		break;

	case 89:
	case 90:
		if (_state == 89) {
			if (!_pathPoly || _waypointIndex < 0 || _waypointIndex >= _pathPoly->_pointCount) {
				warning("Character::updateCpu(): character %s has no path point %d", _name, _waypointIndex);
			} else {
				Vec3 *point = &_pathPoly->_points[_waypointIndex];

				turnToward(point->_x, point->_y, point->_z);
			}

			_state = 88;
		}

		_entity->startPathAnim(_slots[_walkSlot]._animIndex[0], nullptr, 1);

		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 91:
		if (_pathPoly && _pathPoly->_pointCount) {
			_walkSlot = 10;
			_state = 88;
			_turnPending = 1;
			_nextState = 91;
			_entity->playAnim(0, 0);
			startPathFromPolygon(_pathPoly);
		}

		break;

	default:
		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;
	}

	if (!_engine->_busyThisTick) {
		updateStepEvents();
	}
}

int Character::updateCpuAfterAnimation() {
	World *world = &_engine->_world;
	Character *mainCharacter = world->_mainCharacter;

	if (!_entity) {
		return 1;
	}

	if ((_flags & kFlagAlive) == 0) {
		_aggressive = 0;

		return 1;
	}

	if (!mainCharacter) {
		warning("Character::updateCpuAfterAnimation(): no main character");

		return 1;
	}

	if (_pushFrames && _room == mainCharacter->_room) {
		Vec3 current;
		Vec3 moved;
		Vec3 scaled;
		Vec3 scratch;

		_entity->getVector(&current, 0);
		moved = *Vec3::subtract(&scratch, &current, Vec3::scale(&scaled, &_pushDirection, _pushStep));
		_entity->setVector(&moved, 0);
	}

	if (_room == mainCharacter->_room || _inMainRoomZone) {
		if (_inMainRoomZone) {
			_entity->setVector(&_lastGoodPosition, 0);
			_flags |= kFlagCollision;
		} else {
			if (_autoWalk && ((_state != 31 && _state != 88) || _pushFrames)) {
				Vec3 current;

				_entity->getVector(&current, 0);

				if (isPointInsideRoom(current)) {
					int blockedByRange = collidesWithObjectRanges();
					int blockedByCharacter = collidesWithCharacters();

					if (blockedByCharacter + blockedByRange) {
						Vec3 height;

						_entity->getVector(&height, 0);
						_lastGoodPosition._y = height._y;
						_entity->setVector(&_lastGoodPosition, 0);
						_flags |= kFlagCollision;
					} else {
						_entity->getVector(&_lastGoodPosition, 0);
					}
				} else {
					Vec3 height;

					_entity->getVector(&height, 0);
					_lastGoodPosition._y = height._y;
					_entity->setVector(&_lastGoodPosition, 0);
					_flags |= kFlagCollision;
				}
			}

			setFlag(1, 1);
			scanObjects();

			if (_pushingCount) {
				Vec3 scratch;
				float share = (float)(1 / _pushingCount);

				_pushAccumulated = *Vec3::scale(&scratch, &_pushAccumulated, share);
			}
		}
	} else {
		_entity->setVector(&_lastGoodPosition, 0);
		_flags |= kFlagCollision;
		_aggressive = 0;
	}

	return 1;
}

void Character::updatePlayer() {
	World *world = &_engine->_world;
	KeyInput *keys = _engine->_keyInput;
	CharacterCombat *combat = _engine->_characterCombat;

	if (world->_mainCharacter != this || !_entity) {
		return;
	}

	if (_currentDialog) {
		if (_entity->getAnimStatus() != 4 && _entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		return;
	}

	int frame;
	int animPosition = _entity->getAnimPosition(&frame);

	if (_sensorState != _state) {
		_sensorState = -1;
		_lastHitSensor = 0;
		_lastTargetSensor = 0;
	}

	if (animPosition != _sensorAnimIndex) {
		hideSensorSet(&_animSet->_defaultEvents);
		hideSensorSet(&_animSet->_animEventLists[_sensorAnimIndex]);
		_sensorAnimIndex = animPosition;
	}

	if (_state != 64 && _state != 31) {
		updateSensorSetVisibility(&_animSet->_defaultEvents, frame);
		updateSensorSetVisibility(&_animSet->_animEventLists[animPosition], frame);
	}

	if ((_interfaceObject && _interfaceObject->_isOpen) || (world->_menuInterface && world->_menuInterface->_isOpen)) {
		return;
	}

	if (_controlCode._first) {
		while (_controlCode.run()) {
		}
	}

	if (_slots[2]._animIndex[0] < 0) {
		if ((uint32)_state > 1) {
			if (_state == 2 || _state == 7 || _state == 8) {
				_backstep._x = 1.0f;
			} else {
				_backstep._x = 0.0f;
			}
		} else if (_backstep._x == 0.0f) {
			_backstep._x = 2.0f;
		} else {
			_backstep._x = 1.0f;
		}
	}

	++_animSet->_handicapTick;
	_attackKeyAccepted = 0;

	if (isActionDown(kActionHelp) && !keys->_actions[kActionHelp]._wasDown && !_engine->_cutRunningPrevTick && _room && _room->_hint[0]) {
		say(_room->_hint, 0, 0);
	}

	bool standbyBody = false;

	switch (_state) {
	case 0:
	case 1:
		standbyBody = true;

		break;

	case 2:
		_pushing = 0;
		_idleTicks = 0;
		_entity->getVector(&_tickStartPosition, 0);

		if (_slots[2]._animIndex[0] >= 0) {
			if (isActionDown(kActionBackstep)) {
				_entity->playSequence(_slots[2]._animIndex[0], nullptr);
				_state = 2;
				_entity->getVector(&_lastPosition, 0);
			} else if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}

			if (isActionDown(kActionTurnRight)) {
				float turnAngle = (float)((double)(float)((double)(float)((double)_animSet->_turnSpeedBack / 2.0) * kPi) / 180.0);

				_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			} else if (isActionDown(kActionTurnLeft)) {
				float turnAngle = (float)((double)(float)(-(double)_animSet->_turnSpeedBack * kPi) / 180.0);

				_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			}
		} else {
			if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}

			float step = 0.2f;

			if (_backstep._y - step >= 0.0f) {
				_state = 2;
				_entity->rotate(2, 0.0f, step, 0.0f, 0.0f);
			} else {
				_entity->rotate(2, 0.0f, _backstep._y, 0.0f, 0.0f);
				playStateAnim(this, _slots->_animIndex[0], 0);
			}

			_backstep._y = _backstep._y - step;
		}

		break;

	case 3:
		_idleTicks = 0;

		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 5:
		_idleTicks = 0;
		_entity->getVector(&_tickStartPosition, 0);

		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots[39]._animIndex[0], 39);
		}

		break;

	case 6:
	case 30:
		playStateAnim(this, _slots->_animIndex[0], 0);

		break;

	case 7:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (_slots[7]._animIndex[0] < 0) {
			if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}

			_state = 7;
		} else if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots[7]._animIndex[0], 7);
		}

		if (isActionDown(kActionTurnLeft)) {
			float turnAngle = (float)((double)(float)(-(double)_animSet->_turnSpeedStop * kPi) / 180.0);

			_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		} else {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 8:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (_slots[8]._animIndex[0] < 0) {
			if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}

			_state = 8;
		} else if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots[8]._animIndex[0], 8);
		}

		if (isActionDown(kActionTurnRight)) {
			float turnAngle = (float)((double)(float)((double)_animSet->_turnSpeedStop * kPi) / 180.0);

			_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		} else {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 10:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if ((isActionDown(kActionRun) || isActionDown(kActionRunOther)) && isActionDown(kActionWalk) && _slots[11]._animIndex[0] >= 0) {
			_entity->playSequence(_slots[11]._animIndex[0], nullptr);
			_state = 11;
			_entity->getVector(&_lastPosition, 0);
		} else {
			if (isActionDown(kActionWalk) && !_pushing) {
				_entity->playSequence(_slots[10]._animIndex[0], nullptr);
				_state = 10;
				_entity->getVector(&_lastPosition, 0);
			} else if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}

			if (isActionDown(kActionTurnRight)) {
				float turnAngle = (float)((double)(float)((double)_animSet->_turnSpeedWalk * kPi) / 180.0);

				_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			} else if (isActionDown(kActionTurnLeft)) {
				float turnAngle = (float)((double)(float)(-(double)_animSet->_turnSpeedWalk * kPi) / 180.0);

				_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			}
		}

		break;

	case 11:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (isActionDown(kActionRun) || isActionDown(kActionRunOther) || !isActionDown(kActionWalk)) {
			if ((isActionDown(kActionRun) || isActionDown(kActionRunOther)) && isActionDown(kActionWalk)) {
				if (_pushing) {
					playStateAnim(this, _slots[57]._animIndex[0], 57);
				} else {
					_entity->playSequence(_slots[11]._animIndex[0], nullptr);
					_state = 11;
					_entity->getVector(&_lastPosition, 0);
					_breath = _breath + _takeABreathIncRun;

					if (_breath > (double)_takeABreathMax) {
						_breath = _takeABreathMax;
					}
				}
			} else if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}
		} else {
			_entity->playSequence(_slots[10]._animIndex[0], nullptr);
			_state = 10;
			_entity->getVector(&_lastPosition, 0);
		}

		{
			Vec3 current;

			_entity->getVector(&current, 0);
			current._y = _position._y + _combatVector._y;
			_entity->setVector(&current, 0);
			_lastPosition = current;
		}

		if (isActionDown(kActionTurnRight)) {
			float turnAngle = (float)((double)(float)((double)_animSet->_turnSpeedRun * kPi) / 180.0);

			_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		} else if (isActionDown(kActionTurnLeft)) {
			float turnAngle = (float)((double)(float)(-(double)_animSet->_turnSpeedRun * kPi) / 180.0);

			_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		}

		break;

	case 12:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
	case 20:
	case 21:
	case 22:
	case 23:
	case 24:
	case 25:
	case 26:
	case 27:
	case 28:
		_idleTicks = 0;

		if (keys->anyKeyDown(keys->_keyState) || _entity->getAnimStatus() != 2 || _engine->_mouseButtonLeft) {
			combat->_prevMouseButton = 0;

			if (++_specialStandbyIndex + 12 >= 28 || _slots[_specialStandbyIndex + 12]._animIndex[0] < 0) {
				_specialStandbyIndex = 0;
			}

			playStateAnim(this, _slots->_animIndex[0], 0);
			standbyBody = true;
		}

		break;

	case 29:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;
		runTriggerScripts();

		if (_objectScriptRunning) {
			examineOrOperateObject(_currentObject, 0);
		}

		{
			float keptY = _position._y;
			Vec3 current;

			_entity->getVector(&current, 0);
			_position = current;
			_position._y = keptY;
			_lastGoodPosition._x = _position._x;
			_lastGoodPosition._y = _position._y;
			_lastGoodPosition._z = _position._z;
			_flags &= ~kFlagCollision;
			_snapshotPosition._x = _position._x;
			_snapshotPosition._y = _position._y;
			_snapshotPosition._z = _position._z;
			_engine->_busyThisTick = 1;
			_pushFrames = 0;
		}

		break;

	case 31:
	case 64:
		break;

	case 32:
	case 33:
	case 34:
	case 35:
		_idleTicks = 0;

		if (!isActionDown(kActionCombat)) {
			playStateAnim(this, _slots[38]._animIndex[0], 38);

			break;
		}

		{
			int attackFrame;

			_entity->getAnimPosition(&attackFrame);

			AnimSlot *setSlots = _animSet->_slots;

			if (isActionDown(kActionStepBackCombatOther)) {
				int attackKey = 0;

				if (setSlots[32]._frameThreshold[setSlots[32]._current] && isActionDown(kActionAttackUp) && !keys->_actions[kActionAttackUp]._wasDown && attackFrame > setSlots[32]._frameThreshold[setSlots[32]._current]) {
					attackKey = kActionAttackUp;
				}

				if (setSlots[33]._frameThreshold[setSlots[33]._current] && isActionDown(kActionAttackMid) && !keys->_actions[kActionAttackMid]._wasDown && attackFrame > setSlots[33]._frameThreshold[setSlots[33]._current]) {
					attackKey = kActionAttackMid;
				}

				if (setSlots[34]._frameThreshold[setSlots[34]._current] && isActionDown(kActionAttackDown) && !keys->_actions[kActionAttackDown]._wasDown && attackFrame > setSlots[34]._frameThreshold[setSlots[34]._current]) {
					attackKey = kActionAttackDown;
				}

				if (attackKey) {
					_attackKeyAccepted = 1;
					++_animSet->_handicapAttacks;

					if (_animSet->_handicapTick >= _animSet->_handicapWindow) {
						if (_animSet->_handicapAttacks > _animSet->_handicapAllowed) {
							_animSet->_handicapTick = 0;
							_animSet->_handicapAttacks = 0;
						}
					} else if (_animSet->_handicapAttacks > _animSet->_handicapAllowed) {
						_animSet->_handicapTick = 0;
						_animSet->_handicapAttacks = 0;

						break;
					}
				} else if (_entity->getAnimStatus() != 2) {
					playStateAnim(this, _slots[39]._animIndex[0], 39);
				}

				if (attackKey == kActionAttackUp) {
					playAttackAnim(this, 32, true);
					_entity->setVector(&_combatPosition, 0);
				}

				if (attackKey == kActionAttackMid) {
					playAttackAnim(this, 33, false);
					_entity->setVector(&_combatPosition, 0);
				}

				if (attackKey == kActionAttackDown) {
					playAttackAnim(this, 34, false);
					_entity->setVector(&_combatPosition, 0);
				}
			} else {
				if (isActionDown(kActionStepFrontCombat)) {
					playStateAnim(this, _slots[40]._animIndex[0], 40);
				}

				if (isActionDown(kActionStepBackCombat)) {
					playStateAnim(this, _slots[41]._animIndex[0], 41);
				}

				if (isActionDown(kActionTurnRightCombat)) {
					playStateAnim(this, _slots[43]._animIndex[0], 43);
				}

				if (isActionDown(kActionTurnLeftCombat)) {
					playStateAnim(this, _slots[42]._animIndex[0], 42);
				}
			}
		}

		break;

	case 37:
		_pushing = 0;
		_idleTicks = 0;
		_entity->getVector(&_tickStartPosition, 0);

		{
			AnimTableEntry *setRecords = static_cast<AnimTableEntry *>(_animSet->_animRecords);
			Vec3 scratch;

			if (!isActionDown(kActionCombat)) {
				AnimTableEntry *stanceRecord = &setRecords[_slots[37]._animIndex[0]];

				_combatVector = *Vec3::scale(&scratch, stanceRecord->distance, &stanceRecord->direction);
				playStateAnim(this, _slots[38]._animIndex[0], 38);
			}

			if (_entity->getAnimStatus() != 2) {
				AnimTableEntry *stanceRecord = &setRecords[_slots[37]._animIndex[0]];

				_combatVector = *Vec3::scale(&scratch, stanceRecord->distance, &stanceRecord->direction);
				playStateAnim(this, _slots[39]._animIndex[0], 39);
			}
		}

		break;

	case 38:
		_idleTicks = 0;
		_combatVector = Vec3(0.0f, 0.0f, 0.0f);
		_entity->getVector(&_tickStartPosition, 0);

		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 39:
		_flags |= kFlagStayCombat;
		_idleTicks = 0;

		if (isActionDown(kActionCombat)) {
			if (isActionDown(kActionStepBackCombatOther)) {
				int attackKey = 0;

				if (isActionDown(kActionAttackUp) && !keys->_actions[kActionAttackUp]._wasDown) {
					attackKey = kActionAttackUp;
				}

				if (isActionDown(kActionAttackMid) && !keys->_actions[kActionAttackMid]._wasDown) {
					attackKey = kActionAttackMid;
				}

				if (isActionDown(kActionAttackDown) && !keys->_actions[kActionAttackDown]._wasDown) {
					attackKey = kActionAttackDown;
				}

				if (isActionDown(kActionParry) && !keys->_actions[kActionParry]._wasDown) {
					attackKey = kActionParry;
				}

				if (attackKey) {
					_attackKeyAccepted = 1;
					++_animSet->_handicapAttacks;

					if (_animSet->_handicapTick >= _animSet->_handicapWindow) {
						if (_animSet->_handicapAttacks > _animSet->_handicapAllowed) {
							_animSet->_handicapTick = 0;
							_animSet->_handicapAttacks = 0;
						}
					} else if (_animSet->_handicapAttacks > _animSet->_handicapAllowed) {
						_animSet->_handicapTick = 0;
						_animSet->_handicapAttacks = 0;

						break;
					}
				}

				if (attackKey == kActionAttackUp) {
					playAttackAnim(this, 32, true);
				}

				if (attackKey == kActionAttackMid) {
					playAttackAnim(this, 33, false);
				}

				if (attackKey == kActionAttackDown) {
					playAttackAnim(this, 34, false);
				}
			} else {
				if (isActionDown(kActionStepFrontCombat)) {
					playStateAnim(this, _slots[40]._animIndex[0], 40);
				}

				if (isActionDown(kActionStepBackCombat)) {
					playStateAnim(this, _slots[41]._animIndex[0], 41);
				}

				if (isActionDown(kActionTurnRightCombat)) {
					playStateAnim(this, _slots[43]._animIndex[0], 43);
				}

				if (isActionDown(kActionTurnLeftCombat)) {
					playStateAnim(this, _slots[42]._animIndex[0], 42);
				}
			}

			_entity->getVector(&_combatPosition, 0);
		} else {
			playStateAnim(this, _slots[38]._animIndex[0], 38);
		}

		if (_state == 39) {
			if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots[39]._animIndex[0], 39);
			}
		} else {
			_flags &= ~kFlagCollision;
			_engine->_display->setCursorVisible(0);
		}

		break;

	case 40:
	case 41:
		_idleTicks = 0;
		_entity->getVector(&_tickStartPosition, 0);

		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots[39]._animIndex[0], 39);
		}

		if (isActionDown(kActionTurnRightCombat)) {
			float turnAngle = (float)((double)(float)((double)_animSet->_turnSpeedStop * kPi) / 180.0);

			_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		}

		if (isActionDown(kActionTurnLeftCombat)) {
			float turnAngle = (float)((double)(float)(-(double)_animSet->_turnSpeedStop * kPi) / 180.0);

			_entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		}

		break;

	case 42:
		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots[39]._animIndex[0], 39);
		}

		_entity->rotate(2, 0.0f, -0.030207621f, 0.0f, 0.0f);

		break;

	case 43:
		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots[39]._animIndex[0], 39);
		}

		_entity->rotate(2, 0.0f, 0.030207621f, 0.0f, 0.0f);

		break;

	case 55:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 56:
		_idleTicks = 0;
		_entity->getVector(&_tickStartPosition, 0);

		if (_pendingAnimSet == _animSet) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		} else if (_slots[56]._animIndex[0] < 0 || _entity->getAnimStatus() != 2) {
			if (!setAnimSet(_pendingAnimSet)) {
				_engine->_debugLog->logError("Can't set new animset %s for character %s", _pendingAnimSet ? _pendingAnimSet->_name : "", _name);
			}

			if (_slots[55]._animIndex[0] < 0) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			} else {
				playStateAnim(this, _slots[55]._animIndex[0], 55);
			}
		}

		break;

	case 57:
		_idleTicks = 0;

		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		_pushing = 1;

		break;

	case 59:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (_entity->getAnimStatus() != 2) {
			if (isActionDown(kActionStrafeLeft)) {
				playStateAnim(this, _slots[59]._animIndex[0], 59);
			} else {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}
		}

		break;

	case 60:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (_entity->getAnimStatus() != 2) {
			if (isActionDown(kActionStrafeRight)) {
				playStateAnim(this, _slots[60]._animIndex[0], 60);
			} else {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}
		}

		break;

	case 61:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (_entity->getAnimStatus() != 2) {
			if (isActionDown(kActionAdditionalStrafeLeft)) {
				playStateAnim(this, _slots[61]._animIndex[0], 61);
			} else {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}
		}

		break;

	case 62:
		_entity->getVector(&_tickStartPosition, 0);
		_idleTicks = 0;

		if (_entity->getAnimStatus() != 2) {
			if (isActionDown(kActionAdditionalStrafeRight)) {
				playStateAnim(this, _slots[62]._animIndex[0], 62);
			} else {
				playStateAnim(this, _slots->_animIndex[0], 0);
			}
		}

		break;

	case 63:
	case 65:
	case 66:
	case 67:
	case 68:
	case 69:
	case 70:
	case 71:
	case 72:
	case 73:
	case 74:
	case 75:
	case 76:
		_entity->getVector(&_tickStartPosition, 0);

		if ((_flags & kFlagStayCombat) != 0) {
			if (_entity->getAnimStatus() != 2) {
				playStateAnim(this, _slots[39]._animIndex[0], 39);
			}
		} else if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;

	case 77:
	case 79:
		if (_entity->getAnimStatus() != 2) {
			_entity->playAnim(_slots[79]._animIndex[0], 0);
			_state = 79;
			_lastStepKey = -1;
		}

		break;

	case 78:
	case 80:
		if (_entity->getAnimStatus() != 2) {
			_entity->playAnim(_slots[80]._animIndex[0], 0);
			_state = 80;
			_lastStepKey = -1;
		}

		break;

	case 88:
		if (combat->_prevMouseButton || !_engine->_mouseButtonLeft) {
			if (!_waypoints || _waypointIndex < 0) {
				warning("Character::updatePlayer(): character %s has no waypoint %d", _name, _waypointIndex);

				_state = 0;

				break;
			}

			Vec3 *waypoint = &_waypoints[_waypointIndex];

			if (!walkToward(_walkSlot, waypoint->_x, waypoint->_y, waypoint->_z)) {
				++_waypointIndex;
				--_waypointCount;
				_entity->playAnim(0, 0);

				if (!_waypointCount) {
					_state = 0;
				}
			}
		} else {
			_state = 90;
			_turnPending = 1;
			_nextState = 88;
			_clickPoint = _engine->_walkTargetPosition;

			if (isActionDown(kActionRun)) {
				_walkSlot = 11;
			} else {
				_walkSlot = 10;
			}
		}

		break;

	case 90:
		_entity->startPathAnim(_slots[_walkSlot]._animIndex[0], nullptr, 1);

		if (_entity->getAnimStatus() != 2) {
			if (_nextState == -1) {
				playStateAnim(this, _slots->_animIndex[0], 0);
			} else {
				_state = _nextState;

				if (_state == 88) {
					startPath(_clickPoint._x, _clickPoint._y, _clickPoint._z, 0);
					_entity->playAnim(0, 0);
				}

				_nextState = -1;
			}
		}

		break;

	default:
		if (_entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}

		break;
	}

	if (standbyBody) {
		_flags &= ~kFlagStayCombat;
		_entity->getVector(&_tickStartPosition, 0);
		_combatVector = Vec3(0.0f, 0.0f, 0.0f);

		if (!isActionDown(kActionCombat) || _slots[37]._animIndex[0] == -1) {
			if (_pushing || (keys->_keyState[31] & kKeyDownMask) == 0 || combat->_prevWeaponKey || world->_disableChangeOfWeapon || _engine->_cutRunningPrevTick) {
				if (!_pushing) {
					if (!isActionDown(kActionRun) && !isActionDown(kActionRunOther) && isActionDown(kActionWalk)) {
						_entity->playSequence(_slots[10]._animIndex[0], nullptr);
						_state = 10;
						_entity->getVector(&_lastPosition, 0);
					}

					if ((isActionDown(kActionRun) || isActionDown(kActionRunOther)) && isActionDown(kActionWalk)) {
						if (_slots[11]._animIndex[0] < 0) {
							_entity->playSequence(_slots[10]._animIndex[0], nullptr);
							_state = 10;
						} else {
							_entity->playSequence(_slots[11]._animIndex[0], nullptr);
							_state = 11;
						}

						_entity->getVector(&_lastPosition, 0);
					}
				}

				if (isActionDown(kActionBackstep)) {
					if (_slots[2]._animIndex[0] < 0) {
						if (_backstep._x == 1.0f) {
							if (isActionDown(kActionBackstep) && !keys->_actions[kActionBackstep]._wasDown) {
								_state = 2;
								_backstep._y = kFloatPi;
							}
						} else {
							_backstep._y = kFloatPi;
							_state = 2;
						}
					} else {
						_entity->playSequence(_slots[2]._animIndex[0], nullptr);
						_state = 2;
						_entity->getVector(&_lastPosition, 0);
					}
				}

				if (isActionDown(kActionTurnLeft)) {
					if (_slots[7]._animIndex[0] < 0) {
						_state = 7;
						_lastStepKey = -1;

						Vec3 current;

						_entity->getVector(&current, 0);
						current._y = _position._y + _combatVector._y;
						_entity->setVector(&current, 0);
						_lastPosition = current;
					} else {
						playStateAnim(this, _slots[7]._animIndex[0], 7);
					}
				}

				if (isActionDown(kActionTurnRight)) {
					if (_slots[8]._animIndex[0] < 0) {
						_state = 8;
						_lastStepKey = -1;

						Vec3 current;

						_entity->getVector(&current, 0);
						current._y = _position._y + _combatVector._y;
						_entity->setVector(&current, 0);
						_lastPosition = current;
					} else {
						playStateAnim(this, _slots[8]._animIndex[0], 8);
					}
				}

				if (++_idleTicks > _nextStandbyTime) {
					_nextStandbyTime = (int)(int64)(float)(_engine->frand() * (double)_standbyTicksRange) + _standbyTicksMin;
					playStateAnim(this, _slots[_specialStandbyIndex + 12]._animIndex[0], _specialStandbyIndex + 12);
				}

				if ((uint32)_state > 1) {
					_flags &= ~kFlagCollision;
					_engine->_display->setCursorVisible(0);
				} else if (_entity->getAnimStatus() != 2) {
					playStateAnim(this, _slots->_animIndex[0], 0);
				}
			} else if (scumm_stricmp(_entity->getName(), "bas_dummybarby") == 0 || scumm_stricmp(_entity->getName(), "ban_dummybarby") == 0) {
				if (_slots[56]._animIndex[0] < 0) {
					_state = 56;
					_lastStepKey = -1;
				} else {
					playStateAnim(this, _slots[56]._animIndex[0], 56);
				}

				if (scumm_stricmp(_entity->getName(), "bas_dummybarby")) {
					_pendingAnimSet = static_cast<AnimSet *>(_animSets.find("Sword"));
				} else {
					_pendingAnimSet = static_cast<AnimSet *>(_animSets.find("Walk"));
				}

				if (!_pendingAnimSet) {
					playStateAnim(this, _slots->_animIndex[0], 0);
				}
			}
		} else {
			playStateAnim(this, _slots[37]._animIndex[0], 37);
		}
	}

	if (_state == 1) {
		if (_breath <= (double)_takeABreathStart && _entity->getAnimStatus() != 2) {
			playStateAnim(this, _slots->_animIndex[0], 0);
		}
	} else if (!_state && _breath > (double)_takeABreathStart) {
		playStateAnim(this, _slots[1]._animIndex[0], 1);
	}

	if (_state != 11 && _breath > 0.0f) {
		_breath = _breath - _takeABreathIncRest;
	}

	combat->_prevWeaponKey = keys->_keyState[31] & kKeyDownMask;
	combat->_prevMouseButton = _engine->_mouseButtonLeft;

	if (!_engine->_busyThisTick) {
		updateStepEvents();
	}
}

int Character::updatePlayerAfterAnimation() {
	World *world = &_engine->_world;
	KeyInput *keys = _engine->_keyInput;
	CharacterCombat *combat = _engine->_characterCombat;
	int blockedByRange = 0;

	if (world->_mainCharacter != this || !_entity) {
		return 0;
	}

	if (_currentDialog) {
		if (collide(&blockedByRange)) {
			_entity->setVector(&_lastGoodPosition, 0);
			_flags |= kFlagCollision;
		}

		return examineOrOperateObject(nullptr, 0);
	}

	if (world->_menuInterface && world->_menuInterface->_isOpen) {
		return 0;
	}

	if (_interfaceObject) {
		_interfaceObject->update(world, this, keys->_keyState[keys->_actions[kActionInventory]._scanCode] & kKeyDownMask, &_inventory);

		if (_interfaceObject->_isOpen) {
			return 0;
		}
	}

	if (_state == 29) {
		if (!_engine->_doorSequenceRunning && !world->_disableCollision) {
			Vec3 current;

			_entity->getVector(&current, 0);
			_lastGoodPosition._y = current._y;
			_entity->setVector(&_lastGoodPosition, 0);
			_flags |= kFlagCollision;
		}

		return 0;
	}

	if (_pushFrames) {
		--_pushFrames;
	}

	if (_engine->_busyThisTick) {
		_pushFrames = 0;
		++combat->_idleTicks;
	}

	if (_pushFrames) {
		Vec3 current;
		Vec3 moved;
		Vec3 scaled;
		Vec3 scratch;

		_entity->getVector(&current, 0);
		moved = *Vec3::subtract(&scratch, &current, Vec3::scale(&scaled, &_pushDirection, _pushStep));
		_entity->setVector(&moved, 0);
	}

	if (collide(&blockedByRange)) {
		Vec3 current;

		_entity->getVector(&current, 0);
		_lastGoodPosition._y = current._y;
		_entity->setVector(&_lastGoodPosition, 0);
		_flags |= kFlagCollision;
	}

	if (_currentDialog) {
		combat->_idleTicks = 0;
		_idleTicks = 0;
	}

	setFlag(1, 1);
	scanObjects();
	runTriggerScripts();

	bool skipObjects = false;

	if ((_sayTicks > 0 || _sayCount) && !(_sayReadIndex >= 0 && _sayArg[_sayReadIndex])) {
		skipObjects = true;
	} else if (_engine->_cutRunningPrevTick) {
		skipObjects = true;
	}

	if (!skipObjects) {
		if (!_currentObject) {
			if ((isActionDown(kActionExamine) && !combat->_prevExamineKey) || (isActionDown(kActionOperate) && !combat->_prevDoKey)) {
				if (_interfaceObject && _inventory._selectedCount > 0) {
					if (combat->_textTableNullExamineWithObj && _sayTicks <= 0 && !_sayCount) {
						say(combat->_textTableNullExamineWithObj->next(), 0, 1);
					}
				} else if (combat->_textTableNullExamineDo && _sayTicks <= 0 && !_sayCount) {
					say(combat->_textTableNullExamineDo->next(), 0, 1);
				}
			}

			skipObjects = true;
		} else {
			if (isActionDown(kActionExamine) && !combat->_prevExamineKey) {
				if ((_currentObject->_flags & GameObject::kFlagExaminated) == 0) {
					_fighter->awardOne();
				}

				examineOrOperateObject(_currentObject, 1);
				_flags &= ~kFlagCollision;
				combat->_idleTicks = 0;
			}

			if (!_currentObject || !isActionDown(kActionOperate) || combat->_prevDoKey || (!blockedByRange && _currentObject->_operateRange != 0.0f)) {
				skipObjects = true;
			}
		}
	}

	if (skipObjects) {
		if (!_engine->_busyThisTick && combat->_idleTicks > (int)(int64)(float)(40.0 * _engine->_gameTick->_ticksPerSecond)) {
			if (combat->_textTableStandBy) {
				say(combat->_textTableStandBy->next(), 0, 1);
			}

			combat->_idleTicks = 0;
		}

		combat->_prevExamineKey = keys->_keyState[keys->_actions[kActionExamine]._scanCode] & kKeyDownMask;
		combat->_prevDoKey = keys->_keyState[keys->_actions[kActionOperate]._scanCode] & kKeyDownMask;

		return combat->_prevDoKey;
	}

	if ((_currentObject->_flags & GameObject::kFlagOperated) == 0) {
		_fighter->awardTwoAndCounter(_currentObject);
	}

	_state = 29;
	examineOrOperateObject(_currentObject, 0);
	_flags &= ~kFlagCollision;

	combat->_idleTicks = 0;
	combat->_prevDoKey = keys->_keyState[keys->_actions[kActionOperate]._scanCode] & kKeyDownMask;

	return 0;
}

Dialog *Character::runDialog() {
	World *world = &_engine->_world;
	KeyInput *keys = _engine->_keyInput;
	CharacterCombat *combat = _engine->_characterCombat;

	if (!_currentDialog) {
		return nullptr;
	}

	if (_dialogHidden) {
		return _currentDialog;
	}

	if (_currentSentence) {
		if (!_dialogTicksRef || *_dialogTicksRef <= 0) {
			Character *speaker = _currentSentence->_speaker;

			if (world->_dialogCameraFirst && _currentDialog->_otherSpeaker) {
				if (!speaker) {
					warning("Character::runDialog(): a sentence of character %s has no speaker", _name);
				} else {
					Vec3 lookPoint;
					Vec3 cameraPosition;
					Vec3 scratch;
					int hasHead;

					lookPoint = *speaker->getDialogLookPoint(&scratch, &hasHead);

					if (speaker != this && _currentDialog->_otherSpeaker != speaker) {
						_currentDialog->_otherSpeaker = speaker;
					}

					if (_currentDialog->_otherSpeaker->sideTowards(this)) {
						world->_dialogCameraSecond->getVector(&cameraPosition, 0);
					} else {
						world->_dialogCameraFirst->getVector(&cameraPosition, 0);
					}

					placeDialogCamera(&cameraPosition, &lookPoint);
				}
			}

			if (speaker) {
				speaker->say(_currentSentence->_text, 0, 1);

				int ticks = (int)(int64)(float)((double)(float)((double)_currentSentence->_textLength * speaker->_speechScale) * _engine->_gameTick->_ticksPerSecond);

				if (ticks < 140) {
					ticks = 140;
				}

				speaker->_sayTicks = ticks;
				_dialogTicksRef = &speaker->_sayTicks;
			}

			if (_currentSentence->_code._first) {
				ScriptInstruction instruction;

				instruction._next = _currentSentence->_code._first;
				_engine->_scriptEngine->forkThread(&instruction, _engine->_scriptEngine->_normalThreads, _currentSentence->_code._last);
			}

			_currentSentence = static_cast<DialogSentence *>(_currentSentence->_next);
			combat->_dialogStartPending = 1;
		}

		return _currentDialog;
	}

	if (_dialogTicksRef && *_dialogTicksRef > 0) {
		return _currentDialog;
	}

	int answerIndex = 0;
	int chosenIndex = -1;
	DialogAnswer *chosenAnswer = nullptr;
	float textY = 35.0f;
	float mouseY = 0.0f;

	if (_currentDialog->_answers._count) {
		if (combat->_dialogStartPending) {
			if (world->_dialogCameraFirst && _currentDialog->_otherSpeaker) {
				Vec3 cameraPosition;
				Vec3 lookPoint;
				Vec3 scratch;
				int hasHead;

				if (_currentDialog->_otherSpeaker->sideTowards(this)) {
					world->_dialogCameraSecond->getVector(&cameraPosition, 0);
				} else {
					world->_dialogCameraFirst->getVector(&cameraPosition, 0);
				}

				lookPoint = *getDialogLookPoint(&scratch, &hasHead);
				placeDialogCamera(&cameraPosition, &lookPoint);
			}

			_currentDialog->_beforeCode.run();
			combat->_dialogStartPending = 0;
		}

		if (((keys->_keyState[200] & kKeyDownMask) != 0 || (keys->_keyState[208] & kKeyDownMask) != 0) && !combat->_dialogKeyboardActive) {
			combat->_dialogKeyboardMode = mouseY;
			combat->_dialogKeyboardActive = 1;
			combat->_dialogSelection = 0;
			combat->_dialogPrevUpKey = 1;
			combat->_dialogPrevDownKey = 1;
		}

		int visibleAnswers = 0;

		for (NamedNode *node = _currentDialog->_answers._first; node; node = node->_next) {
			if ((static_cast<DialogAnswer *>(node)->_flags & kDialogAnswerUsed) == 0) {
				++visibleAnswers;
			}
		}

		if (combat->_dialogKeyboardActive && combat->_dialogKeyboardMode == mouseY) {
			if ((keys->_keyState[200] & kKeyDownMask) != 0 && !combat->_dialogPrevUpKey) {
				--combat->_dialogSelection;
			}

			if ((keys->_keyState[208] & kKeyDownMask) != 0 && !combat->_dialogPrevDownKey) {
				++combat->_dialogSelection;
			}

			combat->_dialogPrevUpKey = keys->_keyState[200] & kKeyDownMask;
			combat->_dialogPrevDownKey = keys->_keyState[208] & kKeyDownMask;
		}

		if (combat->_dialogSelection < 0) {
			combat->_dialogSelection = 0;
		}

		if (combat->_dialogSelection >= visibleAnswers) {
			combat->_dialogSelection = visibleAnswers - 1;
		}

		if (combat->_dialogKeyboardActive && combat->_dialogKeyboardMode != mouseY) {
			combat->_dialogKeyboardMode = -1.0f;
			combat->_dialogKeyboardActive = 0;
		}

		textY = 100.0f;

		for (NamedNode *node = _currentDialog->_answers._first; node; node = node->_next) {
			DialogAnswer *answer = static_cast<DialogAnswer *>(node);

			if ((answer->_flags & kDialogAnswerUsed) == 0 && answer->_text) {
				uint32 textWidth;
				float textHeight;
				char *line = reinterpret_cast<char *>(_engine->_speech->playTextSample(_name, reinterpret_cast<uint8 *>(answer->_text), nullptr, 0));

				_engine->_textOverlay->measureText(&textWidth, &textHeight, line);
				textY = textY - (textHeight + 1.0f);
			}
		}

		for (NamedNode *node = _currentDialog->_answers._first; node; node = node->_next) {
			DialogAnswer *answer = static_cast<DialogAnswer *>(node);

			if ((answer->_flags & kDialogAnswerUsed) == 0) {
				int color = kDialogAnswerColor;

				if (answer->_text) {
					uint32 textWidth;
					float textHeight;
					char *line = reinterpret_cast<char *>(_engine->_speech->playTextSample(_name, reinterpret_cast<uint8 *>(answer->_text), nullptr, 0));

					_engine->_textOverlay->measureText(&textWidth, &textHeight, line);

					if (combat->_dialogKeyboardActive) {
						if (answerIndex == combat->_dialogSelection) {
							color = kDialogAnswerSelectedColor;
							chosenIndex = answerIndex;
							chosenAnswer = answer;
						}
					} else if (mouseY > (double)textY && textY + textHeight > mouseY) {
						color = kDialogAnswerSelectedColor;
						chosenIndex = answerIndex;
						chosenAnswer = answer;
					}

					textY = (float)(_engine->_textOverlay->drawText(1.0f, textY, color, line) + 1.0);
				}

				++answerIndex;
			}
		}

		if (isActionDown(kActionOperate) && combat->_dialogKeyboardActive && chosenIndex >= 0) {
			_currentDialog->_lastAnswer = chosenAnswer;
			_currentDialog->_afterCode.run();
			combat->_dialogKeyboardMode = -1.0f;
			say(chosenAnswer->_text, 0, 1);

			if (!chosenAnswer->_text) {
				warning("Character::runDialog(): an answer of character %s has no text", _name);
			}

			int ticks = (int)(int64)(float)((double)(int)(int64)(float)((double)(chosenAnswer->_text ? strlen(chosenAnswer->_text) : 0) * _speechScale) * _engine->_gameTick->_ticksPerSecond);

			if (ticks < (int)(int64)(float)(2.0 * _engine->_gameTick->_ticksPerSecond)) {
				ticks = (int)(int64)(float)(2.0 * _engine->_gameTick->_ticksPerSecond);
			}

			_sayTicks = ticks;
			_dialogTicksRef = &_sayTicks;

			if (world->_dialogCameraFirst && _currentDialog->_otherSpeaker) {
				Vec3 cameraPosition;
				Vec3 lookPoint;
				Vec3 scratch;
				int hasHead;

				if (_currentDialog->_otherSpeaker->sideTowards(this)) {
					world->_dialogCameraSecond->getVector(&cameraPosition, 0);
				} else {
					world->_dialogCameraFirst->getVector(&cameraPosition, 0);
				}

				lookPoint = *getDialogLookPoint(&scratch, &hasHead);
				placeDialogCamera(&cameraPosition, &lookPoint);
			}

			if ((chosenAnswer->_flags & kDialogAnswerRepeatable) == 0) {
				chosenAnswer->_flags |= kDialogAnswerUsed;
			}

			if ((chosenAnswer->_flags & kDialogAnswerEndsDialog) != 0) {
				_currentDialog = nullptr;

				return nullptr;
			}

			startDialog(chosenAnswer->_tag);
		}

		return _currentDialog;
	}

	if (_dialogTicksRef && *_dialogTicksRef > 0) {
		return _currentDialog;
	}

	return nullptr;
}

} // End of namespace ZeroComico
