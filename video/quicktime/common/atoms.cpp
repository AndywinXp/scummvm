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

#include "common/algorithm.h"
#include "common/compression/deflate.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/mlz_decoder.h"

namespace QuickTime {

namespace {

const uint32 kMaxMoovSize = 1 << 28;
// the largest size that a compressed header may say it expands to; a larger one has no room in memory
const uint32 kMaxExpandedHeader = 0x60000000;
const int kMaxCompressionDepth = 32;
const uint64 kTimeLimit = (uint64)1 << 62;

const OSType kTagMoov = MKTAG('m', 'o', 'o', 'v');
const OSType kTagMvhd = MKTAG('m', 'v', 'h', 'd');
const OSType kTagTrak = MKTAG('t', 'r', 'a', 'k');
const OSType kTagTkhd = MKTAG('t', 'k', 'h', 'd');
const OSType kTagEdts = MKTAG('e', 'd', 't', 's');
const OSType kTagElst = MKTAG('e', 'l', 's', 't');
const OSType kTagClip = MKTAG('c', 'l', 'i', 'p');
const OSType kTagCrgn = MKTAG('c', 'r', 'g', 'n');
const OSType kTagMatt = MKTAG('m', 'a', 't', 't');
const OSType kTagLoad = MKTAG('l', 'o', 'a', 'd');
const OSType kTagUdta = MKTAG('u', 'd', 't', 'a');
const OSType kTagTref = MKTAG('t', 'r', 'e', 'f');
const OSType kTagImap = MKTAG('i', 'm', 'a', 'p');
const OSType kTagCode = MKTAG('c', 'o', 'd', 'e');
const OSType kTagCtab = MKTAG('c', 't', 'a', 'b');
const OSType kTagCmov = MKTAG('c', 'm', 'o', 'v');
const OSType kTagDcom = MKTAG('d', 'c', 'o', 'm');
const OSType kTagCmvd = MKTAG('c', 'm', 'v', 'd');
const OSType kTagZlib = MKTAG('z', 'l', 'i', 'b');
const OSType kTagAdec = MKTAG('a', 'd', 'e', 'c');
const OSType kTagMdra = MKTAG('m', 'd', 'r', 'a');
const OSType kTagRmra = MKTAG('r', 'm', 'r', 'a');
const OSType kTagRmda = MKTAG('r', 'm', 'd', 'a');
const OSType kTagRdrf = MKTAG('r', 'd', 'r', 'f');
const OSType kTagRmvc = MKTAG('r', 'm', 'v', 'c');
const OSType kTagRmcd = MKTAG('r', 'm', 'c', 'd');
const OSType kTagRmdr = MKTAG('r', 'm', 'd', 'r');
const OSType kTagRmqu = MKTAG('r', 'm', 'q', 'u');
const OSType kTagRmla = MKTAG('r', 'm', 'l', 'a');
const OSType kTagRmcs = MKTAG('r', 'm', 'c', 's');
const OSType kTagRmcr = MKTAG('r', 'm', 'c', 'r');
const OSType kTagRnet = MKTAG('r', 'n', 'e', 't');
const OSType kTagClon = MKTAG('c', 'l', 'o', 'n');
const OSType kTagCmat = MKTAG('c', 'm', 'a', 't');
const OSType kTagKmat = MKTAG('k', 'm', 'a', 't');
const OSType kTagMtid = MKTAG('m', 't', 'i', 'd');
const OSType kTagMtda = MKTAG('m', 't', 'd', 'a');
const OSType kTagMdia = MKTAG('m', 'd', 'i', 'a');
const OSType kTagMdhd = MKTAG('m', 'd', 'h', 'd');
const OSType kTagHdlr = MKTAG('h', 'd', 'l', 'r');
const OSType kTagMinf = MKTAG('m', 'i', 'n', 'f');
const OSType kTagVmhd = MKTAG('v', 'm', 'h', 'd');
const OSType kTagSmhd = MKTAG('s', 'm', 'h', 'd');
const OSType kTagGmhd = MKTAG('g', 'm', 'h', 'd');
const OSType kTagGmin = MKTAG('g', 'm', 'i', 'n');
const OSType kTagDinf = MKTAG('d', 'i', 'n', 'f');
const OSType kTagDref = MKTAG('d', 'r', 'e', 'f');
const OSType kTagStbl = MKTAG('s', 't', 'b', 'l');
const OSType kTagStsd = MKTAG('s', 't', 's', 'd');
const OSType kTagStts = MKTAG('s', 't', 't', 's');
const OSType kTagStsc = MKTAG('s', 't', 's', 'c');
const OSType kTagStsz = MKTAG('s', 't', 's', 'z');
const OSType kTagStco = MKTAG('s', 't', 'c', 'o');
const OSType kTagCo64 = MKTAG('c', 'o', '6', '4');
const OSType kTagStss = MKTAG('s', 't', 's', 's');
const OSType kTagAlis = MKTAG('a', 'l', 'i', 's');
const OSType kTagUrl = MKTAG('u', 'r', 'l', ' ');

// Big endian reads that stop at the end of a buffer; a read past it answers 0 and sets bad.
class Cursor {
public:
	Cursor(const byte *data, uint32 size) : _p(data), _end(data + size), _bad(false) {}

	bool bad() const { return _bad; }
	uint32 remaining() const { return (uint32)(_end - _p); }
	const byte *pointer() const { return _p; }

	uint8 u8() {
		if (_p >= _end) {
			_bad = true;
			return 0;
		}
		return *_p++;
	}

	uint16 u16() {
		if (remaining() < 2) {
			_bad = true;
			_p = _end;
			return 0;
		}
		uint16 value = READ_BE_UINT16(_p);
		_p += 2;
		return value;
	}

	uint32 u32() {
		if (remaining() < 4) {
			_bad = true;
			_p = _end;
			return 0;
		}
		uint32 value = READ_BE_UINT32(_p);
		_p += 4;
		return value;
	}

	uint64 u64() {
		if (remaining() < 8) {
			_bad = true;
			_p = _end;
			return 0;
		}
		uint64 value = READ_BE_UINT64(_p);
		_p += 8;
		return value;
	}

	void skip(uint32 count) {
		if (remaining() < count) {
			_bad = true;
			_p = _end;
		} else {
			_p += count;
		}
	}

