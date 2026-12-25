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
#include "zerocomico/e3d/body.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

enum {
	kSlotStandby = 0,
	kSlotStandbyAfterRun = 1,
	kSlotSpecialStandby = 12,
	kSlotTakeLow = 85,
	kSlotTakeMid = 86,
	kSlotTakeHigh = 87,
	kSlotAttackList = 92,
	kSlotAttackUp = 32,
	kSlotAttackMid = 33,
	kSlotAttackDown = 34,
	kSlotAttackParry = 35,
	kSlotTurnLeft = 7,
	kSlotTurnRight = 8,
	kSlotBlendStart = 55,
	kSlotBlendEnd = 56,
	kSlotStrafeLeft = 59,
	kSlotStrafeRight = 60,
	kSlotAdditionalStrafeLeft = 61,
	kSlotAdditionalStrafeRight = 62
};

enum {
	kSpecialStandbyCount = 28,
	kMaxAttackAnims = 99,
	kMaxAttackSlotAnims = 2,
	kAttackByteListSize = 20,
	kDefaultTakeFrame = 10,
	kSensorTypeAttack = 0,
	kSensorTypeHit = 1,
	kSensorTypeBlock = 2,
	kSensorZoneUp = 1,
	kSensorZoneMid = 2,
	kSensorZoneDown = 4,
	kStateDead = 64,
	kStateHit = 63,
	kStateBlendStart = 55,
	kStateBlendEnd = 56,
	kEventAttack = 1,
	kEventHit = 2,
	kEventOther = 4,
	kCharacterAlive = 4
};

const double kInversePi = 0.3183098861837907;

struct SlotKeyword {
	const char *keyword;
	int slot;
	bool sequence;
	const char *errorFormat;
};

struct PairKeyword {
	const char *keyword;
	int firstSlot;
	const char *firstFormat;
	int secondSlot;
	const char *secondFormat;
};

struct AttackKeyword {
	const char *keyword;
	int slot;
	const char *limitFormat;
	const char *errorFormat;
};

const SlotKeyword kSlotKeywords[] = {
	{ "backstep:", 2, true, "Cant enum backstep animseq %s for character %s in animset %s" },
	{ "jump:", 3, false, "Cant enum jump anim %s for character %s in animset %s" },
	{ "HitFrontUp:", 65, false, "Cant enum HitFrontUp anim %s for character %s in animset %s" },
	{ "HitFrontMid:", 66, false, "Cant enum HitFrontMid anim %s for character %s in animset %s" },
	{ "HitFrontDown:", 67, false, "Cant enum HitFrontDown anim %s for character %s in animset %s" },
	{ "HitRearUp:", 68, false, "Cant enum HitFrontUp anim %s for character %s in animset %s" },
	{ "HitRearMid:", 69, false, "Cant enum HitFrontMid anim %s for character %s in animset %s" },
	{ "HitRearDown:", 70, false, "Cant enum HitFrontDown anim %s for character %s in animset %s" },
	{ "HitFrontUpStay:", 71, false, "Cant enum HitFrontUp anim %s for character %s in animset %s" },
	{ "HitFrontMidStay:", 72, false, "Cant enum HitFrontDown anim %s for character %s in animset %s" },
	{ "HitFrontDownStay:", 73, false, "Cant enum HitFrontDown anim %s for character %s in animset %s" },
	{ "HitRearUpStay:", 74, false, "Cant enum HitFrontUp anim %s for character %s in animset %s" },
	{ "HitRearMidStay:", 75, false, "Cant enum HitFrontDown anim %s for character %s in animset %s" },
	{ "HitRearDownStay:", 76, false, "Cant enum HitFrontDown anim %s for character %s in animset %s" },
	{ "StartAttack:", 81, false, "Cant enum start attack anim %s for character %s in animset %s" },
	{ "LoopAttack:", 82, false, "Cant enum loop attack anim %s for character %s in animset %s" },
	{ "StopAttack:", 83, false, "Cant enum stop attack anim %s for character %s in animset %s" },
	{ "Dief:", 77, false, "Cant enum die front anim %s for character %s in animset %s" },
	{ "Dieb:", 78, false, "Cant enum die back anim %s for character %s in animset %s" },
	{ "kof:", 79, false, "Cant enum ko front anim %s for character %s in animset %s" },
	{ "kob:", 80, false, "Cant enum ko back anim %s for character %s in animset %s" },
	{ "Combo:", 36, false, "Cant enum combo anim %s for character %s in animset %s" },
	{ "StayComb:", 39, false, "Cant enum stay combat anim %s for character %s in animset %s" },
	{ "StayToComb:", 37, false, "Cant enum stay to combat anim %s for character %s in animset %s" },
	{ "CombToStay:", 38, false, "Cant enum combat to stay anim %s for character %s in animset %s" },
	{ "sword:", 6, false, "Cant enum sword anim %s for character %s in animset %s" },
	{ "CollisionFront:", 57, false, "Cant enum sword anim %s for character %s in animset %s" },
	{ "CollisionBack:", 58, false, "Cant enum sword anim %s for character %s in animset %s" },
	{ "walk:", 10, true, "Cant enum walk animseq %s for character %s in animset %s" },
	{ "run:", 11, true, "Cant enum run animseq %s for character %s in animset %s" },
	{ "JumpBack:", 4, true, "Cant enum jump back animseq %s for character %s in animset %s" },
	{ "JumpBackFromStayComb:", 5, false, "Cant enum jump back animation %s for character %s in animset %s" },
	{ "StepFront_Combat:", 40, false, "Cant enum jump back animation %s for character %s in animset %s" },
	{ "StepBack_Combat:", 41, false, "Cant enum jump back animation %s for character %s in animset %s" },
	{ "TurnLeft_Combat:", 42, false, "Cant enum jump back animation %s for character %s in animset %s" },
	{ "TurnRight_Combat:", 43, false, "Cant enum jump back animation %s for character %s in animset %s" }
};

