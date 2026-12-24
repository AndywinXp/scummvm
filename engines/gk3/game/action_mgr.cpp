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

#include "common/debug.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/callback_mgr.h"
#include "gk3/base/vec3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/events/game_progress_event.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/camera.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/script_record.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/state_lock.h"
#include "gk3/game/topic_popup_callback.h"
#include "gk3/game/verb_table.h"
#include "gk3/interface/app.h"
#include "gk3/game/fingerprint_layer.h"
#include "gk3/interface/counted_progress_screen.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const int32 kTriggerLineBufferSize = 256;
static const int kSheepCommandNoun = 1065;
static const int kTalkVerb = 303;
static const int kChatVerb = 344;
static const int kAnyInvItemVerb = 4;
static const int kFingerprintKitVerb = 69;
static const int kScannerVerb = 197;
static const int kAnyMaleCharNoun = 65;
static const int kAnyFemaleCharNoun = 63;
static const int kAnyObjectNoun = 67;
static const int kAllCase = 83;
static const uint32 kEngineFlagLogActions = 0x10000000;

ActionMgr::ActionMgr() {
	ClassInfo::registerObject("ActionMgr", this);

	_actionId = 0;
	_currentState = 0;
	_currentObject = nullptr;
	_actionLock = nullptr;
	_skipLock = nullptr;
	_triggerNounIndex = 0;
	_triggerVerbIndex = 0;
	_sheepCommandNoun = new NounObject(kSheepCommandNoun, Gk3Engine::nounToString(kSheepCommandNoun), 0);

	if (Gk3Engine::isDeveloperMode())
		setTriggerLogPath();
}

ActionMgr::ActionMgr(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	ClassInfo::registerObject("ActionMgr", this);

	_actionId = 0;
	_currentState = 0;
	_currentObject = nullptr;
	_actionLock = nullptr;
	_skipLock = nullptr;
	_sheepCommandNoun = nullptr;
	_triggerNounIndex = 0;
	_triggerVerbIndex = 0;
}

ActionMgr::~ActionMgr() {
	ClassInfo::unregisterObject("ActionMgr", this);

	releaseOwned();
	_extNotify.postAndAssign(nullptr);
}

void *ActionMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActionMgr", kInstanceKindHeap);
}

ClassInfo *ActionMgr::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("ActionMgr", 5, 304, 200, reinterpret_cast<CreateInstanceFunction>(&ActionMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&ActionMgr::serializeFieldsCallback), nullptr, 1, parents);
}

ActionMgr *ActionMgr::createInstance() {
	return new ActionMgr(0);
}

void ActionMgr::serializeFieldsCallback(ActionMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ActionMgr::serializeFields(Persist *persist, int version) {
	Persist::persistValue(persist, "mActionID", &_actionId);
	Persist::persistValue(persist, "mCurrentState", &_currentState);
	_currentAction.persist(persist, "mCurrentAction");
	_snapshot.persist(persist, "mSnapshot");
	persistLock(persist, "pActionLock", &_actionLock, 1);
	persistLock(persist, "pSkipLock", &_skipLock, 2);
	persist->persistPointerDeque("mCurrentNouns", &_currentNouns, false, "NounList");
	persist->persistInstanceReference("mpCurrentObject", (void **)&_currentObject, ClassInfo::findByName("NounObject"));
	_extNotify.persist(persist, "mExtNotify");
	persist->persistInstanceReference("mpSheepCommandNoun", (void **)&_sheepCommandNoun, ClassInfo::findByName("NounObject"));

	if (Gk3Engine::isDeveloperMode()) {
		persistNounDeque(persist, "mTriggerNouns", &_triggerNouns, 1);
		persistVerbDeque(persist, "mTriggerVerbs", &_triggerVerbs, 1);
		persistDequeIterator(persist, "mTriggerNounItr", &_triggerNounIndex, _triggerNouns.size());
		persistDequeIterator(persist, "mTriggerVerbItr", &_triggerVerbIndex, _triggerVerbs.size());

		if (!persist->isSaving())
			setTriggerLogPath();
	}
}

bool ActionMgr::persistLock(Persist *persist, const char *name, StateLock **lock, int state) {
	const bool defaultFalse = false;
	bool present = *lock != nullptr;
	bool result = Persist::persistBool(persist, name, &present, &defaultFalse);

	if (!persist->isSaving() && present)
		resetLock(lock, new StateLock(0, state));

	return result;
}

bool ActionMgr::persistNounDeque(Persist *persist, const char *name, StdDeque<int> *deque, int32 kind) {
	const int defaultNounNone = 0;
	PersistScope scope(persist, name, kind);
	int32 count = deque->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("ActionMgr::persistNounDeque(): negative count %d for '%s'", count, name);
		count = 0;
	}

	deque->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persist->persistNounText(key.c_str(), &(*deque)[index], &defaultNounNone))
			result = false;
	}

	return result;
}

