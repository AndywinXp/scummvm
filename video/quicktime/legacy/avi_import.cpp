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

#include "video/quicktime/legacy/avi_import.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/avi.h"
#include "video/quicktime/common/timemap.h"
#include "video/quicktime/legacy/errors.h"

namespace QuickTimeLegacy {

using namespace QuickTime;

namespace {

const TimeScale kMovieTimeScale = 600;

// The volume that the movie of an AVI file has: full volume
const int16 kMovieVolume = 256;

// The usage flags of a track of a new movie: enabled, in the movie, in the preview and in the
// poster
const uint32 kNewTrackFlags = 0x0F;

// The most colours that a table after a bitmap header may announce, and the most entries that an
// index may announce, before the importer gives up on the memory for them
const uint32 kMaxPaletteColors = 0x10000;
const uint32 kMaxIndexEntries = 0x1000000;

// A chunk as the functions of the multimedia input and output of Windows give it: its tag, its
// size, the form type of a list and where its data starts
struct RiffChunk {
	OSType id;
	uint32 size;
	OSType form;
	uint32 dataOffset;

	RiffChunk() : id(0), size(0), form(0), dataOffset(0) {}
};

// What those functions do to a file that is read from the start to the end: they keep a position,
// find chunks by stepping over the chunks that follow it (with the pad byte of each) and read the
// bytes that are there
class RiffReader {
public:
	enum Search {
		kFindChunk,
		kFindRiff,
		kFindList
	};

	explicit RiffReader(const AviFile &file) : _file(file), _position(0) {}

	void seek(uint32 position) { _position = position; }
	uint32 position() const { return _position; }

	// Read the bytes that the file has at the position, at most count of them; the position follows
	// what was read.
	uint32 read(byte *buffer, uint32 count) {
		const uint64 size = _file.size();
		const uint32 available = _position >= size ? 0 : (uint32)MIN<uint64>(count, size - _position);
		if (available && _file.read(_position, available, buffer))
			_position += available;
		else
			return 0;

		return available;
	}

	// Find the chunk that the search names among those that follow the position, up to the end of
	// the parent.
	//
	// @param chunk   Names what is looked for (the tag, or the form type) and receives the chunk
	//                that is found.
	// @param parent  The chunk whose data is searched, or 0 for the whole file.
	bool descend(RiffChunk &chunk, const RiffChunk *parent, Search search) {
		const uint32 parentEnd = parent ? parent->dataOffset + parent->size : 0xFFFFFFFFu;

		for (;;) {
			if (_position >= parentEnd)
				return false;

			RiffChunk candidate;
			if (!readHeader(candidate))
				return false;

			bool found;
			if (search == kFindChunk)
				found = candidate.id == chunk.id;
			else if (search == kFindRiff)
				found = candidate.id == kAviRiff && candidate.form == chunk.form;
			else
				found = candidate.id == kAviList && candidate.form == chunk.form;

			if (found) {
				chunk = candidate;
				return true;
			}

			_position = end(candidate);
		}
	}

	// Go to the end of a chunk, after its pad byte.
	void ascend(const RiffChunk &chunk) { _position = end(chunk); }

private:
	static uint32 end(const RiffChunk &chunk) { return chunk.dataOffset + chunk.size + (chunk.size & 1); }

	// the header of a chunk; a list has its form type read with it
	bool readHeader(RiffChunk &chunk) {
		const uint32 start = _position;
		if (!_file.readTag(start, chunk.id) || !_file.readNumber(start + 4, chunk.size))
			return false;

		chunk.dataOffset = start + 8;
		_position = start + 8;
		if (chunk.id == kAviRiff || chunk.id == kAviList) {
			if (!_file.readTag(start + 8, chunk.form))
				return false;

			_position = start + 12;
		}

		return true;
	}

