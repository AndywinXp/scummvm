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

#include "common/events.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/point.h"
#include "gk3/dev/report_scope.h"
#include "gk3/events/game_progress_event.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/angel_scene.h"
#include "gk3/game/animator.h"
#include "gk3/game/bridge_scene.h"
#include "gk3/game/chess_scene.h"
#include "gk3/game/circle_scene.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/coordinate_device_scene.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/holy_scene.h"
#include "gk3/game/inset.h"
#include "gk3/game/inset_data.h"
#include "gk3/game/langolier_scene.h"
#include "gk3/game/laser_scene.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/nvc_index.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_load.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_callback.h"
#include "gk3/game/stage_callback_base.h"
#include "gk3/game/stage_callback_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/stage_timer.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/inventory_layer.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/layer_transition.h"
#include "gk3/interface/time_block_layer.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const int kEgoGraceTimeblocks[7] = { 6, 8, 10, 12, 14, 16, 0 };

Stage::Stage(int location, int timeblock) {
	ClassInfo::registerObject("Stage", this);
	_nouns = nullptr;
	_actions = nullptr;
	_conversations = nullptr;
	_sifData = nullptr;
	_nvcIndex = nullptr;
	_scene = nullptr;
	_inset = nullptr;
	g_engine->setStageInstance(this);

	WaitCursor waitCursor;
	App *app = g_engine->getApp();

	_nouns = new NounList();
	_actions = new ActionData();
	_conversations = new ConversationMgr();
	_inset = nullptr;
	_sifData = new SifData(location, timeblock, _nouns, _actions);

	uint32 insetFileCount = _sifData->_insetFiles.size();
	uint32 insetIndex = 0;
	while (insetIndex != insetFileCount) {
		if (insetIndex > insetFileCount) {
			warning("Stage::Stage(): the inset file list has an odd number of entries");
			break;
		}

		_insetColl.push_back(new InsetData(_sifData->_insetFiles[insetIndex].c_str(), _nouns, _actions));
		insetIndex += 2;
	}

	g_engine->getInventoryLayer()->addInventoryActions(timeblock, _nouns, _actions);
	_actions->readNvcFiles(&_sifData->_actionFiles);
	_nvcIndex = new NVCIndex(_actions);
	attachNounNodes();
	app->getActionMgr()->pushNounList(_nouns);

	StdDeque<CaseSpec> *cases = _actions->getCases();
	if (!cases->empty()) {
		bool added = false;

		for (uint32 i = 0; i < cases->size(); i++) {
			const CaseSpec &spec = (*cases)[i];
			if (app->getFlagMgr()->addCaseLogic(spec.caseId, spec.evalString.c_str())) {
				added = true;
			} else if (Gk3Engine::isDeveloperMode()) {
				warning("Stage::Stage(): unable to use case '%s' {%s} - there was an error when attempting to check its syntax", Gk3Engine::getCaseName(spec.caseId), spec.evalString.c_str());
			}
		}

		if (added)
			app->getFlagMgr()->endCaseLogic();
	}

	switch (_sifData->_sceneType) {
	case 1:
		_scene = new BridgeScene();
		break;
	case 2:
		_scene = new ChessScene();
		break;
	case 3:
		_scene = new CircleScene();
		break;
	case 4:
		_scene = new CoordinateDeviceScene();
		break;
	case 7:
		_scene = new LaserScene();
		break;
	case 8:
		_scene = new AngelScene();
		break;
	case 9:
		_scene = new HolyScene();
		break;
	case 10:
		_scene = new LangolierScene();
		break;
	default:
		_scene = new Scene();
		break;
	}

	_scene->loadScene(_sifData);
	_conversations->loadSifConversations(_sifData);
}

Stage::Stage(int dynamicCtor) {
	ClassInfo::registerObject("Stage", this);
	_nouns = nullptr;
	_actions = nullptr;
	_conversations = nullptr;
	_sifData = nullptr;
	_nvcIndex = nullptr;
	_scene = nullptr;
	_inset = nullptr;
}

Stage::~Stage() {
	ClassInfo::unregisterObject("Stage", this);
	g_engine->getApp()->getActionMgr()->popNounList(_nouns);

	if (_scene) {
		_scene->unloadScene();
		delete _scene;
	}

	if (_inset) {
		_inset->close();
		delete _inset;
	}

	for (uint32 i = 0; i < _insetColl.size(); i++)
		delete _insetColl[i];

	delete _conversations;
	delete _nvcIndex;
	delete _sifData;
	g_engine->setStageInstance(nullptr);
	delete _actions;
	delete _nouns;
}