bool ActionMgr::persistVerbDeque(Persist *persist, const char *name, StdDeque<int> *deque, int32 kind) {
	const int defaultVerbNone = 0;
	PersistScope scope(persist, name, kind);
	int32 count = deque->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("ActionMgr::persistVerbDeque(): negative count %d for '%s'", count, name);
		count = 0;
	}

	deque->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persist->persistVerbText(key.c_str(), &(*deque)[index], &defaultVerbNone))
			result = false;
	}

	return result;
}

bool ActionMgr::persistDequeIterator(Persist *persist, const char *name, uint32 *index, uint32 count) {
	const int32 defaultZeroInt = 0;
	int32 offset = *index;
	bool result = Persist::persistValue(persist, name, &offset, &defaultZeroInt);

	if (!persist->isSaving()) {
		if (offset < 0 || (uint32)offset > count) {
			warning("ActionMgr::persistDequeIterator(): offset %d for '%s' is outside the deque", offset, name);
			offset = 0;
		}

		*index = offset;
	}

	return result;
}

void ActionMgr::resetLock(StateLock **lock, StateLock *newLock) {
	StateLock *old = *lock;
	if (old != newLock) {
		delete old;
		*lock = newLock;
	}
}

void ActionMgr::releaseOwned() {
	resetLock(&_skipLock, nullptr);
	resetLock(&_actionLock, nullptr);
	delete _sheepCommandNoun;
	_sheepCommandNoun = nullptr;
}

Notify *ActionMgr::makeNotify(Notify *out, uint16 code) {
	out->setTarget(getHandle());
	out->setCode((int)(((uint32)(uint16)_actionId << 16) | code));
	return out;
}

NounObject *ActionMgr::findTopNoun(int noun) {
	NounList *nouns = getTopNounList();
	if (!nouns) {
		warning("ActionMgr::findTopNoun(): no noun list for noun %d", noun);
		return nullptr;
	}

	return nouns->findNounById(noun);
}

void ActionMgr::onNotifyTarget(int code) {
	if ((int)((uint32)code >> 16) == (int)_actionId)
		handleStateNotify((uint16)code);
}

bool ActionMgr::checkOverlap(int noun, int verb, int caseId) {
	if (_currentState)
		cancelAction();

	if (_currentAction.hasNoNoun())
		return true;

	if (Gk3Engine::isDeveloperMode())
		warning("ActionMgr::checkOverlap(): request to play NVC '%s:%s:%s' overlaps NVC '%s:%s:%s' that is already running", Gk3Engine::nounToString(noun).c_str(), Gk3Engine::verbToString(verb), Gk3Engine::getCaseName(caseId), Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));

	return false;
}

void ActionMgr::cancelAction() {
	_actionId++;
	_currentAction.reset();
	_currentState = 0;
}

bool ActionMgr::playSheepFunction(const char *function, const char *arguments, bool allowEasySkip, const Notify *externalNotify) {
	Common::String script = Common::String("wait CallSheep(\"") + function + "\", \"" + arguments + "\")";
	return playSheepScript(script.c_str(), allowEasySkip, externalNotify);
}

bool ActionMgr::playSheepScript(const char *script, bool allowEasySkip, const Notify *externalNotify) {
	ActionParams params;

	params.action = script;

	ActionEntry entry(kSheepCommandNoun, 0, 0, params, allowEasySkip);
	bool started = startAction(&entry, _sheepCommandNoun);
	if (started) {
		_extNotify.postAndAssign(externalNotify);
		_extNotify.setAutoSend(false);
	}

	return started;
}

