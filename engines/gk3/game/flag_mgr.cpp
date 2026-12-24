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
#include "gk3/dev/report_system.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/conversation.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/noun.h"
#include "gk3/game/stage.h"
#include "gk3/game/verb.h"
#include "gk3/interface/app.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layers.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/sheep/object.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

static const int kProductionLocationMax = 83;
static const int kDebugLocationMax = 84;
static const int kFirstShiftedLocation = 73;

FlagMgr::FlagMgr() {
	ClassInfo::registerObject("FlagMgr", this);
	initStorage();
	reset();
}

FlagMgr::FlagMgr(int dynamicCtor) {
	ClassInfo::registerObject("FlagMgr", this);
	initStorage();
}

FlagMgr::~FlagMgr() {
	ClassInfo::unregisterObject("FlagMgr", this);
}

ClassInfo *FlagMgr::initClassInfo() {
	return new ClassInfo("FlagMgr", 5, 7232, 201, reinterpret_cast<CreateInstanceFunction>(&FlagMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&FlagMgr::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *FlagMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "FlagMgr", kInstanceKindHeap);
}

void FlagMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

FlagMgr *FlagMgr::createInstance() {
	return new FlagMgr(0);
}

void FlagMgr::serializeFieldsCallback(FlagMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void FlagMgr::initStorage() {
	_sheepContext = kInvalidSheepHandle;
	_chatCounts.resize(kChatCountSize);
	_gabeItem = 0;
	_graceItem = 0;
	_advancedTo = 0;
}

bool FlagMgr::isEgoGabe() {
	int ego = g_engine->getApp()->getStageMgr()->getEgo();
	return ego == 507 || ego == 508;
}

void FlagMgr::setFlag(int flag, bool value) {
	if (flag < 0 || flag >= kFlagWordCount * 32) {
		warning("FlagMgr::setFlag(): flag %d out of range", flag);
		return;
	}

	if (value)
		_flags[flag / 32] |= 1u << (flag % 32);
	else
		_flags[flag / 32] &= ~(1u << (flag % 32));
}

bool FlagMgr::isFlagSet(int flag) const {
	if (flag < 0 || flag >= kFlagWordCount * 32) {
		warning("FlagMgr::isFlagSet(): flag %d out of range", flag);
		return false;
	}

	return ((1u << (flag % 32)) & _flags[flag / 32]) != 0;
}

void FlagMgr::setFlagTrue(int flag) {
	setFlag(flag, true);
}

void FlagMgr::setFlagFalse(int flag) {
	setFlag(flag, false);
}

uint8 FlagMgr::getNVCount(int noun, int verb) {
	if (verb == 344)
		return getChatCount(noun);

	return getNVMapCount(noun, verb);
}

void FlagMgr::incNVCount(int noun, int verb) {
	if (verb == 344)
		incChatCount(noun);
	else
		incNVMapCount(noun, verb);
}

uint8 FlagMgr::getNVMapCount(int noun, int verb) {
	NVMapKey key;

	key.egoIsGabe = isEgoGabe();
	key.noun = noun;
	key.verb = verb;

	Common::StableMap<NVMapKey, uint8>::iterator found = _nvMap.find(key);
	if (found == _nvMap.end())
		return 0;

	return found->second;
}

void FlagMgr::incNVMapCount(int noun, int verb) {
	NVMapKey key;

	key.egoIsGabe = isEgoGabe();
	key.noun = noun;
	key.verb = verb;

	Common::StableMap<NVMapKey, uint8>::iterator found = _nvMap.find(key);
	if (found == _nvMap.end())
		_nvMap[key] = 1;
	else
		found->second++;
}

void FlagMgr::setNVMapCount(int noun, int verb, uint8 value) {
	NVMapKey key;

	key.egoIsGabe = isEgoGabe();
	key.noun = noun;
	key.verb = verb;
	_nvMap[key] = value;
}

void FlagMgr::incNVMapCountBoth(int noun, int verb) {
	NVMapKey keyNotGabe;
	NVMapKey keyGabe;

	keyNotGabe.noun = noun;
	keyNotGabe.verb = verb;
	keyNotGabe.egoIsGabe = false;
	keyGabe.noun = noun;
	keyGabe.verb = verb;
	keyGabe.egoIsGabe = true;

	if (_nvMap.find(keyNotGabe) == _nvMap.end())
		_nvMap[keyNotGabe] = 1;
	else
		_nvMap[keyNotGabe]++;

	Common::StableMap<NVMapKey, uint8>::iterator found = _nvMap.find(keyGabe);
	if (found == _nvMap.end())
		_nvMap[keyGabe] = 1;
	else
		found->second++;
}

void FlagMgr::setNVMapCountBoth(int noun, int verb, uint8 value) {
	NVMapKey keyNotGabe;
	NVMapKey keyGabe;

	keyNotGabe.noun = noun;
	keyNotGabe.verb = verb;
	keyNotGabe.egoIsGabe = false;
	keyGabe.noun = noun;
	keyGabe.verb = verb;
	keyGabe.egoIsGabe = true;
	_nvMap[keyNotGabe] = value;
	_nvMap[keyGabe] = value;
}

uint8 FlagMgr::getTopicCount(int noun, int verb) {
	return getNVMapCount(noun, verb);
}

void FlagMgr::setTopicCount(int noun, int verb, uint8 value) {
	setNVMapCount(noun, verb, value);
}

uint8 FlagMgr::getNounVerbCount(int noun, int verb) {
	return getNVMapCount(noun, verb);
}

void FlagMgr::incNounVerbCount(int noun, int verb) {
	incNVMapCount(noun, verb);
}

void FlagMgr::setNounVerbCount(int noun, int verb, uint8 value) {
	setNVMapCount(noun, verb, value);
}

void FlagMgr::incNounVerbCountBoth(int noun, int verb) {
	incNVMapCountBoth(noun, verb);
}

void FlagMgr::setNounVerbCountBoth(int noun, int verb, uint8 value) {
	setNVMapCountBoth(noun, verb, value);
}

uint8 FlagMgr::getChatCount(int noun) {
	if (noun < 0 || noun >= kChatCountSize) {
		warning("FlagMgr::getChatCount(): noun %d out of range", noun);
		return 0;
	}

	return _chatCounts[noun];
}

void FlagMgr::incChatCount(int noun) {
	if (noun < 0 || noun >= kChatCountSize) {
		warning("FlagMgr::incChatCount(): noun %d out of range", noun);
		return;
	}

	if (_chatCounts[noun] != 0xFF)
		_chatCounts[noun]++;
}

void FlagMgr::setChatCount(int noun, uint8 value) {
	if (noun < 0 || noun >= kChatCountSize) {
		warning("FlagMgr::setChatCount(): noun %d out of range", noun);
		return;
	}

	_chatCounts[noun] = value;
}

void FlagMgr::reset() {
	for (uint32 i = 0; i < _chatCounts.size(); i++)
		_chatCounts[i] = 0;

	for (int i = 0; i < kFlagWordCount; i++)
		_flags[i] = 0;

	for (int i = 0; i < kActorCount; i++) {
		_actorLocations[i] = 0;
		_actorOnMap[i] = 0;
	}

	for (int i = 0; i < kLocationCount; i++) {
		for (int j = 0; j < kTimeblockCount; j++)
			_egoLocationCounts[i][j] = 0;

		_egoLocationVisited[i] = 0;
	}

	for (int i = 0; i < kIntVarCount; i++)
		_globalIntVars[i] = 0;

	_advancedTo = 0;
	_gabeItem = 0;
	_graceItem = 0;

	for (int i = 0; i < kInvItemCount; i++)
		_invStatus[i] = Gk3Engine::getInvItemInitialStatus(i);

	_nvMap.clear();
}

bool FlagMgr::egoHasItem(int item) {
	if (item < 0 || item >= kInvItemCount) {
		warning("FlagMgr::egoHasItem(): item %d out of range", item);
		return false;
	}

	int status = _invStatus[item];
	bool has;

	if (isEgoGabe())
		has = status == 3;
	else
		has = status == 2;

	return has || status == 4;
}

void FlagMgr::setInvStatus(int item, int status, bool refreshInventory) {
	if (item < 0 || item >= kInvItemCount) {
		warning("FlagMgr::setInvStatus(): item %d out of range", item);
		return;
	}

	_invStatus[item] = status;

	if (getEgoItem() == item && !egoHasItem(item))
		setEgoItem(0);

	if (g_engine->getApp()->getLayerMgr()->isTop(8) && refreshInventory)
		g_engine->getInventoryLayer()->rebuildPlates();
}

int FlagMgr::getEgoItem() {
	if (isEgoGabe())
		return _gabeItem;

	if (g_engine->getApp()->getStageMgr()->getEgo() == 529)
		return _graceItem;

	if (Gk3Engine::isDeveloperMode())
		warning("FlagMgr::getEgoItem(): ego is not Gabe or Grace");

	return 0;
}

void FlagMgr::setEgoItem(int item) {
	if (isEgoGabe()) {
		if (!egoHasItem(item) && Gk3Engine::isDeveloperMode())
			warning("FlagMgr::setEgoItem(): Gabe does not have %s", Gk3Engine::getInvItemName(item).c_str());

		_gabeItem = item;
	} else if (g_engine->getApp()->getStageMgr()->getEgo() == 529) {
		if (!egoHasItem(item) && Gk3Engine::isDeveloperMode())
			warning("FlagMgr::setEgoItem(): Grace does not have %s", Gk3Engine::getInvItemName(item).c_str());

		_graceItem = item;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("FlagMgr::setEgoItem(): ego is not Gabe or Grace");
	}

	if (g_engine->getApp()->getLayerMgr()->isTop(8))
		g_engine->getInventoryLayer()->selectActiveItemPlate();
}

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

	if (g_engine->isDemo() && timeblock != 0 && timeblock != 7 && timeblock != 8 && timeblock != 9)
		return false;

	switch (timeblock) {
	case 0:
		success = true;
		break;
	case 1:
		if (*location != 28|| !getNounVerbCount(276, 174) || !getNounVerbCount(1024, 118) || !getNounVerbCount(978, 187))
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

void FlagMgr::printCaseLogic(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	if (_sheepContext == kInvalidSheepHandle)
		scope.print("<no sheep code>\n");
	else
		scope.writeRaw(_sheepCode.c_str(), (int32)_sheepCode.size());
}

uint8 FlagMgr::getChatCountForPersist(int noun) {
	return g_engine->getApp()->getFlagMgr()->getChatCount(noun);
}

void FlagMgr::setChatCountForPersist(int noun, uint8 value) {
	g_engine->getApp()->getFlagMgr()->setChatCount(noun, value);
}

bool FlagMgr::getFlagForPersist(int flag) {
	return g_engine->getApp()->getFlagMgr()->isFlagSet(flag);
}

void FlagMgr::setFlagForPersist(int flag, bool value) {
	g_engine->getApp()->getFlagMgr()->setFlag(flag, value);
}

int FlagMgr::getActorLocationForPersist(int actor) {
	return g_engine->getApp()->getFlagMgr()->_actorLocations[actor];
}

void FlagMgr::setActorLocationForPersist(int actor, int location) {
	g_engine->getApp()->getFlagMgr()->_actorLocations[actor] = location;
}

uint8 FlagMgr::getActorOnMapForPersist(int actor) {
	return g_engine->getApp()->getFlagMgr()->_actorOnMap[actor];
}

void FlagMgr::setActorOnMapForPersist(int actor, uint8 onMap) {
	g_engine->getApp()->getFlagMgr()->_actorOnMap[actor] = onMap;
}

uint8 FlagMgr::getEgoLocationVisitedForPersist(int location) {
	return g_engine->getApp()->getFlagMgr()->_egoLocationVisited[location];
}

void FlagMgr::setEgoLocationVisitedForPersist(int location, uint8 visited) {
	g_engine->getApp()->getFlagMgr()->_egoLocationVisited[location] = visited;
}

int FlagMgr::getGlobalIntVarForPersist(int var) {
	return g_engine->getApp()->getFlagMgr()->_globalIntVars[var];
}

void FlagMgr::setGlobalIntVarForPersist(int var, int value) {
	if (var < 0 || var >= kIntVarCount) {
		warning("FlagMgr::setGlobalIntVarForPersist(): variable %d out of range", var);
		return;
	}

	g_engine->getApp()->getFlagMgr()->_globalIntVars[var] = value;
}

int FlagMgr::getInvStatusForPersist(int item) {
	return g_engine->getApp()->getFlagMgr()->_invStatus[item];
}

void FlagMgr::setInvStatusForPersist(int item, int status) {
	g_engine->getApp()->getFlagMgr()->setInvStatus(item, status, false);
}

int FlagMgr::persistedLocationToInternal(int location) {
	if (!Gk3Engine::isDeveloperMode() && location >= kFirstShiftedLocation)
		return location + 1;

	return location;
}

bool FlagMgr::persistChatArray(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, uint8 (*getter)(int), void (*setter)(int, uint8)) {
	const int defaultNoun = 0;
	const uint8 defaultByteZero = 0;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			uint8 value = getter(i);
			int noun = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistNounText(elementName, &noun, &defaultNoun);
			Persist::persistByte(persist, valueName, &value, &defaultByteZero);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int noun = maximum;
			uint8 value = 0;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistNounText(elementName, &noun, &defaultNoun);
			Persist::persistByte(persist, valueName, &value, &defaultByteZero);
			persist->endObject();

			if (Gk3Engine::isValidNoun(noun))
				setter(noun, value);
		}
	}

	return true;
}

bool FlagMgr::persistFlagArray(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, bool (*getter)(int), void (*setter)(int, bool)) {
	const int defaultFlag = -1;
	const bool defaultFalse = false;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			bool value = getter(i);
			int flag = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistFlagName(elementName, &flag, &defaultFlag);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int flag = maximum;
			bool value = false;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistFlagName(elementName, &flag, &defaultFlag);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();

			if (Gk3Engine::isValidFlag(flag))
				setter(flag, value);
		}
	}

	return true;
}

