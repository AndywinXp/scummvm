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

#include "video/quicktime/modern/mpeg_import.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The time scale of the movie that the importer makes, and of the media: the clock of the stream
const TimeScale kMovieTimeScale = 600;
const TimeScale kMediaTimeScale = 90000;

// The volume of a movie that is made empty, a hair under full volume
const int16 kNewMovieVolume = 255;

// The volume of the track, 1.0
const int16 kTrackVolume = 0x100;

// The usage flags of a track of a new movie: enabled, in the movie, in the preview and in the
// poster
const uint32 kNewTrackFlags = 0x0F;

// The graphics mode of the media of the pictures, dither copy, with grey as the colour of the
// operation
const uint16 kDitherCopy = 0x40;
const uint16 kMidGrey = 0x8000;

const uint32 kContainerHeaderSize = 12;
const uint32 kAtomHeaderSize = 20;

// The value of the bit rate field of a sequence header that says that the bit rate varies
const uint32 kVariableBitRate = 0x3FFFF;

const OSType kRootAtomType = MKTAG('s', 'e', 'a', 'n');

int32 fixedToLong(Fixed value) {
	return (value + 0x8000) >> 16;
}

Fixed fixedRatio(int64 numerator, int64 denominator) {
	return (Fixed)((numerator * 0x10000 + denominator / 2) / denominator);
}

void putNumber(Common::Array<byte> &out, uint32 value) {
	byte bytes[4];
	WRITE_BE_UINT32(bytes, value);
	for (uint i = 0; i < 4; i++)
		out.push_back(bytes[i]);
}

// A number of the records that the atoms carry, in the byte order of the machine that makes the
// movie, which is the one of the Windows PC
void putRecordNumber(Common::Array<byte> &out, uint32 value) {
	byte bytes[4];
	WRITE_LE_UINT32(bytes, value);
	for (uint i = 0; i < 4; i++)
		out.push_back(bytes[i]);
}

void putAtomHeader(Common::Array<byte> &out, uint32 size, OSType type, uint32 id, uint16 children) {
	putNumber(out, size);
	putNumber(out, type);
	putNumber(out, id);
	putNumber(out, children);
	putNumber(out, 0);
}

// The atom container of the description: the root atom, which has one atom 'time'. The record of
// the atom has the first and the last time of the stream and the bytes of data that it has a
// second: the data rate that the audio or the video says, or the size of the file over the length
// of the stream when the rate varies.
void makeDescriptionContainer(const MpegStreamInfo &stream, int64 first, int64 last, Common::Array<byte> &out) {
	const uint32 dataSize = 24;

	out.clear();
	for (uint i = 0; i < kContainerHeaderSize; i++)
		out.push_back(0);

	putAtomHeader(out, kAtomHeaderSize + kAtomHeaderSize + dataSize, kRootAtomType, 1, 1);
	putAtomHeader(out, kAtomHeaderSize + dataSize, MKTAG('t', 'i', 'm', 'e'), 1, 0);

	uint32 bytesPerSecond = 0;
	if (stream.kind == kMpegAudioStream)
		bytesPerSecond = stream.audio.bitRate / 8;
	else if (stream.kind == kMpegVideoStream && stream.sequence.bitRate != kVariableBitRate)
		bytesPerSecond = stream.sequence.bitRate * 50;
	else if (last > first)
		bytesPerSecond = (uint32)((stream.start + stream.size) * (uint64)kMediaTimeScale / (uint64)(last - first));

	putRecordNumber(out, (uint32)first);
	putRecordNumber(out, (uint32)((uint64)first >> 32));
	putRecordNumber(out, (uint32)last);
	putRecordNumber(out, (uint32)((uint64)last >> 32));
	putRecordNumber(out, 0);
	putRecordNumber(out, bytesPerSecond);
}

OSType mediaTypeOf(MpegStreamKind kind) {
	switch (kind) {
	case kMpegSystemStream:
		return kMpegSystemMediaType;
	case kMpegVideoStream:
		return kMpegVideoMediaType;
	default:
		return kMpegAudioMediaType;
	}
}

const char *handlerNameOf(MpegStreamKind kind) {
	switch (kind) {
	case kMpegSystemStream:
		return "Apple MPEG Media Handler";
	case kMpegVideoStream:
		return "Apple elementary video MPEG Media Handler";
	default:
		return "Apple elementary audio MPEG Media Handler";
	}
}

OSType descriptionFormatOf(MpegStreamKind kind) {
	switch (kind) {
	case kMpegSystemStream:
		return kMpegSystemDescriptionFormat;
	case kMpegVideoStream:
		return kMpegVideoDescriptionFormat;
	default:
		return kMpegAudioDescriptionFormat;
	}
}

} // End of anonymous namespace