const PairKeyword kPairKeywords[] = {
	{ "standby:", kSlotStandby, "Cant enum standby anim %s for character %s in animset %s", kSlotStandbyAfterRun, "Cant enum standby after run anim %s for character %s in animset %s" },
	{ "Blend:", kSlotBlendStart, "Cant enum blend start anim %s for character %s in animset %s", kSlotBlendEnd, "Cant enum blend end anim %s for character %s in animset %s" },
	{ "turn:", kSlotTurnLeft, "Cant enum turn left anim %s for character %s in animset %s", kSlotTurnRight, "Cant enum turn right anim %s for character %s in animset %s" },
	{ "Strafe:", kSlotStrafeLeft, "Cant enum turn anim %s for character %s in animset %s", kSlotStrafeRight, "Cant enum anim %s for character %s in animset %s" },
	{ "AdditionalStrafe:", kSlotAdditionalStrafeLeft, "Cant enum turn anim %s for character %s in animset %s", kSlotAdditionalStrafeRight, "Cant enum anim %s for character %s in animset %s" }
};

const AttackKeyword kAttackKeywords[] = {
	{ "Attack_Up:", kSlotAttackUp, "Can't set over than %d anims for attack up in animset %s in character %s", "Cant enum attack up anim %s for character %s in animset %s" },
	{ "Attack_Mid:", kSlotAttackMid, "Can't set over than %d anims for attack mid in animset %s in character %s", "Cant enum attack mid anim %s for character %s in animset %s" },
	{ "Attack_Down:", kSlotAttackDown, "Can't set over than %d anims for attack down in animset %s in character %s", "Cant enum attack down anim %s for character %s in animset %s" },
	{ "Attack_Parata:", kSlotAttackParry, "Can't set over than %d anims for attack parata in animset %s in character %s", "Cant enum parata anim %s for character %s in animset %s" }
};

int parseErrorCode(int32 tokenResult) {
	double converted = (double)(float)tokenResult;
	uint64 bits;

	memcpy(&bits, &converted, sizeof(bits));

	return (int)(uint32)bits;
}

bool readNextToken(TextStream *input, char *buffer) {
	int32 result = input->getToken(buffer);

	if (result < 0) {
		g_engine->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));

		return false;
	}

	return true;
}

void copyBounded(char *destination, uint32 size, const char *source, const char *what) {
	if (strlen(source) >= size) {
		warning("AnimSet::parse(): %s '%s' does not fit in %u bytes", what, source, size);
	}

	Common::strlcpy(destination, source, size);
}

bool assignAnimation(AnimSet *set, TextStream *input, Character *character, int slot, bool sequence, const char *errorFormat) {
	char value[TextStream::kTokenBufferSize];

	if (!readNextToken(input, value)) {
		return false;
	}

	int found;

	if (sequence) {
		found = set->entity->findSequenceIndex(value);
	} else {
		found = set->entity->findAnimIndex(value);
	}

	set->slots[slot].animIndex[0] = found;

	if (found < 0) {
		g_engine->debugLog->logError(errorFormat, value, character->name, set->name);

		return false;
	}

	return true;
}

double inverseLength(double lengthSquared) {
	if (lengthSquared == 0.0) {
		return 0.0;
	}

	double length = sqrt(lengthSquared);

	if (length != 0.0) {
		length = 1.0 / length;
	}

	return length;
}

} // End of anonymous namespace

StepEventTable::StepEventTable() : entity(nullptr), animCount(0), currentAnim(0), animRecords(nullptr), eventFrames(nullptr), eventSamples(nullptr), tick(0), eventIndex(0) {
}

StepEventTable::~StepEventTable() {
	for (int i = 0; i < animCount; ++i) {
		delete[] eventFrames[i];
		delete[] eventSamples[i];
	}

	delete[] eventFrames;
	delete[] eventSamples;
}

