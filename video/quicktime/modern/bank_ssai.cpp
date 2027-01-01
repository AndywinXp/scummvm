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

#include "video/quicktime/modern/bank_ssai.h"

#include "common/archive.h"
#include "common/endian.h"
#include "common/substream.h"
#include "common/util.h"

namespace QuickTimeModern {

using QuickTime::AtomContainer;

namespace {

const uint32 kTagSsai = MKTAG('s', 's', 'a', 'i');
const uint32 kTagIcnm = MKTAG('i', 'c', 'n', 'm');
const uint32 kTagIcls = MKTAG('i', 'c', 'l', 's');
const uint32 kTagTone = MKTAG('t', 'o', 'n', 'e');
const uint32 kTagKnbl = MKTAG('k', 'n', 'b', 'l');
const uint32 kTagSinf = MKTAG('s', 'i', 'n', 'f');
const uint32 kTagSdsc = MKTAG('s', 'd', 's', 'c');
const uint32 kTagSmin = MKTAG('s', 'm', 'i', 'n');
const uint32 kTagSdat = MKTAG('s', 'd', 'a', 't');
const uint32 kTagQuid = MKTAG('q', 'u', 'i', 'd');
const uint32 kTagIref = MKTAG('i', 'r', 'e', 'f');
const uint32 kTagRsrc = MKTAG('r', 's', 'r', 'c');

// The file ends with the entries of the forks, 12 bytes each, and this
const byte kTrailerSignature[12] = {'m', 'k', 'Q', 'u', 'i', 'c', 'k', 'T', 'i', 'm', 'e', 0xAA};
const uint32 kTrailerWindow = 512;

// The records of the list of instruments: a name, the id of the resource, the number of the
// instrument, the flags of the match and a field the loader of the original keeps
const uint32 kListRecordSize = 44;

const uint32 kToneSize = 76;
const uint32 kSampleHeaderSize = 46;
const uint32 kSampleKeySize = 16;

// A bank that refers to itself deeper than this is damaged
const uint kMaxDepth = 8;

// The largest sample that is read
const uint32 kMaxSampleBytes = 64 * 1024 * 1024;

const uint32 kFirstGeneratedNumber = 65537;
const uint32 kLastGeneratedNumber = 0x1FFFF;

const uint32 kMatchBest = 4;
const uint32 kMatchNumber = 0x200;
const uint32 kMatchGm = 0x400;
const uint32 kMatchKind = 0x100;

bool isMelodicGm(int32 number) {
	return number >= 1 && number <= 128;
}

bool isDrumGm(int32 number) {
	return number >= 0x4001 && number <= 0x4080;
}

bool isGmNumber(uint32 number) {
	return (number && number <= 0x80) || (number >= 0x4000 && number <= 0x4080);
}

bool isKitNumber(uint32 number) {
	return number >= 0x4000 && number <= 0x4080;
}

bool newlySet(uint32 flags, uint32 old, uint32 mask) {
	return (flags & mask) != 0 && (old & mask) == 0;
}

// The text of a Pascal string in a field of the given size, cut where the field ends
Common::String pascalText(const byte *field, uint size) {
	uint length = MIN<uint>(field[0], size - 1);
	return Common::String((const char *)field + 1, length);
}

bool equalNoCase(const Common::String &a, const Common::String &b) {
	return a.equalsIgnoreCase(b);
}

// A list of knobs: the count, a word of flags, then the number and the value of each. A list
// that the data is too short for ends where the data does.
bool readKnobs(const AtomContainer &container, AtomContainer::Atom atom, Common::Array<SynthKnob> &knobs) {
	uint32 size = 0;
	const byte *data = container.dataOf(atom, size);
	knobs.clear();
	if (!data || size < 8)
		return false;

	uint32 count = READ_BE_UINT32(data);
	count = MIN<uint32>(count, (size - 8) / 8);
	knobs.reserve(count);
	for (uint32 i = 0; i < count; i++) {
		SynthKnob knob;
		knob.number = READ_BE_UINT32(data + 8 + i * 8);
		knob.value = (int32)READ_BE_UINT32(data + 12 + i * 8);
		knobs.push_back(knob);
	}

	return true;
}

// The list of an instrument that refers to another one: the list of the instrument is the
// base, the value of a knob that both have comes from the instrument referred to, and the
// knobs that only that one has are all written in the entry after the list, one over the
// other, while the count grows with each of them.
void mergeKnobs(Common::Array<SynthKnob> &own, const Common::Array<SynthKnob> &referenced) {
	const uint ownCount = own.size();
	uint added = 0;
	SynthKnob last = {0, 0};

	for (uint k = 0; k < referenced.size(); k++) {
		uint i = 0;
		while (i < ownCount && own[i].number != referenced[k].number)
			i++;

		if (i < ownCount) {
			own[i].value = referenced[k].value;
		} else {
			last = referenced[k];
			added++;
		}
	}

	if (added) {
		SynthKnob none = {0, 0};
		own.resize(ownCount + added, none);
		own[ownCount] = last;
	}
}

} // End of anonymous namespace

bool SynthSampleKey::operator==(const SynthSampleKey &other) const {
	return kind == other.kind && id[0] == other.id[0] && id[1] == other.id[1] &&
	       id[2] == other.id[2] && id[3] == other.id[3];
}

void SynthInstrument::applyKnobs(int32 *table, uint count) const {
	for (uint i = 0; i < knobs.size(); i++) {
		if (knobs[i].index() < count)
			table[knobs[i].index()] = knobs[i].value;
	}
}

bool SynthTone::read(const byte *data, uint32 size) {
	if (!data || size < kToneSize)
		return false;

	synthesizerType = READ_BE_UINT32(data);
	synthesizerName = pascalText(data + 4, 32);
	instrumentName = pascalText(data + 36, 32);
	instrumentNumber = READ_BE_UINT32(data + 68);
	gmNumber = READ_BE_UINT32(data + 72);
	return true;
}

// Gives the resource fork of the file to the resource manager as a file of its own
class SsaiBank::ForkArchive : public Common::Archive {
public:
	ForkArchive(Common::SeekableReadStream *file, uint32 offset, uint32 length) : _file(file), _offset(offset), _length(length) {}

