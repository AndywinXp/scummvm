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
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_action.h"
#include "gk3/anim/g_anim_events_x_lip_synch.h"
#include "gk3/anim/g_anim_model_texture_event.h"
#include "gk3/anim/g_anim_model_visibility_event.h"
#include "gk3/anim/g_anim_morph_event.h"
#include "gk3/anim/g_anim_mouth_events.h"
#include "gk3/anim/g_anim_notify_event.h"
#include "gk3/anim/g_anim_scene_texture_event.h"
#include "gk3/anim/g_anim_scene_visibility_event.h"
#include "gk3/anim/g_anim_sound_event.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/animator.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_action.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/interface/app.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const uint32 kMouthSilenceThreshold = 0x1000;
static const uint32 kMouthChangeIntervalMs = 200;
static const byte kRandomMouthTable[] = { 4, 5, 5, 6, 7, 7, 7 };
static const int32 kRandomMouthTableCount = 7;

GAnimAction::GAnimAction(int32 frame, GModelAction *action, const Matrix4x3 *transform, bool absolute) : GAnimEventsX(frame, kAnimEventAction, kAnimEventFlagUpdate), _action(action), _anim(nullptr), _absolute(absolute), _hasTransform(false), _active(false) {
	if (transform) {
		_transform = *transform;
		_hasTransform = true;
		_absolute = true;
	} else {
		_transform = Matrix4x3::identity;
	}
}

GAnimAction::GAnimAction(const GAnimAction *source, GAnim *anim) : GAnimEventsX(source->_frame, source->_category, source->_flags) {
	_action = source->_action->clone(nullptr);
	_transform = source->_transform;
	_anim = anim;
	_absolute = source->_absolute;
	_hasTransform = source->_hasTransform;
	_active = source->_active;
}

GAnimAction::~GAnimAction() {
	delete _action;
}

GAnimEventsX *GAnimAction::clone(GAnim *anim) {
	return new GAnimAction(this, anim);
}

void GAnimAction::execute(GAnim *anim) {
	_anim = anim;

	if (_hasTransform)
		_action->getModel()->setTransform(&_transform, -1);

	_active = true;
}

void GAnimAction::update(int32 frame) {
	if (frame < _frame)
		_active = false;

	if (_active)
		_active = _action->applyFrame(frame - _frame);
}

void GAnimAction::acquire() {
	_action->getModel()->lock();
}

void GAnimAction::release() {
	_action->getModel()->unlock();
}

void GAnimAction::preload() {
	g_engine->getFileMgr()->touchViewPages(_action->_frameTableView, 0, 1);
}

void GAnimAction::onAnimStopped(int keepNotify) {
	_active = false;
}

void GAnimAction::applyInterpolated(int32 frame, float fraction) {
	if (frame < _frame)
		_active = false;

	if (_active)
		_action->blendFrame(fraction);
}

GAnimModelTextureEvent::GAnimModelTextureEvent(int32 frame, int model, int mesh, int group, int texture) : GAnimEventsX(frame, kAnimEventModelTexture, 0), _model(model), _mesh(mesh), _group(group), _texture(texture) {
}

GAnimEventsX *GAnimModelTextureEvent::clone(GAnim *anim) {
	return new GAnimModelTextureEvent(_frame, _model, _mesh, _group, _texture);
}

void GAnimModelTextureEvent::execute(GAnim *anim) {
	g_engine->setModelGroupTexture(_model, _mesh, _group, _texture);
}

void GAnimModelTextureEvent::preload() {
	g_engine->getModel(_model)->load();
	g_engine->getTexture(_texture)->load();
}

void GAnimModelTextureEvent::acquire() {
	g_engine->getModel(_model)->lock();
	g_engine->getTexture(_texture)->lock();
}

void GAnimModelTextureEvent::release() {
	g_engine->getModel(_model)->unlock();
	g_engine->getTexture(_texture)->unlock();
}

GModel *GAnimModelTextureEvent::getModel() {
	return g_engine->getModel(_model);
}

GAnimModelVisibilityEvent::GAnimModelVisibilityEvent(int32 frame, int model, int mesh, int group, bool visible) : GAnimEventsX(frame, kAnimEventModelVisibility, 0), _model(model), _mesh(mesh), _group(group), _visible(visible) {
}

