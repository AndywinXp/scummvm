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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/verb_table.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sheep_value.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

Common::String FlagMgr::makeCaseFunctionName(int caseId) {
	return Common::String::format("C%d$", caseId);
}

void FlagMgr::freeCaseLogic() {
	if (_sheepContext == kInvalidSheepHandle)
		return;

	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();

	_sheepCode.clear();
	sheepEngine->removeSheepReference((uint16)_sheepContext);
	sheepEngine->unloadSheep((uint16)_sheepContext);
	_sheepContext = kInvalidSheepHandle;
}

bool FlagMgr::addCaseLogic(int caseId, const char *expression) {
	if (!*expression) {
		if (Gk3Engine::isDeveloperMode())
			warning("FlagMgr::addCaseLogic(): empty case logic for %s found! Fix yer NVCs.", Gk3Engine::getCaseName(caseId));

		return false;
	}

	if (_sheepCode.empty()) {
		if (Gk3Engine::isDeveloperMode())
			_sheepCode = "symbols\n{\n\tint n$, v$, c$, m$;\n}\n\ncode\n{\n";
		else
			_sheepCode = "symbols{int n$,v$,c$,m$;}code{";
	}

	if (Gk3Engine::isDeveloperMode()) {
		Common::String functionName = makeCaseFunctionName(caseId) + "()";
		if (_sheepCode.contains(functionName)) {
			warning("FlagMgr::addCaseLogic(): duplicate case logic for %s found! Fix yer NVCs.", Gk3Engine::getCaseName(caseId));
			return false;
		}
	}

	Common::String syntaxCheck = Common::String::format("#symbols{int n$,v$,c$,m$;}code{x$(){m$ = %s;}}", expression);
	if (!g_engine->getApp()->getSheepEngine()->checkCommandSyntax(syntaxCheck.c_str()))
		return false;

	if (Gk3Engine::isDeveloperMode())
		_sheepCode += Common::String::format("\t// %s\n\tC%d$()\n\t{\n\t\tm$ = %s;\n\t}\n", Gk3Engine::getCaseName(caseId), caseId, expression);
	else
		_sheepCode += Common::String::format("C%d$(){m$=%s;}", caseId, expression);

	return true;
}

void FlagMgr::endCaseLogic() {
	if (Gk3Engine::isDeveloperMode())
		_sheepCode += "}\n";
	else
		_sheepCode += "}";

	compileCaseLogic();
}

void FlagMgr::compileCaseLogic() {
	if (_sheepCode.empty())
		return;

	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();

	_sheepContext = sheepEngine->compileSheep("Case Evaluation", _sheepCode.c_str(), (int32)_sheepCode.size());
	if (_sheepContext == kInvalidSheepHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("FlagMgr::compileCaseLogic(): unable to commit/rebuild Sheep cases");
	} else {
		sheepEngine->addSheepReference((uint16)_sheepContext);
	}

	if (Gk3Engine::isDeveloperMode() && _sheepContext != kInvalidSheepHandle && sheepEngine->usesWaitFunctions((uint16)_sheepContext, true))
		freeCaseLogic();
}

bool FlagMgr::runCaseSheep(int noun, int verb, int caseId, bool *outFlag) {
	*outFlag = false;

	if (_sheepContext == kInvalidSheepHandle)
		return false;

	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
	Common::String functionName = makeCaseFunctionName(caseId);
	int function = sheepEngine->startFunction(_sheepContext, functionName.c_str(), nullptr, nullptr);
	if (function == -1)
		return false;

	SObject *sheep = sheepEngine->getSheep((uint16)_sheepContext);
	SheepValue *variables = sheep->getVariables();

	variables[0].intValue = noun;
	variables[1].intValue = verb;
	variables[2].intValue = caseId;
	variables[3].intValue = 0;

	XSheepMachine *thread = sheepEngine->getThread((uint16)function);
	int result = thread->run();
	if (result == XSheepMachine::kResultDone) {
		if (variables[3].intValue)
			return true;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("FlagMgr::runCaseSheep(): invalid sheep execution for NVC '%s' '%s' '%s' - result == %d (must be kDone)", Gk3Engine::nounToString(noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseId), result);
		sheepEngine->killThread((uint16)function);
	}

	return false;
}

bool FlagMgr::nounHasActiveTopicAction(int noun) {
	NounObject *object = g_engine->getApp()->getActionMgr()->getTopNounList()->findNounById(noun);
	if (!object) {
		warning("FlagMgr::nounHasActiveTopicAction(): noun %d is not in the top noun list", noun);
		return false;
	}

	return object->hasActiveTopicAction();
}

