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


#ifndef VIDEO_QUICKTIME_COMMON_MUSIC_OUTPUT_H
#define VIDEO_QUICKTIME_COMMON_MUSIC_OUTPUT_H

#include "common/scummsys.h"

class MidiDriver_BASE;

namespace QuickTime {

/**
 * Where the music of a movie goes: a General MIDI device.
 *
 * The music players send the messages at the time that they are due, in the
 * order of QuickTime, and never wait. The messages are those of a General
 * MIDI synthesizer: the drums on channel 10, a program change for each
 * instrument, the controllers with their value in the high byte.
 */
class MusicOutput {
public:
	virtual ~MusicOutput() {}

	/**
	 * Send a message of up to three bytes.
	 *
	 * @param message  The status byte in the lowest byte, then the data bytes, as
	 *                 MidiDriver_BASE::send takes them.
	 */
	virtual void send(uint32 message) = 0;

	/**
	 * Send a system exclusive message.
	 *
	 * @param data    The bytes between the start (0xF0) and the end (0xF7)
	 *                bytes, which are not in it.
	 */
	virtual void sysEx(const byte *data, uint16 length) = 0;
};

/**
 * The music output that sends to a MIDI driver of the host.
 *
 * The first note that goes through it is written to the log, so that a
 * session that stays silent can be told from one that sends its notes to a
 * device that does not play them.
 */
class MidiDriverOutput : public MusicOutput {
public:
	/** @param driver  An open driver; it must outlive the output. */
	explicit MidiDriverOutput(MidiDriver_BASE *driver) : _driver(driver), _noteLogged(false) {}

	void send(uint32 message) override;
	void sysEx(const byte *data, uint16 length) override;

private:
	MidiDriver_BASE *_driver;
	bool _noteLogged;
};

} // End of namespace QuickTime

#endif
