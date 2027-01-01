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

#include "common/debug.h"

#include "video/quicktime/modern/dls_instrument.h"

namespace QuickTimeModern {

namespace {

const uint32 kInfoTag = MKTAG('I', 'N', 'F', 'O');
const uint32 kLartTag = MKTAG('l', 'a', 'r', 't');
const uint32 kLar2Tag = MKTAG('l', 'a', 'r', '2');
const uint32 kLrgnTag = MKTAG('l', 'r', 'g', 'n');
const uint32 kInshTag = MKTAG('i', 'n', 's', 'h');
const uint32 kDlidTag = MKTAG('d', 'l', 'i', 'd');
const uint32 kRgnhTag = MKTAG('r', 'g', 'n', 'h');
const uint32 kWsmpTag = MKTAG('w', 's', 'm', 'p');
const uint32 kWlnkTag = MKTAG('w', 'l', 'n', 'k');
const uint32 kCdlTag = MKTAG('c', 'd', 'l', ' ');

// The bank of the drums, which is stored as 1.
const uint32 kDrumBank = 0x80000000;

DLSRange readRange(Common::SeekableReadStream *stream) {
	DLSRange range;
	range.low = stream->readUint16LE();
	range.high = stream->readUint16LE();
	return range;
}

} // End of anonymous namespace

DLSRegion::DLSRegion() : options(0), keyGroup(0), layer(0) {
	envelope.delay = 0.0f;
	envelope.attack = 0.0f;
	envelope.hold = 0.0f;
	envelope.decay = 0.0f;
	envelope.sustain = 1.0f;
	envelope.release = 0.0f;
}

void DLSRegion::read(Common::SeekableReadStream *stream, const DLSChunk &list, const DLSArticulation &instrument) {
	DLSChunkIterator children(stream, list);
	DLSChunk child;

	while (children.next(child)) {
		if (child.isList) {
			if (child.listType == kInfoTag)
				info.read(stream, child);
			else if (child.listType == kLartTag || child.listType == kLar2Tag)
				articulation.readList(stream, child);
		} else if (child.id == kWsmpTag) {
			waveSample.read(stream);
		} else if (child.id == kWlnkTag) {
			waveLink.options = stream->readUint16LE();
			waveLink.phaseGroup = stream->readUint16LE();
			waveLink.channel = stream->readUint32LE();
			waveLink.tableIndex = stream->readUint32LE();
		} else if (child.id == kRgnhTag) {
			keyRange = readRange(stream);
			velocityRange = readRange(stream);
			options = stream->readUint16LE();
			keyGroup = stream->readUint16LE();
			// The layer is a field of the second level of the format.
			layer = child.size > 12 ? stream->readUint16LE() : 0;
		} else if (child.id == kCdlTag) {
			warning("QuickTime: a condition of a region of the instrument bank is not evaluated");
		}
	}

	articulation.mergeFrom(instrument);
	envelope = dlsEnvelopeTimes(articulation);
}

bool DLSRegion::contains(byte key, byte velocity) const {
	return key >= (byte)keyRange.low && key <= (byte)keyRange.high && velocity >= (byte)velocityRange.low &&
			velocity <= (byte)velocityRange.high;
}

DLSInstrument::DLSInstrument() : hasId(false), hasLocale(false), programNumber(0), bankNumber(0), patchNumber(0) {
}

void DLSInstrument::read(Common::SeekableReadStream *stream, const DLSChunk &list) {
	DLSChunkIterator children(stream, list);
	DLSChunk child;
	DLSChunk regionList = DLSChunk();
	bool hasRegions = false;

	while (children.next(child)) {
		if (child.isList) {
			if (child.listType == kInfoTag)
				info.read(stream, child);
			else if (child.listType == kLartTag || child.listType == kLar2Tag)
				articulation.readList(stream, child);
			else if (child.listType == kLrgnTag) {
				regionList = child;
				hasRegions = true;
			}
		} else if (child.id == kDlidTag) {
			id.read(stream);
			hasId = true;
		} else if (child.id == kInshTag) {
			stream->readUint32LE(); // The number of regions.
			uint32 bank = stream->readUint32LE();
			programNumber = stream->readUint32LE();
			bankNumber = bank == kDrumBank ? 1 : bank;
			patchNumber = programNumber + (bankNumber << 7);
			hasLocale = true;
		}
	}

	// The regions are read last, whatever the order of the lists: they take what the
	// articulation of the instrument sets.
	if (!hasRegions)
		return;

	DLSChunkIterator regionChunks(stream, regionList);
	DLSChunk regionChunk;

	while (regionChunks.next(regionChunk)) {
		regions.push_back(DLSRegion());
		regions.back().read(stream, regionChunk, articulation);
	}
}

uint32 DLSInstrument::findRegions(byte key, byte velocity, const DLSRegion **found, uint32 maxCount) const {
	uint32 count = 0;

	for (uint i = 0; i < regions.size() && count < maxCount; i++) {
		if (regions[i].contains(key, velocity))
			found[count++] = &regions[i];
	}

	return count;
}

} // End of namespace QuickTimeModern