	// The next count bytes, or what is left.
	void take(uint32 count, Common::Array<byte> &out) {
		if (count > remaining())
			count = remaining();
		out.resize(count);
		for (uint32 i = 0; i < count; i++)
			out[i] = _p[i];
		_p += count;
	}

private:
	const byte *_p;
	const byte *_end;
	bool _bad;
};

struct AtomRef {
	OSType type;
	const byte *data;
	uint32 size;  // of the content
};

// The next child of a container; an atom that claims more than is left is cut to what is left, or
// ends the walk when the walk is strict.
bool nextAtom(Cursor &parent, AtomRef &atom, bool strict = false) {
	if (parent.remaining() < 8)
		return false;

	uint32 size = parent.u32();
	OSType type = parent.u32();
	uint64 header = 8;
	uint64 total = size;

	if (size == 1) {
		if (parent.remaining() < 8)
			return false;
		total = parent.u64();
		header = 16;
	} else if (size == 0) {
		total = header + parent.remaining();
	}

	if (total < header) {
		warning("QuickTime: atom '%s' has the impossible size %u", tag2str(type), size);
		return false;
	}

	uint64 content = total - header;
	if (content > parent.remaining()) {
		warning("QuickTime: atom '%s' is larger than its parent", tag2str(type));
		if (strict)
			return false;

		content = parent.remaining();
	}

	atom.type = type;
	atom.data = parent.pointer();
	atom.size = (uint32)content;
	parent.skip(atom.size);
	return true;
}

uint32 clampTo32(uint64 value) {
	return value > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32)value;
}

uint64 saturatingAdd(uint64 a, uint64 b) {
	uint64 sum = a + b;
	return sum > kTimeLimit ? kTimeLimit : sum;
}

uint32 unsignedFixedFromDouble(double value) {
	if (!(value > 0.0))
		return 0;
	if (value >= 65535.0)
		return 0xFFFFFFFFu;
	return (uint32)(value * 65536.0);
}

// Reads a 'ctab' or the table after an image description; false when the entries do not fit.
bool readColorTable(Cursor &c, ColorTable &table) {
	uint32 seed = c.u32();
	uint16 flags = c.u16();
	uint32 count = (uint32)c.u16() + 1;

	if (c.bad() || count > c.remaining() / 8)
		return false;

	table.seed = seed;
	table.flags = flags;
	table.entries.resize(count);
	for (uint32 i = 0; i < count; i++) {
		table.entries[i].value = c.u16();
		table.entries[i].red = c.u16();
		table.entries[i].green = c.u16();
		table.entries[i].blue = c.u16();
	}
	return true;
}

void readExtensions(Cursor &c, Common::Array<DescExtension> &out) {
	while (c.remaining() >= 8) {
		const byte *start = c.pointer();
		uint32 size = READ_BE_UINT32(start);
		OSType type = READ_BE_UINT32(start + 4);

		if (size < 8 || size > c.remaining())
			break;

		c.skip(8);
		DescExtension extension;
		extension.type = type;
		c.take(size - 8, extension.data);
		out.push_back(extension);
	}
}

void readVideoFields(Cursor &c, VideoFields &v) {
	v.version = c.u16();
	v.revision = c.u16();
	v.vendor = c.u32();
	v.temporalQuality = c.u32();
	v.spatialQuality = c.u32();
	v.width = c.u16();
	v.height = c.u16();
	v.hRes = (Fixed)c.u32();
	v.vRes = (Fixed)c.u32();
	v.dataSize = c.u32();
	v.frameCount = c.u16();

	byte name[32];
	for (int i = 0; i < 32; i++)
		name[i] = c.u8();
	uint32 length = name[0] > 31 ? 31 : name[0];
	v.compressorName.clear();
	for (uint32 i = 0; i < length; i++)
		v.compressorName += (char)name[1 + i];

	v.depth = c.u16();
	v.clutId = (int16)c.u16();
}

void readSoundFields(Cursor &c, SoundFields &s) {
	s.version = c.u16();
	s.revision = c.u16();
	s.vendor = c.u32();

	if (s.version == 2) {
		c.skip(2 + 2 + 2 + 2 + 4 + 4);  // 3, 16, -2, 0, 65536 and the size of the structure
		uint64 bits = c.u64();
		double rate = 0.0;
		memcpy(&rate, &bits, sizeof(rate));
		s.sampleRateFloat = rate;
		s.sampleRate = unsignedFixedFromDouble(rate);
		s.channels = (uint16)c.u32();
		c.skip(4);  // 0x7F000000
		s.sampleSize = (uint16)c.u32();
		s.formatFlags = c.u32();
		s.bytesPerPacket = c.u32();
		s.samplesPerPacket = c.u32();
		return;
	}

	s.channels = c.u16();
	s.sampleSize = c.u16();
	s.compressionId = (int16)c.u16();
	s.packetSize = c.u16();
	s.sampleRate = c.u32();
	s.sampleRateFloat = s.sampleRate / 65536.0;

	if (s.version == 1 && c.remaining() >= 16) {
		s.samplesPerPacket = c.u32();
		s.bytesPerPacket = c.u32();
		s.bytesPerFrame = c.u32();
		s.bytesPerSample = c.u32();
	}
}

} // End of anonymous namespace

MediaKind mediaKindOf(OSType handlerSubType) {
	switch (handlerSubType) {
	case MKTAG('v', 'i', 'd', 'e'):
		return kMediaVideo;
	case MKTAG('s', 'o', 'u', 'n'):
		return kMediaSound;
	case MKTAG('t', 'e', 'x', 't'):
		return kMediaText;
	case MKTAG('s', 'p', 'r', 't'):
		return kMediaSprite;
	case MKTAG('m', 'u', 's', 'i'):
		return kMediaMusic;
	case MKTAG('M', 'P', 'E', 'G'):
		return kMediaMpeg;
	case MKTAG('t', 'm', 'c', 'd'):
		return kMediaTimecode;
	case MKTAG('m', 'o', 'o', 'v'):
		return kMediaMovie;
	default:
		return kMediaOther;
	}
}

static Matrix identityMatrix() {
	Matrix m;
	for (int row = 0; row < 3; row++)
		for (int column = 0; column < 3; column++)
			m.m[row][column] = 0;
	m.m[0][0] = 0x10000;
	m.m[1][1] = 0x10000;
	m.m[2][2] = 0x40000000;
	return m;
}

MediaInfo::MediaInfo() : hasMdhd(false), hasHdlr(false), timeScale(0), duration(0), language(0), quality(0),
	creationTime(0), modificationTime(0), type(0), kind(kMediaOther), graphicsMode(0), balance(0), cloneSourceTrackId(0), cloneFlags(0) {
	opColor[0] = opColor[1] = opColor[2] = 0;
}

TrackInfo::TrackInfo() : hasTkhd(false), id(0), flags(0), creationTime(0), modificationTime(0), duration(0), layer(0),
	alternateGroup(0), volume(0), width(0), height(0), hasEditList(false), hasLoad(false) {
	matrix = identityMatrix();
}

MovieInfo::MovieInfo() : timeScale(0), duration(0), creationTime(0), modificationTime(0), preferredRate(0x10000),
	preferredVolume(0x100), previewTime(0), previewDuration(0), posterTime(0), selectionTime(0), selectionDuration(0),
	currentTime(0), nextTrackId(0), headerWasCompressed(false), hasColorTable(false), hasShortcut(false) {
	matrix = identityMatrix();
}

const TrackReference *TrackInfo::reference(OSType type) const {
	for (uint i = 0; i < references.size(); i++) {
		if (references[i].type == type)
			return &references[i];
	}

	return nullptr;
}

const TrackInfo *MovieInfo::trackById(uint32 id) const {
	for (uint i = 0; i < tracks.size(); i++) {
		if (tracks[i].id == id)
			return &tracks[i];
	}
	return nullptr;
}

SampleTable::SampleTable() : hasStsd(false), hasStts(false), hasStsc(false), hasStsz(false), hasStco(false), hasStss(false),
	descriptionLimitExceeded(false), constantSize(0), declaredSamples(0), _sampleCount(0), _timedSamples(0), _timedDuration(0),
	_coveredSamples(0), _chunkCount(0) {
}

bool SampleTable::isComplete(bool needTiming) const {
	return hasStsd && !descriptionLimitExceeded && hasStsc && !sampleToChunk.empty() && hasStsz && hasStco && (!needTiming || hasStts);
}

void SampleTable::finish() {
	if (!hasStsz)
		_sampleCount = 0;
	else if (constantSize != 0)
		_sampleCount = declaredSamples;
	else
		_sampleCount = MIN<uint32>(declaredSamples, sizes.size());

	// runs of equal sample durations
	_timeRuns.clear();
	uint64 samples = 0;
	uint64 time = 0;
	for (uint i = 0; i < timeToSample.size(); i++) {
		const TimeToSampleEntry &entry = timeToSample[i];
		if (entry.count == 0)
			continue;

		TimeRun run;
		run.firstSample = samples;
		run.start = time;
		run.duration = entry.duration;
		run.count = entry.count;
		_timeRuns.push_back(run);
		samples += entry.count;
		time = saturatingAdd(time, (uint64)entry.count * entry.duration);
	}
	_timedSamples = samples;
	_timedDuration = time;

	// runs of chunks of equal size: a run lasts until the chunk where the next entry starts,
	// entries that go backwards are skipped and the chunks beyond 'stco' do not exist
	_chunkCount = chunkOffsets.size();
	_chunkRuns.clear();
	uint64 covered = 0;
	int64 chunksDone = 0;
	for (uint i = 0; i < sampleToChunk.size(); i++) {
		int64 last = (i + 1 < sampleToChunk.size()) ? (int64)(int32)sampleToChunk[i + 1].firstChunk : (int64)_chunkCount;
		if (last > (int64)_chunkCount)
			last = _chunkCount;
		if (last <= chunksDone)
			continue;

		ChunkRun run;
		run.firstSample = covered;
		run.firstChunk = (uint32)chunksDone;
		run.chunkCount = (uint32)(last - chunksDone);
		run.samplesPerChunk = sampleToChunk[i].samplesPerChunk;
		run.descriptionId = sampleToChunk[i].descriptionId;
		_chunkRuns.push_back(run);
		covered += (uint64)run.chunkCount * run.samplesPerChunk;
		chunksDone = last;
	}
	_coveredSamples = covered;

	// sums of sizes, to find the place of a sample inside its chunk
	_sizePrefix.clear();
	if (hasStsz && constantSize == 0) {
		_sizePrefix.resize(_sampleCount + 1);
		_sizePrefix[0] = 0;
		for (uint32 i = 0; i < _sampleCount; i++)
			_sizePrefix[i + 1] = _sizePrefix[i] + sizes[i];
	}

	_sync.clear();
	for (uint i = 0; i < syncSamples.size(); i++) {
		if (syncSamples[i] < _sampleCount)
			_sync.push_back(syncSamples[i]);
	}
	Common::sort(_sync.begin(), _sync.end());
	uint32 unique = 0;
	for (uint i = 0; i < _sync.size(); i++) {
		if (unique == 0 || _sync[unique - 1] != _sync[i])
			_sync[unique++] = _sync[i];
	}
	_sync.resize(unique);
}