bool FlagMgr::evaluateCase(int noun, int verb, int caseId) {
	App *app = g_engine->getApp();

	if (VerbTable::isTopic(verb) && !VerbTable::isRecurringTopic(verb)) {
		if (app->getDialogueMgr()->hasLinePlayed(noun, verb, caseId, isEgoGabe()))
			return false;
	}

	bool outFlag;
	bool result = runCaseSheep(noun, verb, caseId, &outFlag);
	if (result || outFlag)
		return result;

	switch (caseId) {
	case 9:
		return getNVCount(noun, verb) == 0;
	case 50:
	case 57:
		return (uint8)(getNVCount(noun, verb) - 1) == 0;
	case 58:
		return getNVCount(noun, verb) == 2;
	case 83:
		return true;
	case 227:
		return app->getLayerMgr()->isTop(1) || app->getLayerMgr()->isTop(10);
	case 281:
		return nounHasActiveTopicAction(noun) && !getTopicCount(noun, 252);
	case 282:
		return nounHasActiveTopicAction(noun);
	case 283:
		return nounHasActiveTopicAction(noun) && getTopicCount(noun, 252);
	case 519:
		return isEgoGabe();
	case 616:
		return app->getStageMgr()->getEgo() == 529;
	case 687:
		return app->getLayerMgr()->isTop(1) || app->getLayerMgr()->isTop(10) || app->getLayerMgr()->isTop(8);
	case 991:
		return app->getLayerMgr()->isTop(8);
	case 998:
		return !nounHasActiveTopicAction(noun);
	case 1219:
		return getNVCount(noun, verb) != 0;
	case 1484:
	case 1487:
		return true;
	default:
		return result;
	}
}

bool FlagMgr::canAdvanceTimeblock(int *location, int unusedLocation, int timeblock, bool commit) {
	if (commit && _advancedTo > timeblock)
		return false;

	bool success = false;

	switch (timeblock) {
	case 0:
		success = true;
		break;
	case 1:
		if (*location != 28 || !getNounVerbCount(276, 174) || !getNounVerbCount(1024, 118) || !getNounVerbCount(978, 187))
			break;

		if (!getNounVerbCount(920, 180) && !getNounVerbCount(881, 180) && !getNounVerbCount(880, 180))
			break;

		if (getTopicCount(179, 225) <= 1 || !getTopicCount(519, 250) || !getTopicCount(655, 252))
			break;

		success = getTopicCount(403, 252) != 0;
		break;
	case 2:
		if (*location != 28 || !getTopicCount(2, 285) || !getTopicCount(796, 240) || !getTopicCount(796, 280))
			break;

		if (getNounVerbCount(978, 187) > 1)
			success = true;
		else
			success = isFlagSet(64);

		break;
	case 3:
		if (*location != 47)
			break;

		if (((!getTopicCount(760, 289) && !getNounVerbCount(75, 308)) || !getNounVerbCount(1174, 335)) && !getTopicCount(666, 285))
			break;

		if (getNounVerbCount(1306, 71) <= 1)
			break;

		success = getNounVerbCount(179, 71) > 1;
		break;
	case 4:
		if (*location != 48)
			break;

		if (!getTopicCount(760, 289) && !getNounVerbCount(75, 308))
			break;

		if (!getNounVerbCount(1174, 335) || !getTopicCount(666, 285) || !getTopicCount(1306, 252))
			break;

		success = getNounVerbCount(1275, 6) != 0;
		break;
	case 5:
		if (*location != 30 || _globalIntVars[12] != 6)
			break;

		success = getTopicCount(538, 211) != 0;
		break;
	case 6:
		if (*location != 30 || getTopicCount(179, 255) != 1)
			break;

		success = getTopicCount(796, 291) == 1;
		break;
	case 7:
		if (*location != 33 || getNounVerbCount(909, 170) <= 1 || !getNounVerbCount(559, 164) || !getNounVerbCount(732, 187))
			break;

		if (getNounVerbCount(757, 170) <= 1 || !getNounVerbCount(735, 71))
			break;

		*location = 14;
		success = true;
		break;
	case 8:
		if (*location != 30)
			break;

		success = getNounVerbCount(866, 303) != 0;
		break;
	case 9:
		if (*location != 30 || _globalIntVars[5] != 7)
			break;

		success = getNounVerbCount(416, 71) != 0;
		break;
	case 10:
		success = *location == 31 && _globalIntVars[8] >= 6;
		break;
	case 11:
		if (*location != 30)
			break;

		success = egoHasItem(8);
		break;
	case 12:
		if (*location != 31)
			break;

		success = isFlagSet(28);
		break;
	case 13:
		if (*location != 30 || !getTopicCount(529, 300) || !getTopicCount(529, 295) || !getTopicCount(529, 286))
			break;

		if (!getTopicCount(529, 250) || !getTopicCount(529, 260))
			break;

		success = getTopicCount(529, 269) != 0;
		break;
	case 14:
		if (*location != 27)
			break;

		success = getNounVerbCount(1277, 6) == 2;
		break;
	case 15:
		if (*location != 30)
			break;

		success = getNounVerbCount(218, 108) != 0;
		break;
	case 16:
		success = *location == 30 && _egoLocationCounts[26][16] > 0;
		break;
	default:
		return false;
	}

	if (success && commit)
		_advancedTo = timeblock + 1;

	return success;
}

} // End of namespace Gk3
