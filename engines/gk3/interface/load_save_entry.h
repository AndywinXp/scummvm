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

#ifndef GK3_INTERFACE_LOAD_SAVE_ENTRY_H
#define GK3_INTERFACE_LOAD_SAVE_ENTRY_H

#include "common/str.h"

namespace Gk3 {

class GameHelpText;

class LoadSaveEntry {
public:
	LoadSaveEntry() : descriptionText(nullptr), timeblockText(nullptr), score(0), scoreText(nullptr), thumbnail(0), fileTime(0) {}

	Common::String fileName;
	Common::String description;
	GameHelpText *descriptionText;
	Common::String dayTime;
	GameHelpText *timeblockText;
	int32 score;
	GameHelpText *scoreText;
	int thumbnail;
	uint64 fileTime;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LOAD_SAVE_ENTRY_H