int StepEventTable::parse(Entity *owner, TextStream *stream) {
	DebugLog *debugLog = g_engine->debugLog;
	char token[TextStream::kTokenBufferSize];
	char animName[256];
	char eventText[TextStream::kTokenBufferSize];
	int32 frame = 0;
	int32 sample = 0;
	bool finished = false;

	entity = owner;

	if (!animRecords) {
		animRecords = entity->buildAnimTable(nullptr, nullptr, 0);
		animCount = 0;

		while (animRecords[animCount].animation) {
			++animCount;
		}

		eventFrames = new int *[animCount];
		eventSamples = new int *[animCount];
		memset(eventFrames, 0, animCount * sizeof(int *));
		memset(eventSamples, 0, animCount * sizeof(int *));

		for (int i = 0; i < animCount; ++i) {
			eventFrames[i] = new int[kMaxEvents];
			eventSamples[i] = new int[kMaxEvents];

			for (int j = 0; j < kMaxEvents; ++j) {
				eventFrames[i][j] = -1;
				eventSamples[i][j] = -1;
			}
		}
	}

	stream->setFlags(stream->getFlags() & ~kTextMacros);

	while (!finished) {
		if (stream->getToken(token) < 0) {
			break;
		}

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") != 0) {
			Common::strlcpy(animName, token, sizeof(animName));

			int animIndex = entity->findAnimIndex(animName);

			if (animIndex < 0) {
				debugLog->fatalError("Cant enum anim %s", animName);

				return 0;
			}

			int32 pairCount = 0;

			while (true) {
				if (stream->getToken(eventText) < 0) {
					return debugLog->logError("Error reading event!");
				}

				if (scumm_stricmp(eventText, "end") == 0 || scumm_stricmp(eventText, "}") == 0) {
					break;
				}

				if (scumm_stricmp(eventText, "{") != 0) {
					sscanf(eventText, "%d#%d", &frame, &sample);

					if (pairCount >= kMaxEvents - 1) {
						warning("StepEventTable::parse(): animation %s has more than %d step events", animName, kMaxEvents - 1);

						continue;
					}

					eventFrames[animIndex][pairCount] = frame;
					eventSamples[animIndex][pairCount++] = sample;
				}
			}

			eventFrames[animIndex][pairCount] = animRecords[animIndex].frameCount;
			eventSamples[animIndex][pairCount] = -1;
		}
	}

	stream->setFlags(stream->getFlags() | kTextMacros);

	return 1;
}

int StepEventTable::seek(int animIndex, int newTick) {
	currentAnim = animIndex;
	tick = newTick;
	eventIndex = 0;

	if (eventFrames) {
		if (currentAnim < 0 || currentAnim >= animCount) {
			warning("StepEventTable::seek(): animation %d is out of range", currentAnim);

			return 1;
		}

		while (eventIndex < kMaxEvents && eventFrames[currentAnim][eventIndex] < newTick && eventFrames[currentAnim][eventIndex] != -1) {
			++eventIndex;
		}
	}

	return 1;
}

int StepEventTable::nextSample(int *frame) {
	int result;

	*frame = 0;

	if (!eventFrames) {
		return -1;
	}

	if (currentAnim < 0 || currentAnim >= animCount || eventIndex >= kMaxEvents) {
		warning("StepEventTable::nextSample(): animation %d or event %d is out of range", currentAnim, eventIndex);

		return -1;
	}

	if (eventFrames[currentAnim][eventIndex] == -1) {
		result = -2;
	} else if (eventFrames[currentAnim][eventIndex] == tick) {
		result = eventSamples[currentAnim][eventIndex];

		if (result == -1) {
			result = -2;
		}

		++eventIndex;
	} else {
		result = -1;
	}

	++tick;

	return result;
}

SensorBinding::SensorBinding(Character *owner, SensorDef *definition) : character(owner), sensorDef(definition) {
}

SensorDef::SensorDef(const char *sensorName) : film(nullptr), power(0.0f), type(0), zoneMask(0), continues(0), state(0), flags(1) {
	Common::strlcpy(name, sensorName, sizeof(name));
}

SensorDef::~SensorDef() {
}

void SensorDef::freeSensorSet() {
	if (film) {
		delete static_cast<SensorBinding *>(film->userData);
		delete film;
	}
}