ClassInfo *Stage::initClassInfo() {
	return new ClassInfo("Stage", 2, 76, 200, reinterpret_cast<CreateInstanceFunction>(&Stage::createInstance), reinterpret_cast<PersistCallbackFunction>(&Stage::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&Stage::serializeStatics), 0, nullptr);
}

void *Stage::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Stage", kInstanceKindHeap);
}

Stage *Stage::createInstance() {
	return new Stage(0);
}

void Stage::serializeFieldsCallback(Stage *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Stage::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mNouns", (void **)&_nouns, ClassInfo::findByName("NounList"));
	persist->persistInstanceReference("mActions", (void **)&_actions, ClassInfo::findByName("ActionData"));
	persist->persistInstanceReference("mConversations", (void **)&_conversations, ClassInfo::findByName("ConversationMgr"));
	persist->persistInstanceReference("mSifData", (void **)&_sifData, ClassInfo::findByName("SifData"));
	persist->persistInstanceReference("mNVCIndex", (void **)&_nvcIndex, ClassInfo::findByName("NVCIndex"));
	persist->persistInstanceReference("mScene", (void **)&_scene, ClassInfo::findByName("Scene"));
	persist->persistInstanceReference("mInset", (void **)&_inset, ClassInfo::findByName("Inset"));
	persist->persistPointerDeque("mInsetColl", &_insetColl, false, "InsetData");
}

void Stage::serializeStatics(Persist *persist) {
	Stage *stage = g_engine->getStageInstance();

	persist->persistInstanceReference("mpCurrentStage", (void **)&stage, ClassInfo::findByName("Stage"));
	g_engine->setStageInstance(stage);
}

void Stage::attachNounNodes() {
	if (!_nvcIndex || !_nouns)
		return;

	_nouns->resetCursor();

	int noun = _nouns->getCurrentNounId();
	while (noun) {
		_nouns->setCurrentNounScript(_nvcIndex->findNounNode(noun));
		_nouns->nextNoun();
		noun = _nouns->getCurrentNounId();
	}
}

Common::String Stage::getFloorName() const {
	return _sifData->_floorName;
}

bool Stage::showInset(const char *name) {
	uint32 found = 0;
	while (found < _insetColl.size()) {
		if (Gk3Engine::stringsEqualIgnoreCase(name, _insetColl[found]->getName().c_str()))
			break;

		found++;
	}

	if (found == _insetColl.size()) {
		if (Gk3Engine::isDeveloperMode())
			warning("Stage::showInset(): unknown inset '%s'", name);

		return false;
	}

	LayerPush *push = nullptr;

	if (InterfaceMgr::getTopOrPendingLayer() != g_engine->getInsetLayer()) {
		LayerPush *created = new LayerPush(g_engine->getInsetLayer(), 1);
		if (push != created) {
			delete push;
			push = created;
		}

		push->beginPush();
	}

	if (_inset) {
		_inset->close();
		delete _inset;
	}

	if (push)
		push->openLayer();

	_inset = new Inset(_insetColl[found]);
	_inset->open();

	if (push)
		push->finishPush();

	delete push;
	return true;
}

bool Stage::hideInset() {
	if (!_inset) {
		if (Gk3Engine::isDeveloperMode())
			warning("Stage::hideInset(): no inset to hide in HideInset()");

		return false;
	}

	_inset->close();
	delete _inset;
	_inset = nullptr;
	g_engine->getInsetLayer()->popIfTopMode1();
	return true;
}

void Stage::reportInsets(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (uint32 i = 0; i < _insetColl.size(); i++)
		scope.print("%s\n", _insetColl[i]->getName().c_str());
}

StageCallbackBase::StageCallbackBase(int dynamicCtor) : _target(nullptr) {
}

void StageCallbackBase::execute() {
	_target->changeLocationFromCallback(&_data);
}

StageCallback::StageCallback(StageMgr *target, const StageCallbackData *data) : StageCallbackBase(0) {
	ClassInfo::registerObject("StageCallback", this);
	_target = target;
	_data = *data;
}

StageCallback::StageCallback(int dynamicCtor) : StageCallbackBase(dynamicCtor) {
	ClassInfo::registerObject("StageCallback", this);
}

