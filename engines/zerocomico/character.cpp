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

namespace {

const double kWalkEpsilon = 0.001;
const double kPi = 3.141592653589793;
const float kFloatPi = 3.14159265f;
const double kHalfPi = (double)1.5707964f;

const int kKeyDownMask = 0x80;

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

const int kObjectScanAutoCameraOnly = 0;
const int kCameraFieldOfView = 1111490560;
const int kDialogAnswerRepeatable = 1;
const int kDialogAnswerEndsDialog = 2;
const int kDialogAnswerUsed = 4;
const int kDialogAnswerColor = 2662650;
const int kDialogAnswerSelectedColor = 0xFFFFFF;

bool isActionDown(int action) {
	KeyInput *keys = g_engine->keyInput;

	return (keys->keyState[keys->actions[action].scanCode] & kKeyDownMask) != 0;
}

void playStateAnim(Character *character, int animIndex, int newState) {
	Vec3 current;

	character->entity->playAnim(animIndex, 0);
	character->state = newState;
	character->lastStepKey = -1;
	character->entity->getVector(&current, 0);
	current.y = character->position.y + character->combatVector.y;
	character->entity->setVector(&current, 0);
	character->lastPosition = current;
}

void playAttackAnim(Character *character, int slotIndex, bool useByteList) {
	AnimSlot *slot = &character->slots[slotIndex];
	int which;

	if (useByteList && slot->byteListLen) {
		which = slot->byteList[(int)slot->byteListPos];

		if (which < 0 || which >= 2) {
			warning("Character::updatePlayer(): attack list entry %d is out of range", which);

			which = 0;
		}

		playStateAnim(character, slot->animIndex[which], slotIndex);

		if (slot->byteListPos + 1 >= slot->byteListLen) {
			slot->byteListPos = 0;
		} else {
			++slot->byteListPos;
		}

		return;
	}

	which = slot->current;

	if (which < 0 || which >= 2) {
		warning("Character::updatePlayer(): attack animation %d is out of range", which);

		which = 0;
	}

	playStateAnim(character, slot->animIndex[which], slotIndex);

	if (slot->current + 1 >= slot->count) {
		slot->current = 0;
	} else {
		++slot->current;
	}
}

void placeDialogCamera(Vec3 *cameraPosition, Vec3 *lookPoint) {
	World *world = &g_engine->world;

	world->dialogCameraEntity->setVector(cameraPosition, 0);
	world->dialogCameraEntity->setVector(lookPoint, 1);
	world->currentCameraEntity = world->dialogCameraEntity;
	world->scene->setCamera(world->dialogCameraEntity, kCameraFieldOfView);
	world->updateCamera(world->mainCharacter, 3);
}

void setSpeechSpritesVisible(Character *character, int visible) {
	if (character->animSet && character->animSet->speechPanel) {
		character->animSet->speechPanel->setVisible(visible);
	} else if (!character->animSet && character->speechPanel) {
		character->speechPanel->setVisible(visible);
	}

	if (character->animSet && character->animSet->speechIcon) {
		if (visible) {
			g_engine->interfaceSpan->updateIconSprites();
		}

		character->animSet->speechIcon->setVisible(visible);
	} else if (!character->animSet && character->speechIcon) {
		if (visible) {
			g_engine->interfaceSpan->updateIconSprites();
		}

		character->speechIcon->setVisible(visible);
	}
}

} // End of anonymous namespace

FighterBase::FighterBase() {
}

int FighterBase::returnOneStub6() {
	return 1;
}

int FighterBase::returnOneStub7() {
	return 1;
}

int FighterBase::returnZeroStub1() {
	return 0;
}

Fighter::Fighter(Character *fighterOwner) : experience(1.0f), power(1.0f), weaponSkill(1.0f), agility(1.0f), money(5.0f), gainCounterA(0), gainCounterB(0), powerCounter(0), counter(0), owner(fighterOwner) {
	memset(unk0004, 0, sizeof(unk0004));
}

Fighter *Fighter::create(Character *fighterOwner) {
	return new Fighter(fighterOwner);
}

int Fighter::awardOne(GameObject *) {
	addExperience(1.0f);

	return 1;
}

int Fighter::awardTwoAndCounter(GameObject *object) {
	addExperience(2.0f);

	if (object->fighterAux->power != 0.0f) {
		addCounter(1.0f);
	}

	return 1;
}

int Fighter::levelUp(float amount) {
	addExperience(amount);
	addPower(amount);
	weaponSkill = amount + weaponSkill;
	agility = amount + agility;

	return 1;
}

int Fighter::addExperience(float amount) {
	experience = amount + experience;

	if (amount >= 0.0f) {
		gainCounterA = (int32)(int64)(float)((double)gainCounterA + amount);
		gainCounterB = (int32)(int64)(float)((double)gainCounterB + amount);

		if (gainCounterA > 10) {
			gainCounterA -= 10;
			levelUp(1.0f);
		}

		if (gainCounterB >= 30) {
			gainCounterB -= 30;
			levelUp(5.0f);
		}
	}

	return 1;
}

int Fighter::addPower(float amount) {
	power = amount + power;
	powerCounter = (int32)(int64)(float)((double)powerCounter + amount);

	if (powerCounter >= 10) {
		powerCounter -= 10;
		agility = agility + 2.0f;
	}

	return 1;
}

int Fighter::addCounter(float amount) {
	counter = (int32)(int64)(float)((double)counter + amount);

	if (counter >= 50) {
		powerCounter -= 50;
		weaponSkill = weaponSkill + 1.0f;
	}

	return 1;
}

int Fighter::awardDraw() {
	addExperience(5.0f);
	weaponSkill = weaponSkill + 3.0f;

	return 1;
}

float Fighter::getTotal() {
	return experience + power + weaponSkill + agility;
}

FighterAuxBase::FighterAuxBase() {
}

void *FighterAuxBase::returnZeroStub2(void *) {
	return nullptr;
}

FighterAux::FighterAux(GameObject *auxOwner) : power(0.0f), money(0.0f), strength(0.0f), unk0014(0), owner(auxOwner) {
	memset(unk0004, 0, sizeof(unk0004));
}

FighterAux *FighterAux::create(GameObject *auxOwner) {
	return new FighterAux(auxOwner);
}

FightArbiterBase::FightArbiterBase() : unk0004(0) {
}

FightArbiter::FightArbiter(void *arbiterOwner) : owner(arbiterOwner), winner(nullptr), unk0010(0), unk0014(0), unk0018(0) {
}

FightArbiter *FightArbiter::create(void *arbiterOwner) {
	return new FightArbiter(arbiterOwner);
}

Character *FightArbiter::resolve(Character *a, Character *b) {
	if (!a || !b) {
		return nullptr;
	}

	Fighter *fighterA = a->fighter;
	Fighter *fighterB = b->fighter;
	float totalA = fighterA->getTotal();
	float totalB = fighterB->getTotal();
	Character *winnerCharacter;
	Character *loserCharacter;

	if (totalA == totalB) {
		winnerCharacter = nullptr;
		loserCharacter = nullptr;
	} else if (totalA <= totalB) {
		winnerCharacter = b;
		loserCharacter = a;
	} else {
		winnerCharacter = a;
		loserCharacter = b;
	}

	if (winnerCharacter || loserCharacter) {
		g_engine->world.fightArbiter->winner = winnerCharacter;

		return winnerCharacter;
	}

	fighterA->awardDraw();
	fighterB->awardDraw();
	g_engine->world.fightArbiter->winner = nullptr;

	return nullptr;
}

EnergySampleList::EnergySampleList() : count(0), tickCounter(0), intervalTicks(70), currentSample(nullptr), lastEnergy(1.0e37f) {
	for (int i = 0; i < 8; ++i) {
		samples[i].level = 0.0f;
		samples[i].sample = nullptr;
		samples[i].intervalFrom = 0.0f;
		samples[i].intervalTo = 0.0f;
	}
}

CharacterCombat::CharacterCombat(ZeroComicoEngine *owner) : engine(owner), hitPartsParticles1(nullptr), hitPartsParticles2(nullptr), hitSkizzoForce(nullptr), hitPartCacheStarted(0), collisionEnabled(1),
	sayOverlay(nullptr), textTableStandBy(nullptr), textTableNullExamineDo(nullptr), textTableNullExamineWithObj(nullptr), idleTicks(0), prevExamineKey(0), prevDoKey(0), prevWeaponKey(0), prevMouseButton(0),
	dialogStartPending(1), dialogKeyboardMode(-1.0f), dialogKeyboardActive(0), dialogSelection(0), dialogPrevUpKey(0), dialogPrevDownKey(0) {
}

int CharacterCombat::findHitParts() {
	if (!hitPartCacheStarted) {
		hitPartsParticles1 = engine->world.scene->findParticlesByName("hit_HumanParts01");

		if (!hitPartsParticles1) {
			return 0;
		}

		hitPartsParticles2 = engine->world.scene->findParticlesByName("hit_HumanParts02");

		if (!hitPartsParticles2) {
			return 0;
		}

		hitSkizzoForce = engine->world.scene->findPhysicsForce("hit_Skizzo");

		if (!hitSkizzoForce) {
			return 0;
		}

		hitPartCacheStarted = 1;
	}

	return hitPartCacheStarted;
}

Character::Character() {
	ZeroComicoEngine *engine = g_engine;

	nickname[0] = 0;
	name[0] = 0;
	flags = kFlagAlive | kFlagVisible;
	entity = nullptr;
	animRecords = nullptr;
	faceLayer = nullptr;
	bodyLayer = nullptr;
	memset(filmTextures, 0, sizeof(filmTextures));
	memset(filmFrames, 0, sizeof(filmFrames));
	faceIndex = 0;
	faceSequence = nullptr;
	memset(faceSequences, 0, sizeof(faceSequences));
	faceSelected = 0;
	morphIndex = 0;
	morphCountdown = 0;
	morphDuration = 0;
	morphFrom = 0;
	morphTo = 0;
	morphSequence = nullptr;
	memset(morphSequences, 0, sizeof(morphSequences));
	morphSelected = 0;
	speechPanel = nullptr;
	speechIcon = nullptr;
	state = 0;
	startAnimIndex = -1;
	slots = nullptr;
	breath = 0.0f;
	memset(unk0190, 0, sizeof(unk0190));
	controlType = 2;
	fighter = Fighter::create(this);
	room = nullptr;
	memset(unk01B8, 0, sizeof(unk01B8));
	roomObjects = nullptr;
	currentObject = nullptr;
	usedObject = nullptr;
	idleTicks = 0;
	memset(unk01E0, 0, sizeof(unk01E0));
	unk01E4 = 0;
	waypointIndex = 0;
	waypointCount = 0;
	fighterAux = nullptr;
	waypoints = nullptr;
	animSet = nullptr;
	pendingAnimSet = nullptr;
	tickStartPosition = Vec3(0.0f, 0.0f, 0.0f);
	pushing = 0;
	combatVector = Vec3(0.0f, 0.0f, 0.0f);
	autoWalk = 0;
	maxEnergy = 100.0f;
	energy = maxEnergy;
	healthCriticalLevel = 0.30000001f;
	lastAnimIndex = -1;
	sampleCount = 0;

	for (int i = 0; i < 16; ++i) {
		samples[i] = nullptr;
	}

	sayCount = 0;
	sayReadIndex = -1;
	sayWriteIndex = -1;
	memset(sayText, 0, sizeof(sayText));
	memset(sayArg, 0, sizeof(sayArg));
	faceFilm = 2;
	unk52E0 = 0;
	lastStepKey = -1;
	memset(unk52E8, 0, sizeof(unk52E8));
	unk534C = 0;
	sayCurrentText = nullptr;
	sayShownText = nullptr;
	sayEntries = nullptr;
	sayTicks = 0;
	unk5360 = 0;
	speechColor = 16776960;
	speechScale = 0.0f;
	interfaceObject = nullptr;
	currentDialog = nullptr;
	dialogHidden = 0;
	dialogTicksRef = nullptr;
	currentSentence = nullptr;
	timerHook = 0;
	specialStandbyIndex = 0;
	lightOnTop = nullptr;
	takeABreathStart = 0.0f;
	takeABreathMax = 0.0f;
	takeABreathIncRun = 0.0f;
	takeABreathIncRest = 0.0f;
	sensorCounterA = 0;
	sensorCounterB = 0;
	sensorState = -1;
	pathPoly = nullptr;
	sensorAnimIndex = 0;
	triggerCount = 0;
	memset(triggerObjects, 0, sizeof(triggerObjects));
	objectScriptRunning = 0;
	triggerScriptRunning = 0;
	sensorAngle = 0.0f;
	lastParsedAnimSet = nullptr;
	cameraFactor = 0.51999998f;
	distanceToMain = 0.0f;
	walkSlot = 10;
	seesMain = 0;
	turnPending = 1;
	nextState = -1;
	unk5A24 = 0;
	attackPauseCounter = 0;
	attackDelayCounter = 0;
	jumpDelayCounter = 0;
	attackPauseMin = 4;
	attackPauseMax = 7;
	attackPauseLengthMin = 50;
	attackPauseLengthMax = 110;
	attackDelayMin = 10;
	attackDelayMax = 20;
	attackJumpMin = 1;
	attackJumpMax = 1;
	jumpDelayMin = 0;
	jumpDelayMax = 350;
	addJumpRange = 0.0f;
	jumpLength = 0.34999999f;
	baseJumpLength = 0.094999999f;
	powerMul = 1.0f;
	lastAttacker = nullptr;
	collisionRange = 0.28f;
	attackRange = 0.69999999f;
	pathRange = 3.0f;
	runPathIncAngle = 0.06981317f;
	inMainRoomZone = 0;
	pushFrames = 0;
	pushStep = 1.0f;
	deadTimer = 0;
	pushingCount = 0;
	memset(unk5AC4, 0, sizeof(unk5AC4));
	energyLevels = nullptr;
	addEnergy = -1.0f;
	addEnergyTicks = 0;
	attackKeyAccepted = 0;
	attackReactionLimit = 3;
	noJump = 0;
	standbyTicksMin = (int)(int64)(float)(11.0 * engine->gameTick->ticksPerSecond);
	standbyTicksRange = (int)(int64)(float)(6.0 * engine->gameTick->ticksPerSecond);
	nextStandbyTime = (int)(int64)(float)(engine->frand() * (double)standbyTicksRange) + standbyTicksMin;
	aggressive = 0;
	skipHitSample = 2.0f;
	skipHitJump = -1.0f;
	noCameraReset = 0;
}

Character::~Character() {
}