	bool hasFile(const Common::Path &path) const override {
		return path.toString() == "bank.rsrc";
	}

	int listMembers(Common::ArchiveMemberList &list) const override {
		list.push_back(getMember(Common::Path("bank.rsrc")));
		return 1;
	}

	const Common::ArchiveMemberPtr getMember(const Common::Path &path) const override {
		if (!hasFile(path))
			return Common::ArchiveMemberPtr();

		return Common::ArchiveMemberPtr(new Common::GenericArchiveMember(path, *this));
	}

	Common::SeekableReadStream *createReadStreamForMember(const Common::Path &path) const override {
		if (!hasFile(path))
			return nullptr;

		return new Common::SeekableSubReadStream(_file, _offset, _offset + _length, DisposeAfterUse::NO);
	}

private:
	Common::SeekableReadStream *_file;
	uint32 _offset;
	uint32 _length;
};

SsaiBank::SsaiBank() : _file(nullptr), _dispose(DisposeAfterUse::YES), _nextAnonymous(0) {
}

SsaiBank::~SsaiBank() {
	_fork.close();
	if (_dispose == DisposeAfterUse::YES)
		delete _file;
}

SsaiBank *SsaiBank::open(Common::SeekableReadStream *file, DisposeAfterUse::Flag dispose) {
	if (!file)
		return nullptr;

	SsaiBank *bank = new SsaiBank();
	if (!bank->init(file, dispose)) {
		delete bank;
		return nullptr;
	}

	return bank;
}

bool SsaiBank::init(Common::SeekableReadStream *file, DisposeAfterUse::Flag dispose) {
	_file = file;
	_dispose = dispose;

	const uint32 size = file->size();
	const uint32 window = MIN<uint32>(size, kTrailerWindow);
	if (window < 24)
		return false;

	Common::Array<byte> tail(window);
	if (!file->seek(size - window) || file->read(tail.data(), window) != window)
		return false;

	if (memcmp(tail.data() + window - sizeof(kTrailerSignature), kTrailerSignature, sizeof(kTrailerSignature)) != 0)
		return false;

	// The entries of the trailer, the last first, end with one that has no fork
	uint32 offset = 0;
	uint32 length = 0;
	bool found = false;
	for (int pos = (int)window - 24; pos >= 0; pos -= 12) {
		const uint32 fork = READ_BE_UINT32(tail.data() + pos);
		if (!fork)
			break;

		if (fork == kTagRsrc) {
			offset = READ_BE_UINT32(tail.data() + pos + 4);
			length = READ_BE_UINT32(tail.data() + pos + 8);
			found = true;
			break;
		}
	}

	if (!found || (uint64)offset + length > size || length < 16)
		return false;

	ForkArchive archive(file, offset, length);
	if (!_fork.open(Common::Path("bank"), archive))
		return false;

	if (!_fork.hasResFork())
		return false;

	return readList();
}

bool SsaiBank::readList() {
	Common::Array<uint16> ids = _fork.getResIDArray(kTagSsai);
	if (ids.empty())
		return false;

	Common::Array<uint16> lists = _fork.getResIDArray(kTagIcls);
	Common::ScopedPtr<Common::SeekableReadStream> list(lists.empty() ? nullptr : _fork.getResource(kTagIcls, lists[0]));

	if (list) {
		// The list of the library: a count and the records
		const uint32 size = list->size();
		if (size < 4)
			return false;

		const uint32 count = list->readUint32BE();
		if (count > (size - 4) / kListRecordSize)
			return false;

		for (uint32 i = 0; i < count; i++) {
			byte record[kListRecordSize];
			list->read(record, kListRecordSize);

			Entry entry;
			entry.name = pascalText(record, 32);
			entry.resourceId = (int16)READ_BE_UINT16(record + 32);
			entry.number = (int16)READ_BE_UINT16(record + 34);
			entry.match = READ_BE_UINT32(record + 36);
			entry.isInstrument = false;
			_entries.push_back(entry);
		}

		for (uint i = 0; i < _entries.size(); i++) {
			for (uint k = 0; k < ids.size(); k++) {
				if ((int16)ids[k] == _entries[i].resourceId && _entries[i].number != 0)
					_entries[i].isInstrument = true;
			}
		}
	} else {
		// A bank with no list: the instruments in the order of the resources, after an entry
		// with the name of the library
		Entry library;
		library.resourceId = 0;
		library.number = 0;
		library.match = 0;
		library.isInstrument = false;
		Common::Array<uint16> names = _fork.getResIDArray(kTagIcnm);
		Common::ScopedPtr<Common::SeekableReadStream> libraryName(names.empty() ? nullptr : _fork.getResource(kTagIcnm, names[0]));
		if (libraryName && libraryName->size() > 0) {
			byte field[32];
			memset(field, 0, sizeof(field));
			libraryName->read(field, MIN<uint32>(libraryName->size(), sizeof(field)));
			library.name = pascalText(field, sizeof(field));
		}

		_entries.push_back(library);
		for (uint i = 0; i < ids.size(); i++) {
			Entry entry;
			entry.name = _fork.getResName(kTagSsai, ids[i]);
			if (entry.name.size() > 31)
				entry.name = entry.name.substr(0, 31);

			entry.resourceId = (int16)ids[i];
			entry.number = -1;
			entry.match = 0;
			entry.isInstrument = true;
			_entries.push_back(entry);
		}
	}

	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].isInstrument)
			_instruments.push_back(i);
	}

	if (_instruments.empty())
		return false;

	buildDescriptors();
	return true;
}