bool SampleTable::sampleTiming(uint32 sample, uint64 &start, uint32 &duration) const {
	if (sample >= _timedSamples)
		return false;

	// the last run that starts at or before the sample
	uint low = 0;
	uint high = _timeRuns.size();
	while (high - low > 1) {
		uint middle = (low + high) / 2;
		if (_timeRuns[middle].firstSample <= sample)
			low = middle;
		else
			high = middle;
	}

	const TimeRun &run = _timeRuns[low];
	start = saturatingAdd(run.start, (uint64)(sample - run.firstSample) * run.duration);
	duration = run.duration;
	return true;
}

uint32 SampleTable::sampleAtTime(int64 mediaTime) const {
	uint64 usable = MIN<uint64>(_sampleCount, _timedSamples);
	if (usable == 0 || mediaTime < 0)
		return 0;

	// the last run that starts at or before the time
	uint low = 0;
	uint high = _timeRuns.size();
	while (high - low > 1) {
		uint middle = (low + high) / 2;
		if (_timeRuns[middle].start <= (uint64)mediaTime)
			low = middle;
		else
			high = middle;
	}

	const TimeRun &run = _timeRuns[low];
	uint64 index = run.firstSample;
	if (run.duration == 0)
		index += run.count - 1;
	else
		index += MIN<uint64>(((uint64)mediaTime - run.start) / run.duration, run.count - 1);

	return (uint32)MIN<uint64>(index, usable - 1);
}

uint32 SampleTable::sampleSize(uint32 sample) const {
	if (sample >= _sampleCount)
		return 0;
	return constantSize != 0 ? constantSize : sizes[sample];
}

uint64 SampleTable::bytesBefore(uint32 sample) const {
	return constantSize != 0 ? (uint64)sample * constantSize : _sizePrefix[sample];
}

const SampleTable::ChunkRun *SampleTable::runOfSample(uint32 sample) const {
	if (sample >= _coveredSamples)
		return nullptr;

	uint low = 0;
	uint high = _chunkRuns.size();
	while (high - low > 1) {
		uint middle = (low + high) / 2;
		if (_chunkRuns[middle].firstSample <= sample)
			low = middle;
		else
			high = middle;
	}
	return &_chunkRuns[low];
}

bool SampleTable::sampleLocation(uint32 sample, SampleLocation &location) const {
	if (sample >= _sampleCount)
		return false;

	const ChunkRun *run = runOfSample(sample);
	if (!run || run->samplesPerChunk == 0)
		return false;

	uint32 chunkInRun = (uint32)((sample - run->firstSample) / run->samplesPerChunk);
	uint32 firstSampleOfChunk = (uint32)(run->firstSample + (uint64)chunkInRun * run->samplesPerChunk);

	location.chunk = run->firstChunk + chunkInRun;
	location.offset = chunkOffsets[location.chunk] + (bytesBefore(sample) - bytesBefore(firstSampleOfChunk));
	location.size = sampleSize(sample);
	location.descriptionId = run->descriptionId;
	return true;
}

bool SampleTable::chunk(uint32 index, ChunkInfo &info) const {
	if (index >= _chunkCount || _chunkRuns.empty())
		return false;

	uint low = 0;
	uint high = _chunkRuns.size();
	while (high - low > 1) {
		uint middle = (low + high) / 2;
		if (_chunkRuns[middle].firstChunk <= index)
			low = middle;
		else
			high = middle;
	}

	const ChunkRun &run = _chunkRuns[low];
	if (index < run.firstChunk || index - run.firstChunk >= run.chunkCount)
		return false;

	info.index = index;
	info.firstSample = clampTo32(run.firstSample + (uint64)(index - run.firstChunk) * run.samplesPerChunk);
	info.sampleCount = run.samplesPerChunk;
	info.offset = chunkOffsets[index];
	info.descriptionId = run.descriptionId;
	return true;
}

bool SampleTable::chunkOfSample(uint32 sample, ChunkInfo &info) const {
	SampleLocation location;
	if (!sampleLocation(sample, location))
		return false;
	return chunk(location.chunk, info);
}

bool SampleTable::isSyncSample(uint32 sample) const {
	if (sample >= _sampleCount)
		return false;
	if (syncSamples.empty())
		return true;

	uint low = 0;
	uint high = _sync.size();
	while (low < high) {
		uint middle = (low + high) / 2;
		if (_sync[middle] < sample)
			low = middle + 1;
		else
			high = middle;
	}
	return low < _sync.size() && _sync[low] == sample;
}

bool SampleTable::syncSampleAtOrBefore(uint32 sample, uint32 &sync) const {
	if (sample >= _sampleCount)
		return false;
	if (syncSamples.empty()) {
		sync = sample;
		return true;
	}

	// the first entry above the sample, minus one
	uint low = 0;
	uint high = _sync.size();
	while (low < high) {
		uint middle = (low + high) / 2;
		if (_sync[middle] <= sample)
			low = middle + 1;
		else
			high = middle;
	}
	if (low == 0)
		return false;
	sync = _sync[low - 1];
	return true;
}

bool SampleTable::syncSampleAfter(uint32 sample, uint32 &sync) const {
	if (sample >= _sampleCount)
		return false;
	if (syncSamples.empty()) {
		if (sample + 1 >= _sampleCount)
			return false;
		sync = sample + 1;
		return true;
	}

	uint low = 0;
	uint high = _sync.size();
	while (low < high) {
		uint middle = (low + high) / 2;
		if (_sync[middle] <= sample)
			low = middle + 1;
		else
			high = middle;
	}
	if (low >= _sync.size())
		return false;
	sync = _sync[low];
	return true;
}

const SampleDescription *SampleTable::description(uint32 id) const {
	if (id == 0 || id > descriptions.size())
		return nullptr;
	return &descriptions[id - 1];
}

namespace {

// A string stored in a field of fixed size: its characters up to the first NUL.
Common::String readFixedString(Cursor &c, uint32 size) {
	Common::String result;
	bool ended = false;
	for (uint32 i = 0; i < size; i++) {
		byte ch = c.u8();
		if (ch == 0)
			ended = true;
		if (!ended)
			result += (char)ch;
	}
	return result;
}

class MovieParser {
public:
	MovieParser(Version version, MovieInfo &info, bool allowReference = false) : _version(version), _info(info), _refused(false),
			_allowReference(allowReference), _nativeMatte(false) {}

	bool findMovie(Common::SeekableReadStream *stream, int depth);

private:
	Version _version;
	MovieInfo &_info;
	bool _refused;
	bool _allowReference;  // a header that only names another movie counts as a movie
	bool _nativeMatte;     // the movie header has the version byte that makes the mattes 'mtid' and 'mtda'

