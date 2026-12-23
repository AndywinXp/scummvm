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
#include "gk3/anim/anim_type_registry.h"
#include "gk3/anim/g_anim.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_morph.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/interface/app.h"

namespace Gk3 {

AnimTypeRegistry *Gk3Engine::getAnimTypeRegistry() {
	if (!_animTypeRegistry)
		_animTypeRegistry = new AnimTypeRegistry();

	return _animTypeRegistry;
}

int Gk3Engine::loadAnimHandle(const char *name, int factoryId, int loadNow) {
	int32 index;
	GAnim *anim = (GAnim *)_animTable->findByName(name, &index);
	if (!anim) {
		anim = getAnimTypeRegistry()->create(name, factoryId, 0);

		if (index == -1)
			index = _animTable->add(anim);
		else
			_animTable->setAtGrow(index, anim);
	}

	if (loadNow)
		anim->load();

	return makeResourceHandle(anim, index);
}

void Gk3Engine::startMorph(int anim, int32 targetFrame, int32 frameCount, const Notify *notify) {
	startMorph(getAnim(anim), targetFrame, frameCount, nullptr, notify);
}

void Gk3Engine::updateResources(uint32 elapsed) {
	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GAnim *anim = (GAnim *)*_animTable->elementAt(i);
		if (anim) {
			uint32 flags = anim->getFlags();
			if ((flags & kAnimFlagPlaying) != 0 && (flags & (kAnimFlagPaused | kAnimFlagOwnerAdvances)) == 0)
				anim->advance(elapsed, 0);
		}
	}

	for (int32 i = 0; i < _effectTable->getCount(); i++) {
		GMorph *morph = (GMorph *)*_effectTable->elementAt(i);
		if (morph) {
			if (morph->_currentFrame < morph->_frameCount - 1)
				morph->advance(elapsed);

			if (morph->_currentFrame >= morph->_frameCount - 1) {
				delete morph;
				_effectTable->setAtGrow(i, nullptr);
			}
		}
	}
}

void Gk3Engine::resumeAnim(uint16 handle) {
	GAnim *anim = getAnim(handle);
	if (!anim) {
		warning("Gk3Engine::resumeAnim(): the animation %u does not exist", handle);
		return;
	}

	anim->resume();
}

void Gk3Engine::onIllegalAnimNotify(int anim, int32 frame, const char *text) {
	for (uint32 i = 0; i < _reportedAnimNotifyIds.size(); i++) {
		if (_reportedAnimNotifyIds[i] == anim)
			return;
	}

	_reportedAnimNotifyIds.push_back(anim);

	if (getExecutableMode() == kExecutableModeRelease)
		warning("Illegal .anm notify on frame %d in anim %s: '%s'.", frame, getAnim(anim)->getName(), text);
}

bool Gk3Engine::isInFatalError() const {
	return _inFatalError != 0;
}

bool Gk3Engine::hasAnimator() {
	return hasApp() && g_engine->getApp()->getAnimator();
}

int Gk3Engine::createAnim(const char *name, int factoryId) {
	GAnim *anim = getAnimTypeRegistry()->create(name, factoryId, 0);

	anim->GResource::load();
	anim->touch();
	anim->setFrameRate(_frameRate);
	anim->setFlags(anim->getFlags() & ~kAnimFlagEventsOffWhileParsing);
	anim->touch();
	anim->setNumFrames(0);
	anim->lock();

	int32 index = _animTable->add(anim);
	return makeResourceHandle(anim, index);
}

void Gk3Engine::initAnimModel(int anim, int model) {
	GAnim *animation = getAnim(anim);
	GModel *modelObject = nullptr;

	if (model)
		modelObject = getModel(model);

	animation->initModel(modelObject);
}

void Gk3Engine::getAnimName(int anim, char *buffer, int32 size) {
	copyStringTruncating(buffer, getAnim(anim)->getName(), size, -1);
}

int Gk3Engine::lockAnim(int anim) {
	return getAnim(anim)->lock();
}

int Gk3Engine::unlockAnim(int anim) {
	return getAnim(anim)->unlock();
}

void Gk3Engine::unloadAnimIfUnlocked(int anim) {
	GAnim *animation = getAnim(anim);
	if (animation->getLockCount() <= 0)
		animation->unload();
}

void Gk3Engine::playAnim(int anim, int loop, const Notify *notify) {
	GAnim *animation = getAnim(anim);

	animation->play(loop, notify);
	animation->setFlags(animation->getFlags() & ~kAnimFlagOwnerAdvances);
}

void Gk3Engine::stopAnim(int anim, int skipMask, int keepNotify) {
	getAnim(anim)->stop(skipMask, keepNotify);
}

