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

#ifndef GK3_GAME_FOOTSTEP_SOUNDS_H
#define GK3_GAME_FOOTSTEP_SOUNDS_H

#include "common/multimap.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/config/string_less_no_case.h"

namespace Gk3 {

class ConfigFile;

class FootstepSounds {
public:
	FootstepSounds();
	~FootstepSounds();

	bool loadSection(ConfigFile *file, const char *section);
	void insertSound(const Common::String &key, const Common::String &value);
	const Common::String *pickSound(const Common::String &key);

private:
	typedef Common::MultiMap<Common::String, Common::String, StringLessNoCase> SoundMap;

	FootstepSounds(const FootstepSounds &other);
	FootstepSounds &operator=(const FootstepSounds &other);

	SoundMap _sounds;
};

} // End of namespace Gk3

#endif // GK3_GAME_FOOTSTEP_SOUNDS_H