void SsaiBank::buildDescriptors() {
	// The melodic instruments, then the kits, then the rest, each in the order of the list
	uint32 generated = kFirstGeneratedNumber;
	for (uint pass = 0; pass < 3; pass++) {
		for (uint i = 0; i < _entries.size(); i++) {
			const Entry &entry = _entries[i];
			const bool melodic = isMelodicGm(entry.number);
			const bool kit = isDrumGm(entry.number);
			if ((pass == 0 && !melodic) || (pass == 1 && !kit) || (pass == 2 && (melodic || kit)))
				continue;

			Descriptor descriptor;
			descriptor.entry = i;
			descriptor.number = 0;
			descriptor.match = 0;
			descriptor.named = false;
			if (pass < 2) {
				descriptor.number = entry.number;
				descriptor.match = entry.match;
			} else {
				descriptor.named = true;
				descriptor.name = entry.name;
				if (entry.number >= 129 && entry.number <= 0x3FFF)
					descriptor.number = entry.number;
				else if (entry.number != 0)
					descriptor.number = (int32)generated;

				if (++generated >= kLastGeneratedNumber)
					generated = kFirstGeneratedNumber;
			}

			_descriptors.push_back(descriptor);
		}
	}
}

const Common::String &SsaiBank::name(uint instrument) const {
	return _entries[_instruments[instrument]].name;
}

