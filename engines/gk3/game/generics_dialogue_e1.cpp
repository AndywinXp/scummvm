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
#include "gk3/anim/g_anim_events_x.h"
#include "gk3/base/notify.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_base.h"
#include "gk3/game/animator.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

int Generics::addCaptionDefault(const char *captionText) {
	Gk3Engine::getCaptionMgr()->addCaption(captionText, 0);
	return 0;
}

int Generics::addCaptionEgo(const char *captionText) {
	int noun = 0;
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Generics::addCaptionEgo(): there is no current scene");
	} else if (scene->getEgo()) {
		noun = scene->getEgo()->getNoun();
	}

	Gk3Engine::getCaptionMgr()->addCaption(captionText, noun);
	return 0;
}

int Generics::addCaptionVoiceOver(const char *captionText) {
	Gk3Engine::getCaptionMgr()->addCaption(captionText, 1289);
	return 0;
}

int Generics::animEvent(const char *eventType, const char *eventData) {
	int result = 1;
	uint32 length = strlen(eventData);
	char *data = new char[length + 1];
	Common::strlcpy(data, eventData, length + 1);

	GAnimEventsX *event = AnimBase::createEventFromEntry(0, "[GK3]", eventType, data, -1, nullptr);
	if (event) {
		event->execute(nullptr);
		result = 0;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::animEvent(): unable to create event - bad data or type");
	}

	delete[] data;
	delete event;
	return result;
}

int Generics::clearCaptionText() {
	Gk3Engine::getCaptionMgr()->removeAllCaptions();
	return 0;
}

int Generics::continueDialogue(int preload, const Notify *waitHandle, int numLines, int withFidgets) {
	if (preload) {
		int index = 0;

		if (numLines > 0) {
			while (true) {
				Common::String lineId = g_engine->getApp()->getDialogueMgr()->makeLineId(_lastDialogue.c_str());
				Common::String fileName = lineId + ".yak";
				if (!g_engine->getFileMgr()->resourceExists(fileName.c_str()))
					break;

				int status = preloadFile(fileName.c_str(), "");
				if (status)
					return status;

				if (!DialogueMgr::advanceLineId(&_lastDialogue, 1))
					break;

				if (++index >= numLines)
					return 0;
			}
		}
	} else {
		Notify notify(waitHandle);
		g_engine->getApp()->getDialogueMgr()->continueDialogue(&notify, numLines, withFidgets);
	}

	return 0;
}

int Generics::dumpAnimator() {
	int status = 1;

	if (Gk3Engine::hasAnimator()) {
		status = 0;
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping Animator...\n\n");
		g_engine->getApp()->getAnimator()->dump(&scope);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpAnimator(): cannot dump animator - animator does not exist");
	}

	return status;
}

bool Generics::setAnimInterpolationEnabled(GAnim *anim, void *argument) {
	anim->setInterpolationEnabled(*(const bool *)argument);
	return true;
}

bool Generics::isInterpolationEnabled() {
	return g_engine->getAnimInterpolationEnabled();
}

int Generics::setInterpolationEnabled(int enabled) {
	g_engine->setAnimInterpolationEnabled(enabled != 0);

	bool value = (uint8)enabled != 0;
	g_engine->forEachAnim(setAnimInterpolationEnabled, &value);

	Scene *scene = g_engine->getCurrentScene();
	if (scene) {
		StdDeque<Actor *> &actors = scene->getSceneData()->getActors();
		for (uint32 i = 0; i < actors.size(); i++)
			actors[i]->getWalker()->setInterpolationEnabled(enabled != 0);
	}

	return 0;
}

int Generics::endConversation(const Notify *waitHandle) {
	if (!waitHandle && Gk3Engine::isDeveloperMode())
		warning("Generics::endConversation(): EndConversation() should be called with a wait");

	Notify notify(waitHandle);
	g_engine->getApp()->getDialogueMgr()->endConversation(&notify);
	return 0;
}

int Generics::setConversation(const Notify *waitHandle, const char *conversationName) {
	Common::String name = conversationName;
	Notify notify(waitHandle);
	DialogueMgr::startConversation(name, &notify);
	return 0;
}

