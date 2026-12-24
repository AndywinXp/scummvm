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
#include "gk3/base/notify_targets.h"
#include "gk3/config/config.h"
#include "gk3/game/score_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"

namespace Gk3 {

ScoreMgr::ScoreMgr() : _maxGameScore(0), _gameScore(0) {
	ClassInfo::registerObject("ScoreMgr", this);
	resizeScoreFlags();
	reset(false);
}

ScoreMgr::ScoreMgr(int dynamicCtor) : _maxGameScore(0), _gameScore(0) {
	ClassInfo::registerObject("ScoreMgr", this);
	resizeScoreFlags();
}

ScoreMgr::~ScoreMgr() {
	ClassInfo::unregisterObject("ScoreMgr", this);
}

ClassInfo *ScoreMgr::initClassInfo() {
	return new ClassInfo("ScoreMgr", 2, 24, 200, reinterpret_cast<CreateInstanceFunction>(&ScoreMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&ScoreMgr::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ScoreMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ScoreMgr", kInstanceKindHeap);
}

void ScoreMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ScoreMgr *ScoreMgr::createInstance() {
	return new ScoreMgr(0);
}

void ScoreMgr::serializeFieldsCallback(ScoreMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ScoreMgr::resizeScoreFlags() {
	_scoreFlags.resize(kScoreFlagCount);
}

void ScoreMgr::reset(bool keepMaxScore) {
	for (int i = 0; i < kScoreFlagCount; i++)
		_scoreFlags[i] = 0;

	if (!keepMaxScore) {
		StaticConfig *config = g_engine->getApp()->getStaticConfig();

		config->setSection("Logic");
		_maxGameScore = config->getInt("Max Score", 0);
	}

	_gameScore = 0;
}

bool ScoreMgr::isExclusiveScoreAwarded(int index) {
	int partner;

	switch (index) {
	case 105:
		partner = 106;
		break;
	case 106:
		partner = 105;
		break;
	case 112:
		partner = 113;
		break;
	case 113:
		partner = 112;
		break;
	case 127:
		partner = 181;
		break;
	case 181:
		partner = 127;
		break;
	case 162:
		partner = 163;
		break;
	case 163:
		partner = 162;
		break;
	case 289:
		partner = 294;
		break;
	case 294:
		partner = 289;
		break;
	case 346:
		partner = 347;
		break;
	case 347:
		partner = 346;
		break;
	default:
		return false;
	}

	return _scoreFlags[partner] != 0;
}

void ScoreMgr::increaseScore(int index) {
	if (!Gk3Engine::isValidScoreIndex(index)) {
		warning("ScoreMgr::increaseScore(): score index %d out of range", index);
		return;
	}

	if (_scoreFlags[index] || isExclusiveScoreAwarded(index))
		return;

	_scoreFlags[index] = 1;
	_gameScore += Gk3Engine::getScorePoints(index);

	RCBarPopper *popper = RCBarPopper::getInstance();
	if (!popper) {
		warning("ScoreMgr::increaseScore(): there is no status bar to notify");
		return;
	}

	Notify notify(popper, -114);

	g_engine->postNotify(&notify);
}

void ScoreMgr::increaseScore(const char *name) {
	int index;
	if (Gk3Engine::lookupScoreName(name, &index))
		increaseScore(index);
	else if (Gk3Engine::isDeveloperMode())
		warning("ScoreMgr::increaseScore(): illegal score name (%s)", name);
}

bool ScoreMgr::getScoreFlag(int index) {
	return g_engine->getApp()->getScoreMgr()->_scoreFlags[index] != 0;
}

void ScoreMgr::setScoreFlag(int index, bool flag) {
	g_engine->getApp()->getScoreMgr()->_scoreFlags[index] = flag;
}

void ScoreMgr::persistFlagTable(Persist *persist, int minimum, int maximum, const char *name, const char *elementName, const char *valueName, bool (*getter)(int), void (*setter)(int, bool)) {
	const int defaultScore = 0;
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
			int score = i;

			persist->beginObject(Gk3Engine::toString(i - minimum).c_str());
			persist->persistScoreName(elementName, &score, &defaultScore);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();
		}
	} else {
		for (int j = 0; j < count; j++) {
			int score = maximum;
			bool value = false;

			persist->beginObject(Gk3Engine::toString(j).c_str());
			persist->persistScoreName(elementName, &score, &defaultScore);
			Persist::persistBool(persist, valueName, &value, &defaultFalse);
			persist->endObject();

			if (Gk3Engine::isValidScoreIndex(score))
				setter(score, value);
		}
	}
}

void ScoreMgr::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	if (!persist->isSaving())
		reset(true);

	Persist::persistValue(persist, "maxGameScore", &_maxGameScore, &defaultZero);
	Persist::persistValue(persist, "gameScore", &_gameScore, &defaultZero);
	persistFlagTable(persist, 0, 384, "setScores", "score", "set", getScoreFlag, setScoreFlag);
}

} // End of namespace Gk3