StageCallback::~StageCallback() {
	ClassInfo::unregisterObject("StageCallback", this);
}

ClassInfo *StageCallback::initClassInfo() {
	static const char *const parents[] = {"Callback"};

	return new ClassInfo("StageCallback", 1, 28, 500, reinterpret_cast<CreateInstanceFunction>(&StageCallback::createInstance), reinterpret_cast<PersistCallbackFunction>(&StageCallback::serializeFieldsCallback), nullptr, 1, parents);
}

void *StageCallback::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "StageCallback", kInstanceKindHeap);
}

StageCallback *StageCallback::createInstance() {
	return new StageCallback(0);
}

void StageCallback::serializeFieldsCallback(StageCallback *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StageCallback::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mTarget", (void **)&_target, ClassInfo::findByName("StageMgr"));
	_data.persist(persist, "mData");
}

StageCallbackData::StageCallbackData() {
	location = 0;
	timeblock = 0;
	force = false;
}

bool StageCallbackData::persist(Persist *persist, const char *name) {
	const int defaultLocation = 0;
	const int defaultTimeblock = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistLocationName("mLocation", &location, &defaultLocation);

	if (!persist->persistTimeBlockText("mTime", &timeblock, &defaultTimeblock))
		result = false;

	if (!Persist::persistBool(persist, "mForce", &force, &defaultFalse))
		result = false;

	persist->endObject();

	if (!notify.persistWithoutAutoSend(persist, "mNotify"))
		return false;

	return result;
}

StageTimer::StageTimer(int noun, int verb, int period) : Timer() {
	ClassInfo::registerObject("StageTimer", this);
	_serial = g_engine->takeStageTimerSerial();
	_noun = noun;
	_verb = verb;
	setParentToDefaultTimeSource();
	_period = period;
}

StageTimer::StageTimer(int dynamicCtor) : Timer(dynamicCtor), _serial(0), _noun(0), _verb(0) {
	ClassInfo::registerObject("StageTimer", this);
}

StageTimer::~StageTimer() {
	ClassInfo::unregisterObject("StageTimer", this);
}

ClassInfo *StageTimer::initClassInfo() {
	static const char *const parents[] = {"Timer"};

	return new ClassInfo("StageTimer", 1, 64, 500, reinterpret_cast<CreateInstanceFunction>(&StageTimer::createInstance), reinterpret_cast<PersistCallbackFunction>(&StageTimer::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&StageTimer::serializeStatics), 1, parents);
}

void *StageTimer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "StageTimer", kInstanceKindHeap);
}

StageTimer *StageTimer::createInstance() {
	return new StageTimer(0);
}

void StageTimer::serializeFieldsCallback(StageTimer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StageTimer::serializeStatics(Persist *persist) {
	const uint16 defaultZeroWord = 0;
	uint16 serial = g_engine->getStageTimerSerial();

	Persist::persistValue(persist, "serial", &serial, &defaultZeroWord);

	if (!persist->isSaving()) {
		if (g_engine->getStageTimerSerial() < serial)
			g_engine->setStageTimerSerial(serial);
	}
}

void StageTimer::serializeFields(Persist *persist, int version) {
	const uint16 defaultZeroWord = 0;
	const int defaultNoun = 0;
	const int defaultVerb = 0;

	Persist::persistValue(persist, "mSerial", &_serial, &defaultZeroWord);
	persist->persistNounText("mNoun", &_noun, &defaultNoun);
	persist->persistVerbText("mVerb", &_verb, &defaultVerb);
}

bool StageTimer::restartIfSame(int noun, int verb, int period) {
	if (!_running || _noun != noun || _verb != verb)
		return false;

	_period = period;
	restart();
	return true;
}

StageMgr::OwnedStage::~OwnedStage() {
	delete stage;
}

StageMgr::StageMgr() : GNotifyTarget() {
	ClassInfo::registerObject("StageMgr", this);
	resetState();
	loadStaticData();
}

StageMgr::StageMgr(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("StageMgr", this);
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
	ClassInfo::unregisterObject("StageMgr", this);
	deleteAllStageTimers();

	for (uint32 i = 0; i < _sceneDataLoadTimes.size(); i++)
		delete _sceneDataLoadTimes[i];
}

ClassInfo *StageMgr::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("StageMgr", 7, 240, 200, reinterpret_cast<CreateInstanceFunction>(&StageMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&StageMgr::serializeFieldsCallback), nullptr, 1, parents);
}