bool ActionMgr::compileActionScript(const ActionEntry *entry) {
	if (entry->params.action.empty())
		return true;

	Common::String name = "NVC Action";

	if (Gk3Engine::isDeveloperMode())
		name += " (" + Gk3Engine::nounToString(entry->noun) + " / " + Gk3Engine::verbToString(entry->verb) + " / " + Gk3Engine::getCaseName(entry->caseId) + ")";

	return g_engine->getApp()->getSheepEngine()->runCommandOnce(name.c_str(), entry->params.action.c_str());
}

bool ActionMgr::precompileAction(int noun, int verb, int caseId) {
	NounObject *object = findTopNoun(noun);
	if (object) {
		ActionEntry entry;

		if (object->findActionByCase(verb, caseId, &entry))
			return compileActionScript(&entry);
	}

	return false;
}

bool ActionMgr::hasAction(int noun, int verb) {
	NounObject *object = findTopNoun(noun);
	if (object) {
		ActionEntry entry;

		if (object->findAction(verb, &entry))
			return true;
	}

	return false;
}

bool ActionMgr::hasApproachAction(int noun, int verb) {
	NounObject *object = findTopNoun(noun);
	if (object) {
		ActionEntry entry;

		if (object->findAction(verb, &entry) && entry.params.egoApproach && !entry.params.egoTarget.empty())
			return true;
	}

	return false;
}

bool ActionMgr::playAction(int noun, int verb, NounObject *object, bool warn, bool allowEasySkip) {
	if (!canPlayAction()) {
		if (warn && Gk3Engine::isDeveloperMode())
			warning("ActionMgr::playAction(): action for %s:%s could not play because ActionMgr is busy", Gk3Engine::nounToString(noun).c_str(), Gk3Engine::verbToString(verb));

		return false;
	}

	bool started = false;
	ActionEntry entry;
	int searchVerb = verb;

	entry.allowEasySkip = allowEasySkip;

	if (!object)
		object = findTopNoun(noun);

	_currentObject = object;

	if (object) {
		NounObject *fallback = nullptr;
		bool searchFallback = false;

		if (object->findAction(verb, &entry)) {
			started = startAction(&entry, _currentObject);
		} else if (verb == kTalkVerb) {
			if (_currentObject->hasActiveTopicAction()) {
				Notify notify;

				entry.noun = noun;
				entry.verb = kTalkVerb;
				entry.caseId = kAllCase;
				_currentAction = entry;

				if (!g_engine->isChineseBuild())
					_currentState = 3;

				makeNotify(&notify, 3);
				g_engine->postNotify(&notify);
				started = true;
			}
		} else if (verb == kFingerprintKitVerb) {
			int actor = 0;
			int gender = 0;
			Scene *scene = g_engine->getCurrentScene();
			Actor *ego = scene ? scene->getEgo() : nullptr;

			Gk3Engine::findActorByNoun(noun, &actor);
			Gk3Engine::getActorGender(actor, &gender);

			if (ego && noun == ego->getNoun()) {
				fallback = findTopNoun(noun);
				searchVerb = kAnyInvItemVerb;
			} else if (gender == 1) {
				fallback = findTopNoun(kAnyMaleCharNoun);
				searchVerb = kAnyInvItemVerb;
			} else if (gender == 2) {
				fallback = findTopNoun(kAnyFemaleCharNoun);
				searchVerb = kAnyInvItemVerb;
			} else {
				fallback = findTopNoun(kAnyObjectNoun);
			}

			searchFallback = true;
		} else if (verb == kScannerVerb) {
			fallback = findTopNoun(kAnyObjectNoun);
			searchVerb = kScannerVerb;
			searchFallback = true;
		} else if (verb == kAnyInvItemVerb) {
			int actor = 0;
			int gender = 0;
			int selected = kAnyObjectNoun;

			Gk3Engine::findActorByNoun(noun, &actor);
			Gk3Engine::getActorGender(actor, &gender);

			if (gender == 1)
				selected = kAnyMaleCharNoun;
			else if (gender == 2)
				selected = kAnyFemaleCharNoun;

			fallback = findTopNoun(selected);
			searchVerb = kAnyInvItemVerb;
			searchFallback = true;
		}

		if (searchFallback && fallback && fallback->findAction(searchVerb, &entry))
			started = startAction(&entry, _currentObject);
	}

	if (warn && !started && Gk3Engine::isDeveloperMode())
		warning("ActionMgr::playAction(): action for %s:%s either does not exist or could not play", Gk3Engine::nounToString(noun).c_str(), Gk3Engine::verbToString(searchVerb));

	return started;
}