	bool readMoov(const byte *data, uint32 size, int depth);
	bool readCmov(const byte *data, uint32 size, int depth);
	bool readExpandedMoov(const byte *data, uint32 size, int depth);
	bool readMvhd(const byte *data, uint32 size);
	void readTrak(const byte *data, uint32 size);
	bool readReferenceMovie(const byte *data, uint32 size);
	bool readReferenceEntry(const byte *data, uint32 size, ReferenceMovieEntry &entry);
	bool readShortcut(const byte *data, uint32 size);
	int shareCloneTables(uint index);
	bool readMatte(const byte *data, uint32 size, Common::Array<byte> &matte);
	void readTkhd(const byte *data, uint32 size, TrackInfo &track);
	void readEdts(const byte *data, uint32 size, TrackInfo &track);
	void readElst(const byte *data, uint32 size, TrackInfo &track);
	void readUserData(const byte *data, uint32 size, Common::Array<UserDataItem> &items);
	void readTref(const byte *data, uint32 size, TrackInfo &track);
	void readMdia(const byte *data, uint32 size, MediaInfo &media);
	void readMdhd(const byte *data, uint32 size, MediaInfo &media);
	void readHdlr(const byte *data, uint32 size, HandlerInfo &handler);
	void readMinf(const byte *data, uint32 size, MediaInfo &media);
	void readGmhd(const byte *data, uint32 size, MediaInfo &media);
	void readDref(const byte *data, uint32 size, MediaInfo &media);
	void readStbl(const byte *data, uint32 size, MediaInfo &media);
	void readStsd(const byte *data, uint32 size, MediaKind kind, SampleTable &table);
	void readDescription(const byte *data, uint32 size, MediaKind kind, SampleDescription &description);
	void readStts(const byte *data, uint32 size, SampleTable &table);
	void readStsc(const byte *data, uint32 size, SampleTable &table);
	void readStsz(const byte *data, uint32 size, SampleTable &table);
	void readChunkOffsets(const byte *data, uint32 size, bool wide, SampleTable &table);
	void readStss(const byte *data, uint32 size, SampleTable &table);
};

bool MovieParser::findMovie(Common::SeekableReadStream *stream, int depth) {
	uint64 streamSize = stream->size() < 0 ? 0 : (uint64)stream->size();
	uint64 position = 0;

	while (position + 8 <= streamSize) {
		if (!stream->seek((int64)position))
			break;

		uint32 size = stream->readUint32BE();
		OSType type = stream->readUint32BE();
		uint64 header = 8;
		uint64 total = size;

		if (size == 1) {
			if (position + 16 > streamSize)
				break;
			total = stream->readUint64BE();
			header = 16;
		} else if (size == 0) {
			total = streamSize - position;
		}

		if (stream->err() || stream->eos())
			break;

		if (total < header) {
			warning("QuickTime: atom '%s' has the impossible size %u", tag2str(type), size);
			break;
		}

		bool truncated = total > streamSize - position;
		uint64 end = truncated ? streamSize : position + total;

		if (type == kTagMoov) {
			uint64 contentSize = end - (position + header);

			if (contentSize > kMaxMoovSize) {
				warning("QuickTime: the movie header is too large");
			} else {
				Common::Array<byte> buffer;
				buffer.resize((uint32)contentSize);
				uint32 got = 0;
				if (contentSize != 0 && stream->seek((int64)(position + header)))
					got = stream->read(buffer.data(), (uint32)contentSize);
				if (got != contentSize) {
					warning("QuickTime: the movie header is cut short");
					buffer.resize(got);
				}

				_info = MovieInfo();
				_nativeMatte = false;
				if (readMoov(buffer.data(), buffer.size(), depth))
					return true;

				// 2.01 and 2.12 give up on a file when its first movie header has a compressed header and
				// no header of its own
				if (_refused)
					return false;
			}
		}

		if (truncated)
			break;
		position += total;
	}

	return false;
}

bool MovieParser::readMoov(const byte *data, uint32 size, int depth) {
	Cursor c(data, size);
	AtomRef atom;
	bool haveHeader = false;
	bool sawHeader = false;
	bool sawDataReference = false;
	bool sawCompressed = false;
	bool sawLegacyCompressed = false;
	OSType seen[16];
	uint seenCount = 0;
	// 5.02: the tracks whose media clones one that is further on in the header
	Common::Array<uint> pendingClones;

	// the atoms of an expanded header are taken as the original takes them: one that does not fit its
	// parent is not read, nor are the ones after it
	while (nextAtom(c, atom, depth > 0)) {
		// these atoms may be there once
		if (!isLegacy(_version) && (atom.type == kTagMvhd || atom.type == kTagClip || atom.type == kTagUdta || atom.type == kTagCtab ||
				atom.type == kTagMdra || atom.type == kTagCmov || atom.type == kTagRmra || (atom.type == kTagCode && _version >= kVersion4_12))) {
			for (uint i = 0; i < seenCount; i++) {
				if (seen[i] == atom.type)
					return false;
			}

			seen[seenCount++] = atom.type;
		}

		switch (atom.type) {
		case kTagMvhd:
			// a header after the data reference or the compressed header is refused
			if (!isLegacy(_version) && (sawDataReference || sawCompressed))
				return false;

			sawHeader = true;
			if (!haveHeader)
				haveHeader = readMvhd(atom.data, atom.size);
			break;
		case kTagTrak:
			readTrak(atom.data, atom.size);
			if (_version >= kVersion5_02 && _info.tracks.back().media.cloneSourceTrackId != 0) {
				const int shared = shareCloneTables(_info.tracks.size() - 1);
				if (shared < 0)
					return false;

				if (shared == 0)
					pendingClones.push_back(_info.tracks.size() - 1);
			}
			break;
		case kTagClip: {
			Cursor inner(atom.data, atom.size);
			AtomRef region;
			while (nextAtom(inner, region)) {
				if (region.type == kTagCrgn) {
					Cursor content(region.data, region.size);
					content.take(region.size, _info.clip);
				}
			}
			break;
		}
		case kTagCtab: {
			Cursor table(atom.data, atom.size);
			ColorTable colors;
			if (readColorTable(table, colors)) {
				_info.colorTable = colors;
				_info.hasColorTable = true;
			}
			break;
		}
		case kTagUdta:
			readUserData(atom.data, atom.size, _info.userData);
			break;
		case kTagMdra:
			if (!isLegacy(_version)) {
				if (sawHeader || sawCompressed)
					return false;

				sawDataReference = true;
				if (_allowReference && !readShortcut(atom.data, atom.size))
					return false;
			}
			break;
		case kTagRmra:
			if (!isLegacy(_version) && (sawHeader || sawCompressed))
				return false;

			if (!isLegacy(_version) && _allowReference && !readReferenceMovie(atom.data, atom.size))
				return false;
			break;
		case kTagCmov:
			// The compressed header comes before the movie header and is there once; after the
			// data reference it is refused from 4.1.2 on. Its expanded atoms add to the movie
			// that is read.
			if (isLegacy(_version)) {
				sawLegacyCompressed = _version >= kVersion2_01;
				break;
			}

			if (sawCompressed || sawHeader || (_version >= kVersion4_12 && sawDataReference))
				return false;

			sawCompressed = true;
			if (!readCmov(atom.data, atom.size, depth))
				return false;

			_info.headerWasCompressed = true;
			break;
		default:
			break;
		}
	}

	if (!haveHeader && !sawCompressed && sawLegacyCompressed)
		_refused = true;

	// bytes after the last atom that are not an atom header are refused, and so is a header whose size
	// is less than its own
	if (!isLegacy(_version) && c.remaining() > 0) {
		if (c.remaining() < 8)
			return false;

		const uint32 next = READ_BE_UINT32(c.pointer());
		if (next >= 2 && next < 8)
			return false;
	}

	const bool usable = haveHeader || sawCompressed || (_allowReference && (_info.hasShortcut || !_info.references.empty()));
	if (!usable)
		return false;

	// a clone that names a track that the header does not have is a header that is not usable
	for (uint i = 0; i < pendingClones.size(); i++) {
		if (shareCloneTables(pendingClones[i]) != 1)
			return false;
	}

	return true;
}

// The expanded header is a 'moov' atom that is whole in the bytes; what follows it is not looked at.
bool MovieParser::readExpandedMoov(const byte *data, uint32 size, int depth) {
	if (size < 8 || READ_BE_UINT32(data + 4) != kTagMoov)
		return false;

	const uint32 atomSize = READ_BE_UINT32(data);
	if (atomSize < 8 || atomSize > size) {
		warning("QuickTime: the expanded movie header does not fit its atom");
		return false;
	}

	return readMoov(data + 8, atomSize - 8, depth + 1);
}

bool MovieParser::readCmov(const byte *data, uint32 size, int depth) {
	if (depth >= kMaxCompressionDepth) {
		warning("QuickTime: compressed movie headers nest too deep");
		return false;
	}

	Cursor c(data, size);
	AtomRef atom;
	OSType compressor = 0;
	bool sawCompressor = false;
	bool sawData = false;

	// The atoms are taken in order: the data are expanded and read where they stand, so the
	// compressor must have been named before, and each atom may be there once
	while (nextAtom(c, atom)) {
		if (atom.type == kTagDcom) {
			if (sawCompressor || atom.size < 4)
				return false;

			sawCompressor = true;
			compressor = READ_BE_UINT32(atom.data);
		} else if (atom.type == kTagCmvd) {
			if (sawData || compressor == 0 || atom.size < 4)
				return false;

			sawData = true;
			if (compressor != kTagZlib && compressor != kTagAdec) {
				warning("QuickTime: unknown compression of the movie header");
				return false;
			}

			const uint32 uncompressedSize = READ_BE_UINT32(atom.data);
			const byte *compressed = atom.data + 4;
			const uint32 compressedSize = atom.size - 4;
			if (uncompressedSize == 0 || uncompressedSize >= kMaxExpandedHeader) {
				warning("QuickTime: unusable compressed movie header");
				return false;
			}

			// The size that the header gives is room for the data, which may be more than they need.
			// The room is not made up front: it grows with what the data expand to.
			Common::Array<byte> buffer;
			if (compressor == kTagZlib) {
				uint64 capacity = MIN<uint64>(uncompressedSize, 4096 + (uint64)compressedSize * 4);
				for (;;) {
					buffer.resize((uint32)capacity);
					unsigned long length = (unsigned long)capacity;
					if (Common::inflateZlib(buffer.data(), &length, compressed, compressedSize))
						break;

					if (capacity >= uncompressedSize) {
						warning("QuickTime: cannot uncompress the movie header");
						return false;
					}

					capacity = MIN<uint64>(uncompressedSize, capacity * 4);
				}
			} else {
				// no stream makes more than MlzDecoder::kMaxExpansion bytes of one
				if (uncompressedSize > kMaxMoovSize || (uint64)uncompressedSize > (uint64)compressedSize * MlzDecoder::kMaxExpansion) {
					warning("QuickTime: unusable compressed movie header");
					return false;
				}

				buffer.resize(uncompressedSize);
				if (!MlzDecoder::decompress(compressed, compressedSize, buffer.data(), uncompressedSize)) {
					warning("QuickTime: cannot expand the movie header");
					return false;
				}
			}

			if (!readExpandedMoov(buffer.data(), buffer.size(), depth))
				return false;
		}
	}

	return sawCompressor && sawData;
}

// The 'rmra' atom of a reference movie: one 'rmda' atom for each place where the movie can be.
// A header that is not well formed is refused as a whole.
bool MovieParser::readReferenceMovie(const byte *data, uint32 size) {
	if (size == 0)
		return true;

	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom, true)) {
		if (atom.type != kTagRmda)
			continue;

		ReferenceMovieEntry entry;
		if (!readReferenceEntry(atom.data, atom.size, entry))
			return false;

		_info.references.push_back(entry);
	}

	// from 4.1.2 the atom has to hold at least one 'rmda'
	return _version < kVersion4_12 || !_info.references.empty();
}

