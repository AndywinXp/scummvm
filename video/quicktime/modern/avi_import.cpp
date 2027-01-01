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

#include "video/quicktime/modern/avi_import.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/avi.h"
#include "video/quicktime/modern/avi_media.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const TimeScale kMovieTimeScale = 600;

// The volume that a movie has when it is made empty and not read from a file of movie atoms: a hair
// under full volume
const int16 kNewMovieVolume = 255;

// The time scales of a video media: ticks of 600 or 2997 a second for the frame times that fit
// them, microseconds else
const TimeScale kTicksScale = 600;
const TimeScale kNtscScale = 2997;
const TimeScale kMicrosecondScale = 1000000;

// The two characters that start the chunks of a stream are '0' and '0' plus the place of the
// stream, which is the number kept here
const uint16 kFirstStreamNumber = 0x3030;

// The usage flags of a track of a new movie: enabled, in the movie, in the preview and in the
// poster
const uint32 kNewTrackFlags = 0x0F;

const int32 kMaxSoundReferenceBytes = 98304;

// The sound formats whose number is not the one of a Windows codec
const uint16 kFormatPcm = 0x0001;
const uint16 kFormatMsAdpcm = 0x0002;
const uint16 kFormatALaw = 0x0006;
const uint16 kFormatULaw = 0x0007;
const uint16 kFormatImaAdpcm = 0x0011;
const uint16 kFormatMp3 = 0x0055;

// The graphics mode of the video that a new media starts with: dither copy, and grey as the colour
// of the operation
const uint16 kDitherCopy = 0x40;
const uint16 kMidGrey = 0x8000;

// The Huffman tables that the Motion JPEG decompressor uses for the frames that have none: a 16 bit
// size and four tables
const byte kMotionJpegTables[418] = {
	0x01, 0xA2, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x01,
	0x00, 0x03, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x10, 0x00, 0x02, 0x01,
	0x03, 0x03, 0x02, 0x04, 0x03, 0x05, 0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D, 0x01, 0x02, 0x03,
	0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14,
	0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62,
	0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34,
	0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54,
	0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74,
	0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93,
	0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA,
	0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8,
	0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5,
	0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0x11,
	0x00, 0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77,
	0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
	0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0,
	0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
	0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
	0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
	0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
	0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5,
	0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3,
	0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
	0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
	0xF9, 0xFA,
};

// The codecs of QuickTime that name codes of AVI files as theirs, and the code that each one has. A
// code that no decompressor names stands for itself.
struct CodecName {
	uint32 aviCode;
	OSType codec;
};

const CodecName kCodecNames[] = {
	{0x01000000, MKTAG('W', 'R', 'L', 'E')},  // bitmaps in run lengths
	{MKTAG('C', 'R', 'A', 'M'), MKTAG('m', 's', 'v', 'c')},
	{MKTAG('d', 'm', 'b', '1'), MKTAG('d', 'm', 'b', '1')},
	{MKTAG('M', 'J', 'P', 'G'), MKTAG('d', 'm', 'b', '1')},
	{MKTAG('H', '2', '6', '3'), MKTAG('h', '2', '6', '3')},
	{0x00000000, MKTAG('W', 'R', 'A', 'W')},  // bitmaps that are not compressed
	{MKTAG('a', 'z', 'p', 'r'), MKTAG('r', 'p', 'z', 'a')}
};

OSType codecOf(uint32 aviCode, int32 height) {
	if (aviCode == MKTAG('D', 'V', 'S', 'D') || aviCode == MKTAG('d', 'v', 's', 'd') || aviCode == MKTAG('p', 'c', 'd', 'v'))
		return height == 576 ? MKTAG('d', 'v', 'c', 'p') : MKTAG('d', 'v', 'c', ' ');

	for (uint i = 0; i < ARRAYSIZE(kCodecNames); i++) {
		if (kCodecNames[i].aviCode == aviCode)
			return kCodecNames[i].codec;
	}

	return aviCode;
}

void appendBytes(Common::Array<byte> &out, const byte *data, uint32 size) {
	const uint32 start = out.size();
	out.resize(start + size);
	if (size)
		memcpy(out.data() + start, data, size);
}

void appendNumber(Common::Array<byte> &out, uint32 value) {
	byte bytes[4];
	WRITE_BE_UINT32(bytes, value);
	appendBytes(out, bytes, 4);
}