bool FlagMgr::persistActorLocations(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int (*getter)(int), void (*setter)(int, int)) {
	const int defaultActor = 0;
	const int defaultLocation = 0;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			int location = getter(i);
			int actor = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistActorText(elementName, &actor, &defaultActor);
			persist->persistLocationName(valueName, &location, &defaultLocation);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int actor = maximum;
			int location = 0;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistActorText(elementName, &actor, &defaultActor);
			persist->persistLocationName(valueName, &location, &defaultLocation);
			persist->endObject();

			if (Gk3Engine::isValidActorIndex(actor))
				setter(actor, location);
		}
	}

	return true;
}

bool FlagMgr::persistActorOnMap(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, uint8 (*getter)(int), void (*setter)(int, uint8)) {
	const int defaultActor = 0;
	const bool defaultFalse = false;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			bool value = getter(i) != 0;
			int actor = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistActorText(elementName, &actor, &defaultActor);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int actor = maximum;
			bool value = false;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistActorText(elementName, &actor, &defaultActor);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();

			if (Gk3Engine::isValidActorIndex(actor))
				setter(actor, value);
		}
	}

	return true;
}

bool FlagMgr::persistEgoLocationHistory(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, uint8 (*getter)(int), void (*setter)(int, uint8)) {
	const int defaultLocation = 0;
	const bool defaultFalse = false;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			int location = persistedLocationToInternal(i);
			bool value = getter(location) != 0;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistLocationName(elementName, &location, &defaultLocation);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int location = maximum;
			bool value = false;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistLocationName(elementName, &location, &defaultLocation);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();

			if (Gk3Engine::isValidLocation(location))
				setter(location, value);
		}
	}

	return true;
}

