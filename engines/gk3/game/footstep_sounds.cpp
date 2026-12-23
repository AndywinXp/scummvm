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

#include "common/array.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/game/footstep_sounds.h"

namespace Gk3 {

static const float kRandMaxReciprocal = 3.0518509e-5f;

FootstepSounds::FootstepSounds() {
}

FootstepSounds::~FootstepSounds() {
}

bool FootstepSounds::loadSection(ConfigFile *file, const char *section) {
	if (!file->setSection(section))
		return false;

	Common::Array<Common::String> keys;

	file->getSectionLines(&keys);

	for (uint32 i = 0; i < keys.size(); i++) {
		Common::String text = file->getString(keys[i].c_str(), "");
		Common::Array<Common::String> values;
		int32 start = 0;
		int32 comma = (int32)text.find(',');
		if (comma > 0) {
			do {
				values.push_back(text.substr(start, comma - start));
				start = comma + 1;
				comma = (int32)text.find(',', start);
			} while (comma > start);
		}

		values.push_back(text.substr(start, text.size() - start));

		// Common::MultiMap stores equal keys in reverse insertion order, so the values go in backwards
		for (int32 j = (int32)values.size() - 1; j >= 0; j--)
			insertSound(keys[i], values[j]);
	}

	return true;
}

void FootstepSounds::insertSound(const Common::String &key, const Common::String &value) {
	_sounds.insert(Common::Pair<Common::String, Common::String>(key, value));
}

const Common::String *FootstepSounds::pickSound(const Common::String &key) {
	SoundMap::iterator it = _sounds.lower_bound(key);
	if (it == _sounds.end())
		return nullptr;

	int32 count = (int32)_sounds.count(key);
	if (count <= 0)
		return nullptr;

	int32 steps = (int32)((double)g_engine->getRandomValue() * kRandMaxReciprocal * (double)count);
	for (int32 i = 0; i < steps; i++)
		++it;

	return &it->second;
}

} // End of namespace Gk3
