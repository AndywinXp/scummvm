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
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify_targets.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/stage.h"
#include "gk3/game/trigger.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int kWalkVerb = 333;

Trigger::Trigger(int noun, const Vec4 &rect, bool enable) : GNotifyTarget() {
	ClassInfo::registerObject("Trigger", this);

	_noun = noun;
	_rects.push_back(rect);
	_enable = enable;
}

Trigger::Trigger(int dynamicCtor) : GNotifyTarget(dynamicCtor), _noun(0), _enable(false) {
	ClassInfo::registerObject("Trigger", this);
}

Trigger::~Trigger() {
	ClassInfo::unregisterObject("Trigger", this);
}

void *Trigger::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Trigger", kInstanceKindHeap);
}

void Trigger::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *Trigger::initClassInfo() {
	static const char *const parents[] = {"GNotifyTarget"};

	return new ClassInfo("Trigger", 1, 36, 500, reinterpret_cast<CreateInstanceFunction>(&Trigger::createInstance), reinterpret_cast<PersistCallbackFunction>(&Trigger::serializeFieldsCallback), nullptr, 1, parents);
}

Trigger *Trigger::createInstance() {
	return new Trigger(0);
}

void Trigger::serializeFieldsCallback(Trigger *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Trigger::serializeFields(Persist *persist, int version) {
	const int defaultNounNone = 0;
	const bool defaultFalse = false;

	persist->persistNounText("mNoun", &_noun, &defaultNounNone);
	persistRects(persist, "mRects", 1);
	Persist::persistBool(persist, "mEnable", &_enable, &defaultFalse);
}

bool Trigger::persistRects(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_rects.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("Trigger::persistRects(): negative count %d", count);
		count = 0;
	}

	_rects.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!Persist::persistVec4(persist, key.c_str(), &_rects[index], &Vec4::zero))
			result = false;
	}

	return result;
}

bool Trigger::isActiveAt(const Vec2 *posXZ) {
	if (_enable && Vec4::listContains(_rects, posXZ))
		return g_engine->getApp()->getActionMgr()->hasAction(_noun, kWalkVerb);

	return false;
}

void Trigger::onNotifyTarget(int code) {
	ActionMgr *actionMgr = g_engine->getApp()->getActionMgr();
	if (Gk3Engine::isDeveloperMode() && actionMgr->hasApproachAction(_noun, kWalkVerb))
		warning("Trigger::onNotifyTarget(): trigger %s's action has an approach, this can cause problems", Gk3Engine::nounToString(_noun).c_str());

	if (actionMgr->canPlayAction())
		actionMgr->playAction(_noun, kWalkVerb, nullptr, 0, 0);
}

bool Trigger::hasSameNoun(const Trigger *other) const {
	return other->_noun == _noun;
}

TriggerColl::TriggerColl() {
	ClassInfo::registerObject("TriggerColl", this);
}

TriggerColl::TriggerColl(int dynamicCtor) {
	ClassInfo::registerObject("TriggerColl", this);
}

TriggerColl::~TriggerColl() {
	ClassInfo::unregisterObject("TriggerColl", this);
}

void *TriggerColl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "TriggerColl", kInstanceKindHeap);
}

void TriggerColl::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *TriggerColl::initClassInfo() {
	return new ClassInfo("TriggerColl", 1, 52, 500, reinterpret_cast<CreateInstanceFunction>(&TriggerColl::createInstance), reinterpret_cast<PersistCallbackFunction>(&TriggerColl::serializeFieldsCallback), nullptr, 0, nullptr);
}

TriggerColl *TriggerColl::createInstance() {
	return new TriggerColl(0);
}

void TriggerColl::serializeFieldsCallback(TriggerColl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TriggerColl::serializeFields(Persist *persist, int version) {
	persist->persistPointerDeque("This", &_triggers, false, "Trigger");
}

Trigger *TriggerColl::findByNoun(int noun) {
	for (uint32 i = 0; i < _triggers.size(); i++) {
		if (_triggers[i]->getNoun() == noun)
			return _triggers[i];
	}

	return nullptr;
}

void TriggerColl::removeByNoun(int noun) {
	for (uint32 i = 0; i < _triggers.size(); i++) {
		if (_triggers[i]->getNoun() == noun)
			_triggers.remove_at(i);
	}
}

Trigger *TriggerColl::findTriggerAt(const Vec2 *posXZ) {
	for (uint32 i = 0; i < _triggers.size(); i++) {
		if (_triggers[i]->isActiveAt(posXZ))
			return _triggers[i];
	}

	return nullptr;
}

Trigger *TriggerColl::notifyTriggerAt(const Vec2 *posXZ) {
	Trigger *trigger = findTriggerAt(posXZ);
	if (!trigger)
		return nullptr;

	Notify notify(trigger->getHandle(), 1);

	g_engine->postNotify(&notify);
	return trigger;
}

TriggerSpec::TriggerSpec() {
	noun = 0;
	rect = Vec4::invalid;
}

bool TriggerSpec::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;

	persist->beginObject(name);

	bool result = persist->persistNounText("noun", &noun, &defaultNoun);

	if (!Persist::persistVec4(persist, "rect", &rect, &Vec4::zero))
		result = false;

	persist->endObject();
	return result;
}

bool TriggerSpec::operator==(const TriggerSpec &other) const {
	return noun == other.noun;
}

Common::String TriggerSpec::describe() const {
	return Common::String("TriggerSpec ") + Gk3Engine::nounToString(noun);
}

bool TransitionSpec::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = Persist::persistString(persist, "label", &label);

	if (!Persist::persistString(persist, "type", &type))
		result = false;

	if (!Persist::persistString(persist, "target", &target))
		result = false;

	persist->endObject();
	return result;
}

bool TransitionSpec::operator==(const TransitionSpec &other) const {
	return label.compareToIgnoreCase(other.label) == 0;
}

} // End of namespace Gk3
