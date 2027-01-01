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

#ifndef VIDEO_QUICKTIME_MODERN_MUSIC_OUTPUT_H
#define VIDEO_QUICKTIME_MODERN_MUSIC_OUTPUT_H

#include "common/scummsys.h"

#include "video/quicktime/common/music_output.h"

class MidiDriver_BASE;

namespace QuickTimeModern {

struct MediaServices;

using QuickTime::MusicOutput;

using QuickTime::MidiDriverOutput;

/**
 * Choose where the music of the runtime goes.
 *
 * @return a new output that the caller owns, 0 when there is none
 */
MusicOutput *createMusicOutput(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
