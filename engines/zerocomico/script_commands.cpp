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
#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/physics.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/savegame.h"
#include "zerocomico/script_engine.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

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

}

ScriptInstruction *ScriptCommands::skipBlock(ScriptInstruction *instr) {
	int depth = 0;

	for (ScriptInstruction *scan = instr->next; scan; scan = scan->next) {
		if (scan->command->handler == cmdElse && !depth) {
			return scan->next;
		}

		if ((scan->command->blockFlag & 1) != 0) {
			++depth;
		}

		if (scan->command->handler == cmdEndif) {
			if (!depth) {
				return scan->next;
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
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	scriptEngine->condition = 0;
	scriptEngine->prevCondition = 0;
	scriptEngine->conditionMode = 0;
	return instr->next;
}

void ScriptCommands::combineCondition() {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	int result = scriptEngine->condition;

	if (scriptEngine->conditionMode == 1) {
		result = scriptEngine->prevCondition && scriptEngine->condition;
	} else if (scriptEngine->conditionMode == 2) {
		result = scriptEngine->prevCondition || scriptEngine->condition;
	}

	scriptEngine->condition = result;
}

void ScriptCommands::registerCmdTestEq() {
	new ScriptCommand("t=", "nn", cmdTestEq, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestEq(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	g_engine->scriptEngine->condition = first == second;
	combineCondition();
	return instr->next;
}

void ScriptCommands::registerCmdTestNotEq() {
	new ScriptCommand("t!=", "nn", cmdTestNotEq, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestNotEq(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	g_engine->scriptEngine->condition = first != second;
	combineCondition();
	return instr->next;
}

void ScriptCommands::registerCmdTestLess() {
	new ScriptCommand("t<", "nn", cmdTestLess, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestLess(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	g_engine->scriptEngine->condition = first < second;
	combineCondition();
	return instr->next;
}

void ScriptCommands::registerCmdTestGreater() {
	new ScriptCommand("t>", "nn", cmdTestGreater, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTestGreater(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	g_engine->scriptEngine->condition = first > second;
	combineCondition();
	return instr->next;
}

void ScriptCommands::registerCmdAnd() {
	new ScriptCommand("and", nullptr, cmdAnd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAnd(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	scriptEngine->prevCondition = scriptEngine->condition;
	scriptEngine->conditionMode = 1;
	return instr->next;
}

void ScriptCommands::registerCmdOr() {
	new ScriptCommand("or", nullptr, cmdOr, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOr(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	scriptEngine->prevCondition = scriptEngine->condition;
	scriptEngine->conditionMode = 2;
	return instr->next;
}

void ScriptCommands::registerCmdIfTest() {
	new ScriptCommand("if_test", nullptr, cmdIfTest, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfTest(ScriptCode *script, ScriptInstruction *instr) {
	if (g_engine->scriptEngine->condition) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdGetMouse() {
	new ScriptCommand("get_mouse", "nnnn", cmdGetMouse, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetMouse(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;

	instr->args[0].setNumber((float)((double)(100 * engine->mouseX) / (double)engine->lucifer->displayWidth));
	instr->args[1].setNumber((float)((double)(100 * engine->mouseY) / (double)engine->lucifer->displayHeight));
	instr->args[2].setNumber((float)engine->mouseButtonA);
	instr->args[3].setNumber((float)engine->mouseButtonB);
	return instr->next;
}

void ScriptCommands::registerCmdSelMouse() {
	new ScriptCommand("sel_mouse", "nnn", cmdSelMouse, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSelMouse(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;
	float percentX = (float)((double)(100 * engine->mouseX) / (double)engine->lucifer->displayWidth);
	float percentY = (float)((double)(100 * engine->mouseY) / (double)engine->lucifer->displayHeight);
	double centerX = instr->args[0].getNumber();
	double centerY = instr->args[1].getNumber();
	double halfSize = instr->args[2].getNumber();

	engine->scriptEngine->condition = engine->mouseButtonA && centerX - halfSize < percentX && centerX + halfSize > percentX && centerY - halfSize < percentY && centerY + halfSize > percentY;
	return instr->next;
}

void ScriptCommands::registerCmdPlayOpenCut() {
	new ScriptCommand("play_open_cut", "s", cmdPlayOpenCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayOpenCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		g_engine->debugLog->fatalError("Cut Scene %s do not exist!", instr->args[0].getString());
		return instr->next;
	}

	cut->paused = 0;
	cut->mode = 2;
	cut->flags |= 1;
	Cut::start(cut, instr, 0, 0);
	return instr->next;
}

void ScriptCommands::registerCmdSetOpenCut() {
	new ScriptCommand("set_open_cut", "s", cmdSetOpenCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetOpenCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdSetOpenCut(): cut scene '%s' does not exist", instr->args[0].getString());
		return instr->next;
	}

	cut->mode = 2;
	cut->flags |= 1;
	return instr->next;
}

void ScriptCommands::registerCmdPlayCut() {
	new ScriptCommand("play_cut", "s", cmdPlayCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		g_engine->debugLog->fatalError("Cut Scene %s non esiste!", instr->args[0].getString());
		return instr->next;
	}

	cut->paused = 0;
	Cut::start(cut, instr, 0, 0);
	return instr->next;
}

void ScriptCommands::registerCmdPlayOpenCutS() {
	new ScriptCommand("play_open_cut_s", "s", cmdPlayOpenCutS, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayOpenCutS(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		g_engine->debugLog->fatalError("Cut Scene %s non esiste!", instr->args[0].getString());
		return instr->next;
	}

	cut->paused = 0;
	cut->mode = 2;
	cut->flags |= 1;
	Cut::start(cut, instr, 0, 1);
	return instr->next;
}

void ScriptCommands::registerCmdPlayCutS() {
	new ScriptCommand("play_cut_s", "s", cmdPlayCutS, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayCutS(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		g_engine->debugLog->fatalError("Cut Scene %s non esiste!", instr->args[0].getString());
		return instr->next;
	}

	cut->flags |= 1;
	Cut::start(cut, instr, 0, 1);
	return instr->next;
}

void ScriptCommands::registerCmdLoopCut() {
	new ScriptCommand("loop_cut", "s", cmdLoopCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLoopCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		g_engine->debugLog->fatalError("Cut Scene %s non esiste!", instr->args[0].getString());
		return instr->next;
	}

	cut->flags |= 1;
	Cut::start(cut, instr, 1, 0);
	return instr->next;
}

void ScriptCommands::registerCmdHideCut() {
	new ScriptCommand("hide_cut", "s", cmdHideCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdHideCut(): cut scene '%s' does not exist", instr->args[0].getString());
		return instr->next;
	}

	cut->bodySet->beginIterate(0, 0);

	for (Entity *entity = cut->bodySet->next(); entity; entity = cut->bodySet->next()) {
		entity->setStateFlag(8, 1);
		entity->setVisibility(4, 1);
	}

	cut->paused = 1;
	return instr->next;
}

void ScriptCommands::registerCmdPauseCut() {
	new ScriptCommand("pause_cut", "s", cmdPauseCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPauseCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdPauseCut(): cut scene '%s' does not exist", instr->args[0].getString());
		return instr->next;
	}

	cut->bodySet->beginIterate(0, 0);

	for (Entity *entity = cut->bodySet->next(); entity; entity = cut->bodySet->next()) {
		entity->setStateFlag(8, 1);
	}

	cut->paused = 1;
	return instr->next;
}

void ScriptCommands::registerCmdUnhideCut() {
	new ScriptCommand("unhide_cut", "s", cmdUnhideCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdUnhideCut(): cut scene '%s' does not exist", instr->args[0].getString());
		return instr->next;
	}

	cut->bodySet->beginIterate(0, 0);

	for (Entity *entity = cut->bodySet->next(); entity; entity = cut->bodySet->next()) {
		entity->setStateFlag(8, 0);
		entity->setVisibility(4, 0);
	}

	cut->paused = 0;
	return instr->next;
}

void ScriptCommands::registerCmdWaitCut() {
	new ScriptCommand("wait_cut", "s", cmdWaitCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	return Cut::run(cut, instr, 1, 0);
}

void ScriptCommands::registerCmdRunCut() {
	new ScriptCommand("run_cut", "s", cmdRunCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRunCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (!cut) {
		warning("ScriptCommands::cmdRunCut(): cut scene '%s' does not exist", instr->args[0].getString());
		return instr->next;
	}

	cut->flags |= 1;
	return Cut::run(cut, instr, 0, 0);
}

void ScriptCommands::registerCmdStopCut() {
	new ScriptCommand("stop_cut", "s", cmdStopCut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStopCut(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	return Cut::run(cut, instr, 0, 1);
}

void ScriptCommands::registerCmdGiveLifeToChar() {
	new ScriptCommand("GiveLifeToChar", "c", cmdGiveLifeToChar, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGiveLifeToChar(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character->entity) {
		g_engine->world.scene->show(character->entity, 1);
		character->entity->playAnim(character->slots[0].animIndex[0], 0);
		character->state = 0;
		character->lastStepKey = -1;
		character->flags |= kCharacterFlagVisible;
		character->state = 0;
	}

	return instr->next;
}

void ScriptCommands::registerCmdBreakLifeToChar() {
	new ScriptCommand("BreakLifeToChar", "c", cmdBreakLifeToChar, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdBreakLifeToChar(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character->entity) {
		g_engine->world.scene->hide(character->entity);
		character->flags &= ~kCharacterFlagVisible;
		character->state = kStateDie;
		character->hideSensorSet(&character->animSet->defaultEvents);
		character->hideSensorSet(&character->animSet->animEventLists[character->sensorAnimIndex]);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSubEnergy() {
	new ScriptCommand("SubEnergy", "if", cmdSubEnergy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSubEnergy(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;
	Character *character = instr->character;
	float multiplier = 1.0f;
	int chance = 0;

	if (character->lastAttacker) {
		multiplier = character->lastAttacker->powerMul;
	}

	float damage = (float)((double)instr->args[0].getInteger() * multiplier);

	character->energy = character->energy - damage;

	if (character->skipHitJump != -1.0f) {
		chance = (int)(engine->frand() * character->skipHitJump);
	}

	if (character->skipHitJump == -1.0f || !chance) {
		AnimTableEntry *records = static_cast<AnimTableEntry *>(character->animSet->animRecords);
		if (records) {
			int unused;
			int position = character->animSet->entity->getAnimPosition(&unused);

			character->pushFrames = records[position].frameCount;
		} else {
			character->pushFrames = 15;
		}

		float distance;

		if (instr->args[1].getFloat() == -1.0f) {
			float defaultMeters = (float)((double)multiplier * 0.2);

			distance = engine->metersToUnits(defaultMeters);
		} else {
			float meters = instr->args[1].getFloat() * multiplier;

			distance = engine->metersToUnits(meters);
		}

		character->pushStep = (float)((double)distance / (double)character->pushFrames);

		if (!character->lastAttacker) {
			warning("ScriptCommands::cmdSubEnergy(): no attacker");
			return instr->next;
		}

		Vec3 forward;
		Vec3 attackerForward;
		Vec3 scaled;
		Vec3 sum;
		Vec3 half;

		character->entity->getForwardVector(&forward);
		character->lastAttacker->entity->getForwardVector(&attackerForward);
		attackerForward = *Vec3::scale(&scaled, -1.0f, &attackerForward);
		if (Vec3::dot(&attackerForward, &forward) < 0.0f) {
			forward = *Vec3::scale(&scaled, -1.0f, &forward);
		}

		forward.y = 0.0f;
		attackerForward.y = 0.0f;
		character->pushDirection = *Vec3::scale(&half, Vec3::add(&sum, &attackerForward, &forward), 0.5f);
	}

	return instr->next;
}

void ScriptCommands::registerCmdResetEnergy() {
	new ScriptCommand("ResetEnergy", "", cmdResetEnergy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetEnergy(ScriptCode *script, ScriptInstruction *instr) {
	instr->character->energy = instr->character->maxEnergy;
	return instr->next;
}

void ScriptCommands::registerCmdHitPlay() {
	new ScriptCommand("HitPlay", "AA", cmdHitPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHitPlay(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->character;
	if (!character) {
		g_engine->debugLog->logError("Character for hitplay non trovato");
		return instr->next;
	}

	Entity *entity = character->animSet->entity;
	if (!entity) {
		g_engine->debugLog->logError("Entity for hitplay non trovato");
		return instr->next;
	}

	if ((double)character->sensorAngle <= kHalfPi) {
		entity->playAnim(instr->args[1].getInteger(), 0);
	} else {
		entity->playAnim(instr->args[0].getInteger(), 0);
	}

	if (character->state != kStateDie) {
		character->state = kStateHit;
	}

	character->lastStepKey = -1;
	instr->script->lastEntity = entity;
	return instr->next;
}

void ScriptCommands::registerCmdSetState() {
	new ScriptCommand("SetState", "s", cmdSetState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetState(ScriptCode *script, ScriptInstruction *instr) {
	if (scumm_stricmp(instr->args[0].getString(), "Die") == 0) {
		Character *character = instr->character;
		Vec3 position;

		character->state = kStateDie;
		character->lastStepKey = -1;
		character->entity->getVector(&position, 0);
		position.y = character->position.y + character->combatVector.y;
		character->entity->setVector(&position, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdCSetState() {
	new ScriptCommand("cSetState", "cs", cmdCSetState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCSetState(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();

	if (scumm_stricmp(instr->args[1].getString(), "Die") == 0) {
		Vec3 position;

		character->state = kStateDie;
		character->lastStepKey = -1;
		character->entity->getVector(&position, 0);
		position.y = character->position.y + character->combatVector.y;
		character->entity->setVector(&position, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetNextState() {
	new ScriptCommand("SetNextState", "s", cmdSetNextState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetNextState(ScriptCode *script, ScriptInstruction *instr) {
	if (scumm_stricmp(instr->args[0].getString(), "Die") == 0) {
		instr->character->nextState = kStateDie;
	}

	if (scumm_stricmp(instr->args[0].getString(), "Wait") == 0) {
		instr->character->nextState = kStateWait;
	}

	return instr->next;
}

void ScriptCommands::registerCmdWalkTo() {
	new ScriptCommand("WalkTo", "cs", cmdWalkTo, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWalkTo(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->world->shapes.find(instr->args[1].getString()));
	if (!shape) {
		g_engine->debugLog->logError("Shape %s non trovato!!!", instr->args[1].getString());
		warning("ScriptCommands::cmdWalkTo(): shape '%s' not found", instr->args[1].getString());
		return instr->next;
	}

	Vec3 target = shape->a;
	if (character->isPointInsideRoom(target)) {
		character->walkSlot = 10;
		character->state = kStateWalk;
		character->turnPending = 1;
		character->nextState = 0;
		character->entity->playAnim(0, 0);
		character->startPath(target.x, target.y, target.z, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdIfLastHitInFront() {
	new ScriptCommand("if_LastHitInFront", "", cmdIfLastHitInFront, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfLastHitInFront(ScriptCode *script, ScriptInstruction *instr) {
	if ((double)instr->character->sensorAngle > kHalfPi) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfCharInFigthState() {
	new ScriptCommand("if_CharInFigthState", "", cmdIfCharInFigthState, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCharInFigthState(ScriptCode *script, ScriptInstruction *instr) {
	if ((instr->character->flags & kCharacterFlagFight) != 0) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdContextSdef() {
	new ScriptCommand("context_sdef", "s*", cmdContextSdef, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdContextSdef(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdIfMainCharDistance() {
	new ScriptCommand("if_MainCharDistance", "f", cmdIfMainCharDistance, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfMainCharDistance(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->character;
	if ((double)g_engine->metersToUnits(instr->args[0].getFloat()) > (double)character->distanceToMain) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetAnimSet() {
	new ScriptCommand("SetAnimSet", "cs", cmdSetAnimSet, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAnimSet(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	AnimSet *animSet = static_cast<AnimSet *>(character->animSets.find(instr->args[1].getString()));
	if (animSet && animSet != character->animSet) {
		Vec3 position;

		character->lastStepKey = -1;
		character->entity->setStateFlag(1, 1);

		if (!character->setAnimSet(animSet)) {
			g_engine->debugLog->logError("Can't set new animset %s for character %s", animSet->name, character->name);
		}

		character->idleTicks = 0;
		character->entity->getVector(&character->tickStartPosition, 0);
		character->entity->playAnim(character->slots->animIndex[0], 0);
		character->state = 0;
		character->entity->getVector(&position, 0);
		position.y = character->position.y + character->combatVector.y;
		character->entity->setVector(&position, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdIfCurrentAnimSet() {
	new ScriptCommand("if_CurrentAnimSet", "cs", cmdIfCurrentAnimSet, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCurrentAnimSet(ScriptCode *script, ScriptInstruction *instr) {
	if (scumm_stricmp(instr->args[0].getCharacter()->animSet->name, instr->args[1].getString()) == 0) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdOperateOnObject() {
	new ScriptCommand("OperateOnObject", "cs", cmdOperateOnObject, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOperateOnObject(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	GameObject *object = character->findObject(instr->args[1].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", instr->args[1].getString(), instr->character->name);
		return instr->next;
	}

	character->state = kStateOperate;
	character->examineOrOperateObject(object, 0, 0);
	character->flags &= ~kCharacterFlagActive;
	return instr->next;
}

void ScriptCommands::registerCmdHitSample() {
	new ScriptCommand("HitSample", "Si", cmdHitSample, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHitSample(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->character;
	int chance = 0;

	if (character->skipHitSample != -1.0f) {
		chance = (int)(g_engine->frand() * character->skipHitSample);
	}

	if (character->skipHitSample == -1.0f || !chance) {
		Sound *sample = instr->args[0].getSample();
		if (sample) {
			sample->playPositioned(instr->args[1].getInteger(), instr->script->type, 0);
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdMsAudioClass() {
	new ScriptCommand("ms_audio_class", "s", cmdMsAudioClass, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsAudioClass(ScriptCode *script, ScriptInstruction *instr) {
	int classId = g_engine->audioManager->findClassId(instr->args[0].getString());

	instr->script->setType(classId);
	return instr->next;
}

void ScriptCommands::registerCmdMsSetMusicVolume() {
	new ScriptCommand("ms_set_music_volume", "n", cmdMsSetMusicVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsSetMusicVolume(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getString()) {
		int classId = g_engine->audioManager->findClassId(instr->args[0].getString());

		instr->script->setType(classId);
	} else {
		warning("ScriptCommands::cmdMsSetMusicVolume(): a literal volume is read as an audio class name");
	}

	g_engine->audioManager->setMusic(nullptr, instr->args[0].getNumber(), 0);
	return instr->next;
}

void ScriptCommands::registerCmdMsPushMusic() {
	new ScriptCommand("ms_push_music", "sn", cmdMsPushMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsPushMusic(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;
	AudioManager *audio = engine->audioManager;
	char path[kPathBufferSize];

	Common::strlcpy(audio->pushedMusicPath, audio->currentMusicPath, sizeof(audio->pushedMusicPath));
	audio->pushedMusicVolume = audio->musicTargetVolume;
	audio->pushedMusicSet = audio->currentEnvSoundSet;
	audio->stopClassSounds(-1);

	if (engine->allInRoot) {
		Common::strlcpy(path, instr->args[0].getString(), sizeof(path));
	} else {
		snprintf(path, sizeof(path), "%s/music/%s", engine->gamePath, instr->args[0].getString());
	}

	engine->debugLog->logError("PUSH: presente: %s  attiva: %s", audio->currentMusicPath, path);
	audio->setMusic(path, instr->args[1].getNumber(), 1);
	return instr->next;
}

void ScriptCommands::registerCmdMsPopMusic() {
	new ScriptCommand("ms_pop_music", nullptr, cmdMsPopMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsPopMusic(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = g_engine->audioManager;

	audio->currentEnvSoundSet = nullptr;

	if (audio->pushedMusicSet) {
		audio->pushedMusicSet->activate();
	}

	g_engine->debugLog->logError("pop: attivata: %s e cambia in: %s", audio->currentMusicPath, audio->pushedMusicPath);
	audio->setMusic(audio->pushedMusicPath, audio->pushedMusicVolume, 1);
	return instr->next;
}

void ScriptCommands::registerCmdMchShutup() {
	new ScriptCommand("mch_shutup", nullptr, cmdMchShutup, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMchShutup(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdMchPushMasterVolume() {
	new ScriptCommand("mch_push_master_volume", "n", cmdMchPushMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMchPushMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = g_engine->audioManager;

	audio->pushedMasterVolume = audio->masterVolume;
	audio->volumeDirtyToken = -1.0f;
	audio->masterVolume = instr->args[0].getNumber();
	return instr->next;
}

void ScriptCommands::registerCmdMchPopMasterVolume() {
	new ScriptCommand("mch_pop_master_volume", nullptr, cmdMchPopMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMchPopMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = g_engine->audioManager;

	audio->masterVolume = audio->pushedMasterVolume;
	audio->volumeDirtyToken = -1.0f;
	return instr->next;
}

void ScriptCommands::registerCmdMsSmpDefault() {
	new ScriptCommand("ms_smp_default", "ffffn", cmdMsSmpDefault, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMsSmpDefault(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = g_engine->audioManager;

	audio->sampleMinVolume = instr->args[0].getFloat();
	audio->sampleMaxVolume = instr->args[1].getFloat();
	audio->sampleNearDistance = g_engine->metersToUnits(instr->args[2].getFloat());
	audio->sampleFarDistance = g_engine->metersToUnits(instr->args[3].getFloat());

	if (instr->args[4].getNumber() == 1.0f) {
		for (NamedNode *node = audio->samples.first; node; node = node->next) {
			Sound *sample = static_cast<Sound *>(node);

			sample->minVolume = audio->sampleMinVolume;
			sample->maxVolume = audio->sampleMaxVolume;
			sample->nearDistance = audio->sampleNearDistance;
			sample->farDistance = audio->sampleFarDistance;
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdSmpLoad() {
	new ScriptCommand("smp_load", "s", cmdSmpLoad, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpLoad(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->audioManager->loadSample(instr->args[0].getString(), "sound", 0);
	return instr->next;
}

void ScriptCommands::registerCmdSmpPlay() {
	new ScriptCommand("smp_play", "si", cmdSmpPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpPlay(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = g_engine->audioManager->loadSample(instr->args[0].getString(), "sound", 0);
	if (sample) {
		sample->playPositioned(instr->args[1].getInteger(), instr->script->type, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSmpStop() {
	new ScriptCommand("smp_stop", "s", cmdSmpStop, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpStop(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = g_engine->audioManager->findSample(instr->args[0].getString(), 0);
	if (sample) {
		sample->stop();
	}

	return instr->next;
}

void ScriptCommands::registerCmdSmpUnload() {
	new ScriptCommand("smp_unload", "s", cmdSmpUnload, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpUnload(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->audioManager->unloadSample(instr->args[0].getString(), 0);
	return instr->next;
}

void ScriptCommands::registerCmdSmpVolume() {
	new ScriptCommand("smp_volume", "sn", cmdSmpVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpVolume(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = g_engine->audioManager->findSample(instr->args[0].getString(), 0);
	if (sample) {
		sample->setVolume(instr->args[1].getNumber());
	}

	return instr->next;
}

void ScriptCommands::registerCmdSmpShutup() {
	new ScriptCommand("smp_shutup", nullptr, cmdSmpShutup, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpShutup(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdSmpMasterVolume() {
	new ScriptCommand("smp_master_volume", "n", cmdSmpMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdEnvsoundState() {
	new ScriptCommand("envsound_state", "rsi", cmdEnvsoundState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdEnvsoundState(ScriptCode *script, ScriptInstruction *instr) {
	EnvSound *envSound = instr->args[0].getRoom()->soundSet.findEnvSound(instr->args[1].getString());
	if (!envSound) {
		warning("ScriptCommands::cmdEnvsoundState(): environment sound '%s' not found", instr->args[1].getString());
		return instr->next;
	}

	envSound->setEnabled(instr->args[2].getInteger());
	return instr->next;
}

void ScriptCommands::registerCmdSmpParam() {
	new ScriptCommand("smp_param", "sffff", cmdSmpParam, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSmpParam(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = g_engine->audioManager->loadSample(instr->args[0].getString(), "sound", 0);
	if (sample) {
		sample->minVolume = instr->args[1].getFloat();
		sample->maxVolume = instr->args[2].getFloat();
		sample->nearDistance = g_engine->metersToUnits(instr->args[3].getFloat());
		sample->farDistance = g_engine->metersToUnits(instr->args[4].getFloat());
	}

	return instr->next;
}

void ScriptCommands::registerCmdOpendoorActang() {
	new ScriptCommand("opendoor_actang", "if", cmdOpendoorActang, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorActang(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorActang(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.actAngle[index] = (float)((double)instr->args[1].getFloat() * kPi / 180.0);
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorChang() {
	new ScriptCommand("opendoor_chang", "if", cmdOpendoorChang, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorChang(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorChang(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.changeAngle[index] = (float)((double)instr->args[1].getFloat() * kPi / 180.0);
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorDDX() {
	new ScriptCommand("opendoor_DDX", "if", cmdOpendoorDDX, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDX(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDX(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.ddx[index] = instr->args[1].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorDDZ() {
	new ScriptCommand("opendoor_DDZ", "if", cmdOpendoorDDZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDZ(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDZ(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.ddz[index] = instr->args[1].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorDDA() {
	new ScriptCommand("opendoor_DDA", "if", cmdOpendoorDDA, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDA(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDA(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.dda[index] = (float)((double)instr->args[1].getFloat() * kPi / 180.0);
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorASA() {
	new ScriptCommand("opendoor_ASA", "f", cmdOpendoorASA, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorASA(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->doorSequence.parameters.asa = (float)((double)instr->args[0].getFloat() * kPi / 180.0);
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorDDAA() {
	new ScriptCommand("opendoor_DDAA", "if", cmdOpendoorDDAA, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDAA(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDAA(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.ddaa[index] = instr->args[1].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorDDS01() {
	new ScriptCommand("opendoor_DDS01", "if", cmdOpendoorDDS01, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDS01(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDS01(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.dds01[index] = instr->args[1].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdOpendoorDDS02() {
	new ScriptCommand("opendoor_DDS02", "if", cmdOpendoorDDS02, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdOpendoorDDS02(ScriptCode *script, ScriptInstruction *instr) {
	int index = instr->args[0].getInteger();
	if (index < 0 || index >= kMaxDoorTypes) {
		warning("ScriptCommands::cmdOpendoorDDS02(): door type %d out of range", index);
		return instr->next;
	}

	g_engine->doorSequence.parameters.dds02[index] = instr->args[1].getFloat();
	return instr->next;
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
	ZeroComicoEngine *engine = g_engine;
	ScriptEngine *scriptEngine = engine->scriptEngine;
	Cut *cut = static_cast<Cut *>(engine->cutList->list.find(instr->args[1].getString()));

	if (!scriptEngine->chplaceCutStarted) {
		if (!cut) {
			engine->debugLog->fatalError("Cut Scene %s do not exist!", instr->args[1].getString());
			return instr->next;
		}

		engine->world.scene->resetTransient();
		Cut::start(cut, instr, 0, 0);
		scriptEngine->chplaceCutStarted = 1;
	}

	ScriptInstruction *result = Cut::run(cut, instr, 1, 0);
	if (instr != result) {
		Character *character = nullptr;
		World *world = nullptr;

		scriptEngine->chplaceCutStarted = 0;

		if (instr->character) {
			character = instr->character;
			world = instr->world;
		} else if (engine->world.mainCharacter) {
			character = engine->world.mainCharacter;
			world = &engine->world;
		} else {
			engine->debugLog->fatalError("Cant execute SetPlace, don't find the main character");
			return result;
		}

		character->setPlace(instr->args[0].getRoom());
		character->pushing = 0;
		world->enterRoom(instr->args[0].getRoom(), 0);
		world->currentCameraMode = scriptEngine->savedCameraMode;
	}

	return result;
}

void ScriptCommands::registerCmdTake() {
	new ScriptCommand("take", "ss", cmdTake, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdTake(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Character *character = g_engine->world.findCharacter(nullptr);
	GameObject *object = character->findObject(instr->args[0].getString());

	scriptEngine->takeObjectSecond = character->findObject(instr->args[1].getString());
	scriptEngine->takeObjectFirst = object;
	scriptEngine->takeState = 0;

	if (object) {
		Vec3 position;

		character->entity->playAnim(character->animSet->slots[object->takeKind].animIndex[0], 0);
		character->lastStepKey = -1;
		character->entity->getVector(&position, 0);
		position.y = character->position.y + character->combatVector.y;
		character->entity->setVector(&position, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdWaitTake() {
	new ScriptCommand("wait_take", nullptr, cmdWaitTake, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitTake(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Character *character = g_engine->world.findCharacter(nullptr);
	GameObject *object = scriptEngine->takeObjectFirst;

	character->updateStepEvents();

	if (object) {
		int kindIndex = object->takeKind - kTakeKindFirst;
		bool reached = false;

		if (kindIndex >= 0 && object->takeKind <= kTakeKindLast) {
			reached = scriptEngine->takeState == (&character->animSet->takeLowFrame)[kindIndex];
		} else {
			warning("ScriptCommands::cmdWaitTake(): take kind %d has no frame", object->takeKind);
		}

		if (reached) {
			ScriptInstruction pickup;

			pickup.args[0].primary.pointer = character;
			pickup.args[1].primary.pointer = scriptEngine->takeObjectSecond;
			cmdAddobjininv(script, &pickup);
			scriptEngine->takeObjectFirst = nullptr;
		}
	}

	++scriptEngine->takeState;

	if (character->entity->getAnimStatus() == 2) {
		return instr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdIfCutisfinished() {
	new ScriptCommand("if_cutisfinished", "s", cmdIfCutisfinished, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCutisfinished(ScriptCode *script, ScriptInstruction *instr) {
	Cut *cut = static_cast<Cut *>(g_engine->cutList->list.find(instr->args[0].getString()));
	if (cut->mainBody->getAnimStatus() != 2) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdE3dModifySubMaterial() {
	new ScriptCommand("e3dModifySubMaterial", "sns", cmdE3dModifySubMaterial, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3dModifySubMaterial(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "NoOverride material %s { ModifySubMaterial %d %s }", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber(), instr->args[2].getString());
	instr->world->scene->runScript(buffer, 0);
	return instr->next;
}

void ScriptCommands::registerCmdE3dModifySubMaterialByIndex() {
	new ScriptCommand("e3dModifySubMaterial_byIndex", "snns", cmdE3dModifySubMaterialByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3dModifySubMaterialByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "NoOverride material %s%02d { ModifySubMaterial %d %s }", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber(), (uint32)(int64)instr->args[2].getNumber(), instr->args[3].getString());
	instr->world->scene->runScript(buffer, 0);
	return instr->next;
}

void ScriptCommands::registerCmdPlayByIndex() {
	new ScriptCommand("play_byIndex", "sns", cmdPlayByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber());

	Entity *entity = instr->world->scene->findEntity(buffer);
	if (entity) {
		entity->playAnimByName(instr->args[2].getString(), 0);
		instr->script->lastEntity = entity;
	}

	return instr->next;
}

void ScriptCommands::registerCmdWaitPlayByIndex() {
	new ScriptCommand("wait_play_byIndex", "sn", cmdWaitPlayByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitPlayByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber());

	Entity *entity = instr->world->scene->findEntity(buffer);
	if (!entity || entity->getAnimStatus() == 2) {
		return instr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetHidingByRange() {
	new ScriptCommand("SetHiding_byRange", "snnnn", cmdSetHidingByRange, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetHidingByRange(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	for (int i = (int)(int64)instr->args[1].getNumber(); i <= (int64)instr->args[2].getNumber(); ++i) {
		snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[0].getString(), i);

		Entity *entity = instr->world->scene->findEntity(buffer);
		if (entity) {
			int visible = (int)(int64)instr->args[3].getNumber();
			if (visible == -1) {
				visible = entity->queryState(4) == 0;
				instr->args[4].setNumber((float)visible);
			}

			entity->setVisibility(4, visible);
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetPosByIndex() {
	new ScriptCommand("SetPos_byIndex", "esn", cmdSetPosByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetPosByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[1].getString(), (uint32)(int64)instr->args[2].getNumber());

	Entity *entity = instr->world->scene->findEntity(buffer);
	if (entity) {
		Vec3 position;

		if (!entity->animTable) {
			entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
		}

		entity->getVector(&position, 0);
		instr->args[0].getEntity()->setVector(&position, 0);
		instr->args[0].getEntity()->playAnim(0, 1);
	}

	return instr->next;
}

void ScriptCommands::registerCmdFog() {
	new ScriptCommand("fog", "nnnnnn", cmdFog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFog(ScriptCode *script, ScriptInstruction *instr) {
	Entity *camera = instr->world->currentCameraEntity;
	if (camera) {
		camera->setFlag(393216, (int)(int64)instr->args[0].getNumber());
		camera->setPropertyXY(5, g_engine->metersToUnits(instr->args[1].getNumber()), g_engine->metersToUnits(instr->args[2].getNumber()));
		camera->setPositionFlagFirst(9, instr->args[3].getNumber(), instr->args[4].getNumber(), instr->args[5].getNumber());
	}

	return instr->next;
}

void ScriptCommands::registerCmdDcue() {
	new ScriptCommand("dcue", "nnn", cmdDcue, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcue(ScriptCode *script, ScriptInstruction *instr) {
	Entity *camera = instr->world->currentCameraEntity;
	if (camera) {
		camera->setFlag(327680, (int)(int64)instr->args[0].getNumber());
		camera->setPropertyXY(5, g_engine->metersToUnits(instr->args[1].getNumber()), g_engine->metersToUnits(instr->args[2].getNumber()));
	}

	return instr->next;
}

void ScriptCommands::registerCmdDcueSingle() {
	new ScriptCommand("dcue_single", "ennn", cmdDcueSingle, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueSingle(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->args[0].getEntity();
	if (entity) {
		entity->setFlag(327680, (int)(int64)instr->args[1].getNumber());
		entity->setPropertyXY(5, g_engine->metersToUnits(instr->args[2].getNumber()), g_engine->metersToUnits(instr->args[3].getNumber()));
	}

	return instr->next;
}

void ScriptCommands::registerCmdDcueRanges() {
	new ScriptCommand("dcue_ranges", "enn", cmdDcueRanges, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueRanges(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->args[0].getEntity();
	if (entity) {
		entity->setPropertyXY(5, g_engine->metersToUnits(instr->args[1].getNumber()), g_engine->metersToUnits(instr->args[2].getNumber()));
	}

	return instr->next;
}

void ScriptCommands::registerCmdDcueState() {
	new ScriptCommand("dcue_state", "en", cmdDcueState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueState(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->args[0].getEntity();
	if (entity) {
		entity->setFlag(327680, (int)(int64)instr->args[1].getNumber());
	}

	return instr->next;
}

void ScriptCommands::registerCmdDcueAll() {
	new ScriptCommand("dcue_all", "nnn", cmdDcueAll, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDcueAll(ScriptCode *script, ScriptInstruction *instr) {
	EntitySet *entities = &instr->world->scene->entities;

	entities->beginIterate(0, 0);

	for (Entity *entity = entities->next(); entity; entity = entities->next()) {
		if (entity->kind == kEntityKindCamera) {
			if (scumm_stricmp(entity->getName(), "ge_Top_Cam") != 0 && scumm_stricmp(entity->getName(), "ge_Fly_Cam") != 0 && scumm_stricmp(entity->getName(), "if_cam_fix_01") != 0) {
				entity->setFlag(327680, (int)(int64)instr->args[0].getNumber());
				entity->setPropertyXY(5, g_engine->metersToUnits(instr->args[1].getNumber()), g_engine->metersToUnits(instr->args[2].getNumber()));
			}
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdAmbient256() {
	new ScriptCommand("ambient256", "nnn", cmdAmbient256, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAmbient256(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "ambient256 %d %d %d", (uint32)(int64)instr->args[0].getNumber(), (uint32)(int64)instr->args[1].getNumber(), (uint32)(int64)instr->args[2].getNumber());
	instr->world->scene->runScript(buffer, 0);
	return instr->next;
}

void ScriptCommands::registerCmdAddsingle() {
	new ScriptCommand("addsingle", "e", cmdAddsingle, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAddsingle(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->world.scene->show(instr->args[0].getEntity(), 1);
	return instr->next;
}

void ScriptCommands::registerCmdRemsingle() {
	new ScriptCommand("remsingle", "e", cmdRemsingle, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRemsingle(ScriptCode *script, ScriptInstruction *instr) {
	instr->world->scene->hide(instr->args[0].getEntity());
	return instr->next;
}

void ScriptCommands::registerCmdHideSubobj() {
	new ScriptCommand("hide_subobj", "es", cmdHideSubobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideSubobj(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setChildFlags(instr->args[1].getString(), 4, 1);
	return instr->next;
}

void ScriptCommands::registerCmdUnhideSubobj() {
	new ScriptCommand("unhide_subobj", "es", cmdUnhideSubobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideSubobj(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setChildFlags(instr->args[1].getString(), 4, 0);
	return instr->next;
}

void ScriptCommands::registerCmdGetEntityPos() {
	new ScriptCommand("get_entity_pos", "ennn", cmdGetEntityPos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetEntityPos(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->args[0].getEntity()->getVector(&position, 0);
	instr->args[1].setNumber(position.x);
	instr->args[2].setNumber(position.y);
	instr->args[3].setNumber(position.z);
	return instr->next;
}

void ScriptCommands::registerCmdSetEntityPos() {
	new ScriptCommand("set_entity_pos", "ennn", cmdSetEntityPos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetEntityPos(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setVectorRaw(instr->args[1].getNumber(), instr->args[2].getNumber(), instr->args[3].getNumber(), 0);
	return instr->next;
}

void ScriptCommands::registerCmdShowImage() {
	new ScriptCommand("show_image", "s", cmdShowImage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowImage(ScriptCode *script, ScriptInstruction *instr) {
	instr->world->selectInterface(instr->args[0].getString());
	return instr->next;
}

void ScriptCommands::registerCmdHideImage() {
	new ScriptCommand("hide_image", nullptr, cmdHideImage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideImage(ScriptCode *script, ScriptInstruction *instr) {
	instr->world->clearInterfaceSelection();
	return instr->next;
}

void ScriptCommands::registerCmdMapCursorstate() {
	new ScriptCommand("map_cursorstate", "cnnnnn", cmdMapCursorstate, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMapCursorstate(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Character *character = instr->args[0].getCharacter();
	Layer *overlay = scriptEngine->mapCursorOverlay;
	if (overlay) {
		if (instr->args[1].getNumber() <= 0.0f) {
			overlay->setState(0, 0);
		} else {
			Vec3 position;

			character->entity->getVector(&position, 0);

			double minimumX = instr->args[2].getNumber();
			double maximumX = instr->args[4].getNumber();
			double minimumY = instr->args[3].getNumber();
			double maximumY = instr->args[5].getNumber();
			float percentY = (float)(((double)position.z - minimumY) / (maximumY - minimumY) * 100.0 + scriptEngine->mapCursorOriginOffsetY);
			float percentX = (float)(((double)position.x - minimumX) / (maximumX - minimumX) * 100.0);
			float originX = (float)((double)percentX + scriptEngine->mapCursorOriginOffsetX);

			overlay->setOrigin(originX, percentY);
			overlay->setState(0, 1);
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetposX() {
	new ScriptCommand("setpos_x", "en", cmdSetposX, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposX(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->args[0].getEntity()->getVector(&position, 0);
	instr->args[0].getEntity()->setVectorRaw(instr->args[1].getNumber(), position.y, position.z, 0);
	return instr->next;
}

void ScriptCommands::registerCmdSetposY() {
	new ScriptCommand("setpos_y", "en", cmdSetposY, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposY(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->args[0].getEntity()->getVector(&position, 0);
	instr->args[0].getEntity()->setVectorRaw(position.x, instr->args[1].getNumber(), position.z, 0);
	return instr->next;
}

void ScriptCommands::registerCmdSetposZ() {
	new ScriptCommand("setpos_z", "en", cmdSetposZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposZ(ScriptCode *script, ScriptInstruction *instr) {
	Vec3 position;

	instr->args[0].getEntity()->getVector(&position, 0);
	instr->args[0].getEntity()->setVectorRaw(position.x, position.y, instr->args[1].getNumber(), 0);
	return instr->next;
}

void ScriptCommands::registerCmdSetCharacterPosX() {
	new ScriptCommand("set_character_pos_x", "cn", cmdSetCharacterPosX, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharacterPosX(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character) {
		Vec3 position;

		character->entity->getVector(&position, 0);
		character->entity->setVectorRaw(instr->args[1].getNumber(), position.y, position.z, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdGetCharacterPos() {
	new ScriptCommand("get_character_pos", "cnnn", cmdGetCharacterPos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetCharacterPos(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character) {
		Vec3 position;

		character->entity->getVector(&position, 0);
		instr->args[1].setNumber(position.x);
		instr->args[2].setNumber(position.y);
		instr->args[3].setNumber(position.z);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetposZByIndex() {
	new ScriptCommand("Setpos_z_by_index", "snn", cmdSetposZByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposZByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];
	Vec3 position;

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber());

	Entity *entity = instr->world->scene->findEntity(buffer);
	if (entity) {
		entity->getVector(&position, 0);
		entity->setVectorRaw(position.x, position.y, instr->args[2].getNumber(), 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdHideByIndex() {
	new ScriptCommand("hide_by_index", "snn", cmdHideByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber());

	Entity *entity = instr->world->scene->findEntity(buffer);
	if (entity) {
		entity->setVisibility(4, (int)(int64)instr->args[2].getNumber());
	}

	return instr->next;
}

void ScriptCommands::registerCmdSwapEntityPosByindex() {
	new ScriptCommand("swap_entity_pos_byindex", "snn", cmdSwapEntityPosByindex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSwapEntityPosByindex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];
	Vec3 firstPosition;
	Vec3 secondPosition;

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber());

	Entity *first = instr->world->scene->findEntity(buffer);

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[0].getString(), (uint32)(int64)instr->args[2].getNumber());

	Entity *second = instr->world->scene->findEntity(buffer);
	if (second && first) {
		first->getVector(&firstPosition, 0);
		second->getVector(&secondPosition, 0);
		first->setVector(&secondPosition, 0);
		second->setVector(&firstPosition, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetposOnEntityByindex() {
	new ScriptCommand("setpos_on_entity_byindex", "esn", cmdSetposOnEntityByindex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetposOnEntityByindex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];
	Vec3 position;

	snprintf(buffer, sizeof(buffer), "%s%02d", instr->args[1].getString(), (uint32)(int64)instr->args[2].getNumber());

	Entity *entity = instr->world->scene->findEntity(buffer);
	if (entity) {
		entity->getVector(&position, 0);
		instr->args[0].getEntity()->setVector(&position, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdLoadFiximage() {
	new ScriptCommand("load_fiximage", "s", cmdLoadFiximage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLoadFiximage(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;
	ScriptEngine *scriptEngine = engine->scriptEngine;
	char buffer[kLongPathBufferSize];

	if (!scriptEngine->fixedImageObject) {
		scriptEngine->fixedImageObject = new GameImage();
	}

	if (engine->allInRoot) {
		Common::strlcpy(buffer, instr->args[0].getString(), sizeof(buffer));
	} else {
		snprintf(buffer, sizeof(buffer), "%s/%s/%s", engine->gamePath, engine->mainplaceName, instr->args[0].getString());
	}

	scriptEngine->fixedImageObject->load(buffer);
	return instr->next;
}

void ScriptCommands::registerCmdShowFiximage() {
	new ScriptCommand("show_fiximage", nullptr, cmdShowFiximage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowFiximage(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->world.shownFixedImage = g_engine->scriptEngine->fixedImageObject;
	return instr->next;
}

void ScriptCommands::registerCmdReleaseFiximage() {
	new ScriptCommand("release_fiximage", nullptr, cmdReleaseFiximage, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdReleaseFiximage(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	g_engine->world.shownFixedImage = nullptr;

	if (scriptEngine->fixedImageObject) {
		scriptEngine->fixedImageObject->release();
		delete scriptEngine->fixedImageObject;
		scriptEngine->fixedImageObject = nullptr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetCursor() {
	new ScriptCommand("Set_cursor", "s", cmdSetCursor, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCursor(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	scriptEngine->mapCursorOverlay = g_engine->world.scene->getLayer(instr->args[0].getString(), 10, &scriptEngine->mapCursorOverlay);

	if (scriptEngine->mapCursorOverlay) {
		scriptEngine->mapCursorOverlay->setRect(0, 0.0f, 0.0f, 100.0f, 100.0f);
	}

	return instr->next;
}

void ScriptCommands::registerCmdShowCursor() {
	new ScriptCommand("Show_cursor", "nnn", cmdShowCursor, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowCursor(ScriptCode *script, ScriptInstruction *instr) {
	Layer *overlay = g_engine->scriptEngine->mapCursorOverlay;
	if (overlay) {
		if (instr->args[0].getNumber() <= 0.0f) {
			overlay->setState(0, 0);
		} else {
			overlay->setOrigin(instr->args[1].getNumber(), instr->args[2].getNumber());
			overlay->setState(0, 1);
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdVariable() {
	new ScriptCommand("variable", "sf", cmdVariable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVariable(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &g_engine->world;
	ScriptVariable *variable = static_cast<ScriptVariable *>(world->variables.find(instr->args[0].getString()));
	if (!variable) {
		variable = new ScriptVariable();
		variable->set(instr->args[0].getString(), 0.0f);
		world->variables.append(variable, nullptr);
	}

	variable->value = instr->args[1].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdSetIfEqarray() {
	new ScriptCommand("set_if_eqarray", "nZZ", cmdSetIfEqarray, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetIfEqarray(ScriptCode *script, ScriptInstruction *instr) {
	ScriptArray *first = instr->args[1].getArray();
	ScriptArray *second = instr->args[2].getArray();
	bool equal = true;

	if (!first || !second) {
		warning("ScriptCommands::cmdSetIfEqarray(): missing array");
		return instr->next;
	}

	for (int32 i = 0; i < first->count; ++i) {
		if (i >= second->count) {
			warning("ScriptCommands::cmdSetIfEqarray(): array '%s' is shorter than '%s'", second->name, first->name);
			equal = false;
			break;
		}

		if (first->elements[i].value != second->elements[i].value) {
			equal = false;
			break;
		}
	}

	instr->args[0].setNumber(equal ? 1.0f : 0.0f);
	return instr->next;
}

void ScriptCommands::registerCmdArray() {
	new ScriptCommand("array", "N", cmdArray, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdArray(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdLabel() {
	new ScriptCommand("label", "s", cmdLabel, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLabel(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdJmp() {
	new ScriptCommand("jmp", "l", cmdJmp, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmp(ScriptCode *script, ScriptInstruction *instr) {
	return instr->args[0].getLabel();
}

void ScriptCommands::registerCmdWjmp() {
	new ScriptCommand("wjmp", "l", cmdWjmp, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmp(ScriptCode *script, ScriptInstruction *instr) {
	script->current = instr->args[0].getLabel();
	return instr->args[0].getLabel();
}

void ScriptCommands::registerCmdJmpIfNz() {
	new ScriptCommand("jmp_if_nz", "nl", cmdJmpIfNz, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfNz(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == 0.0f) {
		return instr->next;
	}

	return instr->args[1].getLabel();
}

void ScriptCommands::registerCmdJmpIfZ() {
	new ScriptCommand("jmp_if_z", "nl", cmdJmpIfZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfZ(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == 0.0f) {
		return instr->args[1].getLabel();
	}

	return instr->next;
}

void ScriptCommands::registerCmdJmpIfE() {
	new ScriptCommand("jmp_if_e", "nnl", cmdJmpIfE, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfE(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		return instr->args[2].getLabel();
	}

	return instr->next;
}

void ScriptCommands::registerCmdJmpIfNe() {
	new ScriptCommand("jmp_if_ne", "nnl", cmdJmpIfNe, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfNe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		return instr->next;
	}

	return instr->args[2].getLabel();
}

void ScriptCommands::registerCmdJmpIfL() {
	new ScriptCommand("jmp_if_l", "nnl", cmdJmpIfL, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfL(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() >= instr->args[1].getNumber()) {
		return instr->next;
	}

	return instr->args[2].getLabel();
}

void ScriptCommands::registerCmdJmpIfG() {
	new ScriptCommand("jmp_if_g", "nnl", cmdJmpIfG, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfG(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() <= instr->args[1].getNumber()) {
		return instr->next;
	}

	return instr->args[2].getLabel();
}

void ScriptCommands::registerCmdWjmpIfNz() {
	new ScriptCommand("wjmp_if_nz", "nl", cmdWjmpIfNz, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmpIfNz(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == 0.0f) {
		return instr->next;
	}

	script->current = instr->args[1].getLabel();
	return instr->args[1].getLabel();
}

void ScriptCommands::registerCmdWjmpIfZ() {
	new ScriptCommand("wjmp_if_z", "nl", cmdWjmpIfZ, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmpIfZ(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() != 0.0f) {
		return instr->next;
	}

	script->current = instr->args[1].getLabel();
	return instr->args[1].getLabel();
}

void ScriptCommands::registerCmdWjmpIfL() {
	new ScriptCommand("wjmp_if_l", "nnl", cmdWjmpIfL, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWjmpIfL(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() >= instr->args[1].getNumber()) {
		return instr->next;
	}

	script->current = instr->args[2].getLabel();
	return instr->args[2].getLabel();
}

void ScriptCommands::registerCmdJmpIfKey() {
	new ScriptCommand("jmp_if_key", "kl", cmdJmpIfKey, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdJmpIfKey(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = g_engine->keyInput;

	keyInput->updateKeyEdge((uint8)(instr->args[0].getKey() - keyInput->keyState));

	if ((*instr->args[0].getKey() & 0x80) != 0) {
		return instr->args[1].getLabel();
	}

	return instr->next;
}

void ScriptCommands::registerCmdBlock() {
	new ScriptCommand("block", "k", cmdBlock, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdBlock(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = g_engine->keyInput;

	keyInput->updateKeyEdge((uint8)(instr->args[0].getKey() - keyInput->keyState));
	return instr->next;
}

void ScriptCommands::registerCmdIfKey() {
	new ScriptCommand("if_key", "k", cmdIfKey, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfKey(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = g_engine->keyInput;

	keyInput->updateKeyEdge((uint8)(instr->args[0].getKey() - keyInput->keyState));

	if ((*instr->args[0].getKey() & 0x80) != 0) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdEndif() {
	new ScriptCommand("endif", nullptr, cmdEndif, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdEndif(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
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
	ScriptInstruction *end = instr->next;
	while (end && end->command->handler != cmdEndThread) {
		end = end->next;
	}

	return g_engine->scriptEngine->forkThread(instr, g_engine->scriptEngine->normalThreads, end);
}

void ScriptCommands::registerCmdBeginRthread() {
	new ScriptCommand("begin_rthread", nullptr, cmdBeginRthread, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdBeginRthread(ScriptCode *script, ScriptInstruction *instr) {
	ScriptInstruction *end = instr->next;
	while (end && end->command->handler != cmdEndThread) {
		end = end->next;
	}

	return g_engine->scriptEngine->forkThread(instr, g_engine->scriptEngine->renderThreads, end);
}

void ScriptCommands::registerCmdIfG() {
	new ScriptCommand("if_g", "nn", cmdIfG, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfG(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() > instr->args[1].getNumber()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfL() {
	new ScriptCommand("if_l", "nn", cmdIfL, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfL(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() < instr->args[1].getNumber()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfGe() {
	new ScriptCommand("if_ge", "nn", cmdIfGe, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfGe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() >= instr->args[1].getNumber()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfLe() {
	new ScriptCommand("if_le", "nn", cmdIfLe, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfLe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() <= instr->args[1].getNumber()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfE() {
	new ScriptCommand("if_e", "nn", cmdIfE, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfE(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfNe() {
	new ScriptCommand("if_ne", "nn", cmdIfNe, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfNe(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() != instr->args[1].getNumber()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfNz() {
	new ScriptCommand("if_nz", "n", cmdIfNz, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfNz(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() != 0.0f) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfZ() {
	new ScriptCommand("if_z", "n", cmdIfZ, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfZ(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == 0.0f) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfInrange() {
	new ScriptCommand("if_inrange", "nnn", cmdIfInrange, 1, "if a<b && b<c then ...");
}

ScriptInstruction *ScriptCommands::cmdIfInrange(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() < instr->args[1].getNumber()) {
		if (instr->args[1].getNumber() < instr->args[2].getNumber()) {
			return instr->next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfOutrange() {
	new ScriptCommand("if_outrange", "nnn", cmdIfOutrange, 1, "if b<=a || b>=c then ...");
}

ScriptInstruction *ScriptCommands::cmdIfOutrange(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[1].getNumber() <= instr->args[0].getNumber()) {
		return instr->next;
	}

	if (instr->args[1].getNumber() >= instr->args[2].getNumber()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSwitch() {
	new ScriptCommand("switch", "n", cmdSwitch, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSwitch(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getNumber() == 0.0f) {
		instr->args[0].setNumber(1.0f);
	} else {
		instr->args[0].setNumber(0.0f);
	}

	return instr->next;
}

void ScriptCommands::registerCmdModifySentence() {
	new ScriptCommand("ModifySentence", "csisn", cmdModifySentence, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdModifySentence(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->setDialogTextFromTextTable(instr->args[1].getString(), instr->args[2].getInteger(), instr->args[3].getString(), (int)(int64)instr->args[4].getNumber());
	return instr->next;
}

void ScriptCommands::registerCmdGetLastChoisePos() {
	new ScriptCommand("GetLastChoisePos", "ncs", cmdGetLastChoisePos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetLastChoisePos(ScriptCode *script, ScriptInstruction *instr) {
	Dialog *dialog = static_cast<Dialog *>(instr->args[1].getCharacter()->dialogs.find(instr->args[2].getString()));
	int result = -1;

	if (dialog && dialog->lastAnswer) {
		int position = 0;

		for (NamedNode *answer = dialog->answers.first; answer; answer = answer->next) {
			if (answer == dialog->lastAnswer) {
				result = position;
			}

			++position;
		}
	}

	instr->args[0].setNumber((float)result);
	return instr->next;
}

void ScriptCommands::registerCmdSetChoise() {
	new ScriptCommand("SetChoise", "csnn", cmdSetChoise, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetChoise(ScriptCode *script, ScriptInstruction *instr) {
	Dialog *dialog = static_cast<Dialog *>(instr->args[0].getCharacter()->dialogs.find(instr->args[1].getString()));
	if (dialog) {
		int position = 0;

		for (NamedNode *node = dialog->answers.first; node; node = node->next) {
			DialogAnswer *answer = static_cast<DialogAnswer *>(node);

			if ((double)position == instr->args[2].getNumber()) {
				if (instr->args[3].getNumber() == 0.0f) {
					answer->flags |= 4;
				} else {
					answer->flags &= ~4;
				}
			}

			++position;
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdRnd() {
	new ScriptCommand("Rnd", "nn", cmdRnd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRnd(ScriptCode *script, ScriptInstruction *instr) {
	int64 value = (int64)((double)g_engine->frand() * instr->args[1].getNumber());
	if ((double)value == instr->args[1].getNumber()) {
		value = (int64)((double)instr->args[1].getNumber() - 1.0);
	}

	instr->args[0].setNumber((float)value);
	return instr->next;
}

void ScriptCommands::registerCmdMov() {
	new ScriptCommand("mov", "nn", cmdMov, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMov(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].primary.pointer) {
		instr->args[0].setNumber(instr->args[1].getNumber());
	}

	return instr->next;
}

void ScriptCommands::registerCmdAdd() {
	new ScriptCommand("add", "nn", cmdAdd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAdd(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	instr->args[0].setNumber((float)((double)first + (double)second));
	return instr->next;
}

void ScriptCommands::registerCmdDec() {
	new ScriptCommand("dec", "n", cmdDec, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDec(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].setNumber((float)((double)instr->args[0].getNumber() - 1.0));
	return instr->next;
}

void ScriptCommands::registerCmdInc() {
	new ScriptCommand("inc", "n", cmdInc, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdInc(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].setNumber((float)((double)instr->args[0].getNumber() + 1.0));
	return instr->next;
}

void ScriptCommands::registerCmdSub() {
	new ScriptCommand("sub", "nn", cmdSub, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSub(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	instr->args[0].setNumber((float)((double)first - (double)second));
	return instr->next;
}

void ScriptCommands::registerCmdMul() {
	new ScriptCommand("mul", "nn", cmdMul, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMul(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	instr->args[0].setNumber((float)((double)first * (double)second));
	return instr->next;
}

void ScriptCommands::registerCmdDiv() {
	new ScriptCommand("div", "nn", cmdDiv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDiv(ScriptCode *script, ScriptInstruction *instr) {
	float first = instr->args[0].getNumber();
	float second = instr->args[1].getNumber();

	instr->args[0].setNumber((float)((double)first / (double)second));
	return instr->next;
}

void ScriptCommands::registerCmdPrintn() {
	new ScriptCommand("printn", "sn", cmdPrintn, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPrintn(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->textOverlay->drawText(0.0f, 0.0f, 0xFFFFFF, "%s %f", instr->args[0].getString(), (double)instr->args[1].getNumber());
	return instr->next;
}

void ScriptCommands::registerCmdPrintnXy() {
	new ScriptCommand("printn_xy", "nnsn", cmdPrintnXy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPrintnXy(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->textOverlay->drawText(instr->args[0].getNumber(), instr->args[1].getNumber(), 0xFFFFFF, "%s %f", instr->args[2].getString(), (double)instr->args[3].getNumber());
	return instr->next;
}

void ScriptCommands::registerCmdPrintXy() {
	new ScriptCommand("print_xy", "nns", cmdPrintXy, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPrintXy(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->textOverlay->drawText(instr->args[0].getNumber(), instr->args[1].getNumber(), 0xFFFFFF, "%s", instr->args[2].getString());
	return instr->next;
}

void ScriptCommands::registerCmdScale() {
	new ScriptCommand("scale", "ennn", cmdScale, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdScale(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setPosition(instr->args[1].getNumber(), instr->args[2].getNumber(), instr->args[3].getNumber(), 0);
	instr->script->lastEntity = instr->args[0].getEntity();
	return instr->next;
}

void ScriptCommands::registerCmdPlay() {
	new ScriptCommand("play", "ea", cmdPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlay(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->playAnim(instr->args[1].getInteger(), 0);
	instr->script->lastEntity = instr->args[0].getEntity();
	return instr->next;
}

void ScriptCommands::registerCmdPlayl() {
	new ScriptCommand("playl", "ea", cmdPlayl, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayl(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->playAnim(instr->args[1].getInteger(), 1);
	instr->script->lastEntity = instr->args[0].getEntity();
	return instr->next;
}

void ScriptCommands::registerCmdSetSpecialAction() {
	new ScriptCommand("SetSpecialAction", "c", cmdSetSpecialAction, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetSpecialAction(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->state = kStateSpecialAction;
	return instr->next;
}

void ScriptCommands::registerCmdWaitPlay() {
	new ScriptCommand("wait_play", "e", cmdWaitPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitPlay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getEntity()->getAnimStatus() == 2) {
		return instr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdWaitLastPlay() {
	new ScriptCommand("wait_last_play", nullptr, cmdWaitLastPlay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitLastPlay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->script->lastEntity->getAnimStatus() == 2) {
		return instr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetpos() {
	new ScriptCommand("setpos", "ea", cmdSetpos, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetpos(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->args[0].getEntity();
	if (!entity->animTable) {
		entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *entry = &entity->animTable[instr->args[1].getInteger()];

	entity->setScaledVector(&entry->startPosition);
	entity->setMatrix(3, &entry->startMatrix);
	instr->script->lastEntity = entity;
	return instr->next;
}

void ScriptCommands::registerCmdSetp() {
	new ScriptCommand("setp", "ea", cmdSetp, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetp(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->args[0].getEntity();
	if (!entity->animTable) {
		entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	entity->setScaledVector(&entity->animTable[instr->args[1].getInteger()].startPosition);
	instr->script->lastEntity = entity;
	return instr->next;
}

void ScriptCommands::registerCmdCopyrtEeafAbs() {
	new ScriptCommand("copyrt_eeaf_abs", "eeaf", cmdCopyrtEeafAbs, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopyrtEeafAbs(ScriptCode *script, ScriptInstruction *instr) {
	Entity *target = instr->args[0].getEntity();
	Entity *source = instr->args[1].getEntity();
	Matrix3 rotation;

	if (!source->animTable) {
		source->animTable = source->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *entry = &source->animTable[instr->args[2].getInteger()];

	target->setScaledVector(&entry->startPosition);
	rotation.fromEuler(0.0f, (float)((double)instr->args[3].getFloat() * kPi / 180.0), 0.0f);
	target->setMatrix(3, &rotation);
	instr->script->lastEntity = target;
	return instr->next;
}

void ScriptCommands::registerCmdCopyrtOffset() {
	new ScriptCommand("copyrt_offset", "eeeaf", cmdCopyrtOffset, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopyrtOffset(ScriptCode *script, ScriptInstruction *instr) {
	Entity *target = instr->args[0].getEntity();
	Entity *base = instr->args[1].getEntity();
	Entity *reference = instr->args[2].getEntity();

	if (!base->animTable) {
		base->animTable = base->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *baseEntries = base->animTable;

	if (!reference->animTable) {
		reference->animTable = reference->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *referenceEntry = &reference->animTable[instr->args[3].getInteger()];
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
	yaw.fromEuler(0.0f, (float)((double)instr->args[4].getFloat() * kPi / 180.0), 0.0f);
	offset = *yaw.transform(&offsetOut, &difference);
	combined.multiply(&yaw, &referenceMatrix);
	target->setVector(Vec3::add(&sum, &basePosition, &offset), 0);
	target->setMatrix(3, &combined);
	instr->script->lastEntity = target;
	return instr->next;
}

void ScriptCommands::registerCmdCopyrtEef() {
	new ScriptCommand("copyrt_eef", "eef", cmdCopyrtEef, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopyrtEef(ScriptCode *script, ScriptInstruction *instr) {
	Entity *target = instr->args[0].getEntity();
	Entity *source = instr->args[1].getEntity();
	Vec3 position;
	Matrix3 rotation;

	if (!source->animTable) {
		source->animTable = source->buildAnimTable(nullptr, nullptr, 0);
	}

	source->getVector(&position, 0);
	target->setVector(&position, 0);
	rotation.fromEuler(0.0f, (float)((double)instr->args[2].getFloat() * kPi / 180.0), 0.0f);
	target->setMatrix(3, &rotation);
	instr->script->lastEntity = target;
	return instr->next;
}

void ScriptCommands::registerCmdSetCharPosEntity() {
	new ScriptCommand("SetCharPos_Entity", "ce", cmdSetCharPosEntity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPosEntity(ScriptCode *script, ScriptInstruction *instr) {
	Entity *source = instr->args[1].getEntity();
	if (source) {
		Character *character = instr->args[0].getCharacter();

		if (!source->animTable) {
			source->animTable = source->buildAnimTable(nullptr, nullptr, 0);
		}

		Vec3 position = source->animTable->startPosition;
		Matrix3 rotation = source->animTable->startMatrix;

		character->entity->setVector(&position, 0);
		character->entity->setMatrix(3, &rotation);
		character->position = position;
		character->snapshotPosition = position;
		character->lastGoodPosition = position;
		character->tickStartPosition = position;
		character->startPosition = position;
	} else {
		g_engine->debugLog->logError("SetCharPos_Entity non fatta");
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetCharPos2DEntity() {
	new ScriptCommand("SetCharPos2D_Entity", "cen", cmdSetCharPos2DEntity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPos2DEntity(ScriptCode *script, ScriptInstruction *instr) {
	Entity *source = instr->args[1].getEntity();
	if (source) {
		Character *character = instr->args[0].getCharacter();

		if (!source->animTable) {
			source->animTable = source->buildAnimTable(nullptr, nullptr, 0);
		}

		Vec3 position = source->animTable->startPosition;
		Matrix3 rotation;

		character->entity->setVector(&position, 0);
		rotation.fromEuler(0.0f, (float)((double)instr->args[2].getNumber() * kPi / 180.0), 0.0f);
		character->entity->setMatrix(3, &rotation);
		character->position = position;
		character->snapshotPosition = position;
		character->lastGoodPosition = position;
		character->tickStartPosition = position;
		character->startPosition = position;

		if (character == g_engine->world.mainCharacter) {
			g_engine->world.cameraChangedFlag = 1;
		}
	} else {
		g_engine->debugLog->logError("SetCharPos_Entity non fatta");
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetCharPosCoords() {
	new ScriptCommand("SetCharPos_Coords", "cffffff", cmdSetCharPosCoords, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPosCoords(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Vec3 target(instr->args[1].getFloat(), instr->args[2].getFloat(), instr->args[3].getFloat());
	Vec3 lookAt(instr->args[4].getFloat(), instr->args[5].getFloat(), instr->args[6].getFloat());
	Vec3 direction;
	Vec3 scratch;
	Vec3 reference(0.0f, 0.0f, 1.0f);
	Vec3 axis;

	direction = *Vec3::subtract(&scratch, &lookAt, &target);
	direction = *Vec3::normalize(&scratch, &direction);

	float angle = (float)acos((double)Vec3::dot(&reference, &direction));

	axis = *Vec3::cross(&scratch, &reference, &direction);
	axis = *Vec3::normalize(&scratch, &axis);
	direction.x = 0.0f;
	direction.z = 0.0f;

	if (axis.y <= 0.0f) {
		direction.y = angle;
	} else {
		direction.y = -angle;
	}

	character->entity->setVector(&target, 0);
	character->entity->rotateByVector(3, &direction, 0.0f);
	character->position = target;
	character->snapshotPosition = target;
	character->lastGoodPosition = target;
	character->tickStartPosition = target;
	character->startPosition = target;
	return instr->next;
}

void ScriptCommands::registerCmdUpdateCharScale() {
	new ScriptCommand("UpdateCharScale", "cs", cmdUpdateCharScale, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUpdateCharScale(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Entity *entity = character->entity;
	Shape *shape = static_cast<Shape *>(instr->world->shapes.find(instr->args[1].getString()));
	if (!shape) {
		g_engine->debugLog->logError("ge_Shape %s non trovato!!!", instr->args[1].getString());
		warning("ScriptCommands::cmdUpdateCharScale(): shape '%s' not found", instr->args[1].getString());
		return instr->next;
	}

	if (!entity->animTable) {
		entity->animTable = entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 startPosition = entity->animTable->startPosition;
	Vec3 scale;
	Vec3 position;

	entity->getPosition(&scale);
	entity->getVector(&position, 0);
	position.y = shape->a.y;
	position.y = (float)((double)startPosition.y * scale.y + position.y);
	entity->setVector(&position, 0);
	character->position = position;
	character->snapshotPosition = position;
	character->lastGoodPosition = position;
	character->tickStartPosition = position;
	return instr->next;
}

void ScriptCommands::registerCmdSetCharPosVector() {
	new ScriptCommand("SetCharPos_Vector", "cs", cmdSetCharPosVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharPosVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->world->shapes.find(instr->args[1].getString()));
	if (!shape) {
		g_engine->debugLog->logError("ge_Shape %s non trovato!!!", instr->args[1].getString());
		warning("ScriptCommands::cmdSetCharPosVector(): shape '%s' not found", instr->args[1].getString());
		return instr->next;
	}

	character->placeAlongVector(shape);
	return instr->next;
}

void ScriptCommands::registerCmdSetYInterpVector() {
	new ScriptCommand("SetY_Interp_Vector", "cs", cmdSetYInterpVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetYInterpVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->world->shapes.find(instr->args[1].getString()));
	if (shape) {
		character->setYInterpolatedOnVector(shape);
	} else {
		g_engine->debugLog->logError("ge_Shape %s non trovato!!!", instr->args[1].getString());
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetYVector() {
	new ScriptCommand("SetY_Vector", "cs", cmdSetYVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetYVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->world->shapes.find(instr->args[1].getString()));
	if (shape) {
		character->setYFromShape(shape);
	} else {
		g_engine->debugLog->logError("ge_Shape %s non trovato!!!", instr->args[1].getString());
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetEntityPosVector() {
	new ScriptCommand("SetEntityPos_Vector", "ss", cmdSetEntityPosVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetEntityPosVector(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->world->scene->findEntity(instr->args[0].getString());
	Shape *shape = static_cast<Shape *>(instr->world->shapes.find(instr->args[1].getString()));
	if (shape && entity) {
		Vec3 start = shape->a;
		Vec3 end = shape->b;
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
		direction.x = 0.0f;
		direction.z = 0.0f;

		if (axis.y >= 0.0f) {
			direction.y = angle;
		} else {
			direction.y = -angle;
		}

		position = start;
		entity->setVector(&position, 0);
		entity->rotateByVector(3, &direction, 0.0f);
	} else {
		if (!shape) {
			g_engine->debugLog->showMessage("ge_Shape %s non trovato!!!", instr->args[1].getString());
		}

		if (!entity) {
			g_engine->debugLog->showMessage("Entita' %s non trovata!!!", instr->args[0].getString());
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdCloneEntity() {
	new ScriptCommand("CloneEntity", "ss.", cmdCloneEntity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCloneEntity(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdInsertInBackground() {
	new ScriptCommand("InsertInBackground", "re", cmdInsertInBackground, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdInsertInBackground(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getRoom()->backgroundSet->add(instr->args[1].getEntity());
	return instr->next;
}

void ScriptCommands::registerCmdSetCharRotationVector() {
	new ScriptCommand("SetCharRotation_Vector", "cs", cmdSetCharRotationVector, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCharRotationVector(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Shape *shape = static_cast<Shape *>(instr->world->shapes.find(instr->args[1].getString()));
	if (!shape) {
		g_engine->debugLog->logError("ge_Shape %s non trovato!!!", instr->args[1].getString());
		warning("ScriptCommands::cmdSetCharRotationVector(): shape '%s' not found", instr->args[1].getString());
		return instr->next;
	}

	if (!character->entity->animTable) {
		character->entity->animTable = character->entity->buildAnimTable(nullptr, nullptr, 0);
	}

	Vec3 start = shape->a;
	Vec3 end = shape->b;
	Vec3 direction;
	Vec3 scratch;
	Vec3 reference(0.0f, 0.0f, -1.0f);
	Vec3 axis;

	direction = *Vec3::subtract(&scratch, &end, &start);
	direction = *Vec3::normalize(&scratch, &direction);

	float angle = (float)acos((double)Vec3::dot(&reference, &direction));

	axis = *Vec3::cross(&scratch, &reference, &direction);
	axis = *Vec3::normalize(&scratch, &axis);
	direction.x = 0.0f;
	direction.z = 0.0f;

	if (axis.y >= 0.0f) {
		direction.y = angle;
	} else {
		direction.y = -angle;
	}

	character->entity->rotateByVector(3, &direction, 0.0f);
	return instr->next;
}

void ScriptCommands::registerCmdSetCameraMode() {
	new ScriptCommand("SetCameraMode", "i", cmdSetCameraMode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCameraMode(ScriptCode *script, ScriptInstruction *instr) {
	Character *mainCharacter = g_engine->world.mainCharacter;
	World *world = instr->world;
	int mode = instr->args[0].getInteger();
	if (mode == 1) {
		if (world->pendingCameraBody) {
			world->currentRoom->cameraEntity = world->pendingCameraBody;
		}

		world->updateCamera(mainCharacter, 0);
	}

	if (mode == 2) {
		world->updateCamera(mainCharacter, 1);
	}

	if (mode == 3) {
		g_engine->world.cameraChangedFlag = 1;
		world->updateCamera(mainCharacter, 2);
	}

	return instr->next;
}

void ScriptCommands::registerCmdLockCameraMode() {
	new ScriptCommand("LockCameraMode", nullptr, cmdLockCameraMode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLockCameraMode(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->cameraModeLocked = 1;
	return instr->next;
}

void ScriptCommands::registerCmdUnLockCameraMode() {
	new ScriptCommand("UnLockCameraMode", nullptr, cmdUnLockCameraMode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnLockCameraMode(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->cameraModeLocked = 0;
	return instr->next;
}

void ScriptCommands::registerCmdFakeCutScene() {
	new ScriptCommand("FakeCutScene", "s", cmdFakeCutScene, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFakeCutScene(ScriptCode *script, ScriptInstruction *instr) {
	instr->character->say(instr->args[0].getString(), 0, 0, 0);
	return instr->next;
}

void ScriptCommands::registerCmdFakeDialog() {
	new ScriptCommand("FakeDialog", "s", cmdFakeDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFakeDialog(ScriptCode *script, ScriptInstruction *instr) {
	instr->character->say(instr->args[0].getString(), 0, 0, 0);
	return instr->next;
}

void ScriptCommands::registerCmdSetSpotCameraParameters() {
	new ScriptCommand("SetSpotCameraParameters", "fffff", cmdSetSpotCameraParameters, 0, "SpotHeight,MaxSpotDeltaY,SpotDistance,SpotMinDistance,SpotSmooth");
}

ScriptInstruction *ScriptCommands::cmdSetSpotCameraParameters(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;

	engine->spotCameraHeight = engine->metersToUnits(instr->args[0].getFloat());
	engine->spotCameraArg2 = engine->metersToUnits(instr->args[1].getFloat());
	engine->spotCameraDistance = engine->metersToUnits(instr->args[2].getFloat());
	engine->spotCameraArg4 = engine->metersToUnits(instr->args[3].getFloat());
	engine->spotCameraArg5 = instr->args[4].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdSetcamera() {
	new ScriptCommand("setcamera", "e", cmdSetcamera, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetcamera(ScriptCode *script, ScriptInstruction *instr) {
	World *world = instr->world;
	if (world->currentCameraMode != 3) {
		g_engine->scriptEngine->savedCameraMode = world->currentCameraMode;
	}

	world->currentCameraEntity = instr->args[0].getEntity();
	world->scene->setCamera(instr->args[0].getEntity(), 0);
	world->updateCamera(world->mainCharacter, 3);
	return instr->next;
}

void ScriptCommands::registerCmdSetEntityRotation() {
	new ScriptCommand("SetEntityRotation", "sf", cmdSetEntityRotation, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetEntityRotation(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->world->scene->findEntity(instr->args[0].getString());
	if (entity) {
		entity->rotate(3, 0.0f, (float)((double)instr->args[1].getFloat() * kPi / 180.0), 0.0f, 0.0f);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetfocus() {
	new ScriptCommand("setfocus", "s", cmdSetfocus, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetfocus(ScriptCode *script, ScriptInstruction *instr) {
	World *world = instr->world;
	Entity *entity = world->scene->findEntity(instr->args[0].getString());
	if (entity) {
		if (world->currentCameraMode) {
			world->pendingCameraBody = entity;
		} else {
			if (g_engine->verboseParsing) {
				g_engine->debugLog->logError("..........setcamera %s", entity->getName());
			}

			world->currentCameraEntity = entity;
			world->scene->setCamera(entity, 0);
			world->currentRoom->cameraEntity = entity;
			world->pendingCameraBody = nullptr;
			world->updateCamera(world->mainCharacter, 0);
		}
	} else {
		g_engine->debugLog->logError("ERROR, non trovo la camera %s per il set focus", instr->args[0].getString());
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetfocusOffsetEaef() {
	new ScriptCommand("setfocus_offset_eaef", "eaef", cmdSetfocusOffsetEaef, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetfocusOffsetEaef(ScriptCode *script, ScriptInstruction *instr) {
	World *world = instr->world;
	Entity *target = instr->args[0].getEntity();
	Entity *reference = instr->args[2].getEntity();

	if (!target->animTable) {
		target->animTable = target->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *targetEntry = &target->animTable[instr->args[1].getInteger()];

	if (!reference->animTable) {
		reference->animTable = reference->buildAnimTable(nullptr, nullptr, 0);
	}

	AnimTableEntry *referenceEntries = reference->animTable;
	Vec3 referencePosition;
	Vec3 difference;
	Vec3 offset;
	Vec3 scratch;
	Vec3 sum;
	Vec3 offsetOut;
	Matrix3 yaw;

	reference->getVector(&referencePosition, 0);
	difference = *Vec3::subtract(&scratch, &targetEntry->startPosition, &referenceEntries->startPosition);
	yaw.fromEuler(0.0f, (float)((double)instr->args[3].getFloat() * kPi / 180.0), 0.0f);
	offset = *yaw.transform(&offsetOut, &difference);
	target->setVector(Vec3::add(&sum, &referencePosition, &offset), 0);
	target->setMatrix(3, &yaw);
	world->currentCameraEntity = target;
	world->scene->setCamera(target, 0);
	world->currentRoom->cameraEntity = target;
	world->updateCamera(instr->character, 0);
	instr->script->lastEntity = target;
	return instr->next;
}

void ScriptCommands::registerCmdResetcamera() {
	new ScriptCommand("resetcamera", "e", cmdResetcamera, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetcamera(ScriptCode *script, ScriptInstruction *instr) {
	if (g_engine->verboseParsing) {
		g_engine->debugLog->logError("..........resetcamera %s", instr->args[0].getEntity()->getName());
	}

	instr->world->updateCamera(instr->character, g_engine->scriptEngine->savedCameraMode);
	return instr->next;
}

void ScriptCommands::registerCmdSetplace() {
	new ScriptCommand("setplace", "r", cmdSetplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetplace(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = nullptr;
	World *world = nullptr;

	if (instr->character) {
		character = instr->character;
		world = instr->world;
	} else if (g_engine->world.mainCharacter) {
		character = g_engine->world.mainCharacter;
		world = &g_engine->world;
	} else {
		g_engine->debugLog->fatalError("Cant execute SetPlace, don't find the main char");
		return instr->next;
	}

	character->setPlace(instr->args[0].getRoom());
	world->enterRoom(instr->args[0].getRoom(), 0);

	if (world->currentCameraMode == 3) {
		world->currentCameraMode = g_engine->scriptEngine->savedCameraMode;
	}

	return instr->next;
}

void ScriptCommands::registerCmdCsetplace() {
	new ScriptCommand("csetplace", "cr", cmdCsetplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsetplace(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (g_engine->world.mainCharacter == character) {
		character->setPlace(instr->args[1].getRoom());
		instr->world->enterRoom(instr->args[1].getRoom(), 0);

		if (instr->world->currentCameraMode == 3) {
			instr->world->currentCameraMode = g_engine->scriptEngine->savedCameraMode;
		}
	} else {
		character->setPlace(instr->args[1].getRoom());
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetmap() {
	new ScriptCommand("setmap", "rs", cmdSetmap, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetmap(ScriptCode *script, ScriptInstruction *instr) {
	Room *room = instr->args[0].getRoom();
	bool found = false;

	for (int32 i = 0; i < room->mapCount; ++i) {
		if (scumm_stricmp(room->mapNames[i], instr->args[1].getString()) == 0) {
			room->currentMap = &room->maps[i];
			found = true;
			break;
		}
	}

	if (!found) {
		g_engine->debugLog->showMessage("Map %s is not present in MapList of room %s(Map not set in room)!", instr->args[1].getString(), room->name);
	}

	return instr->next;
}

void ScriptCommands::registerCmdPortalsOff() {
	new ScriptCommand("portals_off", nullptr, cmdPortalsOff, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPortalsOff(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->scriptEngine->portalsEnabledBeforeOff = g_engine->portalsEnabled;
	g_engine->portalsEnabled = 0;
	return instr->next;
}

void ScriptCommands::registerCmdPortalsOn() {
	new ScriptCommand("portals_on", nullptr, cmdPortalsOn, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPortalsOn(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->portalsEnabled = g_engine->scriptEngine->portalsEnabledBeforeOff;
	return instr->next;
}

void ScriptCommands::registerCmdPlayMusic() {
	new ScriptCommand("Play_Music", "si", cmdPlayMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayMusic(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	if (scumm_stricmp("none", instr->args[0].getString()) != 0) {
		snprintf(buffer, sizeof(buffer), "%s/music/%s", g_engine->gamePath, instr->args[0].getString());
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetNextMpCode() {
	new ScriptCommand("SetNextMpCode", "s", cmdSetNextMpCode, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetNextMpCode(ScriptCode *script, ScriptInstruction *instr) {
	Common::strlcpy(g_engine->nextMpCodeText, instr->args[0].getString(), sizeof(g_engine->nextMpCodeText));
	return instr->next;
}

void ScriptCommands::registerCmdIfplace() {
	new ScriptCommand("ifplace", "r", cmdIfplace, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfplace(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->character->room == instr->args[0].getRoom()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfcplace() {
	new ScriptCommand("ifcplace", "cr", cmdIfcplace, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfcplace(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getCharacter()->room == instr->args[1].getRoom()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfCharInDialog() {
	new ScriptCommand("if_Char_InDialog", "c", cmdIfCharInDialog, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCharInDialog(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getCharacter()->currentDialog) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfIsPlayingCut() {
	new ScriptCommand("if_Is_PlayingCut", nullptr, cmdIfIsPlayingCut, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsPlayingCut(ScriptCode *script, ScriptInstruction *instr) {
	if (g_engine->cutRunningPrevTick) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfIsOpenMenuInterface() {
	new ScriptCommand("if_Is_OpenMenuInterface", nullptr, cmdIfIsOpenMenuInterface, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsOpenMenuInterface(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = g_engine->world.menuInterface;
	bool open = false;

	if (menu) {
		open = menu->isOpen != 0;
	}

	if (open) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfNoKeyPressed() {
	new ScriptCommand("if_No_Key_Pressed", nullptr, cmdIfNoKeyPressed, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfNoKeyPressed(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = g_engine->keyInput;
	if (!keyInput->anyKeyDown(keyInput->keyState)) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfIsOpenInterface() {
	new ScriptCommand("if_Is_OpenInterface", nullptr, cmdIfIsOpenInterface, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsOpenInterface(ScriptCode *script, ScriptInstruction *instr) {
	Character *mainCharacter = g_engine->world.mainCharacter;
	bool open = false;

	if (mainCharacter->interfaceObject) {
		open = mainCharacter->interfaceObject->isOpen != 0;
	}

	if (open) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfobjstate() {
	new ScriptCommand("ifobjstate", "ss", cmdIfobjstate, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfobjstate(ScriptCode *script, ScriptInstruction *instr) {
	GameObject *object = instr->character->findObject(instr->args[0].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", instr->args[0].getString(), instr->character->name);
		return instr->next;
	}

	if (object->flagsMatch(instr->args[1].getString())) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfCobjstate() {
	new ScriptCommand("ifCobjstate", "css", cmdIfCobjstate, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfCobjstate(ScriptCode *script, ScriptInstruction *instr) {
	GameObject *object = instr->args[0].getCharacter()->findObject(instr->args[1].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", instr->args[1].getString(), instr->character->name);
		return instr->next;
	}

	if (object->flagsMatch(instr->args[2].getString())) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetobj() {
	new ScriptCommand("setobj", "ss", cmdSetobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetobj(ScriptCode *script, ScriptInstruction *instr) {
	GameObject *object = instr->character->findObject(instr->args[0].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", instr->args[0].getString(), instr->character->name);
		return instr->next;
	}

	object->parseText(instr->character, instr->args[1].getString());
	return instr->next;
}

void ScriptCommands::registerCmdCsetobj() {
	new ScriptCommand("csetobj", "css", cmdCsetobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsetobj(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	GameObject *object = character->findObject(instr->args[1].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", instr->args[1].getString(), character->name);
		return instr->next;
	}

	object->parseText(character, instr->args[2].getString());
	return instr->next;
}

void ScriptCommands::registerCmdLinkentity() {
	new ScriptCommand("linkentity", "ees", cmdLinkentity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLinkentity(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[1].getEntity()->linkBody(instr->args[0].getEntity(), instr->args[2].getString());
	return instr->next;
}

void ScriptCommands::registerCmdLinksubobj() {
	new ScriptCommand("linksubobj", "eses", cmdLinksubobj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLinksubobj(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[2].getEntity()->reparentChild(instr->args[0].getEntity(), instr->args[1].getString(), instr->args[3].getString());
	return instr->next;
}

void ScriptCommands::registerCmdHide() {
	new ScriptCommand("hide", "e", cmdHide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHide(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setVisibility(4, 1);
	return instr->next;
}

void ScriptCommands::registerCmdUnhide() {
	new ScriptCommand("unhide", "e", cmdUnhide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhide(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setVisibility(4, 0);
	return instr->next;
}

void ScriptCommands::registerCmdE3DHide() {
	new ScriptCommand("E3D_hide", "e", cmdE3DHide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3DHide(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setVisibility(2, 1);
	return instr->next;
}

void ScriptCommands::registerCmdE3DUnhide() {
	new ScriptCommand("E3D_unhide", "e", cmdE3DUnhide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3DUnhide(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->setVisibility(2, 0);
	return instr->next;
}

void ScriptCommands::registerCmdE3DParse() {
	new ScriptCommand("E3D_parse", "s", cmdE3DParse, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3DParse(ScriptCode *script, ScriptInstruction *instr) {
	instr->world->scene->runScript(instr->args[0].getString(), 0);
	return instr->next;
}

void ScriptCommands::registerCmdSetLightState() {
	new ScriptCommand("SetLightState", "en", cmdSetLightState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetLightState(ScriptCode *script, ScriptInstruction *instr) {
	Entity *entity = instr->args[0].getEntity();
	if (entity->kind == kEntityKindLight) {
		entity->setFlag(0x20000, (int)(int64)instr->args[1].getNumber());
	}

	return instr->next;
}

void ScriptCommands::registerCmdShowIFace() {
	new ScriptCommand("ShowIFace", "n", cmdShowIFace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowIFace(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = g_engine->world.menuInterface;
	if (!menu) {
		warning("ScriptCommands::cmdShowIFace(): no menu interface");
		return instr->next;
	}

	if (instr->args[0].getNumber() == 0.0f) {
		menu->open(&g_engine->world);
	} else {
		menu->close(&g_engine->world);
	}

	return instr->next;
}

void ScriptCommands::registerCmdShowData() {
	new ScriptCommand("ShowData", "s", cmdShowData, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShowData(ScriptCode *script, ScriptInstruction *instr) {
	Scene *scene = g_engine->world.scene;

	g_engine->lucifer->setTimeScale(0.0f);

	EntitySet *set = scene->newEntitySet(1, instr->args[0].getString(), "createdset", 0, 0);
	if (set->liveCount) {
		scene->showSet(set);
	}

	set->clear();
	delete set;
	g_engine->lucifer->setTimeScale(70.0f);
	return instr->next;
}

void ScriptCommands::registerCmdSetStartPosition() {
	new ScriptCommand("SetStartPosition", "c", cmdSetStartPosition, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetStartPosition(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Vec3 position;

	character->entity->getVector(&position, 0);
	character->position = position;
	character->lastGoodPosition = position;
	character->flags &= ~kCharacterFlagActive;
	character->snapshotPosition = position;
	return instr->next;
}

void ScriptCommands::registerCmdUnlinkentity() {
	new ScriptCommand("unlinkentity", "e", cmdUnlinkentity, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnlinkentity(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getEntity()->unlinkBody();
	return instr->next;
}

void ScriptCommands::registerCmdSay() {
	new ScriptCommand("say", "s", cmdSay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->character) {
		instr->character->say(instr->args[0].getString(), 0, 0, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSayn() {
	new ScriptCommand("sayn", "sn", cmdSayn, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSayn(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kTextBufferSize];

	if (instr->character) {
		snprintf(buffer, sizeof(buffer), instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber());
		instr->character->say(buffer, 0, 0, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdCsay() {
	new ScriptCommand("csay", "cs", cmdCsay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsay(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->say(instr->args[1].getString(), 0, 0, 0);
	return instr->next;
}

void ScriptCommands::registerCmdCsayTextable() {
	new ScriptCommand("csay_Textable", "csn", cmdCsayTextable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsayTextable(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	TextTable *table = static_cast<TextTable *>(g_engine->textTableList.find(instr->args[1].getString()));
	int32 line = (int32)(int64)((double)g_engine->frand() * instr->args[2].getNumber());
	if (table && line < table->lineCount) {
		if (line < 0) {
			warning("ScriptCommands::cmdCsayTextable(): negative line %d", line);
			return instr->next;
		}

		character->say(const_cast<char *>(table->getLine(line)), 0, 0, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdCsayFromTextable() {
	new ScriptCommand("csay_FromTextable", "csn", cmdCsayFromTextable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCsayFromTextable(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	TextTable *table = static_cast<TextTable *>(g_engine->textTableList.find(instr->args[1].getString()));
	int32 line = (int32)(int64)instr->args[2].getNumber();
	if (table && line < table->lineCount) {
		if (line < 0) {
			warning("ScriptCommands::cmdCsayFromTextable(): negative line %d", line);
			return instr->next;
		}

		character->say(const_cast<char *>(table->getLine(line)), 0, 0, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdWaitSay() {
	new ScriptCommand("wait_say", nullptr, cmdWaitSay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitSay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->character->sayTicks > 0) {
		return instr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdCwaitSay() {
	new ScriptCommand("cwait_say", "c", cmdCwaitSay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCwaitSay(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getCharacter()->sayTicks > 0) {
		return instr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetDialogCameras() {
	new ScriptCommand("SetDialogCameras", "ee", cmdSetDialogCameras, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetDialogCameras(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->world.dialogCameraFirst = instr->args[0].getEntity();
	g_engine->world.dialogCameraSecond = instr->args[1].getEntity();
	return instr->next;
}

void ScriptCommands::registerCmdCharon() {
	new ScriptCommand("charon", "c", cmdCharon, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCharon(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->setPlace(instr->args[0].getCharacter()->room);
	return instr->next;
}

void ScriptCommands::registerCmdStartDialog() {
	new ScriptCommand("start_dialog", "cs", cmdStartDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStartDialog(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &g_engine->world;
	Character *character = instr->args[0].getCharacter();
	if (!character->startDialog(instr->args[1].getString())) {
		g_engine->debugLog->logError("non trovo il dialogo %s", instr->args[1].getString());
	}

	instr->script->dialogCharacter = character;

	if (world->currentCameraMode != 3) {
		world->cameraModeBeforeDialog = world->currentCameraMode;
	}

	return instr->next;
}

void ScriptCommands::registerCmdStartWork() {
	new ScriptCommand("start_work", "cf", cmdStartWork, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStartWork(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character) {
		character->timerHook = (int)((int64)((double)instr->args[1].getFloat() * 70.0) + g_engine->display->frameCount);
	} else {
		g_engine->debugLog->logError("non trovo il character %s", "(null)");
	}

	return instr->next;
}

void ScriptCommands::registerCmdWaitLastDialog() {
	new ScriptCommand("wait_last_dialog", nullptr, cmdWaitLastDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitLastDialog(ScriptCode *script, ScriptInstruction *instr) {
	Character *dialogCharacter = instr->script->dialogCharacter;
	if (!dialogCharacter) {
		warning("ScriptCommands::cmdWaitLastDialog(): no dialog was started by this script");
		return instr->next;
	}

	if (dialogCharacter->currentDialog) {
		return instr;
	}

	g_engine->world.dialogCameraFirst = nullptr;
	g_engine->world.dialogCameraSecond = nullptr;
	return instr->next;
}

void ScriptCommands::registerCmdSetNoCameraReset() {
	new ScriptCommand("SetNoCameraReset", "cn", cmdSetNoCameraReset, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetNoCameraReset(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character) {
		character->noCameraReset = (int)(int64)instr->args[1].getNumber();
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetCurrentAnimSet() {
	new ScriptCommand("SetCurrentAnimSet", "cs", cmdSetCurrentAnimSet, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetCurrentAnimSet(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	AnimSet *animSet = static_cast<AnimSet *>(character->animSets.find(instr->args[1].getString()));
	if (animSet && animSet != character->animSet) {
		character->state = kStateChangeAnimSet;
		character->lastStepKey = -1;
		character->pendingAnimSet = animSet;
		character->entity->setStateFlag(1, 1);
	}

	return instr->next;
}

void ScriptCommands::registerCmdUpdateInventory() {
	new ScriptCommand("UpdateInventory", "c", cmdUpdateInventory, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUpdateInventory(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->interfaceObject->carouselDirty = 1;
	return instr->next;
}

void ScriptCommands::registerCmdIfobjselected() {
	new ScriptCommand("ifobjselected", "cs", cmdIfobjselected, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfobjselected(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	GameObject *object = character->findObject(instr->args[1].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", character->name, instr->character->name);
		return instr->next;
	}

	if (character->inventory.indexOfItem(object) == character->inventory.getSelectedIndex()) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfobjininv() {
	new ScriptCommand("ifobjininv", "cs", cmdIfobjininv, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfobjininv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	GameObject *object = character->findObject(instr->args[1].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", instr->args[1].getString(), instr->character->name);
		return instr->next;
	}

	if (character->inventory.containsItem(object)) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfallobjnoselected() {
	new ScriptCommand("ifallobjnoselected", "c", cmdIfallobjnoselected, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfallobjnoselected(ScriptCode *script, ScriptInstruction *instr) {
	if (!instr->args[0].getCharacter()->inventory.selectedCount) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdDeSelectObj() {
	new ScriptCommand("DeSelectObj", "cs", cmdDeSelectObj, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDeSelectObj(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	int index = character->inventory.indexOfName(instr->args[1].getString());
	if (index == -1) {
		g_engine->debugLog->logError("Object %s is not present in inventory of character %s", instr->args[1].getString(), character->name);
	} else {
		character->inventory.deselect(index);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetsample() {
	new ScriptCommand("setsample", "iS", cmdSetsample, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetsample(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->character;
	int slot = instr->args[0].getInteger();
	if (slot < 0 || slot >= 16) {
		warning("ScriptCommands::cmdSetsample(): sample slot %d out of range", slot);
		return instr->next;
	}

	if (character->samples[slot]) {
		if (g_engine->verboseParsing) {
			g_engine->debugLog->logError("Modify sample %d", slot);
		}
	} else {
		++character->sampleCount;

		if (g_engine->verboseParsing) {
			g_engine->debugLog->logError("Create new sample %d", slot);
		}
	}

	character->samples[slot] = instr->args[1].getSample();
	return instr->next;
}

void ScriptCommands::registerCmdAddobjininv() {
	new ScriptCommand("addobjininv", "cs", cmdAddobjininv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAddobjininv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	Character *mainCharacter = g_engine->world.mainCharacter;
	GameObject *object = character->findObject(instr->args[1].getString());
	if (!object) {
		g_engine->debugLog->fatalError("Cant Find obj %s executing the %s script", instr->args[1].getString(), instr->character->name);
		return instr->next;
	}

	if (!character->inventory.containsItem(object)) {
		object->parseText(character, "pickable FALSE examinable FALSE assigned TRUE");
		character->inventory.insertItem(object, character->interfaceObject->centerIndex);
		g_engine->world.scene->hide(object->entity);

		if (mainCharacter->room->objectSet) {
			mainCharacter->room->objectSet->removeByName(object->entity->getName());
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdSubobjininv() {
	new ScriptCommand("subobjininv", "cs", cmdSubobjininv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSubobjininv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	int index = character->inventory.indexOfName(instr->args[1].getString());
	if (index != -1) {
		GameObject *item = static_cast<GameObject *>(character->inventory.getItem(index));
		Interface *interfaceObject = character->interfaceObject;
		if (interfaceObject->centerIndex > index || (index == character->inventory.itemCount - 1 && index && interfaceObject->centerIndex == index)) {
			--interfaceObject->centerIndex;
			interfaceObject->startAngle = (float)((double)interfaceObject->startAngle - 360.0 / (double)interfaceObject->slotCount * kPi / 180.0);
		}

		character->inventory.removeItem(index);
		g_engine->world.scene->hide(item->entity);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSelectObjInInv() {
	new ScriptCommand("SelectObjInInv", "cs", cmdSelectObjInInv, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSelectObjInInv(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	int index = character->inventory.indexOfName(instr->args[1].getString());
	if (index != -1) {
		character->inventory.select(index, 1);
	}

	return instr->next;
}

void ScriptCommands::registerCmdIfHeHasMoney() {
	new ScriptCommand("ifHeHasMoney", "ci", cmdIfHeHasMoney, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfHeHasMoney(ScriptCode *script, ScriptInstruction *instr) {
	if ((double)instr->args[1].getInteger() <= instr->args[0].getCharacter()->fighter->money) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfInDialog() {
	new ScriptCommand("ifInDialog", nullptr, cmdIfInDialog, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfInDialog(ScriptCode *script, ScriptInstruction *instr) {
	Character *dialogCharacter = instr->script->dialogCharacter;
	if (!dialogCharacter) {
		warning("ScriptCommands::cmdIfInDialog(): no dialog was started by this script");
		return skipBlock(instr);
	}

	if (dialogCharacter->currentDialog) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfcombine() {
	new ScriptCommand("ifcombine", "ss", cmdIfcombine, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfcombine(ScriptCode *script, ScriptInstruction *instr) {
	Character *mainCharacter = g_engine->world.mainCharacter;
	Inventory *inventory = &mainCharacter->inventory;
	Interface *interfaceObject = mainCharacter->interfaceObject;
	GameObject *first = static_cast<GameObject *>(inventory->getSelectedItemIfNamed(instr->args[0].getString()));
	if (!first && interfaceObject->selectedItem && scumm_stricmp(instr->args[0].getString(), interfaceObject->selectedItem->name) == 0) {
		first = interfaceObject->selectedItem;
	}

	GameObject *second = static_cast<GameObject *>(inventory->getSelectedItemIfNamed(instr->args[1].getString()));
	if (!second && interfaceObject->selectedItem && scumm_stricmp(instr->args[1].getString(), interfaceObject->selectedItem->name) == 0) {
		second = interfaceObject->selectedItem;
	}

	bool combined = first && second && ((first->flags & kObjectFlagCombined) == 0 || (second->flags & kObjectFlagCombined) == 0);
	if (combined) {
		int firstIndex = inventory->indexOfItem(first);
		if (firstIndex != -1) {
			inventory->deselect(firstIndex);
		}

		int secondIndex = inventory->indexOfItem(second);
		if (secondIndex != -1) {
			inventory->deselect(secondIndex);
		}

		first->flags |= kObjectFlagCombined;
		second->flags |= kObjectFlagCombined;
		interfaceObject->combineFlag = 1;
	}

	if (combined) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdAddmoney() {
	new ScriptCommand("addmoney", "ci", cmdAddmoney, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdAddmoney(ScriptCode *script, ScriptInstruction *instr) {
	Fighter *fighter = instr->args[0].getCharacter()->fighter;

	fighter->money = (float)((double)instr->args[1].getInteger() + fighter->money);
	return instr->next;
}

void ScriptCommands::registerCmdPlayFilm() {
	new ScriptCommand("play_film", "s", cmdPlayFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayFilm(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;
	char buffer[kLongPathBufferSize];

	engine->audioManager->pushClassVolume(5, 0);
	snprintf(buffer, sizeof(buffer), "%s/%s/extras/%s", engine->gamePath, engine->mainplaceName, instr->args[0].getString());
	instr->script->film = Film::open(buffer, nullptr);

	if (!instr->script->film) {
		engine->debugLog->logError("Error opening FILM %s", buffer);
	}

	engine->busyThisTick = 1;
	engine->cutRunningThisTick = 1;
	return instr->next;
}

void ScriptCommands::registerCmdPlayCDFilm() {
	new ScriptCommand("play_CD_film", "s", cmdPlayCDFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlayCDFilm(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;
	ScriptEngine *scriptEngine = engine->scriptEngine;
	char buffer[kLongPathBufferSize];

	engine->audioManager->pushClassVolume(5, 0);

	if (engine->aviFromCd) {
		snprintf(buffer, sizeof(buffer), "%s", instr->args[0].getString());
		instr->script->film = Film::open(buffer, nullptr);

		if (instr->script->film) {
			scriptEngine->playCdFilmFrameDrawn = 0;
			return instr->next;
		}

		engine->cutRunningThisTick = 1;
		engine->busyThisTick = 1;

		if (!scriptEngine->playCdFilmFrameDrawn) {
			GameImage *warningImage = engine->world.cdWarningImage;
			if (warningImage) {
				engine->lucifer->beginFrame(0);
				warningImage->blit(0);
				engine->lucifer->endFrame();
				engine->lucifer->beginFrame(0);
				warningImage->blit(0);
				engine->lucifer->endFrame();
			}

			scriptEngine->playCdFilmFrameDrawn = 1;
		}

		return instr;
	}

	snprintf(buffer, sizeof(buffer), "%s/%s", engine->gamePath, instr->args[0].getString());
	instr->script->film = Film::open(buffer, nullptr);
	return instr->next;
}

void ScriptCommands::registerCmdWaitLastFilm() {
	new ScriptCommand("wait_last_film", nullptr, cmdWaitLastFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitLastFilm(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;
	int playing = 0;

	if (instr->script->film) {
		playing = Film::update(instr->script->film, 0);
	}

	engine->cutRunningThisTick = 1;
	engine->busyThisTick = 1;

	if (playing && !engine->skipPressed) {
		return instr;
	}

	engine->audioManager->popClassVolume(5);
	engine->skipPressed = 0;

	if (instr->script->film) {
		Film::close(instr->script->film);
	}

	return instr->next;
}

void ScriptCommands::registerCmdLastframeFilm() {
	new ScriptCommand("lastframe_film", nullptr, cmdLastframeFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdLastframeFilm(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->display->captureFrame();
	g_engine->lucifer->presentDisplay();
	g_engine->display->restoreFrame();
	return instr->next;
}

void ScriptCommands::registerCmdHide3d() {
	new ScriptCommand("hide3d", nullptr, cmdHide3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHide3d(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->lucifer->enabled3D = 0;
	return instr->next;
}

void ScriptCommands::registerCmdUnhide3d() {
	new ScriptCommand("unhide3d", nullptr, cmdUnhide3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhide3d(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->lucifer->enabled3D = 1;
	return instr->next;
}

void ScriptCommands::registerCmdDisable3d() {
	new ScriptCommand("disable3d", nullptr, cmdDisable3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisable3d(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->lucifer->enabled3D = 0;
	g_engine->lucifer->setTimeScale(0.0f);
	return instr->next;
}

void ScriptCommands::registerCmdEnable3d() {
	new ScriptCommand("enable3d", nullptr, cmdEnable3d, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdEnable3d(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->lucifer->enabled3D = 1;
	g_engine->lucifer->setTimeScale(g_engine->gameTick->ticksPerSecond);
	return instr->next;
}

void ScriptCommands::registerCmdPlaysample() {
	new ScriptCommand("playsample", "Si", cmdPlaysample, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlaysample(ScriptCode *script, ScriptInstruction *instr) {
	Sound *sample = instr->args[0].getSample();
	if (sample) {
		sample->playPositioned(instr->args[1].getInteger(), instr->script->type, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdPlaysampleByIndex() {
	new ScriptCommand("playsample_byIndex", "snn", cmdPlaysampleByIndex, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdPlaysampleByIndex(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kPathBufferSize];

	snprintf(buffer, sizeof(buffer), "%s%02d.wav", instr->args[0].getString(), (uint32)(int64)instr->args[1].getNumber());

	Sound *sample = g_engine->audioManager->findSample(buffer, 0);
	if (sample) {
		sample->playPositioned((int)(int64)instr->args[2].getNumber(), instr->script->type, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdWaitTime() {
	new ScriptCommand("wait_time", "n", cmdWaitTime, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitTime(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->script->waitCounter == ScriptCode::kWaitIdle) {
		instr->script->waitCounter = (int)(int64)((double)instr->args[0].getNumber() * g_engine->gameTick->ticksPerSecond);
	}

	instr->script->waitCounter -= g_engine->display->framesSinceReset;

	if (instr->script->waitCounter >= 0) {
		return instr;
	}

	instr->script->waitCounter = ScriptCode::kWaitIdle;
	return instr->next;
}

void ScriptCommands::registerCmdWaitFrames() {
	new ScriptCommand("wait_frames", "n", cmdWaitFrames, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitFrames(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->script->waitCounter == ScriptCode::kWaitIdle) {
		instr->script->waitCounter = (int)(int64)instr->args[0].getNumber();
	}

	if (--instr->script->waitCounter >= 0) {
		return instr;
	}

	instr->script->waitCounter = ScriptCode::kWaitIdle;
	return instr->next;
}

void ScriptCommands::registerCmdHideDialog() {
	new ScriptCommand("Hide_Dialog", nullptr, cmdHideDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideDialog(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->character) {
		instr->character->dialogHidden = 1;
	} else {
		g_engine->world.mainCharacter->dialogHidden = 1;
	}

	return instr->next;
}

void ScriptCommands::registerCmdUnhideDialog() {
	new ScriptCommand("Unhide_Dialog", nullptr, cmdUnhideDialog, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideDialog(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->character) {
		instr->character->dialogHidden = 0;
	} else {
		g_engine->world.mainCharacter->dialogHidden = 0;
	}

	return instr->next;
}

void ScriptCommands::registerCmdQuitGame() {
	new ScriptCommand("quit_game", nullptr, cmdQuitGame, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdQuitGame(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->fatalExit();
	return instr->next;
}

void ScriptCommands::registerCmdRestoreMainplace() {
	new ScriptCommand("RestoreMainplace", "s", cmdRestoreMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdRestoreMainplace(ScriptCode *script, ScriptInstruction *instr) {
	int unused;
	const char *name = g_engine->saveManager->readMainplaceIndex(instr->args[0].getString(), &unused);
	if (name) {
		g_engine->mainplaceChangePending = 1;
		Common::strlcpy(g_engine->pendingMainplaceName, name, sizeof(g_engine->pendingMainplaceName));
	}

	return instr->next;
}

void ScriptCommands::registerCmdGetSavedMainplace() {
	new ScriptCommand("GetSavedMainplace", "ns", cmdGetSavedMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdGetSavedMainplace(ScriptCode *script, ScriptInstruction *instr) {
	int index = 0;

	g_engine->saveManager->readMainplaceIndex(instr->args[1].getString(), &index);
	instr->args[0].setNumber((float)index);
	return instr->next;
}

void ScriptCommands::registerCmdSaveMainplace() {
	new ScriptCommand("SaveMainplace", "ss", cmdSaveMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSaveMainplace(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->saveManager->writeMainplaceIndex(instr->args[0].getString(), instr->args[1].getString());
	return instr->next;
}

void ScriptCommands::registerCmdChangeMainplace() {
	new ScriptCommand("ChangeMainplace", "s", cmdChangeMainplace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdChangeMainplace(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->mainplaceChangePending = 1;
	Common::strlcpy(g_engine->pendingMainplaceName, instr->args[0].getString(), sizeof(g_engine->pendingMainplaceName));
	return instr->next;
}

void ScriptCommands::registerCmdChangeMainplaceTTable() {
	new ScriptCommand("ChangeMainplaceTTable", "sn", cmdChangeMainplaceTTable, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdChangeMainplaceTTable(ScriptCode *script, ScriptInstruction *instr) {
	TextTable *table = static_cast<TextTable *>(g_engine->textTableList.find(instr->args[0].getString()));
	if (table) {
		float line = instr->args[1].getNumber();
		if ((double)table->lineCount > line) {
			g_engine->mainplaceChangePending = 1;
			Common::strlcpy(g_engine->pendingMainplaceName, table->getLine((int)(int64)instr->args[1].getNumber()), sizeof(g_engine->pendingMainplaceName));
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdFacefilm() {
	new ScriptCommand("facefilm", "cii", cmdFacefilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFacefilm(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	int index = instr->args[1].getInteger();
	if (index < 0 || index >= 8) {
		warning("ScriptCommands::cmdFacefilm(): film index %d out of range", index);
		return instr->next;
	}

	if (character->filmTextures[index]) {
		character->faceLayer->setTexture(static_cast<E3d::FlcPlayer *>(character->filmTextures[index]), 1, instr->args[2].getInteger());
	}

	character->faceFilm = instr->args[2].getInteger();
	return instr->next;
}

void ScriptCommands::registerCmdCopymat() {
	new ScriptCommand("copymat", "ss", cmdCopymat, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdCopymat(ScriptCode *script, ScriptInstruction *instr) {
	Layer *destination = instr->world->scene->getLayer(instr->args[0].getString(), 8, nullptr);
	Layer *source = instr->world->scene->getLayer(instr->args[1].getString(), 8, nullptr);
	if (destination && source) {
		destination->copyFrom(source);
		delete destination;
		delete source;
	}

	return instr->next;
}

void ScriptCommands::registerCmdStartchat() {
	new ScriptCommand("startchat", "c", cmdStartchat, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdStartchat(ScriptCode *script, ScriptInstruction *instr) {
	return instr->next;
}

void ScriptCommands::registerCmdIfvargreat() {
	new ScriptCommand("ifvargreat", "vf", cmdIfvargreat, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvargreat(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[1].getFloat() < instr->args[0].getVariable()->value) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarless() {
	new ScriptCommand("ifvarless", "vf", cmdIfvarless, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarless(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[1].getFloat() > instr->args[0].getVariable()->value) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvargreateq() {
	new ScriptCommand("ifvargreateq", "vf", cmdIfvargreateq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvargreateq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[1].getFloat() <= instr->args[0].getVariable()->value) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarlesseq() {
	new ScriptCommand("ifvarlesseq", "vf", cmdIfvarlesseq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarlesseq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[1].getFloat() >= instr->args[0].getVariable()->value) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvareq() {
	new ScriptCommand("ifvareq", "vf", cmdIfvareq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvareq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[1].getFloat() == instr->args[0].getVariable()->value) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarnoteq() {
	new ScriptCommand("ifvarnoteq", "vf", cmdIfvarnoteq, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarnoteq(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[1].getFloat() != instr->args[0].getVariable()->value) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvartrue() {
	new ScriptCommand("ifvartrue", "vf", cmdIfvartrue, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvartrue(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getVariable()->value != 0.0f) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdIfvarfalse() {
	new ScriptCommand("ifvarfalse", "vf", cmdIfvarfalse, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfvarfalse(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getVariable()->value == 0.0f) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdVarset() {
	new ScriptCommand("varset", "vf", cmdVarset, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVarset(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getVariable()->value = instr->args[1].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdVaradd() {
	new ScriptCommand("varadd", "vf", cmdVaradd, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVaradd(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->args[0].getVariable();

	variable->value = (float)((double)instr->args[1].getFloat() + (double)variable->value);
	return instr->next;
}

void ScriptCommands::registerCmdVarsub() {
	new ScriptCommand("varsub", "vf", cmdVarsub, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVarsub(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->args[0].getVariable();

	variable->value = (float)((double)variable->value - (double)instr->args[1].getFloat());
	return instr->next;
}

void ScriptCommands::registerCmdVarmultiply() {
	new ScriptCommand("varmultiply", "vf", cmdVarmultiply, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVarmultiply(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->args[0].getVariable();

	variable->value = (float)((double)instr->args[1].getFloat() * (double)variable->value);
	return instr->next;
}

void ScriptCommands::registerCmdVardivide() {
	new ScriptCommand("vardivide", "vf", cmdVardivide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdVardivide(ScriptCode *script, ScriptInstruction *instr) {
	ScriptVariable *variable = instr->args[0].getVariable();

	variable->value = (float)((double)variable->value / (double)instr->args[1].getFloat());
	return instr->next;
}

void ScriptCommands::registerCmdSetchGhostfx() {
	new ScriptCommand("setch_ghostfx", "ciiii", cmdSetchGhostfx, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetchGhostfx(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	int color = instr->args[3].getInteger() | (instr->args[2].getInteger() << 8) | (instr->args[1].getInteger() << 16);

	if (character->faceLayer) {
		character->faceLayer->setColor(color, 0);
	}

	if (character->bodyLayer) {
		character->bodyLayer->setColor(color, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetWaitState() {
	new ScriptCommand("SetWaitState", "ci", cmdSetWaitState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetWaitState(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();

	if (instr->args[1].getInteger()) {
		character->state = kStateWait;
	} else {
		character->state = 0;
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetchar() {
	new ScriptCommand("setchar", "cs", cmdSetchar, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetchar(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->parseFromText(&g_engine->world, instr->args[1].getString());
	return instr->next;
}

void ScriptCommands::registerCmdIfcharstate() {
	new ScriptCommand("ifcharstate", "cs", cmdIfcharstate, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfcharstate(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getCharacter()->matchesFlagKeywords(instr->args[1].getString())) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdShutup() {
	new ScriptCommand("Shutup", "c", cmdShutup, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShutup(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->stopSay();
	return instr->next;
}

void ScriptCommands::registerCmdShutupAll() {
	new ScriptCommand("ShutupAll", nullptr, cmdShutupAll, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShutupAll(ScriptCode *script, ScriptInstruction *instr) {
	for (NamedNode *node = g_engine->world.characters.first; node; node = node->next) {
		static_cast<Character *>(node)->stopSay();
	}

	return instr->next;
}

void ScriptCommands::registerCmdShutupAllNPG() {
	new ScriptCommand("ShutupAll_NPG", nullptr, cmdShutupAllNPG, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdShutupAllNPG(ScriptCode *script, ScriptInstruction *instr) {
	for (NamedNode *node = g_engine->world.characters.first; node; node = node->next) {
		if (g_engine->world.mainCharacter != node) {
			static_cast<Character *>(node)->stopSay();
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdWaitNoCollide() {
	new ScriptCommand("Wait_NoCollide", "c", cmdWaitNoCollide, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdWaitNoCollide(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	int rangeCollisions = character->collidesWithObjectRanges();
	if (character->collidesWithCharacters() + rangeCollisions) {
		return instr;
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetAttackDelay() {
	new ScriptCommand("SetAttackDelay", "cff", cmdSetAttackDelay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAttackDelay(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();

	character->attackDelayMin = (int)(int64)instr->args[1].getFloat();
	character->attackDelayMax = (int)(int64)instr->args[2].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdSetAttackPauseLength() {
	new ScriptCommand("SetAttackPauseLength", "cff", cmdSetAttackPauseLength, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAttackPauseLength(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();

	character->attackPauseLengthMin = (int)(int64)instr->args[1].getFloat();
	character->attackPauseLengthMax = (int)(int64)instr->args[2].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdSetAttackPauseStat() {
	new ScriptCommand("SetAttackPauseStat", "cff", cmdSetAttackPauseStat, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetAttackPauseStat(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();

	character->attackPauseMin = (int)(int64)instr->args[1].getFloat();
	character->attackPauseMax = (int)(int64)instr->args[2].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdSetJumpAttack() {
	new ScriptCommand("SetJumpAttack", "cff", cmdSetJumpAttack, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetJumpAttack(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();

	character->addJumpRange = instr->args[1].getFloat();
	character->jumpLength = instr->args[2].getFloat();
	return instr->next;
}

void ScriptCommands::registerCmdSetHandicap() {
	new ScriptCommand("SetHandicap", "csff", cmdSetHandicap, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetHandicap(ScriptCode *script, ScriptInstruction *instr) {
	AnimSet *animSet = static_cast<AnimSet *>(instr->args[0].getCharacter()->animSets.find(instr->args[1].getString()));
	if (animSet) {
		animSet->handicapAllowed = (int)(int64)instr->args[2].getFloat();
		animSet->handicapWindow = (int)(int64)instr->args[3].getFloat();
	}

	return instr->next;
}

void ScriptCommands::registerCmdForceCharStay() {
	new ScriptCommand("ForceCharStay", "c", cmdForceCharStay, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdForceCharStay(ScriptCode *script, ScriptInstruction *instr) {
	instr->args[0].getCharacter()->playFirstAnim();
	return instr->next;
}

void ScriptCommands::registerCmdMenuOff() {
	new ScriptCommand("MenuOff", nullptr, cmdMenuOff, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuOff(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = g_engine->world.menuInterface;
	if (menu) {
		menu->isOpen = 0;
		g_engine->lucifer->enabled3D = 1;
		menu->closeDelay = 100;
		instr->world->clearInterfaceSelection();
	}

	return instr->next;
}

void ScriptCommands::registerCmdDisableInterface() {
	new ScriptCommand("DisableInterface", "i", cmdDisableInterface, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableInterface(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->interfaceDisabled = instr->args[0].getInteger();
	return instr->next;
}

void ScriptCommands::registerCmdDisableMenuInterface() {
	new ScriptCommand("DisableMenuInterface", "i", cmdDisableMenuInterface, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableMenuInterface(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface *menu = g_engine->world.menuInterface;
	if (menu) {
		menu->disabled = instr->args[0].getInteger();
	}

	return instr->next;
}

void ScriptCommands::registerCmdDisableChangeOfWeapon() {
	new ScriptCommand("DisableChangeOfWeapon", "i", cmdDisableChangeOfWeapon, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableChangeOfWeapon(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->world.disableChangeOfWeapon = instr->args[0].getInteger();
	return instr->next;
}

void ScriptCommands::registerCmdDisableCollision() {
	new ScriptCommand("DisableCollision", "i", cmdDisableCollision, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableCollision(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->world.disableCollision = instr->args[0].getInteger();
	return instr->next;
}

void ScriptCommands::registerCmdDisableCombatMusic() {
	new ScriptCommand("DisableCombatMusic", "i", cmdDisableCombatMusic, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdDisableCombatMusic(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->combatMusicDisabled = instr->args[0].getInteger();
	return instr->next;
}

void ScriptCommands::registerCmdReserveExecut() {
	new ScriptCommand("reserve_execut", nullptr, cmdReserveExecut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdReserveExecut(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	scriptEngine->portalsEnabledReserved = g_engine->portalsEnabled;
	scriptEngine->executReserved = 1;
	g_engine->portalsEnabled = 0;
	return instr->next;
}

void ScriptCommands::registerCmdFreeExecut() {
	new ScriptCommand("free_execut", nullptr, cmdFreeExecut, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdFreeExecut(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	scriptEngine->executReserved = 0;
	g_engine->portalsEnabled = scriptEngine->portalsEnabledReserved;
	return instr->next;
}

void ScriptCommands::registerCmdClearAll() {
	new ScriptCommand("ClearAll", nullptr, cmdClearAll, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdClearAll(ScriptCode *script, ScriptInstruction *instr) {
	Lucifer *lucifer = g_engine->lucifer;

	g_engine->world.scene->resetTransient();
	lucifer->beginFrame(0);
	lucifer->endScene();
	lucifer->endFrame();
	lucifer->beginFrame(0);
	lucifer->endScene();
	lucifer->endFrame();
	return instr->next;
}

void ScriptCommands::registerCmdResetPngPosition() {
	new ScriptCommand("ResetPngPosition", "r", cmdResetPngPosition, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetPngPosition(ScriptCode *script, ScriptInstruction *instr) {
	Room *room = instr->args[0].getRoom();
	if (room) {
		for (NamedNode *node = g_engine->world.characters.first; node; node = node->next) {
			Character *character = static_cast<Character *>(node);
			if (character->room == room && (character->flags & kCharacterFlagVisible) != 0 && character->autoWalk && character != g_engine->world.mainCharacter && character->state != kStateWait) {
				character->setPosition(character->startPosition.x, character->startPosition.y, character->startPosition.z, 0);
			}
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdHideCharacter() {
	new ScriptCommand("Hide_Character", "c", cmdHideCharacter, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHideCharacter(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character->entity) {
		character->entity->setVisibility(4, 1);
	}

	return instr->next;
}

void ScriptCommands::registerCmdUnhideCharacter() {
	new ScriptCommand("Unhide_Character", "c", cmdUnhideCharacter, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdUnhideCharacter(ScriptCode *script, ScriptInstruction *instr) {
	Character *character = instr->args[0].getCharacter();
	if (character->entity) {
		character->entity->setVisibility(4, 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdSetMainPlayer() {
	new ScriptCommand("SetMainPlayer", "c", cmdSetMainPlayer, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetMainPlayer(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &g_engine->world;
	Character *character = instr->args[0].getCharacter();

	character->controlType = 0;

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *other = static_cast<Character *>(node);
		if (character != other && !other->controlType) {
			other->controlType = 2;
		}
	}

	world->mainCharacter = character;
	character->setPlace(character->room);
	world->enterRoom(character->room, 0);
	return instr->next;
}

void ScriptCommands::registerCmdIfIsMainChar() {
	new ScriptCommand("ifIsMainChar", "c", cmdIfIsMainChar, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfIsMainChar(ScriptCode *script, ScriptInstruction *instr) {
	if (instr->args[0].getCharacter() == g_engine->world.mainCharacter) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetClassVolume() {
	new ScriptCommand("SetClassVolume", "in", cmdSetClassVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetClassVolume(ScriptCode *script, ScriptInstruction *instr) {
	AudioManager *audio = g_engine->audioManager;
	int classId = instr->args[0].getInteger();
	if (classId < 0 || classId >= 8) {
		warning("ScriptCommands::cmdSetClassVolume(): audio class %d out of range", classId);
		return instr->next;
	}

	audio->classVolume[classId] = instr->args[1].getNumber();
	audio->refreshClassVolumes(classId);
	return instr->next;
}

void ScriptCommands::registerCmdSetGlobalMasterVolume() {
	new ScriptCommand("SetGlobalMasterVolume", "n", cmdSetGlobalMasterVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetGlobalMasterVolume(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->audioManager->masterVolume = instr->args[0].getNumber();
	return instr->next;
}

void ScriptCommands::registerCmdHitfx() {
	new ScriptCommand("hitfx", "csn", cmdHitfx, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdHitfx(ScriptCode *script, ScriptInstruction *instr) {
	CharacterCombat *combat = g_engine->characterCombat;
	Character *character = instr->args[0].getCharacter();

	if (combat->findHitParts()) {
		if (character->entity) {
			Vec3 forward;
			Vec3 position;

			character->entity->getForwardVector(&forward);

			SensorDef *sensorDef = static_cast<SensorDef *>(character->animSet->sensorDefs.find(instr->args[1].getString()));
			if (sensorDef) {
				static_cast<EntityFilm *>(sensorDef->film)->getVector(&position);
				combat->hitSkizzoForce[1] = forward;
				combat->hitPartsParticles1->position = position;
				combat->hitPartsParticles1->emitterDuration = 25.0f;
				combat->hitPartsParticles1->rateMultiplier = 1.0f;
				combat->hitPartsParticles1->density = 1.0f;
				combat->hitPartsParticles2->emitterDuration = 25.0f;
				combat->hitPartsParticles2->position = position;
				combat->hitPartsParticles2->rateMultiplier = 1.0f;
				combat->hitPartsParticles2->density = 1.0f;
			}
		}
	}

	return instr->next;
}

void ScriptCommands::registerCmdSpecialSet() {
	new ScriptCommand("SpecialSet", "s", cmdSpecialSet, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSpecialSet(ScriptCode *script, ScriptInstruction *instr) {
	World *world = &g_engine->world;
	if (world->scene) {
		if (world->specialEntitySet) {
			world->specialEntitySet->clear();
			delete world->specialEntitySet;
			world->specialEntitySet = nullptr;
		}

		world->specialEntitySet = world->scene->newEntitySet(1, instr->args[0].getString(), "createdset", 0, 0);
	}

	world->enterRoom(world->currentRoom, 0);
	return instr->next;
}

void ScriptCommands::registerCmdResetparticles() {
	new ScriptCommand("resetparticles", nullptr, cmdResetparticles, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetparticles(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->world.scene->resetParticles();
	return instr->next;
}

bool ScriptCommands::bindMenuLayers() {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Scene *scene = g_engine->world.scene;

	if (!scriptEngine->snapshotOverlayLayer) {
		scriptEngine->snapshotOverlayLayer = scene->getLayer("overlay_snapshot", 9, &scriptEngine->snapshotOverlayLayer);
	}

	if (!scriptEngine->screenOverlayLayer) {
		scriptEngine->screenOverlayLayer = scene->getLayer("overlay_screen", 9, &scriptEngine->screenOverlayLayer);
	}

	if (!scriptEngine->slotTextureLayer) {
		scriptEngine->slotTextureLayer = scene->getLayer("Int_Slot_sin.texture", 9, &scriptEngine->slotTextureLayer);
	}

	if (!scriptEngine->noSaveOverlayLayer) {
		scriptEngine->noSaveOverlayLayer = scene->getLayer("overlay_nosave", 9, &scriptEngine->noSaveOverlayLayer);
	}

	return scriptEngine->snapshotOverlayLayer && scriptEngine->screenOverlayLayer && scriptEngine->slotTextureLayer && scriptEngine->noSaveOverlayLayer;
}

void ScriptCommands::registerCmdMenuGetSnapshot() {
	new ScriptCommand("menu_get_snapshot", nullptr, cmdMenuGetSnapshot, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuGetSnapshot(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	if (bindMenuLayers()) {
		scriptEngine->slotTextureLayer->copyFrom(scriptEngine->noSaveOverlayLayer);
		scriptEngine->slotTextureLayer->draw();
	}

	return instr->next;
}

void ScriptCommands::registerCmdMenuSaveSnapshot() {
	new ScriptCommand("menu_save_snapshot", "n", cmdMenuSaveSnapshot, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSaveSnapshot(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	char buffer[kPathBufferSize];

	if (bindMenuLayers()) {
		snprintf(buffer, sizeof(buffer), "%s/Save/SaveSnap%02d.tga", g_engine->gamePath, (uint32)(int64)instr->args[0].getNumber());
		scriptEngine->snapshotOverlayLayer->savePixmap(buffer);
	}

	return instr->next;
}

void ScriptCommands::registerCmdMenuLoadSnapshot() {
	new ScriptCommand("menu_load_snapshot", "n", cmdMenuLoadSnapshot, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuLoadSnapshot(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	char buffer[kPathBufferSize];

	if (bindMenuLayers()) {
		snprintf(buffer, sizeof(buffer), "%s/Save/SaveSnap%02d.tga", g_engine->gamePath, (uint32)(int64)instr->args[0].getNumber());

		if (!scriptEngine->slotTextureLayer->loadPixmap(buffer)) {
			scriptEngine->slotTextureLayer->copyFrom(scriptEngine->noSaveOverlayLayer);
		}

		scriptEngine->slotTextureLayer->draw();
	}

	return instr->next;
}

void ScriptCommands::registerCmdMenuState() {
	new ScriptCommand("menu_state", "n", cmdMenuState, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuState(ScriptCode *script, ScriptInstruction *instr) {
	Layer *options = MenuInterface::createOptionsLayer();

	options->setState(0, instr->args[0].getNumber() > 0.0f);
	return instr->next;
}

void ScriptCommands::registerCmdMenuClear() {
	new ScriptCommand("menu_clear", nullptr, cmdMenuClear, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuClear(ScriptCode *script, ScriptInstruction *instr) {
	MenuInterface::createOptionsLayer()->fillRect(0.0f, 0.0f, 100.0f, 100.0f);
	return instr->next;
}

void ScriptCommands::registerCmdMenuBegin() {
	new ScriptCommand("menu_begin", "nnninn", cmdMenuBegin, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuBegin(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();

	scriptEngine->menuX = instr->args[0].getNumber();
	scriptEngine->menuY = instr->args[1].getNumber();
	scriptEngine->menuLineStep = instr->args[2].getNumber();
	scriptEngine->menuTextColor = instr->args[3].getInteger();
	options->setFont("font_base", instr->args[4].getNumber(), instr->args[5].getNumber());
	return instr->next;
}

void ScriptCommands::registerCmdMenuCtext() {
	new ScriptCommand("menu_ctext", "is", cmdMenuCtext, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuCtext(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();

	scriptEngine->menuTextColor = instr->args[0].getInteger();
	Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", instr->args[1].getString());
	scriptEngine->menuY = scriptEngine->menuY + scriptEngine->menuLineStep;
	return instr->next;
}

void ScriptCommands::registerCmdMenuText() {
	new ScriptCommand("menu_text", "s", cmdMenuText, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuText(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();

	Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", instr->args[0].getString());
	scriptEngine->menuY = scriptEngine->menuY + scriptEngine->menuLineStep;
	return instr->next;
}

void ScriptCommands::registerCmdMenuSetEmptyFiletext() {
	new ScriptCommand("menu_SetEmptyFiletext", "s", cmdMenuSetEmptyFiletext, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetEmptyFiletext(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	if (strlen(instr->args[0].getString()) >= ScriptEngine::kEmptySlotTextSize) {
		warning("ScriptCommands::cmdMenuSetEmptyFiletext(): text '%s' does not fit in %d bytes", instr->args[0].getString(), ScriptEngine::kEmptySlotTextSize);
	}

	Common::strlcpy(scriptEngine->emptySlotText, instr->args[0].getString(), sizeof(scriptEngine->emptySlotText));
	return instr->next;
}

void ScriptCommands::registerCmdMenuDisplayFiles() {
	new ScriptCommand("menu_DisplayFiles", "in", cmdMenuDisplayFiles, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuDisplayFiles(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Layer *options = MenuInterface::createOptionsLayer();
	char buffer[kLongPathBufferSize];

	scriptEngine->menuTextColor = instr->args[0].getInteger();

	for (int i = 0; (double)i < instr->args[1].getNumber(); ++i) {
		SaveHeader header;

		snprintf(buffer, sizeof(buffer), "%s/Save/Save%02d.sav", g_engine->gamePath, i);
		g_engine->saveGame->readHeader(buffer, &header, 0);

		if (header.valid) {
			Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", header.date);
		} else {
			Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", scriptEngine->emptySlotText);
		}

		scriptEngine->menuY = scriptEngine->menuY + scriptEngine->menuLineStep;
	}

	return instr->next;
}

void ScriptCommands::registerCmdIfEmptyFile() {
	new ScriptCommand("if_EmptyFile", "n", cmdIfEmptyFile, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdIfEmptyFile(ScriptCode *script, ScriptInstruction *instr) {
	char buffer[kLongPathBufferSize];
	SaveHeader header;

	snprintf(buffer, sizeof(buffer), "%s/Save/Save%02d.sav", g_engine->gamePath, (uint32)(int64)instr->args[0].getNumber());
	g_engine->saveGame->readHeader(buffer, &header, 0);

	if (!header.valid) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdSetLoadFile() {
	new ScriptCommand("SetLoadFile", "n", cmdSetLoadFile, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetLoadFile(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->loadSlotRequested = 1;
	g_engine->saveSlotIndex = (int)(int64)instr->args[0].getNumber();
	return instr->next;
}

void ScriptCommands::registerCmdSetSaveFile() {
	new ScriptCommand("SetSaveFile", "n", cmdSetSaveFile, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdSetSaveFile(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->saveSlotRequested = 1;
	g_engine->saveSlotIndex = (int)(int64)instr->args[0].getNumber();
	return instr->next;
}

void ScriptCommands::registerCmdMenuSetColors() {
	new ScriptCommand("Menu_SetColors", "ii", cmdMenuSetColors, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetColors(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->scriptEngine->menuNormalColor = instr->args[0].getInteger();
	g_engine->scriptEngine->menuSelectedColor = instr->args[1].getInteger();
	return instr->next;
}

void ScriptCommands::registerCmdMenuSpace() {
	new ScriptCommand("Menu_Space", "n", cmdMenuSpace, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSpace(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	scriptEngine->menuY = scriptEngine->menuY + instr->args[0].getNumber();
	return instr->next;
}

void ScriptCommands::registerCmdMenuButton() {
	new ScriptCommand("Menu_Button", "nnsk", cmdMenuButton, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuButton(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	KeyInput *keyInput = g_engine->keyInput;
	Layer *options = MenuInterface::createOptionsLayer();

	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		scriptEngine->menuTextColor = scriptEngine->menuSelectedColor;
	} else {
		scriptEngine->menuTextColor = scriptEngine->menuNormalColor;
	}

	Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", instr->args[2].getString());
	scriptEngine->menuY = scriptEngine->menuY + scriptEngine->menuLineStep;

	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		keyInput->updateKeyEdge((uint8)(instr->args[3].getKey() - keyInput->keyState));
	}

	if ((*instr->args[3].getKey() & 0x80) != 0) {
		if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
			return instr->next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuSlide() {
	new ScriptCommand("Menu_Slide", "nnsnnnkk", cmdMenuSlide, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSlide(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	KeyInput *keyInput = g_engine->keyInput;
	Layer *options = MenuInterface::createOptionsLayer();
	char bar[kTextBufferSize];

	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		scriptEngine->menuTextColor = scriptEngine->menuSelectedColor;
	} else {
		scriptEngine->menuTextColor = scriptEngine->menuNormalColor;
	}

	Common::strlcpy(bar, scriptEngine->menuSlideEmptyText, sizeof(bar));

	for (int i = 0; (double)i < instr->args[3].getNumber(); ++i) {
		if (strlen(bar) >= sizeof(bar) - 1) {
			warning("ScriptCommands::cmdMenuSlide(): slider is longer than %d characters", (int)sizeof(bar) - 1);
			break;
		}

		Common::strlcat(bar, "~", sizeof(bar));
	}

	Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", instr->args[2].getString());
	scriptEngine->menuY = (float)((double)scriptEngine->menuY + (double)scriptEngine->menuLineStep + 4.0);
	Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", bar);
	scriptEngine->menuY = scriptEngine->menuY + scriptEngine->menuLineStep;

	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		keyInput->updateKeyEdge((uint8)(instr->args[6].getKey() - keyInput->keyState));
		keyInput->updateKeyEdge((uint8)(instr->args[7].getKey() - keyInput->keyState));

		if ((*instr->args[6].getKey() & 0x80) != 0) {
			if ((double)instr->args[3].getNumber() > (double)instr->args[4].getNumber()) {
				instr->args[3].setNumber((float)((double)instr->args[3].getNumber() - 1.0));
			}
		}

		if ((*instr->args[7].getKey() & 0x80) != 0) {
			if ((double)instr->args[3].getNumber() < (double)instr->args[5].getNumber()) {
				instr->args[3].setNumber((float)((double)instr->args[3].getNumber() + 1.0));
			}
		}
	}

	if ((*instr->args[6].getKey() & 0x80) != 0 || (*instr->args[7].getKey() & 0x80) != 0) {
		if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
			return instr->next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuList() {
	new ScriptCommand("Menu_List", "nnssnkk", cmdMenuList, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuList(ScriptCode *script, ScriptInstruction *instr) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	KeyInput *keyInput = g_engine->keyInput;
	Layer *options = MenuInterface::createOptionsLayer();
	char text[kTextBufferSize];

	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		scriptEngine->menuTextColor = scriptEngine->menuSelectedColor;
	} else {
		scriptEngine->menuTextColor = scriptEngine->menuNormalColor;
	}

	if (strlen(instr->args[2].getString()) >= sizeof(text)) {
		warning("ScriptCommands::cmdMenuList(): text '%s' does not fit in %d bytes", instr->args[2].getString(), (int)sizeof(text));
	}

	Common::strlcpy(text, instr->args[2].getString(), sizeof(text));

	TextTable *table = static_cast<TextTable *>(g_engine->textTableList.find(instr->args[3].getString()));
	if (table) {
		if (instr->args[4].getNumber() >= 0.0f) {
			if ((double)table->lineCount > instr->args[4].getNumber()) {
				Common::strlcat(text, table->getLine((int)(int64)instr->args[4].getNumber()), sizeof(text));
			}
		}
	}

	Layer::printfColored(options, scriptEngine->menuX, scriptEngine->menuY, scriptEngine->menuTextColor, "%s", text);
	scriptEngine->menuY = scriptEngine->menuY + scriptEngine->menuLineStep;

	if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
		keyInput->updateKeyEdge((uint8)(instr->args[5].getKey() - keyInput->keyState));
		keyInput->updateKeyEdge((uint8)(instr->args[6].getKey() - keyInput->keyState));

		if ((*instr->args[5].getKey() & 0x80) != 0) {
			if (instr->args[4].getNumber() > 0.0f) {
				instr->args[4].setNumber((float)((double)instr->args[4].getNumber() - 1.0));
			}
		}

		if ((*instr->args[6].getKey() & 0x80) != 0) {
			if (!table) {
				warning("ScriptCommands::cmdMenuList(): text table '%s' not found", instr->args[3].getString());
			} else if ((double)(table->lineCount - 1) > instr->args[4].getNumber()) {
				instr->args[4].setNumber((float)((double)instr->args[4].getNumber() + 1.0));
			}
		}
	}

	if ((*instr->args[5].getKey() & 0x80) != 0 || (*instr->args[6].getKey() & 0x80) != 0) {
		if (instr->args[0].getNumber() == instr->args[1].getNumber()) {
			return instr->next;
		}
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuHandler() {
	new ScriptCommand("Menu_Handler", "nnnkki", cmdMenuHandler, 1, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuHandler(ScriptCode *script, ScriptInstruction *instr) {
	KeyInput *keyInput = g_engine->keyInput;

	keyInput->updateKeyEdge((uint8)(instr->args[3].getKey() - keyInput->keyState));
	keyInput->updateKeyEdge((uint8)(instr->args[4].getKey() - keyInput->keyState));

	if (instr->args[5].getInteger()) {
		float value = instr->args[0].getNumber();

		if ((*instr->args[3].getKey() & 0x80) != 0) {
			value = (float)((double)value - 1.0);
			if ((double)value < (double)instr->args[1].getNumber()) {
				value = instr->args[2].getNumber();
			}

			instr->args[0].setNumber(value);
		}

		if ((*instr->args[4].getKey() & 0x80) != 0) {
			float next = (float)((double)value + 1.0);
			if ((double)next > (double)instr->args[2].getNumber()) {
				next = instr->args[1].getNumber();
			}

			instr->args[0].setNumber(next);
		}
	} else {
		if ((*instr->args[3].getKey() & 0x80) != 0) {
			if ((double)instr->args[0].getNumber() > (double)instr->args[1].getNumber() && instr->args[0].primary.pointer) {
				instr->args[0].setNumber((float)((double)instr->args[0].getNumber() - 1.0));
			}
		}

		if ((*instr->args[4].getKey() & 0x80) != 0) {
			if ((double)instr->args[0].getNumber() < (double)instr->args[2].getNumber() && instr->args[0].primary.pointer) {
				instr->args[0].setNumber((float)((double)instr->args[0].getNumber() + 1.0));
			}
		}
	}

	if ((*instr->args[3].getKey() & 0x80) != 0 || (*instr->args[4].getKey() & 0x80) != 0) {
		return instr->next;
	}

	return skipBlock(instr);
}

void ScriptCommands::registerCmdMenuSetShadows() {
	new ScriptCommand("Menu_SetShadows", "nnn", cmdMenuSetShadows, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetShadows(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;

	engine->shadowsType = (int)(int64)instr->args[0].getNumber();
	engine->shadowsQuality = (int)(int64)instr->args[2].getNumber();

	if (instr->args[1].getNumber() != 0.0f) {
		engine->world.setShadowType(engine->shadowsType, engine->shadowsQuality);
	}

	return instr->next;
}

void ScriptCommands::registerCmdMenuSetMusicVolume() {
	new ScriptCommand("Menu_SetMusicVolume", "nn", cmdMenuSetMusicVolume, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdMenuSetMusicVolume(ScriptCode *script, ScriptInstruction *instr) {
	ZeroComicoEngine *engine = g_engine;

	engine->musicVolumeSetting = (int)(int64)instr->args[0].getNumber();

	if (instr->args[1].getNumber() != 0.0f) {
		engine->audioManager->classVolume[0] = (float)((double)engine->musicVolumeSetting * 4.0);
		engine->audioManager->volumeDirtyToken = -1.0f;
	}

	return instr->next;
}

void ScriptCommands::registerCmdE3dAntialias() {
	new ScriptCommand("e3d_antialias", "n", cmdE3dAntialias, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdE3dAntialias(ScriptCode *script, ScriptInstruction *instr) {
	g_engine->antialiasSetting = (int)(int64)instr->args[0].getNumber();

	if (instr->args[0].getNumber() < 1.0f) {
		instr->world->scene->runScript("NoAntialiasing", 0);
	} else {
		instr->world->scene->runScript("Antialiasing", 0);
	}

	return instr->next;
}

void ScriptCommands::registerCmdResetMaterialFilm() {
	new ScriptCommand("ResetMaterialFilm", "s", cmdResetMaterialFilm, 0, nullptr);
}

ScriptInstruction *ScriptCommands::cmdResetMaterialFilm(ScriptCode *script, ScriptInstruction *instr) {
	Layer *layer = instr->world->scene->getLayer(instr->args[0].getString(), 0, nullptr);
	if (layer) {
		layer->refresh();
	}

	return instr->next;
}

} // End of namespace ZeroComico
