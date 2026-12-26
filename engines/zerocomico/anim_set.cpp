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

static const double kInversePi = 0.3183098861837907;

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

static const SlotKeyword kSlotKeywords[] = {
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

static const PairKeyword kPairKeywords[] = {
	{ "standby:", kSlotStandby, "Cant enum standby anim %s for character %s in animset %s", kSlotStandbyAfterRun, "Cant enum standby after run anim %s for character %s in animset %s" },
	{ "Blend:", kSlotBlendStart, "Cant enum blend start anim %s for character %s in animset %s", kSlotBlendEnd, "Cant enum blend end anim %s for character %s in animset %s" },
	{ "turn:", kSlotTurnLeft, "Cant enum turn left anim %s for character %s in animset %s", kSlotTurnRight, "Cant enum turn right anim %s for character %s in animset %s" },
	{ "Strafe:", kSlotStrafeLeft, "Cant enum turn anim %s for character %s in animset %s", kSlotStrafeRight, "Cant enum anim %s for character %s in animset %s" },
	{ "AdditionalStrafe:", kSlotAdditionalStrafeLeft, "Cant enum turn anim %s for character %s in animset %s", kSlotAdditionalStrafeRight, "Cant enum anim %s for character %s in animset %s" }
};

static const AttackKeyword kAttackKeywords[] = {
	{ "Attack_Up:", kSlotAttackUp, "Can't set over than %d anims for attack up in animset %s in character %s", "Cant enum attack up anim %s for character %s in animset %s" },
	{ "Attack_Mid:", kSlotAttackMid, "Can't set over than %d anims for attack mid in animset %s in character %s", "Cant enum attack mid anim %s for character %s in animset %s" },
	{ "Attack_Down:", kSlotAttackDown, "Can't set over than %d anims for attack down in animset %s in character %s", "Cant enum attack down anim %s for character %s in animset %s" },
	{ "Attack_Parata:", kSlotAttackParry, "Can't set over than %d anims for attack parata in animset %s in character %s", "Cant enum parata anim %s for character %s in animset %s" }
};

static bool readNextToken(ZeroComicoEngine *engine, TextStream *input, char *buffer) {
	int32 result = input->getToken(buffer);

	if (result < 0) {
		engine->_debugLog->logError("Errore nel parsing %d", DebugLog::parseErrorCode(result));

		return false;
	}

	return true;
}

static bool assignAnimation(AnimSet *set, TextStream *input, Character *character, int slot, bool sequence, const char *errorFormat) {
	char value[TextStream::kTokenBufferSize];

	if (!readNextToken(set->_engine, input, value)) {
		return false;
	}

	int found;

	if (sequence) {
		found = set->_entity->findSequenceIndex(value);
	} else {
		found = set->_entity->findAnimIndex(value);
	}

	set->_slots[slot]._animIndex[0] = found;

	if (found < 0) {
		set->_engine->_debugLog->logError(errorFormat, value, character->_name, set->_name);

		return false;
	}

	return true;
}

static float inverseLength(float lengthSquared) {
	if (lengthSquared == 0.0f) {
		return 0.0f;
	}

	float length = sqrtf(lengthSquared);

	if (length != 0.0f) {
		length = 1.0f / length;
	}

	return length;
}

StepEventTable::StepEventTable(ZeroComicoEngine *engine) : _engine(engine), _entity(nullptr), _animCount(0), _currentAnim(0), _animRecords(nullptr), _eventFrames(nullptr), _eventSamples(nullptr), _tick(0), _eventIndex(0) {
}

StepEventTable::~StepEventTable() {
	for (int i = 0; i < _animCount; ++i) {
		delete[] _eventFrames[i];
		delete[] _eventSamples[i];
	}

	delete[] _eventFrames;
	delete[] _eventSamples;
}

int StepEventTable::parse(Entity *owner, TextStream *stream) {
	DebugLog *debugLog = _engine->_debugLog;
	char token[TextStream::kTokenBufferSize];
	char animName[256];
	char eventText[TextStream::kTokenBufferSize];
	int32 frame = 0;
	int32 sample = 0;
	bool finished = false;

	_entity = owner;

	if (!_animRecords) {
		_animRecords = _entity->buildAnimTable(nullptr, nullptr, 0);
		_animCount = 0;

		while (_animRecords[_animCount].animation) {
			++_animCount;
		}

		_eventFrames = new int *[_animCount];
		_eventSamples = new int *[_animCount];
		memset(_eventFrames, 0, _animCount * sizeof(int *));
		memset(_eventSamples, 0, _animCount * sizeof(int *));

		for (int i = 0; i < _animCount; ++i) {
			_eventFrames[i] = new int[kMaxEvents];
			_eventSamples[i] = new int[kMaxEvents];

			for (int j = 0; j < kMaxEvents; ++j) {
				_eventFrames[i][j] = -1;
				_eventSamples[i][j] = -1;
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

			int animIndex = _entity->findAnimIndex(animName);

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

					_eventFrames[animIndex][pairCount] = frame;
					_eventSamples[animIndex][pairCount++] = sample;
				}
			}

			_eventFrames[animIndex][pairCount] = _animRecords[animIndex].frameCount;
			_eventSamples[animIndex][pairCount] = -1;
		}
	}

	stream->setFlags(stream->getFlags() | kTextMacros);

	return 1;
}

