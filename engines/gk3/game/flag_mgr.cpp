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
#include "gk3/game/flag_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer_mgr.h"

namespace Gk3 {

FlagMgr::FlagMgr() {
	initStorage();
	reset();
}

FlagMgr::FlagMgr(int dynamicCtor) {
	initStorage();
}

FlagMgr::~FlagMgr() {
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

} // End of namespace Gk3