GAnimEventsX *GAnimModelVisibilityEvent::clone(GAnim *anim) {
	return new GAnimModelVisibilityEvent(_frame, _model, _mesh, _group, _visible);
}

void GAnimModelVisibilityEvent::execute(GAnim *anim) {
	if (_mesh == -1)
		g_engine->setModelVisible(_model, _visible);
	else if (_group == -1)
		g_engine->setMeshVisible(_model, _mesh, _visible);
	else
		g_engine->setMeshGroupVisible(_model, _mesh, _group, _visible);
}

void GAnimModelVisibilityEvent::preload() {
	g_engine->getModel(_model)->load();
}

void GAnimModelVisibilityEvent::acquire() {
	g_engine->getModel(_model)->lock();
}

void GAnimModelVisibilityEvent::release() {
	g_engine->getModel(_model)->unlock();
}

GModel *GAnimModelVisibilityEvent::getModel() {
	return g_engine->getModel(_model);
}

GAnimSceneTextureEvent::GAnimSceneTextureEvent(int32 frame, int scene, const char *modelName, int texture) : GAnimEventsX(frame, kAnimEventSceneTexture, 0), _scene(scene), _texture(texture) {
	Gk3Engine::copyStringTruncating(_modelName, modelName, 32, -1);
}

GAnimEventsX *GAnimSceneTextureEvent::clone(GAnim *anim) {
	return new GAnimSceneTextureEvent(_frame, _scene, _modelName, _texture);
}

void GAnimSceneTextureEvent::execute(GAnim *anim) {
	g_engine->setSceneModelTexture(_scene, _modelName, _texture);
}

void GAnimSceneTextureEvent::preload() {
	g_engine->getScene(_scene)->load();
	g_engine->getTexture(_texture)->load();
}

void GAnimSceneTextureEvent::acquire() {
	g_engine->getScene(_scene)->lock();
	g_engine->getTexture(_texture)->lock();
}

void GAnimSceneTextureEvent::release() {
	g_engine->getScene(_scene)->unlock();
	g_engine->getTexture(_texture)->unlock();
}

GAnimSceneVisibilityEvent::GAnimSceneVisibilityEvent(int32 frame, int scene, const char *modelName, bool visible) : GAnimEventsX(frame, kAnimEventSceneVisibility, 0), _scene(scene), _visible(visible) {
	Gk3Engine::copyStringTruncating(_modelName, modelName, 32, -1);
}

GAnimEventsX *GAnimSceneVisibilityEvent::clone(GAnim *anim) {
	return new GAnimSceneVisibilityEvent(_frame, _scene, _modelName, _visible);
}

void GAnimSceneVisibilityEvent::execute(GAnim *anim) {
	g_engine->setSceneModelVisible(_scene, _modelName, _visible);
}

void GAnimSceneVisibilityEvent::preload() {
	g_engine->getScene(_scene)->load();
}

void GAnimSceneVisibilityEvent::acquire() {
	g_engine->getScene(_scene)->lock();
}

void GAnimSceneVisibilityEvent::release() {
	g_engine->getScene(_scene)->unlock();
}

GAnimMorphEvent::GAnimMorphEvent(int32 frame, int animHandle, int32 targetFrame, int32 frameCount) : GAnimEventsX(frame, kAnimEventMorph, 0), _animHandle(animHandle), _targetFrame(targetFrame), _frameCount(frameCount), _acquireCount(0) {
}

GAnimEventsX *GAnimMorphEvent::clone(GAnim *anim) {
	return new GAnimMorphEvent(_frame, _animHandle, _targetFrame, _frameCount);
}

void GAnimMorphEvent::execute(GAnim *anim) {
	g_engine->startMorph(_animHandle, _targetFrame, _frameCount, nullptr);
}

void GAnimMorphEvent::preload() {
	g_engine->getAnim(_animHandle)->load();
}

void GAnimMorphEvent::acquire() {
	_acquireCount++;
	if (_acquireCount == 1)
		g_engine->getAnim(_animHandle)->lock();
}

void GAnimMorphEvent::release() {
	_acquireCount--;
	if (_acquireCount == 0)
		g_engine->getAnim(_animHandle)->unlock();
}

