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
#include "gk3/base/generic_timer.h"
#include "gk3/base/notify.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/verb_table.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_code_cursor.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const char *const kBackgroundThreadNameSuffix = "_Background$";

int Generics::playSheep(const char *sheepFileName, const char *functionName) {
	return !g_engine->getApp()->getActionMgr()->playSheepFunction(sheepFileName, functionName, false, nullptr);
}

int Generics::call(int preload, const Notify *wait, SheepCodeCursor *thread, const char *functionName) {
	return callSheep(preload, wait, thread->getSheep()->getData()->getName().c_str(), functionName, nullptr);
}

int Generics::callDefaultSheep(int preload, const Notify *wait, const char *sheepFileName) {
	return callSheep(preload, wait, sheepFileName, nullptr, nullptr);
}

int Generics::callGlobal(int preload, const Notify *wait, SheepCodeCursor *thread, const char *functionName) {
	return callGlobalSheep(preload, wait, thread->getSheep()->getData()->getName().c_str(), functionName);
}

int Generics::callGlobalSheep(int preload, const Notify *wait, const char *sheepFileName, const char *functionName) {
	return callSheep(preload, wait, sheepFileName, functionName, Gk3Engine::getInterfaceMgr()->getPausingGlobalLayer());
}

int Generics::callIndexedSheep(int preload, const Notify *wait, const char *sheepFileName, int sheepIndex, const char *functionName) {
	Common::String indexedName = Common::String::format("%s%d", sheepFileName, sheepIndex);
	return callSheep(preload, wait, indexedName.c_str(), functionName, nullptr);
}

int Generics::callSheep(int preload, const Notify *wait, const char *sheepFileName, const char *functionName, ParentControl *attachTarget) {
	int result = 1;
	int sheep = Gk3Engine::loadSheepFile(sheepFileName);
	if (sheep == kInvalidSheepHandle)
		return result;

	Common::String function;
	const char *name = functionName;

	if (functionName && *functionName) {
		function = functionName;
		if (function.lastChar() != '$')
			function += '$';

		name = function.c_str();
	}

	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
	bool started;

	if (preload)
		started = sheepEngine->preloadFunction(sheep, name);
	else
		started = sheepEngine->runFunction(sheep, name, wait, attachTarget) != kInvalidSheepHandle;

	if (started) {
		result = 0;
	} else if (Gk3Engine::isDeveloperMode()) {
		if (function.empty()) {
			if (name)
				function = name;
			else
				function = "<default>";
		}

		if (!sheepEngine->hasFunction(sheep, name))
			warning("There is no sheep function '%s' in file '%s.shp'", function.c_str(), sheepFileName);
		else
			warning("Unable to execute sheep function '%s' in file '%s.shp' because there were one or more errors given by the sheep engine while attempting to run it", function.c_str(), sheepFileName);
	}

	return result;
}

int Generics::compileSheep(const char *sheepFileName) {
	return Gk3Engine::loadSheepFile(sheepFileName) == kInvalidSheepHandle;
}

int Generics::execCommand(int preload, const Notify *wait, const char *sheepCommand) {
	int result = 2;

	if (*sheepCommand) {
		SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
		bool ran;

		if (preload)
			ran = sheepEngine->runCommandOnce("Generics::ExecCommand", sheepCommand);
		else
			ran = sheepEngine->runCommand("Generics::ExecCommand", sheepCommand, wait, nullptr);

		if (ran)
			return 0;
	}

	return result;
}

int Generics::setSheepCachingEnabled(int enabled) {
	g_engine->getApp()->getSheepEngine()->setCachingEnabled(enabled != 0);
	return 0;
}

int Generics::nukeAllSheep() {
	g_engine->getApp()->getSheepEngine()->unloadAllSheep();

	if (Gk3Engine::isDeveloperMode())
		warning("all sheep nuked!");

	if (Gk3Engine::hasFlagMgr()) {
		if (Gk3Engine::isDeveloperMode())
			warning("rebuilding case evaluation logic...");

		g_engine->getApp()->getFlagMgr()->compileCaseLogic();
	}

	return 0;
}