void mpegPictureSize(const MpegSequenceHeader &header, int32 &width, int32 &height) {
	const Fixed aspect = mpegPixelAspect(header);
	int32 pictureWidth;
	int32 pictureHeight;

	if (aspect >= 0x10000) {
		pictureWidth = header.width;
		pictureHeight = header.height;

		if (aspect > 0x10000)
			pictureHeight = fixedToLong(fixedRatio((int64)header.height << 16, aspect));
	} else {
		pictureWidth = fixedToLong((Fixed)((uint32)header.width * (uint32)aspect));
		pictureHeight = header.height;
	}

	if (aspect == 0x10000) {
		width = pictureWidth;
		height = pictureHeight;
		return;
	}

	// a picture a little wider than 320 pixels is taken for one of 320
	if (header.width > 320 && header.width < 400) {
		const int32 factor = fixedRatio(320, pictureWidth);
		pictureWidth = fixedToLong((Fixed)((uint32)factor * (uint32)pictureWidth));
		pictureHeight = fixedToLong((Fixed)((uint32)factor * (uint32)pictureHeight));
	}

	width = pictureWidth - (pictureWidth & 3);
	height = pictureHeight - (pictureHeight & 1);
}

bool MpegImporter::recognizes(Common::SeekableReadStream *stream) {
	return detectMpegStream(stream).kind != kMpegNoStream;
}

ComponentResult MpegImporter::import(Common::SeekableReadStream *stream, MovieInfo &info) {
	const MpegDetection detection = detectMpegStream(stream);
	if (detection.kind == kMpegNoStream)
		return detection.streamError ? kEndOfDataReached : kCantFindHandler;

	if (detection.kind == kMpegSystemStream2 || detection.kind == kMpegVideoStream2 || detection.kind == kMpegAudioStream2)
		return kCantFindHandler;

	MpegStreamInfo scanned;
	if (!scanMpegStream(stream, detection.start, detection.kind, scanned))
		return kCantFindHandler;

	const int64 first = scanned.firstTime;
	const int64 last = scanned.lastTime;
	const TimeValue mediaDuration = (TimeValue)(int32)(last - first);
	const TimeValue trackDuration = (TimeValue)convertTimeScale(mediaDuration, kMediaTimeScale, kMovieTimeScale);

	info.timeScale = kMovieTimeScale;
	info.preferredVolume = kNewMovieVolume;
	info.duration = (uint32)trackDuration;
	info.nextTrackId = 2;

	TrackInfo track;
	track.hasTkhd = true;
	track.id = 1;
	track.flags = kNewTrackFlags;
	track.duration = (uint32)trackDuration;
	track.volume = kTrackVolume;

	int32 width = 0;
	int32 height = 0;
	if (scanned.hasVideo)
		mpegPictureSize(scanned.sequence, width, height);

	track.width = (Fixed)((uint32)width << 16);
	track.height = (Fixed)((uint32)height << 16);

	// the whole media plays at its natural rate from the start of the track
	EditEntry edit;
	edit.duration = (uint32)trackDuration;
	edit.mediaTime = 0;
	edit.rate = 0x10000;
	track.hasEditList = true;
	track.edits.push_back(edit);

	const OSType mediaType = mediaTypeOf(detection.kind);
	MediaInfo &media = track.media;
	media.hasMdhd = true;
	media.hasHdlr = true;
	media.timeScale = kMediaTimeScale;
	media.duration = (uint32)mediaDuration;
	media.type = mediaType;
	media.kind = mediaKindOf(mediaType);
	media.handler.type = MKTAG('m', 'h', 'l', 'r');
	media.handler.subType = mediaType;
	media.handler.manufacturer = MKTAG('a', 'p', 'p', 'l');
	media.handler.name = handlerNameOf(detection.kind);
	media.dataHandler.type = MKTAG('d', 'h', 'l', 'r');
	media.dataHandler.subType = MKTAG('a', 'l', 'i', 's');
	media.dataHandler.manufacturer = MKTAG('a', 'p', 'p', 'l');
	media.graphicsMode = kDitherCopy;
	media.opColor[0] = media.opColor[1] = media.opColor[2] = kMidGrey;

	// the data of the media is the file that the movie was made of
	DataRefEntry reference;
	reference.type = MKTAG('a', 'l', 'i', 's');
	reference.flags = 1;
	media.dataRefs.push_back(reference);

	SampleDescription description;
	description.kind = media.kind;
	description.format = descriptionFormatOf(detection.kind);
	description.dataRefIndex = 1;
	makeDescriptionContainer(scanned, first, last, description.data);

	// one sample: the stream from its first start code to the end of the file
	SampleTable &table = media.samples;
	table.descriptions.push_back(description);

	TimeToSampleEntry time;
	time.count = 1;
	time.duration = (uint32)mediaDuration;
	table.timeToSample.push_back(time);

	SampleToChunkEntry run;
	run.firstChunk = 0;
	run.samplesPerChunk = 1;
	run.descriptionId = 1;
	table.sampleToChunk.push_back(run);

	table.constantSize = 0;
	table.declaredSamples = 1;
	table.sizes.push_back((uint32)scanned.size);
	table.chunkOffsets.push_back(scanned.start);
	table.hasStsd = table.hasStts = table.hasStsc = table.hasStsz = table.hasStco = true;
	table.finish();

	info.tracks.push_back(track);
	return kNoErr;
}

MovieImporter *createMpegImporter(Version version) {
	return new MpegImporter();
}

} // End of namespace QuickTimeModern
