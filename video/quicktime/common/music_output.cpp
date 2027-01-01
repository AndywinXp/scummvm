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


#include "video/quicktime/common/music_output.h"

#include "audio/mididrv.h"
#include "common/debug.h"

namespace QuickTime {

void MidiDriverOutput::send(uint32 message) {
	// A note on with a velocity: the first one tells that the music reaches the device
	if (!_noteLogged && (message & 0xF0) == 0x90 && ((message >> 16) & 0x7F) != 0) {
		_noteLogged = true;
		warning("QuickTime music: first note sent to the MIDI device (channel %u, note %u)", (message & 0x0F) + 1, (message >> 8) & 0x7F);
	}

	_driver->send(message);
}

void MidiDriverOutput::sysEx(const byte *data, uint16 length) {
	_driver->sysEx(data, length);
}

} // End of namespace QuickTime