int Generics::nukeSheep(const char *sheepName) {
	int result = 1;
	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
	int sheep = sheepEngine->findSheepByName(sheepName);
	if (sheep == kInvalidSheepHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: sheep file '%s.shp' not currently loaded", sheepName);
	} else {
		sheepEngine->forceUnloadSheep(sheep);
		result = 0;

		if (Gk3Engine::isDeveloperMode())
			warning("sheep file '%s.shp' nuked!", sheepName);
	}

	return result;
}

int Generics::addCaseLogic(const char *caseName, const char *logic) {
	int caseId = Gk3Engine::getCaseByName(caseName);
	if (caseId) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
		if (flagMgr->getSheepContext() != kInvalidSheepHandle) {
			if (Gk3Engine::isDeveloperMode())
				warning("Forcing a reset of the case logic...next time call ResetCases() first");

			flagMgr->freeCaseLogic();
		}

		if (flagMgr->addCaseLogic(caseId, logic))
			return 0;

		if (Gk3Engine::isDeveloperMode())
			warning("Unable to use case '%s' {%s} - there was an error when attempting to check its syntax", Gk3Engine::getCaseName(caseId), logic);
	}

	return 1;
}

int Generics::changeScore(const char *scoreValue) {
	g_engine->getApp()->getScoreMgr()->increaseScore(scoreValue);
	return 0;
}

int Generics::checkCase(int *out, const char *noun, const char *verb, const char *caseName) {
	int result = 1;
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		int verbId = Gk3Engine::getVerbByName(verb);
		if (verbId) {
			int caseId = Gk3Engine::getCaseByName(caseName);
			if (caseId) {
				result = 0;
				*out = g_engine->getApp()->getFlagMgr()->evaluateCase(nounId, verbId, caseId);
			}
		}
	}

	return result;
}

int Generics::clearFlag(const char *flagName) {
	int flag = Gk3Engine::getFlagByName(flagName);
	if (flag != -1) {
		g_engine->getApp()->getFlagMgr()->setFlagFalse(flag);
		return 0;
	}

	return 1;
}

int Generics::commitCaseLogic() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	if (flagMgr->getSheepContext() == kInvalidSheepHandle) {
		flagMgr->freeCaseLogic();
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: case logic is already committed. Ignoring request");

	return 1;
}

int Generics::getChatCount(int *out, const char *noun) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		*out = g_engine->getApp()->getFlagMgr()->getChatCount(nounId);
		return 0;
	}

	return 1;
}