	const AviFile &_file;
	uint32 _position;
};

// The decimal number that two characters of a tag stand for, as the code of the original computes
// it from the characters as signed bytes
int32 streamOfTag(OSType tag) {
	return 10 * (int8)(tag >> 24) + (int8)(tag >> 16) - 528;
}

class AviReader {
public:
	AviReader(const AviFile &file, Version version) : _file(file), _version(version), _riff(file),
			_videoStream(-1), _audioStream(-1) {}

	ComponentResult run(MovieInfo &info);

private:
	ComponentResult readHeaders();
	ComponentResult findMovieList(uint32 &firstChunk);
	ComponentResult readIndex(uint32 firstChunk, int32 &adjustment);
	void makeVideoTrack(int32 adjustment, MovieInfo &info);
	void makeSoundTrack(int32 adjustment, MovieInfo &info);
	int32 mulDiv(int32 value, int32 multiplier, int32 divisor) const { return legacyMulDiv(value, multiplier, divisor, _version >= kVersion2_01); }

	const AviFile &_file;
	Version _version;
	RiffReader _riff;
	RiffChunk _top;

	AviMainHeader _main;
	AviStreamHeader _videoHeader;
	AviBitmapInfo _bitmap;
	Common::Array<byte> _palette;
	AviWaveFormat _wave;
	int32 _videoStream;
	int32 _audioStream;
	Common::Array<AviIndexEntry> _index;
	TimeValue _videoDuration;
	TimeValue _soundDuration;
};

ComponentResult AviReader::readHeaders() {
	_top.id = kAviRiff;
	_top.form = kAviForm;
	_riff.seek(0);
	if (!_riff.descend(_top, nullptr, RiffReader::kFindRiff))
		return kInvalidMovie;

	RiffChunk headers;
	headers.form = kAviHeaderList;
	if (!_riff.descend(headers, &_top, RiffReader::kFindList))
		return kInvalidMovie;

	RiffChunk mainChunk;
	mainChunk.id = kAviMainHeaderTag;
	if (!_riff.descend(mainChunk, &headers, RiffReader::kFindChunk))
		return kInvalidMovie;

	byte mainBytes[AviMainHeader::kSize];
	memset(mainBytes, 0, sizeof(mainBytes));
	_riff.read(mainBytes, sizeof(mainBytes));
	parseAviMainHeader(mainBytes, sizeof(mainBytes), _main);

	if ((_main.flags & kAviHasIndex) == 0)
		return kInvalidMovie;

	for (int32 stream = 0; stream < (int32)_main.streamCount; stream++) {
		RiffChunk streamList;
		streamList.form = kAviStreamList;
		if (!_riff.descend(streamList, &headers, RiffReader::kFindList))
			return kInvalidMovie;

		RiffChunk headerChunk;
		headerChunk.id = kAviStreamHeaderTag;
		if (!_riff.descend(headerChunk, &streamList, RiffReader::kFindChunk))
			return kInvalidMovie;

		byte headerBytes[AviStreamHeader::kSize];
		memset(headerBytes, 0, sizeof(headerBytes));
		_riff.read(headerBytes, sizeof(headerBytes));
		_riff.ascend(headerChunk);

		AviStreamHeader header;
		parseAviStreamHeader(headerBytes, sizeof(headerBytes), header);

		if (header.type == kAviVideoStream) {
			_videoHeader = header;

			RiffChunk formatChunk;
			formatChunk.id = kAviStreamFormatTag;
			if (!_riff.descend(formatChunk, &streamList, RiffReader::kFindChunk))
				return kInvalidMovie;

			byte bitmapBytes[AviBitmapInfo::kSize];
			memset(bitmapBytes, 0, sizeof(bitmapBytes));
			_riff.read(bitmapBytes, sizeof(bitmapBytes));
			parseAviBitmapInfo(bitmapBytes, sizeof(bitmapBytes), _bitmap);

			_palette.clear();
			if (_bitmap.colorsUsed) {
				if (_bitmap.colorsUsed > kMaxPaletteColors)
					return kInsufficientMemory;

				_palette.resize(4 * _bitmap.colorsUsed);
				memset(_palette.data(), 0, _palette.size());
				_riff.read(_palette.data(), _palette.size());
			}

			_videoStream = stream;
			_riff.ascend(formatChunk);
		} else if (header.type == kAviAudioStream) {
			RiffChunk formatChunk;
			formatChunk.id = kAviStreamFormatTag;
			if (!_riff.descend(formatChunk, &streamList, RiffReader::kFindChunk))
				return kInvalidMovie;

			byte waveBytes[AviWaveFormat::kSize];
			memset(waveBytes, 0, sizeof(waveBytes));
			_riff.read(waveBytes, sizeof(waveBytes));
			parseAviWaveFormat(waveBytes, sizeof(waveBytes), _wave);
			_audioStream = stream;
			_riff.ascend(formatChunk);
		}

		_riff.ascend(streamList);
	}

	return kNoErr;
}

ComponentResult AviReader::findMovieList(uint32 &firstChunk) {
	_riff.ascend(_top);

	// the list of the movie data: its first chunk follows the form type
	_riff.seek(0);
	_top = RiffChunk();
	_top.id = kAviRiff;
	_top.form = kAviForm;
	if (!_riff.descend(_top, nullptr, RiffReader::kFindRiff))
		return kInvalidMovie;

	RiffChunk movies;
	movies.form = kAviMovieList;
	if (!_riff.descend(movies, &_top, RiffReader::kFindList))
		return kInvalidMovie;

	firstChunk = movies.dataOffset + 4;
	return kNoErr;
}

ComponentResult AviReader::readIndex(uint32 firstChunk, int32 &adjustment) {
	_riff.seek(0);
	_top = RiffChunk();
	_top.id = kAviRiff;
	_top.form = kAviForm;
	if (!_riff.descend(_top, nullptr, RiffReader::kFindRiff))
		return kInvalidMovie;

	RiffChunk indexChunk;
	indexChunk.id = kAviIndexTag;
	if (!_riff.descend(indexChunk, &_top, RiffReader::kFindChunk))
		return kInvalidMovie;

	// the memory for the entries has to be there: an index that lists none or more than the
	// allocator of the original gives is refused
	const uint32 announced = indexChunk.size >> 4;
	if (announced == 0 || announced > kMaxIndexEntries)
		return kInsufficientMemory;

	// the entries that the file holds; the rest of a file that was cut stays empty
	const uint64 room = _file.size() > indexChunk.dataOffset ? (_file.size() - indexChunk.dataOffset) / AviIndexEntry::kSize : 0;
	const uint32 count = (uint32)MIN<uint64>(announced, room);

	Common::Array<byte> bytes;
	if (count && !_file.read(indexChunk.dataOffset, count * AviIndexEntry::kSize, bytes))
		return kInvalidMovie;

	_index.resize(count);
	for (uint32 i = 0; i < count; i++) {
		const byte *entry = bytes.data() + i * AviIndexEntry::kSize;
		_index[i].id = READ_BE_UINT32(entry);
		_index[i].flags = READ_LE_UINT32(entry + 4);
		_index[i].offset = READ_LE_UINT32(entry + 8);
		_index[i].size = READ_LE_UINT32(entry + 12);
	}

	// the offsets of the index count from the start of the file when the first one is where the
	// first chunk is, else from the form type of the list; they point at the header of a chunk,
	// which is 8 bytes before its data
	if (count && _index[0].offset == firstChunk)
		adjustment = 8;
	else
		adjustment = (int32)(firstChunk + 4);

	return kNoErr;
}

void AviReader::makeVideoTrack(int32 adjustment, MovieInfo &info) {
	const int32 microSeconds = (int32)_main.microSecondsPerFrame;

	// the frames: the entries of the video stream that are not lists and have a time, as many as
	// the main header says
	SampleTable table;
	Common::Array<int32> starts;
	for (uint i = 0; i < _index.size(); i++) {
		const AviIndexEntry &entry = _index[i];
		if ((entry.flags & (kAviIndexList | kAviIndexNoTime)) != 0 || streamOfTag(entry.id) != _videoStream || starts.size() >= _main.totalFrames)
			continue;

		// each frame starts where the frame time of the header puts it, in ticks of the movie
		// rounded from tenths
		const int32 tenths = mulDiv((int32)((uint32)starts.size() * kMovieTimeScale), microSeconds, 100000);
		if (entry.flags & kAviIndexKeyFrame)
			table.syncSamples.push_back(starts.size());

		table.chunkOffsets.push_back((uint32)(adjustment + (int32)entry.offset));
		table.sizes.push_back(entry.size);
		starts.push_back((tenths + 5) / 10);
	}

	// the table lists the sync samples only when some frame is not one
	const bool someFrameDepends = table.syncSamples.size() != starts.size();
	if (!someFrameDepends)
		table.syncSamples.clear();

	const int32 mediaDuration = (mulDiv((int32)(_videoHeader.length * kMovieTimeScale), microSeconds, 100000) + 5) / 10;
	for (uint i = 0; i < starts.size(); i++) {
		// a frame lasts until the next one starts; the last one until the end of the media
		const int32 next = i + 1 < starts.size() ? starts[i + 1] : mediaDuration;
		const uint32 length = next > starts[i] ? (uint32)(next - starts[i]) : 0;
		if (!table.timeToSample.empty() && table.timeToSample.back().duration == length) {
			table.timeToSample.back().count++;
		} else {
			TimeToSampleEntry duration;
			duration.count = 1;
			duration.duration = length;
			table.timeToSample.push_back(duration);
		}
	}

	// every frame is a chunk of its own
	if (!starts.empty()) {
		SampleToChunkEntry chunk;
		chunk.firstChunk = 0;
		chunk.samplesPerChunk = 1;
		chunk.descriptionId = 1;
		table.sampleToChunk.push_back(chunk);
	}

	// the description of the frames: the decompressor named by the header of the stream, in lower
	// case
	SampleDescription description;
	description.kind = kMediaVideo;
	description.dataRefIndex = 1;
	char code[5] = {(char)(_videoHeader.handler >> 24), (char)(_videoHeader.handler >> 16), (char)(_videoHeader.handler >> 8), (char)_videoHeader.handler, 0};
	for (uint i = 0; i < 4 && code[i]; i++) {
		if (code[i] >= 'A' && code[i] <= 'Z')
			code[i] += 'a' - 'A';
	}

	description.format = MKTAG(code[0], code[1], code[2], code[3]);
	VideoFields &video = description.video;
	video.hRes = 0x480000;
	video.vRes = 0x480000;
	video.width = (uint16)_bitmap.width;
	video.height = (uint16)_bitmap.height;
	video.depth = _bitmap.bitCount;
	video.compressorName = "Microsoft AVI (" + Common::String(code, 4) + ")";

	if (_bitmap.colorsUsed) {
		video.clutId = 0;
		video.hasColorTable = true;
		video.colorTable.entries.resize(_bitmap.colorsUsed);
		for (uint32 i = 0; i < _bitmap.colorsUsed; i++) {
			ColorTableEntry &entry = video.colorTable.entries[i];
			entry.value = (uint16)i;
			entry.blue = (uint16)(_palette[4 * i] * 0x101);
			entry.green = (uint16)(_palette[4 * i + 1] * 0x101);
			entry.red = (uint16)(_palette[4 * i + 2] * 0x101);
		}
	} else {
		// no colours of its own: the standard table of the depth
		video.clutId = (int16)_bitmap.bitCount;
	}

	table.descriptions.push_back(description);
	table.constantSize = 0;
	table.declaredSamples = starts.size();
	table.hasStsd = table.hasStts = table.hasStsc = table.hasStsz = table.hasStco = true;
	table.hasStss = someFrameDepends;
	table.finish();

	TrackInfo track;
	track.hasTkhd = true;
	track.id = 1;
	track.flags = kNewTrackFlags;
	track.duration = (uint32)mediaDuration;
	track.width = (Fixed)((uint32)(uint16)(int16)_main.width << 16);
	track.height = (Fixed)((uint32)(uint16)(int16)_main.height << 16);

	MediaInfo &media = track.media;
	media.hasMdhd = true;
	media.hasHdlr = true;
	media.timeScale = kMovieTimeScale;
	media.duration = (uint32)mediaDuration;
	media.type = MKTAG('v', 'i', 'd', 'e');
	media.kind = kMediaVideo;
	media.samples = table;

	// the data of the media is the file that the movie was made of
	DataRefEntry reference;
	reference.type = MKTAG('a', 'l', 'i', 's');
	reference.flags = 1;
	media.dataRefs.push_back(reference);

	_videoDuration = mediaDuration;
	info.tracks.push_back(track);
}

void AviReader::makeSoundTrack(int32 adjustment, MovieInfo &info) {
	const uint32 channels = _wave.channels;
	const uint32 bits = _wave.bitsPerSample;
	const uint32 rate = _wave.samplesPerSecond;

	// a sample is played as a number of whole bytes: a format of fewer than 8 bits has no frame,
	// and the original has no sound for it
	const uint32 frameSize = channels * (bits >> 3);
	if (frameSize == 0 || rate == 0)
		return;

	SampleTable table;
	int32 frames = 0;
	int32 duration = 0;
	int32 firstPiece = -1;
	uint32 chunkFrames = 0;

	const uint32 aviSoundPieceBytes = _version >= kVersion2_12 ? 0x1000 : 0x8000;

	for (uint i = 0; i < _index.size(); i++) {
		const AviIndexEntry &entry = _index[i];
		if ((entry.flags & (kAviIndexList | kAviIndexNoTime)) != 0 || streamOfTag(entry.id) != _audioStream || (int32)entry.size <= 0)
			continue;

		// the bytes of the chunk are played in pieces of a number of bytes at most, each of a
		// number of whole frames
		int32 remaining = (int32)entry.size;
		uint32 offset = (uint32)(adjustment + (int32)entry.offset);
		uint32 inChunk = 0;
		do {
			const int32 bytes = MIN<int32>(remaining, (int32)aviSoundPieceBytes);
			const int32 pieceFrames = bytes / (int32)frameSize;
			inChunk += pieceFrames;
			frames += pieceFrames;
			duration = mulDiv(frames, kMovieTimeScale, (int32)rate);
			if (firstPiece < 0)
				firstPiece = (pieceFrames * kMovieTimeScale) / (int32)rate;

			remaining -= (int32)aviSoundPieceBytes;
		} while (remaining > 0);

		// the frames of the chunk are the whole frames of its bytes
		chunkFrames = inChunk;
		if (chunkFrames == 0)
			continue;

		table.chunkOffsets.push_back(offset);
		if (table.sampleToChunk.empty() || table.sampleToChunk.back().samplesPerChunk != chunkFrames) {
			SampleToChunkEntry run;
			run.firstChunk = table.chunkOffsets.size() - 1;
			run.samplesPerChunk = chunkFrames;
			run.descriptionId = 1;
			table.sampleToChunk.push_back(run);
		}
	}

	if (frames <= 0)
		return;

	SampleDescription description;
	description.kind = kMediaSound;
	description.dataRefIndex = 1;

	// played as it is: the number of channels and bits and the sample rate are all that the wave
	// format gives
	description.format = kAviPcmFormat;
	description.sound.channels = (uint16)channels;
	description.sound.sampleSize = (uint16)bits;
	description.sound.sampleRate = rate << 16;
	description.sound.sampleRateFloat = rate;

	TimeToSampleEntry run;
	run.count = frames;
	run.duration = 1;
	table.timeToSample.push_back(run);
	table.descriptions.push_back(description);
	table.constantSize = frameSize;
	table.declaredSamples = frames;
	table.hasStsd = table.hasStts = table.hasStsc = table.hasStsz = table.hasStco = true;
	table.finish();

	TrackInfo track;
	track.hasTkhd = true;
	track.id = info.tracks.size() + 1;
	track.flags = kNewTrackFlags;
	track.duration = (uint32)duration;
	track.volume = 0x100;

	// The sound is found where its pieces say it is. A release that notes the time at which a piece
	// ends has it a piece too early: the track starts after the first piece, whose time is cut to a
	// tick, which puts a start in the middle of the sound within a tick of where the original has
	// it.
	EditEntry edit;
	edit.duration = (uint32)duration;
	edit.mediaTime = 0;
	edit.rate = 0x10000;
	track.hasEditList = true;
	if (_version >= kVersion2_12 && firstPiece > 0) {
		EditEntry silence;
		silence.duration = (uint32)firstPiece;
		silence.mediaTime = -1;
		silence.rate = 0x10000;
		track.edits.push_back(silence);
	}

	track.edits.push_back(edit);

	MediaInfo &media = track.media;
	media.hasMdhd = true;
	media.hasHdlr = true;
	media.timeScale = (TimeScale)rate;
	media.duration = (uint32)frames;
	media.type = MKTAG('s', 'o', 'u', 'n');
	media.kind = kMediaSound;
	media.samples = table;

	DataRefEntry reference;
	reference.type = MKTAG('a', 'l', 'i', 's');
	reference.flags = 1;
	media.dataRefs.push_back(reference);

	_soundDuration = duration;
	info.tracks.push_back(track);
}

ComponentResult AviReader::run(MovieInfo &info) {
	_videoDuration = 0;
	_soundDuration = 0;

	ComponentResult result = readHeaders();
	if (result != kNoErr)
		return result;

	uint32 firstChunk = 0;
	result = findMovieList(firstChunk);
	if (result != kNoErr)
		return result;

	int32 adjustment = 0;
	result = readIndex(firstChunk, adjustment);
	if (result != kNoErr)
		return result;

	info.timeScale = kMovieTimeScale;
	info.preferredVolume = kMovieVolume;
	info.duration = (uint32)((mulDiv(15 * 40 * (int32)_main.totalFrames, (int32)_main.microSecondsPerFrame, 100000) + 5) / 10);

	if (_videoStream >= 0)
		makeVideoTrack(adjustment, info);

	// the sound track of 2.01 is made disabled and never enabled, and the sound tracks of the
	// library cannot be disabled: it is left out
	if (_audioStream >= 0 && _version >= kVersion2_12)
		makeSoundTrack(adjustment, info);

	if (info.tracks.empty())
		return kInvalidMovie;

	if (_version >= kVersion2_12)
		info.duration = (uint32)MAX(_videoDuration, _soundDuration);

	info.nextTrackId = info.tracks.size() + 1;
	return kNoErr;
}

} // End of anonymous namespace

AviImporter::AviImporter(Version version) : _version(version) {
}

bool AviImporter::recognizes(Common::SeekableReadStream *stream) {
	AviFile file(stream);
	OSType riff, form;
	return file.readTag(0, riff) && file.readTag(8, form) && riff == kAviRiff && form == kAviForm;
}

ComponentResult AviImporter::import(Common::SeekableReadStream *stream, MovieInfo &info) {
	AviFile file(stream);
	AviReader reader(file, _version);
	return reader.run(info);
}

MovieImporter *createAviImporter(Version version) {
	if (version < kVersion2_01)
		return nullptr;

	return new AviImporter(version);
}

} // End of namespace QuickTimeLegacy
