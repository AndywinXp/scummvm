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

#include "common/system.h"
#include "common/textconsole.h"

#include "audio/mixer.h"

#include "gk3/gk3.h"
#include "gk3/sound/gd_sound.h"
#include "gk3/sound/gd_sound_mgr.h"
#include "gk3/sound/sound_list.h"
#include "gk3/sound/sound_resource.h"
#include "gk3/sound/sound_source.h"

namespace Gk3 {

GDSoundMgr::GDSoundMgr() : GSoundMgr(), _dumpSoundCache(false) {
}

GDSoundMgr::~GDSoundMgr() {
	shutdown();
}

bool GDSoundMgr::initialize() {
	Audio::Mixer *mixer = g_system->getMixer();

	if (!mixer || !mixer->isReady()) {
		warning("GDSoundMgr::initialize(): sound initialization failed, attempt %d of %d: the audio mixer is not ready", _initAttempts, 25);
		return false;
	}

	_thread.start();
	return true;
}

GSound *GDSoundMgr::createSound(int channelType, const char *name, bool positional) {
	GDSound *sound = new GDSound(channelType);

	if (sound->load(name)) {
		bool hardware = false;

		if (sound->prepare(hardware)) {
			if (positional && !hardware)
				sound->setPositionMode(2);

			return sound;
		}
	}

	delete sound;
	return nullptr;
}

void GDSoundMgr::updateListener() {
	_soundList->updateSoftware3D();
}

void GDSoundMgr::preload(const char *name, int positional, bool decode) {
	SoundSource source;

	if (source.open(name) && decode)
		source.decodeToMemory();
}

void GDSoundMgr::update() {
	if (_initialized)
		_thread.tick(this);

	GSoundMgr::update();
}

void GDSoundMgr::dump() {
	GSoundMgr::dump();

	if (_dumpSoundCache)
		SoundResource::dumpCache();
}

} // End of namespace Gk3
