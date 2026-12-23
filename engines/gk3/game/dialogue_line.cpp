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

#include "gk3/gk3.h"
#include "gk3/game/actor.h"
#include "gk3/game/animator.h"
#include "gk3/game/dialogue_line.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DialogueLine::DialogueLine(const Common::String &lineId, const Notify *externalNotify, bool doFidgets) {
	_line = lineId;
	_doFidgets = doFidgets;
	_actor = nullptr;
	_noun = 0;
	_externalNotify.assignFrom(externalNotify);
	_externalNotify.setAutoSend(false);
	_captionHandle = 0;
}

DialogueLine::DialogueLine(int dynamicCtor) : GNotifyTarget(dynamicCtor) {
	_actor = nullptr;
	_noun = 0;
	_doFidgets = false;
	_captionHandle = 0;
}

DialogueLine::~DialogueLine() {
	if (_actor && _doFidgets)
		_actor->queueFidget(1);

	if (_captionHandle)
		g_engine->getApp()->getLayerMgr()->getCaptionMgr()->startCaptionTimer(_captionHandle, 1000, true);

	_externalNotify.postAndAssign(nullptr);
}

DialogueLine *DialogueLine::createInstance() {
	return new DialogueLine(0);
}

void DialogueLine::serializeFieldsCallback(DialogueLine *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DialogueLine::serializeFields(Persist *persist, int version) {
	const int defaultNounNone = 0;
	const bool defaultFalse = false;
	const uint32 defaultZeroUnsigned = 0;

	Persist::persistString(persist, "mLine", &_line);
	persist->persistInstanceReference("mActor", (void **)&_actor, ClassInfo::findByName("Actor"));
	persist->persistNounText("mNoun", &_noun, &defaultNounNone);
	Persist::persistBool(persist, "mbDoFidgets", &_doFidgets, &defaultFalse);
	_externalNotify.persist(persist, "mExternalNotify");
	Persist::persistValue(persist, "mCaptionHandle", &_captionHandle, &defaultZeroUnsigned);
}

bool DialogueLine::start() {
	Animator *animator = g_engine->getApp()->getAnimator();
	int anim = g_engine->loadAnimHandle(_line.c_str(), 2, 0);
	Notify lineNotify(this, 1);
	return animator->startAnim(anim, false, &lineNotify, false, false, false);
}

void DialogueLine::stop() {
	int anim = g_engine->loadAnimHandle(_line.c_str(), 2, 0);

	g_engine->getApp()->getAnimator()->stopAnim(anim, 0xFFFF, false);
	_actor = nullptr;
}

void DialogueLine::onNotifyTarget(int code) {
	_externalNotify.postAndClear();
	g_engine->getApp()->getDialogueMgr()->removeLine(this);
}

void DialogueLine::sendExternalNotify() {
	_externalNotify.postAndClear();
}

void DialogueLine::setSpeaker(int noun, Actor *actor) {
	_noun = noun;
	_actor = actor;

	if (actor && _doFidgets)
		actor->queueFidget(2);
}

void DialogueLine::setCaption(const char *text) {
	int speaker = 0;

	if (_actor) {
		speaker = _actor->getNoun();
	} else {
		speaker = _noun;
		if (!speaker)
			speaker = g_engine->getApp()->getStageMgr()->getEgo();
	}

	_captionHandle = g_engine->getApp()->getLayerMgr()->getCaptionMgr()->addCaption(text, speaker);
}

bool DialogueLine::isSameLine(const DialogueLine *other) const {
	return Gk3Engine::stringsEqualIgnoreCase(_line.c_str(), other->_line.c_str());
}

} // End of namespace Gk3