int SensorDef::parse(const char *sensorName, Character *character, AnimSet *animSet, void *stream, int fromMemory) {
	ZeroComicoEngine *engine = g_engine;
	DebugLog *debugLog = engine->debugLog;
	TextStream memoryStream(engine->textContext);
	TextStream *input = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool finished = false;

	if (fromMemory) {
		input->openMemory(static_cast<const char *>(stream), -1);
	} else {
		input = static_cast<TextStream *>(stream);
	}

	while (!finished) {
		if (input->getToken(token) < 0) {
			break;
		}

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") == 0) {
			continue;
		} else if (scumm_stricmp(token, "Type:") == 0) {
			if (input->getToken(1, value) > 0) {
				if (scumm_stricmp(value, "Attack") == 0) {
					type = kSensorTypeAttack;
				} else if (scumm_stricmp(value, "Hitted") == 0) {
					type = kSensorTypeHit;
				} else if (scumm_stricmp(value, "Block") == 0) {
					type = kSensorTypeBlock;
				} else {
					return debugLog->logError("Type not recognized in sensordef for sensor %s", sensorName);
				}
			}
		} else if (scumm_stricmp(token, "Zone:") == 0) {
			if (input->getToken(1, value) > 0) {
				if (scumm_stricmp(value, "Up") == 0) {
					zoneMask |= kSensorZoneUp;
				} else if (scumm_stricmp(value, "Mid") == 0) {
					zoneMask |= kSensorZoneMid;
				} else if (scumm_stricmp(value, "Down") == 0) {
					zoneMask |= kSensorZoneDown;
				} else {
					return debugLog->logError("Zone not recognized in sensordef for sensor %s", sensorName);
				}
			}
		} else if (scumm_stricmp(token, "Continue") == 0) {
			continues = 1;
		} else if (scumm_stricmp(token, "NotContinue") == 0) {
			continues = 0;
		} else if (scumm_stricmp(token, "Power:") == 0) {
			if (input->getToken(1, value) > 0) {
				power = (float)atof(value);
			}
		} else if (scumm_stricmp(token, "In:") == 0) {
			inCode.clear();

			if (!inCode.compile(input, &engine->world, character, "end", 4)) {
				return debugLog->logError("Error Compiling Incode for sensordef %s", name);
			}
		} else if (scumm_stricmp(token, "Run:") == 0) {
			runCode.clear();

			if (!runCode.compile(input, &engine->world, character, "end", 4)) {
				return debugLog->logError("Error Compiling Runcode for sensordef %s", name);
			}
		} else if (scumm_stricmp(token, "Out:") == 0) {
			outCode.clear();

			if (!outCode.compile(input, &engine->world, character, "end", 4)) {
				return debugLog->logError("Error Compiling Outcode for sensordef %s", name);
			}
		} else if (scumm_stricmp(token, "SensorSet:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			Common::String setName;

			if (strcmp(NamedNode::namePrefix(value), animSet->prefix) == 0) {
				setName = value;
			} else {
				setName = Common::String::format("%s%s", animSet->prefix, value);
			}

			film = animSet->entity->findFilm(setName.c_str());

			if (!film) {
				SensorBinding *binding = new SensorBinding(character, this);

				film = animSet->entity->attachFilm(setName.c_str(), Sensor::onHit, binding);

				if (!film) {
					return debugLog->logError("Can't enumerate sensorset %s", setName.c_str());
				}
			}
		}
	}

	return 1;
}

SensorEvent::SensorEvent(const char *eventName) : sensorDef(nullptr), frame(0), enabled(0) {
	Common::strlcpy(name, eventName, sizeof(name));
}

int SensorEvent::parse(const char *eventName, Character *, AnimSet *animSet, void *stream, int fromMemory) {
	ZeroComicoEngine *engine = g_engine;
	DebugLog *debugLog = engine->debugLog;
	TextStream memoryStream(engine->textContext);
	TextStream *input = &memoryStream;
	char value[TextStream::kTokenBufferSize];

	sensorDef = static_cast<SensorDef *>(animSet->sensorDefs.find(eventName));
	if (!sensorDef) {
		return debugLog->logError("Can't find sensordef %s", eventName);
	}

	if (fromMemory) {
		input->openMemory(static_cast<const char *>(stream), -1);
	} else {
		input = static_cast<TextStream *>(stream);
	}

	input->readInt(&frame, 0);

	if (!readNextToken(input, value)) {
		return 0;
	}

	if (scumm_stricmp(value, "On") == 0) {
		enabled = 1;
	} else if (scumm_stricmp(value, "Off") == 0) {
		enabled = 0;
	} else {
		return debugLog->logError("Event not recognized in sensordef for sensor %s", eventName);
	}

	return 1;
}

