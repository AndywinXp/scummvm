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
#include "gk3/base/notify.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_load.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/stage_timer.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const int kEgoGraceTimeblocks[7] = { 6, 8, 10, 12, 14, 16, 0 };

StageMgr::OwnedStage::~OwnedStage() {
	delete stage;
}

StageMgr::StageMgr() : GNotifyTarget() {
	resetState();
	loadStaticData();
}

StageMgr::StageMgr(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	_currentLocation = 0;
	_currentTime = 0;
	_lastLocation = 0;
	_lastTime = 0;
	_ego = 0;
	_initialized = false;
	_preventVerbCancel = false;
	_verbModal = false;
	_sceneDataMaxDepth = 0;
}

StageMgr::~StageMgr() {
	deleteAllStageTimers();

	for (uint32 i = 0; i < _sceneDataLoadTimes.size(); i++)
		delete _sceneDataLoadTimes[i];
}

StageMgr *StageMgr::createInstance() {
	return new StageMgr(0);
}

void StageMgr::serializeFieldsCallback(StageMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StageMgr::serializeFields(Persist *persist, int version) {
	const int defaultLocation = 0;
	const int defaultTimeblock = 0;
	const int defaultNoun = 0;
	const bool defaultFalse = false;
	const int32 defaultZero = 0;

	persist->persistInstanceReference("mStage", (void **)&_stage.stage, ClassInfo::findByName("Stage"));
	persist->persistLocationName("mCurrentLocation", &_currentLocation, &defaultLocation);
	persist->persistTimeBlockText("mCurrentTime", &_currentTime, &defaultTimeblock);
	persist->persistLocationName("mLastLocation", &_lastLocation, &defaultLocation);
	persist->persistTimeBlockText("mLastTime", &_lastTime, &defaultTimeblock);
	persist->persistNounText("mEgo", &_ego, &defaultNoun);
	Persist::persistBool(persist, "mInitialized", &_initialized);
	persistTimers(persist, "mTimers", kScopeMember);
	Persist::persistBool(persist, "mbPreventVerbCancel", &_preventVerbCancel, &defaultFalse);
	Persist::persistBool(persist, "mbVerbModal", &_verbModal, &defaultFalse);
	Persist::persistValue(persist, "mSceneDataMaxDepth", &_sceneDataMaxDepth, &defaultZero);
	persist->persistPointerDeque("mSceneDataLoadTimes", &_sceneDataLoadTimes, false, "SceneLoad");

	if (!persist->isSaving()) {
		loadStaticData();

		if (_stage.stage)
			g_engine->getApp()->getGenerics()->setGamma(g_engine->getRegistry()->getGamma(), true, false);
	}
}

bool StageMgr::persistTimers(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_timers.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);
	if (count < 0) {
		warning("StageMgr::persistTimers(): negative count %d", count);
		count = 0;
	}

	_timers.resize(count);

	if (count && !persist->persistVectorElements(&_timers[0], &_timers[0] + count))
		result = false;

	return result;
}

void StageMgr::resetState() {
	_currentLocation = 0;
	_currentTime = 0;
	_lastLocation = 0;
	_lastTime = 0;
	_ego = 0;
	_initialized = false;
	_preventVerbCancel = false;
	_verbModal = false;
	computeMaxSceneDataDepth();
}

void StageMgr::computeMaxSceneDataDepth() {
	_sceneDataMaxDepth = (int32)Gk3Engine::getTotalPhysicalMemory() / 0x1000000 - 1;
	if (_sceneDataMaxDepth < 1)
		_sceneDataMaxDepth = 1;
}

void StageMgr::loadStaticData() {
	_characterData.load();
	_footsteps.load("Footsteps");
	_footscuffs.load("Footscuffs");
	_floorMap.load("FloorMap");
}

void StageMgr::refreshEgo() {
	Scene *scene = g_engine->getCurrentScene();
	Actor *ego = scene->getEgoChecked();
	if (ego)
		_ego = scene->getEgo()->getNoun();
}

int StageMgr::setDiscForTimeblock(int timeblock) {
	if (timeblock >= 6) {
		if (timeblock <= 11) {
			g_engine->setCurrentDisc(2, 0);
			return 0;
		}

		if (timeblock <= 17) {
			g_engine->setCurrentDisc(3, 0);
			return 0;
		}
	}

	g_engine->setCurrentDisc(1, 0);
	return 0;
}

void StageMgr::clearTimeblockState() {
	FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
	for (uint32 i = 0; i < flagMgr->_chatCounts.size(); i++)
		flagMgr->_chatCounts[i] = 0;

	for (int i = 0; i < FlagMgr::kLocationCount; i++) {
		for (int j = 0; j < FlagMgr::kTimeblockCount; j++)
			flagMgr->_egoLocationCounts[i][j] = 0;
	}

	for (int i = 0; i < FlagMgr::kActorCount; i++) {
		flagMgr->_actorLocations[i] = 0;
		flagMgr->_actorOnMap[i] = 0;
	}
}