bool MovieParser::readReferenceEntry(const byte *data, uint32 size, ReferenceMovieEntry &entry) {
	if (size == 0)
		return true;

	Cursor c(data, size);
	AtomRef atom;
	OSType seen[8];
	uint seenCount = 0;

	while (nextAtom(c, atom, true)) {
		Cursor content(atom.data, atom.size);

		// these atoms may be there once, the ones of the releases that read them
		if (atom.type == kTagRdrf || atom.type == kTagRmdr || atom.type == kTagRmqu ||
				(_version >= kVersion4_12 && (atom.type == kTagRmla || atom.type == kTagRmcs || atom.type == kTagRmcr)) ||
				(_version >= kVersion5_02 && atom.type == kTagRnet)) {
			for (uint i = 0; i < seenCount; i++) {
				if (seen[i] == atom.type)
					return false;
			}

			seen[seenCount++] = atom.type;
		}

		switch (atom.type) {
		case kTagRdrf: {
			// the flags, the type of the data reference and its size, then the data reference
			entry.target.flags = content.u32();
			entry.target.type = content.u32();
			const uint32 referenceSize = content.u32();
			if (content.bad())
				return false;

			content.take(MIN<uint32>(referenceSize, content.remaining()), entry.target.data);
			entry.hasTarget = true;
			break;
		}
		case kTagRmvc: {
			ReferenceCheck check;
			check.kind = ReferenceCheck::kVersion;
			content.skip(4);
			check.selector = content.u32();
			check.value = content.u32();
			check.mask = content.u32();
			check.checkType = (int16)content.u16();
			entry.checks.push_back(check);
			break;
		}
		case kTagRmcd: {
			ReferenceCheck check;
			check.kind = ReferenceCheck::kComponent;
			content.skip(4);
			check.type = content.u32();
			check.subType = content.u32();
			check.manufacturer = content.u32();
			check.flags = content.u32();
			check.flagsMask = content.u32();
			check.minimumVersion = content.u32();
			entry.checks.push_back(check);
			break;
		}
		case kTagRmdr:
			content.skip(4);
			entry.dataRate = content.u32();
			entry.hasDataRate = true;
			break;
		case kTagRmqu:
			// 3.0 takes the first two bytes of the word as the quality
			entry.quality = _version >= kVersion4_12 ? content.u32() : content.u16();
			break;
		case kTagRmla:
			if (_version >= kVersion4_12) {
				content.skip(4);
				entry.language = content.u16();
			}
			break;
		case kTagRmcs:
			if (_version >= kVersion4_12) {
				content.skip(4);
				entry.cpuSpeed = content.u16();
			}
			break;
		case kTagRmcr:
			if (_version >= kVersion4_12) {
				ReferenceCheck check;
				check.kind = ReferenceCheck::kCpuRating;
				content.skip(4);
				check.flags = content.u32();
				check.rating = content.u16();
				entry.checks.push_back(check);
			}
			break;
		case kTagRnet:
			if (_version >= kVersion5_02) {
				// the flags, the number of types and the types
				content.skip(4);
				const int32 typeCount = (int32)content.u32();
				for (int32 i = 0; i < typeCount && content.remaining() >= 4; i++)
					entry.networkTypes.push_back(content.u32());

				entry.hasNetworkTypes = true;
			}
			break;
		default:
			break;
		}
	}

	// every place has its data reference
	return entry.hasTarget;
}

// The 'mdra' atom of a shortcut movie: a 'dref' atom with the type of the data reference and then
// the data reference.
bool MovieParser::readShortcut(const byte *data, uint32 size) {
	if (size == 0)
		return true;

	Cursor c(data, size);
	AtomRef atom;
	bool sawReference = false;
	while (nextAtom(c, atom, true)) {
		if (atom.type != kTagDref)
			continue;

		if (sawReference || atom.size < 4)
			return false;

		sawReference = true;
		Cursor content(atom.data, atom.size);
		_info.shortcut.type = content.u32();
		_info.shortcut.flags = 0;
		content.take(content.remaining(), _info.shortcut.data);
		_info.hasShortcut = true;
	}

	return sawReference;
}

// The fields of an image description that the movie holds as the host of the original stored them,
// least significant byte first, turned into the order of a movie file. The colour table after the
// fixed part is turned too.
void nativeDescriptionToFileOrder(const byte *description, uint32 size, Common::Array<byte> &out) {
	static const byte kWords[] = {12, 14, 16, 18, 32, 34, 48, 82, 84};
	static const byte kLongs[] = {0, 4, 8, 20, 24, 28, 36, 40, 44};
	const uint32 kFixedSize = 86;

	out.resize(size);
	for (uint32 i = 0; i < size; i++)
		out[i] = description[i];

	for (uint i = 0; i < ARRAYSIZE(kWords); i++) {
		if (kWords[i] + 2u <= size)
			WRITE_BE_UINT16(out.data() + kWords[i], READ_LE_UINT16(description + kWords[i]));
	}

	for (uint i = 0; i < ARRAYSIZE(kLongs); i++) {
		if (kLongs[i] + 4u <= size)
			WRITE_BE_UINT32(out.data() + kLongs[i], READ_LE_UINT32(description + kLongs[i]));
	}

	// a table of its own: the seed, the flags, the number of entries less one, and the entries
	if (size >= kFixedSize + 8 && READ_LE_UINT16(description + 84) == 0) {
		WRITE_BE_UINT32(out.data() + kFixedSize, READ_LE_UINT32(description + kFixedSize));
		WRITE_BE_UINT16(out.data() + kFixedSize + 4, READ_LE_UINT16(description + kFixedSize + 4));
		WRITE_BE_UINT16(out.data() + kFixedSize + 6, READ_LE_UINT16(description + kFixedSize + 6));

		const uint32 entries = (uint32)READ_LE_UINT16(description + kFixedSize + 6) + 1;
		for (uint32 i = 0; i < entries * 4 && kFixedSize + 8 + i * 2 + 2 <= size; i++)
			WRITE_BE_UINT16(out.data() + kFixedSize + 8 + i * 2, READ_LE_UINT16(description + kFixedSize + 8 + i * 2));
	}
}

