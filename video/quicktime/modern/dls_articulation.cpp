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

#include "video/quicktime/modern/dls_articulation.h"

namespace QuickTimeModern {

namespace {

// One row of the table of the default connections: the scale, the source with its
// two flag bits and its transform, the control with its two flag bits and its
// transform, and the destination.
struct DefaultRow {
	int32 scale;
	uint16 source;
	uint8 sourceBit14;
	uint8 sourceBit15;
	uint8 sourceTransform;
	uint16 control;
	uint8 controlBit8;
	uint8 controlBit9;
	uint8 controlTransform;
	uint16 destination;
};

struct DefaultTable {
	DLSConnection connections[kDLSArticulationSlots];

	DefaultTable();
};

DLSConnection makeConnection(const DefaultRow &row) {
	uint16 flags = 0;
	if (row.sourceBit14)
		flags |= 0x4000;
	if (row.sourceBit15)
		flags |= 0x8000;
	if (row.controlBit8)
		flags |= 0x0100;
	if (row.controlBit9)
		flags |= 0x0200;

	DLSConnection connection;
	connection.source = row.source;
	connection.control = row.control;
	connection.destination = row.destination;
	connection.scale = row.scale;
	connection.transform = (uint16)(16 * (row.controlTransform + (row.sourceTransform << 6)) + (flags & 0xC300));
	return connection;
}

DefaultTable::DefaultTable() {
	// The times and frequencies of the first slots are the logarithms of a number of
	// seconds, in the units of the bank.
	const double log10OfTwo = log10(2.0);
	const int32 lfoFrequency = (int32)((log10OfTwo * log2(0.011363636363636364) * 1200.0 / log10OfTwo + 6900.0) * 65536.0);
	const int32 time10ms = (int32)(log10OfTwo * log2(0.01) * 1200.0 / log10OfTwo * 65536.0);
	const int32 time15ms = (int32)(log10OfTwo * log2(0.015) * 1200.0 / log10OfTwo * 65536.0);
	const int32 none = kDLSNoTime;

	const DefaultRow rows[kDLSArticulationSlots] = {
		{lfoFrequency, 0, 0, 0, 0, 0, 0, 0, 0, 260},
		{time10ms, 0, 0, 0, 0, 0, 0, 0, 0, 261},
		{lfoFrequency, 0, 0, 0, 0, 0, 0, 0, 0, 276},
		{time10ms, 0, 0, 0, 0, 0, 0, 0, 0, 277},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 523},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 518},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 524},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 519},
		{1000, 0, 0, 0, 0, 0, 0, 0, 0, 522},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 521},
		{time15ms, 0, 0, 0, 0, 0, 0, 0, 0, 525},
		{none, 2, 0, 0, 0, 0, 0, 0, 0, 518},
		{none, 3, 0, 0, 0, 0, 0, 0, 0, 519},
		{none, 3, 0, 0, 0, 0, 0, 0, 0, 524},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 783},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 778},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 784},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 779},
		{1000, 0, 0, 0, 0, 0, 0, 0, 0, 782},
		{none, 0, 0, 0, 0, 0, 0, 0, 0, 781},
		{none, 2, 0, 0, 0, 0, 0, 0, 0, 778},
		{none, 3, 0, 0, 0, 0, 0, 0, 0, 779},
		{none, 3, 0, 0, 0, 0, 0, 0, 0, 784},
		{838860800, 3, 0, 0, 0, 0, 0, 0, 0, 5},
		{419430400, 258, 1, 0, 0, 0, 0, 0, 0, 5},
		{0x7FFFFFFF, 0, 0, 0, 0, 0, 0, 0, 0, 1280},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 1281},
		{0, 1, 1, 0, 0, 0, 0, 0, 0, 1280},
		{0, 1, 1, 0, 0, 129, 0, 0, 0, 1280},
		{0, 1, 1, 0, 0, 8, 0, 0, 0, 1280},
		{0, 5, 0, 0, 0, 0, 0, 0, 0, 1280},
		{0, 2, 0, 0, 0, 0, 0, 0, 0, 1280},
		{0, 3, 0, 0, 0, 0, 0, 0, 0, 1280},
		{0, 1, 0, 1, 0, 0, 0, 0, 0, 1},
		{0, 1, 0, 1, 0, 129, 0, 0, 0, 1},
		{0, 1, 0, 1, 0, 8, 0, 0, 0, 1},
		{-62914560, 2, 0, 1, 1, 0, 0, 0, 0, 1},
		{-62914560, 135, 0, 1, 1, 0, 0, 0, 0, 1},
		{-62914560, 139, 0, 1, 1, 0, 0, 0, 0, 1},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 3},
		{838860800, 6, 1, 0, 0, 256, 0, 0, 0, 3},
		{838860800, 3, 0, 0, 0, 0, 0, 0, 0, 3},
		{6553600, 257, 1, 0, 0, 0, 0, 0, 0, 3},
		{0, 9, 1, 0, 0, 0, 0, 0, 0, 3},
		{0, 9, 1, 0, 0, 129, 0, 0, 0, 3},
		{0, 9, 1, 0, 0, 8, 0, 0, 0, 3},
		{0, 1, 1, 0, 0, 0, 0, 0, 0, 3},
		{0, 1, 1, 0, 0, 129, 0, 0, 0, 3},
		{0, 1, 1, 0, 0, 8, 0, 0, 0, 3},
		{0, 5, 1, 0, 0, 0, 0, 0, 0, 3},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 4},
		{508, 138, 1, 0, 0, 0, 0, 0, 0, 4},
		{1000, 219, 0, 0, 0, 0, 0, 0, 0, 129},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 129},
		{1000, 221, 0, 0, 0, 0, 0, 0, 0, 128},
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 128}};

	for (int slot = 0; slot < kDLSArticulationSlots; slot++)
		connections[slot] = makeConnection(rows[slot]);
}