int StepEventTable::seek(int animIndex, int newTick) {
	_currentAnim = animIndex;
	_tick = newTick;
	_eventIndex = 0;

	if (_eventFrames) {
		if (_currentAnim < 0 || _currentAnim >= _animCount) {
			warning("StepEventTable::seek(): animation %d is out of range", _currentAnim);

			return 1;
		}

		while (_eventIndex < kMaxEvents && _eventFrames[_currentAnim][_eventIndex] < newTick && _eventFrames[_currentAnim][_eventIndex] != -1) {
			++_eventIndex;
		}
	}

	return 1;
}

int StepEventTable::nextSample(int *frame) {
	int result;

	*frame = 0;

	if (!_eventFrames) {
		return -1;
	}

	if (_currentAnim < 0 || _currentAnim >= _animCount || _eventIndex >= kMaxEvents) {
		warning("StepEventTable::nextSample(): animation %d or event %d is out of range", _currentAnim, _eventIndex);

		return -1;
	}

	if (_eventFrames[_currentAnim][_eventIndex] == -1) {
		result = -2;
	} else if (_eventFrames[_currentAnim][_eventIndex] == _tick) {
		result = _eventSamples[_currentAnim][_eventIndex];

		if (result == -1) {
			result = -2;
		}

		++_eventIndex;
	} else {
		result = -1;
	}

	++_tick;

	return result;
}

SensorBinding::SensorBinding(Character *owner, SensorDef *definition) : _character(owner), _sensorDef(definition) {
}

SensorDef::SensorDef(ZeroComicoEngine *engine, const char *sensorName) : _engine(engine), _film(nullptr), _power(0.0f), _type(0), _zoneMask(0), _continues(0), _state(0), _flags(1) {
	Common::strlcpy(_name, sensorName, sizeof(_name));
}

SensorDef::~SensorDef() {
}

void SensorDef::freeSensorSet() {
	if (_film) {
		delete static_cast<SensorBinding *>(_film->_userData);
		delete _film;
	}
}