bool FlagMgr::persistGlobalIntVars(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int (*getter)(int), void (*setter)(int, int)) {
	const int defaultVar = -1;
	const int32 defaultZero = 0;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			int32 value = getter(i);
			int var = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistIntVariableText(elementName, &var, &defaultVar);
			Persist::persistValue(persist, valueName, &value, &defaultZero);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int var = maximum;
			int32 value = 0;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistIntVariableText(elementName, &var, &defaultVar);
			Persist::persistValue(persist, valueName, &value, &defaultZero);
			persist->endObject();

			if (Gk3Engine::isValidIntVar(var))
				setter(var, value);
		}
	}

	return true;
}

bool FlagMgr::persistInvStatus(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int (*getter)(int), void (*setter)(int, int)) {
	const int defaultItem = 0;
	const int defaultStatus = -1;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			int status = getter(i);
			int item = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistItemText(elementName, &item, &defaultItem);
			persist->persistInventoryStatusText(valueName, &status, &defaultStatus);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int item = maximum;
			int status = 0;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistItemText(elementName, &item, &defaultItem);
			persist->persistInventoryStatusText(valueName, &status, &defaultStatus);
			persist->endObject();

			if (Gk3Engine::isValidInvItem(item))
				setter(item, status);
		}
	}

	return true;
}