void StageMgr::endSceneLoad(int location, uint32 frame) {
	int32 size = (int32)_sceneDataLoadTimes.size();
	if (!size)
		return;

	_sceneDataLoadTimes[size - 1]->lastFrame = frame - 1;

	if (_sceneDataLoadTimes[0]->location != location && size > _sceneDataMaxDepth)
		purgeOldestSceneLoad();
}

void StageMgr::beginSceneLoad(int location, uint32 frame) {
	if (location >= 66 && location <= 72)
		_sceneDataMaxDepth = 0;
	else if (!_sceneDataMaxDepth)
		computeMaxSceneDataDepth();

	int32 size = (int32)_sceneDataLoadTimes.size();
	while (size > _sceneDataMaxDepth) {
		purgeOldestSceneLoad();
		size--;
	}

	for (uint32 i = 0; i < _sceneDataLoadTimes.size(); i++) {
		if (_sceneDataLoadTimes[i]->location == location) {
			delete _sceneDataLoadTimes[i];
			_sceneDataLoadTimes.remove_at(i);
			break;
		}
	}

	SceneLoad *load = new SceneLoad();
	uint32 firstFrame = size ? frame : 0;

	load->firstFrame = firstFrame;
	load->location = location;
	load->lastFrame = firstFrame;
	_sceneDataLoadTimes.push_back(load);
}

void StageMgr::purgeOldestSceneLoad() {
	if (_sceneDataLoadTimes.empty()) {
		warning("StageMgr::purgeOldestSceneLoad(): there is no scene load to purge");
		return;
	}

	SceneLoad *load = _sceneDataLoadTimes[0];

	g_engine->unloadObjectsUsedBetween(0, load->lastFrame);
	g_engine->unloadResourcesByAge(0, load->lastFrame);
	delete load;
	_sceneDataLoadTimes.remove_at(0);
}

void StageMgr::stopSoundsByType(int mask, int fadeMs) {
	g_engine->getApp()->getSoundTrackMgr()->stopTracksOfType(mask, nullptr);

	GSoundMgr *soundMgr = g_engine->getSoundMgr();

	if (mask & 1)
		soundMgr->fadeOutMatching(stopIfSoundTypeMatches, 1, fadeMs);

	if (mask & 2)
		soundMgr->fadeOutMatching(stopIfSoundTypeMatches, 2, fadeMs);

	if (mask & 8)
		soundMgr->fadeOutMatching(stopIfSoundTypeMatches, 8, fadeMs);

	if (mask & 4)
		soundMgr->fadeOutMatching(stopIfSoundTypeMatches, 4, fadeMs);
}

bool StageMgr::stopIfSoundTypeMatches(int soundId, int channel) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	return soundMgr->getSoundChannel(soundId) == channel && soundMgr->isSoundActive(soundId);
}

int StageMgr::getEgoForTimeblock(int timeblock) {
	for (int i = 0; kEgoGraceTimeblocks[i]; i++) {
		if (kEgoGraceTimeblocks[i] == timeblock)
			return 529;
	}

	return 507;
}

bool StageMgr::startTimer(int noun, int verb, int period) {
	for (uint32 i = 0; i < _timers.size(); i++) {
		if (_timers[i]->restartIfSame(noun, verb, period))
			return true;
	}

	StageTimer *timer = new StageTimer(noun, verb, period);

	timer->getNotify()->setTarget(getHandle());
	timer->getNotify()->setCode(timer->getSerial() | 0x10000);
	timer->start();
	_timers.push_back(timer);

	if (_timers.size() > 5 && Gk3Engine::isDeveloperMode())
		warning("StageMgr::startTimer(): there are lots of timers (%d)", (int)_timers.size());

	return true;
}

void StageMgr::onNotifyTarget(int code) {
	uint32 message = (uint32)code;
	uint32 type = message >> 16;
	uint32 serial = message & 0xFFFF;

	if (type == 1) {
		uint32 index = 0;
		while (index < _timers.size() && _timers[index]->getSerial() != serial)
			index++;

		if (index == _timers.size()) {
			if (Gk3Engine::isDeveloperMode())
				warning("StageMgr::onNotifyTarget(): got a notify for a timer that doesn't exist! Serial = %d", (int)serial);

			return;
		}

		StageTimer *timer = _timers[index];
		ActionMgr *actionMgr = g_engine->getApp()->getActionMgr();
		if (!actionMgr->canPlayAction() || VerbChooser::isOpen()) {
			timer->setPeriod(2000);
			timer->start();
		} else {
			int noun = timer->getNoun();
			int verb = timer->getVerb();

			_timers.remove_at(index);
			delete timer;
			actionMgr->playAction(noun, verb, actionMgr->getTopNounList()->findNounById(noun), 1, 0);
		}
	} else if (type == 2) {
		g_engine->getApp()->getLayerMgr()->destroyTitleLayer();
	}
}

void StageMgr::deleteAllStageTimers() {
	for (uint32 i = 0; i < _timers.size(); i++)
		delete _timers[i];
}

RefPtr<CharacterData> StageMgr::findCharacter(const char *name) {
	return _characterData.findCharacter(name);
}

RefPtr<FaceData> StageMgr::findFace(const char *name) {
	return _characterData.findFace(name);
}

} // End of namespace Gk3
