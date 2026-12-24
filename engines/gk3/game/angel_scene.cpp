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

#include "common/str.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/game/camera.h"
#include "gk3/game/conversation.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/puzzle_scenes.h"
#include "gk3/game/scene.h"
#include "gk3/game/stage.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

AngelScene::AngelScene() : Scene(), GNotifyTarget(), _tempTimer(nullptr), _angelLineFlags(0), _lastAngelNum(0), _spokeMessLine(false), _veryFirstTime(false), _hasBeenCompleted(false) {
	ClassInfo::registerObject("AngelScene", this);
}

AngelScene::AngelScene(int dynamicCtor) : Scene(dynamicCtor), GNotifyTarget(dynamicCtor), _tempTimer(nullptr), _angelLineFlags(0), _lastAngelNum(0), _spokeMessLine(false), _veryFirstTime(false), _hasBeenCompleted(false) {
	ClassInfo::registerObject("AngelScene", this);
}

AngelScene::~AngelScene() {
	ClassInfo::unregisterObject("AngelScene", this);
}

void *AngelScene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "AngelScene", kInstanceKindHeap);
}

void AngelScene::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *AngelScene::initClassInfo() {
	static const char *const parents[] = {"Scene", "GNotifyTarget"};

	return new ClassInfo("AngelScene", 4, 372, 500, reinterpret_cast<CreateInstanceFunction>(&AngelScene::createInstance), reinterpret_cast<PersistCallbackFunction>(&AngelScene::serializeFieldsCallback), nullptr, 2, parents);
}

AngelScene *AngelScene::createInstance() {
	return new AngelScene(0);
}

void AngelScene::serializeFieldsCallback(AngelScene *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AngelScene::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;

	_externalNotify.persistWithoutAutoSend(persist, "mExternalNotify");
	persist->persistInstanceReference("pTempTimer", (void **)&_tempTimer, ClassInfo::findByName("Timer"));
	Persist::persistValue(persist, "angelLineFlags", &_angelLineFlags, &defaultZeroInt);
	Persist::persistValue(persist, "lastAngelNum", &_lastAngelNum, &defaultZeroInt);
	Persist::persistBool(persist, "spokeMessLine", &_spokeMessLine, &defaultFalse);
	Persist::persistBool(persist, "mVeryFirstTime", &_veryFirstTime, &defaultFalse);
	Persist::persistBool(persist, "mHasBeenCompleted", &_hasBeenCompleted, &defaultFalse);
}

void AngelScene::setupCamera() {
	g_engine->getApp()->getCamera()->setFov(getSceneData()->getDefaultFov());
}

void AngelScene::init() {
	_lastAngelNum = 0;
	_angelLineFlags = 0;
	_spokeMessLine = false;
	_veryFirstTime = true;
	_hasBeenCompleted = false;
	_tempTimer = new Timer();
	_tempTimer->setParentToDefaultTimeSource();
}

void AngelScene::shutdown() {
	delete _tempTimer;
	_tempTimer = nullptr;
}

bool AngelScene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	return false;
}

bool AngelScene::onModelHover(const Point *point, const Common::String *modelName) {
	return false;
}

void AngelScene::onNotifyTarget(int code) {
	if (code < 2)
		hideAllLasers();

	if (Notify::isValid(&_externalNotify))
		g_engine->postNotify(&_externalNotify);
}