// The content of a 'cmat' atom, or of a 'kmat' atom of a 'matt' atom: the picture of the matte.
// It is either a version and flags word (0 in the first byte) followed by the image description
// and the compressed picture, or, in a movie whose header has the version byte of the old
// writer, an 'mtid' atom with the image description and an 'mtda' atom with the picture. The matte
// is made into a 'kmat' atom of the first kind.
bool MovieParser::readMatte(const byte *data, uint32 size, Common::Array<byte> &matte) {
	Common::Array<byte> body;

	if (_nativeMatte) {
		Cursor c(data, size);
		AtomRef atom;
		AtomRef description = AtomRef(), picture = AtomRef();
		bool sawDescription = false;
		bool sawPicture = false;

		while (nextAtom(c, atom)) {
			if (atom.type == kTagMtid) {
				description = atom;
				sawDescription = true;
			} else if (atom.type == kTagMtda) {
				picture = atom;
				sawPicture = true;
			}
		}

		if (!sawDescription || !sawPicture)
			return false;

		body.resize(4);
		WRITE_BE_UINT32(body.data(), 0);

		Common::Array<byte> converted;
		nativeDescriptionToFileOrder(description.data, description.size, converted);
		for (uint i = 0; i < converted.size(); i++)
			body.push_back(converted[i]);

		for (uint32 i = 0; i < picture.size; i++)
			body.push_back(picture.data[i]);
	} else {
		if (size < 4 || (READ_BE_UINT32(data) >> 24) != 0)
			return false;

		body.resize(size);
		for (uint32 i = 0; i < size; i++)
			body[i] = data[i];
	}

	matte.resize(8 + body.size());
	WRITE_BE_UINT32(matte.data(), 8 + body.size());
	WRITE_BE_UINT32(matte.data() + 4, kTagKmat);
	for (uint i = 0; i < body.size(); i++)
		matte[8 + i] = body[i];

	return true;
}

bool MovieParser::readMvhd(const byte *data, uint32 size) {
	Cursor c(data, size);
	uint32 versionFlags = c.u32();
	bool wide = (versionFlags >> 24) == 1;
	_nativeMatte = (versionFlags >> 24) == 0xFF;

	MovieInfo header;
	header.creationTime = wide ? clampTo32(c.u64()) : c.u32();
	header.modificationTime = wide ? clampTo32(c.u64()) : c.u32();
	uint32 timeScale = c.u32();
	uint64 duration = wide ? c.u64() : c.u32();
	header.preferredRate = (Fixed)c.u32();
	header.preferredVolume = (int16)c.u16();
	c.skip(10);
	for (int row = 0; row < 3; row++)
		for (int column = 0; column < 3; column++)
			header.matrix.m[row][column] = (Fixed)c.u32();

	if (c.bad() || timeScale == 0 || timeScale > 0x7FFFFFFFu) {
		warning("QuickTime: unusable movie header");
		return false;
	}

	// a short tail leaves its fields at 0
	header.previewTime = (TimeValue)c.u32();
	header.previewDuration = (TimeValue)c.u32();
	header.posterTime = (TimeValue)c.u32();
	header.selectionTime = (TimeValue)c.u32();
	header.selectionDuration = (TimeValue)c.u32();
	header.currentTime = (TimeValue)c.u32();
	header.nextTrackId = c.u32();

	_info.timeScale = (TimeScale)timeScale;
	_info.duration = clampTo32(duration);
	_info.creationTime = header.creationTime;
	_info.modificationTime = header.modificationTime;
	_info.preferredRate = header.preferredRate;
	_info.preferredVolume = header.preferredVolume;
	_info.matrix = header.matrix;
	_info.previewTime = header.previewTime;
	_info.previewDuration = header.previewDuration;
	_info.posterTime = header.posterTime;
	_info.selectionTime = header.selectionTime;
	_info.selectionDuration = header.selectionDuration;
	_info.currentTime = header.currentTime;
	_info.nextTrackId = header.nextTrackId;
	return true;
}

void MovieParser::readTrak(const byte *data, uint32 size) {
	_info.tracks.push_back(TrackInfo());
	TrackInfo &track = _info.tracks.back();

	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom)) {
		switch (atom.type) {
		case kTagTkhd:
			readTkhd(atom.data, atom.size, track);
			break;
		case kTagEdts:
			readEdts(atom.data, atom.size, track);
			break;
		case kTagClip: {
			// The atom gives the region and the matte of the track, each of them nothing when it is
			// not there, even if a 'matt' atom came before
			track.clip.clear();
			track.matte.clear();

			Cursor inner(atom.data, atom.size);
			AtomRef region;
			while (nextAtom(inner, region)) {
				if (region.type == kTagCrgn) {
					Cursor content(region.data, region.size);
					content.take(region.size, track.clip);
				} else if (region.type == kTagCmat) {
					if (!readMatte(region.data, region.size, track.matte))
						track.matte.clear();
				}
			}
			break;
		}
		case kTagMatt: {
			// A track that has a matte keeps it
			if (!track.matte.empty())
				break;

			if (_nativeMatte) {
				Cursor inner(atom.data, atom.size);
				AtomRef child;
				while (nextAtom(inner, child)) {
					if (child.type == kTagKmat && !readMatte(child.data, child.size, track.matte))
						track.matte.clear();
				}
			} else {
				Cursor content(atom.data, atom.size);
				content.take(atom.size, track.matte);
			}
			break;
		}
		case kTagLoad: {
			Cursor content(atom.data, atom.size);
			track.load.startTime = (TimeValue)content.u32();
			track.load.duration = (TimeValue)content.u32();
			track.load.flags = content.u32();
			track.load.defaultHints = content.u32();
			track.hasLoad = !content.bad();
			break;
		}
		case kTagUdta:
			readUserData(atom.data, atom.size, track.userData);
			break;
		case kTagTref:
			readTref(atom.data, atom.size, track);
			break;
		case kTagMdia:
			readMdia(atom.data, atom.size, track.media);
			break;
		default:
			break;
		}
	}
}

void MovieParser::readTkhd(const byte *data, uint32 size, TrackInfo &track) {
	Cursor c(data, size);
	uint32 versionFlags = c.u32();
	bool wide = (versionFlags >> 24) == 1;

	track.flags = versionFlags & 0xFFFFFF;
	track.creationTime = wide ? clampTo32(c.u64()) : c.u32();
	track.modificationTime = wide ? clampTo32(c.u64()) : c.u32();
	track.id = c.u32();
	c.skip(4);
	track.duration = wide ? clampTo32(c.u64()) : c.u32();
	c.skip(8);
	track.layer = (int16)c.u16();
	track.alternateGroup = c.u16();
	track.volume = (int16)c.u16();
	c.skip(2);
	for (int row = 0; row < 3; row++)
		for (int column = 0; column < 3; column++)
			track.matrix.m[row][column] = (Fixed)c.u32();
	track.width = (Fixed)c.u32();
	track.height = (Fixed)c.u32();

	track.hasTkhd = !c.bad();
	if (!track.hasTkhd)
		warning("QuickTime: incomplete track header");
}

void MovieParser::readEdts(const byte *data, uint32 size, TrackInfo &track) {
	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom)) {
		if (atom.type == kTagElst)
			readElst(atom.data, atom.size, track);
	}
}

void MovieParser::readElst(const byte *data, uint32 size, TrackInfo &track) {
	Cursor c(data, size);
	uint32 versionFlags = c.u32();
	bool wide = (versionFlags >> 24) == 1;
	uint32 count = c.u32();
	if (c.bad())
		return;

	uint32 entrySize = wide ? 20 : 12;
	uint32 available = c.remaining() / entrySize;
	if (count > available) {
		warning("QuickTime: the edit list has %u entries, the atom holds %u", count, available);
		count = available;
	}

	track.hasEditList = true;
	track.edits.clear();
	track.edits.resize(count);
	for (uint32 i = 0; i < count; i++) {
		EditEntry &edit = track.edits[i];
		if (wide) {
			edit.duration = clampTo32(c.u64());
			int64 mediaTime = (int64)c.u64();
			edit.mediaTime = mediaTime > 0x7FFFFFFF ? 0x7FFFFFFF : (mediaTime < -1 ? -1 : (int32)mediaTime);
		} else {
			edit.duration = c.u32();
			edit.mediaTime = (int32)c.u32();
		}
		edit.rate = (Fixed)c.u32();
	}
}

void MovieParser::readUserData(const byte *data, uint32 size, Common::Array<UserDataItem> &items) {
	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom)) {
		if (atom.type == 0)
			continue;

		UserDataItem item;
		item.type = atom.type;
		Cursor content(atom.data, atom.size);
		content.take(atom.size, item.data);
		items.push_back(item);
	}
}

void MovieParser::readTref(const byte *data, uint32 size, TrackInfo &track) {
	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom)) {
		TrackReference reference;
		reference.type = atom.type;

		// The ids are 32 bit numbers; what is left of the atom after the last whole one is ignored
		Cursor ids(atom.data, atom.size);
		for (uint32 count = atom.size / 4; count > 0; count--)
			reference.trackIds.push_back(ids.u32());

		track.references.push_back(reference);
	}
}