const DefaultTable &defaultTable() {
	static const DefaultTable table;
	return table;
}

} // End of anonymous namespace

double dlsTimeToSeconds(int32 value) {
	return pow(10.0, 0.30102999566398119521 * 1.2715657552083334e-08 * (double)value);
}

DLSArticulation::DLSArticulation() {
	for (int slot = 0; slot < kDLSArticulationSlots; slot++)
		_values[slot] = 0;

	reset();
}

void DLSArticulation::reset() {
	for (int slot = 0; slot < kDLSArticulationSlots; slot++)
		_isSet[slot] = false;
}

int32 DLSArticulation::value(int slot) const {
	if (_isSet[slot])
		return _values[slot];

	return defaultConnection(slot).scale;
}

void DLSArticulation::setValue(int slot, int32 value) {
	int32 stored = value;

	switch (slot) {
	case 8:
	case 18:
	case 52:
	case 54:
		// A sustain that comes as a 16.16 number keeps its integer part.
		if (value > 0xFFFF)
			stored = value >> 16;

		break;
	case kDLSSlotPanOffset:
		if (value > 508 || value < -508)
			stored = 2 * (value >> 16);

		break;
	default:
		break;
	}

	_values[slot] = stored;
	_isSet[slot] = true;
}

void DLSArticulation::addConnection(const DLSConnection &connection) {
	int slot = findSlot(connection);

	if (slot != -1)
		setValue(slot, connection.scale);
}

void DLSArticulation::mergeFrom(const DLSArticulation &other) {
	for (int slot = 0; slot < kDLSArticulationSlots; slot++) {
		if (!_isSet[slot] && other._isSet[slot]) {
			_isSet[slot] = true;
			_values[slot] = other._values[slot];
		}
	}
}

uint32 DLSArticulation::connectionCount() const {
	uint32 count = 0;

	for (int slot = 0; slot < kDLSArticulationSlots; slot++) {
		if (_isSet[slot])
			count++;
	}

	return count;
}

DLSConnection DLSArticulation::connection(int slot) const {
	DLSConnection result = defaultConnection(slot);

	if (_isSet[slot])
		result.scale = _values[slot];

	return result;
}

void DLSArticulation::readList(Common::SeekableReadStream *stream, const DLSChunk &list) {
	reset();

	// Every chunk of the list holds connection blocks, whatever its id.
	DLSChunkIterator children(stream, list);
	DLSChunk child;

	while (children.next(child))
		readBlocks(stream);
}

void DLSArticulation::readBlocks(Common::SeekableReadStream *stream) {
	uint32 headerSize = stream->readUint32LE();
	uint32 count = stream->readUint32LE();

	if (headerSize > 8)
		stream->skip(headerSize - 8);

	for (uint32 i = 0; i < count && !stream->eos(); i++) {
		DLSConnection block;
		block.source = stream->readUint16LE();
		block.control = stream->readUint16LE();
		block.destination = stream->readUint16LE();
		block.transform = stream->readUint16LE();
		block.scale = stream->readSint32LE();
		addConnection(block);
	}
}

const DLSConnection &DLSArticulation::defaultConnection(int slot) {
	return defaultTable().connections[slot];
}

int DLSArticulation::findSlot(const DLSConnection &connection) {
	const DefaultTable &table = defaultTable();

	for (int slot = 0; slot < kDLSArticulationSlots; slot++) {
		const DLSConnection &candidate = table.connections[slot];

		if (connection.source == candidate.source && connection.control == candidate.control &&
				connection.destination == candidate.destination)
			return slot;
	}

	return -1;
}

DLSEnvelopeTimes dlsEnvelopeTimes(const DLSArticulation &articulation) {
	int32 delayValue = articulation.value(kDLSSlotEnvelopeDelay);
	int32 attackValue = articulation.value(kDLSSlotEnvelopeAttack);
	int32 holdValue = articulation.value(kDLSSlotEnvelopeHold);
	int32 decayValue = articulation.value(kDLSSlotEnvelopeDecay);
	int32 sustainValue = articulation.value(kDLSSlotEnvelopeSustain);
	int32 releaseValue = articulation.value(kDLSSlotEnvelopeRelease);

	// A time of 0 (the slot never held a time) counts as no time, except for the release.
	int32 delayTime = delayValue ? delayValue : kDLSNoTime;
	int32 attackTime = attackValue ? attackValue : kDLSNoTime;
	int32 holdTime = holdValue ? holdValue : kDLSNoTime;
	int32 decayTime = decayValue ? decayValue : kDLSNoTime;

	DLSEnvelopeTimes times;
	times.delay = (float)(delayTime == kDLSNoTime ? 0.0 : dlsTimeToSeconds(delayTime));
	times.attack = (float)(attackTime == kDLSNoTime ? 0.0 : dlsTimeToSeconds(attackTime));
	times.hold = (float)(holdTime == kDLSNoTime ? 0.0 : dlsTimeToSeconds(holdTime));
	times.decay = (float)(decayTime == kDLSNoTime ? 0.0 : dlsTimeToSeconds(decayTime));
	times.sustain = (float)((double)sustainValue * 0.001);
	times.release = (float)(releaseValue && releaseValue != kDLSNoTime ? dlsTimeToSeconds(releaseValue) : 0.0);
	return times;
}

} // End of namespace QuickTimeModern