int16 SsaiBank::id(uint instrument) const {
	return _entries[_instruments[instrument]].resourceId;
}

int32 SsaiBank::number(uint instrument) const {
	return _entries[_instruments[instrument]].number;
}

const SsaiBank::Entry &SsaiBank::entry(uint index) const {
	return _entries[index];
}

const SsaiBank::Descriptor &SsaiBank::descriptor(uint index) const {
	return _descriptors[index];
}

bool SsaiBank::readContainer(uint instrument, AtomContainer &container) {
	if (instrument >= _instruments.size())
		return false;

	return readContainerOfEntry(_instruments[instrument], container);
}

bool SsaiBank::readContainerOfEntry(uint entry, AtomContainer &container) {
	Common::ScopedPtr<Common::SeekableReadStream> resource(_fork.getResource(kTagSsai, (uint16)_entries[entry].resourceId));
	if (!resource)
		return false;

	Common::Array<byte> bytes(resource->size());
	if (resource->read(bytes.data(), bytes.size()) != bytes.size())
		return false;

	return container.load(bytes.data(), bytes.size());
}

SynthInstrumentPtr SsaiBank::parse(const AtomContainer &atomic) {
	return build(atomic, 0xFFFFFFFF, 0);
}

SynthInstrumentPtr SsaiBank::load(uint instrument) {
	if (instrument >= _instruments.size())
		return SynthInstrumentPtr();

	return loadEntry(_instruments[instrument], 0);
}

SynthInstrumentPtr SsaiBank::loadTone(const SynthTone &tone, uint *index) {
	const uint chosen = findBest(tone);
	if (chosen >= _descriptors.size() || !_entries[_descriptors[chosen].entry].isInstrument)
		return SynthInstrumentPtr();

	const uint entry = _descriptors[chosen].entry;
	if (index) {
		for (uint i = 0; i < _instruments.size(); i++) {
			if (_instruments[i] == entry)
				*index = i;
		}
	}

	return loadEntry(entry, 0);
}

SynthInstrumentPtr SsaiBank::loadEntry(uint entry, uint depth) {
	const int key = _entries[entry].resourceId;
	if (_loaded.contains(key))
		return _loaded[key];

	if (depth > kMaxDepth)
		return SynthInstrumentPtr();

	AtomContainer container;
	if (!readContainerOfEntry(entry, container))
		return SynthInstrumentPtr();

	SynthInstrumentPtr instrument = build(container, (uint32)key, depth);
	if (instrument)
		_loaded[key] = instrument;

	return instrument;
}

SynthInstrumentPtr SsaiBank::loadReferenced(const AtomContainer &source, AtomContainer::Atom reference, uint depth) {
	uint32 size = 0;
	const byte *data = source.dataOf(source.findChild(reference, kTagTone, 1), size);
	SynthTone tone;
	if (!tone.read(data, size))
		return SynthInstrumentPtr();

	const uint chosen = findBest(tone);
	if (chosen >= _descriptors.size() || !_entries[_descriptors[chosen].entry].isInstrument)
		return SynthInstrumentPtr();

	return loadEntry(_descriptors[chosen].entry, depth + 1);
}

SynthSamplePtr SsaiBank::findSample(const SynthSampleKey &key) const {
	for (uint i = 0; i < _samples.size(); i++) {
		if (_samples[i]->key == key)
			return _samples[i];
	}

	return SynthSamplePtr();
}

