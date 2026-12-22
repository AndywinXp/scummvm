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

#include "common/debug.h"
#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/sound/g_sound.h"
#include "gk3/sound/sound_list.h"

namespace Gk3 {

bool SoundPriority::operator<(const SoundPriority &other) const {
	if (key == other.key) {
		uint32 ownFlags = sound->getFlags();
		uint32 otherFlags = other.sound->getFlags();

		if ((ownFlags & 0x20) != 0 && (otherFlags & 0x20) == 0)
			return true;

		if ((ownFlags & 0x20) == 0 && (otherFlags & 0x20) != 0)
			return false;

		return (signed char)sound->getName()[0] < (signed char)other.sound->getName()[0];
	}

	return key < (double)other.key;
}

SoundList::SoundList() {
}

SoundList::~SoundList() {
	_sounds.clear();
	_pending.clear();
}

void SoundList::add(GSound *sound) {
	_sounds.push_back(sound);
}

void SoundList::clear() {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		delete *it;

	_sounds.clear();
}

void SoundList::removeAll(bool postNotify) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		collected.push_back(*it);

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], postNotify);
}

void SoundList::removeChannel(int channelType) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if ((*it)->getChannelType() == channelType)
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], true);
}

void SoundList::updateSoftware3D() {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (((*it)->getFlags() & 0x44) != 0)
			(*it)->refreshVolume();
	}
}

void SoundList::updateFades(uint32 elapsedMs) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		bool finished = false;

		if (((*it)->getFlags() & 8) != 0)
			finished = (*it)->stepFade(elapsedMs);

		if (finished)
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], true);
}

void SoundList::updateStreams() {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if ((*it)->update())
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], true);
}

void SoundList::pauseAll(int kind) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		(*it)->pause(kind);
}

void SoundList::resumeAll(int kind) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		(*it)->resume(kind);
}

void SoundList::refreshVolumes() {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		(*it)->setVolume((*it)->getVolume());
}

void SoundList::dump() {
	debug("GSoundMgr::Dump: %d active sounds", (int)_sounds.size());

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it)
		debug("%s", (*it)->getName());
}

GSound *SoundList::find(int soundId) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if ((*it)->getId() == soundId)
			return *it;
	}

	return nullptr;
}

int SoundList::findByName(const char *name) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (!scumm_stricmp((*it)->getName(), name))
			return (*it)->getId();
	}

	return 0;
}

int32 SoundList::countHardware3D() {
	int32 count = 0;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (((*it)->getFlags() & 2) != 0)
			count++;
	}

	return count;
}

void SoundList::remove(GSound *sound, bool postNotify) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (*it != sound)
			continue;

		_sounds.erase(it);

		for (uint i = 0; i < _pending.size(); i++) {
			if (_pending[i].first == sound)
				return;
		}

		_pending.push_back(Common::Pair<GSound *, bool>(sound, postNotify));
		return;
	}
}

void SoundList::flushPending(bool silent) {
	for (uint i = 0; i < _pending.size(); i++) {
		GSound *sound = _pending[i].first;
		bool postNotify = silent ? false : _pending[i].second;

		sound->stop(postNotify);
		delete sound;
	}

	_pending.clear();
}

void SoundList::fadeOutMatching(GSoundMgr::SoundPredicate predicate, int userData, int fadeMs) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (predicate((*it)->getId(), userData))
			(*it)->fadeTo(0.0f, fadeMs, 1, nullptr);
	}
}

void SoundList::pauseMatching(GSoundMgr::SoundPredicate predicate, int userData) {
	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (predicate((*it)->getId(), userData))
			(*it)->pause(16);
	}
}

void SoundList::removeMatching(GSoundMgr::SoundPredicate predicate, int userData, bool postNotify) {
	Common::Array<GSound *> collected;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		if (predicate((*it)->getId(), userData))
			collected.push_back(*it);
	}

	for (uint i = 0; i < collected.size(); i++)
		remove(collected[i], postNotify);
}

void SoundList::updateVoices() {
	Common::Array<GSound *> inaudible;
	Common::Array<SoundPriority> candidates;

	for (Common::List<GSound *>::iterator it = _sounds.begin(); it != _sounds.end(); ++it) {
		GSound *sound = *it;
		uint32 flags = sound->getFlags();
		if ((flags & 0x10) != 0)
			continue;

		float effectiveVolume = sound->getEffectiveVolume();
		if (fabs((double)effectiveVolume - (double)0.1f) >= 0.0000009999999974752427) {
			float priority = (float)sound->getPriority();
			if (sound->isCompressed() && priority < 80.0f) {
				float key = priority;

				if ((flags & 2) != 0)
					key = (float)((double)priority - ((double)sound->getVolume() - (double)effectiveVolume));

				SoundPriority entry;

				entry.key = key;
				entry.sound = sound;
				candidates.push_back(entry);
			}
		} else {
			inaudible.push_back(sound);
		}
	}

	for (uint i = 1; i < candidates.size(); i++) {
		SoundPriority item = candidates[i];
		uint position = i;
		while (position > 0 && item < candidates[position - 1]) {
			candidates[position] = candidates[position - 1];
			position--;
		}

		candidates[position] = item;
	}

	for (uint i = 0; i < inaudible.size(); i++) {
		if ((inaudible[i]->getFlags() & 0x20) == 0)
			inaudible[i]->pause(32);
	}

	int32 remaining = (int32)candidates.size();
	int32 maxVoices = g_engine->getSoundMgr()->getMaxVoices();

	for (uint i = 0; i < candidates.size(); i++) {
		GSound *sound = candidates[i].sound;

		if (remaining <= maxVoices) {
			if ((sound->getFlags() & 0x20) != 0)
				sound->resume(32);
		} else {
			remaining--;

			if ((sound->getFlags() & 0x20) == 0)
				sound->pause(32);
		}
	}
}

} // End of namespace Gk3
