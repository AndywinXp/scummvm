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
#include "gk3/anim/g_anim_events_x_lip_synch.h"
#include "gk3/anim/g_anim_mouth_events.h"
#include "gk3/anim/g_anim_sound_event.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/interface/app.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const uint32 kMouthSilenceThreshold = 0x1000;
static const uint32 kMouthChangeIntervalMs = 200;
static const byte kRandomMouthTable[] = { 4, 5, 5, 6, 7, 7, 7 };
static const int32 kRandomMouthTableCount = 7;

GAnimMouthEvents::GAnimMouthEvents(int actorId) : GAnimEventsXDerived(0, kAnimEventFlagUpdate | kAnimEventFlagStop, kAnimEventXSpeakerCaption), _currentEvent(0), _lastTimeMs(0), _currentMouth(0), _actorId(actorId), _ownerAnim(nullptr), _soundHandle(0), _soundLookupFailed(false), _endTimeMs(0) {
	for (int i = 0; i < 8; i++)
		_mouthNames.push_back(Common::String::format("Mouth%02d", i));
}

GAnimMouthEvents::GAnimMouthEvents(const GAnimMouthEvents *source) : GAnimEventsXDerived(0, kAnimEventFlagUpdate | kAnimEventFlagStop, kAnimEventXSpeakerCaption), _currentEvent(0), _lastTimeMs(0), _currentMouth(0), _actorId(0), _ownerAnim(nullptr), _soundHandle(0), _soundLookupFailed(false), _endTimeMs(0) {
}

GAnimEventsX *GAnimMouthEvents::clone(GAnim *anim) {
	return new GAnimMouthEvents(this);
}

void GAnimMouthEvents::setEndTimeFromFrames(int32 frames) {
	_endTimeMs = (uint32)((double)frames * 66.666664 + 0.5);
}

uint32 GAnimMouthEvents::mouthIndexFromName(const Common::String &name) {
	for (uint i = 0; i < _mouthNames.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_mouthNames[i].c_str(), name.c_str()))
			return i;
	}

	_mouthNames.push_back(name);
	return _mouthNames.size() - 1;
}

void GAnimMouthEvents::addMouthEvent(const GAnimEventsXLipSynch *lipSynch) {
	GAnimMouthEvent mouthEvent;

	mouthEvent.timeMs = (uint32)((double)lipSynch->getFrame() * 66.666664 + 0.5);
	mouthEvent.mouthIndex = mouthIndexFromName(lipSynch->getMouthShapeName());
	_events.push_back(mouthEvent);
}

bool GAnimMouthEvents::collectItem(GAnimEventsX *event, void *list) {
	static_cast<Common::Array<GAnimSoundEvent *> *>(list)->push_back(static_cast<GAnimSoundEvent *>(event));
	return true;
}

void GAnimMouthEvents::sortMouthEvents() {
	for (uint i = 1; i < _events.size(); i++) {
		GAnimMouthEvent current = _events[i];
		uint position = i;
		while (position > 0 && current.timeMs < _events[position - 1].timeMs) {
			_events[position] = _events[position - 1];
			position--;
		}

		_events[position] = current;
	}
}

void GAnimMouthEvents::execute(GAnim *anim) {
	sortMouthEvents();
	_lastTimeMs = 0;
	_currentEvent = 0;
	_ownerAnim = anim;
	resolveSoundHandle();
}

void GAnimMouthEvents::stop() {
	GAnimEventsX::stop();

	Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
	if (actor && _mouthNames.size() != 0 && actor->isFaceAttached())
		actor->getFace()->getMouth()->setMouthShape(_mouthNames[0].c_str());
}

void GAnimMouthEvents::resolveSoundHandle() {
	if (_ownerAnim) {
		Common::Array<GAnimSoundEvent *> soundEvents;
		GAnimSoundEvent *found = nullptr;

		_ownerAnim->forEachEvent(collectItem, kAnimEventSound, &soundEvents);
		if (soundEvents.size() == 1) {
			found = soundEvents[0];
		} else if (soundEvents.size() > 1) {
			for (uint i = 0; i < soundEvents.size(); i++) {
				const char *extension = strrchr(soundEvents[i]->getSoundName(), '.');
				if (extension && scumm_stricmp(extension + 1, "wav")) {
					found = soundEvents[i];
					break;
				}
			}
		}

		if (found)
			_soundHandle = found->getSoundHandle();
		else
			_soundLookupFailed = true;
	}
}

const Common::String *GAnimMouthEvents::selectMouth(uint32 playedMs, uint32 amplitude) {
	int32 currentMouth = _currentMouth;

	if (!playedMs) {
		currentMouth = 0;
	} else if (_events.size() != 0) {
		if (playedMs < _lastTimeMs)
			_currentEvent = 0;

		for (uint32 i = _currentEvent; i < _events.size() && _events[i].timeMs <= playedMs; i++)
			currentMouth = _events[i].mouthIndex;
	} else if (amplitude < kMouthSilenceThreshold) {
		currentMouth = 0;
	} else if (!currentMouth || playedMs - _lastTimeMs >= kMouthChangeIntervalMs) {
		for (int attempt = 0; attempt < 3; attempt++) {
			currentMouth = kRandomMouthTable[(int32)((double)g_engine->getRandomValue() * 0.000030518509 * (double)kRandomMouthTableCount)];
			if (currentMouth != _currentMouth)
				break;
		}

		_lastTimeMs = playedMs;
	}

	_currentMouth = currentMouth;

	if (currentMouth < 0 || (uint)currentMouth >= _mouthNames.size()) {
		warning("GAnimMouthEvents::selectMouth(): mouth index %d is out of range", currentMouth);
		return nullptr;
	}

	return &_mouthNames[currentMouth];
}

void GAnimMouthEvents::update(int32 frame) {
	if (_ownerAnim) {
		Actor *actor = g_engine->getApp()->getAnimator()->findActorById(_actorId);
		if (actor) {
			if (!_soundHandle && !_soundLookupFailed)
				resolveSoundHandle();

			int32 playedMs = 0;
			uint32 amplitude = 0;

			if (_soundHandle) {
				g_engine->getSoundMgr()->getSoundPlayInfo(_soundHandle, &playedMs, &amplitude);
			} else {
				playedMs = frame * _ownerAnim->getFrameRate();
				amplitude = (uint32)((double)g_engine->getRandomValue() * 0.000030518509 * 65536.0);
			}

			const Common::String *mouthName = selectMouth(playedMs, amplitude);
			if (mouthName && actor->isFaceAttached())
				actor->getFace()->getMouth()->setMouthShape(mouthName->c_str());

			if ((uint32)playedMs >= _endTimeMs) {
				g_engine->getApp()->getDialogueMgr()->performCue(_ownerAnim->getName());
				_endTimeMs = 0xFFFFFFFF;
			}
		}
	}
}

void GAnimMouthEvents::preload() {
}

void GAnimMouthEvents::acquire() {
}

void GAnimMouthEvents::release() {
}

} // End of namespace Gk3