SynthInstrumentPtr SsaiBank::build(const AtomContainer &source, uint32 identity, uint depth) {
	SynthInstrumentPtr instrument(new SynthInstrument());
	uint32 size = 0;

	SynthTone tone;
	const byte *toneData = source.dataOf(source.findChild(0, kTagTone, 1), size);
	if (tone.read(toneData, size)) {
		instrument->name = tone.instrumentName;
		const bool numbered = tone.instrumentNumber != 0 && tone.instrumentNumber != 0xFFFFFFFF;
		instrument->requestedNumber = (int32)(numbered ? tone.instrumentNumber : tone.gmNumber);
	}

	const AtomContainer::Atom ownKnobs = source.findChild(0, kTagKnbl, 1);
	const AtomContainer::Atom reference = source.findChild(0, kTagIref, 1);
	if (reference) {
		// An instrument that is another one with knobs of its own
		SynthInstrumentPtr base = loadReferenced(source, reference, depth);
		if (!base)
			return SynthInstrumentPtr();

		instrument->regions = base->regions;
		instrument->hasKnobs = base->hasKnobs;
		instrument->knobs = base->knobs;
		if (ownKnobs) {
			// There is no list to set the knobs of the instrument in when the other has none
			Common::Array<SynthKnob> own;
			if (!base->hasKnobs || !readKnobs(source, ownKnobs, own))
				return SynthInstrumentPtr();

			mergeKnobs(own, base->knobs);
			instrument->knobs = own;
		}

		return instrument;
	}

	if (ownKnobs)
		instrument->hasKnobs = readKnobs(source, ownKnobs, instrument->knobs);

	const uint regionCount = source.countChildren(0, kTagSinf);
	for (uint r = 1; r <= regionCount; r++) {
		const AtomContainer::Atom region = source.findChild(0, kTagSinf, r);
		const byte *header = source.dataOf(source.findChild(region, kTagSdsc, 1), size);
		if (!region || !header || size < kSampleHeaderSize)
			return SynthInstrumentPtr();

		SynthRegion made;
		made.lowKey = (int32)READ_BE_UINT32(header + 38);
		made.highKey = (int32)READ_BE_UINT32(header + 42);

		const AtomContainer::Atom regionKnobs = source.findChild(region, kTagKnbl, 1);
		if (regionKnobs)
			readKnobs(source, regionKnobs, made.knobs);

		const AtomContainer::Atom sampleReference = source.findChild(region, kTagIref, 1);
		if (sampleReference) {
			// The sample is one of an instrument that is read first
			const byte *quid = source.dataOf(source.findChild(sampleReference, kTagQuid, 1), size);
			if (!quid || size < kSampleKeySize || !loadReferenced(source, sampleReference, depth))
				return SynthInstrumentPtr();

			SynthSampleKey key;
			key.kind = 0;
			for (uint i = 0; i < 4; i++)
				key.id[i] = READ_BE_UINT32(quid + i * 4);

			made.sample = findSample(key);
			if (!made.sample)
				return SynthInstrumentPtr();
		} else {
			const int16 sampleId = (int16)READ_BE_UINT16(header + 12);
			const AtomContainer::Atom minimum = source.findChildById(0, kTagSmin, sampleId);
			AtomContainer::Atom dataAtom = 0;
			const byte *quid = nullptr;
			if (minimum) {
				dataAtom = source.findChild(minimum, kTagSdat, 1);
				quid = source.dataOf(source.findChild(minimum, kTagQuid, 1), size);
				if (quid && size < kSampleKeySize)
					quid = nullptr;
			} else {
				dataAtom = source.findChildById(0, kTagSdat, sampleId);
			}

			if (!dataAtom)
				return SynthInstrumentPtr();

			SynthSampleKey key;
			if (quid) {
				key.kind = 0;
				for (uint i = 0; i < 4; i++)
					key.id[i] = READ_BE_UINT32(quid + i * 4);
			} else {
				key.kind = 1;
				key.id[0] = identity == 0xFFFFFFFF ? _nextAnonymous++ : identity;
				key.id[1] = (uint32)(int32)sampleId;
				key.id[2] = 0;
				key.id[3] = 0;
			}

			made.sample = findSample(key);
			if (!made.sample) {
				uint32 dataSize = 0;
				const byte *data = source.dataOf(dataAtom, dataSize);
				SynthSamplePtr sample(new SynthSample());
				sample->dataFormat = READ_BE_UINT32(header);
				sample->channels = READ_BE_UINT16(header + 4);
				sample->sampleSize = READ_BE_UINT16(header + 6);
				sample->sampleRate = READ_BE_UINT32(header + 8);
				sample->sampleId = (uint16)sampleId;
				sample->silentSlices = READ_BE_UINT32(header + 14);
				sample->frameCount = READ_BE_UINT32(header + 18);
				sample->loopMode = READ_BE_UINT32(header + 22);
				sample->loopStart = READ_BE_UINT32(header + 26);
				sample->loopEnd = READ_BE_UINT32(header + 30);
				sample->rootKey = READ_BE_UINT32(header + 34);
				sample->lowKey = READ_BE_UINT32(header + 38);
				sample->highKey = READ_BE_UINT32(header + 42);
				sample->key = key;

				uint32 frames = sample->frameCount;
				if (sample->sampleSize == 16)
					frames += frames;

				const uint64 bytes = (uint64)(uint32)(int32)(int16)sample->channels * frames;
				if (bytes > kMaxSampleBytes)
					return SynthInstrumentPtr();

				// The data that the atom does not have is silence
				sample->data.resize((uint)bytes);
				if (data && bytes)
					memcpy(sample->data.data(), data, MIN<uint32>(dataSize, (uint32)bytes));

				_samples.push_back(sample);
				made.sample = sample;
			}
		}

		instrument->regions.push_back(made);
	}

	return instrument;
}