bool ActionMgr::canPlayAction() {
	if (_currentAction.hasNoNoun())
		return true;

	return _currentState == 0 || _currentState == 2;
}

bool ActionMgr::startAction(const ActionEntry *entry, NounObject *object) {
	if (!checkOverlap(entry->noun, entry->verb, entry->caseId))
		return false;

	if (!entry->hasNoNoun() && Gk3Engine::isDeveloperMode())
		warning("ActionMgr::startAction(): playing NVC '%s:%s:%s': %s", Gk3Engine::nounToString(entry->noun).c_str(), Gk3Engine::verbToString(entry->verb), Gk3Engine::getCaseName(entry->caseId), entry->params.action.c_str());

	if (!object)
		object = findTopNoun(entry->noun);

	_currentObject = object;
	_currentAction = *entry;
	beginSequence();
	return true;
}

void ActionMgr::beginSequence() {
	_actionId++;
	_currentState = 1;

	Scene *scene = g_engine->getCurrentScene();
	Actor *ego = scene ? scene->getEgo() : nullptr;
	if (ego && ego->getFidgetMgr()->getIdleScript() && ego->getFidgetMgr()->getIdleScript()->isComplexScript() && _currentAction.params.egoApproach && !_currentAction.params.egoTarget.empty()) {
		Notify notify;
		StateLock *lock = new StateLock(1);

		resetLock(&_actionLock, lock);
		makeNotify(&notify, 1);
		ego->stopFidget(false, true, &notify);
	} else {
		approachTarget();
	}
}

void ActionMgr::approachTarget() {
	_currentState = 2;
	resetLock(&_skipLock, nullptr);
	resetLock(&_actionLock, nullptr);

	Scene *scene = g_engine->getCurrentScene();
	Actor *ego = scene ? scene->getEgo() : nullptr;
	if (ego && _currentAction.params.egoApproach && !_currentAction.params.egoTarget.empty())
		performApproach(ego);
	else
		runActionScript();
}

void ActionMgr::runActionScript() {
	_currentState = 3;

	if (g_engine->getCurrentScene())
		saveSnapshot();

	if (!_currentAction.params.action.empty()) {
		startScript();
	} else {
		if (!_currentAction.params.egoApproach || _currentAction.params.egoTarget.empty() || _currentAction.params.egoApproach != 9) {
			if (Gk3Engine::isDeveloperMode())
				warning("ActionMgr::runActionScript(): no script specified for %s:%s:%s", Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));
		}

		endActionScript();
	}
}

void ActionMgr::endActionScript() {
	_currentState = 4;
	afterScript();
}

void ActionMgr::finishAction() {
	if (g_engine->getCurrentScene())
		restoreSnapshot();

	clearAction();
	_currentState = 0;
	_extNotify.postAndClear();

	if (Gk3Engine::isDeveloperMode())
		runTriggers();
}

void ActionMgr::handleStateNotify(int state) {
	switch (state) {
	case 1:
		approachTarget();
		break;

	case 2:
		runActionScript();
		break;

	case 3:
		endActionScript();
		break;

	case 4:
		finishAction();
		break;

	default:
		if (Gk3Engine::isDeveloperMode())
			warning("ActionMgr::handleStateNotify(): %d is not a valid action state", state);

		break;
	}
}

