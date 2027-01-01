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

#ifndef VIDEO_QUICKTIME_COMMON_AVI_H
#define VIDEO_QUICKTIME_COMMON_AVI_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/types.h"

/**
 * @file
 * The structure of an AVI file: its RIFF chunks, the headers of its streams
 * and the index of its chunks of data.
 *
 * The numbers of the file are little endian. A tag is an OSType in the order
 * of the characters of the file ('RIFF' is MKTAG('R', 'I', 'F', 'F')).
 * Nothing here decides what a movie made of the file looks like: the importers
 * of the two engines read the file with these pieces and apply the rules of
 * their release.
 */

namespace QuickTime {

static const OSType kAviRiff = MKTAG('R', 'I', 'F', 'F');
static const OSType kAviForm = MKTAG('A', 'V', 'I', ' ');
static const OSType kAviList = MKTAG('L', 'I', 'S', 'T');
static const OSType kAviHeaderList = MKTAG('h', 'd', 'r', 'l');
static const OSType kAviMainHeaderTag = MKTAG('a', 'v', 'i', 'h');
static const OSType kAviStreamList = MKTAG('s', 't', 'r', 'l');
static const OSType kAviStreamHeaderTag = MKTAG('s', 't', 'r', 'h');
static const OSType kAviStreamFormatTag = MKTAG('s', 't', 'r', 'f');
static const OSType kAviSuperIndexTag = MKTAG('i', 'n', 'd', 'x');
static const OSType kAviVideoPropertiesTag = MKTAG('v', 'p', 'r', 'p');
static const OSType kAviMovieList = MKTAG('m', 'o', 'v', 'i');
static const OSType kAviRecordList = MKTAG('r', 'e', 'c', ' ');
static const OSType kAviIndexTag = MKTAG('i', 'd', 'x', '1');
static const OSType kAviInfoList = MKTAG('I', 'N', 'F', 'O');
static const OSType kAviVideoStream = MKTAG('v', 'i', 'd', 's');
static const OSType kAviAudioStream = MKTAG('a', 'u', 'd', 's');

/**
 * The format that the sound description of the PCM of an AVI file has in the legacy releases, which
 * play it as it is, in the byte order of the file, whatever the wave format says.
 */
static const OSType kAviPcmFormat = MKTAG('a', 'v', 'i', ' ');

/**
 * What the reading functions answer; the values are the error numbers of the
 * original.
 */
enum AviResult {
	kAviOk = 0,
	kAviEndOfFile = -39,       // Something that the file should hold lies beyond its end.
	kAviBadFile = -50,         // The structure of the file is not the one of an AVI file.
	kAviNotEnoughData = -2149  // A list is larger than the file.
};

enum AviMainFlags {
	kAviHasIndex = 0x10,
	kAviMustUseIndex = 0x20,
	kAviIsInterleaved = 0x100
};

enum AviIndexFlags {
	kAviIndexList = 0x1,
	kAviIndexKeyFrame = 0x10,
	kAviIndexNoTime = 0x100
};

struct AviChunk {
	OSType id;
	uint32 size;      // As the chunk says, without the pad byte.
	uint64 position;  // Of the header, from the start of the file.

	AviChunk() : id(0), size(0), position(0) {}

	uint64 dataPosition() const { return position + 8; }

	/** The size that the chunks of a list are stepped over by: even. */
	uint32 paddedSize() const { return size + (size & 1); }
};

/** The 'avih' chunk. */
struct AviMainHeader {
	uint32 microSecondsPerFrame;
	uint32 maxBytesPerSecond;
	uint32 paddingGranularity;
	uint32 flags;
	uint32 totalFrames;
	uint32 initialFrames;
	uint32 streamCount;
	uint32 suggestedBufferSize;
	uint32 width;
	uint32 height;

	AviMainHeader() : microSecondsPerFrame(0), maxBytesPerSecond(0), paddingGranularity(0), flags(0), totalFrames(0), initialFrames(0),
		streamCount(0), suggestedBufferSize(0), width(0), height(0) {}

	/** The size of the chunk. */
	enum { kSize = 56 };
};

/** The first 48 bytes of the 'strh' chunk of a stream. */
struct AviStreamHeader {
	OSType type;     // 'vids' or 'auds' for the streams that matter here.
	OSType handler;  // The codec that the file names for the stream.
	uint32 flags;
	uint32 priorityAndLanguage;
	uint32 initialFrames;
	uint32 scale;
	uint32 rate;
	uint32 start;
	uint32 length;   // In units of scale / rate seconds.
	uint32 suggestedBufferSize;
	uint32 quality;
	uint32 sampleSize;

	AviStreamHeader() : type(0), handler(0), flags(0), priorityAndLanguage(0), initialFrames(0), scale(0), rate(0), start(0), length(0),
		suggestedBufferSize(0), quality(0), sampleSize(0) {}

	enum { kSize = 48 };
};

/** The BITMAPINFOHEADER at the start of the 'strf' chunk of a video stream. */
struct AviBitmapInfo {
	uint32 size;
	int32 width;
	int32 height;      // Negative for a picture that is stored from the top.
	uint16 planes;
	uint16 bitCount;
	uint32 compression;  // The four bytes of the file as an OSType, so a tag such as 'cvid' reads as it is written.
	uint32 sizeImage;
	int32 xPixelsPerMeter;
	int32 yPixelsPerMeter;
	uint32 colorsUsed;
	uint32 colorsImportant;

	AviBitmapInfo() : size(0), width(0), height(0), planes(0), bitCount(0), compression(0), sizeImage(0), xPixelsPerMeter(0),
		yPixelsPerMeter(0), colorsUsed(0), colorsImportant(0) {}