void AngelScene::callSceneFunction(Notify *notify, const char *name) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();

	if (notify) {
		_externalNotify.setTarget(notify->getTarget());
		_externalNotify.setCode(notify->getCode());
	}

	int noun = 0;
	int verb = 0;
	int traceCount = 0;

	Gk3Engine::stringToNoun("FOUR_ANGELS", &noun);
	Gk3Engine::stringToVerb("TRACE", &verb);

	if (noun && verb)
		traceCount = flagMgr->getNounVerbCount(noun, verb);

	if (notify && (_angelLineFlags == 344 || traceCount)) {
		if (Notify::isValid(notify))
			g_engine->postNotify(notify);

		return;
	}

	if (scumm_strnicmp(name, "Angel", 5) != 0) {
		if (scumm_strnicmp(name, "Erase", 5) != 0) {
			Scene::callSceneFunction(notify, name);

			if (notify && Notify::isValid(notify))
				g_engine->postNotify(notify);

			return;
		}

		hideAllLasers();

		if (notify && Notify::isValid(notify))
			g_engine->postNotify(notify);

		return;
	}

	int angelNum = (int8)name[5] - '0';

	if (_lastAngelNum == 0) {
		int eraseNoun = 0;
		int eraseVerb = 0;

		Gk3Engine::stringToNoun("FOUR_ANGELS", &eraseNoun);
		Gk3Engine::stringToVerb("ERASE", &eraseVerb);

		if (eraseNoun && eraseVerb)
			flagMgr->setNounVerbCount(eraseNoun, eraseVerb, 1);

		Common::String dotName = Common::String::format("chu_laserdot0%d", angelNum);

		g_engine->setModelVisible(g_engine->findOrCreateModelHandle(dotName.c_str(), -1, 0), true);

		bool veryFirstTime = _veryFirstTime;

		_lastAngelNum = angelNum;

		if (veryFirstTime) {
			Notify dialogueNotify(getHandle(), 2);

			if (g_engine->getApp()->getStageMgr()->getEgo() == 529) {
				g_engine->getApp()->getDialogueMgr()->playDialogue("18P1F0M021", &dialogueNotify, 1, true);
			} else if (Notify::isValid(&_externalNotify)) {
				g_engine->postNotify(&_externalNotify);
			}

			_veryFirstTime = false;
			return;
		}

		if (notify && Notify::isValid(notify))
			g_engine->postNotify(notify);

		return;
	}

	Common::String previousDotName = Common::String::format("chu_laserdot0%d", _lastAngelNum);

	g_engine->setModelVisible(g_engine->findOrCreateModelHandle(previousDotName.c_str(), -1, 0), false);

	Common::String dotName = Common::String::format("chu_laserdot0%d", angelNum);

	g_engine->setModelVisible(g_engine->findOrCreateModelHandle(dotName.c_str(), -1, 0), true);

	int lastAngelNum = _lastAngelNum;

	if (lastAngelNum != angelNum) {
		int sum = angelNum + lastAngelNum;

		if (sum == 5 && ABS(lastAngelNum - angelNum) == 1)
			sum = 2;

		int line = 0;

		switch (sum) {
		case 2:
			line = 3;
			break;
		case 3:
			line = 2;
			break;
		case 4:
			line = 5;
			break;
		case 5:
			line = 1;
			break;
		case 6:
			line = 6;
			break;
		case 7:
			line = 4;
			break;
		default:
			break;
		}

		Common::String lineName = Common::String::format("chu_laser0%d", line);

		g_engine->setModelVisible(g_engine->findOrCreateModelHandle(lineName.c_str(), -1, 0), true);
		_angelLineFlags |= 2 << sum;
		checkAngelProgress(angelNum);
	}

	if (notify && _lastAngelNum == angelNum && Notify::isValid(notify))
		g_engine->postNotify(notify);
}

void AngelScene::checkAngelProgress(int angelNum) {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	bool egoIsGabriel = g_engine->getApp()->getStageMgr()->getEgo() == 507;

	if (_angelLineFlags == 344) {
		_tempTimer->setPeriod(5000);
		_tempTimer->getNotify()->setTarget(getHandle());
		_tempTimer->getNotify()->setCode(1);
		_tempTimer->start();

		if (!_hasBeenCompleted) {
			_hasBeenCompleted = true;

			Notify emptyNotify;

			g_engine->getApp()->getDialogueMgr()->playDialogue(egoIsGabriel ? "18L9M0MZ81" : "18P9M0MCE1", &emptyNotify, 1, true);

			int noun = 0;
			int verb = 0;

			Gk3Engine::stringToNoun("FOUR_ANGELS", &noun);
			Gk3Engine::stringToVerb("TRACE", &verb);

			if (noun && verb)
				flagMgr->incNounVerbCount(noun, verb);
		}
	} else if (_angelLineFlags == 504) {
		if (!_spokeMessLine) {
			Notify messNotify(getHandle(), 1);

			g_engine->getApp()->getDialogueMgr()->playDialogue(egoIsGabriel ? "18L9M0MZ82" : "18P9M0MTB1", &messNotify, 1, true);
		}
	} else {
		_lastAngelNum = angelNum;

		if (Notify::isValid(&_externalNotify))
			g_engine->postNotify(&_externalNotify);
	}
}

void AngelScene::hideAllLasers() {
	for (int i = 1; i < 5; i++) {
		Common::String dotName = Common::String::format("chu_laserdot0%d", i);

		g_engine->setModelVisible(g_engine->findOrCreateModelHandle(dotName.c_str(), -1, 0), false);
	}

	for (int i = 1; i < 7; i++) {
		Common::String lineName = Common::String::format("chu_laser0%d", i);

		g_engine->setModelVisible(g_engine->findOrCreateModelHandle(lineName.c_str(), -1, 0), false);
	}

	int noun = 0;
	int verb = 0;

	Gk3Engine::stringToNoun("FOUR_ANGELS", &noun);
	Gk3Engine::stringToVerb("ERASE", &verb);

	if (noun && verb)
		g_engine->getApp()->getFlagMgr()->setNounVerbCount(noun, verb, 0);

	_angelLineFlags = 0;
	_lastAngelNum = 0;
}

} // End of namespace Gk3
