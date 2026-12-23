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
#include "gk3/anim/g_anim.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_base.h"
#include "gk3/game/anim_record.h"
#include "gk3/game/animator.h"
#include "gk3/game/character_data.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Animator::Animator() : GNotifyTarget(), BroadcastTarget() {
}

Animator::Animator(int dynamicCtor) : GNotifyTarget(dynamicCtor), BroadcastTarget(dynamicCtor) {
}

Animator::~Animator() {
	_actors.clear();
}

Animator *Animator::createInstance() {
	return new Animator(0);
}

void Animator::serializeFieldsCallback(Animator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Animator::serializeFields(Persist *persist, int version) {
	persist->persistPtrList("mCurAnims", &_curAnims, false);
	persist->persistPointerDeque("mActors", &_actors, false, "Actor");
}

bool Animator::isAnimRecordRunning(const AnimRecord *record) {
	return record && !g_engine->isAnimStopped(record->getHandle());
}

void Animator::stopAllAndClearActors() {
	stopAllAnims(0xFFFF, 0);
	stopAllMorphs(0);
	clearActors();
}

void Animator::stopAllAndClearRecordActors() {
	stopAllAnims(0xFFFF, 0);
	stopAllMorphs(0);
	clearRecordActors();
}

bool Animator::startAnim(int handle, bool loop, const Notify *notify, bool moveAllowed, bool waitForFidgets, bool fromAutoscript) {
	Notify param(notify);
	bool result = true;
	int32 frames;

	g_engine->getAnimFrame(handle, &frames);

	if (frames) {
		Notify moved(&param);
		AnimRecord *record = new AnimRecord(handle, moveAllowed, loop, fromAutoscript, &moved);

		record->start(waitForFidgets);
		_curAnims.add(record);
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Zero frame animation: '%s'.", g_engine->getAnim(handle)->getName());

		result = false;
	}

	param.postAndAssign(nullptr);
	return result;
}

bool Animator::startAnimByName(const char *animName, bool loop, const Notify *notify, bool moveAllowed, bool waitForFidgets, bool fromAutoscript) {
	Notify param(notify);
	Notify moved(&param);
	int handle = g_engine->loadAnimHandle(animName, -1, 0);
	bool started = startAnim(handle, loop, &moved, moveAllowed, waitForFidgets, fromAutoscript);

	param.postAndAssign(nullptr);
	return started;
}

void Animator::stopAnim(int handle, int skipMask, int fireNotify) {
	stopAnimOrMorph(false, handle, skipMask, fireNotify != 0);
}

void Animator::stopAnimByName(const char *animName, int skipMask, int fireNotify) {
	int handle = g_engine->loadAnimHandle(animName, -1, 0);

	stopAnim(handle, skipMask, fireNotify);
}

void Animator::stopAnimByActor(Actor *actor, int skipMask, int fireNotify) {
	int index = _curAnims.indexOfActor(actor);
	if (index != -1) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));

		stopAnim(record->getHandle(), skipMask, fireNotify);
	}
}

void Animator::stopAllAnims(int skipMask, int fireNotify) {
	int32 index = 0;
	bool warned = false;

	while (index < _curAnims.getCount()) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));
		if (!record->isMorph()) {
			int32 before = _curAnims.getCount();

			stopAnim(record->getHandle(), skipMask, fireNotify);

			if (_curAnims.getCount() >= before)
				index++;
		} else {
			if (!warned) {
				warning("Animator::stopAllAnims(): a morph record stops the loop of the original");
				warned = true;
			}

			index++;
		}
	}
}

bool Animator::startMorph(int handle, int animStartFrame, int morphFrames, const Notify *notify) {
	Notify param(notify);
	Notify moved(&param);
	AnimRecord *record = new AnimRecord(handle, animStartFrame, morphFrames, &moved);

	record->start(false);
	_curAnims.add(record);
	param.postAndAssign(nullptr);
	return true;
}

void Animator::stopMorph(int handle, int fireNotify) {
	stopAnimOrMorph(true, handle, 0, fireNotify != 0);
}

void Animator::stopAllMorphs(int fireNotify) {
	int32 index = 0;
	bool warned = false;

	while (index < _curAnims.getCount()) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));
		if (record->isMorph()) {
			int32 before = _curAnims.getCount();

			stopMorph(record->getHandle(), fireNotify);

			if (_curAnims.getCount() >= before)
				index++;
		} else {
			if (!warned) {
				warning("Animator::stopAllMorphs(): an animation record stops the loop of the original");
				warned = true;
			}

			index++;
		}
	}
}

void Animator::stopRecord(AnimRecord *record, int skipMask, int fireNotify) {
	if (record->isMorph())
		stopMorph(record->getHandle(), fireNotify);
	else
		stopAnim(record->getHandle(), skipMask, fireNotify);
}