void Gk3Engine::stopAllAnims(int skipMask, int keepNotify) {
	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GAnim *anim = (GAnim *)*_animTable->elementAt(i);
		if (anim && (anim->getFlags() & kAnimFlagOwnerAdvances) == 0)
			anim->stop(skipMask, keepNotify);
	}
}

void Gk3Engine::addAnimNotifyRecord(int anim, int32 frame, const Notify *notify) {
	getAnim(anim)->addNotifyRecord(frame, notify);
}

void Gk3Engine::addAnimNotify(int anim, int32 frame, const char *text) {
	getAnim(anim)->addNotify(frame, text);
}

void Gk3Engine::getAnimActionTargets(int anim, PtrArray *modelNames, PtrArray *kinds) {
	getAnim(anim)->getActionTargets(modelNames, kinds);
}

void Gk3Engine::getAnimActionTransform(int anim, Matrix4x3 *outTransform, const char *actionName, int32 frame, int mesh) {
	getAnim(anim)->getActionTransform(outTransform, actionName, frame, mesh);
}

void Gk3Engine::getAnimModelActionTransform(int anim, Matrix4x3 *outTransform, int model, int32 frame, int mesh) {
	GModel *modelObject = getModel(model);

	getAnim(anim)->getModelActionTransform(outTransform, modelObject, frame, mesh);
}

bool Gk3Engine::isAnimStopped(int anim) {
	return (getAnim(anim)->getFlags() & kAnimFlagPlaying) == 0;
}

bool Gk3Engine::isAnimPaused(int anim) {
	return (getAnim(anim)->getFlags() & kAnimFlagPaused) != 0;
}

int32 Gk3Engine::getAnimFrame(int anim, int32 *outNumFrames) {
	GAnim *animation = getAnim(anim);

	if (outNumFrames) {
		animation->touch();
		*outNumFrames = animation->getNumFrames();
	}

	return animation->getCurFrame();
}

int32 Gk3Engine::addAnimAction(int anim, int32 frame, const char *actionName, const Matrix4x3 *transform, bool absolute) {
	return getAnim(anim)->addAction(frame, actionName, transform, absolute);
}

void Gk3Engine::addAnimEvent(int anim, GAnimEventsX *event) {
	getAnim(anim)->addEvent(event);
}

void Gk3Engine::addAnimSound(int anim, int32 frame, int channelType, const char *name, int volume) {
	GAnim *animation = getAnim(anim);
	Vec3 position = Vec3::zero;

	animation->addSound(frame, channelType, name, volume, false, &position, 0, 0.0f, 0.0f);
}

void Gk3Engine::addAnimSoundOnModel(int anim, int32 frame, int channelType, const char *name, int volume, int model, const Vec3 *offset, float minDistance, float maxDistance) {
	getAnim(anim)->addSound(frame, channelType, name, volume, true, offset, model, minDistance, maxDistance);
}

void Gk3Engine::addAnimSoundAtPoint(int anim, int32 frame, int channelType, const char *name, int volume, const Vec3 *position, float minDistance, float maxDistance) {
	getAnim(anim)->addSound(frame, channelType, name, volume, true, position, 0, minDistance, maxDistance);
}

void Gk3Engine::addAnimModelTexture(int anim, int32 frame, int model, int mesh, int group, int texture) {
	getAnim(anim)->addModelTexture(frame, model, mesh, group, texture);
}

void Gk3Engine::addAnimModelVisibility(int anim, int32 frame, int model, int mesh, int group, bool visible) {
	getAnim(anim)->addModelVisibility(frame, model, mesh, group, visible);
}

void Gk3Engine::addAnimSceneTexture(int anim, int32 frame, int scene, const char *modelName, int texture) {
	getAnim(anim)->addSceneTexture(frame, scene, modelName, texture);
}

void Gk3Engine::addAnimSceneVisibility(int anim, int32 frame, int scene, const char *modelName, bool visible) {
	getAnim(anim)->addSceneVisibility(frame, scene, modelName, visible);
}

void Gk3Engine::advanceAnimFrames(int anim, int32 frames, int8 skipMask) {
	getAnim(anim)->advanceFrames(frames, skipMask);
}

void Gk3Engine::advanceAnimToFrame(int anim, int32 frame, int8 skipMask) {
	getAnim(anim)->advanceToFrame(frame, skipMask);
}

void Gk3Engine::setAnimNumFrames(int anim, int32 numFrames) {
	GAnim *animation = getAnim(anim);

	animation->touch();
	animation->setNumFrames(numFrames);
}