// A product of two 32 bit numbers as the original computed it, wrapping
int32 product(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

// The type of the user data item that an entry of the information list becomes: a copyright sign
// and three characters
OSType userDataTypeOf(OSType chunkId) {
	switch (chunkId) {
	case MKTAG('I', 'C', 'O', 'P'):
		return MKTAG(0xA9, 'c', 'p', 'y');
	case MKTAG('I', 'C', 'R', 'D'):
		return MKTAG(0xA9, 'd', 'a', 'y');
	case MKTAG('I', 'M', 'E', 'D'):
		return MKTAG(0xA9, 'f', 'm', 't');
	case MKTAG('I', 'N', 'A', 'M'):
		return MKTAG(0xA9, 'n', 'a', 'm');
	case MKTAG('I', 'S', 'B', 'J'):
		return MKTAG(0xA9, 'i', 'n', 'f');
	case MKTAG('I', 'S', 'R', 'C'):
		return MKTAG(0xA9, 's', 'r', 'c');
	case 0:
		return MKTAG(0xA9, 'i', 'n', 'f');
	default:
		return (chunkId & 0x00FFFFFF) | 0xA9000000;
	}
}

// One reference of the index that a stream has of its own: where the data of a chunk is and how
// large it is
struct IndexRecord {
	uint32 offset;
	uint32 sizeAndFlags;
};

// What one stream list of the headers becomes: a track, whose media is the stream when the importer
// takes it
struct StreamTrack {
	uint32 id;
	bool hasMedia;
	OSType mediaType;
	TimeScale mediaScale;
	Fixed width;
	Fixed height;
	int16 volume;
	AviMediaTable table;
	SampleDescription description;  // what the next samples are described by
	bool hasDescription;
	bool hasIndex;
	Common::Array<IndexRecord> index;

	StreamTrack() : id(0), hasMedia(false), mediaType(0), mediaScale(0), width(0), height(0), volume(0), hasDescription(false), hasIndex(false) {}
};

// A chunk of the movie list, wherever the importer learned of it
struct ChunkEntry {
	OSType id;
	uint32 flags;
	uint64 offset;  // of the header
	uint32 size;

	ChunkEntry() : id(0), flags(0), offset(0), size(0) {}
};

class AviReader {
public:
	AviReader(const AviFile &file, Version version) : _file(file), _version(version), _relativeOffsets(false), _moviPosition(0),
			_streamCounter(0), _videoStreamNumber(0), _audioStreamNumber(0), _videoRate(0), _videoTrack(-1), _soundTrack(-1), _frameDuration(0),
			_needsFieldExtension(false), _needsBitmapExtension(false) {}

	ComponentResult run(MovieInfo &info);

private:
	// The headers
	ComponentResult readHeaderList(uint64 formPosition);
	void readMainHeader(const AviChunk &chunk);
	void readStreamList(const AviChunk &list);
	void readStreamHeader(const AviChunk &chunk, uint place);
	void readStreamFormat(const AviChunk &chunk, uint place);
	void readVideoFormat(const Common::Array<byte> &bytes, uint place);
	void readSoundFormat(const Common::Array<byte> &bytes, uint place);
	void readSuperIndex(const AviChunk &chunk, uint place);
	void setVideoTimeScale(uint place);
	void readInfoList(uint64 start, uint32 size, MovieInfo &info);

	// The references to the samples
	ComponentResult readIndex(uint64 position);
	ComponentResult readMovieList(uint64 position);
	ComponentResult readMovieListHeader(uint64 position, int32 &size);
	ComponentResult readMovieListEntry(uint64 position, ChunkEntry &entry);
	ComponentResult addStreamIndexChunks();
	ComponentResult addIndexRecords(uint place, uint16 streamNumber);
	ComponentResult addChunkSamples(const ChunkEntry &entry, int32 chunkCount);
	ComponentResult addVideoChunk(const ChunkEntry &entry, int32 chunkCount);
	ComponentResult addSoundChunk(const ChunkEntry &entry);
	ComponentResult changePalette(const ChunkEntry &entry);
	ComponentResult addFieldExtension(const ChunkEntry &entry);
	void addBitmapExtension(uint32 size);

	// The movie
	void makeTrack(const StreamTrack &track, MovieInfo &info, TimeValue &movieDuration) const;

	const AviFile &_file;
	Version _version;
	AviMainHeader _main;
	bool _relativeOffsets;     // the offsets of the index count from the form type of the movie list
	uint64 _moviPosition;      // of the form type of the movie list
	uint32 _streamCounter;
	uint16 _videoStreamNumber;
	uint16 _audioStreamNumber;
	uint32 _videoRate;         // of the header of the video stream
	Common::Array<StreamTrack> _tracks;
	int _videoTrack;
	int _soundTrack;
	int32 _frameDuration;      // of a video sample, in the time scale of its media
	bool _needsFieldExtension;
	bool _needsBitmapExtension;
};

ComponentResult AviReader::run(MovieInfo &info) {
	OSType tag;
	uint32 riffSize;
	if (!_file.readTag(0, tag))
		return kAviEndOfFile;

	if (tag != kAviRiff)
		return kAviBadFile;

	if (!_file.readNumber(4, riffSize) || !_file.readTag(8, tag))
		return kAviEndOfFile;

	if (tag != kAviForm)
		return kAviBadFile;

	const uint64 start = 12;
	uint64 found = 0;

	int32 result = _file.findList(start, riffSize, kAviHeaderList, found);
	if (result != kAviOk)
		return result;

	result = readHeaderList(found + 8);
	if (result != kAviOk && _version < kVersion5_02)
		return result;

	found = 0;
	result = _file.findList(start, riffSize, kAviMovieList, found);
	if (result != kAviOk)
		return result;

	_moviPosition = found + 8;

	// The references come from the indexes of the streams when the headers gave some, else from the
	// index of the file, else from the chunks of the movie list themselves
	bool hasStreamIndex = false;
	for (uint i = 0; i < _tracks.size(); i++)
		hasStreamIndex = hasStreamIndex || _tracks[i].hasIndex;

	uint64 indexPosition = 0;
	if (hasStreamIndex) {
		result = addStreamIndexChunks();
	} else if (_file.findChunk(start, riffSize, kAviIndexTag, indexPosition) != kAviOk) {
		uint64 listPosition = 0;
		result = _file.findList(start, riffSize, kAviMovieList, listPosition);
		if (result == kAviOk)
			result = readMovieList(listPosition);
	} else {
		result = readIndex(indexPosition);
	}

	if (result != kAviOk)
		return result;

	readInfoList(start, riffSize, info);

	TimeValue movieDuration = 0;
	info.timeScale = kMovieTimeScale;
	info.preferredVolume = kNewMovieVolume;
	for (uint i = 0; i < _tracks.size(); i++)
		makeTrack(_tracks[i], info, movieDuration);

	info.duration = (uint32)movieDuration;
	info.nextTrackId = _tracks.size() + 1;
	return kNoErr;
}

ComponentResult AviReader::readHeaderList(uint64 formPosition) {
	Common::Array<AviChunk> children;
	const int32 result = _file.listChildren(formPosition, kAviHeaderList, children);

	for (uint i = 0; i < children.size(); i++) {
		if (children[i].id == kAviMainHeaderTag)
			readMainHeader(children[i]);
		else if (children[i].id == kAviList)
			readStreamList(children[i]);
	}

	return result;
}

void AviReader::readMainHeader(const AviChunk &chunk) {
	Common::Array<byte> bytes;
	if (chunk.paddedSize() != AviMainHeader::kSize || !_file.read(chunk.dataPosition(), AviMainHeader::kSize, bytes))
		return;

	parseAviMainHeader(bytes.data(), bytes.size(), _main);

	// A file with an index counts the offsets of the index from its start in the way that its first
	// entry shows; a file without one has them from the movie list
	_relativeOffsets = (_main.flags & 0x410) == 0;
}

void AviReader::readStreamList(const AviChunk &list) {
	StreamTrack track;
	track.id = _tracks.size() + 1;
	_tracks.push_back(track);
	const uint place = _tracks.size() - 1;

	// the answer is not looked at: the chunks that could be read are used
	Common::Array<AviChunk> children;
	_file.listChildren(list.dataPosition(), kAviStreamList, children);

	for (uint i = 0; i < children.size(); i++) {
		if (children[i].id == kAviStreamHeaderTag)
			readStreamHeader(children[i], place);
		else if (children[i].id == kAviStreamFormatTag)
			readStreamFormat(children[i], place);
		else if (children[i].id == kAviSuperIndexTag)
			readSuperIndex(children[i], place);
	}
}

void AviReader::readStreamHeader(const AviChunk &chunk, uint place) {
	Common::Array<byte> bytes;
	AviStreamHeader header;
	if (!_file.read(chunk.dataPosition(), AviStreamHeader::kSize, bytes) || !parseAviStreamHeader(bytes.data(), bytes.size(), header)) {
		// 4.1.2 counts a stream list that it could not read, 5.02 counts only what it takes
		if (_version < kVersion5_02)
			_streamCounter++;

		return;
	}

	StreamTrack &track = _tracks[place];

	if (header.type == kAviAudioStream) {
		if (_audioStreamNumber == 0) {
			track.hasMedia = true;
			track.mediaType = MKTAG('s', 'o', 'u', 'n');
			track.mediaScale = (TimeScale)header.rate;
			track.volume = 0x100;
			_soundTrack = place;
			_audioStreamNumber = (uint16)(_streamCounter + kFirstStreamNumber);
			_streamCounter++;
			return;
		}
	} else if (header.type == kAviVideoStream && _videoStreamNumber == 0) {
		track.hasMedia = true;
		track.mediaType = MKTAG('v', 'i', 'd', 'e');
		track.mediaScale = kMicrosecondScale;
		track.width = (Fixed)(_main.width << 16);
		track.height = (Fixed)(_main.height << 16);
		_videoRate = header.rate;
		_videoTrack = place;
		_videoStreamNumber = (uint16)(_streamCounter + kFirstStreamNumber);
		_streamCounter++;
		return;
	}

	if (_version < kVersion5_02)
		_streamCounter++;
}

void AviReader::readStreamFormat(const AviChunk &chunk, uint place) {
	if (!_tracks[place].hasMedia)
		return;

	Common::Array<byte> bytes;
	if (!_file.read(chunk.dataPosition(), chunk.paddedSize(), bytes))
		return;

	if (_tracks[place].mediaType == MKTAG('s', 'o', 'u', 'n'))
		readSoundFormat(bytes, place);
	else
		readVideoFormat(bytes, place);
}

void AviReader::readVideoFormat(const Common::Array<byte> &bytes, uint place) {
	AviBitmapInfo bitmap;
	if (!parseAviBitmapInfo(bytes.data(), bytes.size(), bitmap))
		return;

	SampleDescription description;
	description.kind = kMediaVideo;
	description.dataRefIndex = 1;
	description.format = codecOf(bitmap.compression, bitmap.height);

	VideoFields &video = description.video;
	video.vendor = MKTAG('a', 'p', 'p', 'l');
	video.temporalQuality = 512;
	video.spatialQuality = 512;
	video.width = (uint16)bitmap.width;
	video.height = (uint16)bitmap.height;
	video.hRes = 4718592;
	video.vRes = 4718592;
	video.frameCount = 1;
	video.depth = bitmap.bitCount;
	video.clutId = -1;

	DescExtension format;
	format.type = kAviStreamFormatTag;
	appendBytes(format.data, bytes.data(), _version < kVersion5_02 ? bytes.size() : (uint32)AviBitmapInfo::kSize);
	description.extensions.push_back(format);

	// the colours that follow the header, each as blue, green, red and a byte that is not used
	if (bitmap.colorsUsed) {
		const uint32 available = (bytes.size() - AviBitmapInfo::kSize) / 4;
		video.clutId = 0;
		video.hasColorTable = true;
		video.colorTable.entries.resize(bitmap.colorsUsed);
		for (uint32 i = 0; i < bitmap.colorsUsed; i++) {
			ColorTableEntry &entry = video.colorTable.entries[i];
			entry.value = (uint16)i;
			entry.red = entry.green = entry.blue = 0;
			if (i < available) {
				const byte *color = bytes.data() + AviBitmapInfo::kSize + 4 * i;
				entry.blue = (uint16)(color[0] * 0x101);
				entry.green = (uint16)(color[1] * 0x101);
				entry.red = (uint16)(color[2] * 0x101);
			}
		}
	}

	if (description.format == MKTAG('d', 'm', 'b', '1')) {
		DescExtension tables;
		tables.type = MKTAG('m', 'j', 'h', 't');
		appendBytes(tables.data, kMotionJpegTables, sizeof(kMotionJpegTables));
		description.extensions.push_back(tables);
		_needsFieldExtension = true;
	}

	if (description.format == MKTAG('W', 'R', 'L', 'E'))
		_needsBitmapExtension = true;

	_tracks[place].description = description;
	_tracks[place].hasDescription = true;
	setVideoTimeScale(place);
}

void AviReader::setVideoTimeScale(uint place) {
	StreamTrack &track = _tracks[place];
	const int32 microSeconds = (int32)_main.microSecondsPerFrame;

	if (microSeconds == 33367 || (_version >= kVersion5_02 && microSeconds == 33366)) {
		_frameDuration = 100;
		track.mediaScale = kNtscScale;
		return;
	}

	if (microSeconds == 66667 || (_version >= kVersion5_02 && microSeconds == 66666)) {
		_frameDuration = 40;
		track.mediaScale = kTicksScale;
		return;
	}

	// a frame time of 0 gives no duration to a sample: the first one that is added is refused
	if (microSeconds <= 0) {
		_frameDuration = 0;
		return;
	}

	int32 frameTime = microSeconds;
	int32 framesPerSecond = 1000000 / frameTime;
	int32 remainder = 1000000 % frameTime;

	// a frame time that is much too short is replaced by the rate of the stream
	if (_version >= kVersion5_02 && framesPerSecond >= 500 && _videoRate != 0 && (int32)_videoRate != framesPerSecond) {
		framesPerSecond = (int32)_videoRate;
		frameTime = 1000000 / framesPerSecond;
		remainder = 1000000 % frameTime;
	}

	if (remainder >= 100 || framesPerSecond == 0 || 600 % framesPerSecond != 0) {
		// microseconds, divided down so that the whole movie fits in 31 bits of them
		double scale = (double)(int32)_main.totalFrames * (double)frameTime * 4.656612875245797e-10;
		if (scale < 1.0)
			scale = 1.0;

		_frameDuration = (int32)((double)frameTime / scale);
		track.mediaScale = (TimeScale)(1000000.0 / scale);
		return;
	}

	_frameDuration = 600 / framesPerSecond;
	track.mediaScale = kTicksScale;
}

// The samples of a packet of a Windows codec that this library knows the numbers of
bool packetOfFormat(uint16 formatTag, const AviWaveFormat &wave, const Common::Array<byte> &bytes, int32 &samplesPerPacket, int32 &bytesPerFrame) {
	if (formatTag == kFormatMp3) {
		// a frame of MPEG audio holds 1152 samples, or 576 below 32 kHz, and takes as many bytes as
		// the bit rate gives it
		if (wave.samplesPerSecond == 0 || wave.averageBytesPerSecond == 0)
			return false;

		const bool mpeg1 = wave.samplesPerSecond >= 32000;
		samplesPerPacket = mpeg1 ? 1152 : 576;
		bytesPerFrame = (int32)((uint64)(mpeg1 ? 144 : 72) * wave.averageBytesPerSecond * 8 / wave.samplesPerSecond);
		return bytesPerFrame > 0;
	}

	if (wave.blockAlign == 0 || wave.channels == 0 || (formatTag != kFormatMsAdpcm && formatTag != kFormatImaAdpcm))
		return false;

	// the format may state the samples of a block itself
	int32 samples = 0;
	if (bytes.size() >= 20 && READ_LE_UINT16(bytes.data() + 16) >= 2)
		samples = READ_LE_UINT16(bytes.data() + 18);

	const int32 channels = wave.channels;
	if (samples == 0) {
		if (formatTag == kFormatImaAdpcm)
			samples = ((int32)wave.blockAlign - 4 * channels) * 2 / channels + 1;
		else
			samples = ((int32)wave.blockAlign - 7 * channels) * 2 / channels + 2;
	}

	if (samples <= 0)
		return false;

	samplesPerPacket = samples;
	bytesPerFrame = wave.blockAlign;
	return true;
}

void AviReader::readSoundFormat(const Common::Array<byte> &bytes, uint place) {
	AviWaveFormat wave;
	if (!parseAviWaveFormat(bytes.data(), bytes.size(), wave))
		return;

	const int16 formatTag = (int16)wave.formatTag;
	int16 channels = (int16)wave.channels;
	const int32 samplesPerSecond = (int32)wave.samplesPerSecond;
	int16 bitsPerSample = (int16)wave.bitsPerSample;

	if (!channels)
		channels = 1;

	if (!bitsPerSample) {
		if (samplesPerSecond == 0)
			return;

		bitsPerSample = (int16)((int16)(8 * ((int32)wave.averageBytesPerSecond / samplesPerSecond)) / channels);
	}

	SampleDescription description;
	description.kind = kMediaSound;
	description.dataRefIndex = 1;

	SoundFields &sound = description.sound;
	sound.sampleRate = (uint32)samplesPerSecond << 16;
	sound.sampleRateFloat = sound.sampleRate / 65536.0;
	sound.channels = (uint16)channels;
	sound.sampleSize = (uint16)bitsPerSample;

	int32 samplesPerPacket = 0;
	int32 bytesPerFrame = 0;
	bool described = true;

	if (formatTag == (int16)kFormatALaw || formatTag == (int16)kFormatULaw) {
		description.format = formatTag == (int16)kFormatALaw ? MKTAG('a', 'l', 'a', 'w') : MKTAG('u', 'l', 'a', 'w');
		sound.sampleSize = 16;
		samplesPerPacket = 1;
		bytesPerFrame = channels;
	} else if (formatTag != (int16)kFormatPcm) {
		// a Windows codec: its number after 'ms', and its format kept as an extension that the
		// decompressor reads
		const OSType format = (uint32)(int32)formatTag | 0x6D730000;
		description.format = format;
		sound.sampleSize = 16;

		DescExtension extension;
		extension.type = MKTAG('w', 'a', 'v', 'e');
		appendNumber(extension.data, 12);
		appendNumber(extension.data, MKTAG('f', 'r', 'm', 'a'));
		appendNumber(extension.data, format);
		appendNumber(extension.data, bytes.size() + 8);
		appendNumber(extension.data, format);
		appendBytes(extension.data, bytes.data(), bytes.size());
		appendNumber(extension.data, 8);
		appendNumber(extension.data, 0);

		if (packetOfFormat((uint16)formatTag, wave, bytes, samplesPerPacket, bytesPerFrame)) {
			description.extensions.push_back(extension);
		} else {
			// no decompressor: the description stays as it is and the media keeps the time scale of
			// its header
			described = false;
		}
	} else {
		description.format = bitsPerSample == 8 ? MKTAG('r', 'a', 'w', ' ') : MKTAG('s', 'o', 'w', 't');
	}

	if (described) {
		if (samplesPerPacket) {
			sound.version = 1;
			sound.samplesPerPacket = (uint32)samplesPerPacket;
			sound.bytesPerFrame = (uint32)bytesPerFrame;
			sound.bytesPerPacket = (uint32)(bytesPerFrame / (int32)sound.channels);
			sound.bytesPerSample = 2;
		}

		const TimeScale scale = (TimeScale)((sound.sampleRate + 0x8000) >> 16);
		if (scale > 0)
			_tracks[place].mediaScale = scale;
	}

	_tracks[place].description = description;
	_tracks[place].hasDescription = true;
}

void AviReader::readSuperIndex(const AviChunk &chunk, uint place) {
	Common::Array<byte> header;
	if (!_file.read(chunk.dataPosition(), 24, header))
		return;

	// the indexes that this release reads are the ones whose third byte is 1
	if (header[2] != 1)
		return;

	uint32 firstIndex;
	Common::Array<byte> standard;
	if (!_file.readNumber(chunk.dataPosition() + 24, firstIndex) || !_file.read(firstIndex, 32, standard))
		return;

	const uint32 baseOffset = READ_LE_UINT32(standard.data() + 20);
	const int32 longsPerEntry = (int16)READ_LE_UINT16(standard.data() + 8);
	const int32 entriesInUse = (int32)READ_LE_UINT32(standard.data() + 12);

	if (READ_LE_UINT32(standard.data() + 24) != 0 || longsPerEntry <= 1)
		return;

	const int32 total = product(product(longsPerEntry, entriesInUse), 4);
	Common::Array<byte> entries;
	if (total <= 0 || !_file.read((uint64)firstIndex + 32, (uint32)total, entries))
		return;

	StreamTrack &track = _tracks[place];
	if (!track.hasMedia)
		return;

	track.index.clear();
	for (int32 i = 0; i < entriesInUse; i++) {
		const byte *entry = entries.data() + (uint32)longsPerEntry * 4 * (uint32)i;
		IndexRecord record;
		record.offset = READ_LE_UINT32(entry) + baseOffset;
		record.sizeAndFlags = READ_LE_UINT32(entry + 4);
		track.index.push_back(record);
	}

	track.hasIndex = true;
}

ComponentResult AviReader::addStreamIndexChunks() {
	ComponentResult result = kNoErr;

	if (_soundTrack >= 0 && _tracks[_soundTrack].hasIndex)
		result = addIndexRecords(_soundTrack, _audioStreamNumber);

	if (result == kNoErr && _videoTrack >= 0 && _tracks[_videoTrack].hasIndex)
		return addIndexRecords(_videoTrack, _videoStreamNumber);

	return result;
}

ComponentResult AviReader::addIndexRecords(uint place, uint16 streamNumber) {
	const Common::Array<IndexRecord> &records = _tracks[place].index;

	for (uint i = 0; i < records.size(); i++) {
		ChunkEntry entry;
		entry.id = ((uint32)streamNumber << 16) | 0x6462;
		entry.flags = (records[i].sizeAndFlags & 0x80000000) == 0 ? kAviIndexKeyFrame : 0;
		entry.offset = (uint32)(records[i].offset - 8);
		entry.size = records[i].sizeAndFlags & 0x7FFFFFFF;

		const ComponentResult result = addChunkSamples(entry, 1);
		if (result != kNoErr)
			return result;
	}

	return kNoErr;
}

ComponentResult AviReader::readIndex(uint64 position) {
	OSType tag;
	uint32 size;
	if (!_file.readTag(position, tag))
		return kAviEndOfFile;

	if (tag != kAviIndexTag)
		return kAviBadFile;

	if (!_file.readNumber(position + 4, size))
		return kAviEndOfFile;

	int32 remaining = (int32)size;
	if (remaining <= 0)
		return kNoErr;

	ChunkEntry pending;
	int32 pendingCount = 0;
	uint64 entryPosition = position + 8;

	for (uint32 index = 0; remaining > 0; index++) {
		Common::Array<byte> raw;
		if (!_file.read(entryPosition, AviIndexEntry::kSize, raw))
			return kAviEndOfFile;

		entryPosition += AviIndexEntry::kSize;

		ChunkEntry entry;
		entry.id = READ_BE_UINT32(raw.data());
		entry.flags = READ_LE_UINT32(raw.data() + 4);
		entry.offset = READ_LE_UINT32(raw.data() + 8);
		entry.size = READ_LE_UINT32(raw.data() + 12);

		if (_relativeOffsets) {
			entry.offset += _moviPosition;
		} else if (index == 0 && entry.offset < _moviPosition) {
			_relativeOffsets = true;
			entry.offset += _moviPosition;
		}

		if (aviStreamPrefix(entry.id) != _videoStreamNumber) {
			const ComponentResult result = addChunkSamples(entry, 1);
			if (result != kNoErr)
				return result;
		} else if (pendingCount && entry.size == 0) {
			// frames of no size that follow a frame make it last longer
			pendingCount++;
		} else {
			if (pendingCount) {
				const ComponentResult result = addChunkSamples(pending, pendingCount);
				if (result != kNoErr)
					return result;
			}

			pending = entry;
			pendingCount = 1;
		}

		remaining -= (int32)AviIndexEntry::kSize;

		// 5.02 stops at a last entry that is cut short, 4.1.2 reads it and fails at the end of the
		// file
		if (_version >= kVersion5_02 && (uint32)remaining < (uint32)AviIndexEntry::kSize)
			remaining = 0;
	}

	return pendingCount ? addChunkSamples(pending, pendingCount) : (ComponentResult)kNoErr;
}

ComponentResult AviReader::readMovieListHeader(uint64 position, int32 &size) {
	OSType tag;
	uint32 listSize;
	if (!_file.readTag(position, tag))
		return kAviEndOfFile;

	if (tag != kAviList)
		return kAviBadFile;

	if (!_file.readNumber(position + 4, listSize))
		return kAviEndOfFile;

	size = (int32)listSize;
	if (position + listSize > _file.size())
		size = (int32)(_file.size() - position);

	if (!_file.readTag(position + 8, tag))
		return kAviEndOfFile;

	return tag == kAviMovieList || tag == kAviRecordList ? (ComponentResult)kNoErr : (ComponentResult)kAviBadFile;
}

ComponentResult AviReader::readMovieListEntry(uint64 position, ChunkEntry &entry) {
	entry.offset = position;
	if (!_file.readTag(position, entry.id) || !_file.readNumber(position + 4, entry.size))
		return kAviEndOfFile;

	entry.flags = kAviIndexKeyFrame;
	if (aviStreamPrefix(entry.id) != _videoStreamNumber || _videoTrack < 0 || !_tracks[_videoTrack].hasDescription)
		return kNoErr;

	// without an index the frames that depend on others are told by the first bytes of the frame,
	// for the codecs that make that possible
	Common::Array<byte> bytes;
	switch (_tracks[_videoTrack].description.format) {
	case MKTAG('I', 'V', '3', '1'):
	case MKTAG('I', 'V', '3', '2'):
		if (!_file.read(position + 8, 20, bytes))
			return kAviEndOfFile;

		if ((bytes[18] & 4) == 0)
			entry.flags &= ~(uint32)kAviIndexKeyFrame;

		break;
	case MKTAG('c', 'v', 'i', 'd'):
		if (!_file.read(position + 8, 4, bytes))
			return kAviEndOfFile;

		if (READ_BE_UINT32(bytes.data()) & 0x01000000)
			entry.flags &= ~(uint32)kAviIndexKeyFrame;

		break;
	case MKTAG('I', 'V', '4', '1'):
		if (!_file.read(position + 8, 4, bytes))
			return kAviEndOfFile;

		{
			const uint32 first = READ_BE_UINT32(bytes.data());
			if ((first & 0xFFFF0300) == 0xF8FF0300 && ((first >> 10) & 7) != 0)
				entry.flags &= ~(uint32)kAviIndexKeyFrame;
		}

		break;
	default:
		break;
	}

	return kNoErr;
}

ComponentResult AviReader::readMovieList(uint64 position) {
	int32 remaining = 0;
	ComponentResult result = readMovieListHeader(position, remaining);
	if (result != kNoErr)
		return result;

	uint64 cursor = position + 12;
	while (remaining > 8) {
		ChunkEntry entry;
		result = readMovieListEntry(cursor, entry);
		if (result != kNoErr)
			return result;

		if (entry.id == kAviList)
			result = readMovieList(entry.offset);
		else
			result = addChunkSamples(entry, 1);

		if (result != kNoErr)
			return result;

		const uint32 padded = entry.size + (entry.size & 1);
		remaining = (int32)((uint32)remaining - 8 - padded);
		if (remaining < 0)
			break;

		cursor = entry.offset + (uint32)(padded + 8);
	}

	return kNoErr;
}

ComponentResult AviReader::addChunkSamples(const ChunkEntry &entry, int32 chunkCount) {
	const uint16 streamNumber = aviStreamPrefix(entry.id);

	if (streamNumber != _videoStreamNumber) {
		if (streamNumber == _audioStreamNumber && _soundTrack >= 0)
			return addSoundChunk(entry);

		return kNoErr;
	}

	if (_videoTrack < 0)
		return kNoErr;

	return addVideoChunk(entry, chunkCount);
}

ComponentResult AviReader::changePalette(const ChunkEntry &entry) {
	// a chunk of a palette: a word of the first colour and the number of colours, then the colours
	// as red, green, blue and a flag
	if (entry.size < 4)
		return kNoErr;

	Common::Array<byte> bytes;
	if (!_file.read(entry.offset + 8, entry.size, bytes))
		return kAviEndOfFile;

	VideoFields &video = _tracks[_videoTrack].description.video;
	const uint32 count = (entry.size - 4) >> 2;
	video.colorTable = ColorTable();
	video.colorTable.entries.resize(count);
	for (uint32 i = 0; i < count; i++) {
		const byte *color = bytes.data() + 4 + 4 * i;
		ColorTableEntry &colorEntry = video.colorTable.entries[i];
		colorEntry.value = (uint16)i;
		colorEntry.red = (uint16)(color[0] * 0x101);
		colorEntry.green = (uint16)(color[1] * 0x101);
		colorEntry.blue = (uint16)(color[2] * 0x101);
	}

	video.clutId = 0;
	video.hasColorTable = true;
	return kNoErr;
}

ComponentResult AviReader::addFieldExtension(const ChunkEntry &entry) {
	// the field order of a frame of Motion JPEG is told by the marker 'AVI1' in its first 256 bytes
	Common::Array<byte> bytes;
	if (!_file.read(entry.offset + 8, 256, bytes))
		return kAviEndOfFile;

	byte fields[2] = {1, 0};
	for (uint i = 0; i <= 252; i++) {
		if (READ_BE_UINT32(bytes.data() + i) == MKTAG('A', 'V', 'I', '1')) {
			if (i + 4 < bytes.size() && bytes[i + 4]) {
				fields[0] = 2;
				fields[1] = 0;
			}

			break;
		}
	}

	DescExtension extension;
	extension.type = MKTAG('f', 'i', 'e', 'l');
	appendBytes(extension.data, fields, 2);
	_tracks[_videoTrack].description.extensions.push_back(extension);
	_needsFieldExtension = false;
	return kNoErr;
}

void AviReader::addBitmapExtension(uint32 size) {
	const VideoFields &video = _tracks[_videoTrack].description.video;
	const int32 rowBytes = (int16)(4 * (((int32)(int16)video.depth * (int32)(int16)video.width + 31) / 32));

	// a frame of run lengths that is as large as a bitmap is a bitmap
	if ((uint32)product(rowBytes, (int16)video.height) == size) {
		DescExtension extension;
		extension.type = MKTAG('b', 'm', 'p', ' ');
		extension.data.resize(4);
		memset(extension.data.data(), 0, 4);
		_tracks[_videoTrack].description.extensions.push_back(extension);
	}

	_needsBitmapExtension = false;
}

ComponentResult AviReader::addVideoChunk(const ChunkEntry &entry, int32 chunkCount) {
	StreamTrack &track = _tracks[_videoTrack];
	if (!track.hasDescription)
		return kBadPublicMovieAtom;

	if (aviChunkSuffix(entry.id) == kAviPaletteSuffix)
		return changePalette(entry);

	if (_needsFieldExtension) {
		const ComponentResult result = addFieldExtension(entry);
		if (result != kNoErr)
			return result;
	}

	if (_needsBitmapExtension)
		addBitmapExtension(entry.size);

	const uint32 descriptionId = track.table.descriptionId(track.description);
	const uint32 duration = (uint32)product(_frameDuration, chunkCount);
	return track.table.addSamples(entry.offset + 8, entry.size, duration, 1, descriptionId, (entry.flags & kAviIndexKeyFrame) == 0);
}

ComponentResult AviReader::addSoundChunk(const ChunkEntry &entry) {
	StreamTrack &track = _tracks[_soundTrack];
	if (!track.hasDescription)
		return kNoErr;

	const SoundFields &sound = track.description.sound;
	int32 size = (int32)entry.size;
	int32 limit = kMaxSoundReferenceBytes;
	int32 frameBytes;
	int32 samplesPerPacket;

	if (sound.version == 1) {
		// packets of a compressed format: the samples are the frames that they hold
		frameBytes = (int32)sound.bytesPerFrame;
		samplesPerPacket = (int32)sound.samplesPerPacket;
		size = product(samplesPerPacket, size / frameBytes);
		if (frameBytes > kMaxSoundReferenceBytes)
			limit = frameBytes;
	} else {
		samplesPerPacket = 1;
		frameBytes = 1;
		if (sound.channels == 2) {
			frameBytes = 2;
			size /= 2;
		}

		if (sound.sampleSize == 16) {
			size /= 2;
			frameBytes *= 2;
		}
	}

	uint64 position = entry.offset + 8;
	const uint32 descriptionId = track.table.descriptionId(track.description);

	while (size > 0) {
		int32 sampleCount = size;
		int32 bytes = product(frameBytes, size) / samplesPerPacket;

		if (bytes > limit) {
			sampleCount = product(samplesPerPacket, limit) / frameBytes;
			bytes = product(frameBytes, sampleCount) / samplesPerPacket;
		}

		const ComponentResult result = track.table.addSamples(position, (uint32)bytes, 1, (uint32)sampleCount, descriptionId, false);
		if (result != kNoErr)
			return result;

		position += (uint32)bytes;
		size -= sampleCount;
	}

	return kNoErr;
}

void AviReader::readInfoList(uint64 start, uint32 size, MovieInfo &info) {
	uint64 found = 0;
	if (_file.findList(start, size, kAviInfoList, found) != kAviOk)
		return;

	// the entries that can be read are the user data of the movie, whatever follows them
	Common::Array<AviChunk> children;
	_file.listChildren(found + 8, kAviInfoList, children);

	for (uint i = 0; i < children.size(); i++) {
		const uint32 padded = children[i].paddedSize();
		Common::Array<byte> text;
		if (padded == 0 || !_file.read(children[i].dataPosition(), padded - 1, text))
			continue;

		// text as the user data of a movie has it: its length, the language (English) and the
		// characters
		UserDataItem item;
		item.type = userDataTypeOf(children[i].id);
		item.data.resize(4);
		WRITE_BE_UINT16(item.data.data(), padded - 1);
		WRITE_BE_UINT16(item.data.data() + 2, 0);
		appendBytes(item.data, text.data(), text.size());
		info.userData.push_back(item);
	}
}

void AviReader::makeTrack(const StreamTrack &stream, MovieInfo &info, TimeValue &movieDuration) const {
	if (!stream.hasMedia || stream.table.duration() == 0 || stream.mediaScale <= 0)
		return;

	const TimeValue mediaDuration = (TimeValue)stream.table.duration();
	const TimeValue trackDuration = (TimeValue)convertTimeScale(mediaDuration, stream.mediaScale, kMovieTimeScale);

	TrackInfo track;
	track.hasTkhd = true;
	track.id = stream.id;
	track.flags = kNewTrackFlags;
	track.duration = (uint32)trackDuration;
	track.volume = stream.volume;
	track.width = stream.width;
	track.height = stream.height;

	// the whole media plays at the natural rate from the start of the track
	EditEntry edit;
	edit.duration = (uint32)trackDuration;
	edit.mediaTime = 0;
	edit.rate = 0x10000;
	track.hasEditList = true;
	track.edits.push_back(edit);

	MediaInfo &media = track.media;
	media.hasMdhd = true;
	media.hasHdlr = true;
	media.timeScale = stream.mediaScale;
	media.duration = (uint32)mediaDuration;
	media.type = stream.mediaType;
	media.kind = mediaKindOf(stream.mediaType);
	media.handler.type = MKTAG('m', 'h', 'l', 'r');
	media.handler.subType = stream.mediaType;
	media.handler.manufacturer = MKTAG('a', 'p', 'p', 'l');
	media.dataHandler.type = MKTAG('d', 'h', 'l', 'r');
	media.dataHandler.subType = MKTAG('a', 'l', 'i', 's');
	media.dataHandler.manufacturer = MKTAG('a', 'p', 'p', 'l');

	// the data of the media is the file that the movie was made of
	DataRefEntry reference;
	reference.type = MKTAG('a', 'l', 'i', 's');
	reference.flags = 1;
	media.dataRefs.push_back(reference);

	if (media.kind == kMediaVideo) {
		media.graphicsMode = kDitherCopy;
		media.opColor[0] = media.opColor[1] = media.opColor[2] = kMidGrey;
		stream.table.fill(media.samples, 0);
	} else {
		// sound: every sample has the size of a frame of the format, or 1 for packets
		const SoundFields &sound = stream.description.sound;
		uint32 frameBytes = 1;
		if (sound.version == 1) {
			frameBytes = sound.bytesPerFrame % sound.samplesPerPacket == 0 ? sound.bytesPerFrame / sound.samplesPerPacket : 1;
		} else {
			frameBytes = (sound.sampleSize == 16 ? 2 : 1) * (sound.channels == 2 ? 2 : 1);
		}

		stream.table.fill(media.samples, frameBytes);
	}

	info.tracks.push_back(track);
	movieDuration = MAX(movieDuration, trackDuration);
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
	return new AviImporter(version);
}

} // End of namespace QuickTimeModern