int SensorDef::parse(const char *sensorName, Character *character, AnimSet *animSet, void *stream, int fromMemory) {
	DebugLog *debugLog = _engine->_debugLog;
	TextStream memoryStream(_engine->_textContext);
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
					_type = kSensorTypeAttack;
				} else if (scumm_stricmp(value, "Hitted") == 0) {
					_type = kSensorTypeHit;
				} else if (scumm_stricmp(value, "Block") == 0) {
					_type = kSensorTypeBlock;
				} else {
					return debugLog->logError("Type not recognized in sensordef for sensor %s", sensorName);
				}
			}
		} else if (scumm_stricmp(token, "Zone:") == 0) {
			if (input->getToken(1, value) > 0) {
				if (scumm_stricmp(value, "Up") == 0) {
					_zoneMask |= kSensorZoneUp;
				} else if (scumm_stricmp(value, "Mid") == 0) {
					_zoneMask |= kSensorZoneMid;
				} else if (scumm_stricmp(value, "Down") == 0) {
					_zoneMask |= kSensorZoneDown;
				} else {
					return debugLog->logError("Zone not recognized in sensordef for sensor %s", sensorName);
				}
			}
		} else if (scumm_stricmp(token, "Continue") == 0) {
			_continues = 1;
		} else if (scumm_stricmp(token, "NotContinue") == 0) {
			_continues = 0;
		} else if (scumm_stricmp(token, "Power:") == 0) {
			if (input->getToken(1, value) > 0) {
				_power = (float)atof(value);
			}
		} else if (scumm_stricmp(token, "In:") == 0) {
			_inCode.clear();

			if (!_inCode.compile(input, &_engine->_world, character, "end", 4)) {
				return debugLog->logError("Error Compiling Incode for sensordef %s", _name);
			}
		} else if (scumm_stricmp(token, "Run:") == 0) {
			_runCode.clear();

			if (!_runCode.compile(input, &_engine->_world, character, "end", 4)) {
				return debugLog->logError("Error Compiling Runcode for sensordef %s", _name);
			}
		} else if (scumm_stricmp(token, "Out:") == 0) {
			_outCode.clear();

			if (!_outCode.compile(input, &_engine->_world, character, "end", 4)) {
				return debugLog->logError("Error Compiling Outcode for sensordef %s", _name);
			}
		} else if (scumm_stricmp(token, "SensorSet:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			Common::String setName;

			if (strcmp(NamedNode::namePrefix(value), animSet->_prefix) == 0) {
				setName = value;
			} else {
				setName = Common::String::format("%s%s", animSet->_prefix, value);
			}

			_film = animSet->_entity->findFilm(setName.c_str());

			if (!_film) {
				SensorBinding *binding = new SensorBinding(character, this);

				_film = animSet->_entity->attachFilm(setName.c_str(), Sensor::onHit, binding);

				if (!_film) {
					return debugLog->logError("Can't enumerate sensorset %s", setName.c_str());
				}
			}
		}
	}

	return 1;
}

SensorEvent::SensorEvent(ZeroComicoEngine *engine, const char *eventName) : _engine(engine), _sensorDef(nullptr), _frame(0), _enabled(0) {
	Common::strlcpy(_name, eventName, sizeof(_name));
}

int SensorEvent::parse(const char *eventName, AnimSet *animSet, void *stream, int fromMemory) {
	DebugLog *debugLog = _engine->_debugLog;
	TextStream memoryStream(_engine->_textContext);
	TextStream *input = &memoryStream;
	char value[TextStream::kTokenBufferSize];

	_sensorDef = static_cast<SensorDef *>(animSet->_sensorDefs.find(eventName));
	if (!_sensorDef) {
		return debugLog->logError("Can't find sensordef %s", eventName);
	}

	if (fromMemory) {
		input->openMemory(static_cast<const char *>(stream), -1);
	} else {
		input = static_cast<TextStream *>(stream);
	}

	input->readInt(&_frame, 0);

	if (!readNextToken(_engine, input, value)) {
		return 0;
	}

	if (scumm_stricmp(value, "On") == 0) {
		_enabled = 1;
	} else if (scumm_stricmp(value, "Off") == 0) {
		_enabled = 0;
	} else {
		return debugLog->logError("Event not recognized in sensordef for sensor %s", eventName);
	}

	return 1;
}