void ActionMgr::performApproach(Actor *ego) {
	bool started = false;
	bool failed = false;
	Notify source;

	makeNotify(&source, 2);

	const char *target = _currentAction.params.egoTarget.c_str();
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();

	switch (_currentAction.params.egoApproach) {
	case 1: {
		Notify moved(&source);

		started = ego->approachWalkTo(target, &moved, true, true, false);
		failed = !started;
		break;
	}

	case 2: {
		Notify moved(&source);

		started = ego->approachAnim(target, &moved, true, true, false);
		failed = !started;
		break;
	}

	case 3: {
		Notify moved(&source);

		started = ego->approachNear(target, &moved, true, true, false);
		failed = !started;
		break;
	}

	case 4: {
		ModelObject *model = sceneData->getModelFromName(target);
		if (model) {
			Notify moved(&source);

			started = ego->approachNearModel(model, &moved, true, true, false);
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("ActionMgr::performApproach(): unknown model %s in approach", target);
		}

		failed = !started;
		break;
	}

	case 5: {
		Notify moved(&source);

		started = ego->approachRegion(target, &moved, true, true, false);
		failed = !started;
		break;
	}

	case 6:
		ego->facePosition(target);
		break;

	case 7: {
		ModelObject *model = sceneData->getModelFromName(target);
		if (model) {
			Notify moved(&source);

			ego->approachTurnToModel(model, &moved, true);
		} else {
			failed = true;

			if (Gk3Engine::isDeveloperMode())
				warning("ActionMgr::performApproach(): unknown model %s in approach", target);
		}

		break;
	}

	case 8: {
		ModelObject *model = sceneData->getModelFromName(target);
		if (model) {
			Notify moved(&source);

			started = ego->approachWalkToSee(model, &moved, true, true, false);
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("ActionMgr::performApproach(): unknown model %s in approach", target);
		}

		failed = !started;
		break;
	}

	case 9: {
		Vec3 position;

		Gk3Engine::fromString(target, &position);
		ego->getWalkerMgr()->userWalkTo(&position);
		break;
	}

	default:
		failed = true;
		break;
	}

	if (failed && Gk3Engine::isDeveloperMode())
		warning("ActionMgr::performApproach(): approach specified for %s:%s:%s, but walk not started", Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));

	source.postAndAssign(nullptr);
}

void ActionMgr::startScript() {
	App *app = g_engine->getApp();

	if (!Gk3Engine::isDeveloperMode() || !g_engine->getDebugManagerFlag(11)) {
		g_engine->pauseTime();
		compileActionScript(&_currentAction);
		g_engine->resumeTime();
	}

	if (Gk3Engine::isDeveloperMode() && (g_engine->getEngineFlags() & kEngineFlagLogActions) && !_currentAction.hasNoNoun())
		warning("ActionMgr::startScript(): ----- Play Action %s %s %s", Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));

	resetLock(&_actionLock, new StateLock(1));

	if (Gk3Engine::isDeveloperMode() && !_currentAction.hasNoNoun()) {
		TimeDate now;
		StageMgr *stageMgr = Gk3Engine::hasStageMgr() ? app->getStageMgr() : nullptr;
		const char *timeblock = stageMgr ? Gk3Engine::timeblockToCode(stageMgr->getCurrentTime()) : "NoTime";
		const char *location = stageMgr ? Gk3Engine::locationToCode(stageMgr->getCurrentLocation()) : "NoLocation";

		g_system->getTimeAndDate(now);
		debug("%s: %04d-%02d-%02d %02d:%02d:%02d \\\\%s: Timeblock:%s Room:%s  %s %s %s", _triggerLogPath.c_str(), now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min, now.tm_sec, Gk3Engine::getComputerName(), timeblock, location, Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));
	}

	Gk3Engine::sendEventToInterface(GameProgressEvent::create(7));

	Common::String name = "NVC Action";

	if (Gk3Engine::isDeveloperMode())
		name += " (" + Gk3Engine::nounToString(_currentAction.noun) + " / " + Gk3Engine::verbToString(_currentAction.verb) + " / " + Gk3Engine::getCaseName(_currentAction.caseId) + ")";

	Notify notify;

	makeNotify(&notify, 3);
	app->getSheepEngine()->runCommand(name.c_str(), _currentAction.params.action.c_str(), &notify, nullptr);
}

