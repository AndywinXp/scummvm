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

#include "zerocomico/anim_set.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/physics.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/savegame.h"
#include "zerocomico/script_engine.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/sfx.h"
#include "zerocomico/video.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

const double kHalfPi = 1.570796326794897;
const double kPi = 3.141592653589793;
const int kStateDie = 64;
const int kStateWait = 31;
const int kStateHit = 63;
const int kStateOperate = 29;
const int kStateWalk = 88;
const int kStateChangeAnimSet = 56;
const int kStateSpecialAction = 30;
const int kTakeKindFirst = 85;
const int kTakeKindLast = 87;
const int kMaxDoorTypes = 4;
const int kEntityKindCamera = 1;
const int kEntityKindLight = 2;
const uint32 kCharacterFlagVisible = 4;
const uint32 kCharacterFlagActive = 2;
const uint32 kCharacterFlagFight = 0x80;
const uint32 kObjectFlagCombined = 0x40;
const int kPathBufferSize = 1024;
const int kLongPathBufferSize = 2048;
const int kTextBufferSize = 256;

ScriptInstruction *ScriptCommands::skipBlock(ScriptInstruction *instr) {
	int depth = 0;

	for (ScriptInstruction *scan = instr->_next; scan; scan = scan->_next) {
		if (scan->_command->_handler == cmdElse && !depth) {
			return scan->_next;
		}

		if ((scan->_command->_blockFlag & 1) != 0) {
			++depth;
		}

		if (scan->_command->_handler == cmdEndif) {
			if (!depth) {
				return scan->_next;
			}

			--depth;
		}
	}

	return nullptr;
}

