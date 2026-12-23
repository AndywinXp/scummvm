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

#ifndef GK3_GAME_SND_TRACK_SOUND_H
#define GK3_GAME_SND_TRACK_SOUND_H

#include "common/scummsys.h"

#include "gk3/game/snd_track_node.h"
#include "gk3/sound/sound_spec.h"

namespace Gk3 {

class GConfigFile;

class SndTrackSound : public SndTrackNode {
public:
	SndTrackSound();
	SndTrackSound(const SoundSpec &spec, const char *name);
	~SndTrackSound() override;

	void save(GConfigFile *file) override;
	void preload(int channelType) override;
	virtual void saveAs(const char *section, GConfigFile *file);

	void setSpec(const SoundSpec &spec);
	bool passesRandomCheck();

	SoundSpec *getSpec() { return &_spec; }

private:
	SoundSpec _spec;
};

} // End of namespace Gk3

#endif // GK3_GAME_SND_TRACK_SOUND_H