bool Animator::startActorMorph(Actor *actor, int frames) {
	if (actor) {
		AnimRecord *record = findRecordByActor(actor);
		if (record) {
			GAnim *anim = g_engine->getAnim(record->getHandle());
			if ((anim->getFlags() & kAnimFlagPlaying) != 0) {
				int32 simpleFrames = static_cast<AnimBase *>(anim)->getMorphFrames();
				if (simpleFrames > 0) {
					int32 count = frames;

					if (frames == -1)
						count = simpleFrames;

					anim->touch();

					if (anim->getNumFrames() - anim->getCurFrame() - 1 > count) {
						Notify notify(anim->getNotify());

						anim->stop(0xFFFF, 0);
						anim->touch();
						g_engine->startMorph(record->getHandle(), anim->getNumFrames() - 1, count, &notify);
					}
				}
			}
		}
	}

	return false;
}

bool Animator::isActorAnimating(Actor *actor) {
	return isModelAnimating(actor->getName());
}

bool Animator::isModelAnimating(const char *modelName) {
	AnimRecord *record = g_engine->getApp()->getAnimator()->findRecordByModelName(modelName);
	return isAnimRecordRunning(record);
}

void Animator::addActor(Actor *actor) {
	if (!_actors.appendReportingDuplicate(actor, true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted to insert duplicate actor: %s", actor->getName());
	}

	if (!actor->getType())
		g_engine->getCurrentScene()->setEgo(actor);
}

void Animator::clearActors() {
	clearRecordActors();
	_actors.clear();
}

void Animator::clearRecordActors() {
	for (int32 i = 0; i < _curAnims.getCount(); i++)
		static_cast<AnimRecord *>(*_curAnims.elementAt(i))->clearActors();
}

Actor *Animator::findActorByName(const char *name) {
	for (uint32 i = 0; i < _actors.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_actors[i]->getWalker()->getCharacterData()->modelName.c_str(), name))
			return _actors[i];
	}

	return nullptr;
}

Actor *Animator::findActorById(int id) {
	for (uint32 i = 0; i < _actors.size(); i++) {
		if (_actors[i]->getNoun() == id)
			return _actors[i];
	}

	return nullptr;
}

Actor *Animator::getNextActor(Actor *actor) {
	uint32 index = 0;
	while (index < _actors.size() && _actors[index] != actor)
		index++;

	if (index >= _actors.size()) {
		warning("Animator::getNextActor(): the actor is not in the list");
		return _actors.empty() ? nullptr : _actors[0];
	}

	index++;

	if (index == _actors.size())
		index = 0;

	return _actors[index];
}

Actor *Animator::getPrevActor(Actor *actor) {
	uint32 index = 0;
	while (index < _actors.size() && _actors[index] != actor)
		index++;

	if (index >= _actors.size()) {
		warning("Animator::getPrevActor(): the actor is not in the list");
		return _actors.empty() ? nullptr : _actors[0];
	}

	if (index == 0)
		index = _actors.size();

	return _actors[index - 1];
}

AnimRecord *Animator::findRecordByActor(Actor *actor) {
	int index = _curAnims.indexOfActor(actor);
	if (index == -1)
		return nullptr;

	return static_cast<AnimRecord *>(*_curAnims.elementAt(index));
}

AnimRecord *Animator::findRecordByModelName(const char *modelName) {
	int index = _curAnims.indexOfModelName(modelName);
	if (index == -1)
		return nullptr;

	return static_cast<AnimRecord *>(*_curAnims.elementAt(index));
}

AnimRecord *Animator::findRecordByHandle(int handle) {
	int index = _curAnims.indexOfHandle(handle);
	if (index == -1)
		return nullptr;

	return static_cast<AnimRecord *>(*_curAnims.elementAt(index));
}

void Animator::dump(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("current actors:\n");
	scope.indent();

	for (uint32 i = 0; i < _actors.size(); i++)
		scope.print("%s\n", _actors[i]->getName());

	scope.unindent();
	scope.print("currently active animations:\n");

	int32 count = _curAnims.getCount();
	for (int32 i = 0; i < count; i++) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(i));
		if (record) {
			scope.print("%d:\n", i);
			scope.indent();
			record->dump(&scope);
			scope.unindent();
		}
	}
}

void Animator::update(uint32 now) {
	for (uint32 i = 0; i < _actors.size(); i++)
		_actors[i]->update(now);
}

void Animator::onNotifyTarget(int code) {
	int index = _curAnims.indexOfId(code);
	if (index == -1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Error: unknown notify code %d in animator.", code);
	} else {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));

		record->handleNotify();

		if (record->getWaitState() == 3)
			destroyRecord(record);
	}
}

void Animator::destroyRecord(AnimRecord *record) {
	delete record;
	_curAnims.removeElement(record);
}

void Animator::stopAnimOrMorph(bool isMorph, int handle, int skipMask, bool fireNotify) {
	if (isMorph)
		g_engine->stopMorph(handle, 0);
	else
		g_engine->stopAnim(handle, skipMask, 0);

	int index = _curAnims.indexOfHandleAndType(handle, isMorph);
	if (index >= 0) {
		AnimRecord *record = static_cast<AnimRecord *>(*_curAnims.elementAt(index));

		record->stop(fireNotify);

		Notify notify(static_cast<GNotifyTarget *>(this), record->getId());

		g_engine->cancelNotify(&notify);
		destroyRecord(record);
	}
}

} // End of namespace Gk3