void *StageMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "StageMgr", kInstanceKindHeap);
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

void StageMgr::sendInterfaceEvent(int eventId) {
	RefPtr<InterfaceEvent> event = GameProgressEvent::create(eventId);

	if (Gk3Engine::hasInterfaceMgr())
		Gk3Engine::getInterfaceMgr()->dispatchEvent(event);
}

void StageMgr::snapshotScreenForTransition() {
	HideCursor hideCursor(false);

	g_engine->doFrame(0, 0, 0);

	GAutoSprite sprite;
	GAutoSprite capture;
	Point zero(0, 0);

	sprite.create("SceneTransitioner", g_engine->getScreenWidth(), g_engine->getScreenHeight(), 0);
	g_engine->blitSprite(sprite.getHandle(), g_engine->acquireScreenCapture(&capture, false), &zero, nullptr, nullptr);
	capture.release();
	g_engine->fillSpriteRectFactor(sprite.getHandle(), 0x1E000A, nullptr, 0.3f);

	Point position(zero.x + g_engine->getWindowOrigin()->x, zero.y + g_engine->getWindowOrigin()->y);

	g_engine->blitSprite(g_engine->getSecondarySprite(), sprite.getHandle(), &position, nullptr, nullptr);
	g_engine->blitSprite(g_engine->getPrimarySprite(), sprite.getHandle(), &zero, nullptr, nullptr);
	sprite.release();
}

int StageMgr::startNewGame(const Notify *notify) {
	g_engine->setCurrentDisc(1, 0);

	Notify startNotify(getHandle(), 0x20000);

	g_engine->postNotify(&startNotify);
	return setLocation(30, 1, true, notify);
}

int StageMgr::setLocation(int location, int timeblock, bool force, const Notify *notify) {
	App *app = g_engine->getApp();
	int newTimeblock = timeblock;

	if (!_initialized) {
		_initialized = true;
		app->initMainManagers();

		if (!location)
			location = 30;

		if (!newTimeblock)
			newTimeblock = 1;
	}

	bool needTransition = false;

	if (force) {
		needTransition = newTimeblock != _currentTime;
	} else if (newTimeblock != _currentTime) {
		needTransition = true;
	} else if (app->getFlagMgr()->canAdvanceTimeblock(&location, _currentLocation, newTimeblock, true)) {
		needTransition = true;

		do {
			newTimeblock++;
		} while (app->getFlagMgr()->canAdvanceTimeblock(&location, _currentLocation, newTimeblock, true));
	}

	bool showButtons = true;

	if (_currentTime == 0) {
		showButtons = false;
		needTransition = true;
	}

	if ((Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(22)) || (g_engine->isKoreanBuild() && _currentTime == 3)) {
		needTransition = false;
		setDiscForTimeblock(newTimeblock);
	}

	if (!needTransition)
		return changeLocation(location, newTimeblock, force, notify, true);

	StageCallbackData data;

	data.location = location;
	data.timeblock = newTimeblock;
	data.force = force;

	if (notify) {
		data.notify.setTarget(notify->getTarget());
		data.notify.setCode(notify->getCode());
	}

	StageCallback *callback = new StageCallback(this, &data);
	TimeBlockLayer *layer = static_cast<TimeBlockLayer *>(*app->getLayerMgr()->getLayerSlot(17, true));

	layer->startTransition(callback, _currentTime, newTimeblock, showButtons);
	return 0;
}

int StageMgr::changeLocationFromCallback(const StageCallbackData *data) {
	Notify notify(data->notify.getTarget(), data->notify.getCode());
	return changeLocation(data->location, data->timeblock, data->force, &notify, false);
}

