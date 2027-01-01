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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_ARTICULATION_H
#define VIDEO_QUICKTIME_MODERN_DLS_ARTICULATION_H

#include "common/stream.h"

#include "video/quicktime/modern/dls_riff.h"

namespace QuickTimeModern {

/**
 * One connection block of an articulation chunk: a modulation source, a control
 * and a destination, with a scale that is a number of 16.16 units of the destination.
 */
struct DLSConnection {
	uint16 source;
	uint16 control;
	uint16 destination;
	uint16 transform; // The transforms of the source, the control and the output, and the flags.
	int32 scale;
};

/**
 * The values of one envelope in seconds; the sustain is a level from 0 to 1.
 */
struct DLSEnvelopeTimes {
	float delay;
	float attack;
	float hold;
	float decay;
	float sustain;
	float release;
};

/**
 * Numbers of the slots that the reader of the regions itself looks at. Every
 * slot stands for one of the connections that a bank can set (the default
 * connections of the format, see defaultConnection).
 */
enum DLSArticulationSlot {
	kDLSSlotEnvelopeDelay = 4,
	kDLSSlotEnvelopeAttack = 5,
	kDLSSlotEnvelopeHold = 6,
	kDLSSlotEnvelopeDecay = 7,
	kDLSSlotEnvelopeSustain = 8, // Tenths of a percent.
	kDLSSlotEnvelopeRelease = 9,
	kDLSSlotPitchWheelToPitch = 42, // 16.16 cents.
	kDLSSlotPanOffset = 50,         // Tenths of a percent, from -508 to 508.
	kDLSSlotPanScale = 51
};

/** The number of slots of an articulation. */
const int kDLSArticulationSlots = 56;

/** The scale that stands for "no time" in a slot of an envelope time. */
const int32 kDLSNoTime = (int32)0x80000000u;

/**
 * The seconds of a time of the bank: the units are 1200 * 65536 times the base
 * 2 logarithm of the seconds.
 */
double dlsTimeToSeconds(int32 value);

/**
 * The connections of an instrument or of a region. Only the connections that
 * the bank knows are kept, one per slot; a slot that the bank does not set has
 * the scale of the default connection.
 */
class DLSArticulation {
public:
	DLSArticulation();

	/** Forget every connection that was set. */
	void reset();

	/** Whether the bank set the slot (otherwise it has its default scale). */
	bool isSet(int slot) const { return _isSet[slot]; }

	/** The scale of a slot: the one that was set, or the default. */
	int32 value(int slot) const;

	/** Set the scale of a slot. */
	void setValue(int slot, int32 value);

	/** Add a connection; one that is not a default connection is ignored. */
	void addConnection(const DLSConnection &connection);

	/** Take the slots that this articulation has not set from another one. */
	void mergeFrom(const DLSArticulation &other);

	/** The number of slots that were set. */
	uint32 connectionCount() const;

	/**
	 * The connection of a slot as the bank has it, with the scale that was set.
	 */
	DLSConnection connection(int slot) const;

	/**
	 * Read the articulation chunks of a 'lart' or 'lar2' list; the connections
	 * that the list had before are forgotten.
	 */
	void readList(Common::SeekableReadStream *stream, const DLSChunk &list);

	/**
	 * The default connection of a slot: its source, control and destination, and
	 * the scale that the slot has when the bank does not set it.
	 */
	static const DLSConnection &defaultConnection(int slot);

	/**
	 * The slot that a connection stands for: the one whose default connection has
	 * its source, control and destination.
	 *
	 * @return the slot, -1 for none
	 */
	static int findSlot(const DLSConnection &connection);

private:
	void readBlocks(Common::SeekableReadStream *stream);

	bool _isSet[kDLSArticulationSlots];
	int32 _values[kDLSArticulationSlots];
};

/**
 * The envelope of a region: its times in seconds, from the slots 4 to 9 of its
 * articulation. A time that was never set counts as no time, and a no time
 * is 0 seconds.
 */
DLSEnvelopeTimes dlsEnvelopeTimes(const DLSArticulation &articulation);

} // End of namespace QuickTimeModern

#endif