uint SsaiBank::findBest(const SynthTone &tone, uint32 *flagsOut) const {
	uint32 bestFlags = 0;
	uint bestIndex = 0;
	uint32 instrument = tone.instrumentNumber;
	uint32 gm = tone.gmNumber;

	if (instrument >= 0x20000 && instrument <= 0x2FFFF) {
		bestFlags = 9;
		bestIndex = instrument & 0x1FFFF;
	} else {
		if (instrument && instrument <= 0x80 && ((gm && gm <= 0x80) || isKitNumber(gm)))
			instrument = gm;

		if (!instrument || instrument == 0xFFFFFFFF)
			instrument = gm;

		if (!gm)
			gm = instrument;

		if (gm >= 0x81 && gm <= 0x3FFF)
			gm = ((gm - 1) & 0x7F) + 1;

		bool haveBest = false;
		for (uint index = 0; index < _descriptors.size(); index++) {
			const Descriptor &candidate = _descriptors[index];
			const uint32 number = (uint32)candidate.number;
			uint32 flags = 1;
			if (instrument) {
				if (isKitNumber(instrument) == isKitNumber(number))
					flags = kMatchKind | 1;
			} else if (gm) {
				if (isKitNumber(gm) == isKitNumber(number))
					flags = kMatchKind | 1;
			}

			if (instrument >= 0x10000) {
				if (candidate.named && equalNoCase(tone.instrumentName, candidate.name))
					flags |= kMatchBest;
			} else if (number == instrument) {
				flags |= kMatchNumber;
				if (isGmNumber(instrument))
					flags |= 0x10;
				else if (instrument < 0x81 || instrument > 0x3FFF)
					flags |= 0x208;
				else
					flags |= 0x20;
			}

			if (gm < 0x10000 && number == gm) {
				flags |= kMatchGm;
				if (isGmNumber(gm))
					flags |= 0x10;
				else if (gm < 0x81 || gm > 0x3FFF)
					flags |= 8;
				else
					flags |= 0x20;
			}

			if (!haveBest || newlySet(flags, bestFlags, kMatchBest) ||
			    ((bestFlags & kMatchBest) == 0 &&
			     (newlySet(flags, bestFlags, kMatchNumber) ||
			      ((bestFlags & kMatchNumber) == 0 &&
			       (newlySet(flags, bestFlags, kMatchGm) ||
			        ((bestFlags & kMatchGm) == 0 && newlySet(flags, bestFlags, kMatchKind))))))) {
				haveBest = true;
				bestFlags = flags;
				bestIndex = index;
			}
		}
	}

	if (flagsOut)
		*flagsOut = bestFlags;

	return bestIndex;
}

void SsaiBank::countInstruments(uint32 melodic[4], uint32 percussion[4], int32 &other) const {
	other = 0;
	for (uint i = 0; i < _descriptors.size(); i++) {
		const int32 number = _descriptors[i].number;
		if (!number)
			continue;

		if (number < 1 || number > 128) {
			if (number < 16385 || number > 16512)
				other++;
			else if (_descriptors[i].match & 0x20000)
				percussion[((uint32)(number - 1) >> 5) & 3] |= 1u << ((uint32)(-number) & 0x1F);
		} else if (_descriptors[i].match & 0x20000) {
			melodic[((uint32)(number - 1) >> 5) & 3] |= 1u << ((uint32)(-number) & 0x1F);
		}
	}
}

void SsaiBank::purge() {
	_loaded.clear();
	_samples.clear();
}

} // End of namespace QuickTimeModern
