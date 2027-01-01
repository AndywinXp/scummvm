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

#ifndef VIDEO_QUICKTIME_COMMON_MPEG_H
#define VIDEO_QUICKTIME_COMMON_MPEG_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/types.h"

/**
 * @file
 * The structure of MPEG-1 streams: the headers of the video and audio
 * streams, the packets of a system stream, and the index of the pictures and
 * audio frames of a file with the time at which each is shown or heard.
 *
 * Times are counted on the clock of the system layer, 90 000 ticks a second.
 * Nothing here decides how a movie is made of the file or how it is played:
 * the importers and the media of the two engines read the file with these
 * pieces and apply the rules of their release.
 */

namespace QuickTime {

static const int64 kMpegClockRate = 90000;

/**
 * The start codes that the readers know, with the three bytes 00 00 01 in front
 * of them.
 */
enum MpegStartCode {
	kMpegPictureStart = 0x100,
	kMpegSequenceHeader = 0x1B3,
	kMpegExtension = 0x1B5,
	kMpegSequenceEnd = 0x1B7,
	kMpegGroupStart = 0x1B8,
	kMpegProgramEnd = 0x1B9,
	kMpegPackStart = 0x1BA,
	kMpegSystemHeader = 0x1BB,
	kMpegPaddingStream = 0x1BE,
	kMpegFirstAudioStream = 0x1C0,
	kMpegLastAudioStream = 0x1DF,
	kMpegFirstVideoStream = 0x1E0,
	kMpegLastVideoStream = 0x1EF
};

enum MpegPictureType {
	kMpegIntraPicture = 1,
	kMpegPredictedPicture = 2,
	kMpegBidirectionalPicture = 3
};

/** What a file holds, as far as the importer can tell from its first bytes. */
enum MpegStreamKind {
	kMpegNoStream = 0,
	kMpegSystemStream = 1,      // An MPEG-1 system stream: video and audio in packets.
	kMpegSystemStream2 = 2,     // An MPEG-2 program stream.
	kMpegVideoStream = 3,       // An MPEG-1 video elementary stream.
	kMpegVideoStream2 = 4,      // An MPEG-2 video elementary stream.
	kMpegAudioStream = 5,       // An MPEG audio elementary stream with the sampling rates of MPEG-1.
	kMpegAudioStream2 = 6       // An MPEG audio elementary stream with the lower sampling rates of MPEG-2.
};

/**
 * Read the bytes that a file has at a place.
 *
 * @return how many were read, 0 beyond the end of the file
 */
uint32 readMpegBytes(Common::SeekableReadStream *stream, uint64 position, byte *buffer, uint32 count);

/**
 * Read a 33 bit time stamp of a pack header or of a packet header: five bytes
 * whose marker bits are skipped.
 */
int64 readMpegClock(const byte *data);

struct MpegSequenceHeader {
	uint16 width;
	uint16 height;
	byte aspectCode;       // The code of the pixel aspect ratio, 1 to 15.
	byte frameRateCode;    // The code of the picture rate, 1 to 8.
	uint32 bitRate;        // In units of 400 bits a second; 0x3FFFF for a variable rate.
	uint16 vbvBufferSize;
	bool constrained;

	MpegSequenceHeader() : width(0), height(0), aspectCode(0), frameRateCode(0), bitRate(0), vbvBufferSize(0), constrained(false) {}
};

/**
 * Read the sequence header that starts at a start code.
 *
 * @param data  The bytes from the start code on.
 * @param size  How many there are; 12 are needed.
 * @return false when the bytes are not a sequence header or are too few; the
 *         size may be 0, as in a damaged header
 */
bool parseMpegSequenceHeader(const byte *data, uint32 size, MpegSequenceHeader &header);

/**
 * The rate of the pictures of a frame rate code, a 16.16 number of pictures a
 * second. The codes 0 and 9 to 15 are reserved and read as 23.976.
 */
Fixed mpegFrameRate(byte frameRateCode);

/**
 * The time that a picture of a frame rate code lasts, in ticks of the 90 kHz
 * clock: the whole number below the exact time.
 */
uint32 mpegFrameTicks(byte frameRateCode);

/**
 * The pixel aspect ratio of a picture as a 16.16 number, the width of a
 * pixel in the units of its height: the table of the codes, with the sizes
 * that are not square whatever the code says.
 */
Fixed mpegPixelAspect(const MpegSequenceHeader &header);

struct MpegAudioHeader {
	byte layer;             // 1, 2 or 3.
	bool mpeg1;             // The sampling rates of MPEG-1; the lower ones of MPEG-2 when false.
	bool protectedByCrc;
	byte bitRateIndex;
	byte sampleRateIndex;
	bool padding;
	byte mode;              // 3 for a single channel.
	uint32 sampleRate;      // Hz.
	uint32 bitRate;         // Bits a second.
	uint32 frameBytes;      // The size of the frame with its header.
	uint32 samplesPerFrame; // For each channel.
	uint32 frameTicks;      // The time that the frame lasts on the 90 kHz clock, cut to a whole number.

	MpegAudioHeader() : layer(0), mpeg1(true), protectedByCrc(false), bitRateIndex(0), sampleRateIndex(0), padding(false), mode(0), sampleRate(0),
		bitRate(0), frameBytes(0), samplesPerFrame(0), frameTicks(0) {}

	uint16 channels() const { return mode == 3 ? 1 : 2; }
};

/**
 * Read the header of a frame of MPEG audio.
 *
 * @param data  The four bytes of the header.
 * @return false when they are not the header of a frame of layer I, II or III
 */
bool parseMpegAudioHeader(const byte *data, MpegAudioHeader &header);

struct MpegDetection {
	MpegStreamKind kind;
	uint64 start;      // The place of the first start code or frame header.
	bool streamError;  // The file ended inside what was being read.