int StageMgr::changeLocation(int location, int timeblock, bool force, const Notify *notify, bool functor) {
	WaitCursor waitCursor;
	App *app = g_engine->getApp();
	if (location != 47 && location != 0 && app->getLayerMgr()->isOpen(15) && !app->getLayerMgr()->isTop(15)) {
		app->getLayerMgr()->popAboveMode1(15);
		functor = false;
	}

	LayerPush *push = nullptr;

	if (g_engine->isChineseBuild())
		endSceneLoad(location, g_engine->getFrameCounter());

	if (location == 47 || location == 0 || InterfaceMgr::getTopOrPendingLayer() == g_engine->getSceneLayer()) {
		if (functor)
			snapshotScreenForTransition();
	} else {
		g_engine->redrawWithWaitCursor(0, 0);
		app->getGenerics()->setGamma(g_engine->getRegistry()->getGamma(), true, false);

		LayerPush *created = new LayerPush(g_engine->getSceneLayer(), 1);
		if (push != created) {
			delete push;
			push = created;
		}

		push->beginPush();
	}

	if (!g_engine->isChineseBuild())
		endSceneLoad(location, g_engine->getFrameCounter());

	bool changed = false;

	if (force || _currentLocation != location || _currentTime != timeblock) {
		changed = true;
		leaveScene();

		if (_currentTime != timeblock) {
			deleteAllStageTimers();
			_timers.clear();
		}

		if (push)
			push->openLayer();

		if (_currentTime != timeblock)
			clearTimeblockState();

		g_engine->getSoundMgr()->setPauseNewSounds(true);
		_lastLocation = _currentLocation;
		_lastTime = _currentTime;
		_currentLocation = location;
		_currentTime = timeblock;

		if (g_engine->getEngineFlags() & 0x10000000) {
			g_engine->unloadUnreferencedSprites();
			g_engine->unloadUnusedBitmap8s();
			g_engine->unloadAllTextures();
			g_engine->unloadUnlockedModels();
			g_engine->unloadUnlockedScenes();
			g_engine->unloadUnlockedAnims();
		}

		enterScene();
	}

	if (push)
		push->finishPush();
	else if (functor)
		g_engine->invalidateScreen();

	if (changed)
		sendInterfaceEvent(2);

	g_engine->updateResources(0);
	g_engine->updateResources(0);

	if (notify)
		g_engine->postNotify(notify);

	g_engine->setSkipFrames(1);
	g_engine->pauseTime();
	g_engine->flushInputMessages();
	beginSceneLoad(location, g_engine->getFrameCounter());
	delete push;
	return 0;
}

void StageMgr::leaveScene() {
	WaitCursor waitCursor;
	App *app = g_engine->getApp();

	if (Gk3Engine::hasFlagMgr())
		app->getFlagMgr()->freeCaseLogic();

	Common::Array<ParentControl *> keepList;

	keepList.push_back(app->getInterfaceMgr()->_globalLayer);
	keepList.push_back(app->getInterfaceMgr()->_pausingGlobalLayer);
	app->getSheepEngine()->unloadSheepFiltered(nullptr, &keepList);

	if (app->getAnimator())
		app->getAnimator()->stopAllAndClearRecordActors();

	sendInterfaceEvent(3);

	Stage *oldStage = _stage.stage;
	if (oldStage != nullptr) {
		delete oldStage;
		_stage.stage = nullptr;
	}

	sendInterfaceEvent(4);

	if (app->getAnimator())
		app->getAnimator()->stopAllAndClearActors();

	stopSoundsByType(11, 1250);
}

void StageMgr::enterScene() {
	WaitCursor waitCursor;
	App *app = g_engine->getApp();

	_ego = getEgoForTimeblock(_currentTime);

	if (_currentLocation != 47 && _currentLocation) {
		Stage *newStage = new Stage(_currentLocation, _currentTime);
		if (_stage.stage != newStage) {
			delete _stage.stage;
			_stage.stage = newStage;
		}

		refreshEgo();
	}

	int expectedEgo = getEgoForTimeblock(_currentTime);
	if (expectedEgo != _ego && Gk3Engine::isDeveloperMode())
		warning("StageMgr::enterScene(): current ego (%s) is invalid (should be %s)!", Gk3Engine::nounToString(_ego).c_str(), Gk3Engine::nounToString(expectedEgo).c_str());

	app->getFlagMgr()->incEgoLocationCount(_currentLocation, _currentTime);
	app->getFlagMgr()->setEgoLocationVisited(_currentLocation);
	sendInterfaceEvent(1);

	if (_currentLocation != 47 && _currentLocation) {
		if (!Gk3Engine::isDeveloperMode() || !(g_system->getEventManager()->getModifierState() & Common::KBD_SHIFT))
			app->getActionMgr()->playAction(1037, 51, nullptr, 1, 0);
	}

	app->getSoundTrackMgr()->startAllTracks();
}

} // End of namespace Gk3