int Character::alwaysFalse() {
	return 0;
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

	TextStream memoryStream(g_engine->textContext);
	char token[1024];
	int result = 0;

	memoryStream.openMemory(keywords, -1);

	while (memoryStream.getToken(token) >= 0) {
		for (uint i = 0; i < ARRAYSIZE(flagKeywords); ++i) {
			if (scumm_stricmp(token, flagKeywords[i].keyword) == 0) {
				if (i < 8) {
					result |= flags & flagKeywords[i].mask;
				} else {
					result |= (flags & flagKeywords[i].mask) == 0;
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

	Vec3 a;
	Vec3 b;
	Vec3 difference;

	entity->getVector(&a, 0);
	b = other->lastPosition;
	a.y = b.y;

	return (float)Vec3::length(Vec3::subtract(&difference, &a, &b));
}

void Character::setFlag(int mask, int set) {
	if (set) {
		flags |= mask;
	} else {
		flags &= ~mask;
	}
}

int Character::updateStepEvents() {
	if (g_engine->lucifer->enabled3D) {
		if (entity && !entity->testFlag(32)) {
			return 0;
		}

		int unusedFrame;
		int animPosition = entity->getAnimPosition(&unusedFrame);

		if (lastAnimIndex != animPosition) {
			animSet->stepEvents.seek(animPosition, 0);
			lastAnimIndex = animPosition;
			unusedFrame = 0;
		}

		int sampleSlot;
		int nextSample = animSet->stepEvents.nextSample(&sampleSlot);

		if (nextSample == -2) {
			lastAnimIndex = -1;
		} else if (nextSample != -1 && nextSample >= 0 && nextSample < 16 && samples[nextSample]) {
			samples[nextSample]->playPositioned(0, 2, entity);
		}
	}

	return 1;
}

int Character::collidesWithCharacters() {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	Vec3 a;
	int blocked = 0;

	entity->getVector(&a, 0);

	for (Character *other = static_cast<Character *>(world->characters.first); other; other = static_cast<Character *>(other->next)) {
		if (other->state != 31 && other->state != 88 && other != this && (other->room == room || (this == world->mainCharacter && other->inMainRoomZone)) && (other->flags & kFlagAlive) != 0 && other->state != 64 && other->collisionRange != 0.0f && collisionRange != 0.0f) {
			Vec3 b;
			Vec3 difference;

			b = other->lastGoodPosition;
			a.y = b.y;
			difference = *Vec3::subtract(&difference, &a, &b);

			float distance = (float)Vec3::length(&difference);
			float meters = other->collisionRange + collisionRange;

			if (engine->metersToUnits(meters) >= distance) {
				if (other != world->mainCharacter) {
					++pushingCount;
					pushAccumulated.addAssign(&b);
				}

				blocked = 1;
			}
		}
	}

	return blocked;
}

int Character::collidesWithObjectRanges() {
	Vec3 a;

	entity->getVector(&a, 0);

	for (GameObject *object = roomObjects; object; object = object->nextActive) {
		if (entity != object->entity && (object->flags & 1) == 0 && object->operateRange != 0.0f && (object->flags & 2) != 0) {
			Vec3 b;
			Vec3 difference;

			object->entity->getVector(&b, 0);
			b.y = a.y;

			double distance = Vec3::length(Vec3::subtract(&difference, &a, &b));

			if (distance <= object->operateRange) {
				return 1;
			}
		}
	}

	return 0;
}

int Character::isPointInsideRoom(Vec3 pos) {
	if (!room || !room->currentMap) {
		warning("Character::isPointInsideRoom(): character has no room map");

		return 0;
	}

	RoomShape *outline = room->currentMap->getOutline();

	if (!outline->outline.size()) {
		return 0;
	}

	Point2 point(pos.x, pos.z);

	return room->currentMap->bsp.containsPoint(&point, kWalkEpsilon) == 0;
}

int Character::collide(int *blockedByRange) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;

	if (engine->portalsEnabled && world->mainCharacter == this) {
		crossPortal(this);
	}

	if (!engine->characterCombat->collisionEnabled) {
		return 0;
	}

	if ((state == 31 || state == 88) && !pushFrames) {
		return 0;
	}

	if (!room || !room->currentMap) {
		warning("Character::collide(): character has no room map");

		*blockedByRange = collidesWithObjectRanges();

		if (collidesWithCharacters() + *blockedByRange) {
			return 1;
		}

		entity->getVector(&lastGoodPosition, 0);

		return 0;
	}

	RoomShape *outline = room->currentMap->getOutline();

	if (!outline->outline.size()) {
		*blockedByRange = collidesWithObjectRanges();

		if (collidesWithCharacters() + *blockedByRange) {
			return 1;
		}

		entity->getVector(&lastGoodPosition, 0);

		return 0;
	}

	AnimTableEntry *records = static_cast<AnimTableEntry *>(animRecords);
	float stepLength = records[entity->getCurrentAnimIndex()].distance;

	if (stepLength == 0.0f && !pushing && !pushFrames) {
		return 0;
	}

	Vec3 a;
	Vec3 forward;
	Vec3 target;
	Vec3 scaled;
	Vec3 scratch;

	entity->getVector(&a, 0);
	entity->getForwardVector(&forward);

	if (isActionDown(kActionBackstep)) {
		target = *Vec3::subtract(&scratch, &a, Vec3::scale(&scaled, &forward, engine->metersToUnits(0.055f)));
	} else if (isActionDown(kActionRun) || isActionDown(kActionRunOther)) {
		target = *Vec3::add(&scratch, &a, Vec3::scale(&scaled, &forward, engine->metersToUnits(0.055f)));
	} else {
		target = *Vec3::add(&scratch, &a, Vec3::scale(&scaled, &forward, engine->metersToUnits(0.16500001f)));
	}

	if (pushing) {
		if (isActionDown(kActionBackstep)) {
			target = *Vec3::subtract(&scratch, &a, Vec3::scale(&scaled, &forward, engine->metersToUnits(0.495f)));
		} else if (isActionDown(kActionRun) || isActionDown(kActionRunOther)) {
			target = *Vec3::add(&scratch, &a, Vec3::scale(&scaled, &forward, engine->metersToUnits(0.27500001f)));
		} else {
			target = *Vec3::add(&scratch, &a, Vec3::scale(&scaled, &forward, engine->metersToUnits(0.495f)));
		}
	}

	Point2 startPoint(a.x, a.z);
	Point2 endPoint(target.x, target.z);
	Segment2 movement(&startPoint, &endPoint);
	Bsp *bsp = &room->currentMap->bsp;

	if (world->mainCharacter != this) {
		return 1;
	}

	movement.computeNormal();
	Bsp::setLastWallEdge(0.0f, 0.0f, 0.0f, 0.0f);

	int wallState = bsp->classify(&movement, kWalkEpsilon);
	int insideObjects = 0;
	int hitObjectEdge = 0;

	for (GameObject *object = roomObjects; object; object = object->nextActive) {
		if ((!object->owner || (object->owner->flags & kFlagAlive) != 0) && object->polygon && (object->flags & GameObject::kFlagCollision) != 0) {
			insideObjects += object->polygon->containsXZ(a.x, a.y, a.z);
		}
	}

	if (state == 11 || state == 10) {
		float limit = 1.0e37f;

		if (!insideObjects) {
			for (GameObject *object = roomObjects; object; object = object->nextActive) {
				if ((!object->owner || (object->owner->flags & kFlagAlive) != 0) && object->polygon && (object->flags & GameObject::kFlagCollision) != 0) {
					Polygon *polygon = object->polygon;

					for (int k = 0; k < polygon->pointCount; ++k) {
						Vec3 edgeStart = polygon->points[k];
						Vec3 edgeEnd = polygon->points[(k + 1) % polygon->pointCount];
						Point2 edgeStart2(edgeStart.x, edgeStart.z);
						Point2 edgeEnd2(edgeEnd.x, edgeEnd.z);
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
									hitStart.x = a.x;
									hitStart.z = a.z;
									hitStart.y = 0.0f;
									hit.y = 0.0f;

									float hitDistance = Vec3::distance(&hitStart, &hit);

									if (hitDistance < limit) {
										Bsp::setLastWallEdge(edgeEnd.x, edgeEnd.z, edgeStart.x, edgeStart.z);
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
			PathGraph::nearestWallHit(room->currentMap, movement, limit);
		}

		if ((wallState == 2 || hitObjectEdge) && !insideObjects) {
			Segment2 lastEdge;
			Segment2 wallEdge(Bsp::copyLastWallEdge(&lastEdge));

			wallEdge.computeNormal();

			Vec3 wallNormal((float)wallEdge.normal.x, 0.0f, (float)wallEdge.normal.y);
			Vec3 facing;
			Vec3 normalized;

			entity->getForwardVector(&facing);
			facing.y = 0.0f;
			facing = *Vec3::normalize(&normalized, &facing);
			wallNormal = *Vec3::normalize(&normalized, &wallNormal);

			float angle = (float)acos((double)Vec3::dot(&wallNormal, &facing));
			if (angle <= 0.34906584f) {
				if (state == 10 || state == 11) {
					pushing = 1;
				}
			} else {
				pushing = 0;

				if ((float)(kHalfPi - angle) > 0.08726646f) {
					angle = 1.4835298f;
				}

				Vec3 side;

				side = *Vec3::cross(&scratch, &wallNormal, &facing);
				side = *Vec3::normalize(&normalized, &side);

				if (side.y <= 0.0f) {
					if (!isActionDown(kActionTurnRight)) {
						entity->rotate(2, 0.0f, -(float)(kHalfPi - angle), 0.0f, 0.0f);
					}
				} else if (!isActionDown(kActionTurnLeft)) {
					entity->rotate(2, 0.0f, (float)(kHalfPi - angle), 0.0f, 0.0f);
				}
			}

			return 1;
		}

		if (!wallState && !insideObjects && isPointInsideRoom(a)) {
			*blockedByRange = collidesWithObjectRanges();

			if (collidesWithCharacters() + *blockedByRange) {
				return 1;
			}

			entity->getVector(&lastGoodPosition, 0);
			lastGoodPosition.y = position.y + combatVector.y;

			return 0;
		}

		return 1;
	}

	pushing = 0;

	Vec3 current;

	entity->getVector(&current, 0);

	if (wallState || insideObjects || !isPointInsideRoom(current)) {
		return 1;
	}

	*blockedByRange = collidesWithObjectRanges();

	if (collidesWithCharacters() + *blockedByRange) {
		return 1;
	}

	entity->getVector(&lastGoodPosition, 0);
	lastGoodPosition.y = position.y + combatVector.y;

	return 0;
}

void Character::crossPortal(Character *character) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	Vec3 current;

	character->entity->getVector(&current, 0);

	Point2 currentPoint(current.x, current.z);
	Point2 previousPoint(character->previousPosition.x, character->previousPosition.z);
	Segment2 movement(&previousPoint, &currentPoint);

	movement.computeNormal();

	for (NamedNode *node = world->currentRoom->portals.first; node; node = node->next) {
		Portal *portal = static_cast<Portal *>(node);
		Vec3 middle;
		Vec3 sum;
		float halfSum[3];

		Vec3::add(&sum, &portal->pointA, &portal->pointB);
		Vec3::divide(halfSum, &sum.x, 2.0f);
		middle = Vec3(halfSum[0], halfSum[1], halfSum[2]);
		middle.y = current.y;

		Vec3 flatA;
		Vec3 flatB;

		flatA = portal->pointA;
		flatB = portal->pointB;
		flatB.y = 0.0f;
		flatA.y = 0.0f;

		float distanceToMiddle = Vec3::distance(&middle, &current);

		if (Vec3::distance(&flatA, &flatB) / 2.0f >= distanceToMiddle) {
			Point2 portalStart(portal->pointA.x, portal->pointA.z);
			Point2 portalEnd(portal->pointB.x, portal->pointB.z);
			Segment2 portalSegment(&portalStart, &portalEnd);

			portalSegment.computeNormal();

			int classification = movement.classifySegment(&portalSegment, kWalkEpsilon);

			if (classification == 2) {
				int unusedParallel;
				double along = movement.intersectParam(&portalSegment, &unusedParallel, nullptr, kWalkEpsilon);

				if (along >= 0.0 && along <= 1.0) {
					if (portalSegment.isFront(&currentPoint, kWalkEpsilon)) {
						Room *target = static_cast<Room *>(world->rooms.find(portal->targetRoomName));

						if (target) {
							if (world->mainCharacter == character) {
								Entity *cameraEntity = world->currentRoom->cameraEntity;

								character->setPlace(target);
								world->enterRoom(target, 0);

								for (NamedNode *other = world->currentRoom->portals.first; other; other = other->next) {
									static_cast<Portal *>(other)->crossed = 0;
								}

								world->mainCharacter->room = target;
								world->currentRoom->cameraEntity = cameraEntity;

								if (engine->portalsEnabled) {
									engine->cameraSystem->updateVisibleZones();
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

	character->previousPosition.x = current.x;
	character->previousPosition.y = current.y;
	character->previousPosition.z = current.z;
}

void Character::updateControl(int unused) {
	ZeroComicoEngine *engine = g_engine;

	if (controlType == 0) {
		updatePlayer(unused);
	} else if (controlType == 2) {
		updateCpu();
	} else if (controlType != 1) {
		engine->debugLog->logError("Unable to execute control mode for character %s", name);
	}

	int sameRoom = 1;

	if (entity) {
		if (!engine->world.mainCharacter) {
			warning("Character::updateControl(): no main character");

			sameRoom = 0;
		} else {
			sameRoom = room == engine->world.mainCharacter->room;
		}
	}

	if (faceSequence && (sameRoom || faceSelected > 0)) {
		if (faceIndex < 0 || faceIndex >= GenericArray::kMaxValues) {
			warning("Character::updateControl(): face sequence index %d is out of range", faceIndex);

			faceIndex = 0;
		}

		int frame = faceSequence->values[faceIndex++];

		if (frame < 0) {
			faceIndex = 0;
			frame = faceSequence->values[faceIndex++];
		}

		if (animSet->faceLayer) {
			animSet->faceLayer->setState(1, frame);
		}
	}

	if (morphSequence && (sameRoom || morphSelected > 0)) {
		if (morphCountdown <= 0) {
			if (morphIndex < 0 || morphIndex >= GenericArray::kMaxValues - 1) {
				warning("Character::updateControl(): morph sequence index %d is out of range", morphIndex);

				morphIndex = 0;
			}

			morphCountdown = morphDuration;
			morphFrom = morphSequence->values[morphIndex++];

			if (morphFrom < 0) {
				morphIndex = 0;
				morphFrom = morphSequence->values[morphIndex++];
			}

			morphTo = morphSequence->values[morphIndex];

			if (morphTo < 0) {
				morphTo = morphSequence->values[1];
			}
		}

		--morphCountdown;

		MorphInfo *info = static_cast<MorphInfo *>(animSet->morphInfo);

		if (!info) {
			warning("Character::updateControl(): character %s has a morph sequence without morph info", name);
		} else if (morphFrom < 0 || morphFrom >= 16 || morphTo < 0 || morphTo >= 16) {
			warning("Character::updateControl(): morph frames %d, %d are out of range", morphFrom, morphTo);
		} else if (!info->cutSceneOnly || engine->cutRunningPrevTick) {
			double weight;

			if (morphDuration == 0) {
				warning("Character::updateControl(): morph duration is zero");

				weight = 1.0;
			} else {
				weight = (double)(float)(1.0 - (double)(float)((double)morphCountdown / (double)morphDuration));
			}

			engine->world.scene->setMeshMorph(info->payloads[0], info->payloads[morphFrom], info->payloads[morphTo], weight);
		}
	}
}

void Character::updateControlAfterAnimation() {
	if (controlType == 0) {
		updatePlayerAfterAnimation();
	} else if (controlType == 2) {
		updateCpuAfterAnimation();
	} else if (controlType != 1) {
		g_engine->debugLog->logError("Unable to execute control mode after animation for character %s", name);
	}
}

void Character::updateSensorSetVisibility(NamedList *events, int limit) {
	if (!events->count) {
		return;
	}

	for (NamedNode *node = events->first; node; node = node->next) {
		SensorEvent *event = static_cast<SensorEvent *>(node);

		if (limit > event->frame) {
			SensorDef *definition = event->sensorDef;
			EntityFilm *film = static_cast<EntityFilm *>(definition->film);

			if ((definition->flags & 1) != 0 && event->enabled == 1) {
				film->setEnable(0, 1);
				definition->state |= 1;
			}

			if (!event->enabled || (definition->flags & 1) == 0) {
				film->setEnable(0, 0);
				definition->state &= ~1;
			}
		}
	}
}

void Character::hideSensorSet(NamedList *events) {
	if (!events->count) {
		return;
	}

	for (NamedNode *node = events->first; node; node = node->next) {
		SensorEvent *event = static_cast<SensorEvent *>(node);
		SensorDef *definition = event->sensorDef;

		static_cast<EntityFilm *>(definition->film)->setEnable(0, 0);
		definition->state &= ~1;
		definition->flags |= 1;
	}
}

int Character::turnToward(float x, float y, float z) {
	Vec3 target(x, y, z);
	Vec3 current;
	Vec3 toTarget;
	Vec3 facing;
	Vec3 scratch;

	entity->getVector(&current, 0);
	toTarget = *Vec3::subtract(&scratch, &target, &current);
	current.y = 0.0f;
	toTarget.y = 0.0f;
	entity->getForwardVector(&facing);
	facing.y = 0.0f;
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

	if (side.y <= 0.0f) {
		entity->rotate(2, 0.0f, -angle, 0.0f, 0.0f);
	} else {
		entity->rotate(2, 0.0f, angle, 0.0f, 0.0f);
	}

	return 1;
}

int Character::walkToward(int slot, float x, float y, float z) {
	Vec3 target(x, y, z);
	Vec3 current;

	entity->getVector(&current, 0);
	y = current.y;

	if (turnPending) {
		Vec3 toTarget;
		Vec3 flatCurrent;
		Vec3 facing;
		Vec3 scratch;

		entity->getVector(&flatCurrent, 0);
		toTarget = *Vec3::subtract(&scratch, &target, &flatCurrent);
		flatCurrent.y = 0.0f;
		toTarget.y = 0.0f;
		entity->getForwardVector(&facing);
		facing.y = 0.0f;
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

		if (angle > runPathIncAngle) {
			angle = runPathIncAngle;
		}

		if (side.y <= 0.0f) {
			entity->rotate(2, 0.0f, -angle, 0.0f, 0.0f);
		} else {
			entity->rotate(2, 0.0f, angle, 0.0f, 0.0f);
		}

		entity->playAnim(0, 0);

		if (fullAngle > runPathIncAngle) {
			return 1;
		}

		walkTarget.x = x;
		walkTarget.y = y;
		walkTarget.z = z;
		turnPending = 0;
	}

	int started = entity->startPathAnim(slots[slot].animIndex[0], &walkTarget.x, 1);

	if (!started) {
		turnPending = 1;
	}

	return started;
}

int Character::turnTowardLimited(float x, float y, float z, float limit) {
	Vec3 target(x, y, z);
	Vec3 current;
	Vec3 toTarget;
	Vec3 facing;
	Vec3 scratch;

	entity->getVector(&current, 0);
	toTarget = *Vec3::subtract(&scratch, &target, &current);
	current.y = 0.0f;
	toTarget.y = 0.0f;
	entity->getForwardVector(&facing);
	facing.y = 0.0f;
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

	if (side.y <= 0.0f) {
		entity->rotate(2, 0.0f, -angle, 0.0f, 0.0f);
	} else {
		entity->rotate(2, 0.0f, angle, 0.0f, 0.0f);
	}

	return angle > limit;
}

int Character::startPath(float x, float y, float z, int extraPoints) {
	Vec3 current;

	entity->getVector(&current, 0);

	Point2 from(current.x, current.z);
	Point2 to(x, z);

	if (!room || !room->currentMap) {
		warning("Character::startPath(): character has no room map");

		return 0;
	}

	Point2List *path = room->currentMap->findPath(&from, &to, reinterpret_cast<void *>(1));

	if (!path) {
		warning("Character::startPath(): the room map has no path graph");

		return 0;
	}

	int32 pointCount = 0;

	for (Point2List::iterator it = path->begin(); it != path->end(); ++it) {
		++pointCount;
	}

	delete[] waypoints;

	waypoints = new Vec3[extraPoints + pointCount];
	pointCount = 0;

	for (Point2List::iterator it = path->begin(); it != path->end(); ++it) {
		waypoints[pointCount].x = (float)it->x;
		waypoints[pointCount].z = (float)it->y;
		waypoints[pointCount].y = 0.0f;
		++pointCount;
	}

	delete path;

	waypointCount = pointCount;
	waypointIndex = 1;
	--waypointCount;

	return 1;
}

int Character::startPathFromPolygon(Polygon *polygon) {
	delete[] waypoints;

	int32 pointCount = polygon->pointCount;

	if (pointCount < 0) {
		warning("Character::startPathFromPolygon(): polygon %s has a negative point count", polygon->name);

		pointCount = 0;
	}

	waypoints = new Vec3[pointCount];

	int i;

	for (i = 0; i < polygon->pointCount; ++i) {
		waypoints[i].x = polygon->points[i].x;
		waypoints[i].z = polygon->points[i].z;
		waypoints[i].y = 0.0f;
	}

	waypointCount = i;
	waypointIndex = 0;

	return 1;
}

int Character::canSee(Character *other) {
	if (other->room != room) {
		return 0;
	}

	if (!room || !room->currentMap) {
		warning("Character::canSee(): character has no room map");

		return 0;
	}

	if (!room->currentMap->getOutline()->outline.size()) {
		return 0;
	}

	if (!g_engine->world.mainCharacter) {
		warning("Character::canSee(): no main character");

		return 0;
	}

	Vec3 own;
	Vec3 main;

	entity->getVector(&own, 0);
	g_engine->world.mainCharacter->entity->getVector(&main, 0);

	Point2 ownPoint(own.x, own.z);
	Point2 mainPoint(main.x, main.z);
	Segment2 sight(&ownPoint, &mainPoint);
	Bsp *bsp = &room->currentMap->bsp;

	sight.computeNormal();

	return bsp->classify(&sight, kWalkEpsilon) == 0;
}

int Character::setPlace(Room *newRoom) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	DebugLog *debugLog = engine->debugLog;

	roomObjects = nullptr;

	if (engine->verboseParsing) {
		debugLog->logError("Lista oggetti interessanti per %s in %s :", name, newRoom ? newRoom->name : "ROOM VUOTA");
	}

	for (GameObject *object = static_cast<GameObject *>(objects.first); object; object = static_cast<GameObject *>(object->next)) {
		Entity *found = nullptr;

		if (!newRoom) {
			warning("Character::setPlace(): no room for object %s of character %s", object->name, name);

			continue;
		}

		if (!object->rangeShape || object->entity) {
			if (newRoom->backgroundSet) {
				found = newRoom->backgroundSet->find(object->name);
			}

			Vec3 center;

			if (found) {
				found->getVector(&center, 0);

				if (engine->verboseParsing) {
					debugLog->logError("Added %s in lista ActiveObjects (Background)", found->getName());
				}

				object->nextActive = roomObjects;
				roomObjects = object;
				object->flags &= ~GameObject::kFlagInside;
			} else if (!object->polygon || object->entity) {
				if (newRoom->objectSet) {
					found = newRoom->objectSet->find(object->name);
				}

				if (found) {
					if (engine->verboseParsing) {
						debugLog->logError("Added %s in lista ActiveObjects (%s) (Objects)", found->getName(), center.toString());
					}

					object->nextActive = roomObjects;
					roomObjects = object;
					object->flags &= ~GameObject::kFlagInside;
				} else {
					for (Character *other = static_cast<Character *>(world->characters.first); other; other = static_cast<Character *>(other->next)) {
						for (NamedNode *node = other->animSets.first; node; node = node->next) {
							AnimSet *set = static_cast<AnimSet *>(node);

							if (set->entity) {
								if (scumm_stricmp(object->name, set->entity->getName()) == 0 && other->room == newRoom) {
									found = set->entity;

									if (engine->verboseParsing) {
										debugLog->logError("Added %s in lista ActiveObjects (Character)", found->getName());
									}

									object->nextActive = roomObjects;
									roomObjects = object;

									break;
								}
							}
						}
					}
				}
			} else {
				const char *prefix = NamedNode::namePrefix(object->name);

				if (scumm_stricmp(prefix, newRoom->prefix) == 0 || (object->roomScope[0] && !TextStream::matchesAnyPatternNoCase(engine->textContext, object->roomScope, newRoom->prefix))) {
					if (engine->verboseParsing) {
						debugLog->logError("Added %s in lista ActiveObjects (Polygon)", object->name);
					}

					object->nextActive = roomObjects;
					roomObjects = object;
					object->flags &= ~GameObject::kFlagInside;
				}
			}
		} else {
			const char *prefix = NamedNode::namePrefix(object->name);

			if (scumm_stricmp(prefix, newRoom->prefix) == 0 || (object->roomScope[0] && !TextStream::matchesAnyPatternNoCase(engine->textContext, object->roomScope, newRoom->prefix))) {
				if (engine->verboseParsing) {
					debugLog->logError("Added %s in lista ActiveObjects (RangeShape)", object->name);
				}

				object->nextActive = roomObjects;
				roomObjects = object;
				object->flags &= ~GameObject::kFlagInside;
			}
		}
	}

	if (engine->verboseParsing) {
		debugLog->logError("Dopo assegna oggetti");
	}

	room = newRoom;

	if (entity && this == world->mainCharacter) {
		Vec3 current;

		entity->getVector(&current, 0);
		position.x = current.x;
		position.z = current.z;
		lastGoodPosition.x = position.x;
		lastGoodPosition.y = position.y;
		lastGoodPosition.z = position.z;
		flags &= ~kFlagCollision;
		snapshotPosition.x = position.x;
		snapshotPosition.y = position.y;
		snapshotPosition.z = position.z;
	}

	if (world->mainCharacter == this && engine->verboseParsing) {
		debugLog->logError("Play music!!!");
	}

	if (this == world->mainCharacter) {
		for (Character *other = static_cast<Character *>(world->characters.first); other; other = static_cast<Character *>(other->next)) {
			if (other != this) {
				other->setPlace(other->room);
			}
		}
	}

	if (engine->verboseParsing) {
		debugLog->logError("End char->setplace");
	}

	return 1;
}

int Character::scanObjects(int) {
	if (!entity) {
		return 1;
	}

	Vec3 a;

	entity->getVector(&a, 0);

	if (roomObjects) {
		setFlag(1, 1);
	} else {
		setFlag(1, 0);
	}

	if (triggerScriptRunning || state == 29 || currentDialog || !animSet->lookAt || (flags & kFlagLookAt) == 0) {
		if (animSet->lookAt) {
			LookAt::setFlag(&animSet->lookAt->flags, 1, 0);
		}
	} else {
		Vec3 b;
		Vec3 difference;
		Vec3 target;
		GameObject *nearest = nullptr;
		float nearestDistance = 1000000.0f;

		triggerCount = 0;

		for (GameObject *object = roomObjects; object; object = object->nextActive) {
			if (!object->owner || (object->owner->flags & kFlagAlive) != 0) {
				object->state = 0;

				int wasInside = object->setInside(-1);

				object->testPoint(a.x, a.y, a.z);

				if ((object->flags & GameObject::kFlagEnabled) != 0 && (!kObjectScanAutoCameraOnly || (object->flags & GameObject::kFlagAutoCamera) != 0)) {
					if (object->setInside(-1)) {
						object->state = 1;
					}

					if (!wasInside && object->setInside(-1)) {
						object->state = 2;
					}

					if (wasInside && !object->setInside(-1)) {
						object->state = 3;
					}

					if (object->state && !object->entity) {
						if (triggerCount >= 256) {
							warning("Character::scanObjects(): too many trigger objects for character %s", name);
						} else {
							triggerObjects[triggerCount++] = object;
						}
					}
				}

				if ((object->flags & GameObject::kFlagAutoCamera) == 0 && (object->flags & GameObject::kFlagExaminable) != 0 && ((object->entity && !object->entity->queryState(4)) || object->rangeShape) && (!object->polygon || object->state == 1 || object->state == 2)) {
					float radius;

					object->centerRadius(&b, &radius);
					b.y = a.y;
					difference = *Vec3::subtract(&difference, &a, &b);

					float distance = (float)Vec3::length(&difference);

					if (distance < radius && distance < nearestDistance) {
						nearestDistance = distance;
						nearest = object;
						target = b;
					}
				}
			}
		}

		LookAt::setFlag(&animSet->lookAt->flags, 1, 1);

		if (state && (state < 12 || state >= 28) && controlType == 2) {
			nearest = nullptr;
		}

		if (!nearest) {
			Vec3 scaled;
			Vec3 sum;

			entity->getForwardVector(&target);
			target = *Vec3::add(&sum, &a, Vec3::scale(&scaled, &target, -200.0f));
		}

		LookAt::setTarget(animSet->lookAt, &target, 0, 0);

		if (nearest && (LookAt::getStatePtr(animSet->lookAt) & 1) != 0) {
			currentObject = nearest;

			if (triggerCount >= 256) {
				warning("Character::scanObjects(): too many trigger objects for character %s", name);
			} else {
				triggerObjects[triggerCount++] = currentObject;
			}
		} else {
			currentObject = nullptr;
		}
	}

	for (int i = 0; i < 2; ++i) {
		Layer *layer = i == 0 ? faceLayer : bodyLayer;

		if (layer && layer->player) {
			layer->tick();
		}
	}

	return 1;
}

void Character::selectMorphList(int index) {
	if (index > 0 && morphSequences[2]) {
		if (morphSelected == 1) {
			index = 1;
		} else {
			index = 2;
		}

		morphSelected = index;
	}

	morphSequence = morphSequences[index];
	morphIndex = 0;
}

void Character::selectFaceList(int index) {
	if (index > 0 && faceSequences[2]) {
		if (faceSelected == 1) {
			index = 1;
		} else {
			index = 2;
		}

		faceSelected = index;
	}

	faceSequence = faceSequences[index];
	faceIndex = 0;
}

void Character::stopSay() {
	CharacterCombat *combat = g_engine->characterCombat;

	sayCount = 0;
	sayTicks = 0;
	sayWriteIndex = -1;
	sayReadIndex = -1;
	selectFaceList(0);
	selectMorphList(0);

	if (faceLayer && filmTextures[0]) {
		faceLayer->setTexture(filmTextures[0], 1, filmFrames[0]);
	}

	if (sayEntries) {
		g_engine->speech->freeEntryList(sayEntries);
		sayEntries = nullptr;
	}

	if (combat->sayOverlay) {
		combat->sayOverlay->fillRect(0.0f, 0.0f, 100.0f, 100.0f);
		combat->sayOverlay->setState(0, 0);
		setSpeechSpritesVisible(this, 0);
	}
}

int Character::clearSayQueue(int keepOverlay) {
	CharacterCombat *combat = g_engine->characterCombat;

	sayCount = 0;
	sayWriteIndex = -1;
	sayReadIndex = -1;
	sayTicks = 0;

	if (combat->sayOverlay && !keepOverlay) {
		combat->sayOverlay->setState(0, 0);
		setSpeechSpritesVisible(this, 0);
	}

	if (sayEntries) {
		g_engine->speech->freeEntryList(sayEntries);
		sayEntries = nullptr;
	}

	selectFaceList(0);
	selectMorphList(0);

	return 1;
}

void Character::drawSayOverlay() {
	ZeroComicoEngine *engine = g_engine;
	CharacterCombat *combat = engine->characterCombat;

	if (!combat->sayOverlay) {
		return;
	}

	float iconWidth = 0.0f;
	float iconHeight = 0.0f;

	combat->sayOverlay->fillRect(0.0f, 0.0f, 100.0f, 100.0f);

	SpeechIcon *icon = nullptr;

	if (animSet && animSet->speechIcon) {
		icon = animSet->speechIcon;
	} else if (!animSet && speechIcon) {
		icon = speechIcon;
	}

	if (icon) {
		if (engine->lucifer->displayHeight == 0) {
			warning("Character::drawSayOverlay(): display height is zero");
		} else {
			if (engine->lucifer->displayWidth <= 800) {
				iconWidth = icon->rect[2];
			} else {
				iconWidth = (float)((double)(float)((double)(float)(icon->rect[2] * 800.0) * (double)engine->lucifer->api->uiScale) / (double)engine->lucifer->displayHeight);
			}

			iconHeight = (float)((double)(float)((double)engine->lucifer->displayWidth * iconWidth) / (double)engine->lucifer->displayHeight);
		}

		icon->setRect(0.0f, 0.0f, iconWidth, iconHeight);
	}

	SpeechPanel *panel = nullptr;

	if (animSet && animSet->speechPanel) {
		panel = animSet->speechPanel;
	} else if (!animSet && speechPanel) {
		panel = speechPanel;
	}

	if (panel) {
		float textY = 1.0f;
		float textX = 15.0f;

		Layer::printfAt(combat->sayOverlay, &textX, &textY, sayCurrentText);
		textY = (float)((double)(float)((double)(float)((double)textY / 100.0) * 33.0) + 5.0);

		if (iconHeight + 2.0f > textY) {
			textY = iconHeight + 2.0f;
		}

		panel->setRect(0.0f, 0.0f, 100.0f, textY);
	}

	Layer::printfColored(combat->sayOverlay, 15.0f, 1.0f, (int)speechColor, sayCurrentText);
}

int Character::say(char *text, int, int force, int arg) {
	ZeroComicoEngine *engine = g_engine;
	CharacterCombat *combat = engine->characterCombat;
	World *world = &engine->world;

	if (!combat->sayOverlay) {
		combat->sayOverlay = world->scene->getLayer("overlay_saytextscreen", 10, &combat->sayOverlay);

		if (combat->sayOverlay) {
			combat->sayOverlay->setFont("font_base", -1.0f, -1.0f);
			combat->sayOverlay->setRect(1, 0.0f, 0.0f, 100.0f, 33.0f);
		}
	}

	if (text && sayCount < 19 && (sayTicks <= 0 || !sayCurrentText || scumm_stricmp(text, sayCurrentText))) {
		sayWriteIndex = (sayWriteIndex + 1) % 20;

		if (strlen(text) >= sizeof(sayText[0])) {
			warning("Character::say(): text of character %s is too long", name);
		}

		Common::strlcpy(sayText[sayWriteIndex], text, sizeof(sayText[sayWriteIndex]));
		sayArg[sayWriteIndex] = arg;
		++sayCount;
	}

	if (sayTicks <= 0 || force) {
		if (sayReadIndex == sayWriteIndex && !sayCount) {
			sayWriteIndex = -1;
			sayReadIndex = -1;
			sayCount = 0;

			return 1;
		}

		--sayCount;
		sayReadIndex = (sayReadIndex + 1) % 20;
		sayCurrentText = sayText[sayReadIndex];
		sayShownText = nullptr;

		if (sayEntries) {
			engine->speech->freeEntryList(sayEntries);
			sayEntries = nullptr;
		}

		sayCurrentText = reinterpret_cast<char *>(engine->speech->playTextSample(name, reinterpret_cast<uint8 *>(sayCurrentText), &sayEntries, 1));

		drawSayOverlay();

		if (sayEntries && sayEntries->sample) {
			sayTicks = sayEntries->sample->getLength();
		} else {
			sayTicks = (int)(int64)(float)((double)(float)((double)strlen(sayCurrentText) * speechScale) * engine->gameTick->ticksPerSecond);

			if (sayTicks <= 210) {
				sayTicks = 210;
			}
		}

		selectFaceList(1);
		selectMorphList(1);

		if (faceLayer && filmTextures[1]) {
			faceLayer->setTexture(filmTextures[1], 1, filmFrames[1]);
		}

		if (this == world->mainCharacter) {
			for (Character *other = static_cast<Character *>(world->characters.first); other; other = static_cast<Character *>(other->next)) {
				if (other != this) {
					other->clearSayQueue(0);
				}
			}
		}
	} else if (sayTicks > 0) {
		if (combat->sayOverlay) {
			combat->sayOverlay->setState(0, 1);
			setSpeechSpritesVisible(this, 1);
		}

		sayShownText = sayCurrentText;

		if (sayEntries && sayEntries->sample) {
			sayTicks = sayEntries->sample->isPlaying();
		} else {
			sayTicks -= engine->display->framesSinceReset;
		}

		if (sayTicks <= 0) {
			selectFaceList(0);
			selectMorphList(0);

			if (faceLayer && filmTextures[0]) {
				faceLayer->setTexture(filmTextures[0], 1, filmFrames[0]);
			}

			if (combat->sayOverlay) {
				combat->sayOverlay->setState(0, 0);
				setSpeechSpritesVisible(this, 0);
			}

			if (sayEntries) {
				engine->speech->freeEntryList(sayEntries);
				sayEntries = nullptr;
			}
		}
	}

	if (engine->skipPressed && (!engine->cutRunningPrevTick || (world->mainCharacter && world->mainCharacter->currentDialog))) {
		engine->skipPressed = 0;
		sayTicks = 0;

		if (combat->sayOverlay) {
			combat->sayOverlay->setState(0, 0);
			setSpeechSpritesVisible(this, 0);
		}

		if (sayEntries) {
			engine->speech->freeEntryList(sayEntries);
			sayEntries = nullptr;
		}

		selectFaceList(0);
		selectMorphList(0);

		if (faceLayer && filmTextures[0]) {
			faceLayer->setTexture(filmTextures[0], 1, filmFrames[0]);
		}
	}

	return 1;
}

int Character::examineOrOperateObject(GameObject *object, int examine, int) {
	CharacterCombat *combat = g_engine->characterCombat;

	if (object) {
		usedObject = object;
	} else {
		object = usedObject;
	}

	if (!object) {
		return 0;
	}

	if (examine) {
		if (object->examineCode.first) {
			if (!objectScriptRunning) {
				clearSayQueue(0);
			}

			state = 29;
			objectScriptRunning = 1;

			if (faceLayer && filmTextures[0]) {
				faceLayer->setTexture(filmTextures[0], 1, filmFrames[0]);
			}

			if (!object->examineCode.run()) {
				state = 30;
				objectScriptRunning = 0;
				usedObject = nullptr;
			}
		} else {
			if (object->examineText.lineCount <= 0) {
				if (combat->textTableNullExamineDo && sayTicks <= 0 && !sayCount) {
					say(combat->textTableNullExamineDo->next(), 0, 0, 1);
				}
			} else {
				clearSayQueue(1);
				say(object->examineText.next(), 0, 0, 1);
			}

			state = 30;
			objectScriptRunning = 0;
			usedObject = nullptr;
		}

		object->flags |= GameObject::kFlagExaminated;
	} else if (object->operateCode.first) {
		if (!objectScriptRunning) {
			clearSayQueue(0);
		}

		state = 29;
		objectScriptRunning = 1;

		if (faceLayer && filmTextures[0]) {
			faceLayer->setTexture(filmTextures[0], 1, filmFrames[0]);
		}

		if (!object->operateCode.run()) {
			state = 30;
			objectScriptRunning = 0;
			usedObject = nullptr;
		}

		object->flags |= GameObject::kFlagOperated;
	} else {
		if (object->examineText.lineCount <= 0) {
			if (combat->textTableNullExamineDo && sayTicks <= 0 && !sayCount) {
				say(combat->textTableNullExamineDo->next(), 0, 0, 1);
			}
		} else {
			clearSayQueue(0);
			say(object->examineText.next(), 0, 0, 1);
		}

		state = 30;
		object->flags |= GameObject::kFlagOperated;
		objectScriptRunning = 0;
		usedObject = nullptr;
	}

	return 1;
}

int Character::runTriggerScripts(int) {
	triggerScriptRunning = 0;

	for (int i = 0; i < triggerCount; ++i) {
		GameObject *object = triggerObjects[i];

		if (object) {
			if (object->state == 2 && object->inCode.first) {
				triggerScriptRunning = 1;

				if (object->inCode.run()) {
					state = 29;

					float keptY = position.y;
					Vec3 current;

					entity->getVector(&current, 0);
					position = current;
					position.y = keptY;
					object->flags |= GameObject::kFlagOperated;
				} else {
					if (state == 29) {
						state = 30;
					}

					object->state = 0;
				}
			}

			if (object->state == 3 && object->outCode.first) {
				triggerScriptRunning = 1;

				if (object->outCode.run()) {
					state = 29;

					float keptY = position.y;
					Vec3 current;

					entity->getVector(&current, 0);
					position = current;
					position.y = keptY;
					object->flags |= GameObject::kFlagOperated;
				} else {
					if (state == 29) {
						state = 30;
					}

					object->state = 0;
				}
			}

			if (object->state == 1) {
				triggerScriptRunning = 0;

				if (object->runCode.first) {
					object->runCode.run();
					object->flags |= GameObject::kFlagOperated;
				}
			}
		}
	}

	return 1;
}

int Character::setAnimSet(AnimSet *newAnimSet) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;

	if (!newAnimSet) {
		return 0;
	}

	if (!animSet) {
		warning("Character::setAnimSet(): character %s has no current animation set", name);
	} else {
		hideSensorSet(&animSet->defaultEvents);
		hideSensorSet(&animSet->animEventLists[sensorAnimIndex]);
	}

	Vec3 currentPosition;
	Matrix3 currentMatrix;

	entity->getVector(&currentPosition, 0);
	entity->getMatrix(&currentMatrix);
	entity = newAnimSet->entity;
	entity->setVector(&currentPosition, 0);
	entity->setMatrix(3, &currentMatrix);
	slots = newAnimSet->slots;
	animRecords = static_cast<AnimTableEntry *>(newAnimSet->animRecords);
	setPlace(room);
	animSet = newAnimSet;

	if (scumm_stricmp(newAnimSet->hideSubObject, "")) {
		entity->setChildFlags(newAnimSet->hideSubObject, 4, 1);
	}

	if (scumm_stricmp(newAnimSet->unhideSubObject, "")) {
		entity->setChildFlags(newAnimSet->unhideSubObject, 4, 0);
	}

	world->scene->resetTransient();
	world->enterRoom(room, 1);

	for (NamedNode *node = world->currentRoom->portals.first; node; node = node->next) {
		static_cast<Portal *>(node)->crossed = 0;
	}

	sensorAnimIndex = 0;

	if (engine->portalsEnabled) {
		engine->cameraSystem->updateVisibleZones();
	}

	return 1;
}

int Character::placeAlongVector(Shape *shape) {
	World *world = &g_engine->world;

	if (!entity->animTable) {
		entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 animStart;

	if (animSet->slots[0].animIndex[0] >= 0) {
		animStart = entity->animTable[animSet->slots[0].animIndex[0]].startPosition;
	} else {
		animStart = entity->animTable[0].startPosition;
	}

	Vec3 startPoint = shape->a;
	Vec3 endPoint = shape->b;
	Vec3 direction;
	Vec3 scratch;

	direction = *Vec3::subtract(&scratch, &endPoint, &startPoint);
	direction = *Vec3::normalize(&scratch, &direction);

	Vec3 forward(0.0f, 0.0f, -1.0f);
	float angle = (float)acos((double)Vec3::dot(&forward, &direction));

	Vec3 side;

	side = *Vec3::cross(&scratch, &forward, &direction);
	side = *Vec3::normalize(&scratch, &side);
	direction.x = 0.0f;
	direction.z = 0.0f;

	if (side.y >= 0.0f) {
		direction.y = angle;
	} else {
		direction.y = -angle;
	}

	Vec3 placed = startPoint;
	Vec3 scale;

	entity->getPosition(&scale);
	placed.y = animStart.y * scale.y + placed.y;
	entity->setVector(&placed, 0);
	entity->rotateByVector(3, &direction, 0.0f);
	position = placed;
	snapshotPosition = placed;
	lastGoodPosition = placed;
	tickStartPosition = placed;
	startPosition = placed;

	if (this == world->mainCharacter) {
		world->cameraChangedFlag = 1;
	}

	return 1;
}

int Character::setYInterpolatedOnVector(Shape *shape) {
	if (!entity->animTable) {
		entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 animStart;

	if (animSet->slots[0].animIndex[0] >= 0) {
		animStart = entity->animTable[animSet->slots[0].animIndex[0]].startPosition;
	} else {
		animStart = entity->animTable[0].startPosition;
	}

	Vec3 startPoint = shape->a;
	Vec3 endPoint = shape->b;
	Vec3 direction;
	Vec3 scratch;
	Vec3 current;
	Vec3 ahead;
	Vec3 scaled;

	direction = *Vec3::normalize(&scratch, Vec3::subtract(&scratch, &endPoint, &startPoint));

	float directionX = direction.x;

	direction.x = -direction.z;
	direction.z = directionX;
	direction.y = 0.0f;
	entity->getVector(&current, 0);
	current.y = 0.0f;
	ahead = *Vec3::add(&scratch, &current, Vec3::scale(&scaled, &direction, 100.0f));

	Point2 shapeStart(startPoint.x, startPoint.z);
	Point2 shapeEnd(endPoint.x, endPoint.z);
	Segment2 shapeSegment(&shapeStart, &shapeEnd);

	shapeSegment.computeNormal();

	Point2 currentPoint(current.x, current.z);
	Point2 aheadPoint(ahead.x, ahead.z);
	Segment2 probe(&currentPoint, &aheadPoint);

	probe.computeNormal();
	entity->getVector(&current, 0);

	int classification = probe.classifySegment(&shapeSegment, kWalkEpsilon);

	if (classification == 2) {
		int unusedParallel;
		double along = shapeSegment.intersectParam(&probe, &unusedParallel, nullptr, kWalkEpsilon);

		float rise = endPoint.y - startPoint.y;

		current.y = startPoint.y + (float)((double)rise * along);

		Vec3 scale;

		entity->getPosition(&scale);

		Vec3 placed;

		placed.x = current.x;
		placed.z = current.z;
		placed.y = animStart.y * scale.y + current.y;
		entity->setVector(&placed, 0);
		position = placed;
		snapshotPosition = placed;
		lastGoodPosition = placed;
		tickStartPosition = placed;
		startPosition = placed;
	}

	return classification;
}

int Character::setYFromShape(Shape *shape) {
	if (!entity->animTable) {
		entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 animStart;

	if (animSet->slots[0].animIndex[0] >= 0) {
		animStart = entity->animTable[animSet->slots[0].animIndex[0]].startPosition;
	} else {
		animStart = entity->animTable[0].startPosition;
	}

	Vec3 shapePoint = shape->a;
	Vec3 current;

	entity->getVector(&current, 0);
	current.y = shapePoint.y;

	Vec3 scale;
	Vec3 placed;

	entity->getPosition(&scale);
	placed.x = current.x;
	placed.z = current.z;
	placed.y = animStart.y * scale.y + current.y;
	entity->setVector(&placed, 0);
	position = placed;
	snapshotPosition = placed;
	lastGoodPosition = placed;
	tickStartPosition = placed;
	startPosition = placed;

	return 1;
}

int Character::setPosition(float x, float y, float z, int useAnimStart) {
	World *world = &g_engine->world;

	if (useAnimStart && !entity->animTable) {
		entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	if (useAnimStart) {
		Vec3 animStart;

		if (animSet->slots[0].animIndex[0] >= 0) {
			animStart = entity->animTable[animSet->slots[0].animIndex[0]].startPosition;
		} else {
			animStart = entity->animTable[0].startPosition;
		}

		Vec3 scale;

		entity->getPosition(&scale);
		y = animStart.y * scale.y + y;
	}

	Vec3 placed(x, y, z);

	entity->setVector(&placed, 0);
	position = placed;
	snapshotPosition = placed;
	lastGoodPosition = placed;
	tickStartPosition = placed;

	if (this == world->mainCharacter) {
		world->cameraChangedFlag = 1;
	}

	return 1;
}

void Character::updateEnergy() {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;

	if ((!world->menuInterface || world->menuInterface->isOpen != 1) && state != 29 && state != 64) {
		if (addEnergy != -1.0f && (double)++addEnergyTicks > engine->gameTick->ticksPerSecond) {
			addEnergyTicks = 0;
			energy = energy + addEnergy;

			if (energy > maxEnergy) {
				energy = maxEnergy;
			}
		}

		if (energyLevels) {
			if (energyLevels->count && energyLevels->lastEnergy != energy) {
				energyLevels->lastEnergy = energy;

				for (int i = 0; i < energyLevels->count; ++i) {
					if (energy >= 0.0f && (1.0f - energyLevels->samples[i].level) * maxEnergy >= energy) {
						float nextLevel;

						if (maxEnergy == 0.0f) {
							warning("Character::updateEnergy(): maximum energy of character %s is zero", name);

							break;
						}

						energyLevels->currentSample = energyLevels->samples[i].sample;

						if (i + 1 >= energyLevels->count) {
							nextLevel = 1.0f;
						} else {
							nextLevel = energyLevels->samples[i + 1].level;
						}

						float fraction = 1.0f - energy / maxEnergy;
						float intervalFrom = energyLevels->samples[i].intervalFrom;
						float level = energyLevels->samples[i].level;

						if (nextLevel - level == 0.0f) {
							warning("Character::updateEnergy(): energy levels of character %s have the same level", name);

							break;
						}

						energyLevels->intervalTicks = (int32)(int64)((energyLevels->samples[i].intervalTo - intervalFrom) * ((fraction - level) / (nextLevel - level)) + intervalFrom);
						energyLevels->intervalTicks = 70 * energyLevels->intervalTicks / 1000;
					}
				}
			}

			if (energy >= 0.0f && ++energyLevels->tickCounter > energyLevels->intervalTicks) {
				energyLevels->tickCounter -= energyLevels->intervalTicks;

				if (energyLevels->currentSample) {
					energyLevels->currentSample->playPositioned(0, 2, nullptr);
				}
			}
		}
	}
}

int Character::sideTowards(Character *other) {
	Vec3 forward;
	Vec3 difference;

	entity->getForwardVector(&forward);

	if (!other) {
		return -1;
	}

	Vec3 ownForward;
	Vec3 otherForward;
	Vec3 scratch;

	entity->getForwardVector(&ownForward);
	other->entity->getForwardVector(&otherForward);
	difference = *Vec3::normalize(&scratch, Vec3::subtract(&scratch, &otherForward, &ownForward));
	difference.y = 0.0f;
	forward.y = 0.0f;

	Vec3 side;

	side = *Vec3::cross(&scratch, &forward, &difference);
	side = *Vec3::normalize(&scratch, &side);

	return side.y <= 0.0f;
}

int Character::playFirstAnim() {
	return entity->playAnim(slots->animIndex[0], 0);
}

void Character::destroyOwnedObjects() {
	delete fighter;
	fighter = nullptr;
	delete interfaceObject;
	interfaceObject = nullptr;
	delete[] waypoints;
	waypoints = nullptr;

	AnimSet *nextSet;

	for (AnimSet *set = static_cast<AnimSet *>(animSets.first); set; set = nextSet) {
		nextSet = static_cast<AnimSet *>(set->next);
		delete set;
	}

	animSets.clear();

	GameObject *nextObject;

	for (GameObject *object = static_cast<GameObject *>(objects.first); object; object = nextObject) {
		nextObject = static_cast<GameObject *>(object->next);
		delete object;
	}

	objects.clear();

	Dialog *nextDialog;

	for (Dialog *dialog = static_cast<Dialog *>(dialogs.first); dialog; dialog = nextDialog) {
		nextDialog = static_cast<Dialog *>(dialog->next);
		dialog->freeLists();
		delete dialog;
	}

	dialogs.clear();
}

int Character::startPushAway() {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;

	if (!entity) {
		return 0;
	}

	Vec3 a;
	Vec3 otherLastGood;
	int found = 0;

	entity->getVector(&a, 0);

	for (Character *other = static_cast<Character *>(world->characters.first); other; other = static_cast<Character *>(other->next)) {
		if (autoWalk && state != 31 && state != 88 && other != this && (other->room == room || (this == world->mainCharacter && other->inMainRoomZone)) && (flags & kFlagAlive) != 0 && state != 64 && other->collisionRange != 0.0f && collisionRange != 0.0f) {
			Vec3 b;
			Vec3 difference;

			other->entity->getVector(&b, 0);
			a.y = b.y;
			difference = *Vec3::subtract(&difference, &a, &b);

			float distance = (float)Vec3::length(&difference);
			float meters = other->collisionRange + collisionRange;

			if (engine->metersToUnits(meters) >= distance) {
				otherLastGood = other->lastGoodPosition;
				found = 1;
			}
		}
	}

	if (!found) {
		return 0;
	}

	pushFrames = 10;
	pushStep = (float)((double)engine->metersToUnits(0.2f) / (double)pushFrames);

	Vec3 away;
	Vec3 scratch;

	entity->getVector(&away, 0);
	away = *Vec3::subtract(&scratch, &away, &otherLastGood);
	away.y = 0.0f;
	away = *Vec3::normalize(&scratch, &away);
	pushDirection = *Vec3::scale(&scratch, &away, -1.0f);

	return 1;
}

GameObject *Character::findObject(const char *objectName) {
	return static_cast<GameObject *>(objects.find(objectName));
}

int Character::startDialog(char *dialogName) {
	Dialog *dialog = static_cast<Dialog *>(dialogs.find(dialogName));

	if (dialog) {
		currentDialog = dialog;
		dialogTicksRef = &sayTicks;
		currentSentence = static_cast<DialogSentence *>(currentDialog->sentences.first);
		currentDialog->otherSpeaker = nullptr;
		currentDialog->lastAnswer = nullptr;

		for (DialogSentence *sentence = currentSentence; sentence && !currentDialog->otherSpeaker; sentence = static_cast<DialogSentence *>(sentence->next)) {
			if (sentence->speaker != this) {
				currentDialog->otherSpeaker = sentence->speaker;
			}
		}

		return 1;
	}

	g_engine->debugLog->logError("non trovo il dialog %s per il char %s", dialogName, name);
	currentDialog = nullptr;

	return 0;
}

int Character::setDialogTextFromTextTable(char *dialogName, int index, char *tableName, int line) {
	ZeroComicoEngine *engine = g_engine;
	Dialog *dialog = static_cast<Dialog *>(dialogs.find(dialogName));
	TextTable *table = static_cast<TextTable *>(engine->textTableList.find(tableName));

	if (!dialog) {
		engine->debugLog->logError("Non trovo il dialog %s per il char %s", dialogName, name);

		return 0;
	}

	if (!table) {
		engine->debugLog->logError("Non trovo la textable %s", tableName);

		return 0;
	}

	DialogSentence *sentence = static_cast<DialogSentence *>(dialog->sentences.getWrapped(index));

	if (!sentence) {
		warning("Character::setDialogTextFromTextTable(): dialog %s has no sentences", dialogName);

		return 0;
	}

	const char *text = table->getLine(line);

	if (!text) {
		warning("Character::setDialogTextFromTextTable(): text table %s has no line %d", tableName, line);

		return 0;
	}

	if (strlen(text) > (size_t)sentence->textLength) {
		warning("Character::setDialogTextFromTextTable(): line %d of text table %s does not fit in the sentence", line, tableName);
	}

	Common::strlcpy(sentence->text, text, sentence->textLength + 1);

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

	ZeroComicoEngine *engine = g_engine;
	DebugLog *debugLog = engine->debugLog;
	CharacterCombat *combat = engine->characterCombat;
	TextStream memoryStream(engine->textContext);
	TextStream *stream = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool finished = false;
	int32 result;
	float ticksPerSecond = engine->gameTick->ticksPerSecond;

	if (!name[0] && characterName) {
		Common::strlcpy(name, characterName, sizeof(name));
		Common::strlcpy(nickname, characterName, sizeof(nickname));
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

		engine->progressCounter += 4;

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;

			continue;
		}

		if (scumm_stricmp(token, "{") == 0 || (fighter && fighter->returnZeroStub1())) {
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
					flags |= flagKeywords[i].mask;
				} else {
					flags &= ~flagKeywords[i].mask;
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

			Character *target = static_cast<Character *>(world->characters.find(value));

			if (!target) {
				return debugLog->logError("Can't find character %s to assign nick name", value);
			}

			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (strlen(value) >= sizeof(target->nickname)) {
				warning("Character::parse(): nick name %s is too long", value);
			}

			Common::strlcpy(target->nickname, value, sizeof(target->nickname));

			int32 red;
			int32 green;
			int32 blue;

			stream->readInt(&red, 0);
			stream->readInt(&green, 0);
			stream->readInt(&blue, 0);
			stream->readFloat(&target->speechScale, 0);
			target->speechColor = (red << 16) | (green << 8) | blue | 0xFF000000;
		} else if (scumm_stricmp(token, "sample:") == 0) {
			int32 slot;

			++engine->progressCounter;
			stream->readInt(&slot, 0);
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Sound *sample = engine->audioManager->findSample(value, 0);

			if (sample) {
				if (slot < 0 || slot >= 16) {
					warning("Character::parse(): sample slot %d of character %s is out of range", slot, name);
				} else {
					samples[slot] = sample;
				}

				++sampleCount;
			} else {
				debugLog->logError("Can't find sample %s in scene", value);
			}
		} else if (scumm_stricmp(token, "MainPlayer") == 0) {
			controlType = 0;
		} else if (scumm_stricmp(token, "CPUPlayer") == 0) {
			controlType = 2;
		} else if (scumm_stricmp(token, "NetPlayer") == 0) {
			controlType = 1;
		} else if (scumm_stricmp(token, "AutoWalk") == 0) {
			autoWalk = 1;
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

			Dialog *dialog = new Dialog();

			dialogs.append(dialog, value);

			if (!dialog->parse(world, this, stream)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "entity:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			entity = world->scene->findEntity(value);

			if (!entity) {
				return debugLog->logError("Can't find Entity %s", value);
			}

			entity->playAnim(0, 0);
			animRecords = entity->buildAnimTable(nullptr, nullptr, 0);
		} else if (scumm_stricmp(token, "AnimSet") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			AnimSet *set = static_cast<AnimSet *>(animSets.find(value));

			if (!set) {
				set = new AnimSet(value);
				animSets.append(set, nullptr);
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

			AnimSet *set = static_cast<AnimSet *>(animSets.find(value));

			if (!set) {
				return debugLog->logError("Can't find AnimSet %s", value);
			}

			entity = set->entity;
			slots = set->slots;
			animRecords = static_cast<AnimTableEntry *>(set->animRecords);
			animSet = set;
		} else if (scumm_stricmp(token, "start:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			startAnimIndex = entity->findAnimIndex(value);

			if (startAnimIndex < 0) {
				return debugLog->logError("Cant enum anim %s in character %s", value, token);
			}
		} else if (scumm_stricmp(token, "LabialSequence:") == 0) {
			int32 index;

			stream->readInt(&index, 0);
			stream->getToken(value);

			if (index < 0 || index >= 16) {
				warning("Character::parse(): sequence index %d of character %s is out of range", index, name);
			} else {
				faceSequences[index] = static_cast<GenericArray *>(world->genericArrays.find(value));
			}
		} else if (scumm_stricmp(token, "MorphSequence:") == 0) {
			int32 index;

			stream->readInt(&index, 0);
			stream->getToken(value);

			if (index < 0 || index >= 16) {
				warning("Character::parse(): sequence index %d of character %s is out of range", index, name);
			} else {
				morphSequences[index] = static_cast<GenericArray *>(world->genericArrays.find(value));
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
				if (!faceLayer) {
					warning("Character::parse(): character %s has no face layer for a film texture", name);
				} else {
					filmTextures[index] = faceLayer->loadTexture(value, 1, 1);
				}
			}

			stream->readInt(&frames, 0);

			if ((uint32)index < 8) {
				filmFrames[index] = frames;
			} else {
				warning("Character::parse(): film texture index %d of character %s is out of range", index, name);
			}
		} else if (scumm_stricmp(token, "TextureFace:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			faceLayer = world->scene->getLayer(value, 8, &faceLayer);
		} else if (scumm_stricmp(token, "TextureBody:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			bodyLayer = world->scene->getLayer(value, 8, &bodyLayer);
		} else if (scumm_stricmp(token, "place:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			room = world->findRoom(value);
		} else if (scumm_stricmp(token, "object") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			GameObject *object = findObject(value);

			if (!object) {
				object = new GameObject(value);
				objects.append(object, nullptr);
			}

			if (!object->parse(this, stream, 0)) {
				return 0;
			}

			for (NamedNode *node = world->characters.first; node; node = node->next) {
				Character *other = static_cast<Character *>(node);

				if (object->entity && object->entity == other->entity) {
					object->owner = other;
				}
			}
		} else if (scumm_stricmp(token, "interface") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			interfaceObject = new Interface(value);

			if (!interfaceObject->parse(world, this, stream)) {
				return 0;
			}
		} else if (scumm_stricmp(token, "initialize:") == 0) {
			initializeCode.clear();

			if (!initializeCode.compile(stream, &engine->world, this, "end", 3)) {
				return debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "LightOnTop") == 0) {
			lightOnTop = world->scene->findEntity("ge_LightOnTop");

			if (!lightOnTop) {
				return debugLog->logError("Can't find Shadow on top entity %s", "ge_LightOnTop");
			}
		} else if (scumm_stricmp(token, "TakeABreathStart:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			takeABreathStart = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "TakeABreathMax:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			takeABreathMax = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "TakeABreathIncRun:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			takeABreathIncRun = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "TakeABreathIncRest:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			takeABreathIncRest = (float)((double)seconds * (double)ticksPerSecond);
		} else if (scumm_stricmp(token, "Energy:") == 0) {
			stream->readFloat(&maxEnergy, 0);
			energy = maxEnergy;
		} else if (scumm_stricmp(token, "HealthCriticalLevel:") == 0) {
			stream->readFloat(&healthCriticalLevel, 0);
		} else if (scumm_stricmp(token, "PathPoly:") == 0) {
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel caricare il path polygon %d", result);
			}

			pathPoly = static_cast<Polygon *>(world->polygons.find(value));

			if (!pathPoly) {
				debugLog->logError("Can't enum path polygon %s for character %s", value, name);
			}
		} else if (scumm_stricmp(token, "CloneEntityFrom:") == 0) {
			engine->progressCounter += 100;
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			Entity *sourceEntity = world->scene->findEntity(value);

			if (!sourceEntity) {
				return debugLog->logError("Can't find source entity to clone in character %s", name);
			}

			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (!world->scene->findEntity(value)) {
				const char *prefix = NamedNode::namePrefix(value);

				if (!world->scene->createObject(sourceEntity->dllObject, prefix, nullptr)) {
					return debugLog->logError("Can't clone entity %s with new prefix %s in character %s", sourceEntity->getName(), prefix, name);
				}
			}
		} else if (scumm_stricmp(token, "AttackDelay:") == 0) {
			stream->readInt(&attackDelayMin, 0);
			stream->readInt(&attackDelayMax, 0);
		} else if (scumm_stricmp(token, "AttackJump:") == 0) {
			stream->readInt(&attackJumpMin, 0);
			stream->readInt(&attackJumpMax, 0);
		} else if (scumm_stricmp(token, "AttackPause:") == 0) {
			stream->readInt(&attackPauseMin, 0);
			stream->readInt(&attackPauseMax, 0);
		} else if (scumm_stricmp(token, "AttackPauseLength:") == 0) {
			stream->readInt(&attackPauseLengthMin, 0);
			stream->readInt(&attackPauseLengthMax, 0);
		} else if (scumm_stricmp(token, "AddJumpRange:") == 0) {
			stream->readFloat(&addJumpRange, 0);
		} else if (scumm_stricmp(token, "JumpLength:") == 0) {
			stream->readFloat(&jumpLength, 0);
		} else if (scumm_stricmp(token, "BaseJumpLength:") == 0) {
			stream->readFloat(&baseJumpLength, 0);
		} else if (scumm_stricmp(token, "JumpDelay:") == 0) {
			stream->readInt(&jumpDelayMin, 0);
			stream->readInt(&jumpDelayMax, 0);
		} else if (scumm_stricmp(token, "PowerMul:") == 0) {
			stream->readFloat(&powerMul, 0);
		} else if (scumm_stricmp(token, "ControlCode:") == 0) {
			controlCode.clear();

			if (!controlCode.compile(stream, &engine->world, this, "end", 2)) {
				return debugLog->logError("Error compiling control code for character %s", name);
			}
		} else if (scumm_stricmp(token, "CollisionRange:") == 0) {
			stream->readFloat(&collisionRange, 0);
		} else if (scumm_stricmp(token, "AttackRange:") == 0) {
			stream->readFloat(&attackRange, 0);
		} else if (scumm_stricmp(token, "PathRange:") == 0) {
			stream->readFloat(&pathRange, 0);
		} else if (scumm_stricmp(token, "RunPathIncAngle:") == 0) {
			float degrees;

			stream->readFloat(&degrees, 0);
			runPathIncAngle = (float)((double)(float)((double)degrees * 3.141592653589793) / 180.0);
		} else if (scumm_stricmp(token, "EnergyLevel") == 0) {
			if (!energyLevels) {
				energyLevels = new EnergySampleList();
			}

			EnergySample unusedSample;
			EnergySample *levelSample = &unusedSample;

			if (energyLevels->count < 8) {
				levelSample = &energyLevels->samples[energyLevels->count];
			} else {
				warning("Character::parse(): too many energy levels for character %s", name);
			}

			stream->readFloat(&levelSample->level, 0);
			result = stream->getToken(value);

			if (result < 0) {
				return debugLog->logError("Errore nel parsing %d", result);
			}

			if (scumm_stricmp(value, "none") != 0) {
				levelSample->sample = engine->audioManager->findSample(value, 0);

				if (!levelSample->sample) {
					debugLog->logError("Can't find sample %s for character %s", value, name);
				}
			} else {
				levelSample->sample = nullptr;
			}

			stream->readFloat(&levelSample->intervalFrom, 0);
			stream->readFloat(&levelSample->intervalTo, 0);

			if (energyLevels->count < 8) {
				++energyLevels->count;
			}
		} else if (scumm_stricmp(token, "AddEnergy:") == 0) {
			stream->readFloat(&addEnergy, 0);
		} else if (scumm_stricmp(token, "NoJump") == 0) {
			noJump = 1;
		} else if (scumm_stricmp(token, "StandbyTicks:") == 0) {
			float seconds;

			stream->readFloat(&seconds, 0);
			standbyTicksMin = (int)(int64)(float)((double)seconds * (double)ticksPerSecond);
			stream->readFloat(&seconds, 0);
			standbyTicksRange = (int)(int64)(float)((double)seconds * (double)ticksPerSecond);
			nextStandbyTime = (int)(int64)(float)(engine->frand() * (double)standbyTicksRange) + standbyTicksMin;
		} else if (scumm_stricmp(token, "SkipHitSample:") == 0) {
			stream->readFloat(&skipHitSample, 0);
		} else if (scumm_stricmp(token, "SkipHitJump:") == 0) {
			stream->readFloat(&skipHitJump, 0);
		}
	}

	if (isNew) {
		world->characters.append(this, nullptr);

		if (!controlType || controlType == 2) {
			flags |= kFlagAlive;
		}

		if (engine->verboseParsing) {
			for (NamedNode *node = animSets.first; node; node = node->next) {
				AnimSet *set = static_cast<AnimSet *>(node);
				AnimTableEntry *records = static_cast<AnimTableEntry *>(set->animRecords);

				if (!records) {
					return 1;
				}

				debugLog->logError("CHARACTER %s ANIM TABLE", name);

				for (int i = 0; records[i].animation; ++i) {
					debugLog->logError("[%d] %s frames %d len %f / %s ", i, records[i].animation->name, records[i].frameCount, (double)records[i].distance, records[i].direction.toString());
					debugLog->logError("\topos: %s ", records[i].startPosition.toString());
					debugLog->logError("\torot: %s ", records[i].forward.toString());
				}
			}
		}

		if (startAnimIndex >= 0) {
			AnimTableEntry *record = &static_cast<AnimTableEntry *>(animRecords)[startAnimIndex];

			position.x = record->startPosition.x;
			position.y = record->startPosition.y;
			position.z = record->startPosition.z;
			entity->setVector(&record->startPosition, 0);
			entity->setMatrix(3, &record->startMatrix);
		}

		setPlace(room);
		combat->textTableStandBy = static_cast<TextTable *>(engine->textTableList.find("STAND_BY"));

		if (combat->textTableStandBy) {
			combat->textTableStandBy->rewind();
		}

		combat->textTableNullExamineDo = static_cast<TextTable *>(engine->textTableList.find("NULLEXAMINEDO"));

		if (combat->textTableNullExamineDo) {
			combat->textTableNullExamineDo->rewind();
		}

		combat->textTableNullExamineWithObj = static_cast<TextTable *>(engine->textTableList.find("NULLEXAMINEWITHOBJ"));

		if (combat->textTableNullExamineWithObj) {
			combat->textTableNullExamineWithObj->rewind();
		}
	}

	return 1;
}

Vec3 *Character::getDialogLookPoint(Vec3 *out, int *flag) {
	Vec3 point;

	*flag = animSet && animSet->lookAtName[0];

	if (*flag) {
		entity->getChildVector(animSet->lookAtName, &point);
	} else {
		entity->getVector(&point, 0);
		point.y = g_engine->metersToUnits(0.69999999f) + point.y;
	}

	*out = point;

	return out;
}

void Character::updateCpu() {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	Character *mainCharacter = world->mainCharacter;

	if (!entity) {
		return;
	}

	if ((flags & kFlagAlive) == 0) {
		aggressive = 0;

		return;
	}

	if (!mainCharacter) {
		warning("Character::updateCpu(): no main character");

		aggressive = 0;

		return;
	}

	if (room != mainCharacter->room && !inMainRoomZone) {
		aggressive = 0;

		return;
	}

	if (inMainRoomZone) {
		if (state != 64 && state != 31 && entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		return;
	}

	int frame;
	int animPosition = entity->getAnimPosition(&frame);

	if (sensorState != state) {
		sensorState = -1;
		sensorCounterA = 0;
		sensorCounterB = 0;
	}

	distanceToMain = distanceToTargetPosition(mainCharacter);

	if (distanceToMain == -1.0f) {
		return;
	}

	if (animPosition != sensorAnimIndex) {
		hideSensorSet(&animSet->defaultEvents);
		hideSensorSet(&animSet->animEventLists[sensorAnimIndex]);
		sensorAnimIndex = animPosition;
	}

	if (state != 64 && state != 31) {
		updateSensorSetVisibility(&animSet->defaultEvents, frame);
		updateSensorSetVisibility(&animSet->animEventLists[animPosition], frame);
	}

	if ((interfaceObject && interfaceObject->isOpen) || (world->menuInterface && world->menuInterface->isOpen)) {
		return;
	}

	if (controlCode.first) {
		while (controlCode.run()) {
		}
	}

	pushingCount = 0;
	pushAccumulated.x = 0.0f;
	pushAccumulated.y = 0.0f;
	pushAccumulated.z = 0.0f;

	if (pushFrames) {
		--pushFrames;
	}

	seesMain = canSee(mainCharacter);

	if (state) {
		idleTicks = 0;
	}

	if (state == 64 || state == 31 || engine->metersToUnits(2.0f) <= distanceToMain || !autoWalk) {
		if (state == 64 || state == 31 || engine->metersToUnits(4.0f) < distanceToMain || !autoWalk) {
			aggressive = 0;
		}
	} else {
		aggressive = 1;
	}

	if (autoWalk && mainCharacter->attackKeyAccepted && state != 64 && state != 31) {
		if (attackKeyAccepted > attackReactionLimit) {
			float jumpReach = attackRange + addJumpRange;

			if (engine->metersToUnits(jumpReach) > distanceToMain) {
				attackKeyAccepted = 0;
				pushFrames = 15;
				pushStep = (float)((double)engine->metersToUnits(jumpLength) / (double)pushFrames);

				Vec3 forward;
				Vec3 scratch;

				entity->getForwardVector(&forward);
				pushDirection = *Vec3::scale(&scratch, &forward, -1.0f);

				int attackIndex = (int)(int64)(float)(engine->frand() * (double)animSet->attackCount);

				attackDelayCounter = (int32)(int64)(float)(engine->frand() * (double)(attackDelayMax - attackDelayMin)) + attackDelayMin;

				if (attackIndex + 92 >= 100) {
					warning("Character::updateCpu(): attack animation %d of character %s is out of range", attackIndex, name);
				} else {
					playStateAnim(this, slots[attackIndex + 92].animIndex[0], attackIndex + 92);
				}
			}
		}

		++attackKeyAccepted;
	}

	if (jumpDelayCounter > 0) {
		--jumpDelayCounter;
	}

	switch (state) {
	case 0:
		if (autoWalk) {
			if (engine->metersToUnits(pathRange) <= distanceToMain || engine->metersToUnits(attackRange) >= distanceToMain) {
				if (engine->metersToUnits(pathRange) <= distanceToMain && pathPoly) {
					if (!pathPoly->pointCount) {
						break;
					}

					float pathX = pathPoly->points[0].x;
					float pathY = pathPoly->points[0].y;
					float pathZ = pathPoly->points[0].z;

					walkSlot = 10;
					state = 88;
					turnPending = 1;
					nextState = 91;
					entity->playAnim(0, 0);
					startPath(pathX, pathY, pathZ, 0);
				}
			} else if (seesMain) {
				state = 10;
			} else {
				Vec3 mainPosition;
				Vec3 ownPosition;

				mainCharacter->entity->getVector(&mainPosition, 0);
				entity->getVector(&ownPosition, 0);

				if (isPointInsideRoom(mainPosition) && isPointInsideRoom(ownPosition)) {
					walkSlot = 10;
					state = 88;
					turnPending = 1;
					entity->playAnim(0, 0);
					startPath(mainPosition.x, mainPosition.y, mainPosition.z, 0);
				}
			}
		}

		if (autoWalk) {
			if (engine->metersToUnits(attackRange) >= distanceToMain) {
				if (mainCharacter->state == 64) {
					if (entity->getAnimStatus() != 2) {
						playStateAnim(this, slots->animIndex[0], 0);
					}
				} else {
					Vec3 mainPosition;

					mainCharacter->entity->getVector(&mainPosition, 0);

					float turnLimit = (float)((double)(float)(animSet->turnSpeedStop * 3.141592653589793) / 180.0);

					turnTowardLimited(mainPosition.x, mainPosition.y, mainPosition.z, turnLimit);

					if (attackDelayCounter > 0) {
						--attackDelayCounter;
					}

					if (attackPauseCounter) {
						if (entity->getAnimStatus() != 2) {
							playStateAnim(this, slots->animIndex[0], 0);
						}

						if (--attackPauseCounter < 0) {
							attackPauseCounter = 0;
						}
					} else if ((attackDelayCounter <= 1 || slots->animIndex[0] == -1) && !engine->busyThisTick && (animSet->attackCount || slots[82].animIndex[0] != -1)) {
						int pause = (int)(int64)(float)(engine->frand() * (double)(attackPauseMax - attackPauseMin)) + attackPauseMin;

						if (pause == attackPauseMin) {
							playStateAnim(this, slots->animIndex[0], 0);
							attackPauseCounter = (int32)(int64)(float)(engine->frand() * (double)(attackPauseLengthMax - attackPauseLengthMin)) + attackPauseLengthMin;
						} else {
							int attackIndex = (int)(int64)(float)(engine->frand() * (double)animSet->attackCount);

							attackDelayCounter = (int32)(int64)(float)(engine->frand() * (double)(attackDelayMax - attackDelayMin)) + attackDelayMin;

							if (attackIndex + 92 >= 100) {
								warning("Character::updateCpu(): attack animation %d of character %s is out of range", attackIndex, name);
							} else {
								playStateAnim(this, slots[attackIndex + 92].animIndex[0], attackIndex + 92);
							}

							if (baseJumpLength > 0.0f && !noJump) {
								Vec3 forward;
								Vec3 scratch;

								pushFrames = 10;
								pushStep = (float)((double)engine->metersToUnits(baseJumpLength) / (double)pushFrames);
								entity->getForwardVector(&forward);
								pushDirection = *Vec3::scale(&scratch, &forward, -1.0f);
							}
						}
					} else if (entity->getAnimStatus() != 2) {
						playStateAnim(this, slots->animIndex[0], 0);
					}
				}
			}
		} else {
			++idleTicks;

			if (slots->animIndex[0] == -1) {
				nextStandbyTime = (int)(int64)(float)(engine->frand() * (double)standbyTicksRange) + standbyTicksMin;

				if (slots[specialStandbyIndex + 12].animIndex[0] == -1) {
					playStateAnim(this, slots->animIndex[0], 0);
				} else {
					playStateAnim(this, slots[specialStandbyIndex + 12].animIndex[0], specialStandbyIndex + 12);
				}

				if (++specialStandbyIndex + 12 >= 28 || slots[specialStandbyIndex + 12].animIndex[0] == -1) {
					specialStandbyIndex = 0;
				}
			} else if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots->animIndex[0], 0);
			}
		}

		break;

	case 10: {
		Vec3 mainPosition;

		mainCharacter->entity->getVector(&mainPosition, 0);

		float turnLimit = (float)((double)(float)(animSet->turnSpeedWalk * 3.141592653589793) / 180.0);

		turnTowardLimited(mainPosition.x, mainPosition.y, mainPosition.z, turnLimit);

		if (!seesMain) {
			playStateAnim(this, slots->animIndex[0], 0);

			break;
		}

		if (noJump || jumpDelayCounter) {
			if (engine->metersToUnits(attackRange) > distanceToMain) {
				playStateAnim(this, slots->animIndex[0], 0);

				break;
			}
		} else {
			float jumpReach = attackRange + addJumpRange;

			if (engine->metersToUnits(jumpReach) > distanceToMain) {
				Vec3 forward;
				Vec3 scratch;

				jumpDelayCounter = (int32)(int64)(float)(engine->frand() * (double)(jumpDelayMax - jumpDelayMin)) + jumpDelayMin;
				pushFrames = 15;
				pushStep = (float)((double)engine->metersToUnits(jumpLength) / (double)pushFrames);
				entity->getForwardVector(&forward);
				pushDirection = *Vec3::scale(&scratch, &forward, -1.0f);

				int attackIndex = (int)(int64)(float)(engine->frand() * (double)animSet->attackCount);

				attackDelayCounter = (int32)(int64)(float)(engine->frand() * (double)(attackDelayMax - attackDelayMin)) + attackDelayMin;

				if (attackIndex + 92 >= 100) {
					warning("Character::updateCpu(): attack animation %d of character %s is out of range", attackIndex, name);
				} else {
					playStateAnim(this, slots[attackIndex + 92].animIndex[0], attackIndex + 92);
				}

				break;
			}
		}

		entity->playSequence(slots[10].animIndex[0], nullptr);
		state = 10;
		entity->getVector(&lastPosition, 0);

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
		idleTicks = 0;

		if (slots->animIndex[0] == -1) {
			if (entity->getAnimStatus() != 2) {
				state = 0;
			}
		} else if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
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
		if ((flags & kFlagStayCombat) != 0) {
			if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots[39].animIndex[0], 39);
			}
		} else if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 64:
		if (entity->getAnimStatus() != 2) {
			if (!deadTimer) {
				deadTimer = 420;
			}

			if (!--deadTimer) {
				flags &= ~kFlagAlive;
				world->scene->hide(entity);
			}
		}

		break;

	case 81:
		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots[82].animIndex[0], 82);
		}

		break;

	case 82:
		if (entity->getAnimStatus() != 2) {
			int roll = (int)(int64)(float)(engine->frand() * 3.0);

			if (roll == 1) {
				playStateAnim(this, slots[83].animIndex[0], 83);
			} else {
				playStateAnim(this, slots[82].animIndex[0], 82);
			}
		}

		break;

	case 83:
		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 88:
		if (seesMain && engine->metersToUnits(pathRange) > distanceToMain) {
			state = 90;
		} else {
			if (!waypoints || waypointIndex < 0) {
				warning("Character::updateCpu(): character %s has no waypoint %d", name, waypointIndex);

				state = 0;

				break;
			}

			Vec3 *waypoint = &waypoints[waypointIndex];

			if (!walkToward(walkSlot, waypoint->x, waypoint->y, waypoint->z)) {
				++waypointIndex;
				--waypointCount;
				entity->playAnim(0, 0);

				if (!waypointCount) {
					if (nextState == -1) {
						state = 0;
					} else {
						state = nextState;
						nextState = -1;
					}
				}
			}
		}

		break;

	case 89:
	case 90:
		if (state == 89) {
			if (!pathPoly || waypointIndex < 0 || waypointIndex >= pathPoly->pointCount) {
				warning("Character::updateCpu(): character %s has no path point %d", name, waypointIndex);
			} else {
				Vec3 *point = &pathPoly->points[waypointIndex];

				turnToward(point->x, point->y, point->z);
			}

			state = 88;
		}

		entity->startPathAnim(slots[walkSlot].animIndex[0], nullptr, 1);

		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 91:
		if (pathPoly && pathPoly->pointCount) {
			walkSlot = 10;
			state = 88;
			turnPending = 1;
			nextState = 91;
			entity->playAnim(0, 0);
			startPathFromPolygon(pathPoly);
		}

		break;

	default:
		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;
	}

	if (!engine->busyThisTick) {
		updateStepEvents();
	}
}

int Character::updateCpuAfterAnimation() {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	Character *mainCharacter = world->mainCharacter;

	if (!entity) {
		return 1;
	}

	if ((flags & kFlagAlive) == 0) {
		aggressive = 0;

		return 1;
	}

	if (!mainCharacter) {
		warning("Character::updateCpuAfterAnimation(): no main character");

		return 1;
	}

	if (pushFrames && room == mainCharacter->room) {
		Vec3 current;
		Vec3 moved;
		Vec3 scaled;
		Vec3 scratch;

		entity->getVector(&current, 0);
		moved = *Vec3::subtract(&scratch, &current, Vec3::scale(&scaled, &pushDirection, pushStep));
		entity->setVector(&moved, 0);
	}

	if (room == mainCharacter->room || inMainRoomZone) {
		if (inMainRoomZone) {
			entity->setVector(&lastGoodPosition, 0);
			flags |= kFlagCollision;
		} else {
			if (autoWalk && ((state != 31 && state != 88) || pushFrames)) {
				Vec3 current;

				entity->getVector(&current, 0);

				if (isPointInsideRoom(current)) {
					int blockedByRange = collidesWithObjectRanges();
					int blockedByCharacter = collidesWithCharacters();

					if (blockedByCharacter + blockedByRange) {
						Vec3 height;

						entity->getVector(&height, 0);
						lastGoodPosition.y = height.y;
						entity->setVector(&lastGoodPosition, 0);
						flags |= kFlagCollision;
					} else {
						entity->getVector(&lastGoodPosition, 0);
					}
				} else {
					Vec3 height;

					entity->getVector(&height, 0);
					lastGoodPosition.y = height.y;
					entity->setVector(&lastGoodPosition, 0);
					flags |= kFlagCollision;
				}
			}

			setFlag(1, 1);
			scanObjects(0);

			if (pushingCount) {
				Vec3 scratch;
				float share = (float)(1 / pushingCount);

				pushAccumulated = *Vec3::scale(&scratch, &pushAccumulated, share);
			}
		}
	} else {
		entity->setVector(&lastGoodPosition, 0);
		flags |= kFlagCollision;
		aggressive = 0;
	}

	return 1;
}

void Character::updatePlayer(int) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	KeyInput *keys = engine->keyInput;
	CharacterCombat *combat = engine->characterCombat;

	if (world->mainCharacter != this || !entity) {
		return;
	}

	if (currentDialog) {
		if (entity->getAnimStatus() != 4 && entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		return;
	}

	int frame;
	int animPosition = entity->getAnimPosition(&frame);

	if (sensorState != state) {
		sensorState = -1;
		sensorCounterA = 0;
		sensorCounterB = 0;
	}

	if (animPosition != sensorAnimIndex) {
		hideSensorSet(&animSet->defaultEvents);
		hideSensorSet(&animSet->animEventLists[sensorAnimIndex]);
		sensorAnimIndex = animPosition;
	}

	if (state != 64 && state != 31) {
		updateSensorSetVisibility(&animSet->defaultEvents, frame);
		updateSensorSetVisibility(&animSet->animEventLists[animPosition], frame);
	}

	if ((interfaceObject && interfaceObject->isOpen) || (world->menuInterface && world->menuInterface->isOpen)) {
		return;
	}

	if (controlCode.first) {
		while (controlCode.run()) {
		}
	}

	if (slots[2].animIndex[0] < 0) {
		if ((uint32)state > 1) {
			if (state == 2 || state == 7 || state == 8) {
				backstep.x = 1.0f;
			} else {
				backstep.x = 0.0f;
			}
		} else if (backstep.x == 0.0f) {
			backstep.x = 2.0f;
		} else {
			backstep.x = 1.0f;
		}
	}

	++animSet->handicapTick;
	attackKeyAccepted = 0;

	if (isActionDown(kActionHelp) && !keys->actions[kActionHelp].wasDown && !engine->cutRunningPrevTick && room && room->hint[0]) {
		say(room->hint, 0, 0, 0);
	}

	bool standbyBody = false;

	switch (state) {
	case 0:
	case 1:
		standbyBody = true;

		break;

	case 2:
		pushing = 0;
		idleTicks = 0;
		entity->getVector(&tickStartPosition, 0);

		if (slots[2].animIndex[0] >= 0) {
			if (isActionDown(kActionBackstep)) {
				entity->playSequence(slots[2].animIndex[0], nullptr);
				state = 2;
				entity->getVector(&lastPosition, 0);
			} else if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots->animIndex[0], 0);
			}

			if (isActionDown(kActionTurnRight)) {
				float turnAngle = (float)((double)(float)((double)(float)((double)animSet->turnSpeedBack / 2.0) * kPi) / 180.0);

				entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			} else if (isActionDown(kActionTurnLeft)) {
				float turnAngle = (float)((double)(float)(-(double)animSet->turnSpeedBack * kPi) / 180.0);

				entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			}
		} else {
			if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots->animIndex[0], 0);
			}

			float step = 0.2f;

			if (backstep.y - step >= 0.0f) {
				state = 2;
				entity->rotate(2, 0.0f, step, 0.0f, 0.0f);
			} else {
				entity->rotate(2, 0.0f, backstep.y, 0.0f, 0.0f);
				playStateAnim(this, slots->animIndex[0], 0);
			}

			backstep.y = backstep.y - step;
		}

		break;

	case 3:
		idleTicks = 0;

		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 5:
		idleTicks = 0;
		entity->getVector(&tickStartPosition, 0);

		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots[39].animIndex[0], 39);
		}

		break;

	case 6:
	case 30:
		playStateAnim(this, slots->animIndex[0], 0);

		break;

	case 7:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (slots[7].animIndex[0] < 0) {
			if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots->animIndex[0], 0);
			}

			state = 7;
		} else if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots[7].animIndex[0], 7);
		}

		if (isActionDown(kActionTurnLeft)) {
			float turnAngle = (float)((double)(float)(-(double)animSet->turnSpeedStop * kPi) / 180.0);

			entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		} else {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 8:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (slots[8].animIndex[0] < 0) {
			if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots->animIndex[0], 0);
			}

			state = 8;
		} else if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots[8].animIndex[0], 8);
		}

		if (isActionDown(kActionTurnRight)) {
			float turnAngle = (float)((double)(float)((double)animSet->turnSpeedStop * kPi) / 180.0);

			entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		} else {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 10:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if ((isActionDown(kActionRun) || isActionDown(kActionRunOther)) && isActionDown(kActionWalk) && slots[11].animIndex[0] >= 0) {
			entity->playSequence(slots[11].animIndex[0], nullptr);
			state = 11;
			entity->getVector(&lastPosition, 0);
		} else {
			if (isActionDown(kActionWalk) && !pushing) {
				entity->playSequence(slots[10].animIndex[0], nullptr);
				state = 10;
				entity->getVector(&lastPosition, 0);
			} else if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots->animIndex[0], 0);
			}

			if (isActionDown(kActionTurnRight)) {
				float turnAngle = (float)((double)(float)((double)animSet->turnSpeedWalk * kPi) / 180.0);

				entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			} else if (isActionDown(kActionTurnLeft)) {
				float turnAngle = (float)((double)(float)(-(double)animSet->turnSpeedWalk * kPi) / 180.0);

				entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
			}
		}

		break;

	case 11:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (isActionDown(kActionRun) || isActionDown(kActionRunOther) || !isActionDown(kActionWalk)) {
			if ((isActionDown(kActionRun) || isActionDown(kActionRunOther)) && isActionDown(kActionWalk)) {
				if (pushing) {
					playStateAnim(this, slots[57].animIndex[0], 57);
				} else {
					entity->playSequence(slots[11].animIndex[0], nullptr);
					state = 11;
					entity->getVector(&lastPosition, 0);
					breath = breath + takeABreathIncRun;

					if (breath > (double)takeABreathMax) {
						breath = takeABreathMax;
					}
				}
			} else if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots->animIndex[0], 0);
			}
		} else {
			entity->playSequence(slots[10].animIndex[0], nullptr);
			state = 10;
			entity->getVector(&lastPosition, 0);
		}

		{
			Vec3 current;

			entity->getVector(&current, 0);
			current.y = position.y + combatVector.y;
			entity->setVector(&current, 0);
			lastPosition = current;
		}

		if (isActionDown(kActionTurnRight)) {
			float turnAngle = (float)((double)(float)((double)animSet->turnSpeedRun * kPi) / 180.0);

			entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		} else if (isActionDown(kActionTurnLeft)) {
			float turnAngle = (float)((double)(float)(-(double)animSet->turnSpeedRun * kPi) / 180.0);

			entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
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
		idleTicks = 0;

		if (keys->anyKeyDown(keys->keyState) || entity->getAnimStatus() != 2 || engine->mouseButtonA) {
			combat->prevMouseButton = 0;

			if (++specialStandbyIndex + 12 >= 28 || slots[specialStandbyIndex + 12].animIndex[0] < 0) {
				specialStandbyIndex = 0;
			}

			playStateAnim(this, slots->animIndex[0], 0);
			standbyBody = true;
		}

		break;

	case 29:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;
		runTriggerScripts(0);

		if (objectScriptRunning) {
			examineOrOperateObject(currentObject, 0, 0);
		}

		{
			float keptY = position.y;
			Vec3 current;

			entity->getVector(&current, 0);
			position = current;
			position.y = keptY;
			lastGoodPosition.x = position.x;
			lastGoodPosition.y = position.y;
			lastGoodPosition.z = position.z;
			flags &= ~kFlagCollision;
			snapshotPosition.x = position.x;
			snapshotPosition.y = position.y;
			snapshotPosition.z = position.z;
			engine->busyThisTick = 1;
			pushFrames = 0;
		}

		break;

	case 31:
	case 64:
		break;

	case 32:
	case 33:
	case 34:
	case 35:
		idleTicks = 0;

		if (!isActionDown(kActionCombat)) {
			playStateAnim(this, slots[38].animIndex[0], 38);

			break;
		}

		{
			int attackFrame;

			entity->getAnimPosition(&attackFrame);

			AnimSlot *setSlots = animSet->slots;

			if (isActionDown(kActionStepBackCombatOther)) {
				int attackKey = 0;

				if (setSlots[32].frameThreshold[setSlots[32].current] && isActionDown(kActionAttackUp) && !keys->actions[kActionAttackUp].wasDown && attackFrame > setSlots[32].frameThreshold[setSlots[32].current]) {
					attackKey = kActionAttackUp;
				}

				if (setSlots[33].frameThreshold[setSlots[33].current] && isActionDown(kActionAttackMid) && !keys->actions[kActionAttackMid].wasDown && attackFrame > setSlots[33].frameThreshold[setSlots[33].current]) {
					attackKey = kActionAttackMid;
				}

				if (setSlots[34].frameThreshold[setSlots[34].current] && isActionDown(kActionAttackDown) && !keys->actions[kActionAttackDown].wasDown && attackFrame > setSlots[34].frameThreshold[setSlots[34].current]) {
					attackKey = kActionAttackDown;
				}

				if (attackKey) {
					attackKeyAccepted = 1;
					++animSet->handicapAttacks;

					if (animSet->handicapTick >= animSet->handicapWindow) {
						if (animSet->handicapAttacks > animSet->handicapAllowed) {
							animSet->handicapTick = 0;
							animSet->handicapAttacks = 0;
						}
					} else if (animSet->handicapAttacks > animSet->handicapAllowed) {
						animSet->handicapTick = 0;
						animSet->handicapAttacks = 0;

						break;
					}
				} else if (entity->getAnimStatus() != 2) {
					playStateAnim(this, slots[39].animIndex[0], 39);
				}

				if (attackKey == kActionAttackUp) {
					playAttackAnim(this, 32, true);
					entity->setVector(&combatPosition, 0);
				}

				if (attackKey == kActionAttackMid) {
					playAttackAnim(this, 33, false);
					entity->setVector(&combatPosition, 0);
				}

				if (attackKey == kActionAttackDown) {
					playAttackAnim(this, 34, false);
					entity->setVector(&combatPosition, 0);
				}
			} else {
				if (isActionDown(kActionStepFrontCombat)) {
					playStateAnim(this, slots[40].animIndex[0], 40);
				}

				if (isActionDown(kActionStepBackCombat)) {
					playStateAnim(this, slots[41].animIndex[0], 41);
				}

				if (isActionDown(kActionTurnRightCombat)) {
					playStateAnim(this, slots[43].animIndex[0], 43);
				}

				if (isActionDown(kActionTurnLeftCombat)) {
					playStateAnim(this, slots[42].animIndex[0], 42);
				}
			}
		}

		break;

	case 37:
		pushing = 0;
		idleTicks = 0;
		entity->getVector(&tickStartPosition, 0);

		{
			AnimTableEntry *setRecords = static_cast<AnimTableEntry *>(animSet->animRecords);
			Vec3 scratch;

			if (!isActionDown(kActionCombat)) {
				AnimTableEntry *stanceRecord = &setRecords[slots[37].animIndex[0]];

				combatVector = *Vec3::scale(&scratch, stanceRecord->distance, &stanceRecord->direction);
				playStateAnim(this, slots[38].animIndex[0], 38);
			}

			if (entity->getAnimStatus() != 2) {
				AnimTableEntry *stanceRecord = &setRecords[slots[37].animIndex[0]];

				combatVector = *Vec3::scale(&scratch, stanceRecord->distance, &stanceRecord->direction);
				playStateAnim(this, slots[39].animIndex[0], 39);
			}
		}

		break;

	case 38:
		idleTicks = 0;
		combatVector = Vec3(0.0f, 0.0f, 0.0f);
		entity->getVector(&tickStartPosition, 0);

		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 39:
		flags |= kFlagStayCombat;
		idleTicks = 0;

		if (isActionDown(kActionCombat)) {
			if (isActionDown(kActionStepBackCombatOther)) {
				int attackKey = 0;

				if (isActionDown(kActionAttackUp) && !keys->actions[kActionAttackUp].wasDown) {
					attackKey = kActionAttackUp;
				}

				if (isActionDown(kActionAttackMid) && !keys->actions[kActionAttackMid].wasDown) {
					attackKey = kActionAttackMid;
				}

				if (isActionDown(kActionAttackDown) && !keys->actions[kActionAttackDown].wasDown) {
					attackKey = kActionAttackDown;
				}

				if (isActionDown(kActionParry) && !keys->actions[kActionParry].wasDown) {
					attackKey = kActionParry;
				}

				if (attackKey) {
					attackKeyAccepted = 1;
					++animSet->handicapAttacks;

					if (animSet->handicapTick >= animSet->handicapWindow) {
						if (animSet->handicapAttacks > animSet->handicapAllowed) {
							animSet->handicapTick = 0;
							animSet->handicapAttacks = 0;
						}
					} else if (animSet->handicapAttacks > animSet->handicapAllowed) {
						animSet->handicapTick = 0;
						animSet->handicapAttacks = 0;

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
					playStateAnim(this, slots[40].animIndex[0], 40);
				}

				if (isActionDown(kActionStepBackCombat)) {
					playStateAnim(this, slots[41].animIndex[0], 41);
				}

				if (isActionDown(kActionTurnRightCombat)) {
					playStateAnim(this, slots[43].animIndex[0], 43);
				}

				if (isActionDown(kActionTurnLeftCombat)) {
					playStateAnim(this, slots[42].animIndex[0], 42);
				}
			}

			entity->getVector(&combatPosition, 0);
		} else {
			playStateAnim(this, slots[38].animIndex[0], 38);
		}

		if (state == 39) {
			if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots[39].animIndex[0], 39);
			}
		} else {
			flags &= ~kFlagCollision;
			engine->display->setCursorVisible(0);
		}

		break;

	case 40:
	case 41:
		idleTicks = 0;
		entity->getVector(&tickStartPosition, 0);

		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots[39].animIndex[0], 39);
		}

		if (isActionDown(kActionTurnRightCombat)) {
			float turnAngle = (float)((double)(float)((double)animSet->turnSpeedStop * kPi) / 180.0);

			entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		}

		if (isActionDown(kActionTurnLeftCombat)) {
			float turnAngle = (float)((double)(float)(-(double)animSet->turnSpeedStop * kPi) / 180.0);

			entity->rotate(2, 0.0f, turnAngle, 0.0f, 0.0f);
		}

		break;

	case 42:
		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots[39].animIndex[0], 39);
		}

		entity->rotate(2, 0.0f, -0.030207621f, 0.0f, 0.0f);

		break;

	case 43:
		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots[39].animIndex[0], 39);
		}

		entity->rotate(2, 0.0f, 0.030207621f, 0.0f, 0.0f);

		break;

	case 55:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 56:
		idleTicks = 0;
		entity->getVector(&tickStartPosition, 0);

		if (pendingAnimSet == animSet) {
			playStateAnim(this, slots->animIndex[0], 0);
		} else if (slots[56].animIndex[0] < 0 || entity->getAnimStatus() != 2) {
			if (!setAnimSet(pendingAnimSet)) {
				engine->debugLog->logError("Can't set new animset %s for character %s", pendingAnimSet ? pendingAnimSet->name : "", name);
			}

			if (slots[55].animIndex[0] < 0) {
				playStateAnim(this, slots->animIndex[0], 0);
			} else {
				playStateAnim(this, slots[55].animIndex[0], 55);
			}
		}

		break;

	case 57:
		idleTicks = 0;

		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		pushing = 1;

		break;

	case 59:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (entity->getAnimStatus() != 2) {
			if (isActionDown(kActionStrafeLeft)) {
				playStateAnim(this, slots[59].animIndex[0], 59);
			} else {
				playStateAnim(this, slots->animIndex[0], 0);
			}
		}

		break;

	case 60:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (entity->getAnimStatus() != 2) {
			if (isActionDown(kActionStrafeRight)) {
				playStateAnim(this, slots[60].animIndex[0], 60);
			} else {
				playStateAnim(this, slots->animIndex[0], 0);
			}
		}

		break;

	case 61:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (entity->getAnimStatus() != 2) {
			if (isActionDown(kActionAdditionalStrafeLeft)) {
				playStateAnim(this, slots[61].animIndex[0], 61);
			} else {
				playStateAnim(this, slots->animIndex[0], 0);
			}
		}

		break;

	case 62:
		entity->getVector(&tickStartPosition, 0);
		idleTicks = 0;

		if (entity->getAnimStatus() != 2) {
			if (isActionDown(kActionAdditionalStrafeRight)) {
				playStateAnim(this, slots[62].animIndex[0], 62);
			} else {
				playStateAnim(this, slots->animIndex[0], 0);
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
		entity->getVector(&tickStartPosition, 0);

		if ((flags & kFlagStayCombat) != 0) {
			if (entity->getAnimStatus() != 2) {
				playStateAnim(this, slots[39].animIndex[0], 39);
			}
		} else if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;

	case 77:
	case 79:
		if (entity->getAnimStatus() != 2) {
			entity->playAnim(slots[79].animIndex[0], 0);
			state = 79;
			lastStepKey = -1;
		}

		break;

	case 78:
	case 80:
		if (entity->getAnimStatus() != 2) {
			entity->playAnim(slots[80].animIndex[0], 0);
			state = 80;
			lastStepKey = -1;
		}

		break;

	case 88:
		if (combat->prevMouseButton || !engine->mouseButtonA) {
			if (!waypoints || waypointIndex < 0) {
				warning("Character::updatePlayer(): character %s has no waypoint %d", name, waypointIndex);

				state = 0;

				break;
			}

			Vec3 *waypoint = &waypoints[waypointIndex];

			if (!walkToward(walkSlot, waypoint->x, waypoint->y, waypoint->z)) {
				++waypointIndex;
				--waypointCount;
				entity->playAnim(0, 0);

				if (!waypointCount) {
					state = 0;
				}
			}
		} else {
			state = 90;
			turnPending = 1;
			nextState = 88;
			clickPoint = engine->walkTargetPosition;

			if (isActionDown(kActionRun)) {
				walkSlot = 11;
			} else {
				walkSlot = 10;
			}
		}

		break;

	case 90:
		entity->startPathAnim(slots[walkSlot].animIndex[0], nullptr, 1);

		if (entity->getAnimStatus() != 2) {
			if (nextState == -1) {
				playStateAnim(this, slots->animIndex[0], 0);
			} else {
				state = nextState;

				if (state == 88) {
					startPath(clickPoint.x, clickPoint.y, clickPoint.z, 0);
					entity->playAnim(0, 0);
				}

				nextState = -1;
			}
		}

		break;

	default:
		if (entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}

		break;
	}

	if (standbyBody) {
		flags &= ~kFlagStayCombat;
		entity->getVector(&tickStartPosition, 0);
		combatVector = Vec3(0.0f, 0.0f, 0.0f);

		if (!isActionDown(kActionCombat) || slots[37].animIndex[0] == -1) {
			if (pushing || (keys->keyState[31] & kKeyDownMask) == 0 || combat->prevWeaponKey || world->disableChangeOfWeapon || engine->cutRunningPrevTick) {
				if (!pushing) {
					if (!isActionDown(kActionRun) && !isActionDown(kActionRunOther) && isActionDown(kActionWalk)) {
						entity->playSequence(slots[10].animIndex[0], nullptr);
						state = 10;
						entity->getVector(&lastPosition, 0);
					}

					if ((isActionDown(kActionRun) || isActionDown(kActionRunOther)) && isActionDown(kActionWalk)) {
						if (slots[11].animIndex[0] < 0) {
							entity->playSequence(slots[10].animIndex[0], nullptr);
							state = 10;
						} else {
							entity->playSequence(slots[11].animIndex[0], nullptr);
							state = 11;
						}

						entity->getVector(&lastPosition, 0);
					}
				}

				if (isActionDown(kActionBackstep)) {
					if (slots[2].animIndex[0] < 0) {
						if (backstep.x == 1.0f) {
							if (isActionDown(kActionBackstep) && !keys->actions[kActionBackstep].wasDown) {
								state = 2;
								backstep.y = kFloatPi;
							}
						} else {
							backstep.y = kFloatPi;
							state = 2;
						}
					} else {
						entity->playSequence(slots[2].animIndex[0], nullptr);
						state = 2;
						entity->getVector(&lastPosition, 0);
					}
				}

				if (isActionDown(kActionTurnLeft)) {
					if (slots[7].animIndex[0] < 0) {
						state = 7;
						lastStepKey = -1;

						Vec3 current;

						entity->getVector(&current, 0);
						current.y = position.y + combatVector.y;
						entity->setVector(&current, 0);
						lastPosition = current;
					} else {
						playStateAnim(this, slots[7].animIndex[0], 7);
					}
				}

				if (isActionDown(kActionTurnRight)) {
					if (slots[8].animIndex[0] < 0) {
						state = 8;
						lastStepKey = -1;

						Vec3 current;

						entity->getVector(&current, 0);
						current.y = position.y + combatVector.y;
						entity->setVector(&current, 0);
						lastPosition = current;
					} else {
						playStateAnim(this, slots[8].animIndex[0], 8);
					}
				}

				if (++idleTicks > nextStandbyTime) {
					nextStandbyTime = (int)(int64)(float)(engine->frand() * (double)standbyTicksRange) + standbyTicksMin;
					playStateAnim(this, slots[specialStandbyIndex + 12].animIndex[0], specialStandbyIndex + 12);
				}

				if ((uint32)state > 1) {
					flags &= ~kFlagCollision;
					engine->display->setCursorVisible(0);
				} else if (entity->getAnimStatus() != 2) {
					playStateAnim(this, slots->animIndex[0], 0);
				}
			} else if (scumm_stricmp(entity->getName(), "bas_dummybarby") == 0 || scumm_stricmp(entity->getName(), "ban_dummybarby") == 0) {
				if (slots[56].animIndex[0] < 0) {
					state = 56;
					lastStepKey = -1;
				} else {
					playStateAnim(this, slots[56].animIndex[0], 56);
				}

				if (scumm_stricmp(entity->getName(), "bas_dummybarby")) {
					pendingAnimSet = static_cast<AnimSet *>(animSets.find("Sword"));
				} else {
					pendingAnimSet = static_cast<AnimSet *>(animSets.find("Walk"));
				}

				if (!pendingAnimSet) {
					playStateAnim(this, slots->animIndex[0], 0);
				}
			}
		} else {
			playStateAnim(this, slots[37].animIndex[0], 37);
		}
	}

	if (state == 1) {
		if (breath <= (double)takeABreathStart && entity->getAnimStatus() != 2) {
			playStateAnim(this, slots->animIndex[0], 0);
		}
	} else if (!state && breath > (double)takeABreathStart) {
		playStateAnim(this, slots[1].animIndex[0], 1);
	}

	if (state != 11 && breath > 0.0f) {
		breath = breath - takeABreathIncRest;
	}

	combat->prevWeaponKey = keys->keyState[31] & kKeyDownMask;
	combat->prevMouseButton = engine->mouseButtonA;

	if (!engine->busyThisTick) {
		updateStepEvents();
	}
}

