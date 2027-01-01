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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_RESOURCE_H
#define VIDEO_QUICKTIME_MODERN_DLS_RESOURCE_H

#include "common/array.h"
#include "common/stream.h"

namespace QuickTimeModern {

/**
 * Find where the instrument bank starts in the file of the instruments of
 * QuickTime 5 (QuickTimeMusicalInstruments.qtx): a Windows module that carries a
 * resource fork after its data, listed in a trailer at the end of the file. The
 * resource 'dlsz' (id -2000) of the fork holds the offset of the RIFF 'DLS ' chunk that is
 * the bank. A file with no trailer is taken to be a bank that starts at its first
 * byte.
 *
 * @param file    The file.
 * @param offset  Receives the position of the bank.
 * @return false when the file is too short to be any bank
 */
bool dlsFindBankOffset(Common::SeekableReadStream *file, uint32 &offset);

/**
 * Find a resource of a resource fork in a file that has the fork after its
 * data, listed in a trailer at the end.
 *
 * @param file      The file.
 * @param type      The type of the resource, as four characters in one number.
 * @param id        The id of the resource.
 * @param data      Receives the bytes of the resource.
 * @return false when the file has no trailer or the fork has no such resource
 */
bool dlsReadForkResource(Common::SeekableReadStream *file, uint32 type, int16 id, Common::Array<byte> &data);

} // End of namespace QuickTimeModern

#endif