GAnimNotifyEvent::GAnimNotifyEvent(int32 frame, int target, int code, const char *text) : GAnimEventsX(frame, kAnimEventNotify, 0), _notify(target, code), _text(nullptr) {
	if (text) {
		uint32 size = strlen(text) + 1;

		_text = new char[size];
		Common::strlcpy(_text, text, size);
	}
}

GAnimNotifyEvent::~GAnimNotifyEvent() {
	delete[] _text;
}

GAnimEventsX *GAnimNotifyEvent::clone(GAnim *anim) {
	return new GAnimNotifyEvent(_frame, _notify.getTarget(), _notify.getCode(), _text);
}

void GAnimNotifyEvent::execute(GAnim *anim) {
	if (_text) {
		int32 curFrame = anim->getCurFrame();
		int animHandle = g_engine->loadAnimHandle(anim->getName(), -1, 0);

		g_engine->onIllegalAnimNotify(animHandle, curFrame, _text);
	} else {
		g_engine->postNotify(&_notify);
	}
}

GAnimSoundEvent::GAnimSoundEvent(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) : GAnimEventsX(frame, kAnimEventSound, kAnimEventFlagPause | kAnimEventFlagResume | kAnimEventFlagAnimStopped), _channelType(channelType), _soundHandle(0), _volume(volume), _positional(positional), _position(*position), _model(model), _minDistance(minDistance), _maxDistance(maxDistance) {
	GResource::copyResourceName(_soundName, &_soundNameLength, name);
}

GAnimEventsX *GAnimSoundEvent::clone(GAnim *anim) {
	return new GAnimSoundEvent(_frame, _channelType, _soundName, _volume, _positional, &_position, _model, _minDistance, _maxDistance);
}

void GAnimSoundEvent::execute(GAnim *anim) {
	GSoundMgr *soundMgr = g_engine->getSoundMgr();
	int priority = 10 * _channelType;

	if (_positional) {
		Vec3 position = _position;

		if (_model) {
			const BoundingBox *bounds = g_engine->getModelBoundingBox(_model);
			Vec3 center;

			center.x = (bounds->max.x + bounds->min.x) * 0.5;
			center.y = (bounds->max.y + bounds->min.y) * 0.5;
			center.z = (bounds->max.z + bounds->min.z) * 0.5;

			position.x += center.x;
			position.y += center.y;
			position.z += center.z;
		}

		_soundHandle = soundMgr->playSound3D(_channelType, _soundName, (float)_volume, false, priority, &position, _minDistance, _maxDistance, nullptr);
	} else {
		_soundHandle = soundMgr->playSound2D(_channelType, _soundName, (float)_volume, false, priority, nullptr);
	}
}

void GAnimSoundEvent::preload() {
	g_engine->getSoundMgr()->preloadSound(_channelType, _soundName, _positional ? 1 : 0, false);

	if (_model)
		g_engine->getModel(_model)->load();
}

void GAnimSoundEvent::pause() {
	if (_soundHandle)
		g_engine->getSoundMgr()->pauseSound(_soundHandle);
}

void GAnimSoundEvent::resume() {
	if (_soundHandle)
		g_engine->getSoundMgr()->resumeSound(_soundHandle);
}

void GAnimSoundEvent::stopSound(bool immediate) {
	if (_soundHandle) {
		GSoundMgr *soundMgr = g_engine->getSoundMgr();

		if (g_engine->isInFatalError()) {
			soundMgr->stopSound(_soundHandle, immediate);
		} else {
			if (!immediate)
				soundMgr->setSoundFinishedNotify(_soundHandle, nullptr);

			soundMgr->fadeSound(_soundHandle, 0.0f, 500, 1, nullptr);
		}
	}
}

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
	_endTimeMs = (uint32)chopAdd(chopMul(frames, 66.666664f), 0.5f);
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

	mouthEvent.timeMs = (uint32)chopAdd(chopMul(lipSynch->getFrame(), 66.666664f), 0.5f);
	mouthEvent.mouthIndex = mouthIndexFromName(lipSynch->getMouthShapeName());
	_events.push_back(mouthEvent);
}

bool GAnimMouthEvents::collectItem(GAnimEventsX *event, void *list) {
	static_cast<Common::Array<GAnimSoundEvent *> *>(list)->insert_at(0, static_cast<GAnimSoundEvent *>(event));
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
