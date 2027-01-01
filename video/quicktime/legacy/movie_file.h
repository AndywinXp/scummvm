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

#ifndef VIDEO_QUICKTIME_LEGACY_MOVIE_FILE_H
#define VIDEO_QUICKTIME_LEGACY_MOVIE_FILE_H

#include "video/quicktime/types.h"

namespace Common {
class SeekableReadStream;
}

namespace QuickTimeLegacy {

/**
 * Whether the loader of QuickTime 1.1, 2.01 or 2.12 takes the atoms of a movie file.
 *
 * The loader walks the atoms of the file and of 'moov' and refuses the movie when the sizes of the
 * atoms of a level do not add up to the size of the level, when a 'trak' is not wholly in the file
 * or its atoms do not add up, when a 'tkhd' is too short or the first 'mvhd' has no time scale.
 * QuickTime 1.1 walks all the atoms of the file, so that it also refuses bytes after the last atom
 * and an atom that is longer than the file; the later releases stop at the first 'moov'.
 */
bool movieFileIsAccepted(Common::SeekableReadStream *stream, QuickTime::Version version);

/**
 * The error that the loader answers when no importer takes the file: -2010 when its atoms add up
 * and hold no movie, otherwise -2048. From 2.01 on the error of the atom loader is handed over only
 * for a file that starts with the data atom or an MPEG pack header; any other file is -2010.
 */
int32 movieFileError(Common::SeekableReadStream *stream, QuickTime::Version version, bool structureAccepted);

} // End of namespace QuickTimeLegacy

#endif