void ActionMgr::afterScript() {
	App *app = g_engine->getApp();
	int verb = _currentAction.verb;
	int noun = _currentAction.noun;
	int talker = _currentAction.params.talker;
	NounObject *object = _currentObject;
	bool endConversation = true;

	if (VerbTable::isTopic(verb))
		app->getFlagMgr()->incNVCount(noun, verb);
	else if (verb == kChatVerb)
		app->getFlagMgr()->incChatCount(noun);

	bool checkTopics = true;

	if (talker)
		object = getTopNounList()->findNounById(talker);
	else if (!VerbTable::isTopic(verb) && verb != kTalkVerb)
		checkTopics = false;

	if (checkTopics && object && object->hasActiveTopicAction())
		endConversation = false;

	if (app->getLayerMgr()->isTop(5) && verb != kTalkVerb && (noun == 306 || noun == 313)) {
		int code = 1000;

		if (verb == 300)
			code = 1001;

		endConversation = true;

		FingerprintLayer *layer = static_cast<FingerprintLayer *>(*app->getLayerMgr()->getLayerSlot(5, true));
		if (layer) {
			Notify layerNotify(layer, code);

			Notify::send(&layerNotify);
		} else {
			warning("ActionMgr::afterScript(): no fingerprint layer");
		}

		if (!g_engine->isChineseBuild())
			_currentState = 4;
	}

	Notify notify;

	makeNotify(&notify, 4);

	if (endConversation && g_engine->getCurrentScene())
		app->getDialogueMgr()->endConversation(&notify);
	else
		g_engine->postNotify(&notify);
}

void ActionMgr::clearAction() {
	App *app = g_engine->getApp();

	if (Gk3Engine::isDeveloperMode() && (g_engine->getEngineFlags() & kEngineFlagLogActions))
		warning("ActionMgr::clearAction(): ----- Finish Action %s %s %s", Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));

	int talker = _currentAction.params.talker;
	NounObject *object = _currentObject;
	int verb = _currentAction.verb;

	resetLock(&_skipLock, nullptr);
	resetLock(&_actionLock, nullptr);
	_currentAction.reset();
	_currentObject = nullptr;

	bool checkTopics = true;

	if (talker)
		object = getTopNounList()->findNounById(talker);
	else if (!VerbTable::isTopic(verb) && verb != kTalkVerb)
		checkTopics = false;

	if (checkTopics) {
		if (!object) {
			warning("ActionMgr::clearAction(): no noun object for the topic popup");
		} else if (object->hasActiveTopicAction()) {
			TopicPopupCallback *callback = new TopicPopupCallback(object);
			CallbackMgr *callbackMgr = app->getCallbackMgr();
			Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(callback));

			g_engine->postNotify(&notify);
		}
	}

	Gk3Engine::sendEventToInterface(GameProgressEvent::create(8));
}

void ActionMgr::saveSnapshot() {
	_snapshot.cameraFov = g_engine->getApp()->getCamera()->getTargetAngle().spec.getEffectiveFov();
}

void ActionMgr::restoreSnapshot() {
	Camera *camera = g_engine->getApp()->getCamera();
	float fov = _snapshot.cameraFov;
	if (camera->getTargetAngle().spec.getEffectiveFov() != fov)
		camera->setFov(fov);
}

NounList *ActionMgr::getTopNounList() {
	if (_currentNouns.size() == 0)
		return nullptr;

	return _currentNouns[_currentNouns.size() - 1];
}

void ActionMgr::pushNounList(NounList *nounList) {
	_currentNouns.push_back(nounList);
}

void ActionMgr::popNounList(NounList *nounList) {
	if (_currentNouns.size() == 0) {
		warning("ActionMgr::popNounList(): the noun list stack is empty");
		return;
	}

	_currentNouns.pop_back();
}

void ActionMgr::startFloorClickAction(const Vec3 *position) {
	cancelAction();

	Scene *scene = g_engine->getCurrentScene();
	if (scene && scene->getEgo()) {
		ActionParams params;

		params.egoTarget = Gk3Engine::toString(position);
		params.egoApproach = 9;
		params.action.clear();
		params.talker = 0;
		params.isDefault = false;

		ActionEntry entry(0, 0, 0, params, true);

		startAction(&entry, nullptr);
	}
}

void ActionMgr::acquireSkipLock() {
	resetLock(&_skipLock, new StateLock(2));
}

void ActionMgr::releaseSkipLock() {
	resetLock(&_skipLock, nullptr);
}

void ActionMgr::setTriggerLogPath() {
	_triggerLogPath = Common::String("nvc-") + Gk3Engine::getComputerName() + ".log";
}