void Sensor::onHit(Entity *attacker, void *userData, Entity *target, void *targetUserData, int event) {
	ZeroComicoEngine *engine = g_engine;
	SensorBinding *binding = static_cast<SensorBinding *>(userData);
	SensorBinding *targetBinding = static_cast<SensorBinding *>(targetUserData);
	SensorDef *sensorDef = binding->sensorDef;
	Character *character = binding->character;
	Character *mainCharacter = engine->world.mainCharacter;
	SensorDef *targetSensorDef = nullptr;

	if (targetBinding) {
		Vec3 attackerForward;
		Vec3 targetForward;
		Vec3 attackerDirection;
		Vec3 targetDirection;

		targetSensorDef = targetBinding->sensorDef;
		attacker->getForwardVector(&attackerForward);
		target->getForwardVector(&targetForward);
		Vec3::normalize(&attackerDirection, &attackerForward);
		Vec3::normalize(&targetDirection, &targetForward);

		float cosine = Vec3::dot(&attackerDirection, &targetDirection);

		character->sensorAngle = (float)acos((double)cosine);
		character->lastAttacker = targetBinding->character;

		Character *hitter = targetBinding->character;

		if (hitter && (hitter->state == kStateDead || (hitter->flags & kCharacterAlive) == 0)) {
			return;
		}
	} else {
		warning("Sensor::onHit(): no sensor binding for the hit target");

		return;
	}

	if (character->state == kStateHit || character->state == kStateDead || event == kEventOther) {
		return;
	}

	if (sensorDef->type != kSensorTypeHit || targetSensorDef->type == kSensorTypeHit) {
		return;
	}

	if (character != mainCharacter && character->lastAttacker != mainCharacter) {
		return;
	}

	if (character->sensorState != -1) {
		return;
	}

	if (event == kEventAttack) {
		if (character->state != kStateBlendStart && character->state != kStateBlendEnd && character->state != kStateHit) {
			if (character->sensorCounterB != targetSensorDef || character->sensorCounterA != sensorDef) {
				if (character->lastAttacker != mainCharacter) {
					targetSensorDef->flags &= ~1;
				}

				sensorDef->state |= 2;
				sensorDef->state &= ~4;
				sensorDef->state &= ~8;
				character->sensorCounterB = targetSensorDef;
				character->sensorCounterA = sensorDef;

				if (character->energy >= 0.0f && sensorDef->inCode.first) {
					ScriptInstruction instruction;

					instruction.next = sensorDef->inCode.first;
					engine->scriptEngine->forkThread(&instruction, engine->scriptEngine->triggerThreads, sensorDef->inCode.last);
				}

				if (character->energy < 0.0f && character->animSet->dieCode.first) {
					ScriptInstruction instruction;

					instruction.next = character->animSet->dieCode.first;
					engine->scriptEngine->forkThread(&instruction, engine->scriptEngine->triggerThreads, character->animSet->dieCode.last);
				}
			}

			character->sensorState = character->state;
		}
	} else if (event == kEventHit) {
		sensorDef->state |= 4;
		sensorDef->state &= ~8;
		sensorDef->state &= ~2;
	}
}

AnimSet::AnimSet(const char *setName) : entity(nullptr), animRecords(nullptr), owner(nullptr), morphInfo(nullptr), labialInfo(nullptr), faceLayer(nullptr), speechPanel(nullptr), speechIcon(nullptr), animCount(0),
	turnSpeedStop(1.2f), turnSpeedWalk(1.5f), turnSpeedRun(2.5f), turnSpeedBack(1.0f), unk0C58(0), animEventLists(nullptr), lookAt(nullptr), takeLowFrame(0), takeMidFrame(0), takeHighFrame(0), attackCount(0),
	handicapTick(0), handicapWindow(420), handicapAttacks(0), handicapAllowed(3) {
	Common::strlcpy(name, setName, sizeof(name));

	for (int i = 0; i < kSlotCount; ++i) {
		for (int j = 0; j < 2; ++j) {
			slots[i].animIndex[j] = -1;
			slots[i].frameThreshold[j] = 0;
		}

		slots[i].current = 0;
		slots[i].count = 0;
		slots[i].byteList = nullptr;
		slots[i].byteListLen = 0;
		slots[i].byteListPos = 0;
	}

	hideSubObject[0] = 0;
	unhideSubObject[0] = 0;
	prefix[0] = 0;
	lookAtName[0] = 0;
}

AnimSet::~AnimSet() {
	for (int i = 0; i < kSlotCount; ++i) {
		delete[] slots[i].byteList;
	}

	if (animEventLists) {
		for (int j = 0; j < animCount; ++j) {
			NamedNode *following;

			for (NamedNode *node = animEventLists[j].first; node; node = following) {
				following = node->next;
				delete static_cast<SensorEvent *>(node);
			}

			animEventLists[j].clear();
		}

		delete[] animEventLists;
		animEventLists = nullptr;
	}

	NamedNode *nextNode;

	for (NamedNode *node = sensorDefs.first; node; node = nextNode) {
		SensorDef *definition = static_cast<SensorDef *>(node);

		nextNode = node->next;
		definition->freeSensorSet();
		delete definition;
	}

	sensorDefs.clear();

	for (NamedNode *node = defaultEvents.first; node; node = nextNode) {
		nextNode = node->next;
		delete static_cast<SensorEvent *>(node);
	}

	defaultEvents.clear();
}