int Generics::startAnimationCommon(int preload, const Notify *waitHandle, int animKind, int loop, int moveAllowed, const char *animationName) {
	int anim = Gk3Engine::getAnimationHandleByName(animationName, animKind);
	if (!anim)
		return 1;

	if (preload) {
		g_engine->getAnim(anim)->load();
		return 0;
	}

	Notify notify(waitHandle);
	if (g_engine->getApp()->getAnimator()->startAnim(anim, (uint8)loop != 0, &notify, moveAllowed, 1, 0))
		return 0;

	return 1;
}

int Generics::startDialogue(int preload, const Notify *waitHandle, const char *licensePlate, int numLines, int withFidgets) {
	if (preload) {
		_lastDialogue = licensePlate;
		int index = 0;

		if (numLines > 0) {
			while (true) {
				Common::String lineId = g_engine->getApp()->getDialogueMgr()->makeLineId(_lastDialogue.c_str());
				Common::String fileName = lineId + ".yak";
				int status = preloadFile(fileName.c_str(), "");
				if (status)
					return status;

				if (!DialogueMgr::advanceLineId(&_lastDialogue, 1))
					break;

				if (++index >= numLines)
					return 0;
			}
		}
	} else {
		Notify notify(waitHandle);
		g_engine->getApp()->getDialogueMgr()->playDialogue(licensePlate, &notify, numLines, withFidgets);
	}

	return 0;
}

int Generics::startMom(int preload, const Notify *waitHandle, const char *momAnimationName) {
	Common::String name = Common::String::format("%c%s", g_engine->getRegistry()->getLanguageLetter(), momAnimationName);
	return startAnimationCommon(preload, waitHandle, 1, 0, 0, name.c_str());
}

int Generics::startMorphAnimation(int preload, const Notify *waitHandle, const char *animationName, int animStartFrame, int morphFrames) {
	int anim = g_engine->loadAnimHandle(animationName, -1, 0);
	GAnim *animation = g_engine->getAnim(anim);
	if (!animation) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::startMorphAnimation(): animation '%s' does not exist, cannot morph", animationName);

		return 1;
	}

	animation->touch();

	if (animStartFrame >= animation->getNumFrames()) {
		animation->touch();

		if (Gk3Engine::isDeveloperMode())
			warning("Generics::startMorphAnimation(): starting frame of anim for morph is less than the total number of frames in the anim (asked for %d, total is %d)", morphFrames, animation->getNumFrames());

		return 1;
	}

	if (morphFrames <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::startMorphAnimation(): morph frames must be > 0 (value of %d is invalid)", morphFrames);

		return 1;
	}

	if (preload) {
		animation->load();
		return 0;
	}

	Notify notify(waitHandle);
	if (g_engine->getApp()->getAnimator()->startMorph(anim, animStartFrame, morphFrames, &notify))
		return 0;

	return 1;
}

int Generics::startVoiceOver(int preload, const Notify *waitHandle, const char *licensePlate, int numLines) {
	return startDialogue(preload, waitHandle, licensePlate, numLines, 1);
}

int Generics::startYak(int preload, const Notify *waitHandle, const char *yakAnimationName) {
	return startAnimationCommon(preload, waitHandle, 2, 0, 0, yakAnimationName);
}

int Generics::stopAllAnimations() {
	g_engine->getApp()->getAnimator()->stopAllAnims(0xFFFF, 1);
	return 0;
}

int Generics::stopAllMorphAnimations() {
	g_engine->getApp()->getAnimator()->stopAllMorphs(1);
	return 0;
}

int Generics::stopAnimation(const char *animationName) {
	int anim = g_engine->loadAnimHandle(animationName, -1, 0);
	g_engine->getApp()->getAnimator()->stopAnim(anim, 0xFFFF, 1);
	return 0;
}

int Generics::stopMorphAnimation(const char *animationName) {
	int anim = g_engine->loadAnimHandle(animationName, -1, 0);
	g_engine->getApp()->getAnimator()->stopMorph(anim, 1);
	return 0;
}

} // End of namespace Gk3
