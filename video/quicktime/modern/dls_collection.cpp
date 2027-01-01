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
#include "common/substream.h"

#include "video/quicktime/modern/dls_collection.h"
#include "video/quicktime/modern/dls_resource.h"

namespace QuickTimeModern {

namespace {

const uint32 kRiffTag = MKTAG('R', 'I', 'F', 'F');
const uint32 kDlsTag = MKTAG('D', 'L', 'S', ' ');
const uint32 kInfoTag = MKTAG('I', 'N', 'F', 'O');
const uint32 kInstrumentsTag = MKTAG('l', 'i', 'n', 's');
const uint32 kWavePoolTag = MKTAG('w', 'v', 'p', 'l');
const uint32 kCountTag = MKTAG('c', 'o', 'l', 'h');
const uint32 kVersionTag = MKTAG('v', 'e', 'r', 's');
const uint32 kTableTag = MKTAG('p', 't', 'b', 'l');

} // End of anonymous namespace

DLSCollection::DLSCollection()
		: _stream(nullptr), _ownsStream(false), _isValid(false), _versionHigh(0), _versionLow(0), _declaredInstruments(0), _wavePoolStart(0), _wavePoolSize(0) {
	for (uint32 part = 0; part < kPartCount; part++) {
		_partPrograms[part] = -1;
		_partBanks[part] = 0;
	}
}

DLSCollection::~DLSCollection() {
	clear();
}

void DLSCollection::clear() {
	if (_ownsStream)
		delete _stream;

	_stream = nullptr;
	_ownsStream = false;

	for (uint i = 0; i < _instruments.size(); i++)
		delete _instruments[i];

	for (uint i = 0; i < _waves.size(); i++)
		delete _waves[i];

	_instruments.clear();
	_banks.clear();
	_waves.clear();
	_waveOffsets.clear();
	_isValid = false;
}

bool DLSCollection::open(Common::SeekableReadStream *file, DisposeAfterUse::Flag dispose) {
	uint32 offset = 0;
	if (!dlsFindBankOffset(file, offset)) {
		if (dispose == DisposeAfterUse::YES)
			delete file;

		return false;
	}

	if (offset == 0)
		return load(file, dispose);

	return load(new Common::SeekableSubReadStream(file, offset, (uint32)file->size(), dispose), DisposeAfterUse::YES);
}

bool DLSCollection::load(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) {
	clear();
	_info = DLSInfo();
	_stream = stream;
	_ownsStream = dispose == DisposeAfterUse::YES;

	if (!readRoot(stream)) {
		clear();
		return false;
	}

	return _isValid;
}

bool DLSCollection::readRoot(Common::SeekableReadStream *stream) {
	DLSChunk root;
	if (!stream->seek(0) || !readDLSChunk(stream, root) || root.id != kRiffTag || root.listType != kDlsTag)
		return false;

	bool hasTable = false;
	bool hasInstruments = false;
	bool hasWavePool = false;
	DLSChunkIterator children(stream, root);
	DLSChunk child;

	while (children.next(child)) {
		if (child.isList) {
			if (child.listType == kInfoTag) {
				_info.read(stream, child);
			} else if (child.listType == kInstrumentsTag) {
				readInstruments(stream, child);
				hasInstruments = true;
			} else if (child.listType == kWavePoolTag) {
				// The waves are read when they are used.
				_wavePoolStart = child.dataStart;
				_wavePoolSize = child.size;
				hasWavePool = true;
			}
		} else if (child.id == kCountTag) {
			_declaredInstruments = stream->readUint32LE();
		} else if (child.id == kVersionTag) {
			_versionHigh = stream->readUint32LE();
			_versionLow = stream->readUint32LE();
		} else if (child.id == kTableTag) {
			readTable(stream);
			hasTable = true;
		}
	}

	_isValid = hasTable && hasInstruments && hasWavePool;
	_waves.resize(_waveOffsets.size());

	return true;
}

void DLSCollection::readInstruments(Common::SeekableReadStream *stream, const DLSChunk &list) {
	if (list.size < 4)
		return;

	// The instruments are read from a copy in memory: they are many small chunks.
	uint32 size = MIN<uint32>(list.size - 4, (uint32)(stream->size() - stream->pos()));
	Common::ScopedPtr<Common::SeekableReadStream> memory(stream->readStream(size));
	if (!memory)
		return;

	DLSChunkIterator children(memory.get(), 0, size);
	DLSChunk child;

	// Every chunk of the list is an instrument.
	while (children.next(child)) {
		DLSInstrument *instrument = new DLSInstrument();
		instrument->read(memory.get(), child);
		_instruments.push_back(instrument);

		if (instrument->hasLocale)
			addToBank(instrument);
	}
}

void DLSCollection::readTable(Common::SeekableReadStream *stream) {
	stream->readUint32LE(); // The size of the header.
	uint32 count = stream->readUint32LE();

	// A damaged count cannot be larger than what is left of the stream.
	count = MIN<uint32>(count, (uint32)((stream->size() - stream->pos()) / 4));

	_waveOffsets.clear();
	_waveOffsets.reserve(count);
	for (uint32 i = 0; i < count && !stream->eos(); i++)
		_waveOffsets.push_back(stream->readUint32LE());
}

void DLSCollection::addToBank(const DLSInstrument *instrument) {
	Bank *bank = nullptr;

	for (uint i = 0; i < _banks.size(); i++) {
		if (_banks[i].number == instrument->bankNumber)
			bank = &_banks[i];
	}

	if (!bank) {
		Bank empty;
		empty.number = instrument->bankNumber;
		for (uint32 program = 0; program < kProgramsPerBank; program++)
			empty.programs[program] = nullptr;

		_banks.push_back(empty);
		bank = &_banks.back();
	}

	// A later instrument takes the place of an earlier one; a program that a bank does
	// not have stays out of it.
	if (instrument->programNumber < kProgramsPerBank)
		bank->programs[instrument->programNumber] = instrument;
}

const DLSCollection::Bank *DLSCollection::findBank(uint32 number) const {
	for (uint i = 0; i < _banks.size(); i++) {
		if (_banks[i].number == number)
			return &_banks[i];
	}

	return nullptr;
}

const DLSInstrument *DLSCollection::findInstrument(uint32 programNumber, uint32 bankNumber) const {
	// The instruments usually come in the order of their numbers.
	if (bankNumber == 0 && programNumber < _instruments.size()) {
		const DLSInstrument *instrument = _instruments[programNumber];

		if (instrument->programNumber == programNumber && instrument->bankNumber == 0)
			return instrument;
	}

	for (uint i = 0; i < _instruments.size(); i++) {
		const DLSInstrument *instrument = _instruments[i];

		if (instrument->programNumber == programNumber && instrument->bankNumber == bankNumber)
			return instrument;
	}

	return nullptr;
}

const DLSInstrument *DLSCollection::bankInstrument(uint32 bankNumber, uint32 programNumber) const {
	const Bank *bank = findBank(bankNumber);

	if (!bank || programNumber >= kProgramsPerBank)
		return nullptr;

	return bank->programs[programNumber];
}

void DLSCollection::setPartProgram(uint32 part, int program, int bank) {
	if (part >= kPartCount)
		return;

	_partPrograms[part] = program;
	_partBanks[part] = bank;

	const DLSInstrument *instrument = partInstrument(part);
	if (instrument)
		prepare(*instrument);
}

const DLSInstrument *DLSCollection::partInstrument(uint32 part) const {
	if (part >= kPartCount || _partPrograms[part] == -1)
		return nullptr;

	return bankInstrument((uint32)_partBanks[part], (uint32)_partPrograms[part]);
}

const DLSWave *DLSCollection::wave(uint32 tableIndex) {
	if (tableIndex >= _waveOffsets.size())
		return nullptr;

	Common::StackLock lock(_waveMutex);

	if (_waves[tableIndex])
		return _waves[tableIndex];

	// The offset is from the first chunk of the pool, which follows the type of the list.
	uint32 offset = _waveOffsets[tableIndex];
	if (offset >= _wavePoolSize || !_stream->seek(_wavePoolStart + offset + 4))
		return nullptr;

	DLSWave *wave = new DLSWave();
	wave->read(_stream);
	_waves[tableIndex] = wave;
	return wave;
}

bool DLSCollection::isWaveLoaded(uint32 tableIndex) const {
	Common::StackLock lock(_waveMutex);
	return tableIndex < _waves.size() && _waves[tableIndex] != nullptr;
}

void DLSCollection::prepare(const DLSInstrument &instrument) {
	for (uint i = 0; i < instrument.regions.size(); i++)
		wave(instrument.regions[i].waveLink.tableIndex);
}

bool DLSCollection::areWavesLoaded(const DLSInstrument &instrument) const {
	for (uint i = 0; i < instrument.regions.size(); i++) {
		if (!isWaveLoaded(instrument.regions[i].waveLink.tableIndex))
			return false;
	}

	return true;
}

} // End of namespace QuickTimeModern