int AnimSet::parse(const char *entityName, Character *character, void *stream, int fromMemory) {
	ZeroComicoEngine *engine = g_engine;
	DebugLog *debugLog = engine->debugLog;
	TextStream memoryStream(engine->textContext);
	TextStream *input = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	int specialStandbyIndex = 0;
	bool finished = false;

	owner = character;
	entity = engine->world.scene->findEntity(entityName);
	if (!entity) {
		return debugLog->logError("Can't find Entity %s for character %s in animset %s", entityName, character->name, name);
	}

	entity->playAnim(0, 0);
	character->entity = entity;
	Common::strlcpy(prefix, NamedNode::namePrefix(entity->getName()), sizeof(prefix));
	animRecords = entity->buildAnimTable(nullptr, nullptr, 0);

	if (!animEventLists) {
		animCount = entity->getAnimCount();
		animEventLists = new NamedList[animCount];
	}

	int pickHigh = entity->findAnimIndex("pickup");
	int pickMid = entity->findAnimIndex("pickmd");
	int pickLow = entity->findAnimIndex("pickdw");

	slots[kSlotTakeHigh].animIndex[0] = pickHigh < 0 ? 0 : pickHigh;
	slots[kSlotTakeMid].animIndex[0] = pickMid < 0 ? 0 : pickMid;
	slots[kSlotTakeLow].animIndex[0] = pickLow < 0 ? 0 : pickLow;
	takeLowFrame = kDefaultTakeFrame;
	takeMidFrame = kDefaultTakeFrame;
	takeHighFrame = kDefaultTakeFrame;
	character->lastParsedAnimSet = this;

	if (fromMemory) {
		input->openMemory(static_cast<const char *>(stream), -1);
	} else {
		input = static_cast<TextStream *>(stream);
	}

	while (!finished && input->getToken(token) >= 0) {
		engine->progressCounter += 3;

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;

			continue;
		}

		if (scumm_stricmp(token, "{") == 0) {
			continue;
		}

		bool handled = false;

		for (uint i = 0; i < ARRAYSIZE(kSlotKeywords) && !handled; ++i) {
			if (scumm_stricmp(token, kSlotKeywords[i].keyword) == 0) {
				handled = true;

				if (!assignAnimation(this, input, character, kSlotKeywords[i].slot, kSlotKeywords[i].sequence, kSlotKeywords[i].errorFormat)) {
					return 0;
				}
			}
		}

		for (uint i = 0; i < ARRAYSIZE(kPairKeywords) && !handled; ++i) {
			if (scumm_stricmp(token, kPairKeywords[i].keyword) == 0) {
				handled = true;

				if (!assignAnimation(this, input, character, kPairKeywords[i].firstSlot, false, kPairKeywords[i].firstFormat)) {
					return 0;
				}

				if (!assignAnimation(this, input, character, kPairKeywords[i].secondSlot, false, kPairKeywords[i].secondFormat)) {
					return 0;
				}
			}
		}

		for (uint i = 0; i < ARRAYSIZE(kAttackKeywords) && !handled; ++i) {
			if (scumm_stricmp(token, kAttackKeywords[i].keyword) == 0) {
				handled = true;

				int slot = kAttackKeywords[i].slot;

				if (slots[slot].count >= kMaxAttackSlotAnims) {
					return debugLog->logError(kAttackKeywords[i].limitFormat, kMaxAttackSlotAnims, token, character->name);
				}

				if (!readNextToken(input, value)) {
					return 0;
				}

				int found = entity->findAnimIndex(value);

				slots[slot].animIndex[slots[slot].count] = found;
				if (found < 0) {
					return debugLog->logError(kAttackKeywords[i].errorFormat, value, character->name, name);
				}

				if (input->getToken(1, value) > 0) {
					slots[slot].frameThreshold[slots[slot].count] = atoi(value);

					if (slot == kSlotAttackUp && input->getToken(1, value) > 0 && scumm_stricmp(value, "{") == 0) {
						delete[] slots[slot].byteList;
						slots[slot].byteList = new char[kAttackByteListSize];
						slots[slot].byteListLen = 0;

						while (input->getToken(1, value) > 0 && scumm_stricmp(value, "}") != 0) {
							if (slots[slot].byteListLen >= kAttackByteListSize) {
								warning("AnimSet::parse(): more than %d attack frame numbers in animset %s", kAttackByteListSize, name);
							} else {
								slots[slot].byteList[(int)slots[slot].byteListLen++] = (char)atoi(value);
							}
						}
					}
				}

				++slots[slot].count;
			}
		}

		if (handled) {
			continue;
		}

		if (scumm_stricmp(token, "step_events") == 0) {
			if (!stepEvents.parse(entity, input)) {
				return debugLog->logError("Events errati per character %s in animset %s", character->name, name);
			}
		} else if (scumm_stricmp(token, "special_standby:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			int found = entity->findAnimIndex(value);

			slots[kSlotSpecialStandby + specialStandbyIndex].animIndex[0] = found;
			if (found < 0) {
				return debugLog->logError("Cant enum anim %s for character %s in animset", value, character->name);
			}

			if (++specialStandbyIndex >= kSpecialStandbyCount) {
				specialStandbyIndex = 0;
			}
		} else if (scumm_stricmp(token, "Attack:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			int slot = kSlotAttackList + attackCount;
			int found = entity->findAnimIndex(value);

			if (slot < kSlotCount) {
				slots[slot].animIndex[0] = found;
			} else {
				warning("AnimSet::parse(): attack animation %d of animset %s does not fit in the slot table", (int)attackCount, name);
			}

			if (found < 0) {
				return debugLog->logError("Cant enum anim %s for character %s in animset at attack field definition", value, character->name);
			}

			if (++attackCount >= kMaxAttackAnims) {
				return debugLog->logError("Cant assign more than %d attack anims for character %s in animset at attack field definition", kMaxAttackAnims, character->name);
			}
		} else if (scumm_stricmp(token, "take_low:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			slots[kSlotTakeLow].animIndex[0] = entity->findAnimIndex(value);
			input->readInt(&takeLowFrame, 0);
		} else if (scumm_stricmp(token, "take_mid:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			slots[kSlotTakeMid].animIndex[0] = entity->findAnimIndex(value);
			input->readInt(&takeMidFrame, 0);
		} else if (scumm_stricmp(token, "take_high:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			slots[kSlotTakeHigh].animIndex[0] = entity->findAnimIndex(value);
			input->readInt(&takeHighFrame, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Stop:") == 0) {
			input->readFloat(&turnSpeedStop, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Walk:") == 0) {
			input->readFloat(&turnSpeedWalk, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Run:") == 0) {
			input->readFloat(&turnSpeedRun, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Back:") == 0) {
			input->readFloat(&turnSpeedBack, 0);
		} else if (scumm_stricmp(token, "lookat:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			copyBounded(lookAtName, sizeof(lookAtName), value, "look at name");

			if (!readNextToken(input, value)) {
				return 0;
			}

			lookAt = entity->createLookAt(1, lookAtName, value, 0);
			if (!lookAt) {
				return debugLog->logError("Error creating SubAnim LookAt of %s", name);
			}
		} else if (scumm_stricmp(token, "HideSubObject:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			copyBounded(hideSubObject, sizeof(hideSubObject), value, "hidden sub object name");
		} else if (scumm_stricmp(token, "UnHideSubObject:") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			copyBounded(unhideSubObject, sizeof(unhideSubObject), value, "shown sub object name");
		} else if (scumm_stricmp(token, "Anim") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			bool isDefault = false;
			int animIndex = 0;

			if (scumm_stricmp("Default", value) == 0) {
				isDefault = true;
			} else {
				animIndex = entity->findAnimIndex(value);
				if (animIndex < 0) {
					return debugLog->logError("Cant enum anim %s for character %s in animset %s", value, character->name, name);
				}
			}

			while (true) {
				if (input->getToken(value) < 0) {
					warning("AnimSet::parse(): animset %s ends inside an Anim block", name);
					debugLog->logError("Error in animset: %s", name);

					return 0;
				}

				if (scumm_stricmp(value, "}") == 0) {
					break;
				}

				if (scumm_stricmp(value, "{") != 0) {
					SensorEvent *event = new SensorEvent(value);

					if (!event->parse(value, owner, this, input, 0)) {
						delete event;

						return debugLog->logError("Error reading SensorEvent %s for character %s in animset %s", value, character->name, name);
					}

					if (isDefault) {
						defaultEvents.append(event, nullptr);
					} else {
						animEventLists[animIndex].append(event, nullptr);
					}
				}
			}
		} else if (scumm_stricmp(token, "SensorDef") == 0) {
			if (!readNextToken(input, value)) {
				return 0;
			}

			SensorDef *definition = static_cast<SensorDef *>(sensorDefs.find(value));

			if (!definition) {
				definition = new SensorDef(value);
				sensorDefs.append(definition, nullptr);
			}

			if (!definition->parse(value, owner, this, input, 0)) {
				return debugLog->logError("Error reading SensorDef %s for character %s in animset %s", value, character->name, name);
			}
		} else if (scumm_stricmp(token, "Die:") == 0) {
			dieCode.clear();
			if (!dieCode.compile(input, &engine->world, character, "end", 4)) {
				return debugLog->logError("Error compiling die code of character %s in animset %s", character->name, name);
			}
		} else if (scumm_stricmp(token, "Handicap:") == 0) {
			input->readInt(&handicapAllowed, 0);
			input->readInt(&handicapWindow, 0);
		}
	}

	return 1;
}

int LookAt::solveHeadRotation(Vec3 toTarget, Vec3 forward, Matrix3 *result) {
	Vec3 axis;
	Matrix3 rotation;
	double inverse = inverseLength((double)toTarget.z * toTarget.z + (double)toTarget.x * toTarget.x);

	toTarget.y = 0.0f;
	toTarget.x = (float)(toTarget.x * inverse);
	toTarget.z = (float)(toTarget.z * inverse);

	inverse = inverseLength((double)forward.z * forward.z + (double)forward.x * forward.x);
	forward.x = (float)(forward.x * inverse);
	forward.y = 0.0f;
	forward.z = (float)(forward.z * inverse);

	forward.cross(&axis, &toTarget);

	double axisInverse = axis.length();

	if (axisInverse != 0.0) {
		axisInverse = 1.0 / axisInverse;
	}

	axis.x = (float)(axis.x * axisInverse);
	axis.y = (float)(axis.y * axisInverse);
	axis.z = (float)(axis.z * axisInverse);

	float yawAngle = (float)-acos(toTarget.dot(&forward));

	rotation.fromAxisAngleRodrigues(axis.x, axis.y, axis.z, yawAngle);

	double yawDegrees = (double)yawAngle * 180.0 * kInversePi;
	double halfRange = (double)fovY * 0.5;

	if (yawDegrees <= -halfRange || yawDegrees >= halfRange) {
		return 0;
	}

	memcpy(result->m, rotation.m, sizeof(rotation.m));

	return 1;
}

void LookAt::updateCallback(E3d::BodyPart *part, int, int) {
	ZeroComicoEngine *engine = g_engine;
	LookAt *look = static_cast<LookAt *>(part->lookAtData);

	if (!look) {
		return;
	}

	Entity *lookEntity = look->entity;
	uint32 lookFlags = look->flags;

	look->posed = 0;
	if ((lookFlags & 1) == 0) {
		return;
	}

	Matrix3 *rootMatrix = reinterpret_cast<Matrix3 *>(lookEntity->firstChild->matrixPointer);
	Vec3 flatPosition(0.0f, 0.0f, 0.0f);
	Vec3 forward;
	Vec3 toTarget;
	Vec3 scratch;
	Matrix3 pose;
	Matrix3 product;

	engine->lookAtDefaultForward.transform(&scratch, rootMatrix);
	forward = scratch;
	flatPosition.x = part->positionPointer[0];
	flatPosition.y = 0.0f;
	flatPosition.z = part->positionPointer[2];

	double inverse = inverseLength((double)forward.z * forward.z + (double)forward.y * forward.y + (double)forward.x * forward.x);

	forward.x = (float)(forward.x * inverse);
	forward.y = (float)(forward.y * inverse);
	forward.z = (float)(forward.z * inverse);

	look->target.subtract(&scratch, &flatPosition);
	toTarget = scratch;

	inverse = inverseLength((double)toTarget.z * toTarget.z + (double)toTarget.y * toTarget.y + (double)toTarget.x * toTarget.x);
	toTarget.x = (float)(toTarget.x * inverse);
	toTarget.y = (float)(toTarget.y * inverse);
	toTarget.z = (float)(toTarget.z * inverse);

	float speed = look->blendSpeed;

	if (look->solveHeadRotation(toTarget, forward, &pose)) {
		look->lastDirection = toTarget;
		memcpy(look->lastMatrix.m, pose.m, sizeof(pose.m));

		if (look->settled == 0 && look->blend < 0.0f) {
			look->blend = (float)(1.0 - speed);
		}

		if (look->blend >= 0.0f) {
			double weight = look->blend;

			toTarget.x = (float)((1.0 - weight) * toTarget.x + forward.x * weight);
			toTarget.y = (float)((1.0 - weight) * toTarget.y + forward.y * weight);
			toTarget.z = (float)((1.0 - weight) * toTarget.z + forward.z * weight);
			look->solveHeadRotation(toTarget, forward, &pose);
			look->blend = (float)((double)look->blend - speed);

			if (look->blend < 0.0f) {
				look->settled = 1;
				look->blend = -1.0f;
			}
		}

		if (pose.m[0] == 0.0f || pose.m[4] == 0.0f || pose.m[8] == 0.0f) {
			pose.setIdentity();
		}

		pose.multiplyTo(&product, rootMatrix);
		memcpy(rootMatrix->m, product.m, sizeof(product.m));
		look->posed |= 1;

		return;
	}

	if (look->settled != 0 && look->blend < 0.0f) {
		look->blend = (float)(1.0 - speed);
	}

	if (look->blend >= 0.0f) {
		double weight = look->blend;

		toTarget.x = (float)((1.0 - weight) * forward.x + weight * look->lastDirection.x);
		toTarget.y = (float)((1.0 - weight) * forward.y + weight * look->lastDirection.y);
		toTarget.z = (float)((1.0 - weight) * forward.z + weight * look->lastDirection.z);

		if (!look->solveHeadRotation(toTarget, forward, &pose)) {
			memcpy(pose.m, look->lastMatrix.m, sizeof(pose.m));
		}

		look->blend = (float)((double)look->blend - speed);

		if (look->blend < 0.0f) {
			look->posed &= ~1;
			look->settled = 0;
			look->blend = -1.0f;

			return;
		}

		if (pose.m[0] == 0.0f || pose.m[4] == 0.0f || pose.m[8] == 0.0f) {
			pose.setIdentity();
		}

		pose.multiplyTo(&product, rootMatrix);
		memcpy(rootMatrix->m, product.m, sizeof(product.m));
	}

	look->posed &= ~1;
}

int LookAt::getStatePtr(LookAt *lookAt) {
	return lookAt->posed;
}

uint32 *LookAt::setFlag(uint32 *flagsPointer, int mask, int set) {
	if (set) {
		*flagsPointer |= mask;
	} else {
		*flagsPointer &= ~mask;
	}

	return flagsPointer;
}

int LookAt::setTarget(LookAt *lookAt, Vec3 *point, int, int) {
	if (lookAt && (lookAt->flags & 1) != 0) {
		lookAt->target = *point;
		lookAt->target.y = 0.0f;
	}

	return 0;
}

} // End of namespace ZeroComico