	MpegDetection() : kind(kMpegNoStream), start(0), streamError(false) {}
};

/**
 * Find out what kind of MPEG stream a file is.
 *
 * The file may start with zeros and with a tag of ID3. The first thing that
 * has the shape of a pack header, a packet, a sequence header or a frame of
 * MPEG audio decides, and a stream that has the extension headers of MPEG-2 is
 * said to be one. The position of the stream is not kept.
 */
MpegDetection detectMpegStream(Common::SeekableReadStream *stream);

/**
 * The packet of a system stream that carries the data of one elementary stream.
 */
struct MpegPacket {
	uint32 streamId;        // The last byte of the start code: 0xE0 is the first video stream.
	uint64 offset;          // Of the start code, from the start of the file.
	uint64 payloadOffset;
	uint32 payloadSize;
	bool hasPts;
	bool hasDts;
	int64 pts;
	int64 dts;

	MpegPacket() : streamId(0), offset(0), payloadOffset(0), payloadSize(0), hasPts(false), hasDts(false), pts(0), dts(0) {}
};

/**
 * One piece of an elementary stream that lies in a file: the elementary
 * stream is the pieces one after the other.
 */
struct MpegSegment {
	uint64 streamOffset;  // Where the piece starts in the elementary stream.
	uint64 fileOffset;
	uint32 size;
};

struct MpegPicture {
	uint64 streamOffset;      // Of the start code, in the elementary stream.
	int64 time;               // When it is shown, on the 90 kHz clock.
	uint16 temporalReference;
	byte type;                // An MpegPictureType.
	bool hasPts;              // Its time was given by the file, not worked out.
};

struct MpegAudioFrame {
	uint64 streamOffset;      // Of its header, in the elementary stream.
	uint32 bytes;
	int64 time;               // When it is heard, on the 90 kHz clock.
};

/**
 * What a scan of a file finds.
 *
 * The pictures are in the order of the stream, the order in which they are
 * decoded; displayOrder lists their places in the order in which they are
 * shown.
 */
class MpegStreamInfo {
public:
	MpegStreamInfo();

	MpegStreamKind kind;
	uint64 start;                        // Of the stream in the file.
	uint64 size;                         // The bytes from start on.
	bool isSystem;                       // The video and the audio are in packets.

	Common::Array<byte> videoStreamIds;  // The ids of the packets of each video stream of a system stream, in the order that they start.
	Common::Array<byte> audioStreamIds;  // The same for the audio streams.

	bool hasVideo;
	MpegSequenceHeader sequence;
	Common::Array<MpegSegment> videoSegments;
	Common::Array<MpegPicture> pictures;
	Common::Array<uint32> displayOrder;  // Indexes into pictures.
	uint64 videoSize;
	uint32 pictureTicks;                 // The time that a picture lasts, on the 90 kHz clock.
	bool endsWithSequenceEnd;            // A sequence end code follows the last picture: the stream says that it ends there.

	bool hasAudio;
	MpegAudioHeader audio;
	Common::Array<MpegSegment> audioSegments;
	Common::Array<MpegAudioFrame> frames;
	uint64 audioSize;

	/** The earliest and the latest time of anything in the stream. */
	int64 firstTime;
	int64 lastTime;

	/**
	 * The time of the picture that is shown first; the time at which the last
	 * picture in the order of showing ends when the stream says that it ends
	 * there and the time at which it starts otherwise; and the time of the first
	 * and of the last frame of sound.
	 */
	int64 firstPictureTime() const;
	int64 lastPictureTime() const;
	int64 firstFrameTime() const;
	int64 lastFrameTime() const;

	const MpegPicture &shown(uint32 index) const { return pictures[displayOrder[index]]; }
};

/**
 * Scan a whole file and list the pictures and the frames of sound that it
 * holds.
 *
 * Every picture gets the time that its packet gave it, or one worked out from
 * the temporal reference and the rate of the stream; every frame of sound gets
 * the time of the packet that it starts in, or the time of the frame before it
 * plus the time that a frame lasts. The first video stream and the first audio
 * stream of a system stream are the ones that are listed, unless the ids of
 * others are asked for.
 *
 * @param stream  The file; its position is not kept.
 * @param start   Where the stream starts in the file, as detectMpegStream() said.
 * @param info    Receives the result.
 * @param videoStreamId  The id of the packets of the video stream that is wanted, -1 for the first.
 * @param audioStreamId  The same for the audio stream.
 * @return false when the file holds no stream that can be played: a video
 *         stream without a sequence header, or none of video and audio
 */
bool scanMpegStream(Common::SeekableReadStream *stream, uint64 start, MpegStreamKind kind, MpegStreamInfo &info, int videoStreamId = -1, int audioStreamId = -1);

/**
 * An elementary stream as a stream of bytes: the pieces of a file read one
 * after the other.
 *
 * It reads from the file that it was given, which must stay as it is while the
 * stream is used.
 */
class MpegSegmentStream : public Common::SeekableReadStream {
public:
	/**
	 * @param file      The file; it stays owned by the caller.
	 * @param segments  The pieces, in the order of the elementary stream.
	 */
	MpegSegmentStream(Common::SeekableReadStream *file, const Common::Array<MpegSegment> &segments);

	bool eos() const override { return _position >= _size; }
	uint32 read(void *buffer, uint32 count) override;
	int64 pos() const override { return _position; }
	int64 size() const override { return _size; }
	bool seek(int64 offset, int whence = SEEK_SET) override;

private:
	Common::SeekableReadStream *_file;
	Common::Array<MpegSegment> _segments;
	int64 _size;
	int64 _position;
};

} // End of namespace QuickTime

#endif