void ScriptCommands::registerCmdTest() {
	new ScriptCommand("test", nullptr, cmdTest, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTest(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	scriptEngine->_condition = 0;
	scriptEngine->_prevCondition = 0;
	scriptEngine->_conditionMode = 0;
	return instr->_next;
}

void ScriptCommands::combineCondition(ScriptCode *script) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	int result = scriptEngine->_condition;

	if (scriptEngine->_conditionMode == 1) {
		result = scriptEngine->_prevCondition && scriptEngine->_condition;
	} else if (scriptEngine->_conditionMode == 2) {
		result = scriptEngine->_prevCondition || scriptEngine->_condition;
	}

	scriptEngine->_condition = result;
}

void ScriptCommands::registerCmdTestEq() {
	new ScriptCommand("t=", "nn", cmdTestEq, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestEq(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	script->_engine->_scriptEngine->_condition = first == second;
	combineCondition(script);
	return instr->_next;
}

void ScriptCommands::registerCmdTestNotEq() {
	new ScriptCommand("t!=", "nn", cmdTestNotEq, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestNotEq(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	script->_engine->_scriptEngine->_condition = first != second;
	combineCondition(script);
	return instr->_next;
}

void ScriptCommands::registerCmdTestLess() {
	new ScriptCommand("t<", "nn", cmdTestLess, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestLess(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	script->_engine->_scriptEngine->_condition = first < second;
	combineCondition(script);
	return instr->_next;
}

void ScriptCommands::registerCmdTestGreater() {
	new ScriptCommand("t>", "nn", cmdTestGreater, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestGreater(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	script->_engine->_scriptEngine->_condition = first > second;
	combineCondition(script);
	return instr->_next;
}

void ScriptCommands::registerCmdAnd() {
	new ScriptCommand("and", nullptr, cmdAnd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAnd(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	scriptEngine->_prevCondition = scriptEngine->_condition;
	scriptEngine->_conditionMode = 1;
	return instr->_next;
}

void ScriptCommands::registerCmdOr() {
	new ScriptCommand("or", nullptr, cmdOr, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOr(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	scriptEngine->_prevCondition = scriptEngine->_condition;
	scriptEngine->_conditionMode = 2;
	return instr->_next;
}

void ScriptCommands::registerCmdIfTest() {
	new ScriptCommand("if_test", nullptr, cmdIfTest, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfTest(ScriptCode *script, ScriptInstruction *instr) {
	if (script->_engine->_scriptEngine->_condition) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdGetMouse() {
	new ScriptCommand("get_mouse", "nnnn", cmdGetMouse, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetMouse(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;

	instr->_args[0].setNumber((float)((double)(100 * engine->_mouseX) / (double)engine->_lucifer->_displayWidth));
	instr->_args[1].setNumber((float)((double)(100 * engine->_mouseY) / (double)engine->_lucifer->_displayHeight));
	instr->_args[2].setNumber((float)engine->_mouseButtonLeft);
	instr->_args[3].setNumber((float)engine->_mouseButtonRight);
	return instr->_next;
}

void ScriptCommands::registerCmdSelMouse() {
	new ScriptCommand("sel_mouse", "nnn", cmdSelMouse, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSelMouse(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	float percentX = (float)((double)(100 * engine->_mouseX) / (double)engine->_lucifer->_displayWidth);
	float percentY = (float)((double)(100 * engine->_mouseY) / (double)engine->_lucifer->_displayHeight);
	float centerX = instr->_args[0].getNumber();
	float centerY = instr->_args[1].getNumber();
	float halfSize = instr->_args[2].getNumber();

	engine->_scriptEngine->_condition = engine->_mouseButtonLeft && centerX - halfSize < percentX && centerX + halfSize > percentX && centerY - halfSize < percentY && centerY + halfSize > percentY;
	return instr->_next;
}

void ScriptCommands::registerCmdPlayOpenCut() {
	new ScriptCommand("play_open_cut", "s", cmdPlayOpenCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayOpenCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		script->_engine->_debugLog->fatalError("Cut Scene %s do not exist!", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_paused = 0;
	cut->_mode = 2;
	cut->_flags |= 1;
	Cut::start(cut, instr, 0, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdSetOpenCut() {
	new ScriptCommand("set_open_cut", "s", cmdSetOpenCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetOpenCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdSetOpenCut(): cut scene '%s' does not exist", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_mode = 2;
	cut->_flags |= 1;
	return instr->_next;
}

void ScriptCommands::registerCmdPlayCut() {
	new ScriptCommand("play_cut", "s", cmdPlayCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		script->_engine->_debugLog->fatalError("Cut Scene %s non esiste!", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_paused = 0;
	Cut::start(cut, instr, 0, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdPlayOpenCutS() {
	new ScriptCommand("play_open_cut_s", "s", cmdPlayOpenCutS, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayOpenCutS(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		script->_engine->_debugLog->fatalError("Cut Scene %s non esiste!", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_paused = 0;
	cut->_mode = 2;
	cut->_flags |= 1;
	Cut::start(cut, instr, 0, 1);
	return instr->_next;
}

void ScriptCommands::registerCmdPlayCutS() {
	new ScriptCommand("play_cut_s", "s", cmdPlayCutS, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayCutS(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		script->_engine->_debugLog->fatalError("Cut Scene %s non esiste!", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_flags |= 1;
	Cut::start(cut, instr, 0, 1);
	return instr->_next;
}

void ScriptCommands::registerCmdLoopCut() {
	new ScriptCommand("loop_cut", "s", cmdLoopCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLoopCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		script->_engine->_debugLog->fatalError("Cut Scene %s non esiste!", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_flags |= 1;
	Cut::start(cut, instr, 1, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdHideCut() {
	new ScriptCommand("hide_cut", "s", cmdHideCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdHideCut(): cut scene '%s' does not exist", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_bodySet->beginIterate(0, 0);

	for (Entity *entity = cut->_bodySet->next(); entity; entity = cut->_bodySet->next()) {
		entity->setStateFlag(8, 1);
		entity->setVisibility(4, 1);
	}

	cut->_paused = 1;
	return instr->_next;
}

void ScriptCommands::registerCmdPauseCut() {
	new ScriptCommand("pause_cut", "s", cmdPauseCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPauseCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdPauseCut(): cut scene '%s' does not exist", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_bodySet->beginIterate(0, 0);

	for (Entity *entity = cut->_bodySet->next(); entity; entity = cut->_bodySet->next()) {
		entity->setStateFlag(8, 1);
	}

	cut->_paused = 1;
	return instr->_next;
}

void ScriptCommands::registerCmdUnhideCut() {
	new ScriptCommand("unhide_cut", "s", cmdUnhideCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdUnhideCut(): cut scene '%s' does not exist", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_bodySet->beginIterate(0, 0);

	for (Entity *entity = cut->_bodySet->next(); entity; entity = cut->_bodySet->next()) {
		entity->setStateFlag(8, 0);
		entity->setVisibility(4, 0);
	}

	cut->_paused = 0;
	return instr->_next;
}

void ScriptCommands::registerCmdWaitCut() {
	new ScriptCommand("wait_cut", "s", cmdWaitCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	return Cut::run(cut, instr, 1, 0);
}

void ScriptCommands::registerCmdRunCut() {
	new ScriptCommand("run_cut", "s", cmdRunCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRunCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdRunCut(): cut scene '%s' does not exist", instr->_args[0].getString());
		return instr->_next;
	}

	cut->_flags |= 1;
	return Cut::run(cut, instr, 0, 0);
}

void ScriptCommands::registerCmdStopCut() {
	new ScriptCommand("stop_cut", "s", cmdStopCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStopCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	return Cut::run(cut, instr, 0, 1);
}

void ScriptCommands::registerCmdGiveLifeToChar() {
	new ScriptCommand("GiveLifeToChar", "c", cmdGiveLifeToChar, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGiveLifeToChar(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character->_entity) {
		script->_engine->_world._scene->show(character->_entity, 1);
		character->_entity->playAnim(character->_slots[0]._animIndex[0], 0);
		character->_state = 0;
		character->_lastStepKey = -1;
		character->_flags |= kCharacterFlagVisible;
		character->_state = 0;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdBreakLifeToChar() {
	new ScriptCommand("BreakLifeToChar", "c", cmdBreakLifeToChar, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdBreakLifeToChar(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character->_entity) {
		script->_engine->_world._scene->hide(character->_entity);
		character->_flags &= ~kCharacterFlagVisible;
		character->_state = kStateDie;
		character->hideSensorSet(&character->_animSet->_defaultEvents);
		character->hideSensorSet(&character->_animSet->_animEventLists[character->_sensorAnimIndex]);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSubEnergy() {
	new ScriptCommand("SubEnergy", "if", cmdSubEnergy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSubEnergy(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	Character *character = instr->_character;
	float multiplier = 1.0f;
	int chance = 0;

	if (character->_lastAttacker) {
		multiplier = character->_lastAttacker->_powerMul;
	}

	float damage = (float)((double)instr->_args[0].getInteger() * multiplier);

	character->_energy = character->_energy - damage;

	if (character->_skipHitJump != -1.0f) {
		chance = (int)(engine->frand() * character->_skipHitJump);
	}

	if (character->_skipHitJump == -1.0f || !chance) {
		AnimTableEntry *records = static_cast<AnimTableEntry *>(character->_animSet->_animRecords);
		if (records) {
			int animFrame;
			int position = character->_animSet->_entity->getAnimPosition(&animFrame);

			character->_pushFrames = records[position].frameCount;
		} else {
			character->_pushFrames = 15;
		}

		float distance;

		if (instr->_args[1].getFloat() == -1.0f) {
			float defaultMeters = (float)((double)multiplier * 0.2);

			distance = engine->metersToUnits(defaultMeters);
		} else {
			float meters = instr->_args[1].getFloat() * multiplier;

			distance = engine->metersToUnits(meters);
		}

		character->_pushStep = (float)((double)distance / (double)character->_pushFrames);

		if (!character->_lastAttacker) {
			warning("ScriptCommands::cmdSubEnergy(): no attacker");
			return instr->_next;
		}

		Vec3 forward;
		Vec3 attackerForward;
		Vec3 scaled;
		Vec3 sum;
		Vec3 half;

		character->_entity->getForwardVector(&forward);
		character->_lastAttacker->_entity->getForwardVector(&attackerForward);
		attackerForward = *Vec3::scale(&scaled, -1.0f, &attackerForward);
		if (Vec3::dot(&attackerForward, &forward) < 0.0f) {
			forward = *Vec3::scale(&scaled, -1.0f, &forward);
		}

		forward._y = 0.0f;
		attackerForward._y = 0.0f;
		character->_pushDirection = *Vec3::scale(&half, Vec3::add(&sum, &attackerForward, &forward), 0.5f);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdResetEnergy() {
	new ScriptCommand("ResetEnergy", "", cmdResetEnergy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetEnergy(ScriptCode *script, ScriptInstruction *instr) {
	instr->_character->_energy = instr->_character->_maxEnergy;
	return instr->_next;
}

void ScriptCommands::registerCmdHitPlay() {
	new ScriptCommand("HitPlay", "AA", cmdHitPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHitPlay(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_character;
	if (!character) {
		script->_engine->_debugLog->logError("Character for hitplay non trovato");
		return instr->_next;
	}

	Entity *entity = character->_animSet->_entity;
	if (!entity) {
		script->_engine->_debugLog->logError("Entity for hitplay non trovato");
		return instr->_next;
	}

	if ((double)character->_sensorAngle <= kHalfPi) {
		entity->playAnim(instr->_args[1].getInteger(), 0);
	} else {
		entity->playAnim(instr->_args[0].getInteger(), 0);
	}

	if (character->_state != kStateDie) {
		character->_state = kStateHit;
	}

	character->_lastStepKey = -1;
	instr->_script->_lastEntity = entity;
	return instr->_next;
}

void ScriptCommands::registerCmdSetState() {
	new ScriptCommand("SetState", "s", cmdSetState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetState(ScriptCode *script, ScriptInstruction *instr) {
	if (scumm_stricmp(instr->_args[0].getString(), "Die") == 0) {
		Character *character = instr->_character;
		Vec3 position;

		character->_state = kStateDie;
		character->_lastStepKey = -1;
		character->_entity->getVector(&position, 0);
		position._y = character->_position._y + character->_combatVector._y;
		character->_entity->setVector(&position, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdCSetState() {
	new ScriptCommand("cSetState", "cs", cmdCSetState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCSetState(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();

	if (scumm_stricmp(instr->_args[1].getString(), "Die") == 0) {
		Vec3 position;

		character->_state = kStateDie;
		character->_lastStepKey = -1;
		character->_entity->getVector(&position, 0);
		position._y = character->_position._y + character->_combatVector._y;
		character->_entity->setVector(&position, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetNextState() {
	new ScriptCommand("SetNextState", "s", cmdSetNextState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetNextState(ScriptCode *script, ScriptInstruction *instr) {
	if (scumm_stricmp(instr->_args[0].getString(), "Die") == 0) {
		instr->_character->_nextState = kStateDie;
	}

	if (scumm_stricmp(instr->_args[0].getString(), "Wait") == 0) {
		instr->_character->_nextState = kStateWait;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWalkTo() {
	new ScriptCommand("WalkTo", "cs", cmdWalkTo, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWalkTo(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->_world->_shapes.find(instr->_args[1].getString()));
	if (!shape) {
		script->_engine->_debugLog->logError("Shape %s non trovato!!!", instr->_args[1].getString());
		warning("ScriptCommands::cmdWalkTo(): shape '%s' not found", instr->_args[1].getString());
		return instr->_next;
	}

	Vec3 target = shape->_pointA;
	if (character->isPointInsideRoom(target)) {
		character->_walkSlot = 10;
		character->_state = kStateWalk;
		character->_turnPending = 1;
		character->_nextState = 0;
		character->_entity->playAnim(0, 0);
		character->startPath(target._x, target._y, target._z, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdIfLastHitInFront() {
	new ScriptCommand("if_LastHitInFront", "", cmdIfLastHitInFront, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfLastHitInFront(ScriptCode *script, ScriptInstruction *instr) {
	if ((double)instr->_character->_sensorAngle > kHalfPi) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfCharInFigthState() {
	new ScriptCommand("if_CharInFigthState", "", cmdIfCharInFigthState, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCharInFigthState(ScriptCode *script, ScriptInstruction *instr) {
	if ((instr->_character->_flags & kCharacterFlagFight) != 0) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdContextSdef() {
	new ScriptCommand("context_sdef", "s*", cmdContextSdef, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdContextSdef(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdIfMainCharDistance() {
	new ScriptCommand("if_MainCharDistance", "f", cmdIfMainCharDistance, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfMainCharDistance(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_character;
	if (script->_engine->metersToUnits(instr->_args[0].getFloat()) > character->_distanceToMain) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetAnimSet() {
	new ScriptCommand("SetAnimSet", "cs", cmdSetAnimSet, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAnimSet(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	AnimSet *animSet = static_cast<AnimSet *>(character->_animSets.find(instr->_args[1].getString()));
	if (animSet && animSet != character->_animSet) {
		Vec3 position;

		character->_lastStepKey = -1;
		character->_entity->setStateFlag(1, 1);

		if (!character->setAnimSet(animSet)) {
			script->_engine->_debugLog->logError("Can't set new animset %s for character %s", animSet->_name, character->_name);
		}

		character->_idleTicks = 0;
		character->_entity->getVector(&character->_tickStartPosition, 0);
		character->_entity->playAnim(character->_slots->_animIndex[0], 0);
		character->_state = 0;
		character->_entity->getVector(&position, 0);
		position._y = character->_position._y + character->_combatVector._y;
		character->_entity->setVector(&position, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdIfCurrentAnimSet() {
	new ScriptCommand("if_CurrentAnimSet", "cs", cmdIfCurrentAnimSet, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCurrentAnimSet(ScriptCode *script, ScriptInstruction *instr) {
	if (scumm_stricmp(instr->_args[0].getCharacter()->_animSet->_name, instr->_args[1].getString()) == 0) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdOperateOnObject() {
	new ScriptCommand("OperateOnObject", "cs", cmdOperateOnObject, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOperateOnObject(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	GameObject *object = character->findObject(instr->_args[1].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", instr->_args[1].getString(), instr->_character->_name);
		return instr->_next;
	}

	character->_state = kStateOperate;
	character->examineOrOperateObject(object, 0);
	character->_flags &= ~kCharacterFlagActive;
	return instr->_next;
}

void ScriptCommands::registerCmdHitSample() {
	new ScriptCommand("HitSample", "Si", cmdHitSample, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHitSample(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_character;
	int chance = 0;

	if (character->_skipHitSample != -1.0f) {
		chance = (int)(script->_engine->frand() * character->_skipHitSample);
	}

	if (character->_skipHitSample == -1.0f || !chance) {
		Sound *sample = instr->_args[0].getSample();
		if (sample) {
			sample->playPositioned(instr->_args[1].getInteger(), instr->_script->_type, 0);
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdMsAudioClass() {
	new ScriptCommand("ms_audio_class", "s", cmdMsAudioClass, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsAudioClass(ScriptCode *script, ScriptInstruction *instr) {
	int classId = script->_engine->_audioManager->findClassId(instr->_args[0].getString());

	instr->_script->setType(classId);
	return instr->_next;
}

void ScriptCommands::registerCmdMsSetMusicVolume() {
	new ScriptCommand("ms_set_music_volume", "n", cmdMsSetMusicVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsSetMusicVolume(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getString()) {
		int classId = script->_engine->_audioManager->findClassId(instr->_args[0].getString());

		instr->_script->setType(classId);
	} else {
		warning("ScriptCommands::cmdMsSetMusicVolume(): a literal volume is read as an audio class name");
	}

	script->_engine->_audioManager->setMusic(nullptr, instr->_args[0].getNumber(), 0);
	return instr->_next;
}

void ScriptCommands::registerCmdMsPushMusic() {
	new ScriptCommand("ms_push_music", "sn", cmdMsPushMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsPushMusic(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	AudioManager *audio = engine->_audioManager;
	char path[kPathBufferSize];

	Common::strlcpy(audio->_pushedMusicPath, audio->_currentMusicPath, sizeof(audio->_pushedMusicPath));
	audio->_pushedMusicVolume = audio->_musicTargetVolume;
	audio->_pushedMusicSet = audio->_currentEnvSoundSet;
	audio->stopClassSounds(-1);

	if (engine->_allInRoot) {
		Common::strlcpy(path, instr->_args[0].getString(), sizeof(path));
	} else {
		snprintf(path, sizeof(path), "%s/music/%s", engine->_gamePath, instr->_args[0].getString());
	}

	engine->_debugLog->logError("PUSH: presente: %s  attiva: %s", audio->_currentMusicPath, path);
	audio->setMusic(path, instr->_args[1].getNumber(), 1);
	return instr->_next;
}

void ScriptCommands::registerCmdMsPopMusic() {
	new ScriptCommand("ms_pop_music", nullptr, cmdMsPopMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsPopMusic(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = script->_engine->_audioManager;

	audio->_currentEnvSoundSet = nullptr;

	if (audio->_pushedMusicSet) {
		audio->_pushedMusicSet->activate();
	}

	script->_engine->_debugLog->logError("pop: attivata: %s e cambia in: %s", audio->_currentMusicPath, audio->_pushedMusicPath);
	audio->setMusic(audio->_pushedMusicPath, audio->_pushedMusicVolume, 1);
	return instr->_next;
}

void ScriptCommands::registerCmdMchShutup() {
	new ScriptCommand("mch_shutup", nullptr, cmdMchShutup, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMchShutup(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdMchPushMasterVolume() {
	new ScriptCommand("mch_push_master_volume", "n", cmdMchPushMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMchPushMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = script->_engine->_audioManager;

	audio->_pushedMasterVolume = audio->_masterVolume;
	audio->_volumeDirtyToken = -1.0f;
	audio->_masterVolume = instr->_args[0].getNumber();
	return instr->_next;
}

void ScriptCommands::registerCmdMchPopMasterVolume() {
	new ScriptCommand("mch_pop_master_volume", nullptr, cmdMchPopMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMchPopMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = script->_engine->_audioManager;

	audio->_masterVolume = audio->_pushedMasterVolume;
	audio->_volumeDirtyToken = -1.0f;
	return instr->_next;
}

void ScriptCommands::registerCmdMsSmpDefault() {
	new ScriptCommand("ms_smp_default", "ffffn", cmdMsSmpDefault, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsSmpDefault(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = script->_engine->_audioManager;

	audio->_sampleMinVolume = instr->_args[0].getFloat();
	audio->_sampleMaxVolume = instr->_args[1].getFloat();
	audio->_sampleNearDistance = script->_engine->metersToUnits(instr->_args[2].getFloat());
	audio->_sampleFarDistance = script->_engine->metersToUnits(instr->_args[3].getFloat());

	if (instr->_args[4].getNumber() == 1.0f) {
		for (NamedNode *node = audio->_samples._first; node; node = node->_next) {
			Sound *sample = static_cast<Sound *>(node);

			sample->_minVolume = audio->_sampleMinVolume;
			sample->_maxVolume = audio->_sampleMaxVolume;
			sample->_nearDistance = audio->_sampleNearDistance;
			sample->_farDistance = audio->_sampleFarDistance;
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSmpLoad() {
	new ScriptCommand("smp_load", "s", cmdSmpLoad, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpLoad(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_audioManager->loadSample(instr->_args[0].getString(), "sound", 0);
	return instr->_next;
}

void ScriptCommands::registerCmdSmpPlay() {
	new ScriptCommand("smp_play", "si", cmdSmpPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpPlay(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = script->_engine->_audioManager->loadSample(instr->_args[0].getString(), "sound", 0);
	if (sample) {
		sample->playPositioned(instr->_args[1].getInteger(), instr->_script->_type, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSmpStop() {
	new ScriptCommand("smp_stop", "s", cmdSmpStop, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpStop(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = script->_engine->_audioManager->findSample(instr->_args[0].getString(), 0);
	if (sample) {
		sample->stop();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSmpUnload() {
	new ScriptCommand("smp_unload", "s", cmdSmpUnload, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpUnload(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_audioManager->unloadSample(instr->_args[0].getString(), 0);
	return instr->_next;
}

void ScriptCommands::registerCmdSmpVolume() {
	new ScriptCommand("smp_volume", "sn", cmdSmpVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpVolume(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = script->_engine->_audioManager->findSample(instr->_args[0].getString(), 0);
	if (sample) {
		sample->setVolume(instr->_args[1].getNumber());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSmpShutup() {
	new ScriptCommand("smp_shutup", nullptr, cmdSmpShutup, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpShutup(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdSmpMasterVolume() {
	new ScriptCommand("smp_master_volume", "n", cmdSmpMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdEnvsoundState() {
	new ScriptCommand("envsound_state", "rsi", cmdEnvsoundState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdEnvsoundState(ScriptCode *script, ScriptInstruction *instr) {
	EnvSound *envSound = instr->_args[0].getRoom()->_soundSet.findEnvSound(instr->_args[1].getString());
	if (!envSound) {
		warning("ScriptCommands::cmdEnvsoundState(): environment sound '%s' not found", instr->_args[1].getString());
		return instr->_next;
	}

	envSound->setEnabled(instr->_args[2].getInteger());
	return instr->_next;
}

void ScriptCommands::registerCmdSmpParam() {
	new ScriptCommand("smp_param", "sffff", cmdSmpParam, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpParam(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = script->_engine->_audioManager->loadSample(instr->_args[0].getString(), "sound", 0);
	if (sample) {
		sample->_minVolume = instr->_args[1].getFloat();
		sample->_maxVolume = instr->_args[2].getFloat();
		sample->_nearDistance = script->_engine->metersToUnits(instr->_args[3].getFloat());
		sample->_farDistance = script->_engine->metersToUnits(instr->_args[4].getFloat());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorActang() {
	new ScriptCommand("opendoor_actang", "if", cmdOpendoorActang, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorActang(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorActang(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.actAngle[index] = (float)((double)(float)((double)instr->_args[1].getFloat() * kPi) / 180.0);
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorChang() {
	new ScriptCommand("opendoor_chang", "if", cmdOpendoorChang, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorChang(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorChang(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.changeAngle[index] = (float)((double)(float)((double)instr->_args[1].getFloat() * kPi) / 180.0);
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorDDX() {
	new ScriptCommand("opendoor_DDX", "if", cmdOpendoorDDX, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDX(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDX(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.ddx[index] = instr->_args[1].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorDDZ() {
	new ScriptCommand("opendoor_DDZ", "if", cmdOpendoorDDZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDZ(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDZ(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.ddz[index] = instr->_args[1].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorDDA() {
	new ScriptCommand("opendoor_DDA", "if", cmdOpendoorDDA, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDA(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDA(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.dda[index] = (float)((double)(float)((double)instr->_args[1].getFloat() * kPi) / 180.0);
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorASA() {
	new ScriptCommand("opendoor_ASA", "f", cmdOpendoorASA, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorASA(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_doorSequence.parameters.asa = (float)((double)(float)((double)instr->_args[0].getFloat() * kPi) / 180.0);
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorDDAA() {
	new ScriptCommand("opendoor_DDAA", "if", cmdOpendoorDDAA, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDAA(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDAA(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.ddaa[index] = instr->_args[1].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorDDS01() {
	new ScriptCommand("opendoor_DDS01", "if", cmdOpendoorDDS01, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDS01(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDS01(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.dds01[index] = instr->_args[1].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoorDDS02() {
	new ScriptCommand("opendoor_DDS02", "if", cmdOpendoorDDS02, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDS02(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->_args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDS02(): door type %d out of range", index);
		return instr->_next;
	}

	script->_engine->_doorSequence.parameters.dds02[index] = instr->_args[1].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdOpendoor() {
	new ScriptCommand("opendoor", "erb", cmdOpendoor, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoor(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 0, 1);
}

void ScriptCommands::registerCmdOpendoorSl() {
	new ScriptCommand("opendoor_sl", "erb", cmdOpendoorSl, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorSl(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 3, 1);
}

void ScriptCommands::registerCmdOpendoorSr() {
	new ScriptCommand("opendoor_sr", "erb", cmdOpendoorSr, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorSr(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 4, 1);
}

void ScriptCommands::registerCmdOpendoorSu() {
	new ScriptCommand("opendoor_su", "erb", cmdOpendoorSu, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorSu(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 1, 1);
}

void ScriptCommands::registerCmdOpendoorSd() {
	new ScriptCommand("opendoor_sd", "erb", cmdOpendoorSd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorSd(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 2, 1);
}

void ScriptCommands::registerCmdNocrOpendoor() {
	new ScriptCommand("nocr_opendoor", "erb", cmdNocrOpendoor, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdNocrOpendoor(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 0, 0);
}

void ScriptCommands::registerCmdNocrOpendoorSl() {
	new ScriptCommand("nocr_opendoor_sl", "erb", cmdNocrOpendoorSl, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdNocrOpendoorSl(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 3, 0);
}

void ScriptCommands::registerCmdNocrOpendoorSr() {
	new ScriptCommand("nocr_opendoor_sr", "erb", cmdNocrOpendoorSr, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdNocrOpendoorSr(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 4, 0);
}

void ScriptCommands::registerCmdNocrOpendoorSu() {
	new ScriptCommand("nocr_opendoor_su", "erb", cmdNocrOpendoorSu, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdNocrOpendoorSu(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 1, 0);
}

void ScriptCommands::registerCmdNocrOpendoorSd() {
	new ScriptCommand("nocr_opendoor_sd", "erb", cmdNocrOpendoorSd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdNocrOpendoorSd(ScriptCode *script, ScriptInstruction *instr) {
	return Door::runOpenDoor(instr, 0, 2, 0);
}

void ScriptCommands::registerCmdChplace() {
	new ScriptCommand("chplace", "rs", cmdChplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdChplace(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	ScriptEngine *scriptEngine = engine->_scriptEngine;
	Cut *cut = static_cast<Cut *>(engine->_cutList->_list.find(instr->_args[1].getString()));

	if (!scriptEngine->_chplaceCutStarted) {
		if (!cut) {
			engine->_debugLog->fatalError("Cut Scene %s do not exist!", instr->_args[1].getString());
			return instr->_next;
		}

		engine->_world._scene->resetTransient();
		Cut::start(cut, instr, 0, 0);
		scriptEngine->_chplaceCutStarted = 1;
	}

	ScriptInstruction *result = Cut::run(cut, instr, 1, 0);
	if (instr != result) {
		Character *character = nullptr;
		World *world = nullptr;

		scriptEngine->_chplaceCutStarted = 0;

		if (instr->_character) {
			character = instr->_character;
			world = instr->_world;
		} else if (engine->_world._mainCharacter) {
			character = engine->_world._mainCharacter;
			world = &engine->_world;
		} else {
			engine->_debugLog->fatalError("Cant execute SetPlace, don't find the main character");
			return result;
		}

		character->setPlace(instr->_args[0].getRoom());
		character->_pushing = 0;
		world->enterRoom(instr->_args[0].getRoom(), 0);
		world->_currentCameraMode = scriptEngine->_savedCameraMode;
	}

	return result;
}

void ScriptCommands::registerCmdTake() {
	new ScriptCommand("take", "ss", cmdTake, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTake(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Character *character = script->_engine->_world.findCharacter(nullptr);
	GameObject *object = character->findObject(instr->_args[0].getString());

	scriptEngine->_takeObjectSecond = character->findObject(instr->_args[1].getString());
	scriptEngine->_takeObjectFirst = object;
	scriptEngine->_takeState = 0;

	if (object) {
		Vec3 position;

		character->_entity->playAnim(character->_animSet->_slots[object->_takeKind]._animIndex[0], 0);
		character->_lastStepKey = -1;
		character->_entity->getVector(&position, 0);
		position._y = character->_position._y + character->_combatVector._y;
		character->_entity->setVector(&position, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWaitTake() {
	new ScriptCommand("wait_take", nullptr, cmdWaitTake, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitTake(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Character *character = script->_engine->_world.findCharacter(nullptr);
	GameObject *object = scriptEngine->_takeObjectFirst;

	character->updateStepEvents();

	if (object) {
		int kindIndex = object->_takeKind - kTakeKindFirst;
		bool reached = false;

		if (kindIndex >= 0 && object->_takeKind <= kTakeKindLast) {
			reached = scriptEngine->_takeState == (&character->_animSet->_takeLowFrame)[kindIndex];
		} else {
			warning("ScriptCommands::cmdWaitTake(): take kind %d has no frame", object->_takeKind);
		}

		if (reached) {
			ScriptInstruction pickup;

			pickup._args[0]._primary.pointer = character;
			pickup._args[1]._primary.pointer = scriptEngine->_takeObjectSecond;
			cmdAddobjininv(script, &pickup);
			scriptEngine->_takeObjectFirst = nullptr;
		}
	}

	++scriptEngine->_takeState;

	if (character->_entity->getAnimStatus() == 2) {
		return instr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdIfCutisfinished() {
	new ScriptCommand("if_cutisfinished", "s", cmdIfCutisfinished, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCutisfinished(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(script->_engine->_cutList->_list.find(instr->_args[0].getString()));
	if (cut->_mainBody->getAnimStatus() != 2) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdE3dModifySubMaterial() {
	new ScriptCommand("e3dModifySubMaterial", "sns", cmdE3dModifySubMaterial, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3dModifySubMaterial(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "NoOverride material %s { ModifySubMaterial %d %s }", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber(), instr->_args[2].getString());
	instr->_world->_scene->runScript(buffer);
	return instr->_next;
}

void ScriptCommands::registerCmdE3dModifySubMaterialByIndex() {
	new ScriptCommand("e3dModifySubMaterial_byIndex", "snns", cmdE3dModifySubMaterialByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3dModifySubMaterialByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "NoOverride material %s%02d { ModifySubMaterial %d %s }", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber(), (uint32)(int64)instr->_args[2].getNumber(), instr->_args[3].getString());
	instr->_world->_scene->runScript(buffer);
	return instr->_next;
}

void ScriptCommands::registerCmdPlayByIndex() {
	new ScriptCommand("play_byIndex", "sns", cmdPlayByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber());

	Entity *entity = instr->_world->_scene->findEntity(buffer);
	if (entity) {
		entity->playAnimByName(instr->_args[2].getString(), 0);
		instr->_script->_lastEntity = entity;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWaitPlayByIndex() {
	new ScriptCommand("wait_play_byIndex", "sn", cmdWaitPlayByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitPlayByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber());

	Entity *entity = instr->_world->_scene->findEntity(buffer);
	if (!entity || entity->getAnimStatus() == 2) {
		return instr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetHidingByRange() {
	new ScriptCommand("SetHiding_byRange", "snnnn", cmdSetHidingByRange, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetHidingByRange(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	for (int i = (int)(int64)instr->_args[1].getNumber(); i <= (int64)instr->_args[2].getNumber(); ++i) {
		snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[0].getString(), i);

		Entity *entity = instr->_world->_scene->findEntity(buffer);
		if (entity) {
			int visible = (int)(int64)instr->_args[3].getNumber();
			if (visible == -1) {
				visible = entity->queryState(4) == 0;
				instr->_args[4].setNumber((float)visible);
			}

			entity->setVisibility(4, visible);
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetPosByIndex() {
	new ScriptCommand("SetPos_byIndex", "esn", cmdSetPosByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetPosByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[1].getString(), (uint32)(int64)instr->_args[2].getNumber());

	Entity *entity = instr->_world->_scene->findEntity(buffer);
	if (entity) {
		Vec3 position;

		if (!entity->_animTable) {
			entity->_animTable = entity->buildAnimTable(nullptr, nullptr, 0);
		}

		entity->getVector(&position, 0);
		instr->_args[0].getEntity()->setVector(&position, 0);
		instr->_args[0].getEntity()->playAnim(0, 1);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdFog() {
	new ScriptCommand("fog", "nnnnnn", cmdFog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFog(ScriptCode *script, ScriptInstruction *instr) {
	Entity *camera = instr->_world->_currentCameraEntity;
	if (camera) {
		camera->setFlag(393216, (int)(int64)instr->_args[0].getNumber());
		camera->setPropertyXY(5, script->_engine->metersToUnits(instr->_args[1].getNumber()), script->_engine->metersToUnits(instr->_args[2].getNumber()));
		camera->setPositionFlagFirst(9, instr->_args[3].getNumber(), instr->_args[4].getNumber(), instr->_args[5].getNumber());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdDcue() {
	new ScriptCommand("dcue", "nnn", cmdDcue, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcue(ScriptCode *script, ScriptInstruction *instr) {
	Entity *camera = instr->_world->_currentCameraEntity;
	if (camera) {
		camera->setFlag(327680, (int)(int64)instr->_args[0].getNumber());
		camera->setPropertyXY(5, script->_engine->metersToUnits(instr->_args[1].getNumber()), script->_engine->metersToUnits(instr->_args[2].getNumber()));
	}

	return instr->_next;
}

void ScriptCommands::registerCmdDcueSingle() {
	new ScriptCommand("dcue_single", "ennn", cmdDcueSingle, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueSingle(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_args[0].getEntity();
	if (entity) {
		entity->setFlag(327680, (int)(int64)instr->_args[1].getNumber());
		entity->setPropertyXY(5, script->_engine->metersToUnits(instr->_args[2].getNumber()), script->_engine->metersToUnits(instr->_args[3].getNumber()));
	}

	return instr->_next;
}

void ScriptCommands::registerCmdDcueRanges() {
	new ScriptCommand("dcue_ranges", "enn", cmdDcueRanges, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueRanges(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_args[0].getEntity();
	if (entity) {
		entity->setPropertyXY(5, script->_engine->metersToUnits(instr->_args[1].getNumber()), script->_engine->metersToUnits(instr->_args[2].getNumber()));
	}

	return instr->_next;
}

void ScriptCommands::registerCmdDcueState() {
	new ScriptCommand("dcue_state", "en", cmdDcueState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueState(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_args[0].getEntity();
	if (entity) {
		entity->setFlag(327680, (int)(int64)instr->_args[1].getNumber());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdDcueAll() {
	new ScriptCommand("dcue_all", "nnn", cmdDcueAll, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueAll(ScriptCode *script, ScriptInstruction *instr) {
	EntitySet *entities = &instr->_world->_scene->_entities;

	entities->beginIterate(0, 0);

	for (Entity *entity = entities->next(); entity; entity = entities->next()) {
		if (entity->_kind == kEntityKindCamera) {
			if (scumm_stricmp(entity->getName(), "ge_Top_Cam") != 0 && scumm_stricmp(entity->getName(), "ge_Fly_Cam") != 0 && scumm_stricmp(entity->getName(), "if_cam_fix_01") != 0) {
				entity->setFlag(327680, (int)(int64)instr->_args[0].getNumber());
				entity->setPropertyXY(5, script->_engine->metersToUnits(instr->_args[1].getNumber()), script->_engine->metersToUnits(instr->_args[2].getNumber()));
			}
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdAmbient256() {
	new ScriptCommand("ambient256", "nnn", cmdAmbient256, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAmbient256(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "ambient256 %d %d %d", (uint32)(int64)instr->_args[0].getNumber(), (uint32)(int64)instr->_args[1].getNumber(), (uint32)(int64)instr->_args[2].getNumber());
	instr->_world->_scene->runScript(buffer);
	return instr->_next;
}

void ScriptCommands::registerCmdAddsingle() {
	new ScriptCommand("addsingle", "e", cmdAddsingle, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAddsingle(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_world._scene->show(instr->_args[0].getEntity(), 1);
	return instr->_next;
}

void ScriptCommands::registerCmdRemsingle() {
	new ScriptCommand("remsingle", "e", cmdRemsingle, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRemsingle(ScriptCode *script, ScriptInstruction *instr) {
	instr->_world->_scene->hide(instr->_args[0].getEntity());
	return instr->_next;
}

void ScriptCommands::registerCmdHideSubobj() {
	new ScriptCommand("hide_subobj", "es", cmdHideSubobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideSubobj(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setChildFlags(instr->_args[1].getString(), 4, 1);
	return instr->_next;
}

void ScriptCommands::registerCmdUnhideSubobj() {
	new ScriptCommand("unhide_subobj", "es", cmdUnhideSubobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideSubobj(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setChildFlags(instr->_args[1].getString(), 4, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdGetEntityPos() {
	new ScriptCommand("get_entity_pos", "ennn", cmdGetEntityPos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetEntityPos(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->_args[0].getEntity()->getVector(&position, 0);
	instr->_args[1].setNumber(position._x);
	instr->_args[2].setNumber(position._y);
	instr->_args[3].setNumber(position._z);
	return instr->_next;
}

void ScriptCommands::registerCmdSetEntityPos() {
	new ScriptCommand("set_entity_pos", "ennn", cmdSetEntityPos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetEntityPos(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setVectorRaw(instr->_args[1].getNumber(), instr->_args[2].getNumber(), instr->_args[3].getNumber(), 0);
	return instr->_next;
}

void ScriptCommands::registerCmdShowImage() {
	new ScriptCommand("show_image", "s", cmdShowImage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowImage(ScriptCode *script, ScriptInstruction *instr) {
	instr->_world->selectInterface(instr->_args[0].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdHideImage() {
	new ScriptCommand("hide_image", nullptr, cmdHideImage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideImage(ScriptCode *script, ScriptInstruction *instr) {
	instr->_world->clearInterfaceSelection();
	return instr->_next;
}

void ScriptCommands::registerCmdMapCursorstate() {
	new ScriptCommand("map_cursorstate", "cnnnnn", cmdMapCursorstate, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMapCursorstate(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Character *character = instr->_args[0].getCharacter();
	Layer *overlay = scriptEngine->_mapCursorOverlay;
	if (overlay) {
		if (instr->_args[1].getNumber() <= 0.0f) {
			overlay->setState(0, 0);
		} else {
			Vec3 position;

			character->_entity->getVector(&position, 0);

			float minimumX = instr->_args[2].getNumber();
			float maximumX = instr->_args[4].getNumber();
			float minimumY = instr->_args[3].getNumber();
			float maximumY = instr->_args[5].getNumber();
			float percentY = (position._z - minimumY) / (maximumY - minimumY) * 100.0f + scriptEngine->_mapCursorOriginOffsetY;
			float percentX = (position._x - minimumX) / (maximumX - minimumX) * 100.0f;
			float originX = percentX + scriptEngine->_mapCursorOriginOffsetX;

			overlay->setOrigin(originX, percentY);
			overlay->setState(0, 1);
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetposX() {
	new ScriptCommand("setpos_x", "en", cmdSetposX, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposX(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->_args[0].getEntity()->getVector(&position, 0);
	instr->_args[0].getEntity()->setVectorRaw(instr->_args[1].getNumber(), position._y, position._z, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdSetposY() {
	new ScriptCommand("setpos_y", "en", cmdSetposY, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposY(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->_args[0].getEntity()->getVector(&position, 0);
	instr->_args[0].getEntity()->setVectorRaw(position._x, instr->_args[1].getNumber(), position._z, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdSetposZ() {
	new ScriptCommand("setpos_z", "en", cmdSetposZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposZ(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->_args[0].getEntity()->getVector(&position, 0);
	instr->_args[0].getEntity()->setVectorRaw(position._x, position._y, instr->_args[1].getNumber(), 0);
	return instr->_next;
}

void ScriptCommands::registerCmdSetCharacterPosX() {
	new ScriptCommand("set_character_pos_x", "cn", cmdSetCharacterPosX, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharacterPosX(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character) {
		Vec3 position;

		character->_entity->getVector(&position, 0);
		character->_entity->setVectorRaw(instr->_args[1].getNumber(), position._y, position._z, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdGetCharacterPos() {
	new ScriptCommand("get_character_pos", "cnnn", cmdGetCharacterPos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetCharacterPos(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character) {
		Vec3 position;

		character->_entity->getVector(&position, 0);
		instr->_args[1].setNumber(position._x);
		instr->_args[2].setNumber(position._y);
		instr->_args[3].setNumber(position._z);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetposZByIndex() {
	new ScriptCommand("Setpos_z_by_index", "snn", cmdSetposZByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposZByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];
	Vec3 position;

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber());

	Entity *entity = instr->_world->_scene->findEntity(buffer);
	if (entity) {
		entity->getVector(&position, 0);
		entity->setVectorRaw(position._x, position._y, instr->_args[2].getNumber(), 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdHideByIndex() {
	new ScriptCommand("hide_by_index", "snn", cmdHideByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber());

	Entity *entity = instr->_world->_scene->findEntity(buffer);
	if (entity) {
		entity->setVisibility(4, (int)(int64)instr->_args[2].getNumber());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSwapEntityPosByindex() {
	new ScriptCommand("swap_entity_pos_byindex", "snn", cmdSwapEntityPosByindex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSwapEntityPosByindex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];
	Vec3 firstPosition;
	Vec3 secondPosition;

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber());

	Entity *first = instr->_world->_scene->findEntity(buffer);

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[0].getString(), (uint32)(int64)instr->_args[2].getNumber());

	Entity *second = instr->_world->_scene->findEntity(buffer);
	if (second && first) {
		first->getVector(&firstPosition, 0);
		second->getVector(&secondPosition, 0);
		first->setVector(&secondPosition, 0);
		second->setVector(&firstPosition, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetposOnEntityByindex() {
	new ScriptCommand("setpos_on_entity_byindex", "esn", cmdSetposOnEntityByindex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposOnEntityByindex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];
	Vec3 position;

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->_args[1].getString(), (uint32)(int64)instr->_args[2].getNumber());

	Entity *entity = instr->_world->_scene->findEntity(buffer);
	if (entity) {
		entity->getVector(&position, 0);
		instr->_args[0].getEntity()->setVector(&position, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdLoadFiximage() {
	new ScriptCommand("load_fiximage", "s", cmdLoadFiximage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLoadFiximage(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	ScriptEngine *scriptEngine = engine->_scriptEngine;
	char buffer[kLongPathBufferSize];

	if (!scriptEngine->_fixedImageObject) {
		scriptEngine->_fixedImageObject = new GameImage(engine);
	}

	if (engine->_allInRoot) {
		Common::strlcpy(buffer, instr->_args[0].getString(), sizeof(buffer));
	} else {
		snprintf(buffer, sizeof(buffer), "%s/%s/%s", engine->_gamePath, engine->_mainplaceName, instr->_args[0].getString());
	}

	scriptEngine->_fixedImageObject->load(buffer);
	return instr->_next;
}

void ScriptCommands::registerCmdShowFiximage() {
	new ScriptCommand("show_fiximage", nullptr, cmdShowFiximage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowFiximage(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_world._shownFixedImage = script->_engine->_scriptEngine->_fixedImageObject;
	return instr->_next;
}

void ScriptCommands::registerCmdReleaseFiximage() {
	new ScriptCommand("release_fiximage", nullptr, cmdReleaseFiximage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdReleaseFiximage(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	script->_engine->_world._shownFixedImage = nullptr;

	if (scriptEngine->_fixedImageObject) {
		scriptEngine->_fixedImageObject->release();
		delete scriptEngine->_fixedImageObject;
		scriptEngine->_fixedImageObject = nullptr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetCursor() {
	new ScriptCommand("Set_cursor", "s", cmdSetCursor, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCursor(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	scriptEngine->_mapCursorOverlay = script->_engine->_world._scene->getLayer(instr->_args[0].getString(), 10, &scriptEngine->_mapCursorOverlay);

	if (scriptEngine->_mapCursorOverlay) {
		scriptEngine->_mapCursorOverlay->setRect(0, 0.0f, 0.0f, 100.0f, 100.0f);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdShowCursor() {
	new ScriptCommand("Show_cursor", "nnn", cmdShowCursor, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowCursor(ScriptCode *script, ScriptInstruction *instr) {
	Layer *overlay = script->_engine->_scriptEngine->_mapCursorOverlay;
	if (overlay) {
		if (instr->_args[0].getNumber() <= 0.0f) {
			overlay->setState(0, 0);
		} else {
			overlay->setOrigin(instr->_args[1].getNumber(), instr->_args[2].getNumber());
			overlay->setState(0, 1);
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdVariable() {
	new ScriptCommand("variable", "sf", cmdVariable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVariable(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &script->_engine->_world;
	ScriptVariable *variable = static_cast<ScriptVariable *>(world->_variables.find(instr->_args[0].getString()));
	if (!variable) {
		variable = new ScriptVariable();
		variable->set(instr->_args[0].getString(), 0.0f);
		world->_variables.append(variable, nullptr);
	}

	variable->_value = instr->_args[1].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdSetIfEqarray() {
	new ScriptCommand("set_if_eqarray", "nZZ", cmdSetIfEqarray, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetIfEqarray(ScriptCode *script, ScriptInstruction *instr) {
	ScriptArray *first = instr->_args[1].getArray();
	ScriptArray *second = instr->_args[2].getArray();
	bool equal = true;

	if (!first || !second) {
		warning("ScriptCommands::cmdSetIfEqarray(): missing array");
		return instr->_next;
	}

	for (int32 i = 0; i < first->_count; ++i) {
		if (i >= second->_count) {
			warning("ScriptCommands::cmdSetIfEqarray(): array '%s' is shorter than '%s'", second->_name, first->_name);
			equal = false;
			break;
		}

		if (first->_elements[i]._value != second->_elements[i]._value) {
			equal = false;
			break;
		}
	}

	instr->_args[0].setNumber(equal ? 1.0f : 0.0f);
	return instr->_next;
}

void ScriptCommands::registerCmdArray() {
	new ScriptCommand("array", "N", cmdArray, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdArray(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdLabel() {
	new ScriptCommand("label", "s", cmdLabel, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLabel(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdJmp() {
	new ScriptCommand("jmp", "l", cmdJmp, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmp(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_args[0].getLabel();
}

void ScriptCommands::registerCmdWjmp() {
	new ScriptCommand("wjmp", "l", cmdWjmp, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmp(ScriptCode *script, ScriptInstruction *instr) {
	script->_current = instr->_args[0].getLabel();
	return instr->_args[0].getLabel();
}

void ScriptCommands::registerCmdJmpIfNz() {
	new ScriptCommand("jmp_if_nz", "nl", cmdJmpIfNz, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfNz(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == 0.0f) {
		return instr->_next;
	}

	return instr->_args[1].getLabel();
}

void ScriptCommands::registerCmdJmpIfZ() {
	new ScriptCommand("jmp_if_z", "nl", cmdJmpIfZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfZ(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == 0.0f) {
		return instr->_args[1].getLabel();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdJmpIfE() {
	new ScriptCommand("jmp_if_e", "nnl", cmdJmpIfE, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfE(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		return instr->_args[2].getLabel();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdJmpIfNe() {
	new ScriptCommand("jmp_if_ne", "nnl", cmdJmpIfNe, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfNe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return instr->_args[2].getLabel();
}

void ScriptCommands::registerCmdJmpIfL() {
	new ScriptCommand("jmp_if_l", "nnl", cmdJmpIfL, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfL(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() >= instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return instr->_args[2].getLabel();
}

void ScriptCommands::registerCmdJmpIfG() {
	new ScriptCommand("jmp_if_g", "nnl", cmdJmpIfG, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfG(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() <= instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return instr->_args[2].getLabel();
}

void ScriptCommands::registerCmdWjmpIfNz() {
	new ScriptCommand("wjmp_if_nz", "nl", cmdWjmpIfNz, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmpIfNz(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == 0.0f) {
		return instr->_next;
	}

	script->_current = instr->_args[1].getLabel();
	return instr->_args[1].getLabel();
}

void ScriptCommands::registerCmdWjmpIfZ() {
	new ScriptCommand("wjmp_if_z", "nl", cmdWjmpIfZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmpIfZ(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() != 0.0f) {
		return instr->_next;
	}

	script->_current = instr->_args[1].getLabel();
	return instr->_args[1].getLabel();
}

void ScriptCommands::registerCmdWjmpIfL() {
	new ScriptCommand("wjmp_if_l", "nnl", cmdWjmpIfL, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmpIfL(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() >= instr->_args[1].getNumber()) {
		return instr->_next;
	}

	script->_current = instr->_args[2].getLabel();
	return instr->_args[2].getLabel();
}

void ScriptCommands::registerCmdJmpIfKey() {
	new ScriptCommand("jmp_if_key", "kl", cmdJmpIfKey, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfKey(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = script->_engine->_keyInput;

	keyInput->updateKeyEdge((uint8)(instr->_args[0].getKey() - keyInput->_keyState));

	if ((*instr->_args[0].getKey() & 0x80) != 0) {
		return instr->_args[1].getLabel();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdBlock() {
	new ScriptCommand("block", "k", cmdBlock, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdBlock(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = script->_engine->_keyInput;

	keyInput->updateKeyEdge((uint8)(instr->_args[0].getKey() - keyInput->_keyState));
	return instr->_next;
}

void ScriptCommands::registerCmdIfKey() {
	new ScriptCommand("if_key", "k", cmdIfKey, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfKey(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = script->_engine->_keyInput;

	keyInput->updateKeyEdge((uint8)(instr->_args[0].getKey() - keyInput->_keyState));

	if ((*instr->_args[0].getKey() & 0x80) != 0) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdEndif() {
	new ScriptCommand("endif", nullptr, cmdEndif, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdEndif(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdElse() {
	new ScriptCommand("else", nullptr, cmdElse, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdElse(ScriptCode *script, ScriptInstruction *instr) {
	return skipBlock(instr);
}

void ScriptCommands::registerCmdEndThread() {
	new ScriptCommand("end_thread", nullptr, cmdEndThread, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdEndThread(ScriptCode *script, ScriptInstruction *instr) {
	return nullptr;
}

void ScriptCommands::registerCmdBeginThread() {
	new ScriptCommand("begin_thread", nullptr, cmdBeginThread, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdBeginThread(ScriptCode *script, ScriptInstruction *instr) {
	ScriptInstruction *end = instr->_next;
	while (end && end->_command->_handler != cmdEndThread) {
		end = end->_next;
	}

	return script->_engine->_scriptEngine->forkThread(instr, script->_engine->_scriptEngine->_normalThreads, end);
}

void ScriptCommands::registerCmdBeginRthread() {
	new ScriptCommand("begin_rthread", nullptr, cmdBeginRthread, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdBeginRthread(ScriptCode *script, ScriptInstruction *instr) {
	ScriptInstruction *end = instr->_next;
	while (end && end->_command->_handler != cmdEndThread) {
		end = end->_next;
	}

	return script->_engine->_scriptEngine->forkThread(instr, script->_engine->_scriptEngine->_renderThreads, end);
}

void ScriptCommands::registerCmdIfG() {
	new ScriptCommand("if_g", "nn", cmdIfG, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfG(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() > instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfL() {
	new ScriptCommand("if_l", "nn", cmdIfL, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfL(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() < instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfGe() {
	new ScriptCommand("if_ge", "nn", cmdIfGe, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfGe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() >= instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfLe() {
	new ScriptCommand("if_le", "nn", cmdIfLe, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfLe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() <= instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfE() {
	new ScriptCommand("if_e", "nn", cmdIfE, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfE(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfNe() {
	new ScriptCommand("if_ne", "nn", cmdIfNe, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfNe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() != instr->_args[1].getNumber()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfNz() {
	new ScriptCommand("if_nz", "n", cmdIfNz, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfNz(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() != 0.0f) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfZ() {
	new ScriptCommand("if_z", "n", cmdIfZ, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfZ(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == 0.0f) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfInrange() {
	new ScriptCommand("if_inrange", "nnn", cmdIfInrange, 1, "if a<b && b<c then ...");
}

ScriptInstruction *ScriptCommands::cmdIfInrange(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() < instr->_args[1].getNumber()) {
		if (instr->_args[1].getNumber() < instr->_args[2].getNumber()) {
			return instr->_next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfOutrange() {
	new ScriptCommand("if_outrange", "nnn", cmdIfOutrange, 1, "if b<=a || b>=c then ...");
}

ScriptInstruction *ScriptCommands::cmdIfOutrange(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[1].getNumber() <= instr->_args[0].getNumber()) {
		return instr->_next;
	}

	if (instr->_args[1].getNumber() >= instr->_args[2].getNumber()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSwitch() {
	new ScriptCommand("switch", "n", cmdSwitch, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSwitch(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getNumber() == 0.0f) {
		instr->_args[0].setNumber(1.0f);
	} else {
		instr->_args[0].setNumber(0.0f);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdModifySentence() {
	new ScriptCommand("ModifySentence", "csisn", cmdModifySentence, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdModifySentence(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->setDialogTextFromTextTable(instr->_args[1].getString(), instr->_args[2].getInteger(), instr->_args[3].getString(), (int)(int64)instr->_args[4].getNumber());
	return instr->_next;
}

void ScriptCommands::registerCmdGetLastChoisePos() {
	new ScriptCommand("GetLastChoisePos", "ncs", cmdGetLastChoisePos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetLastChoisePos(ScriptCode *script, ScriptInstruction *instr) {
	Dialog *dialog = static_cast<Dialog *>(instr->_args[1].getCharacter()->_dialogs.find(instr->_args[2].getString()));
	int result = -1;

	if (dialog && dialog->_lastAnswer) {
		int position = 0;

		for (NamedNode *answer = dialog->_answers._first; answer; answer = answer->_next) {
			if (answer == dialog->_lastAnswer) {
				result = position;
			}

			++position;
		}
	}

	instr->_args[0].setNumber((float)result);
	return instr->_next;
}

void ScriptCommands::registerCmdSetChoise() {
	new ScriptCommand("SetChoise", "csnn", cmdSetChoise, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetChoise(ScriptCode *script, ScriptInstruction *instr) {
	Dialog *dialog = static_cast<Dialog *>(instr->_args[0].getCharacter()->_dialogs.find(instr->_args[1].getString()));
	if (dialog) {
		int position = 0;

		for (NamedNode *node = dialog->_answers._first; node; node = node->_next) {
			DialogAnswer *answer = static_cast<DialogAnswer *>(node);

			if ((double)position == instr->_args[2].getNumber()) {
				if (instr->_args[3].getNumber() == 0.0f) {
					answer->_flags |= 4;
				} else {
					answer->_flags &= ~4;
				}
			}

			++position;
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdRnd() {
	new ScriptCommand("Rnd", "nn", cmdRnd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRnd(ScriptCode *script, ScriptInstruction *instr) {
	int64 value = (int64)(script->_engine->frand() * instr->_args[1].getNumber());
	if ((double)value == instr->_args[1].getNumber()) {
		value = (int64)(float)((double)instr->_args[1].getNumber() - 1.0);
	}

	instr->_args[0].setNumber((float)value);
	return instr->_next;
}

void ScriptCommands::registerCmdMov() {
	new ScriptCommand("mov", "nn", cmdMov, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMov(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0]._primary.pointer) {
		instr->_args[0].setNumber(instr->_args[1].getNumber());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdAdd() {
	new ScriptCommand("add", "nn", cmdAdd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAdd(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	instr->_args[0].setNumber((float)((double)first + (double)second));
	return instr->_next;
}

void ScriptCommands::registerCmdDec() {
	new ScriptCommand("dec", "n", cmdDec, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDec(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].setNumber((float)((double)instr->_args[0].getNumber() - 1.0));
	return instr->_next;
}

void ScriptCommands::registerCmdInc() {
	new ScriptCommand("inc", "n", cmdInc, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdInc(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].setNumber((float)((double)instr->_args[0].getNumber() + 1.0));
	return instr->_next;
}

void ScriptCommands::registerCmdSub() {
	new ScriptCommand("sub", "nn", cmdSub, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSub(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	instr->_args[0].setNumber((float)((double)first - (double)second));
	return instr->_next;
}

void ScriptCommands::registerCmdMul() {
	new ScriptCommand("mul", "nn", cmdMul, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMul(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	instr->_args[0].setNumber((float)((double)first * (double)second));
	return instr->_next;
}

void ScriptCommands::registerCmdDiv() {
	new ScriptCommand("div", "nn", cmdDiv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDiv(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->_args[0].getNumber();
	float second = instr->_args[1].getNumber();

	instr->_args[0].setNumber((float)((double)first / (double)second));
	return instr->_next;
}

void ScriptCommands::registerCmdPrintn() {
	new ScriptCommand("printn", "sn", cmdPrintn, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPrintn(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_textOverlay->drawText(0.0f, 0.0f, 0xFFFFFF, "%s %f", instr->_args[0].getString(), (double)instr->_args[1].getNumber());
	return instr->_next;
}

void ScriptCommands::registerCmdPrintnXy() {
	new ScriptCommand("printn_xy", "nnsn", cmdPrintnXy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPrintnXy(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_textOverlay->drawText(instr->_args[0].getNumber(), instr->_args[1].getNumber(), 0xFFFFFF, "%s %f", instr->_args[2].getString(), (double)instr->_args[3].getNumber());
	return instr->_next;
}

void ScriptCommands::registerCmdPrintXy() {
	new ScriptCommand("print_xy", "nns", cmdPrintXy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPrintXy(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_textOverlay->drawText(instr->_args[0].getNumber(), instr->_args[1].getNumber(), 0xFFFFFF, "%s", instr->_args[2].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdScale() {
	new ScriptCommand("scale", "ennn", cmdScale, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdScale(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setPosition(instr->_args[1].getNumber(), instr->_args[2].getNumber(), instr->_args[3].getNumber());
	instr->_script->_lastEntity = instr->_args[0].getEntity();
	return instr->_next;
}

void ScriptCommands::registerCmdPlay() {
	new ScriptCommand("play", "ea", cmdPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlay(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->playAnim(instr->_args[1].getInteger(), 0);
	instr->_script->_lastEntity = instr->_args[0].getEntity();
	return instr->_next;
}

void ScriptCommands::registerCmdPlayl() {
	new ScriptCommand("playl", "ea", cmdPlayl, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayl(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->playAnim(instr->_args[1].getInteger(), 1);
	instr->_script->_lastEntity = instr->_args[0].getEntity();
	return instr->_next;
}

void ScriptCommands::registerCmdSetSpecialAction() {
	new ScriptCommand("SetSpecialAction", "c", cmdSetSpecialAction, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetSpecialAction(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->_state = kStateSpecialAction;
	return instr->_next;
}

void ScriptCommands::registerCmdWaitPlay() {
	new ScriptCommand("wait_play", "e", cmdWaitPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitPlay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getEntity()->getAnimStatus() == 2) {
		return instr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWaitLastPlay() {
	new ScriptCommand("wait_last_play", nullptr, cmdWaitLastPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitLastPlay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_script->_lastEntity->getAnimStatus() == 2) {
		return instr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetpos() {
	new ScriptCommand("setpos", "ea", cmdSetpos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetpos(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_args[0].getEntity();
	if (!entity->_animTable) {
		entity->_animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *entry = &entity->_animTable[instr->_args[1].getInteger()];

	entity->setScaledVector(&entry->startPosition);
	entity->setMatrix(3, &entry->startMatrix);
	instr->_script->_lastEntity = entity;
	return instr->_next;
}

void ScriptCommands::registerCmdSetp() {
	new ScriptCommand("setp", "ea", cmdSetp, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetp(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_args[0].getEntity();
	if (!entity->_animTable) {
		entity->_animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	entity->setScaledVector(&entity->_animTable[instr->_args[1].getInteger()].startPosition);
	instr->_script->_lastEntity = entity;
	return instr->_next;
}

void ScriptCommands::registerCmdCopyrtEeafAbs() {
	new ScriptCommand("copyrt_eeaf_abs", "eeaf", cmdCopyrtEeafAbs, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopyrtEeafAbs(ScriptCode *script, ScriptInstruction *instr) {
	Entity *target = instr->_args[0].getEntity();
	Entity *source = instr->_args[1].getEntity();
	Matrix3 rotation;

	if (!source->_animTable) {
		source->_animTable = source->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *entry = &source->_animTable[instr->_args[2].getInteger()];

	target->setScaledVector(&entry->startPosition);
	rotation.fromEuler(0.0f, (float)((double)(float)((double)instr->_args[3].getFloat() * kPi) / 180.0), 0.0f);
	target->setMatrix(3, &rotation);
	instr->_script->_lastEntity = target;
	return instr->_next;
}

void ScriptCommands::registerCmdCopyrtOffset() {
	new ScriptCommand("copyrt_offset", "eeeaf", cmdCopyrtOffset, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopyrtOffset(ScriptCode *script, ScriptInstruction *instr) {
	Entity *target = instr->_args[0].getEntity();
	Entity *base = instr->_args[1].getEntity();
	Entity *reference = instr->_args[2].getEntity();

	if (!base->_animTable) {
		base->_animTable = base->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *baseEntries = base->_animTable;

	if (!reference->_animTable) {
		reference->_animTable = reference->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *referenceEntry = &reference->_animTable[instr->_args[3].getInteger()];
	Vec3 basePosition;
	Vec3 difference;
	Vec3 offset;
	Vec3 scratch;
	Vec3 sum;
	Vec3 offsetOut;
	Matrix3 referenceMatrix;
	Matrix3 yaw;
	Matrix3 combined;

	base->getVector(&basePosition, 0);
	difference = *Vec3::subtract(&scratch, &referenceEntry->startPosition, &baseEntries->startPosition);
	referenceMatrix = referenceEntry->startMatrix;
	yaw.fromEuler(0.0f, (float)((double)(float)((double)instr->_args[4].getFloat() * kPi) / 180.0), 0.0f);
	offset = *yaw.transform(&offsetOut, &difference);
	combined.multiply(&yaw, &referenceMatrix);
	target->setVector(Vec3::add(&sum, &basePosition, &offset), 0);
	target->setMatrix(3, &combined);
	instr->_script->_lastEntity = target;
	return instr->_next;
}

void ScriptCommands::registerCmdCopyrtEef() {
	new ScriptCommand("copyrt_eef", "eef", cmdCopyrtEef, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopyrtEef(ScriptCode *script, ScriptInstruction *instr) {
	Entity *target = instr->_args[0].getEntity();
	Entity *source = instr->_args[1].getEntity();
	Vec3 position;
	Matrix3 rotation;

	if (!source->_animTable) {
		source->_animTable = source->buildAnimTable(nullptr, nullptr, 0);
	}

	source->getVector(&position, 0);
	target->setVector(&position, 0);
	rotation.fromEuler(0.0f, (float)((double)(float)((double)instr->_args[2].getFloat() * kPi) / 180.0), 0.0f);
	target->setMatrix(3, &rotation);
	instr->_script->_lastEntity = target;
	return instr->_next;
}

void ScriptCommands::registerCmdSetCharPosEntity() {
	new ScriptCommand("SetCharPos_Entity", "ce", cmdSetCharPosEntity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPosEntity(ScriptCode *script, ScriptInstruction *instr) {
	Entity *source = instr->_args[1].getEntity();
	if (source) {
		Character *character = instr->_args[0].getCharacter();

		if (!source->_animTable) {
			source->_animTable = source->buildAnimTable(nullptr, nullptr, 0);
		}

		Vec3 position = source->_animTable->startPosition;
		Matrix3 rotation = source->_animTable->startMatrix;

		character->_entity->setVector(&position, 0);
		character->_entity->setMatrix(3, &rotation);
		character->_position = position;
		character->_snapshotPosition = position;
		character->_lastGoodPosition = position;
		character->_tickStartPosition = position;
		character->_startPosition = position;
	} else {
		script->_engine->_debugLog->logError("SetCharPos_Entity non fatta");
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetCharPos2DEntity() {
	new ScriptCommand("SetCharPos2D_Entity", "cen", cmdSetCharPos2DEntity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPos2DEntity(ScriptCode *script, ScriptInstruction *instr) {
	Entity *source = instr->_args[1].getEntity();
	if (source) {
		Character *character = instr->_args[0].getCharacter();

		if (!source->_animTable) {
			source->_animTable = source->buildAnimTable(nullptr, nullptr, 0);
		}

		Vec3 position = source->_animTable->startPosition;
		Matrix3 rotation;

		character->_entity->setVector(&position, 0);
		rotation.fromEuler(0.0f, (float)((double)(float)((double)instr->_args[2].getNumber() * kPi) / 180.0), 0.0f);
		character->_entity->setMatrix(3, &rotation);
		character->_position = position;
		character->_snapshotPosition = position;
		character->_lastGoodPosition = position;
		character->_tickStartPosition = position;
		character->_startPosition = position;

		if (character == script->_engine->_world._mainCharacter) {
			script->_engine->_world._cameraChangedFlag = 1;
		}
	} else {
		script->_engine->_debugLog->logError("SetCharPos_Entity non fatta");
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetCharPosCoords() {
	new ScriptCommand("SetCharPos_Coords", "cffffff", cmdSetCharPosCoords, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPosCoords(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Vec3 target(instr->_args[1].getFloat(), instr->_args[2].getFloat(), instr->_args[3].getFloat());
	Vec3 lookAt(instr->_args[4].getFloat(), instr->_args[5].getFloat(), instr->_args[6].getFloat());
	Vec3 direction;
	Vec3 scratch;
	Vec3 reference(0.0f, 0.0f, 1.0f);
	Vec3 axis;

	direction = *Vec3::subtract(&scratch, &lookAt, &target);
	direction = *Vec3::normalize(&scratch, &direction);

	float angle = (float)acos((double)Vec3::dot(&reference, &direction));

	axis = *Vec3::cross(&scratch, &reference, &direction);
	axis = *Vec3::normalize(&scratch, &axis);
	direction._x = 0.0f;
	direction._z = 0.0f;

	if (axis._y <= 0.0f) {
		direction._y = angle;
	} else {
		direction._y = -angle;
	}

	character->_entity->setVector(&target, 0);
	character->_entity->rotateByVector(3, &direction, 0.0f);
	character->_position = target;
	character->_snapshotPosition = target;
	character->_lastGoodPosition = target;
	character->_tickStartPosition = target;
	character->_startPosition = target;
	return instr->_next;
}

void ScriptCommands::registerCmdUpdateCharScale() {
	new ScriptCommand("UpdateCharScale", "cs", cmdUpdateCharScale, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUpdateCharScale(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Entity *entity = character->_entity;
	Shape *shape = static_cast<Shape *>(instr->_world->_shapes.find(instr->_args[1].getString()));
	if (!shape) {
		script->_engine->_debugLog->logError("ge_Shape %s non trovato!!!", instr->_args[1].getString());
		warning("ScriptCommands::cmdUpdateCharScale(): shape '%s' not found", instr->_args[1].getString());
		return instr->_next;
	}

	if (!entity->_animTable) {
		entity->_animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 startPosition = entity->_animTable->startPosition;
	Vec3 scale;
	Vec3 position;

	entity->getPosition(&scale);
	entity->getVector(&position, 0);
	position._y = shape->_pointA._y;
	position._y = startPosition._y * scale._y + position._y;
	entity->setVector(&position, 0);
	character->_position = position;
	character->_snapshotPosition = position;
	character->_lastGoodPosition = position;
	character->_tickStartPosition = position;
	return instr->_next;
}

void ScriptCommands::registerCmdSetCharPosVector() {
	new ScriptCommand("SetCharPos_Vector", "cs", cmdSetCharPosVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPosVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->_world->_shapes.find(instr->_args[1].getString()));
	if (!shape) {
		script->_engine->_debugLog->logError("ge_Shape %s non trovato!!!", instr->_args[1].getString());
		warning("ScriptCommands::cmdSetCharPosVector(): shape '%s' not found", instr->_args[1].getString());
		return instr->_next;
	}

	character->placeAlongVector(shape);
	return instr->_next;
}

void ScriptCommands::registerCmdSetYInterpVector() {
	new ScriptCommand("SetY_Interp_Vector", "cs", cmdSetYInterpVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetYInterpVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->_world->_shapes.find(instr->_args[1].getString()));
	if (shape) {
		character->setYInterpolatedOnVector(shape);
	} else {
		script->_engine->_debugLog->logError("ge_Shape %s non trovato!!!", instr->_args[1].getString());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetYVector() {
	new ScriptCommand("SetY_Vector", "cs", cmdSetYVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetYVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->_world->_shapes.find(instr->_args[1].getString()));
	if (shape) {
		character->setYFromShape(shape);
	} else {
		script->_engine->_debugLog->logError("ge_Shape %s non trovato!!!", instr->_args[1].getString());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetEntityPosVector() {
	new ScriptCommand("SetEntityPos_Vector", "ss", cmdSetEntityPosVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetEntityPosVector(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_world->_scene->findEntity(instr->_args[0].getString());
	Shape *shape = static_cast<Shape *>(instr->_world->_shapes.find(instr->_args[1].getString()));
	if (shape && entity) {
		Vec3 start = shape->_pointA;
		Vec3 end = shape->_pointB;
		Vec3 direction;
		Vec3 scratch;
		Vec3 reference(0.0f, 0.0f, -1.0f);
		Vec3 axis;
		Vec3 position;

		direction = *Vec3::subtract(&scratch, &end, &start);
		direction = *Vec3::normalize(&scratch, &direction);

		float angle = (float)acos((double)Vec3::dot(&reference, &direction));

		axis = *Vec3::cross(&scratch, &reference, &direction);
		axis = *Vec3::normalize(&scratch, &axis);
		direction._x = 0.0f;
		direction._z = 0.0f;

		if (axis._y >= 0.0f) {
			direction._y = angle;
		} else {
			direction._y = -angle;
		}

		position = start;
		entity->setVector(&position, 0);
		entity->rotateByVector(3, &direction, 0.0f);
	} else {
		if (!shape) {
			script->_engine->_debugLog->showMessage("ge_Shape %s non trovato!!!", instr->_args[1].getString());
		}

		if (!entity) {
			script->_engine->_debugLog->showMessage("Entita' %s non trovata!!!", instr->_args[0].getString());
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdCloneEntity() {
	new ScriptCommand("CloneEntity", "ss.", cmdCloneEntity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCloneEntity(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdInsertInBackground() {
	new ScriptCommand("InsertInBackground", "re", cmdInsertInBackground, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdInsertInBackground(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getRoom()->_backgroundSet->add(instr->_args[1].getEntity());
	return instr->_next;
}

void ScriptCommands::registerCmdSetCharRotationVector() {
	new ScriptCommand("SetCharRotation_Vector", "cs", cmdSetCharRotationVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharRotationVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->_world->_shapes.find(instr->_args[1].getString()));
	if (!shape) {
		script->_engine->_debugLog->logError("ge_Shape %s non trovato!!!", instr->_args[1].getString());
		warning("ScriptCommands::cmdSetCharRotationVector(): shape '%s' not found", instr->_args[1].getString());
		return instr->_next;
	}

	if (!character->_entity->_animTable) {
		character->_entity->_animTable = character->_entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 start = shape->_pointA;
	Vec3 end = shape->_pointB;
	Vec3 direction;
	Vec3 scratch;
	Vec3 reference(0.0f, 0.0f, -1.0f);
	Vec3 axis;

	direction = *Vec3::subtract(&scratch, &end, &start);
	direction = *Vec3::normalize(&scratch, &direction);

	float angle = (float)acos((double)Vec3::dot(&reference, &direction));

	axis = *Vec3::cross(&scratch, &reference, &direction);
	axis = *Vec3::normalize(&scratch, &axis);
	direction._x = 0.0f;
	direction._z = 0.0f;

	if (axis._y >= 0.0f) {
		direction._y = angle;
	} else {
		direction._y = -angle;
	}

	character->_entity->rotateByVector(3, &direction, 0.0f);
	return instr->_next;
}

void ScriptCommands::registerCmdSetCameraMode() {
	new ScriptCommand("SetCameraMode", "i", cmdSetCameraMode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCameraMode(ScriptCode *script, ScriptInstruction *instr) {
	Character *mainCharacter = script->_engine->_world._mainCharacter;
	World *world = instr->_world;
	int mode = instr->_args[0].getInteger();
	if (mode == 1) {
		if (world->_pendingCameraBody) {
			world->_currentRoom->_cameraEntity = world->_pendingCameraBody;
		}

		world->updateCamera(mainCharacter, 0);
	}

	if (mode == 2) {
		world->updateCamera(mainCharacter, 1);
	}

	if (mode == 3) {
		script->_engine->_world._cameraChangedFlag = 1;
		world->updateCamera(mainCharacter, 2);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdLockCameraMode() {
	new ScriptCommand("LockCameraMode", nullptr, cmdLockCameraMode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLockCameraMode(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_cameraModeLocked = 1;
	return instr->_next;
}

void ScriptCommands::registerCmdUnLockCameraMode() {
	new ScriptCommand("UnLockCameraMode", nullptr, cmdUnLockCameraMode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnLockCameraMode(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_cameraModeLocked = 0;
	return instr->_next;
}

void ScriptCommands::registerCmdFakeCutScene() {
	new ScriptCommand("FakeCutScene", "s", cmdFakeCutScene, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFakeCutScene(ScriptCode *script, ScriptInstruction *instr) {
	instr->_character->say(instr->_args[0].getString(), 0, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdFakeDialog() {
	new ScriptCommand("FakeDialog", "s", cmdFakeDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFakeDialog(ScriptCode *script, ScriptInstruction *instr) {
	instr->_character->say(instr->_args[0].getString(), 0, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdSetSpotCameraParameters() {
	new ScriptCommand("SetSpotCameraParameters", "fffff", cmdSetSpotCameraParameters, 0, "SpotHeight,MaxSpotDeltaY,SpotDistance,SpotMinDistance,SpotSmooth");
}

ScriptInstruction *ScriptCommands::cmdSetSpotCameraParameters(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;

	engine->_spotCameraHeight = engine->metersToUnits(instr->_args[0].getFloat());
	engine->_spotCameraRaise = engine->metersToUnits(instr->_args[1].getFloat());
	engine->_spotCameraDistance = engine->metersToUnits(instr->_args[2].getFloat());
	engine->_spotCameraPullback = engine->metersToUnits(instr->_args[3].getFloat());
	engine->_spotCameraSmoothing = instr->_args[4].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdSetcamera() {
	new ScriptCommand("setcamera", "e", cmdSetcamera, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetcamera(ScriptCode *script, ScriptInstruction *instr) {
	World *world = instr->_world;
	if (world->_currentCameraMode != 3) {
		script->_engine->_scriptEngine->_savedCameraMode = world->_currentCameraMode;
	}

	world->_currentCameraEntity = instr->_args[0].getEntity();
	world->_scene->setCamera(instr->_args[0].getEntity());
	world->updateCamera(world->_mainCharacter, 3);
	return instr->_next;
}

void ScriptCommands::registerCmdSetEntityRotation() {
	new ScriptCommand("SetEntityRotation", "sf", cmdSetEntityRotation, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetEntityRotation(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_world->_scene->findEntity(instr->_args[0].getString());
	if (entity) {
		entity->rotate(3, 0.0f, (float)((double)(float)((double)instr->_args[1].getFloat() * kPi) / 180.0), 0.0f, 0.0f);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetfocus() {
	new ScriptCommand("setfocus", "s", cmdSetfocus, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetfocus(ScriptCode *script, ScriptInstruction *instr) {
	World *world = instr->_world;
	Entity *entity = world->_scene->findEntity(instr->_args[0].getString());
	if (entity) {
		if (world->_currentCameraMode) {
			world->_pendingCameraBody = entity;
		} else {
			if (script->_engine->_verboseParsing) {
				script->_engine->_debugLog->logError("..........setcamera %s", entity->getName());
			}

			world->_currentCameraEntity = entity;
			world->_scene->setCamera(entity);
			world->_currentRoom->_cameraEntity = entity;
			world->_pendingCameraBody = nullptr;
			world->updateCamera(world->_mainCharacter, 0);
		}
	} else {
		script->_engine->_debugLog->logError("ERROR, non trovo la camera %s per il set focus", instr->_args[0].getString());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetfocusOffsetEaef() {
	new ScriptCommand("setfocus_offset_eaef", "eaef", cmdSetfocusOffsetEaef, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetfocusOffsetEaef(ScriptCode *script, ScriptInstruction *instr) {
	World *world = instr->_world;
	Entity *target = instr->_args[0].getEntity();
	Entity *reference = instr->_args[2].getEntity();

	if (!target->_animTable) {
		target->_animTable = target->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *targetEntry = &target->_animTable[instr->_args[1].getInteger()];

	if (!reference->_animTable) {
		reference->_animTable = reference->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *referenceEntries = reference->_animTable;
	Vec3 referencePosition;
	Vec3 difference;
	Vec3 offset;
	Vec3 scratch;
	Vec3 sum;
	Vec3 offsetOut;
	Matrix3 yaw;

	reference->getVector(&referencePosition, 0);
	difference = *Vec3::subtract(&scratch, &targetEntry->startPosition, &referenceEntries->startPosition);
	yaw.fromEuler(0.0f, (float)((double)(float)((double)instr->_args[3].getFloat() * kPi) / 180.0), 0.0f);
	offset = *yaw.transform(&offsetOut, &difference);
	target->setVector(Vec3::add(&sum, &referencePosition, &offset), 0);
	target->setMatrix(3, &yaw);
	world->_currentCameraEntity = target;
	world->_scene->setCamera(target);
	world->_currentRoom->_cameraEntity = target;
	world->updateCamera(instr->_character, 0);
	instr->_script->_lastEntity = target;
	return instr->_next;
}

void ScriptCommands::registerCmdResetcamera() {
	new ScriptCommand("resetcamera", "e", cmdResetcamera, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetcamera(ScriptCode *script, ScriptInstruction *instr) {
	if (script->_engine->_verboseParsing) {
		script->_engine->_debugLog->logError("..........resetcamera %s", instr->_args[0].getEntity()->getName());
	}

	instr->_world->updateCamera(instr->_character, script->_engine->_scriptEngine->_savedCameraMode);
	return instr->_next;
}

void ScriptCommands::registerCmdSetplace() {
	new ScriptCommand("setplace", "r", cmdSetplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetplace(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = nullptr;
	World *world = nullptr;

	if (instr->_character) {
		character = instr->_character;
		world = instr->_world;
	} else if (script->_engine->_world._mainCharacter) {
		character = script->_engine->_world._mainCharacter;
		world = &script->_engine->_world;
	} else {
		script->_engine->_debugLog->fatalError("Cant execute SetPlace, don't find the main char");
		return instr->_next;
	}

	character->setPlace(instr->_args[0].getRoom());
	world->enterRoom(instr->_args[0].getRoom(), 0);

	if (world->_currentCameraMode == 3) {
		world->_currentCameraMode = script->_engine->_scriptEngine->_savedCameraMode;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdCsetplace() {
	new ScriptCommand("csetplace", "cr", cmdCsetplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsetplace(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (script->_engine->_world._mainCharacter == character) {
		character->setPlace(instr->_args[1].getRoom());
		instr->_world->enterRoom(instr->_args[1].getRoom(), 0);

		if (instr->_world->_currentCameraMode == 3) {
			instr->_world->_currentCameraMode = script->_engine->_scriptEngine->_savedCameraMode;
		}
	} else {
		character->setPlace(instr->_args[1].getRoom());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetmap() {
	new ScriptCommand("setmap", "rs", cmdSetmap, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetmap(ScriptCode *script, ScriptInstruction *instr) {
	Room *room = instr->_args[0].getRoom();
	bool found = false;

	for (int32 i = 0; i < room->_mapCount; ++i) {
		if (scumm_stricmp(room->_mapNames[i], instr->_args[1].getString()) == 0) {
			room->_currentMap = &room->_maps[i];
			found = true;
			break;
		}
	}

	if (!found) {
		script->_engine->_debugLog->showMessage("Map %s is not present in MapList of room %s(Map not set in room)!", instr->_args[1].getString(), room->_name);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdPortalsOff() {
	new ScriptCommand("portals_off", nullptr, cmdPortalsOff, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPortalsOff(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_scriptEngine->_portalsEnabledBeforeOff = script->_engine->_portalsEnabled;
	script->_engine->_portalsEnabled = 0;
	return instr->_next;
}

void ScriptCommands::registerCmdPortalsOn() {
	new ScriptCommand("portals_on", nullptr, cmdPortalsOn, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPortalsOn(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_portalsEnabled = script->_engine->_scriptEngine->_portalsEnabledBeforeOff;
	return instr->_next;
}

void ScriptCommands::registerCmdPlayMusic() {
	new ScriptCommand("Play_Music", "si", cmdPlayMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayMusic(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	if (scumm_stricmp("none", instr->_args[0].getString()) != 0) {
		snprintf(buffer, sizeof(buffer), "%s/music/%s", script->_engine->_gamePath, instr->_args[0].getString());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetNextMpCode() {
	new ScriptCommand("SetNextMpCode", "s", cmdSetNextMpCode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetNextMpCode(ScriptCode *script, ScriptInstruction *instr) {
	Common::strlcpy(script->_engine->_nextMpCodeText, instr->_args[0].getString(), sizeof(script->_engine->_nextMpCodeText));
	return instr->_next;
}

void ScriptCommands::registerCmdIfplace() {
	new ScriptCommand("ifplace", "r", cmdIfplace, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfplace(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_character->_room == instr->_args[0].getRoom()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfcplace() {
	new ScriptCommand("ifcplace", "cr", cmdIfcplace, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfcplace(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getCharacter()->_room == instr->_args[1].getRoom()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfCharInDialog() {
	new ScriptCommand("if_Char_InDialog", "c", cmdIfCharInDialog, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCharInDialog(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getCharacter()->_currentDialog) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfIsPlayingCut() {
	new ScriptCommand("if_Is_PlayingCut", nullptr, cmdIfIsPlayingCut, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsPlayingCut(ScriptCode *script, ScriptInstruction *instr) {
	if (script->_engine->_cutRunningPrevTick) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfIsOpenMenuInterface() {
	new ScriptCommand("if_Is_OpenMenuInterface", nullptr, cmdIfIsOpenMenuInterface, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsOpenMenuInterface(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = script->_engine->_world._menuInterface;
	bool open = false;

	if (menu) {
		open = menu->_isOpen != 0;
	}

	if (open) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfNoKeyPressed() {
	new ScriptCommand("if_No_Key_Pressed", nullptr, cmdIfNoKeyPressed, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfNoKeyPressed(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = script->_engine->_keyInput;
	if (!keyInput->anyKeyDown(keyInput->_keyState)) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfIsOpenInterface() {
	new ScriptCommand("if_Is_OpenInterface", nullptr, cmdIfIsOpenInterface, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsOpenInterface(ScriptCode *script, ScriptInstruction *instr) {
	Character *mainCharacter = script->_engine->_world._mainCharacter;
	bool open = false;

	if (mainCharacter->_interfaceObject) {
		open = mainCharacter->_interfaceObject->_isOpen != 0;
	}

	if (open) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfobjstate() {
	new ScriptCommand("ifobjstate", "ss", cmdIfobjstate, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfobjstate(ScriptCode *script, ScriptInstruction *instr) {
	GameObject *object = instr->_character->findObject(instr->_args[0].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", instr->_args[0].getString(), instr->_character->_name);
		return instr->_next;
	}

	if (object->flagsMatch(instr->_args[1].getString())) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfCobjstate() {
	new ScriptCommand("ifCobjstate", "css", cmdIfCobjstate, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCobjstate(ScriptCode *script, ScriptInstruction *instr) {
	GameObject *object = instr->_args[0].getCharacter()->findObject(instr->_args[1].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", instr->_args[0].getCharacter()->_name, instr->_character->_name);
		return instr->_next;
	}

	if (object->flagsMatch(instr->_args[2].getString())) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetobj() {
	new ScriptCommand("setobj", "ss", cmdSetobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetobj(ScriptCode *script, ScriptInstruction *instr) {
	GameObject *object = instr->_character->findObject(instr->_args[0].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", instr->_args[0].getString(), instr->_character->_name);
		return instr->_next;
	}

	object->parseText(instr->_character, instr->_args[1].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdCsetobj() {
	new ScriptCommand("csetobj", "css", cmdCsetobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsetobj(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	GameObject *object = character->findObject(instr->_args[1].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", instr->_args[1].getString(), character->_name);
		return instr->_next;
	}

	object->parseText(character, instr->_args[2].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdLinkentity() {
	new ScriptCommand("linkentity", "ees", cmdLinkentity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLinkentity(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[1].getEntity()->linkBody(instr->_args[0].getEntity(), instr->_args[2].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdLinksubobj() {
	new ScriptCommand("linksubobj", "eses", cmdLinksubobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLinksubobj(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[2].getEntity()->reparentChild(instr->_args[0].getEntity(), instr->_args[1].getString(), instr->_args[3].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdHide() {
	new ScriptCommand("hide", "e", cmdHide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHide(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setVisibility(4, 1);
	return instr->_next;
}

void ScriptCommands::registerCmdUnhide() {
	new ScriptCommand("unhide", "e", cmdUnhide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhide(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setVisibility(4, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdE3DHide() {
	new ScriptCommand("E3D_hide", "e", cmdE3DHide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3DHide(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setVisibility(2, 1);
	return instr->_next;
}

void ScriptCommands::registerCmdE3DUnhide() {
	new ScriptCommand("E3D_unhide", "e", cmdE3DUnhide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3DUnhide(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->setVisibility(2, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdE3DParse() {
	new ScriptCommand("E3D_parse", "s", cmdE3DParse, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3DParse(ScriptCode *script, ScriptInstruction *instr) {
	instr->_world->_scene->runScript(instr->_args[0].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdSetLightState() {
	new ScriptCommand("SetLightState", "en", cmdSetLightState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetLightState(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->_args[0].getEntity();
	if (entity->_kind == kEntityKindLight) {
		entity->setFlag(0x20000, (int)(int64)instr->_args[1].getNumber());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdShowIFace() {
	new ScriptCommand("ShowIFace", "n", cmdShowIFace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowIFace(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = script->_engine->_world._menuInterface;
	if (!menu) {
		warning("ScriptCommands::cmdShowIFace(): no menu interface");
		return instr->_next;
	}

	if (instr->_args[0].getNumber() == 0.0f) {
		menu->open(&script->_engine->_world);
	} else {
		menu->close(&script->_engine->_world);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdShowData() {
	new ScriptCommand("ShowData", "s", cmdShowData, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowData(ScriptCode *script, ScriptInstruction *instr) {
	Scene *scene = script->_engine->_world._scene;

	script->_engine->_lucifer->setTimeScale(0.0f);

	EntitySet *set = scene->newEntitySet(1, instr->_args[0].getString(), "createdset", 0, 0);
	if (set->_liveCount) {
		scene->showSet(set);
	}

	set->clear();
	delete set;
	script->_engine->_lucifer->setTimeScale(70.0f);
	return instr->_next;
}

void ScriptCommands::registerCmdSetStartPosition() {
	new ScriptCommand("SetStartPosition", "c", cmdSetStartPosition, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetStartPosition(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Vec3 position;

	character->_entity->getVector(&position, 0);
	character->_position = position;
	character->_lastGoodPosition = position;
	character->_flags &= ~kCharacterFlagActive;
	character->_snapshotPosition = position;
	return instr->_next;
}

void ScriptCommands::registerCmdUnlinkentity() {
	new ScriptCommand("unlinkentity", "e", cmdUnlinkentity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnlinkentity(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getEntity()->unlinkBody();
	return instr->_next;
}

void ScriptCommands::registerCmdSay() {
	new ScriptCommand("say", "s", cmdSay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_character) {
		instr->_character->say(instr->_args[0].getString(), 0, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSayn() {
	new ScriptCommand("sayn", "sn", cmdSayn, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSayn(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];

	if (instr->_character) {
		snprintf(buffer, sizeof(buffer), instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber());
		instr->_character->say(buffer, 0, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdCsay() {
	new ScriptCommand("csay", "cs", cmdCsay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsay(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->say(instr->_args[1].getString(), 0, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdCsayTextable() {
	new ScriptCommand("csay_Textable", "csn", cmdCsayTextable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsayTextable(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	TextTable *table = static_cast<TextTable *>(script->_engine->_textTableList.find(instr->_args[1].getString()));
	int32 line = (int32)(int64)(script->_engine->frand() * instr->_args[2].getNumber());
	if (table && line < table->_lineCount) {
		character->say(const_cast<char *>(table->getLine((uint32)line)), 0, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdCsayFromTextable() {
	new ScriptCommand("csay_FromTextable", "csn", cmdCsayFromTextable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsayFromTextable(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	TextTable *table = static_cast<TextTable *>(script->_engine->_textTableList.find(instr->_args[1].getString()));
	int32 line = (int32)(int64)instr->_args[2].getNumber();
	if (table && line < table->_lineCount) {
		character->say(const_cast<char *>(table->getLine((uint32)line)), 0, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWaitSay() {
	new ScriptCommand("wait_say", nullptr, cmdWaitSay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitSay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_character->_sayTicks > 0) {
		return instr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdCwaitSay() {
	new ScriptCommand("cwait_say", "c", cmdCwaitSay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCwaitSay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getCharacter()->_sayTicks > 0) {
		return instr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetDialogCameras() {
	new ScriptCommand("SetDialogCameras", "ee", cmdSetDialogCameras, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetDialogCameras(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_world._dialogCameraFirst = instr->_args[0].getEntity();
	script->_engine->_world._dialogCameraSecond = instr->_args[1].getEntity();
	return instr->_next;
}

void ScriptCommands::registerCmdCharon() {
	new ScriptCommand("charon", "c", cmdCharon, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCharon(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->setPlace(instr->_args[0].getCharacter()->_room);
	return instr->_next;
}

void ScriptCommands::registerCmdStartDialog() {
	new ScriptCommand("start_dialog", "cs", cmdStartDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStartDialog(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &script->_engine->_world;
	Character *character = instr->_args[0].getCharacter();
	if (!character->startDialog(instr->_args[1].getString())) {
		script->_engine->_debugLog->logError("non trovo il dialogo %s", instr->_args[1].getString());
	}

	instr->_script->_dialogCharacter = character;

	if (world->_currentCameraMode != 3) {
		world->_cameraModeBeforeDialog = world->_currentCameraMode;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdStartWork() {
	new ScriptCommand("start_work", "cf", cmdStartWork, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStartWork(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character) {
		character->_timerHook = (int)((int64)(float)((double)instr->_args[1].getFloat() * 70.0) + script->_engine->_display->_frameCount);
	} else {
		script->_engine->_debugLog->logError("non trovo il character %s", "(null)");
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWaitLastDialog() {
	new ScriptCommand("wait_last_dialog", nullptr, cmdWaitLastDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitLastDialog(ScriptCode *script, ScriptInstruction *instr) {
	Character *dialogCharacter = instr->_script->_dialogCharacter;
	if (!dialogCharacter) {
		warning("ScriptCommands::cmdWaitLastDialog(): no dialog was started by this script");
		return instr->_next;
	}

	if (dialogCharacter->_currentDialog) {
		return instr;
	}

	script->_engine->_world._dialogCameraFirst = nullptr;
	script->_engine->_world._dialogCameraSecond = nullptr;
	return instr->_next;
}

void ScriptCommands::registerCmdSetNoCameraReset() {
	new ScriptCommand("SetNoCameraReset", "cn", cmdSetNoCameraReset, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetNoCameraReset(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character) {
		character->_noCameraReset = (int)(int64)instr->_args[1].getNumber();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetCurrentAnimSet() {
	new ScriptCommand("SetCurrentAnimSet", "cs", cmdSetCurrentAnimSet, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCurrentAnimSet(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	AnimSet *animSet = static_cast<AnimSet *>(character->_animSets.find(instr->_args[1].getString()));
	if (animSet && animSet != character->_animSet) {
		character->_state = kStateChangeAnimSet;
		character->_lastStepKey = -1;
		character->_pendingAnimSet = animSet;
		character->_entity->setStateFlag(1, 1);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdUpdateInventory() {
	new ScriptCommand("UpdateInventory", "c", cmdUpdateInventory, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUpdateInventory(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->_interfaceObject->_carouselDirty = 1;
	return instr->_next;
}

void ScriptCommands::registerCmdIfobjselected() {
	new ScriptCommand("ifobjselected", "cs", cmdIfobjselected, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfobjselected(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	GameObject *object = character->findObject(instr->_args[1].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", character->_name, instr->_character->_name);
		return instr->_next;
	}

	if (character->_inventory.indexOfItem(object) == character->_inventory.getSelectedIndex()) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfobjininv() {
	new ScriptCommand("ifobjininv", "cs", cmdIfobjininv, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfobjininv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	GameObject *object = character->findObject(instr->_args[1].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", character->_name, instr->_character->_name);
		return instr->_next;
	}

	if (character->_inventory.containsItem(object)) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfallobjnoselected() {
	new ScriptCommand("ifallobjnoselected", "c", cmdIfallobjnoselected, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfallobjnoselected(ScriptCode *script, ScriptInstruction *instr) {
	if (!instr->_args[0].getCharacter()->_inventory._selectedCount) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdDeSelectObj() {
	new ScriptCommand("DeSelectObj", "cs", cmdDeSelectObj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDeSelectObj(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	int index = character->_inventory.indexOfName(instr->_args[1].getString());
	if (index == -1) {
		script->_engine->_debugLog->logError("Object %s is not present in inventory of character %s", instr->_args[1].getString(), character->_name);
	} else {
		character->_inventory.deselect(index);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetsample() {
	new ScriptCommand("setsample", "iS", cmdSetsample, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetsample(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_character;
	int slot = instr->_args[0].getInteger();
	if (slot < 0 || slot >= 16) {
		warning("ScriptCommands::cmdSetsample(): sample slot %d out of range", slot);
		return instr->_next;
	}

	if (character->_samples[slot]) {
		if (script->_engine->_verboseParsing) {
			script->_engine->_debugLog->logError("Modify sample %d", slot);
		}
	} else {
		++character->_sampleCount;

		if (script->_engine->_verboseParsing) {
			script->_engine->_debugLog->logError("Create new sample %d", slot);
		}
	}

	character->_samples[slot] = instr->_args[1].getSample();
	return instr->_next;
}

void ScriptCommands::registerCmdAddobjininv() {
	new ScriptCommand("addobjininv", "cs", cmdAddobjininv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAddobjininv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	Character *mainCharacter = script->_engine->_world._mainCharacter;
	GameObject *object = character->findObject(instr->_args[1].getString());
	if (!object) {
		script->_engine->_debugLog->fatalError("Cant Find obj %s executing the %s script", instr->_args[1].getString(), instr->_character->_name);
		return instr->_next;
	}

	if (!character->_inventory.containsItem(object)) {
		object->parseText(character, "pickable FALSE examinable FALSE assigned TRUE");
		character->_inventory.insertItem(object, character->_interfaceObject->_centerIndex);
		script->_engine->_world._scene->hide(object->_entity);

		if (mainCharacter->_room->_objectSet) {
			mainCharacter->_room->_objectSet->removeByName(object->_entity->getName());
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSubobjininv() {
	new ScriptCommand("subobjininv", "cs", cmdSubobjininv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSubobjininv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	int index = character->_inventory.indexOfName(instr->_args[1].getString());
	if (index != -1) {
		GameObject *item = static_cast<GameObject *>(character->_inventory.getItem(index));
		Interface *interfaceObject = character->_interfaceObject;
		if (interfaceObject->_centerIndex > index || (index == character->_inventory._itemCount - 1 && index && interfaceObject->_centerIndex == index)) {
			--interfaceObject->_centerIndex;
			interfaceObject->_startAngle = (float)((double)interfaceObject->_startAngle - (double)(float)((double)(float)((double)(float)(360.0 / (double)interfaceObject->_slotCount) * kPi) / 180.0));
		}

		character->_inventory.removeItem(index);
		script->_engine->_world._scene->hide(item->_entity);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSelectObjInInv() {
	new ScriptCommand("SelectObjInInv", "cs", cmdSelectObjInInv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSelectObjInInv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	int index = character->_inventory.indexOfName(instr->_args[1].getString());
	if (index != -1) {
		character->_inventory.select(index);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdIfHeHasMoney() {
	new ScriptCommand("ifHeHasMoney", "ci", cmdIfHeHasMoney, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfHeHasMoney(ScriptCode *script, ScriptInstruction *instr) {
	if ((double)instr->_args[1].getInteger() <= instr->_args[0].getCharacter()->_fighter->_money) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfInDialog() {
	new ScriptCommand("ifInDialog", nullptr, cmdIfInDialog, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfInDialog(ScriptCode *script, ScriptInstruction *instr) {
	Character *dialogCharacter = instr->_script->_dialogCharacter;
	if (!dialogCharacter) {
		warning("ScriptCommands::cmdIfInDialog(): no dialog was started by this script");
		return skipBlock(instr);
	}

	if (dialogCharacter->_currentDialog) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfcombine() {
	new ScriptCommand("ifcombine", "ss", cmdIfcombine, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfcombine(ScriptCode *script, ScriptInstruction *instr) {
	Character *mainCharacter = script->_engine->_world._mainCharacter;
	Inventory *inventory = &mainCharacter->_inventory;
	Interface *interfaceObject = mainCharacter->_interfaceObject;
	GameObject *first = static_cast<GameObject *>(inventory->getSelectedItemIfNamed(instr->_args[0].getString()));
	if (!first && interfaceObject->_selectedItem && scumm_stricmp(instr->_args[0].getString(), interfaceObject->_selectedItem->_name) == 0) {
		first = interfaceObject->_selectedItem;
	}

	GameObject *second = static_cast<GameObject *>(inventory->getSelectedItemIfNamed(instr->_args[1].getString()));
	if (!second && interfaceObject->_selectedItem && scumm_stricmp(instr->_args[1].getString(), interfaceObject->_selectedItem->_name) == 0) {
		second = interfaceObject->_selectedItem;
	}

	bool combined = first && second && ((first->_flags & kObjectFlagCombined) == 0 || (second->_flags & kObjectFlagCombined) == 0);
	if (combined) {
		int firstIndex = inventory->indexOfItem(first);
		if (firstIndex != -1) {
			inventory->deselect(firstIndex);
		}

		int secondIndex = inventory->indexOfItem(second);
		if (secondIndex != -1) {
			inventory->deselect(secondIndex);
		}

		first->_flags |= kObjectFlagCombined;
		second->_flags |= kObjectFlagCombined;
		interfaceObject->_combineFlag = 1;
	}

	if (combined) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdAddmoney() {
	new ScriptCommand("addmoney", "ci", cmdAddmoney, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAddmoney(ScriptCode *script, ScriptInstruction *instr) {
	Fighter *fighter = instr->_args[0].getCharacter()->_fighter;

	fighter->_money = (float)((double)instr->_args[1].getInteger() + fighter->_money);
	return instr->_next;
}

void ScriptCommands::registerCmdPlayFilm() {
	new ScriptCommand("play_film", "s", cmdPlayFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayFilm(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	char buffer[kLongPathBufferSize];

	engine->_audioManager->pushClassVolume(5, 0);
	snprintf(buffer, sizeof(buffer), "%s/%s/extras/%s", engine->_gamePath, engine->_mainplaceName, instr->_args[0].getString());
	instr->_script->_film = Film::open(buffer);

	if (!instr->_script->_film) {
		engine->_debugLog->logError("Error opening FILM %s", buffer);
	}

	engine->_busyThisTick = 1;
	engine->_cutRunningThisTick = 1;
	return instr->_next;
}

void ScriptCommands::registerCmdPlayCDFilm() {
	new ScriptCommand("play_CD_film", "s", cmdPlayCDFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayCDFilm(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	ScriptEngine *scriptEngine = engine->_scriptEngine;
	char buffer[kLongPathBufferSize];

	engine->_audioManager->pushClassVolume(5, 0);

	if (engine->_aviFromCd) {
		snprintf(buffer, sizeof(buffer), "%s", instr->_args[0].getString());
		instr->_script->_film = Film::open(buffer);

		if (instr->_script->_film) {
			scriptEngine->_playCdFilmFrameDrawn = 0;
			return instr->_next;
		}

		engine->_cutRunningThisTick = 1;
		engine->_busyThisTick = 1;

		if (!scriptEngine->_playCdFilmFrameDrawn) {
			GameImage *warningImage = engine->_world._cdWarningImage;
			if (warningImage) {
				engine->_lucifer->beginFrame(0);
				warningImage->blit(0);
				engine->_lucifer->endFrame();
				engine->_lucifer->beginFrame(0);
				warningImage->blit(0);
				engine->_lucifer->endFrame();
			}

			scriptEngine->_playCdFilmFrameDrawn = 1;
		}

		return instr;
	}

	snprintf(buffer, sizeof(buffer), "%s/%s", engine->_gamePath, instr->_args[0].getString());
	instr->_script->_film = Film::open(buffer);
	return instr->_next;
}

void ScriptCommands::registerCmdWaitLastFilm() {
	new ScriptCommand("wait_last_film", nullptr, cmdWaitLastFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitLastFilm(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;
	int playing = 0;

	if (instr->_script->_film) {
		playing = Film::update(instr->_script->_film, 0);
	}

	engine->_cutRunningThisTick = 1;
	engine->_busyThisTick = 1;

	if (playing && !engine->_skipPressed) {
		return instr;
	}

	engine->_audioManager->popClassVolume(5);
	engine->_skipPressed = 0;

	if (instr->_script->_film) {
		Film::close(instr->_script->_film);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdLastframeFilm() {
	new ScriptCommand("lastframe_film", nullptr, cmdLastframeFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLastframeFilm(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_display->captureFrame();
	script->_engine->_lucifer->presentDisplay();
	script->_engine->_display->restoreFrame();
	return instr->_next;
}

void ScriptCommands::registerCmdHide3d() {
	new ScriptCommand("hide3d", nullptr, cmdHide3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHide3d(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_lucifer->_enabled3D = 0;
	return instr->_next;
}

void ScriptCommands::registerCmdUnhide3d() {
	new ScriptCommand("unhide3d", nullptr, cmdUnhide3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhide3d(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_lucifer->_enabled3D = 1;
	return instr->_next;
}

void ScriptCommands::registerCmdDisable3d() {
	new ScriptCommand("disable3d", nullptr, cmdDisable3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisable3d(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_lucifer->_enabled3D = 0;
	script->_engine->_lucifer->setTimeScale(0.0f);
	return instr->_next;
}

void ScriptCommands::registerCmdEnable3d() {
	new ScriptCommand("enable3d", nullptr, cmdEnable3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdEnable3d(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_lucifer->_enabled3D = 1;
	script->_engine->_lucifer->setTimeScale(script->_engine->_gameTick->_ticksPerSecond);
	return instr->_next;
}

void ScriptCommands::registerCmdPlaysample() {
	new ScriptCommand("playsample", "Si", cmdPlaysample, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlaysample(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = instr->_args[0].getSample();
	if (sample) {
		sample->playPositioned(instr->_args[1].getInteger(), instr->_script->_type, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdPlaysampleByIndex() {
	new ScriptCommand("playsample_byIndex", "snn", cmdPlaysampleByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlaysampleByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d.wav", instr->_args[0].getString(), (uint32)(int64)instr->_args[1].getNumber());

	Sound *sample = script->_engine->_audioManager->findSample(buffer, 0);
	if (sample) {
		sample->playPositioned((int)(int64)instr->_args[2].getNumber(), instr->_script->_type, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWaitTime() {
	new ScriptCommand("wait_time", "n", cmdWaitTime, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitTime(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_script->_waitCounter == ScriptCode::kWaitIdle) {
		instr->_script->_waitCounter = (int)(int64)(float)((double)instr->_args[0].getNumber() * script->_engine->_gameTick->_ticksPerSecond);
	}

	instr->_script->_waitCounter -= script->_engine->_display->_framesSinceReset;

	if (instr->_script->_waitCounter >= 0) {
		return instr;
	}

	instr->_script->_waitCounter = ScriptCode::kWaitIdle;
	return instr->_next;
}

void ScriptCommands::registerCmdWaitFrames() {
	new ScriptCommand("wait_frames", "n", cmdWaitFrames, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitFrames(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_script->_waitCounter == ScriptCode::kWaitIdle) {
		instr->_script->_waitCounter = (int)(int64)instr->_args[0].getNumber();
	}

	if (--instr->_script->_waitCounter >= 0) {
		return instr;
	}

	instr->_script->_waitCounter = ScriptCode::kWaitIdle;
	return instr->_next;
}

void ScriptCommands::registerCmdHideDialog() {
	new ScriptCommand("Hide_Dialog", nullptr, cmdHideDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideDialog(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_character) {
		instr->_character->_dialogHidden = 1;
	} else {
		script->_engine->_world._mainCharacter->_dialogHidden = 1;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdUnhideDialog() {
	new ScriptCommand("Unhide_Dialog", nullptr, cmdUnhideDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideDialog(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_character) {
		instr->_character->_dialogHidden = 0;
	} else {
		script->_engine->_world._mainCharacter->_dialogHidden = 0;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdQuitGame() {
	new ScriptCommand("quit_game", nullptr, cmdQuitGame, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdQuitGame(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->fatalExit();
	return instr->_next;
}

void ScriptCommands::registerCmdRestoreMainplace() {
	new ScriptCommand("RestoreMainplace", "s", cmdRestoreMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRestoreMainplace(ScriptCode *script, ScriptInstruction *instr) {
	int mainplaceIndex;
	const char *name = script->_engine->_saveManager->readMainplaceIndex(instr->_args[0].getString(), &mainplaceIndex);
	if (name) {
		script->_engine->_mainplaceChangePending = 1;
		Common::strlcpy(script->_engine->_pendingMainplaceName, name, sizeof(script->_engine->_pendingMainplaceName));
	}

	return instr->_next;
}

void ScriptCommands::registerCmdGetSavedMainplace() {
	new ScriptCommand("GetSavedMainplace", "ns", cmdGetSavedMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetSavedMainplace(ScriptCode *script, ScriptInstruction *instr) {
	int index = 0;

	script->_engine->_saveManager->readMainplaceIndex(instr->_args[1].getString(), &index);
	instr->_args[0].setNumber((float)index);
	return instr->_next;
}

void ScriptCommands::registerCmdSaveMainplace() {
	new ScriptCommand("SaveMainplace", "ss", cmdSaveMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSaveMainplace(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_saveManager->writeMainplaceIndex(instr->_args[0].getString(), instr->_args[1].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdChangeMainplace() {
	new ScriptCommand("ChangeMainplace", "s", cmdChangeMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdChangeMainplace(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_mainplaceChangePending = 1;
	Common::strlcpy(script->_engine->_pendingMainplaceName, instr->_args[0].getString(), sizeof(script->_engine->_pendingMainplaceName));
	return instr->_next;
}

void ScriptCommands::registerCmdChangeMainplaceTTable() {
	new ScriptCommand("ChangeMainplaceTTable", "sn", cmdChangeMainplaceTTable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdChangeMainplaceTTable(ScriptCode *script, ScriptInstruction *instr) {
	TextTable *table = static_cast<TextTable *>(script->_engine->_textTableList.find(instr->_args[0].getString()));
	if (table) {
		float line = instr->_args[1].getNumber();
		if ((double)table->_lineCount > line) {
			script->_engine->_mainplaceChangePending = 1;
			Common::strlcpy(script->_engine->_pendingMainplaceName, table->getLine((int)(int64)instr->_args[1].getNumber()), sizeof(script->_engine->_pendingMainplaceName));
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdFacefilm() {
	new ScriptCommand("facefilm", "cii", cmdFacefilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFacefilm(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	int index = instr->_args[1].getInteger();
	if (index < 0 || index >= 8) {
		warning("ScriptCommands::cmdFacefilm(): film index %d out of range", index);
		return instr->_next;
	}

	if (character->_filmTextures[index]) {
		character->_faceLayer->setTexture(static_cast<E3d::FlcPlayer *>(character->_filmTextures[index]), instr->_args[2].getInteger());
	}

	character->_faceFilm = instr->_args[2].getInteger();
	return instr->_next;
}

void ScriptCommands::registerCmdCopymat() {
	new ScriptCommand("copymat", "ss", cmdCopymat, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopymat(ScriptCode *script, ScriptInstruction *instr) {
	Layer *destination = instr->_world->_scene->getLayer(instr->_args[0].getString(), 8, nullptr);
	Layer *source = instr->_world->_scene->getLayer(instr->_args[1].getString(), 8, nullptr);
	if (destination && source) {
		destination->copyFrom(source);
		delete destination;
		delete source;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdStartchat() {
	new ScriptCommand("startchat", "c", cmdStartchat, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStartchat(ScriptCode *script, ScriptInstruction *instr) {
	return instr->_next;
}

void ScriptCommands::registerCmdIfvargreat() {
	new ScriptCommand("ifvargreat", "vf", cmdIfvargreat, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvargreat(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[1].getFloat() < instr->_args[0].getVariable()->_value) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarless() {
	new ScriptCommand("ifvarless", "vf", cmdIfvarless, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarless(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[1].getFloat() > instr->_args[0].getVariable()->_value) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvargreateq() {
	new ScriptCommand("ifvargreateq", "vf", cmdIfvargreateq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvargreateq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[1].getFloat() <= instr->_args[0].getVariable()->_value) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarlesseq() {
	new ScriptCommand("ifvarlesseq", "vf", cmdIfvarlesseq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarlesseq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[1].getFloat() >= instr->_args[0].getVariable()->_value) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvareq() {
	new ScriptCommand("ifvareq", "vf", cmdIfvareq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvareq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[1].getFloat() == instr->_args[0].getVariable()->_value) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarnoteq() {
	new ScriptCommand("ifvarnoteq", "vf", cmdIfvarnoteq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarnoteq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[1].getFloat() != instr->_args[0].getVariable()->_value) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvartrue() {
	new ScriptCommand("ifvartrue", "vf", cmdIfvartrue, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvartrue(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getVariable()->_value != 0.0f) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarfalse() {
	new ScriptCommand("ifvarfalse", "vf", cmdIfvarfalse, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarfalse(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getVariable()->_value == 0.0f) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdVarset() {
	new ScriptCommand("varset", "vf", cmdVarset, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVarset(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getVariable()->_value = instr->_args[1].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdVaradd() {
	new ScriptCommand("varadd", "vf", cmdVaradd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVaradd(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->_args[0].getVariable();

	variable->_value = (float)((double)instr->_args[1].getFloat() + (double)variable->_value);
	return instr->_next;
}

void ScriptCommands::registerCmdVarsub() {
	new ScriptCommand("varsub", "vf", cmdVarsub, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVarsub(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->_args[0].getVariable();

	variable->_value = (float)((double)variable->_value - (double)instr->_args[1].getFloat());
	return instr->_next;
}

void ScriptCommands::registerCmdVarmultiply() {
	new ScriptCommand("varmultiply", "vf", cmdVarmultiply, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVarmultiply(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->_args[0].getVariable();

	variable->_value = (float)((double)instr->_args[1].getFloat() * (double)variable->_value);
	return instr->_next;
}

void ScriptCommands::registerCmdVardivide() {
	new ScriptCommand("vardivide", "vf", cmdVardivide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVardivide(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->_args[0].getVariable();

	variable->_value = (float)((double)variable->_value / (double)instr->_args[1].getFloat());
	return instr->_next;
}

void ScriptCommands::registerCmdSetchGhostfx() {
	new ScriptCommand("setch_ghostfx", "ciiii", cmdSetchGhostfx, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetchGhostfx(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	int color = instr->_args[3].getInteger() | (instr->_args[2].getInteger() << 8) | (instr->_args[1].getInteger() << 16);

	if (character->_faceLayer) {
		character->_faceLayer->setColor(color, 0);
	}

	if (character->_bodyLayer) {
		character->_bodyLayer->setColor(color, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetWaitState() {
	new ScriptCommand("SetWaitState", "ci", cmdSetWaitState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetWaitState(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();

	if (instr->_args[1].getInteger()) {
		character->_state = kStateWait;
	} else {
		character->_state = 0;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetchar() {
	new ScriptCommand("setchar", "cs", cmdSetchar, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetchar(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->parseFromText(&script->_engine->_world, instr->_args[1].getString());
	return instr->_next;
}

void ScriptCommands::registerCmdIfcharstate() {
	new ScriptCommand("ifcharstate", "cs", cmdIfcharstate, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfcharstate(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getCharacter()->matchesFlagKeywords(instr->_args[1].getString())) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdShutup() {
	new ScriptCommand("Shutup", "c", cmdShutup, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShutup(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->stopSay();
	return instr->_next;
}

void ScriptCommands::registerCmdShutupAll() {
	new ScriptCommand("ShutupAll", nullptr, cmdShutupAll, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShutupAll(ScriptCode *script, ScriptInstruction *instr) {
	for (NamedNode *node = script->_engine->_world._characters._first; node; node = node->_next) {
		static_cast<Character *>(node)->stopSay();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdShutupAllNPG() {
	new ScriptCommand("ShutupAll_NPG", nullptr, cmdShutupAllNPG, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShutupAllNPG(ScriptCode *script, ScriptInstruction *instr) {
	for (NamedNode *node = script->_engine->_world._characters._first; node; node = node->_next) {
		if (script->_engine->_world._mainCharacter != node) {
			static_cast<Character *>(node)->stopSay();
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdWaitNoCollide() {
	new ScriptCommand("Wait_NoCollide", "c", cmdWaitNoCollide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitNoCollide(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	int rangeCollisions = character->collidesWithObjectRanges();
	if (character->collidesWithCharacters() + rangeCollisions) {
		return instr;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetAttackDelay() {
	new ScriptCommand("SetAttackDelay", "cff", cmdSetAttackDelay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAttackDelay(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();

	character->_attackDelayMin = (int)(int64)instr->_args[1].getFloat();
	character->_attackDelayMax = (int)(int64)instr->_args[2].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdSetAttackPauseLength() {
	new ScriptCommand("SetAttackPauseLength", "cff", cmdSetAttackPauseLength, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAttackPauseLength(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();

	character->_attackPauseLengthMin = (int)(int64)instr->_args[1].getFloat();
	character->_attackPauseLengthMax = (int)(int64)instr->_args[2].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdSetAttackPauseStat() {
	new ScriptCommand("SetAttackPauseStat", "cff", cmdSetAttackPauseStat, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAttackPauseStat(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();

	character->_attackPauseMin = (int)(int64)instr->_args[1].getFloat();
	character->_attackPauseMax = (int)(int64)instr->_args[2].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdSetJumpAttack() {
	new ScriptCommand("SetJumpAttack", "cff", cmdSetJumpAttack, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetJumpAttack(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();

	character->_addJumpRange = instr->_args[1].getFloat();
	character->_jumpLength = instr->_args[2].getFloat();
	return instr->_next;
}

void ScriptCommands::registerCmdSetHandicap() {
	new ScriptCommand("SetHandicap", "csff", cmdSetHandicap, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetHandicap(ScriptCode *script, ScriptInstruction *instr) {
	AnimSet *animSet = static_cast<AnimSet *>(instr->_args[0].getCharacter()->_animSets.find(instr->_args[1].getString()));
	if (animSet) {
		animSet->_handicapAllowed = (int)(int64)instr->_args[2].getFloat();
		animSet->_handicapWindow = (int)(int64)instr->_args[3].getFloat();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdForceCharStay() {
	new ScriptCommand("ForceCharStay", "c", cmdForceCharStay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdForceCharStay(ScriptCode *script, ScriptInstruction *instr) {
	instr->_args[0].getCharacter()->playFirstAnim();
	return instr->_next;
}

void ScriptCommands::registerCmdMenuOff() {
	new ScriptCommand("MenuOff", nullptr, cmdMenuOff, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuOff(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = script->_engine->_world._menuInterface;
	if (menu) {
		menu->_isOpen = 0;
		script->_engine->_lucifer->_enabled3D = 1;
		menu->_closeDelay = 100;
		instr->_world->clearInterfaceSelection();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdDisableInterface() {
	new ScriptCommand("DisableInterface", "i", cmdDisableInterface, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableInterface(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_interfaceDisabled = instr->_args[0].getInteger();
	return instr->_next;
}

void ScriptCommands::registerCmdDisableMenuInterface() {
	new ScriptCommand("DisableMenuInterface", "i", cmdDisableMenuInterface, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableMenuInterface(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = script->_engine->_world._menuInterface;
	if (menu) {
		menu->_disabled = instr->_args[0].getInteger();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdDisableChangeOfWeapon() {
	new ScriptCommand("DisableChangeOfWeapon", "i", cmdDisableChangeOfWeapon, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableChangeOfWeapon(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_world._disableChangeOfWeapon = instr->_args[0].getInteger();
	return instr->_next;
}

void ScriptCommands::registerCmdDisableCollision() {
	new ScriptCommand("DisableCollision", "i", cmdDisableCollision, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableCollision(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_world._disableCollision = instr->_args[0].getInteger();
	return instr->_next;
}

void ScriptCommands::registerCmdDisableCombatMusic() {
	new ScriptCommand("DisableCombatMusic", "i", cmdDisableCombatMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableCombatMusic(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_combatMusicDisabled = instr->_args[0].getInteger();
	return instr->_next;
}

void ScriptCommands::registerCmdReserveExecut() {
	new ScriptCommand("reserve_execut", nullptr, cmdReserveExecut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdReserveExecut(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	scriptEngine->_portalsEnabledReserved = script->_engine->_portalsEnabled;
	scriptEngine->_executReserved = 1;
	script->_engine->_portalsEnabled = 0;
	return instr->_next;
}

void ScriptCommands::registerCmdFreeExecut() {
	new ScriptCommand("free_execut", nullptr, cmdFreeExecut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFreeExecut(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	scriptEngine->_executReserved = 0;
	script->_engine->_portalsEnabled = scriptEngine->_portalsEnabledReserved;
	return instr->_next;
}

void ScriptCommands::registerCmdClearAll() {
	new ScriptCommand("ClearAll", nullptr, cmdClearAll, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdClearAll(ScriptCode *script, ScriptInstruction *instr) {
	Lucifer *lucifer = script->_engine->_lucifer;

	script->_engine->_world._scene->resetTransient();
	lucifer->beginFrame(0);
	lucifer->endScene();
	lucifer->endFrame();
	lucifer->beginFrame(0);
	lucifer->endScene();
	lucifer->endFrame();
	return instr->_next;
}

void ScriptCommands::registerCmdResetPngPosition() {
	new ScriptCommand("ResetPngPosition", "r", cmdResetPngPosition, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetPngPosition(ScriptCode *script, ScriptInstruction *instr) {
	Room *room = instr->_args[0].getRoom();
	if (room) {
		for (NamedNode *node = script->_engine->_world._characters._first; node; node = node->_next) {
			Character *character = static_cast<Character *>(node);
			if (character->_room == room && (character->_flags & kCharacterFlagVisible) != 0 && character->_autoWalk && character != script->_engine->_world._mainCharacter && character->_state != kStateWait) {
				character->setPosition(character->_startPosition._x, character->_startPosition._y, character->_startPosition._z, 0);
			}
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdHideCharacter() {
	new ScriptCommand("Hide_Character", "c", cmdHideCharacter, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideCharacter(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character->_entity) {
		character->_entity->setVisibility(4, 1);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdUnhideCharacter() {
	new ScriptCommand("Unhide_Character", "c", cmdUnhideCharacter, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideCharacter(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->_args[0].getCharacter();
	if (character->_entity) {
		character->_entity->setVisibility(4, 0);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSetMainPlayer() {
	new ScriptCommand("SetMainPlayer", "c", cmdSetMainPlayer, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetMainPlayer(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &script->_engine->_world;
	Character *character = instr->_args[0].getCharacter();

	character->_controlType = 0;

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *other = static_cast<Character *>(node);
		if (character != other && !other->_controlType) {
			other->_controlType = 2;
		}
	}

	world->_mainCharacter = character;
	character->setPlace(character->_room);
	world->enterRoom(character->_room, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdIfIsMainChar() {
	new ScriptCommand("ifIsMainChar", "c", cmdIfIsMainChar, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsMainChar(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->_args[0].getCharacter() == script->_engine->_world._mainCharacter) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetClassVolume() {
	new ScriptCommand("SetClassVolume", "in", cmdSetClassVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetClassVolume(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = script->_engine->_audioManager;
	int classId = instr->_args[0].getInteger();
	if (classId < 0 || classId >= 8) {
		warning("ScriptCommands::cmdSetClassVolume(): audio class %d out of range", classId);
		return instr->_next;
	}

	audio->_classVolume[classId] = instr->_args[1].getNumber();
	audio->refreshClassVolumes(classId);
	return instr->_next;
}

void ScriptCommands::registerCmdSetGlobalMasterVolume() {
	new ScriptCommand("SetGlobalMasterVolume", "n", cmdSetGlobalMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetGlobalMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_audioManager->_masterVolume = instr->_args[0].getNumber();
	return instr->_next;
}

void ScriptCommands::registerCmdHitfx() {
	new ScriptCommand("hitfx", "csn", cmdHitfx, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHitfx(ScriptCode *script, ScriptInstruction *instr) {
	CharacterCombat *combat = script->_engine->_characterCombat;
	Character *character = instr->_args[0].getCharacter();

	if (combat->findHitParts()) {
		if (character->_entity) {
			Vec3 forward;
			Vec3 position;

			character->_entity->getForwardVector(&forward);

			SensorDef *sensorDef = static_cast<SensorDef *>(character->_animSet->_sensorDefs.find(instr->_args[1].getString()));
			if (sensorDef) {
				static_cast<EntityFilm *>(sensorDef->_film)->getVector(&position);
				combat->_hitSkizzoForce[1] = forward;
				combat->_hitPartsParticles1->_position = position;
				combat->_hitPartsParticles1->_emitterDuration = 25.0f;
				combat->_hitPartsParticles1->_rateMultiplier = 1.0f;
				combat->_hitPartsParticles1->_density = 1.0f;
				combat->_hitPartsParticles2->_emitterDuration = 25.0f;
				combat->_hitPartsParticles2->_position = position;
				combat->_hitPartsParticles2->_rateMultiplier = 1.0f;
				combat->_hitPartsParticles2->_density = 1.0f;
			}
		}
	}

	return instr->_next;
}

void ScriptCommands::registerCmdSpecialSet() {
	new ScriptCommand("SpecialSet", "s", cmdSpecialSet, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSpecialSet(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &script->_engine->_world;
	if (world->_scene) {
		if (world->_specialEntitySet) {
			world->_specialEntitySet->clear();
			delete world->_specialEntitySet;
			world->_specialEntitySet = nullptr;
		}

		world->_specialEntitySet = world->_scene->newEntitySet(1, instr->_args[0].getString(), "createdset", 0, 0);
	}

	world->enterRoom(world->_currentRoom, 0);
	return instr->_next;
}

void ScriptCommands::registerCmdResetparticles() {
	new ScriptCommand("resetparticles", nullptr, cmdResetparticles, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetparticles(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_world._scene->resetParticles();
	return instr->_next;
}

bool ScriptCommands::bindMenuLayers(ScriptCode *script) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Scene *scene = script->_engine->_world._scene;

	if (!scriptEngine->_snapshotOverlayLayer) {
		scriptEngine->_snapshotOverlayLayer = scene->getLayer("overlay_snapshot", 9, &scriptEngine->_snapshotOverlayLayer);
	}

	if (!scriptEngine->_screenOverlayLayer) {
		scriptEngine->_screenOverlayLayer = scene->getLayer("overlay_screen", 9, &scriptEngine->_screenOverlayLayer);
	}

	if (!scriptEngine->_slotTextureLayer) {
		scriptEngine->_slotTextureLayer = scene->getLayer("Int_Slot_sin.texture", 9, &scriptEngine->_slotTextureLayer);
	}

	if (!scriptEngine->_noSaveOverlayLayer) {
		scriptEngine->_noSaveOverlayLayer = scene->getLayer("overlay_nosave", 9, &scriptEngine->_noSaveOverlayLayer);
	}

	return scriptEngine->_snapshotOverlayLayer && scriptEngine->_screenOverlayLayer && scriptEngine->_slotTextureLayer && scriptEngine->_noSaveOverlayLayer;
}

void ScriptCommands::registerCmdMenuGetSnapshot() {
	new ScriptCommand("menu_get_snapshot", nullptr, cmdMenuGetSnapshot, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuGetSnapshot(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	if (bindMenuLayers(script)) {
		scriptEngine->_slotTextureLayer->copyFrom(scriptEngine->_noSaveOverlayLayer);
		scriptEngine->_slotTextureLayer->draw();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdMenuSaveSnapshot() {
	new ScriptCommand("menu_save_snapshot", "n", cmdMenuSaveSnapshot, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSaveSnapshot(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	if (bindMenuLayers(script)) {
		script->_engine->_saveGame->saveSnapshot(scriptEngine->_snapshotOverlayLayer, (int)(int64)instr->_args[0].getNumber());
	}

	return instr->_next;
}

void ScriptCommands::registerCmdMenuLoadSnapshot() {
	new ScriptCommand("menu_load_snapshot", "n", cmdMenuLoadSnapshot, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuLoadSnapshot(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	if (bindMenuLayers(script)) {
		if (!script->_engine->_saveGame->loadSnapshot(scriptEngine->_slotTextureLayer, (int)(int64)instr->_args[0].getNumber())) {
			scriptEngine->_slotTextureLayer->copyFrom(scriptEngine->_noSaveOverlayLayer);
		}

		scriptEngine->_slotTextureLayer->draw();
	}

	return instr->_next;
}

void ScriptCommands::registerCmdMenuState() {
	new ScriptCommand("menu_state", "n", cmdMenuState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuState(ScriptCode *script, ScriptInstruction *instr) {
	Layer *options = MenuInterface::createOptionsLayer();

	options->setState(0, instr->_args[0].getNumber() > 0.0f);
	return instr->_next;
}

void ScriptCommands::registerCmdMenuClear() {
	new ScriptCommand("menu_clear", nullptr, cmdMenuClear, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuClear(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface::createOptionsLayer()->fillRect(0.0f, 0.0f, 100.0f, 100.0f);
	return instr->_next;
}

void ScriptCommands::registerCmdMenuBegin() {
	new ScriptCommand("menu_begin", "nnninn", cmdMenuBegin, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuBegin(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();

	scriptEngine->_menuX = instr->_args[0].getNumber();
	scriptEngine->_menuY = instr->_args[1].getNumber();
	scriptEngine->_menuLineStep = instr->_args[2].getNumber();
	scriptEngine->_menuTextColor = instr->_args[3].getInteger();
	options->setFont("font_base", instr->_args[4].getNumber(), instr->_args[5].getNumber());
	return instr->_next;
}

void ScriptCommands::registerCmdMenuCtext() {
	new ScriptCommand("menu_ctext", "is", cmdMenuCtext, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuCtext(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();

	scriptEngine->_menuTextColor = instr->_args[0].getInteger();
	Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", instr->_args[1].getString());
	scriptEngine->_menuY = scriptEngine->_menuY + scriptEngine->_menuLineStep;
	return instr->_next;
}

void ScriptCommands::registerCmdMenuText() {
	new ScriptCommand("menu_text", "s", cmdMenuText, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuText(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();

	Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", instr->_args[0].getString());
	scriptEngine->_menuY = scriptEngine->_menuY + scriptEngine->_menuLineStep;
	return instr->_next;
}

void ScriptCommands::registerCmdMenuSetEmptyFiletext() {
	new ScriptCommand("menu_SetEmptyFiletext", "s", cmdMenuSetEmptyFiletext, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetEmptyFiletext(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	if (strlen(instr->_args[0].getString()) >= ScriptEngine::kEmptySlotTextSize) {
		warning("ScriptCommands::cmdMenuSetEmptyFiletext(): text '%s' does not fit in %d bytes", instr->_args[0].getString(), ScriptEngine::kEmptySlotTextSize);
	}

	Common::strlcpy(scriptEngine->_emptySlotText, instr->_args[0].getString(), sizeof(scriptEngine->_emptySlotText));
	return instr->_next;
}

void ScriptCommands::registerCmdMenuDisplayFiles() {
	new ScriptCommand("menu_DisplayFiles", "in", cmdMenuDisplayFiles, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuDisplayFiles(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();

	scriptEngine->_menuTextColor = instr->_args[0].getInteger();

	for (int i = 0; (double)i < instr->_args[1].getNumber(); ++i) {
		SaveHeader header;

		script->_engine->_saveGame->readHeader(script->_engine->getSaveStateName(i).c_str(), &header, 0);

		if (header._valid) {
			Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", header._date);
		} else {
			Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", scriptEngine->_emptySlotText);
		}

		scriptEngine->_menuY = scriptEngine->_menuY + scriptEngine->_menuLineStep;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdIfEmptyFile() {
	new ScriptCommand("if_EmptyFile", "n", cmdIfEmptyFile, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfEmptyFile(ScriptCode *script, ScriptInstruction *instr) {
	SaveHeader header;

	script->_engine->_saveGame->readHeader(script->_engine->getSaveStateName((int)(int64)instr->_args[0].getNumber()).c_str(), &header, 0);

	if (!header._valid) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetLoadFile() {
	new ScriptCommand("SetLoadFile", "n", cmdSetLoadFile, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetLoadFile(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_loadSlotRequested = 1;
	script->_engine->_saveSlotIndex = (int)(int64)instr->_args[0].getNumber();
	return instr->_next;
}

void ScriptCommands::registerCmdSetSaveFile() {
	new ScriptCommand("SetSaveFile", "n", cmdSetSaveFile, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetSaveFile(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_saveSlotRequested = 1;
	script->_engine->_saveSlotIndex = (int)(int64)instr->_args[0].getNumber();
	return instr->_next;
}

void ScriptCommands::registerCmdMenuSetColors() {
	new ScriptCommand("Menu_SetColors", "ii", cmdMenuSetColors, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetColors(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_scriptEngine->_menuNormalColor = instr->_args[0].getInteger();
	script->_engine->_scriptEngine->_menuSelectedColor = instr->_args[1].getInteger();
	return instr->_next;
}

void ScriptCommands::registerCmdMenuSpace() {
	new ScriptCommand("Menu_Space", "n", cmdMenuSpace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSpace(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;

	scriptEngine->_menuY = scriptEngine->_menuY + instr->_args[0].getNumber();
	return instr->_next;
}

void ScriptCommands::registerCmdMenuButton() {
	new ScriptCommand("Menu_Button", "nnsk", cmdMenuButton, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuButton(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	KeyInput *keyInput = script->_engine->_keyInput;
	Layer *options = MenuInterface::createOptionsLayer();

	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		scriptEngine->_menuTextColor = scriptEngine->_menuSelectedColor;
	} else {
		scriptEngine->_menuTextColor = scriptEngine->_menuNormalColor;
	}

	Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", instr->_args[2].getString());
	scriptEngine->_menuY = scriptEngine->_menuY + scriptEngine->_menuLineStep;

	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		keyInput->updateKeyEdge((uint8)(instr->_args[3].getKey() - keyInput->_keyState));
	}

	if ((*instr->_args[3].getKey() & 0x80) != 0) {
		if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
			return instr->_next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuSlide() {
	new ScriptCommand("Menu_Slide", "nnsnnnkk", cmdMenuSlide, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSlide(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	KeyInput *keyInput = script->_engine->_keyInput;
	Layer *options = MenuInterface::createOptionsLayer();
	char bar[kTextBufferSize];

	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		scriptEngine->_menuTextColor = scriptEngine->_menuSelectedColor;
	} else {
		scriptEngine->_menuTextColor = scriptEngine->_menuNormalColor;
	}

	Common::strlcpy(bar, scriptEngine->_menuSlideEmptyText, sizeof(bar));

	for (int i = 0; (double)i < instr->_args[3].getNumber(); ++i) {
		if (strlen(bar) >= sizeof(bar) - 1) {
			warning("ScriptCommands::cmdMenuSlide(): slider is longer than %d characters", (int)sizeof(bar) - 1);
			break;
		}

		Common::strlcat(bar, "~", sizeof(bar));
	}

	Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", instr->_args[2].getString());
	scriptEngine->_menuY = scriptEngine->_menuY + scriptEngine->_menuLineStep + 4.0f;
	Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", bar);
	scriptEngine->_menuY = scriptEngine->_menuY + scriptEngine->_menuLineStep;

	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		keyInput->updateKeyEdge((uint8)(instr->_args[6].getKey() - keyInput->_keyState));
		keyInput->updateKeyEdge((uint8)(instr->_args[7].getKey() - keyInput->_keyState));

		if ((*instr->_args[6].getKey() & 0x80) != 0) {
			if ((double)instr->_args[3].getNumber() > (double)instr->_args[4].getNumber()) {
				instr->_args[3].setNumber((float)((double)instr->_args[3].getNumber() - 1.0));
			}
		}

		if ((*instr->_args[7].getKey() & 0x80) != 0) {
			if ((double)instr->_args[3].getNumber() < (double)instr->_args[5].getNumber()) {
				instr->_args[3].setNumber((float)((double)instr->_args[3].getNumber() + 1.0));
			}
		}
	}

	if ((*instr->_args[6].getKey() & 0x80) != 0 || (*instr->_args[7].getKey() & 0x80) != 0) {
		if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
			return instr->_next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuList() {
	new ScriptCommand("Menu_List", "nnssnkk", cmdMenuList, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuList(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = script->_engine->_scriptEngine;
	KeyInput *keyInput = script->_engine->_keyInput;
	Layer *options = MenuInterface::createOptionsLayer();
	char text[kTextBufferSize];

	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		scriptEngine->_menuTextColor = scriptEngine->_menuSelectedColor;
	} else {
		scriptEngine->_menuTextColor = scriptEngine->_menuNormalColor;
	}

	if (strlen(instr->_args[2].getString()) >= sizeof(text)) {
		warning("ScriptCommands::cmdMenuList(): text '%s' does not fit in %d bytes", instr->_args[2].getString(), (int)sizeof(text));
	}

	Common::strlcpy(text, instr->_args[2].getString(), sizeof(text));

	TextTable *table = static_cast<TextTable *>(script->_engine->_textTableList.find(instr->_args[3].getString()));
	if (table) {
		if (instr->_args[4].getNumber() >= 0.0f) {
			if ((double)table->_lineCount > instr->_args[4].getNumber()) {
				Common::strlcat(text, table->getLine((int)(int64)instr->_args[4].getNumber()), sizeof(text));
			}
		}
	}

	Layer::printfColored(options, scriptEngine->_menuX, scriptEngine->_menuY, scriptEngine->_menuTextColor, "%s", text);
	scriptEngine->_menuY = scriptEngine->_menuY + scriptEngine->_menuLineStep;

	if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
		keyInput->updateKeyEdge((uint8)(instr->_args[5].getKey() - keyInput->_keyState));
		keyInput->updateKeyEdge((uint8)(instr->_args[6].getKey() - keyInput->_keyState));

		if ((*instr->_args[5].getKey() & 0x80) != 0) {
			if (instr->_args[4].getNumber() > 0.0f) {
				instr->_args[4].setNumber((float)((double)instr->_args[4].getNumber() - 1.0));
			}
		}

		if ((*instr->_args[6].getKey() & 0x80) != 0) {
			if (!table) {
				warning("ScriptCommands::cmdMenuList(): text table '%s' not found", instr->_args[3].getString());
			} else if ((double)(table->_lineCount - 1) > instr->_args[4].getNumber()) {
				instr->_args[4].setNumber((float)((double)instr->_args[4].getNumber() + 1.0));
			}
		}
	}

	if ((*instr->_args[5].getKey() & 0x80) != 0 || (*instr->_args[6].getKey() & 0x80) != 0) {
		if (instr->_args[0].getNumber() == instr->_args[1].getNumber()) {
			return instr->_next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuHandler() {
	new ScriptCommand("Menu_Handler", "nnnkki", cmdMenuHandler, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuHandler(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = script->_engine->_keyInput;

	keyInput->updateKeyEdge((uint8)(instr->_args[3].getKey() - keyInput->_keyState));
	keyInput->updateKeyEdge((uint8)(instr->_args[4].getKey() - keyInput->_keyState));

	if (instr->_args[5].getInteger()) {
		float value = instr->_args[0].getNumber();

		if ((*instr->_args[3].getKey() & 0x80) != 0) {
			value = (float)((double)value - 1.0);
			if ((double)value < (double)instr->_args[1].getNumber()) {
				value = instr->_args[2].getNumber();
			}

			instr->_args[0].setNumber(value);
		}

		if ((*instr->_args[4].getKey() & 0x80) != 0) {
			float next = (float)((double)value + 1.0);
			if ((double)next > (double)instr->_args[2].getNumber()) {
				next = instr->_args[1].getNumber();
			}

			instr->_args[0].setNumber(next);
		}
	} else {
		if ((*instr->_args[3].getKey() & 0x80) != 0) {
			if ((double)instr->_args[0].getNumber() > (double)instr->_args[1].getNumber() && instr->_args[0]._primary.pointer) {
				instr->_args[0].setNumber((float)((double)instr->_args[0].getNumber() - 1.0));
			}
		}

		if ((*instr->_args[4].getKey() & 0x80) != 0) {
			if ((double)instr->_args[0].getNumber() < (double)instr->_args[2].getNumber() && instr->_args[0]._primary.pointer) {
				instr->_args[0].setNumber((float)((double)instr->_args[0].getNumber() + 1.0));
			}
		}
	}

	if ((*instr->_args[3].getKey() & 0x80) != 0 || (*instr->_args[4].getKey() & 0x80) != 0) {
		return instr->_next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuSetShadows() {
	new ScriptCommand("Menu_SetShadows", "nnn", cmdMenuSetShadows, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetShadows(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;

	engine->_shadowsType = (int)(int64)instr->_args[0].getNumber();
	engine->_shadowsQuality = (int)(int64)instr->_args[2].getNumber();

	if (instr->_args[1].getNumber() != 0.0f) {
		engine->_world.setShadowType(engine->_shadowsType, engine->_shadowsQuality);
	}

	return instr->_next;
}

void ScriptCommands::registerCmdMenuSetMusicVolume() {
	new ScriptCommand("Menu_SetMusicVolume", "nn", cmdMenuSetMusicVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetMusicVolume(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = script->_engine;

	engine->_musicVolumeSetting = (int)(int64)instr->_args[0].getNumber();

	if (instr->_args[1].getNumber() != 0.0f) {
		engine->_audioManager->_classVolume[0] = (float)((double)engine->_musicVolumeSetting * 4.0);
		engine->_audioManager->_volumeDirtyToken = -1.0f;
	}

	return instr->_next;
}

void ScriptCommands::registerCmdE3dAntialias() {
	new ScriptCommand("e3d_antialias", "n", cmdE3dAntialias, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3dAntialias(ScriptCode *script, ScriptInstruction *instr) {
	script->_engine->_antialiasSetting = (int)(int64)instr->_args[0].getNumber();

	if (instr->_args[0].getNumber() < 1.0f) {
		instr->_world->_scene->runScript("NoAntialiasing");
	} else {
		instr->_world->_scene->runScript("Antialiasing");
	}

	return instr->_next;
}

void ScriptCommands::registerCmdResetMaterialFilm() {
	new ScriptCommand("ResetMaterialFilm", "s", cmdResetMaterialFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetMaterialFilm(ScriptCode *script, ScriptInstruction *instr) {
	Layer *layer = instr->_world->_scene->getLayer(instr->_args[0].getString(), 0, nullptr);
	if (layer) {
		layer->refresh();
	}

	return instr->_next;
}

} // End of namespace ZeroComico