int Generics::getChatCountInt(int *out, int nounEnum) {
	*out = 0;

	if (Gk3Engine::isValidNoun(nounEnum)) {
		*out = g_engine->getApp()->getFlagMgr()->getChatCount(nounEnum);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: '%d' is not a valid noun", nounEnum);

	return 1;
}

int Generics::getFlag(int *out, const char *flagName) {
	*out = 0;

	int flag = Gk3Engine::getFlagByName(flagName);
	if (flag != -1) {
		if (g_engine->getApp()->getFlagMgr()->isFlagSet(flag))
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::getFlagInt(int *out, int flagEnum) {
	*out = 0;

	if (Gk3Engine::isValidFlag(flagEnum)) {
		if (g_engine->getApp()->getFlagMgr()->isFlagSet(flagEnum))
			*out = 1;

		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Error: '%d' is not a valid game flag", flagEnum);

	return 1;
}

int Generics::getGameVariableInt(int *out, const char *varName) {
	*out = 0;

	int var = Gk3Engine::getGameVariableByName(varName);
	if (var == -1)
		return 1;

	*out = g_engine->getApp()->getFlagMgr()->getGlobalIntVar(var);
	return 0;
}

int Generics::getNounVerbCount(int *out, const char *noun, const char *verb) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		*out = g_engine->getApp()->getFlagMgr()->getNounVerbCount(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::getNounVerbCountInt(int *out, int nounEnum, int verbEnum) {
	*out = 0;

	if (Gk3Engine::isValidNoun(nounEnum)) {
		if (VerbTable::isValid(verbEnum)) {
			if (!VerbTable::isTopic(verbEnum))
				*out = g_engine->getApp()->getFlagMgr()->getNounVerbCount(nounEnum, verbEnum);

			return 0;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Error: '%d' is not a valid non-topic verb", verbEnum);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: '%d' is not a valid noun", nounEnum);
	}

	return 1;
}

int Generics::getTopicCount(int *out, const char *noun, const char *verb) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getTopicVerbByName(verb);
	if (nounId && verbId) {
		*out = g_engine->getApp()->getFlagMgr()->getTopicCount(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::getTopicCountInt(int *out, int nounEnum, int verbEnum) {
	*out = 0;

	if (Gk3Engine::isValidNoun(nounEnum)) {
		if (VerbTable::isValid(verbEnum)) {
			if (VerbTable::isTopic(verbEnum))
				*out = g_engine->getApp()->getFlagMgr()->getTopicCount(nounEnum, verbEnum);

			return 0;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Error: '%d' is not a valid topic verb", verbEnum);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Error: '%d' is not a valid noun", nounEnum);
	}

	return 1;
}

int Generics::hasTopicsLeft(int *out, const char *noun) {
	*out = 0;

	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		if (Gk3Engine::nounHasTopicsLeft(nounId))
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::incGameVariableInt(const char *varName) {
	int var = Gk3Engine::getGameVariableByName(varName);
	if (var != -1) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

		flagMgr->setGlobalIntVar(var, flagMgr->getGlobalIntVar(var) + 1);
		return 0;
	}

	return 1;
}

int Generics::incNounVerbCount(const char *noun, const char *verb) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		g_engine->getApp()->getFlagMgr()->incNounVerbCount(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::increaseScore(int value) {
	if (Gk3Engine::isDeveloperMode())
		warning("Error: IncreaseScore(int value) is nolonger supported");

	return 1;
}

int Generics::getScore(int *out) {
	*out = g_engine->getApp()->getScoreMgr()->getGameScore();
	return 0;
}

int Generics::isCurrentLocation(int *out, const char *location) {
	*out = 0;

	int locationId = Gk3Engine::getLocationByName(location, true);
	if (locationId) {
		if (locationId == g_engine->getApp()->getStageMgr()->getCurrentLocation())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::isCurrentTime(int *out, const char *gameTime) {
	*out = 0;

	int timeblock = Gk3Engine::getTimeblockByName(gameTime);
	if (timeblock) {
		if (timeblock == g_engine->getApp()->getStageMgr()->getCurrentTime())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::resetCaseLogic() {
	g_engine->getApp()->getFlagMgr()->freeCaseLogic();
	return 0;
}

int Generics::resetGameData() {
	App *app = g_engine->getApp();

	app->getFlagMgr()->reset();
	app->getDialogueMgr()->clearLinesPlayed();
	app->getScoreMgr()->reset(false);
	return 0;
}

int Generics::setChatCount(const char *noun, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	if (nounId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid topic count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setChatCount(nounId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::setFlag(const char *flagName) {
	int flag = Gk3Engine::getFlagByName(flagName);
	if (flag != -1) {
		g_engine->getApp()->getFlagMgr()->setFlagTrue(flag);
		return 0;
	}

	return 1;
}

int Generics::setGameTimer(const char *noun, const char *verb, int milliseconds) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		if (milliseconds < 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: timer period must be >= 0. %d millisecond timer request ignored", milliseconds);
		} else {
			g_engine->getApp()->getStageMgr()->startTimer(nounId, verbId, milliseconds);
			return 0;
		}
	}

	return 1;
}

int Generics::setGameVariableInt(const char *varName, int value) {
	int var = Gk3Engine::getGameVariableByName(varName);
	if (var == -1)
		return 1;

	g_engine->getApp()->getFlagMgr()->setGlobalIntVar(var, value);
	return 0;
}

int Generics::setNounVerbCount(const char *noun, const char *verb, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid noun-verb count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setNounVerbCount(nounId, verbId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::setTopicCount(const char *noun, const char *verb, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getTopicVerbByName(verb);
	if (nounId && verbId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid topic count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setTopicCount(nounId, verbId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::incNounVerbCountBoth(const char *noun, const char *verb) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		g_engine->getApp()->getFlagMgr()->incNounVerbCountBoth(nounId, verbId);
		return 0;
	}

	return 1;
}

int Generics::setNounVerbCountBoth(const char *noun, const char *verb, uint32 count) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getNonTopicVerbByName(verb);
	if (nounId && verbId) {
		if (count >= 0x100) {
			if (Gk3Engine::isDeveloperMode())
				warning("Error: invalid noun-verb count of '%d' (must be >= 0 and <= 255)", (int)count);
		} else {
			g_engine->getApp()->getFlagMgr()->setNounVerbCountBoth(nounId, verbId, count);
			return 0;
		}
	}

	return 1;
}

int Generics::triggerNounVerb(const char *noun, const char *verb) {
	int nounId = Gk3Engine::getNounByName(noun);
	int verbId = Gk3Engine::getVerbByName(verb);
	if (nounId && verbId) {
		if (g_engine->getApp()->getActionMgr()->playAction(nounId, verbId, nullptr, false, false))
			return 0;

		if (Gk3Engine::isDeveloperMode())
			warning("Error: unable to trigger noun-verb combination %s:%s", noun, verb);
	}

	return 1;
}

int Generics::wasLastLocation(int *out, const char *location) {
	*out = 0;

	int locationId = Gk3Engine::getLocationByName(location, true);
	if (locationId) {
		if (locationId == g_engine->getApp()->getStageMgr()->getLastLocation())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::wasLastTime(int *out, const char *gameTime) {
	*out = 0;

	int timeblock = Gk3Engine::getTimeblockByName(gameTime);
	if (timeblock) {
		if (timeblock == g_engine->getApp()->getStageMgr()->getLastTime())
			*out = 1;

		return 0;
	}

	return 1;
}

int Generics::drawFilledRect(int left, int top, int right, int bottom, uint8 red, uint8 green, uint8 blue) {
	Rect rect(left, top, right, bottom);
	uint32 color = red | (green << 8) | (blue << 16);

	g_engine->fillRects(color, &rect, 1);
	return 0;
}

int Generics::getRandomFloat(float *out, float lower, float upper) {
	*out = 0.0f;

	if (lower > upper) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: lower '%.2f' must be <= than upper '%.2f'", lower, upper);

		return 1;
	}

	*out = (float)((double)g_engine->getRandomValue() * 0.000030518509 * (upper - lower) + lower);
	return 0;
}

int Generics::getRandomInt(int *out, int lower, int upper) {
	*out = 0;

	if (lower > upper) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: lower '%d' must be <= than upper '%d'", lower, upper);

		return 1;
	}

	*out = lower + (int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)(upper - lower + 1));
	return 0;
}

int Generics::setTimerMs(const Notify *wait, SheepCodeCursor *thread, int milliseconds) {
	if (!wait) {
		if (Gk3Engine::isDeveloperMode()) {
			warning("Error: no point setting a timer if you don't wait for it to finish. %d millisecond timer request ignored", milliseconds);

			if (milliseconds < 0)
				warning("Error: timer period must be >= 0. %d millisecond timer request ignored", milliseconds);
		}

		return 1;
	}

	if (milliseconds < 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: timer period must be >= 0. %d millisecond timer request ignored", milliseconds);

		return 1;
	}

	GenericTimer *timer = nullptr;
	int32 count = _timers.getCount();
	for (int32 i = 0; i < count; i++) {
		GenericTimer *candidate = static_cast<GenericTimer *>(*_timers.elementAt(i));
		if (!candidate->isRunning()) {
			timer = candidate;
			break;
		}
	}

	if (!timer) {
		timer = new GenericTimer(false);
		timer->setAutoRestart(false);
		_timers.add(timer);
	}

	timer->setFromBackgroundSheep(thread->getSheep()->getData()->getName().contains(kBackgroundThreadNameSuffix));
	timer->setPeriod(milliseconds);
	timer->getNotify()->setTarget(wait->getTarget());
	timer->getNotify()->setCode(wait->getCode());
	timer->setParentToDefaultTimeSource();
	timer->start();
	return 0;
}

int Generics::setTimerSeconds(const Notify *wait, SheepCodeCursor *thread, float seconds) {
	return setTimerMs(wait, thread, (int32)(int64)((double)seconds * 1000.0));
}

void Generics::updateTimers(int gameTime) {
	int32 count = _timers.getCount();
	for (int32 i = 0; i < count; i++)
		static_cast<GenericTimer *>(*_timers.elementAt(i))->setNextUpdateIfFromBackgroundSheep(gameTime);
}

} // End of namespace Gk3