void Sensor::onHit(Entity *attacker, void *userData, Entity *target, void *targetUserData, int event) {
	SensorBinding *binding = static_cast<SensorBinding *>(userData);
	SensorBinding *targetBinding = static_cast<SensorBinding *>(targetUserData);
	SensorDef *sensorDef = binding->_sensorDef;
	ZeroComicoEngine *engine = sensorDef->_engine;
	Character *character = binding->_character;
	Character *mainCharacter = engine->_world._mainCharacter;
	SensorDef *targetSensorDef = nullptr;

	if (targetBinding) {
		Vec3 attackerForward;
		Vec3 targetForward;
		Vec3 attackerDirection;
		Vec3 targetDirection;

		targetSensorDef = targetBinding->_sensorDef;
		attacker->getForwardVector(&attackerForward);
		target->getForwardVector(&targetForward);
		Vec3::normalize(&attackerDirection, &attackerForward);
		Vec3::normalize(&targetDirection, &targetForward);

		character->_sensorAngle = (float)acos((double)Vec3::dot(&attackerDirection, &targetDirection));
		character->_lastAttacker = targetBinding->_character;

		Character *hitter = targetBinding->_character;

		if (hitter && (hitter->_state == kStateDead || (hitter->_flags & kCharacterAlive) == 0)) {
			return;
		}
	} else {
		warning("Sensor::onHit(): no sensor binding for the hit target");

		return;
	}

	if (character->_state == kStateHit || character->_state == kStateDead || event == kEventOther) {
		return;
	}

	if (sensorDef->_type != kSensorTypeHit || targetSensorDef->_type == kSensorTypeHit) {
		return;
	}

	if (character != mainCharacter && character->_lastAttacker != mainCharacter) {
		return;
	}

	if (character->_sensorState != -1) {
		return;
	}

	if (event == kEventAttack) {
		if (character->_state != kStateBlendStart && character->_state != kStateBlendEnd && character->_state != kStateHit) {
			if (character->_lastTargetSensor != targetSensorDef || character->_lastHitSensor != sensorDef) {
				if (character->_lastAttacker != mainCharacter) {
					targetSensorDef->_flags &= ~1;
				}

				sensorDef->_state |= 2;
				sensorDef->_state &= ~4;
				sensorDef->_state &= ~8;
				character->_lastTargetSensor = targetSensorDef;
				character->_lastHitSensor = sensorDef;

				if (character->_energy >= 0.0f && sensorDef->_inCode._first) {
					ScriptInstruction instruction;

					instruction._next = sensorDef->_inCode._first;
					engine->_scriptEngine->forkThread(&instruction, engine->_scriptEngine->_triggerThreads, sensorDef->_inCode._last);
				}

				if (character->_energy < 0.0f && character->_animSet->_dieCode._first) {
					ScriptInstruction instruction;

					instruction._next = character->_animSet->_dieCode._first;
					engine->_scriptEngine->forkThread(&instruction, engine->_scriptEngine->_triggerThreads, character->_animSet->_dieCode._last);
				}
			}

			character->_sensorState = character->_state;
		}
	} else if (event == kEventHit) {
		sensorDef->_state |= 4;
		sensorDef->_state &= ~8;
		sensorDef->_state &= ~2;
	}
}

AnimSet::AnimSet(const char *setName) : _engine(g_engine), _entity(nullptr), _animRecords(nullptr), _owner(nullptr), _morphInfo(nullptr), _labialInfo(nullptr), _faceLayer(nullptr), _speechPanel(nullptr), _speechIcon(nullptr), _animCount(0),
	_turnSpeedStop(1.2f), _turnSpeedWalk(1.5f), _turnSpeedRun(2.5f), _turnSpeedBack(1.0f), _stepEvents(_engine), _animEventLists(nullptr), _lookAt(nullptr), _takeLowFrame(0), _takeMidFrame(0), _takeHighFrame(0), _attackCount(0),
	_handicapTick(0), _handicapWindow(420), _handicapAttacks(0), _handicapAllowed(3) {
	Common::strlcpy(_name, setName, sizeof(_name));

	for (int i = 0; i < kSlotCount; ++i) {
		for (int j = 0; j < 2; ++j) {
			_slots[i]._animIndex[j] = -1;
			_slots[i]._frameThreshold[j] = 0;
		}

		_slots[i]._current = 0;
		_slots[i]._count = 0;
		_slots[i]._byteList = nullptr;
		_slots[i]._byteListLen = 0;
		_slots[i]._byteListPos = 0;
	}

	_hideSubObject[0] = 0;
	_unhideSubObject[0] = 0;
	_prefix[0] = 0;
	_lookAtName[0] = 0;
}