bool FlagMgr::persistEgoLocationCounts(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, int location) {
	const int defaultTimeblock = 0;
	const int32 defaultZero = 0;
	PersistScope scope(persist, name, kScopeMember);
	int32 count = maximum - minimum + 1;

	if (persist->isTextFormat())
		persist->persistTextValue("count", &count, &count);
	else
		persist->persistBinaryInt("count", &count, &count);

	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (persist->isSaving()) {
		for (int i = minimum; i <= maximum; i++) {
			int32 value = flagMgr->_egoLocationCounts[location][i];
			int timeblock = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistTimeBlockText(elementName, &timeblock, &defaultTimeblock);
			Persist::persistValue(persist, valueName, &value, &defaultZero);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int timeblock = minimum;
			int32 value = 0;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistTimeBlockText(elementName, &timeblock, &defaultTimeblock);
			Persist::persistValue(persist, valueName, &value, &defaultZero);
			persist->endObject();

			if (Gk3Engine::isValidTimeblock(timeblock))
				flagMgr->_egoLocationCounts[location][timeblock] = value;
		}
	}

	return true;
}

void FlagMgr::serializeFields(Persist *persist, int version) {
	const int defaultItemNone = 0;
	const int defaultTimeblock = 0;
	const Common::String defaultEmpty;

	if (!persist->isSaving())
		reset();

	persist->persistItemText("mGabeItem", &_gabeItem, &defaultItemNone);
	persist->persistItemText("mGraceItem", &_graceItem, &defaultItemNone);
	persist->persistNounVerbMap("mNVMap", &_nvMap, kScopeMember);

	bool compiledSheep = _sheepContext != kInvalidSheepHandle;

	if (!persist->isTextFormat())
		persist->persistBinaryBool("compiledSheep", &compiledSheep, &compiledSheep);
	else
		persist->persistBoolText("compiledSheep", &compiledSheep, &compiledSheep);

	persist->persistString("mSheepCode", &_sheepCode, true);

	if (!persist->isSaving() && compiledSheep)
		compileCaseLogic();

	int locationMax = Gk3Engine::isDeveloperMode() ? kDebugLocationMax : kProductionLocationMax;

	persistChatArray(persist, 1, 1362, "mChatArray", "noun", "count", getChatCountForPersist, setChatCountForPersist);
	persistFlagArray(persist, 0, 185, "miFlags", "flag", "set", getFlagForPersist, setFlagForPersist);
	persistActorLocations(persist, 1, 33, "mActorLocations", "actor", "location", getActorLocationForPersist, setActorLocationForPersist);
	persistActorOnMap(persist, 1, 33, "mActorOnMap", "actor", "onmap", getActorOnMapForPersist, setActorOnMapForPersist);
	persistEgoLocationHistory(persist, 1, locationMax, "mEgoLocationHistory", "location", "visited", getEgoLocationVisitedForPersist, setEgoLocationVisitedForPersist);
	persistGlobalIntVars(persist, 0, 46, "mGlobalIntVars", "intVariable", "value", getGlobalIntVarForPersist, setGlobalIntVarForPersist);
	persistInvStatus(persist, 1, 141, "mInvStatus", "inventory", "status", getInvStatusForPersist, setInvStatusForPersist);

	int32 locationCount = locationMax;
	Common::String locationCode;

	Persist::persistValue(persist, "locationCount", &locationCount);

	if (!persist->isSaving()) {
		for (int i = 0; i < locationCount; i++) {
			Common::String key = "location-" + Gk3Engine::toString(i);
			int location;

			Persist::persistString(persist, key.c_str(), &locationCode);
			if (Gk3Engine::parseLocationCode(locationCode.c_str(), &location)) {
				Common::String countsName = "mEgoLocationCount-" + locationCode;

				persistEgoLocationCounts(persist, 1, 17, countsName.c_str(), "timeblock", "count", location);
			}
		}

		if (!g_engine->isChineseBuild())
			setFlag(105, false);
	} else {
		int32 index = 0;

		for (int i = 1; i <= locationMax; i++) {
			int location = persistedLocationToInternal(i);

			locationCode = Gk3Engine::locationToCode(location);

			Common::String key = "location-" + Gk3Engine::toString(index);

			Persist::persistString(persist, key.c_str(), &locationCode, &defaultEmpty);

			Common::String countsName = "mEgoLocationCount-" + locationCode;

			persistEgoLocationCounts(persist, 1, 17, countsName.c_str(), "timeblock", "count", location);
			index++;
		}
	}

	persist->persistTimeBlockText("mAdvancedTo", &_advancedTo, &defaultTimeblock);
}

} // End of namespace Gk3