void MovieParser::readMdia(const byte *data, uint32 size, MediaInfo &media) {
	Cursor c(data, size);
	AtomRef atom;

	// the handler tells how to read the sample descriptions, so it is read before 'minf'
	while (nextAtom(c, atom)) {
		if (atom.type == kTagMdhd)
			readMdhd(atom.data, atom.size, media);
		else if (atom.type == kTagHdlr)
			readHdlr(atom.data, atom.size, media.handler);
	}

	media.hasHdlr = media.handler.type != 0 || media.handler.subType != 0;
	media.type = media.handler.subType;
	media.kind = mediaKindOf(media.type);

	Cursor again(data, size);
	while (nextAtom(again, atom)) {
		if (atom.type == kTagMinf) {
			readMinf(atom.data, atom.size, media);
		} else if (atom.type == kTagImap) {
			Cursor content(atom.data, atom.size);
			content.take(atom.size, media.inputMap);
		} else if (atom.type == kTagClon && _version >= kVersion5_02) {
			// the flags, then the id of the track whose sample table this media uses
			Cursor content(atom.data, atom.size);
			const uint32 flags = content.u32();
			const uint32 sourceId = content.u32();
			if (!content.bad()) {
				media.cloneFlags = flags;
				media.cloneSourceTrackId = sourceId;
			}
		}
	}
}

// Make the media of a track that clones another one use the sample table, the data references and
// the duration of the media that it names. The track is found by its id among the others.
// Answers 1 when it shares them, 0 when no other track has the id, and -1 when the media has no
// handler that could share them.
int MovieParser::shareCloneTables(uint index) {
	MediaInfo &clone = _info.tracks[index].media;
	const MediaInfo *source = nullptr;

	for (uint i = 0; i < _info.tracks.size() && !source; i++) {
		if (i != index && _info.tracks[i].id == clone.cloneSourceTrackId)
			source = &_info.tracks[i].media;
	}

	if (!source)
		return 0;

	if (clone.type == 0)
		return -1;

	clone.samples = source->samples;
	clone.dataRefs = source->dataRefs;
	clone.duration = source->duration;
	return 1;
}

void MovieParser::readMdhd(const byte *data, uint32 size, MediaInfo &media) {
	Cursor c(data, size);
	uint32 versionFlags = c.u32();
	bool wide = (versionFlags >> 24) == 1;

	media.creationTime = wide ? clampTo32(c.u64()) : c.u32();
	media.modificationTime = wide ? clampTo32(c.u64()) : c.u32();
	uint32 timeScale = c.u32();
	media.duration = wide ? clampTo32(c.u64()) : c.u32();
	media.language = c.u16();
	media.quality = c.u16();

	media.timeScale = timeScale > 0x7FFFFFFFu ? 0 : (TimeScale)timeScale;
	media.hasMdhd = !c.bad();
	if (!media.hasMdhd)
		warning("QuickTime: incomplete media header");
}

void MovieParser::readHdlr(const byte *data, uint32 size, HandlerInfo &handler) {
	Cursor c(data, size);
	c.skip(4);
	handler.type = c.u32();
	handler.subType = c.u32();
	handler.manufacturer = c.u32();
	handler.flags = c.u32();
	handler.flagsMask = c.u32();
	handler.name.clear();

	if (c.bad()) {
		handler.type = 0;
		handler.subType = 0;
		return;
	}

	if (c.remaining() == 0)
		return;

	// a Pascal string in a movie, a C string in a file of the MPEG-4 family
	if (handler.type == MKTAG('m', 'h', 'l', 'r') || handler.type == MKTAG('d', 'h', 'l', 'r')) {
		uint32 length = c.u8();
		if (length > c.remaining())
			length = c.remaining();
		handler.name = readFixedString(c, length);
	} else {
		handler.name = readFixedString(c, c.remaining());
	}
}

void MovieParser::readMinf(const byte *data, uint32 size, MediaInfo &media) {
	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom)) {
		Cursor content(atom.data, atom.size);
		switch (atom.type) {
		case kTagVmhd:
			content.skip(4);
			media.graphicsMode = content.u16();
			for (int i = 0; i < 3; i++)
				media.opColor[i] = content.u16();
			break;
		case kTagSmhd:
			content.skip(4);
			media.balance = (int16)content.u16();
			break;
		case kTagGmhd:
			readGmhd(atom.data, atom.size, media);
			break;
		case kTagHdlr:
			readHdlr(atom.data, atom.size, media.dataHandler);
			break;
		case kTagDinf: {
			Cursor inner(atom.data, atom.size);
			AtomRef child;
			while (nextAtom(inner, child)) {
				if (child.type == kTagDref)
					readDref(child.data, child.size, media);
			}
			break;
		}
		case kTagStbl:
			readStbl(atom.data, atom.size, media);
			break;
		case kTagCode:
			content.take(atom.size, media.propertyAtoms);
			break;
		default:
			break;
		}
	}
}

void MovieParser::readGmhd(const byte *data, uint32 size, MediaInfo &media) {
	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom)) {
		Cursor content(atom.data, atom.size);
		if (atom.type != kTagGmin) {
			UserDataItem item;
			item.type = atom.type;
			content.take(atom.size, item.data);
			media.mediaInfoAtoms.push_back(item);
			continue;
		}

		content.skip(4);
		media.graphicsMode = content.u16();
		for (int i = 0; i < 3; i++)
			media.opColor[i] = content.u16();
		media.balance = (int16)content.u16();
	}
}

void MovieParser::readDref(const byte *data, uint32 size, MediaInfo &media) {
	Cursor c(data, size);
	c.skip(4);
	uint32 count = c.u32();
	media.dataRefs.clear();

	for (uint32 i = 0; i < count && c.remaining() >= 12; i++) {
		uint32 entrySize = READ_BE_UINT32(c.pointer());
		if (entrySize < 12) {
			warning("QuickTime: data reference too small");
			break;
		}
		if (entrySize > c.remaining())
			entrySize = c.remaining();

		Cursor entry(c.pointer(), entrySize);
		c.skip(entrySize);
		entry.skip(4);

		DataRefEntry ref;
		ref.type = entry.u32();
		ref.flags = entry.u32() & 0xFFFFFF;
		entry.take(entry.remaining(), ref.data);
		media.dataRefs.push_back(ref);
	}
}

void MovieParser::readStbl(const byte *data, uint32 size, MediaInfo &media) {
	media.samples = SampleTable();
	SampleTable &table = media.samples;

	Cursor c(data, size);
	AtomRef atom;
	while (nextAtom(c, atom)) {
		switch (atom.type) {
		case kTagStsd:
			readStsd(atom.data, atom.size, media.kind, table);
			break;
		case kTagStts:
			readStts(atom.data, atom.size, table);
			break;
		case kTagStsc:
			readStsc(atom.data, atom.size, table);
			break;
		case kTagStsz:
			readStsz(atom.data, atom.size, table);
			break;
		case kTagStco:
			readChunkOffsets(atom.data, atom.size, false, table);
			break;
		case kTagCo64:
			readChunkOffsets(atom.data, atom.size, true, table);
			break;
		case kTagStss:
			readStss(atom.data, atom.size, table);
			break;
		default:
			break;
		}
	}

	table.finish();
}

void MovieParser::readStsd(const byte *data, uint32 size, MediaKind kind, SampleTable &table) {
	Cursor c(data, size);
	c.skip(4);
	uint32 count = c.u32();
	if (c.bad())
		return;

	table.hasStsd = true;
	table.descriptions.clear();

	// the count is a signed number
	if ((int32)count >= (int32)kMaxDescriptions || (_version < kVersion2_12 && (int32)count < 0)) {
		warning("QuickTime: %u sample descriptions are refused", count);
		table.descriptionLimitExceeded = true;
		return;
	}

	for (uint32 i = 0; i < count && c.remaining() >= 16; i++) {
		uint32 entrySize = READ_BE_UINT32(c.pointer());
		if (entrySize < 16) {
			warning("QuickTime: sample description too small");
			break;
		}
		if (entrySize > c.remaining()) {
			warning("QuickTime: sample description cut short");
			entrySize = c.remaining();
		}

		SampleDescription description;
		readDescription(c.pointer(), entrySize, kind, description);
		table.descriptions.push_back(description);
		c.skip(entrySize);
	}

	if (table.descriptions.size() < count)
		warning("QuickTime: %u sample descriptions declared, %u read", count, table.descriptions.size());
}