	enum { kSize = 40 };
};

/**
 * The start of the WAVEFORMATEX at the start of the 'strf' chunk of an audio
 * stream.
 */
struct AviWaveFormat {
	uint16 formatTag;
	uint16 channels;
	uint32 samplesPerSecond;
	uint32 averageBytesPerSecond;
	uint16 blockAlign;
	uint16 bitsPerSample;

	AviWaveFormat() : formatTag(0), channels(0), samplesPerSecond(0), averageBytesPerSecond(0), blockAlign(0), bitsPerSample(0) {}

	enum { kSize = 16 };
};

/** An entry of the 'idx1' chunk. */
struct AviIndexEntry {
	OSType id;
	uint32 flags;
	uint32 offset;
	uint32 size;

	AviIndexEntry() : id(0), flags(0), offset(0), size(0) {}

	enum { kSize = 16 };
};

/**
 * Read the main header from the bytes of its chunk.
 *
 * @return false when the bytes are not the 56 that the header has
 */
bool parseAviMainHeader(const byte *data, uint32 size, AviMainHeader &header);

/**
 * Read the stream header from the start of the bytes of its chunk.
 *
 * @return false when the bytes are fewer than the 48 that are read
 */
bool parseAviStreamHeader(const byte *data, uint32 size, AviStreamHeader &header);

/**
 * Read the bitmap header from the start of the bytes of a 'strf' chunk.
 *
 * @return false when the bytes are fewer than the 40 of the header
 */
bool parseAviBitmapInfo(const byte *data, uint32 size, AviBitmapInfo &info);

/**
 * Read the wave format from the start of the bytes of a 'strf' chunk.
 *
 * @return false when the bytes are fewer than the 16 of the part that is read
 */
bool parseAviWaveFormat(const byte *data, uint32 size, AviWaveFormat &format);

/**
 * The bytes of an AVI file, read at positions.
 *
 * Every read is checked against the size of the file: a read that reaches
 * beyond it fails and reads nothing. The stream stays owned by the caller.
 */
class AviFile {
public:
	explicit AviFile(Common::SeekableReadStream *stream);

	uint64 size() const { return _size; }

	/** Read bytes; false when they are not all in the file. */
	bool read(uint64 position, uint32 count, byte *buffer) const;

	/** Read bytes into an array that is made as large as they are. */
	bool read(uint64 position, uint32 count, Common::Array<byte> &bytes) const;

	/** Read a number of 32 bits that the file has little endian. */
	bool readNumber(uint64 position, uint32 &value) const;

	bool readTag(uint64 position, OSType &tag) const;

	/**
	 * Read the tag and the size of the chunk whose header is at a position.
	 *
	 * @return kAviOk, or kAviEndOfFile when the header is not in the file
	 */
	int32 readChunk(uint64 position, AviChunk &chunk) const;

	/**
	 * Look for a chunk in a stretch of the file by stepping from header to
	 * header, the way the importers of the original do.
	 *
	 * Each step is the size of the chunk and its header: a chunk of odd size
	 * is not followed by its pad byte, so a file whose chunks are padded is not
	 * walked as the format says.
	 *
	 * @param position  The first header.
	 * @param size      The length of the stretch.
	 * @param id        The tag of the chunk.
	 * @param found     Receives the position of the header.
	 * @return kAviOk, or kAviBadFile when the stretch ends first or a header
	 *         cannot be read
	 */
	int32 findChunk(uint64 position, uint32 size, OSType id, uint64 &found) const;

	/**
	 * Look for a list of a form in a stretch of the file, with findChunk() for
	 * the lists in turn.
	 *
	 * A stretch that holds lists but none of the form is not an error here
	 * either: the answer is kAviOk and found is the place after the form type
	 * of the last list that was looked at, a position that no chunk is at.
	 *
	 * @param position  The first header.
	 * @param size      The length of the stretch.
	 * @param form      The form type.
	 * @param found     Receives the position of the header of the list.
	 * @return kAviOk, kAviBadFile when the stretch holds no list at all, or
	 *         kAviEndOfFile when a list header is cut short
	 */
	int32 findList(uint64 position, uint32 size, OSType form, uint64 &found) const;

	/**
	 * Read the chunks of a list.
	 *
	 * The chunks that could be read are in children even when the answer is
	 * an error. Pad bytes are stepped over. A list that reaches the end of the
	 * file, or beyond it, is refused before its chunks are read.
	 *
	 * @param formPosition  The position of the form type of the list, which is
	 *                      8 bytes after the position of its header.
	 * @param form          The form type that the list must have.
	 * @param children      Receives the chunks.
	 * @return kAviOk, kAviBadFile when the header is not the one of a list of
	 *         the form, kAviEndOfFile when a header of a chunk is cut short,
	 *         or kAviNotEnoughData when the list is larger than the file
	 */
	int32 listChildren(uint64 formPosition, OSType form, Common::Array<AviChunk> &children) const;

private:
	Common::SeekableReadStream *_stream;
	uint64 _size;
};

/**
 * What the chunks of data of a stream are told by the first two characters of
 * their tags: 'xx' is the number of the stream and 'dc', 'db', 'wb' and 'pc'
 * the kind of data.
 */
inline uint16 aviStreamPrefix(OSType chunkId) {
	return (uint16)(chunkId >> 16);
}

/** The kind of data that a chunk holds, the two last characters of its tag. */
inline uint16 aviChunkSuffix(OSType chunkId) {
	return (uint16)(chunkId & 0xFFFF);
}

/** The suffix of a chunk that changes the palette of a video stream: 'pc'. */
static const uint16 kAviPaletteSuffix = 0x7063;

} // End of namespace QuickTime

#endif