int Character::updatePlayerAfterAnimation() {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	KeyInput *keys = engine->keyInput;
	CharacterCombat *combat = engine->characterCombat;
	int blockedByRange = 0;

	if (world->mainCharacter != this || !entity) {
		return 0;
	}

	if (currentDialog) {
		if (collide(&blockedByRange)) {
			entity->setVector(&lastGoodPosition, 0);
			flags |= kFlagCollision;
		}

		return examineOrOperateObject(nullptr, 0, 0);
	}

	if (world->menuInterface && world->menuInterface->isOpen) {
		return 0;
	}

	if (interfaceObject) {
		interfaceObject->update(world, this, keys->keyState[keys->actions[kActionInventory].scanCode] & kKeyDownMask, &inventory);

		if (interfaceObject->isOpen) {
			return 0;
		}
	}

	if (state == 29) {
		if (!engine->doorSequenceRunning && !world->disableCollision) {
			Vec3 current;

			entity->getVector(&current, 0);
			lastGoodPosition.y = current.y;
			entity->setVector(&lastGoodPosition, 0);
			flags |= kFlagCollision;
		}

		return 0;
	}

	if (pushFrames) {
		--pushFrames;
	}

	if (engine->busyThisTick) {
		pushFrames = 0;
		++combat->idleTicks;
	}

	if (pushFrames) {
		Vec3 current;
		Vec3 moved;
		Vec3 scaled;
		Vec3 scratch;

		entity->getVector(&current, 0);
		moved = *Vec3::subtract(&scratch, &current, Vec3::scale(&scaled, &pushDirection, pushStep));
		entity->setVector(&moved, 0);
	}

	if (collide(&blockedByRange)) {
		Vec3 current;

		entity->getVector(&current, 0);
		lastGoodPosition.y = current.y;
		entity->setVector(&lastGoodPosition, 0);
		flags |= kFlagCollision;
	}

	if (currentDialog) {
		combat->idleTicks = 0;
		idleTicks = 0;
	}

	setFlag(1, 1);
	scanObjects(0);
	runTriggerScripts(0);

	bool skipObjects = false;

	if ((sayTicks > 0 || sayCount) && !(sayReadIndex >= 0 && sayArg[sayReadIndex])) {
		skipObjects = true;
	} else if (engine->cutRunningPrevTick) {
		skipObjects = true;
	}

	if (!skipObjects) {
		if (!currentObject) {
			if ((isActionDown(kActionExamine) && !combat->prevExamineKey) || (isActionDown(kActionOperate) && !combat->prevDoKey)) {
				if (interfaceObject && inventory.selectedCount > 0) {
					if (combat->textTableNullExamineWithObj && sayTicks <= 0 && !sayCount) {
						say(combat->textTableNullExamineWithObj->next(), 0, 0, 1);
					}
				} else if (combat->textTableNullExamineDo && sayTicks <= 0 && !sayCount) {
					say(combat->textTableNullExamineDo->next(), 0, 0, 1);
				}
			}

			skipObjects = true;
		} else {
			if (isActionDown(kActionExamine) && !combat->prevExamineKey) {
				if ((currentObject->flags & GameObject::kFlagExaminated) == 0) {
					fighter->awardOne(currentObject);
				}

				examineOrOperateObject(currentObject, 1, 0);
				flags &= ~kFlagCollision;
				combat->idleTicks = 0;
			}

			if (!currentObject || !isActionDown(kActionOperate) || combat->prevDoKey || (!blockedByRange && currentObject->operateRange != 0.0f)) {
				skipObjects = true;
			}
		}
	}

	if (skipObjects) {
		if (!engine->busyThisTick && combat->idleTicks > (int)(int64)(float)(40.0 * engine->gameTick->ticksPerSecond)) {
			if (combat->textTableStandBy) {
				say(combat->textTableStandBy->next(), 0, 0, 1);
			}

			combat->idleTicks = 0;
		}

		combat->prevExamineKey = keys->keyState[keys->actions[kActionExamine].scanCode] & kKeyDownMask;
		combat->prevDoKey = keys->keyState[keys->actions[kActionOperate].scanCode] & kKeyDownMask;

		return combat->prevDoKey;
	}

	if ((currentObject->flags & GameObject::kFlagOperated) == 0) {
		fighter->awardTwoAndCounter(currentObject);
	}

	int result = alwaysFalse();

	if (!result) {
		state = 29;
		examineOrOperateObject(currentObject, 0, 1);
		flags &= ~kFlagCollision;
	}

	combat->idleTicks = 0;
	combat->prevDoKey = keys->keyState[keys->actions[kActionOperate].scanCode] & kKeyDownMask;

	return result;
}