void MovieParser::readDescription(const byte *data, uint32 size, MediaKind kind, SampleDescription &description) {
	Cursor c(data, size);
	c.skip(4);
	description.kind = kind;
	description.format = c.u32();
	c.skip(6);
	description.dataRefIndex = c.u16();

	Cursor raw = c;
	raw.take(raw.remaining(), description.data);

	if (kind == kMediaVideo) {
		VideoFields &v = description.video;
		readVideoFields(c, v);
		if (c.bad())
			return;

		// the colour table of a description that carries its own
		if (v.clutId == 0 && (v.depth & 0x20) == 0 && v.depth >= 1 && v.depth <= 8 && c.remaining() >= 8) {
			Cursor probe = c;
			if (readColorTable(probe, v.colorTable)) {
				v.hasColorTable = true;
				c = probe;
			}
		}
		readExtensions(c, description.extensions);
	} else if (kind == kMediaSound) {
		readSoundFields(c, description.sound);
		if (!c.bad())
			readExtensions(c, description.extensions);
	}
}

void MovieParser::readStts(const byte *data, uint32 size, SampleTable &table) {
	Cursor c(data, size);
	c.skip(4);
	uint32 count = c.u32();
	if (c.bad())
		return;

	table.hasStts = true;
	if (count > c.remaining() / 8) {
		warning("QuickTime: 'stts' declares %u entries, %u present", count, c.remaining() / 8);
		count = c.remaining() / 8;
	}

	table.timeToSample.resize(count);
	for (uint32 i = 0; i < count; i++) {
		table.timeToSample[i].count = c.u32();
		table.timeToSample[i].duration = c.u32();
	}
}

void MovieParser::readStsc(const byte *data, uint32 size, SampleTable &table) {
	Cursor c(data, size);
	c.skip(4);
	uint32 count = c.u32();
	if (c.bad())
		return;

	table.hasStsc = true;
	if (count > c.remaining() / 12) {
		warning("QuickTime: 'stsc' declares %u entries, %u present", count, c.remaining() / 12);
		count = c.remaining() / 12;
	}

	table.sampleToChunk.resize(count);
	for (uint32 i = 0; i < count; i++) {
		table.sampleToChunk[i].firstChunk = c.u32() - 1;
		table.sampleToChunk[i].samplesPerChunk = c.u32();
		table.sampleToChunk[i].descriptionId = c.u32();
	}
}

void MovieParser::readStsz(const byte *data, uint32 size, SampleTable &table) {
	Cursor c(data, size);
	c.skip(4);
	table.constantSize = c.u32();
	table.declaredSamples = c.u32();
	if (c.bad())
		return;

	table.hasStsz = true;
	table.sizes.clear();
	if (table.constantSize != 0)
		return;

	uint32 count = table.declaredSamples;
	if (count > c.remaining() / 4) {
		warning("QuickTime: 'stsz' declares %u samples, %u present", count, c.remaining() / 4);
		count = c.remaining() / 4;
	}

	table.sizes.resize(count);
	for (uint32 i = 0; i < count; i++)
		table.sizes[i] = c.u32();
}

void MovieParser::readChunkOffsets(const byte *data, uint32 size, bool wide, SampleTable &table) {
	Cursor c(data, size);
	c.skip(4);
	uint32 count = c.u32();
	if (c.bad())
		return;

	uint32 entrySize = wide ? 8 : 4;
	table.hasStco = true;
	if (count > c.remaining() / entrySize) {
		warning("QuickTime: chunk offset table declares %u entries, %u present", count, c.remaining() / entrySize);
		count = c.remaining() / entrySize;
	}

	table.chunkOffsets.resize(count);
	for (uint32 i = 0; i < count; i++)
		table.chunkOffsets[i] = wide ? c.u64() : c.u32();
}

void MovieParser::readStss(const byte *data, uint32 size, SampleTable &table) {
	Cursor c(data, size);
	c.skip(4);
	uint32 count = c.u32();
	if (c.bad())
		return;

	table.hasStss = true;
	if (count > c.remaining() / 4) {
		warning("QuickTime: 'stss' declares %u entries, %u present", count, c.remaining() / 4);
		count = c.remaining() / 4;
	}

	table.syncSamples.resize(count);
	for (uint32 i = 0; i < count; i++)
		table.syncSamples[i] = c.u32() - 1;
}

} // End of anonymous namespace

bool parse(Common::SeekableReadStream *stream, Version version, MovieInfo &info) {
	info = MovieInfo();
	if (!stream)
		return false;

	MovieParser parser(version, info);
	if (parser.findMovie(stream, 0))
		return true;

	info = MovieInfo();
	return false;
}

bool parseMovieOrReference(Common::SeekableReadStream *stream, Version version, MovieInfo &info) {
	info = MovieInfo();
	if (!stream)
		return false;

	MovieParser parser(version, info, !isLegacy(version));
	if (parser.findMovie(stream, 0))
		return true;

	info = MovieInfo();
	return false;
}

namespace {

// Does the candidate replace the track that is selected?
bool preferCandidate(const TrackInfo &candidate, const TrackInfo &selected, const SelectionHints &hints) {
	if (candidate.layer != selected.layer)
		return candidate.layer < selected.layer;

	if (selected.alternateGroup != 0 && candidate.alternateGroup == selected.alternateGroup) {
		bool selectedSpeaks = selected.media.language == hints.systemLanguage;
		bool candidateSpeaks = candidate.media.language == hints.systemLanguage;
		if (selectedSpeaks && !candidateSpeaks)
			return false;
		if (!selectedSpeaks && candidateSpeaks)
			return true;

		uint16 mask = hints.displayBits > 16 ? 32 : hints.displayBits;
		int32 quality = (int32)(mask & selected.media.quality) - (int32)(mask & candidate.media.quality);
		if (quality != 0)
			return quality < 0;
	}

	return candidate.id > selected.id;
}

} // End of anonymous namespace

void selectTracks(const MovieInfo &movie, Version version, const SelectionHints &hints, TrackSelection &selection) {
	selection = TrackSelection();
	int bestSound = -1;

	for (uint i = 0; i < movie.tracks.size(); i++) {
		const TrackInfo &track = movie.tracks[i];
		int *slot = nullptr;

		switch (track.media.kind) {
		case kMediaVideo:
			slot = &selection.video;
			break;
		case kMediaSound:
			slot = &bestSound;
			break;
		case kMediaText:
			slot = version >= kVersion2_01 ? &selection.text : nullptr;
			break;
		case kMediaSprite:
			slot = version >= kVersion2_12 ? &selection.sprite : nullptr;
			break;
		case kMediaMpeg:
			slot = version >= kVersion2_01 ? &selection.mpeg : nullptr;
			break;
		case kMediaMusic:
			slot = version >= kVersion2_01 ? &selection.music : nullptr;
			break;
		default:
			break;
		}

		if (!slot || !track.hasTkhd || !track.media.hasMdhd)
			continue;
		if (version >= kVersion2_01 && !track.inMovie())
			continue;

		bool selfContained = !track.media.dataRefs.empty() && track.media.dataRefs[0].type == kTagAlis && track.media.dataRefs[0].selfContained();
		if (!selfContained && !hints.allowExternalData)
			continue;

		if (track.media.kind == kMediaSound && version >= kVersion2_01)
			selection.sound.push_back(i);
		else if (*slot < 0 || preferCandidate(track, movie.tracks[*slot], hints))
			*slot = i;
	}

	if (version < kVersion2_01 && bestSound >= 0)
		selection.sound.push_back(bestSound);
}

Common::String dataRefPath(const DataRefEntry &entry) {
	if (entry.type == kTagUrl) {
		Common::String url;
		for (uint i = 0; i < entry.data.size() && entry.data[i] != 0; i++)
			url += (char)entry.data[i];
		return url;
	}

	if (entry.type != kTagAlis || entry.data.size() < 138)
		return Common::String();

	// a Macintosh alias record
	Cursor c(entry.data.data(), entry.data.size());
	c.skip(10);
	uint32 volumeLength = MIN<uint32>(27, c.u8());
	Common::String volume = readFixedString(c, volumeLength);
	c.skip(27 - volumeLength);
	c.skip(12);
	uint32 nameLength = MIN<uint32>(63, c.u8());
	Common::String name = readFixedString(c, nameLength);
	c.skip(63 - nameLength);
	c.skip(16);
	c.skip(4);   // the levels from and to
	c.skip(16);

	Common::String path;
	for (int16 tag = 0; tag != -1 && !c.bad() && c.remaining() >= 4;) {
		tag = (int16)c.u16();
		uint32 length = c.u16();
		length += length & 1;
		if (length > c.remaining())
			break;

		if (tag == 2) {
			path = readFixedString(c, length);
			if (path.hasPrefix(volume))
				path = Common::String(path.c_str() + volume.size());
		} else {
			c.skip(length);
		}
	}

	return path.empty() ? name : path;
}

} // End of namespace QuickTime
