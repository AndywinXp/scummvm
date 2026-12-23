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
#include "gk3/game/action_mgr.h"
#include "gk3/game/trigger.h"
#include "gk3/interface/app.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

static const int kWalkVerb = 333;

Trigger::Trigger(int noun, const Vec4 &rect, bool enable) : GNotifyTarget() {
	_noun = noun;
	_rects.push_back(rect);
	_enable = enable;
}

Trigger::Trigger(int dynamicCtor) : GNotifyTarget(dynamicCtor), _noun(0), _enable(false) {
}

Trigger::~Trigger() {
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

} // End of namespace Gk3