Dialog *Character::runDialog(World *) {
	ZeroComicoEngine *engine = g_engine;
	World *world = &engine->world;
	KeyInput *keys = engine->keyInput;
	CharacterCombat *combat = engine->characterCombat;

	if (!currentDialog) {
		return nullptr;
	}

	if (dialogHidden) {
		return currentDialog;
	}

	if (currentSentence) {
		if (!dialogTicksRef || *dialogTicksRef <= 0) {
			Character *speaker = currentSentence->speaker;

			if (world->dialogCameraFirst && currentDialog->otherSpeaker) {
				if (!speaker) {
					warning("Character::runDialog(): a sentence of character %s has no speaker", name);
				} else {
					Vec3 lookPoint;
					Vec3 cameraPosition;
					Vec3 scratch;
					int hasHead;

					lookPoint = *speaker->getDialogLookPoint(&scratch, &hasHead);

					if (speaker != this && currentDialog->otherSpeaker != speaker) {
						currentDialog->otherSpeaker = speaker;
					}

					if (currentDialog->otherSpeaker->sideTowards(this)) {
						world->dialogCameraSecond->getVector(&cameraPosition, 0);
					} else {
						world->dialogCameraFirst->getVector(&cameraPosition, 0);
					}

					placeDialogCamera(&cameraPosition, &lookPoint);
				}
			}

			if (speaker) {
				speaker->say(currentSentence->text, 0, 0, 1);

				int ticks = (int)(int64)(float)((double)(float)((double)currentSentence->textLength * speaker->speechScale) * engine->gameTick->ticksPerSecond);

				if (ticks < 140) {
					ticks = 140;
				}

				speaker->sayTicks = ticks;
				dialogTicksRef = &speaker->sayTicks;
			}

			if (currentSentence->code.first) {
				ScriptInstruction instruction;

				instruction.next = currentSentence->code.first;
				engine->scriptEngine->forkThread(&instruction, engine->scriptEngine->normalThreads, currentSentence->code.last);
			}

			currentSentence = static_cast<DialogSentence *>(currentSentence->next);
			combat->dialogStartPending = 1;
		}

		return currentDialog;
	}

	if (dialogTicksRef && *dialogTicksRef > 0) {
		return currentDialog;
	}

	int answerIndex = 0;
	int chosenIndex = -1;
	DialogAnswer *chosenAnswer = nullptr;
	float textY = 35.0f;
	float mouseY = 0.0f;

	if (currentDialog->answers.count) {
		if (combat->dialogStartPending) {
			if (world->dialogCameraFirst && currentDialog->otherSpeaker) {
				Vec3 cameraPosition;
				Vec3 lookPoint;
				Vec3 scratch;
				int hasHead;

				if (currentDialog->otherSpeaker->sideTowards(this)) {
					world->dialogCameraSecond->getVector(&cameraPosition, 0);
				} else {
					world->dialogCameraFirst->getVector(&cameraPosition, 0);
				}

				lookPoint = *getDialogLookPoint(&scratch, &hasHead);
				placeDialogCamera(&cameraPosition, &lookPoint);
			}

			currentDialog->beforeCode.run();
			combat->dialogStartPending = 0;
		}

		if (((keys->keyState[200] & kKeyDownMask) != 0 || (keys->keyState[208] & kKeyDownMask) != 0) && !combat->dialogKeyboardActive) {
			combat->dialogKeyboardMode = mouseY;
			combat->dialogKeyboardActive = 1;
			combat->dialogSelection = 0;
			combat->dialogPrevUpKey = 1;
			combat->dialogPrevDownKey = 1;
		}

		int visibleAnswers = 0;

		for (NamedNode *node = currentDialog->answers.first; node; node = node->next) {
			if ((static_cast<DialogAnswer *>(node)->flags & kDialogAnswerUsed) == 0) {
				++visibleAnswers;
			}
		}

		if (combat->dialogKeyboardActive && combat->dialogKeyboardMode == mouseY) {
			if ((keys->keyState[200] & kKeyDownMask) != 0 && !combat->dialogPrevUpKey) {
				--combat->dialogSelection;
			}

			if ((keys->keyState[208] & kKeyDownMask) != 0 && !combat->dialogPrevDownKey) {
				++combat->dialogSelection;
			}

			combat->dialogPrevUpKey = keys->keyState[200] & kKeyDownMask;
			combat->dialogPrevDownKey = keys->keyState[208] & kKeyDownMask;
		}

		if (combat->dialogSelection < 0) {
			combat->dialogSelection = 0;
		}

		if (combat->dialogSelection >= visibleAnswers) {
			combat->dialogSelection = visibleAnswers - 1;
		}

		if (combat->dialogKeyboardActive && combat->dialogKeyboardMode != mouseY) {
			combat->dialogKeyboardMode = -1.0f;
			combat->dialogKeyboardActive = 0;
		}

		textY = 100.0f;

		for (NamedNode *node = currentDialog->answers.first; node; node = node->next) {
			DialogAnswer *answer = static_cast<DialogAnswer *>(node);

			if ((answer->flags & kDialogAnswerUsed) == 0 && answer->text) {
				uint32 textWidth;
				float textHeight;
				char *line = reinterpret_cast<char *>(engine->speech->playTextSample(name, reinterpret_cast<uint8 *>(answer->text), nullptr, 0));

				engine->textOverlay->measureText(&textWidth, &textHeight, line);
				textY = textY - (textHeight + 1.0f);
			}
		}

		for (NamedNode *node = currentDialog->answers.first; node; node = node->next) {
			DialogAnswer *answer = static_cast<DialogAnswer *>(node);

			if ((answer->flags & kDialogAnswerUsed) == 0) {
				int color = kDialogAnswerColor;

				if (answer->text) {
					uint32 textWidth;
					float textHeight;
					char *line = reinterpret_cast<char *>(engine->speech->playTextSample(name, reinterpret_cast<uint8 *>(answer->text), nullptr, 0));

					engine->textOverlay->measureText(&textWidth, &textHeight, line);

					if (combat->dialogKeyboardActive) {
						if (answerIndex == combat->dialogSelection) {
							color = kDialogAnswerSelectedColor;
							chosenIndex = answerIndex;
							chosenAnswer = answer;
						}
					} else if (mouseY > (double)textY && textY + textHeight > mouseY) {
						color = kDialogAnswerSelectedColor;
						chosenIndex = answerIndex;
						chosenAnswer = answer;
					}

					textY = (float)(engine->textOverlay->drawText(1.0f, textY, color, line) + 1.0);
				}

				++answerIndex;
			}
		}

		if (isActionDown(kActionOperate) && combat->dialogKeyboardActive && chosenIndex >= 0) {
			currentDialog->lastAnswer = chosenAnswer;
			currentDialog->afterCode.run();
			combat->dialogKeyboardMode = -1.0f;
			say(chosenAnswer->text, 0, 0, 1);

			if (!chosenAnswer->text) {
				warning("Character::runDialog(): an answer of character %s has no text", name);
			}

			int ticks = (int)(int64)(float)((double)(int)(int64)(float)((double)(chosenAnswer->text ? strlen(chosenAnswer->text) : 0) * speechScale) * engine->gameTick->ticksPerSecond);

			if (ticks < (int)(int64)(float)(2.0 * engine->gameTick->ticksPerSecond)) {
				ticks = (int)(int64)(float)(2.0 * engine->gameTick->ticksPerSecond);
			}

			sayTicks = ticks;
			dialogTicksRef = &sayTicks;

			if (world->dialogCameraFirst && currentDialog->otherSpeaker) {
				Vec3 cameraPosition;
				Vec3 lookPoint;
				Vec3 scratch;
				int hasHead;

				if (currentDialog->otherSpeaker->sideTowards(this)) {
					world->dialogCameraSecond->getVector(&cameraPosition, 0);
				} else {
					world->dialogCameraFirst->getVector(&cameraPosition, 0);
				}

				lookPoint = *getDialogLookPoint(&scratch, &hasHead);
				placeDialogCamera(&cameraPosition, &lookPoint);
			}

			if ((chosenAnswer->flags & kDialogAnswerRepeatable) == 0) {
				chosenAnswer->flags |= kDialogAnswerUsed;
			}

			if ((chosenAnswer->flags & kDialogAnswerEndsDialog) != 0) {
				currentDialog = nullptr;

				return nullptr;
			}

			startDialog(chosenAnswer->tag);
		}

		return currentDialog;
	}

	if (dialogTicksRef && *dialogTicksRef > 0) {
		return currentDialog;
	}

	return nullptr;
}

} // End of namespace ZeroComico