void Gk3Engine::unloadUnlockedAnims() {
	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GAnim *anim = (GAnim *)*_animTable->elementAt(i);
		if (anim && anim->getLockCount() <= 0 && (anim->getFlags() & kAnimFlagOwnerAdvances) == 0)
			anim->unload();
	}
}

void Gk3Engine::unloadStaleAnims(uint32 maxAge) {
	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GAnim *anim = (GAnim *)*_animTable->elementAt(i);
		if (anim && anim->isLoaded() && anim->getLockCount() <= 0 && anim->getActionCount() && _frameCounter - anim->getLastUseFrame() > maxAge)
			anim->unload();
	}
}

void Gk3Engine::pauseAnim(int anim) {
	getAnim(anim)->pause();
}

bool Gk3Engine::forEachAnimHandle(AnimHandleCallback callback, void *argument) {
	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GAnim *anim = (GAnim *)*_animTable->elementAt(i);
		if (anim && !callback(makeResourceHandle(anim, i), argument))
			return false;
	}

	return true;
}

bool Gk3Engine::forEachAnim(AnimCallback callback, void *argument) {
	for (int32 i = 0; i < _animTable->getCount(); i++) {
		GAnim *anim = (GAnim *)*_animTable->elementAt(i);
		if (anim && !callback(anim, argument))
			return false;
	}

	return true;
}

GMorph *Gk3Engine::playMorph(int anim, int32 targetFrame, int32 frameCount, const Notify *notify) {
	return playMorph(getAnim(anim), targetFrame, frameCount, nullptr, notify);
}

GMorph *Gk3Engine::playMorph(int anim, int32 targetFrame, int32 frameCount, const Matrix4x3 *transform, const Notify *notify) {
	return playMorph(getAnim(anim), targetFrame, frameCount, transform, notify);
}

GMorph *Gk3Engine::playMorph(GAnim *anim, int32 targetFrame, int32 frameCount, const Notify *notify) {
	return playMorph(anim, targetFrame, frameCount, nullptr, notify);
}

GMorph *Gk3Engine::playMorph(GAnim *anim, int32 targetFrame, int32 frameCount, const Matrix4x3 *transform, const Notify *notify) {
	GMorph *morph = new GMorph(anim, targetFrame, frameCount, transform);

	morph->start(notify);
	return morph;
}

void Gk3Engine::startMorph(int anim, int32 targetFrame, int32 frameCount, const Matrix4x3 *transform, const Notify *notify) {
	startMorph(getAnim(anim), targetFrame, frameCount, transform, notify);
}

void Gk3Engine::startMorph(GAnim *anim, int32 targetFrame, int32 frameCount, const Notify *notify) {
	startMorph(anim, targetFrame, frameCount, nullptr, notify);
}

void Gk3Engine::startMorph(GAnim *anim, int32 targetFrame, int32 frameCount, const Matrix4x3 *transform, const Notify *notify) {
	int32 count = _effectTable->getCount();
	GMorph *morph = new GMorph(anim, targetFrame, frameCount, transform);
	int32 slot = -1;

	for (int32 i = 0; i < count; i++) {
		if (!*_effectTable->elementAt(i)) {
			slot = i;
			break;
		}
	}

	if (slot == -1)
		_effectTable->add(morph);
	else
		_effectTable->setAtGrow(slot, morph);

	morph->start(notify);
}

GMorph *Gk3Engine::findPlayingMorph(int anim) {
	return findPlayingMorph(getAnim(anim));
}

GMorph *Gk3Engine::findPlayingMorph(GAnim *anim) {
	for (int32 i = 0; i < _effectTable->getCount(); i++) {
		GMorph *morph = (GMorph *)*_effectTable->elementAt(i);
		if (morph && morph->_anim == anim && morph->_currentFrame < morph->_frameCount - 1)
			return morph;
	}

	return nullptr;
}

void Gk3Engine::stopMorph(int anim, int notify) {
	stopMorph(getAnim(anim), notify);
}

void Gk3Engine::stopMorph(GAnim *anim, int notify) {
	int32 count = _effectTable->getCount();
	for (int32 i = 0; i < count; i++) {
		GMorph *morph = (GMorph *)*_effectTable->elementAt(i);
		if (morph && morph->_anim == anim) {
			morph->finish(notify);
			delete morph;
			_effectTable->setAtGrow(i, nullptr);
		}
	}
}

void Gk3Engine::stopAllMorphs(int notify) {
	int32 count = _effectTable->getCount();
	for (int32 i = 0; i < count; i++) {
		GMorph *morph = (GMorph *)*_effectTable->elementAt(i);
		if (morph)
			morph->finish(notify);
	}

	_effectTable->deleteAll();
}

} // End of namespace Gk3
