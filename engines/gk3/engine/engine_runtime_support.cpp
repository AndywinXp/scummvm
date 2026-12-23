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
#include "gk3/engine/engine_notify_target.h"
#include "gk3/engine/g_pause_cookie.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/resources/barn_file_mgr.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

void EngineNotifyTarget::onNotifyTarget(int code) {
	g_engine->onDiscChange(code);
}

int Gk3Engine::getNotifyHandle() const {
	return _notifyTarget->getHandle();
}

void Gk3Engine::onDiscChange(int code) {
	if (code == 0)
		_barnFileMgr->rescanBarns();
}

void Gk3Engine::pauseAnimsAndSounds(GPauseCookie *cookie) {
	if (!cookie)
		return;

	if (_animTable) {
		int32 count = _animTable->getCount();
		for (int32 i = 0; i < count; i++) {
			GAnim *anim = (GAnim *)*_animTable->elementAt(i);
			if (!anim || !anim->isLoaded())
				continue;

			uint32 flags = anim->getFlags();
			if ((flags & kAnimFlagPlaying) == 0 || (flags & (kAnimFlagPaused | kAnimFlagOwnerAdvances)) != 0)
				continue;

			int handle = makeResourceHandle(anim, i);
			if (!cookie->shouldPauseAnim(handle))
				continue;

			if (cookie->getStopInstead())
				anim->stop(0, 0);
			else
				anim->pause();

			cookie->getAnims().push_back(handle);
		}
	}

	if (!_soundMgr)
		return;

	_pausingCookie = cookie;

	if (cookie->getStopInstead())
		_soundMgr->removeMatching(collectPausedSound, 0, false);
	else
		_soundMgr->pauseMatching(collectPausedSound, 0);

	_pausingCookie = nullptr;
	_soundMgr->update();
}

void Gk3Engine::resumeAnimsAndSounds(GPauseCookie *cookie) {
	if (!cookie)
		return;

	Common::Array<int> &anims = cookie->getAnims();
	for (uint32 i = 0; i < anims.size(); i++) {
		if (anims[i] && cookie->shouldResumeAnim(anims[i]))
			resumeAnim((uint16)anims[i]);
	}

	anims.clear();

	Common::Array<int> &sounds = cookie->getPausedSoundHandles();
	for (uint32 i = 0; i < sounds.size(); i++) {
		if (!sounds[i] || !cookie->shouldResumeSound(sounds[i]))
			continue;

		if (!_soundMgr) {
			warning("Gk3Engine::resumeAnimsAndSounds(): there is no sound manager");
			break;
		}

		_soundMgr->resumeSound(sounds[i]);
	}

	sounds.clear();
	setLastUpdateTime(getTime());
}

bool Gk3Engine::collectPausedSound(int soundHandle, int userData) {
	GPauseCookie *cookie = g_engine->_pausingCookie;
	if (!cookie) {
		warning("Gk3Engine::collectPausedSound(): no pause is in progress");
		return false;
	}

	if (g_engine->_soundMgr->isSoundPaused(soundHandle))
		return false;

	if (!cookie->shouldPause(soundHandle))
		return false;

	cookie->getPausedSoundHandles().push_back(soundHandle);
	return true;
}

void Gk3Engine::splitFileExtension(const char *path, Common::String *baseName, Common::String *extension) {
	*baseName = path;

	uint32 position = baseName->findLastOf('.');
	if (position != Common::String::npos) {
		*extension = baseName->substr(position);
		baseName->erase(position);
	}
}

} // End of namespace Gk3
