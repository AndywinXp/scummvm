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
#include "gk3/graphics/g_morph.h"
#include "gk3/graphics/g_resource.h"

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
	GAnim *animation = getAnim(anim);
	int32 count = _effectTable->getCount();
	GMorph *morph = new GMorph(animation, targetFrame, frameCount, nullptr);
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

} // End of namespace Gk3
