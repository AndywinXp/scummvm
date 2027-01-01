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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_INSTRUMENT_H
#define VIDEO_QUICKTIME_MODERN_DLS_INSTRUMENT_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/modern/dls_articulation.h"
#include "video/quicktime/modern/dls_riff.h"
#include "video/quicktime/modern/dls_wave.h"

namespace QuickTimeModern {

/** A range of keys or of velocities, both ends included. */
struct DLSRange {
	uint16 low;
	uint16 high;

	DLSRange() : low(0), high(0) {}
};

/** How a region names its wave: the index in the table of the wave pool. */
struct DLSWaveLink {
	uint16 options;
	uint16 phaseGroup;
	uint32 channel;
	uint32 tableIndex;

	DLSWaveLink() : options(0), phaseGroup(0), channel(0), tableIndex(0) {}
};

/**
 * The part of an instrument that plays one wave for a range of keys and
 * velocities. Its articulation holds the connections of the instrument too,
 * where the region has none of its own.
 */
struct DLSRegion {
	DLSInfo info;
	DLSRange keyRange;
	DLSRange velocityRange;
	uint16 options;
	uint16 keyGroup; // The regions of the same group other than 0 cut each other off.
	uint16 layer;
	DLSWaveSample waveSample;
	DLSWaveLink waveLink;
	DLSArticulation articulation;
	DLSEnvelopeTimes envelope; // From the articulation.

	DLSRegion();

	/**
	 * Read the region that is the list chunk at the position of the stream,
	 * and make its envelope.
	 *
	 * @param instrument  The articulation that fills in the connections that the
	 *                    region does not set.
	 */
	void read(Common::SeekableReadStream *stream, const DLSChunk &list, const DLSArticulation &instrument);

	/**
	 * Whether the region plays a key at a velocity (the low byte of each limit
	 * counts).
	 */
	bool contains(byte key, byte velocity) const;
};

/** A sound of the bank: a program in a bank, with its regions. */
struct DLSInstrument {
	DLSInfo info;
	bool hasId;
	DLSId id;
	bool hasLocale;       // The list had its 'insh' chunk, which names the program and the bank.
	uint32 programNumber; // The instrument number of the locale.
	uint32 bankNumber;    // The bank of the locale; the bank 0x80000000 (drums) is 1.
	uint32 patchNumber;   // The program plus the bank in the bits above the seventh.
	DLSArticulation articulation;
	Common::Array<DLSRegion> regions;

	DLSInstrument();

	/**
	 * Read the instrument that is the list chunk at the position of the stream.
	 */
	void read(Common::SeekableReadStream *stream, const DLSChunk &list);

	/**
	 * The regions that play a key at a velocity.
	 *
	 * @param regions  Where they go, in the order of the instrument.
	 * @param maxCount The size of regions.
	 * @return the number of regions
	 */
	uint32 findRegions(byte key, byte velocity, const DLSRegion **regions, uint32 maxCount) const;
};

} // End of namespace QuickTimeModern

#endif