AnimSet::~AnimSet() {
	for (int i = 0; i < kSlotCount; ++i) {
		delete[] _slots[i]._byteList;
	}

	if (_animEventLists) {
		for (int j = 0; j < _animCount; ++j) {
			NamedNode *following;

			for (NamedNode *node = _animEventLists[j]._first; node; node = following) {
				following = node->_next;
				delete static_cast<SensorEvent *>(node);
			}

			_animEventLists[j].clear();
		}

		delete[] _animEventLists;
		_animEventLists = nullptr;
	}

	NamedNode *nextNode;

	for (NamedNode *node = _sensorDefs._first; node; node = nextNode) {
		SensorDef *definition = static_cast<SensorDef *>(node);

		nextNode = node->_next;
		definition->freeSensorSet();
		delete definition;
	}

	_sensorDefs.clear();

	for (NamedNode *node = _defaultEvents._first; node; node = nextNode) {
		nextNode = node->_next;
		delete static_cast<SensorEvent *>(node);
	}

	_defaultEvents.clear();
}

int AnimSet::parse(const char *entityName, Character *character, void *stream, int fromMemory) {
	DebugLog *debugLog = _engine->_debugLog;
	TextStream memoryStream(_engine->_textContext);
	TextStream *input = &memoryStream;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	int specialStandbyIndex = 0;
	bool finished = false;

	_owner = character;
	_entity = _engine->_world._scene->findEntity(entityName);
	if (!_entity) {
		return debugLog->logError("Can't find Entity %s for character %s in animset %s", entityName, character->_name, _name);
	}

	_entity->playAnim(0, 0);
	character->_entity = _entity;
	Common::strlcpy(_prefix, NamedNode::namePrefix(_entity->getName()), sizeof(_prefix));
	_animRecords = _entity->buildAnimTable(nullptr, nullptr, 0);

	if (!_animEventLists) {
		_animCount = _entity->getAnimCount();
		_animEventLists = new NamedList[_animCount];
	}

	int pickHigh = _entity->findAnimIndex("pickup");
	int pickMid = _entity->findAnimIndex("pickmd");
	int pickLow = _entity->findAnimIndex("pickdw");

	_slots[kSlotTakeHigh]._animIndex[0] = pickHigh < 0 ? 0 : pickHigh;
	_slots[kSlotTakeMid]._animIndex[0] = pickMid < 0 ? 0 : pickMid;
	_slots[kSlotTakeLow]._animIndex[0] = pickLow < 0 ? 0 : pickLow;
	_takeLowFrame = kDefaultTakeFrame;
	_takeMidFrame = kDefaultTakeFrame;
	_takeHighFrame = kDefaultTakeFrame;
	character->_lastParsedAnimSet = this;

	if (fromMemory) {
		input->openMemory(static_cast<const char *>(stream), -1);
	} else {
		input = static_cast<TextStream *>(stream);
	}

	while (!finished && input->getToken(token) >= 0) {
		_engine->_progressCounter += 3;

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

				if (_slots[slot]._count >= kMaxAttackSlotAnims) {
					return debugLog->logError(kAttackKeywords[i].limitFormat, kMaxAttackSlotAnims, token, character->_name);
				}

				if (!readNextToken(_engine, input, value)) {
					return 0;
				}

				int found = _entity->findAnimIndex(value);

				_slots[slot]._animIndex[_slots[slot]._count] = found;
				if (found < 0) {
					return debugLog->logError(kAttackKeywords[i].errorFormat, value, character->_name, _name);
				}

				if (input->getToken(1, value) > 0) {
					_slots[slot]._frameThreshold[_slots[slot]._count] = atoi(value);

					if (slot == kSlotAttackUp && input->getToken(1, value) > 0 && scumm_stricmp(value, "{") == 0) {
						delete[] _slots[slot]._byteList;
						_slots[slot]._byteList = new char[kAttackByteListSize];
						_slots[slot]._byteListLen = 0;

						while (input->getToken(1, value) > 0 && scumm_stricmp(value, "}") != 0) {
							if (_slots[slot]._byteListLen >= kAttackByteListSize) {
								warning("AnimSet::parse(): more than %d attack frame numbers in animset %s", kAttackByteListSize, _name);
							} else {
								_slots[slot]._byteList[(int)_slots[slot]._byteListLen++] = (char)atoi(value);
							}
						}
					}
				}

				++_slots[slot]._count;
			}
		}

		if (handled) {
			continue;
		}

		if (scumm_stricmp(token, "step_events") == 0) {
			if (!_stepEvents.parse(_entity, input)) {
				return debugLog->logError("Events errati per character %s in animset %s", character->_name, _name);
			}
		} else if (scumm_stricmp(token, "special_standby:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			int found = _entity->findAnimIndex(value);

			_slots[kSlotSpecialStandby + specialStandbyIndex]._animIndex[0] = found;
			if (found < 0) {
				return debugLog->logError("Cant enum anim %s for character %s in animset", value, character->_name);
			}

			if (++specialStandbyIndex >= kSpecialStandbyCount) {
				specialStandbyIndex = 0;
			}
		} else if (scumm_stricmp(token, "Attack:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			int slot = kSlotAttackList + _attackCount;
			int found = _entity->findAnimIndex(value);

			if (slot < kSlotCount) {
				_slots[slot]._animIndex[0] = found;
			} else {
				warning("AnimSet::parse(): attack animation %d of animset %s does not fit in the slot table", (int)_attackCount, _name);
			}

			if (found < 0) {
				return debugLog->logError("Cant enum anim %s for character %s in animset at attack field definition", value, character->_name);
			}

			if (++_attackCount >= kMaxAttackAnims) {
				return debugLog->logError("Cant assign more than %d attack anims for character %s in animset at attack field definition", kMaxAttackAnims, character->_name);
			}
		} else if (scumm_stricmp(token, "take_low:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			_slots[kSlotTakeLow]._animIndex[0] = _entity->findAnimIndex(value);
			input->readInt(&_takeLowFrame, 0);
		} else if (scumm_stricmp(token, "take_mid:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			_slots[kSlotTakeMid]._animIndex[0] = _entity->findAnimIndex(value);
			input->readInt(&_takeMidFrame, 0);
		} else if (scumm_stricmp(token, "take_high:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			_slots[kSlotTakeHigh]._animIndex[0] = _entity->findAnimIndex(value);
			input->readInt(&_takeHighFrame, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Stop:") == 0) {
			input->readFloat(&_turnSpeedStop, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Walk:") == 0) {
			input->readFloat(&_turnSpeedWalk, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Run:") == 0) {
			input->readFloat(&_turnSpeedRun, 0);
		} else if (scumm_stricmp(token, "TurnSpeed_Back:") == 0) {
			input->readFloat(&_turnSpeedBack, 0);
		} else if (scumm_stricmp(token, "lookat:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			DebugLog::copyBounded(_lookAtName, sizeof(_lookAtName), value, "AnimSet::parse(): look at name");

			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			_lookAt = _entity->createLookAt(1, _lookAtName, value);
			if (!_lookAt) {
				return debugLog->logError("Error creating SubAnim LookAt of %s", _name);
			}
		} else if (scumm_stricmp(token, "HideSubObject:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			DebugLog::copyBounded(_hideSubObject, sizeof(_hideSubObject), value, "AnimSet::parse(): hidden sub object name");
		} else if (scumm_stricmp(token, "UnHideSubObject:") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			DebugLog::copyBounded(_unhideSubObject, sizeof(_unhideSubObject), value, "AnimSet::parse(): shown sub object name");
		} else if (scumm_stricmp(token, "Anim") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			bool isDefault = false;
			int animIndex = 0;

			if (scumm_stricmp("Default", value) == 0) {
				isDefault = true;
			} else {
				animIndex = _entity->findAnimIndex(value);
				if (animIndex < 0) {
					return debugLog->logError("Cant enum anim %s for character %s in animset %s", value, character->_name, _name);
				}
			}

			while (true) {
				if (input->getToken(value) < 0) {
					warning("AnimSet::parse(): animset %s ends inside an Anim block", _name);
					debugLog->logError("Error in animset: %s", _name);

					return 0;
				}

				if (scumm_stricmp(value, "}") == 0) {
					break;
				}

				if (scumm_stricmp(value, "{") != 0) {
					SensorEvent *event = new SensorEvent(_engine, value);

					if (!event->parse(value, this, input, 0)) {
						delete event;

						return debugLog->logError("Error reading SensorEvent %s for character %s in animset %s", value, character->_name, _name);
					}

					if (isDefault) {
						_defaultEvents.append(event, nullptr);
					} else {
						_animEventLists[animIndex].append(event, nullptr);
					}
				}
			}
		} else if (scumm_stricmp(token, "SensorDef") == 0) {
			if (!readNextToken(_engine, input, value)) {
				return 0;
			}

			SensorDef *definition = static_cast<SensorDef *>(_sensorDefs.find(value));

			if (!definition) {
				definition = new SensorDef(_engine, value);
				_sensorDefs.append(definition, nullptr);
			}

			if (!definition->parse(value, _owner, this, input, 0)) {
				return debugLog->logError("Error reading SensorDef %s for character %s in animset %s", value, character->_name, _name);
			}
		} else if (scumm_stricmp(token, "Die:") == 0) {
			_dieCode.clear();
			if (!_dieCode.compile(input, &_engine->_world, character, "end", 4)) {
				return debugLog->logError("Error compiling die code of character %s in animset %s", character->_name, _name);
			}
		} else if (scumm_stricmp(token, "Handicap:") == 0) {
			input->readInt(&_handicapAllowed, 0);
			input->readInt(&_handicapWindow, 0);
		}
	}

	return 1;
}

int LookAt::solveHeadRotation(Vec3 toTarget, Vec3 forward, Matrix3 *result) {
	Vec3 axis;
	Matrix3 rotation;
	float inverse = inverseLength(toTarget._z * toTarget._z + toTarget._x * toTarget._x);

	toTarget._y = 0.0f;
	toTarget._x = toTarget._x * inverse;
	toTarget._z = toTarget._z * inverse;

	inverse = inverseLength(forward._z * forward._z + forward._x * forward._x);
	forward._x = forward._x * inverse;
	forward._y = 0.0f;
	forward._z = forward._z * inverse;

	forward.cross(&axis, &toTarget);

	float axisInverse = (float)axis.length();

	if (axisInverse != 0.0f) {
		axisInverse = 1.0f / axisInverse;
	}

	axis._x = axis._x * axisInverse;
	axis._y = axis._y * axisInverse;
	axis._z = axis._z * axisInverse;

	float yawAngle = (float)-acos((double)toTarget.dot(&forward));

	rotation.fromAxisAngleRodrigues(axis._x, axis._y, axis._z, yawAngle);

	float yawDegrees = (float)((double)(float)((double)yawAngle * 180.0) * kInversePi);
	float halfRange = _fovY * 0.5f;

	if (!(yawDegrees > -halfRange) || !(yawDegrees < halfRange)) {
		return 0;
	}

	memcpy(result->_m, rotation._m, sizeof(rotation._m));

	return 1;
}

void LookAt::updateCallback(E3d::BodyPart *part, int time, int frames) {
	ZeroComicoEngine *engine = g_engine;
	LookAt *look = static_cast<LookAt *>(part->_lookAtData);

	if (!look) {
		return;
	}

	Entity *lookEntity = look->_entity;
	uint32 lookFlags = look->_flags;

	look->_posed = 0;
	if ((lookFlags & 1) == 0) {
		return;
	}

	Matrix3 *rootMatrix = reinterpret_cast<Matrix3 *>(lookEntity->_firstChild->_matrixPointer);
	Matrix3 *partMatrix = reinterpret_cast<Matrix3 *>(part->_matrixPointer);
	Vec3 flatPosition(0.0f, 0.0f, 0.0f);
	Vec3 forward;
	Vec3 toTarget;
	Vec3 scratch;
	Matrix3 pose;
	Matrix3 product;

	engine->_lookAtDefaultForward.transform(&scratch, rootMatrix);
	forward = scratch;
	flatPosition._x = part->_positionPointer[0];
	flatPosition._y = 0.0f;
	flatPosition._z = part->_positionPointer[2];

	float inverse = inverseLength(forward._z * forward._z + forward._y * forward._y + forward._x * forward._x);

	forward._x = forward._x * inverse;
	forward._y = forward._y * inverse;
	forward._z = forward._z * inverse;

	look->_target.subtract(&scratch, &flatPosition);
	toTarget = scratch;

	inverse = inverseLength(toTarget._z * toTarget._z + toTarget._y * toTarget._y + toTarget._x * toTarget._x);
	toTarget._x = toTarget._x * inverse;
	toTarget._y = toTarget._y * inverse;
	toTarget._z = toTarget._z * inverse;

	float speed = look->_blendSpeed;

	if (look->solveHeadRotation(toTarget, forward, &pose)) {
		look->_lastDirection = toTarget;
		memcpy(look->_lastMatrix._m, pose._m, sizeof(pose._m));

		if (look->_settled == 0 && look->_blend < 0.0f) {
			look->_blend = 1.0f - speed;
		}

		if (look->_blend >= 0.0f) {
			float weight = look->_blend;

			toTarget._x = (1.0f - weight) * toTarget._x + forward._x * weight;
			toTarget._y = (1.0f - weight) * toTarget._y + forward._y * weight;
			toTarget._z = (1.0f - weight) * toTarget._z + forward._z * weight;
			look->solveHeadRotation(toTarget, forward, &pose);
			look->_blend = look->_blend - speed;

			if (look->_blend < 0.0f) {
				look->_settled = 1;
				look->_blend = -1.0f;
			}
		}

		if (pose._m[0] == 0.0f || pose._m[4] == 0.0f || pose._m[8] == 0.0f) {
			pose.setIdentity();
		}

		pose.multiplyTo(&product, partMatrix);
		memcpy(partMatrix->_m, product._m, sizeof(product._m));
		look->_posed |= 1;

		return;
	}

	if (look->_settled != 0 && look->_blend < 0.0f) {
		look->_blend = 1.0f - speed;
	}

	if (look->_blend >= 0.0f) {
		float weight = look->_blend;

		toTarget._x = (1.0f - weight) * forward._x + weight * look->_lastDirection._x;
		toTarget._y = (1.0f - weight) * forward._y + weight * look->_lastDirection._y;
		toTarget._z = (1.0f - weight) * forward._z + weight * look->_lastDirection._z;

		if (!look->solveHeadRotation(toTarget, forward, &pose)) {
			memcpy(pose._m, look->_lastMatrix._m, sizeof(pose._m));
		}

		look->_blend = look->_blend - speed;

		if (look->_blend < 0.0f) {
			look->_posed &= ~1;
			look->_settled = 0;
			look->_blend = -1.0f;

			return;
		}

		if (pose._m[0] == 0.0f || pose._m[4] == 0.0f || pose._m[8] == 0.0f) {
			pose.setIdentity();
		}

		pose.multiplyTo(&product, partMatrix);
		memcpy(partMatrix->_m, product._m, sizeof(product._m));
	}

	look->_posed &= ~1;
}

int LookAt::getStatePtr(LookAt *lookAt) {
	return lookAt->_posed;
}

uint32 *LookAt::setFlag(uint32 *flagsPointer, int mask, int set) {
	if (set) {
		*flagsPointer |= mask;
	} else {
		*flagsPointer &= ~mask;
	}

	return flagsPointer;
}

int LookAt::setTarget(LookAt *lookAt, Vec3 *point) {
	if (lookAt && (lookAt->_flags & 1) != 0) {
		lookAt->_target = *point;
		lookAt->_target._y = 0.0f;
	}

	return 0;
}

} // End of namespace ZeroComico