bool ActionMgr::loadTriggerLists(const char *nounFile, const char *verbFile) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int nounStorage = 0;
	int verbStorage = 0;
	int nounHandle = *fileMgr->open(&nounStorage, nounFile, 1);
	int verbHandle = *fileMgr->open(&verbStorage, verbFile, 1);
	char line[kTriggerLineBufferSize];

	if (nounHandle && verbHandle) {
		while (fileMgr->readLine(nounHandle, line, kTriggerLineBufferSize - 1)) {
			char *token = g_engine->splitTokens(line, " \t\r\n");
			int noun = Gk3Engine::parseNoun(token ? token : "");
			if (noun)
				_triggerNouns.push_back(noun);
			else if (Gk3Engine::isDeveloperMode())
				warning("ActionMgr::loadTriggerLists(): invalid noun %s in nounfile %s", line, nounFile);
		}

		while (fileMgr->readLine(verbHandle, line, kTriggerLineBufferSize - 1)) {
			char *token = g_engine->splitTokens(line, " \t\r\n");
			int verb = 0;

			Gk3Engine::stringToVerb(token ? token : "", &verb);

			if (verb)
				_triggerVerbs.push_back(verb);
			else if (Gk3Engine::isDeveloperMode())
				warning("ActionMgr::loadTriggerLists(): invalid verb %s in verbfile %s", line, verbFile);
		}

		_triggerNounIndex = 0;
		_triggerVerbIndex = 0;

		if (canPlayAction())
			runTriggers();
	}

	fileMgr->close(nounHandle);
	fileMgr->close(verbHandle);
	return false;
}

void ActionMgr::advanceTriggers() {
	_triggerVerbIndex++;

	if (_triggerVerbIndex == _triggerVerbs.size()) {
		_triggerNounIndex++;

		if (_triggerNounIndex == _triggerNouns.size()) {
			_triggerNouns.clear();
			_triggerNounIndex = 0;
			_triggerVerbs.clear();
		}

		_triggerVerbIndex = 0;
	}
}

void ActionMgr::runTriggers() {
	if (_triggerNouns.size() != 0 && _triggerVerbs.size() != 0) {
		g_engine->getApp()->getDialogueMgr()->deleteAllLines();

		while (!playAction(_triggerNouns[_triggerNounIndex], _triggerVerbs[_triggerVerbIndex], nullptr, false, false)) {
			advanceTriggers();

			if (_triggerNouns.size() == 0)
				return;
		}

		advanceTriggers();
	}
}

void ActionMgr::dumpState(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);
	const char *stateName = "<unknown>";

	scope.print("Current Action ID: %d\n", (int)_actionId);

	switch (_currentState) {
	case 0:
		stateName = "kActionNone";
		break;

	case 2:
		stateName = "kActionApproach";
		break;

	case 3:
		stateName = "kActionPlay";
		break;

	case 4:
		stateName = "kActionCleanup";
		break;

	default:
		break;
	}

	scope.print("current state is %s\n", stateName);

	if (_currentAction.hasNoNoun())
		scope.print("no current action\n");
	else
		scope.print("Action is - Noun: %s, Verb: %s, Case: %s\n", Gk3Engine::nounToString(_currentAction.noun).c_str(), Gk3Engine::verbToString(_currentAction.verb), Gk3Engine::getCaseName(_currentAction.caseId));

	if (g_engine->getApp()->getCamera()->getTargetAngle().spec.getEffectiveFov() != _snapshot.cameraFov)
		scope.print("saved snapshot angle: %f\n", _snapshot.cameraFov);

	if (_actionLock)
		scope.print("action currently playing (action lock enabled)\n");

	if (_skipLock)
		scope.print("action currently skipping (skip lock enabled)\n");

	if (_currentObject)
		scope.print("current noun object: %s\n", _currentObject->getName());
}

void ActionMgr::verifyActions() {
	g_engine->getBarnFileMgr()->setDiscPromptEnabled(false);

	CountedProgressScreen progress;
	ScriptRecordMap scripts;
	int32 total = 0;

	for (uint32 i = 0; i < _currentNouns.size(); i++)
		total += _currentNouns[i]->collectScripts(&scripts);

	scripts.clear();
	progress.setTotal(total);

	for (uint32 i = 0; i < _currentNouns.size(); i++)
		_currentNouns[i]->verifyScripts(&progress, &scripts);

	g_engine->getBarnFileMgr()->setDiscPromptEnabled(true);
}

} // End of namespace Gk3
