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

#include "video/quicktime/legacy/data_handler.h"

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/legacy/sound.h"
#include "video/quicktime/legacy/video.h"

namespace QuickTimeLegacy {

using QuickTime::FrameSchedule;
using QuickTime::MediaSample;

namespace {

// The bytes of a sample, from the data handler of the track or else from the file of the movie
bool readSampleBytes(MediaHost &host, const QuickTime::TrackInfo &track, uint64 offset, uint32 size, Common::Array<byte> &bytes) {
	bytes.resize(size);
	if (!size)
		return true;

	if (offset > 0x7FFFFFFF || size > 0x7FFFFFFF)
		return false;

	DataReader *reader = host.dataReader(track);
	if (reader)
		return reader->read(bytes.data(), (int32)offset, (int32)size) == (int32)size;

	Common::SeekableReadStream *stream = host.dataStream();
	return stream && stream->seek((int64)offset) && stream->read(bytes.data(), size) == size;
}

}

ComponentResult VideoMedia::mediaSample(TimeValue mediaTime, bool withData, MediaSample &out) {
	const FixMath &math = _host.math();
	const QuickTime::TimeScale movieScale = _host.playState().timeScale;
	const QuickTime::TimeScale mediaScale = (QuickTime::TimeScale)_track.media.timeScale;
	ComponentResult result = QuickTime::kNoErr;

	out = MediaSample();

	// The record that the movie time is in
	const TimeValue movieTime = math.mulDiv(mediaTime, movieScale, mediaScale);
	if (_schedule.count() == 0) {
		_host.setError(kInvalidTime);
		return kInvalidTime;
	}

	const uint32 index = _schedule.recordAtTime(movieTime);
	const FrameSchedule::Record &entry = _schedule.record(index);
	const TimeValue next = index + 1 < _schedule.count() ? _schedule.record(index + 1).start : entry.start;

	out.startTime = math.mulDiv(entry.start, mediaScale, movieScale);
	out.duration = math.mulDiv(next - entry.start, mediaScale, movieScale);
	out.descriptionIndex = descriptionIdOf(index + 1);
	out.sampleCount = 1;
	out.flags = _schedule.isKey(index) ? 0 : 1;

	QuickTime::SampleLocation location;
	if (out.descriptionIndex && _track.media.samples.sampleLocation(entry.sample, location)) {
		out.dataSize = (int32)location.size;
		out.fileOffset = (int32)location.offset;
		if (withData && !readSampleBytes(_host, _track, location.offset, location.size, out.data))
			result = kInternalQuickTimeError;
	} else {
		// A stretch with no sample is one byte of nothing
		out.descriptionIndex = 0;
		out.dataSize = 1;
		out.fileOffset = -1;
		if (withData)
			out.data.resize(1, 0);
	}

	_host.setError(result);
	return result;
}

// The piece of a track of sound that a movie time is in: the search of the toolbox, which counts the pieces from 1 and leaves
// the single piece to the caller
static uint soundPieceFor(const Common::Array<QuickTime::AudioPiece> &pieces, uint32 movieTime) {
	int32 low = 1;
	int32 high = (int32)pieces.size();
	int32 middle = high / 2;

	if (high != 1) {
		do {
			if (movieTime >= (uint32)pieces[middle].movieTime) {
				if (middle == low)
					++low;
				else
					low = middle;
			} else {
				if ((uint32)pieces[middle - 1].movieTime <= movieTime)
					break;

				high = middle;
			}

			middle = low + (high - low) / 2;
		} while (high != low);
	}

	// A single piece is answered by 0, and the caller reads what lies before the list: the first piece is the one
	return middle ? (uint)middle - 1 : 0;
}

ComponentResult SoundMedia::mediaSample(int32 time, bool withData, MediaSample &out) {
	const FixMath &math = _host.math();
	ComponentResult result = QuickTime::kNoErr;
	out = MediaSample();

	const int32 movieTime = math.mulDiv(time, _audio.movieTimeScale, (int32)_audio.sampleRate);
	if (movieTime < 0 || _trackDuration <= movieTime || _pieces.empty()) {
		_host.setError(kInvalidTime);
		return kInvalidTime;
	}

	const QuickTime::AudioPiece &piece = _pieces[soundPieceFor(_pieces, (uint32)movieTime)];
	int32 pieceStartFrame = time;
	if ((uint32)movieTime != (uint32)piece.movieTime)
		pieceStartFrame = math.mulDiv(piece.movieTime, (int32)_audio.sampleRate, _audio.movieTimeScale);

	// The samples are asked for without a limit: every frame from the time to the end of the piece
	const int32 maxSamples = 0x7FFFFFFF;
	int32 frameOffset;
	int32 fileOffset;
	uint32 frames;
	int32 bytes;

	if (_audio.ima4) {
		const int32 into = time - pieceStartFrame;
		frameOffset = into - (into & 0x3F);
		fileOffset = (int32)piece.offset + (int32)((((uint32)(frameOffset + 63) & 0xFFFFFFC1u) >> 1) + (((uint32)(frameOffset + 63) & 0xFFFFFFDFu) >> 5));
		frames = (uint32)((int32)piece.frames - frameOffset);

		const int32 limit = maxSamples - maxSamples % 64;
		if (frames >= (uint32)limit)
			frames = (uint32)limit;

		bytes = (int32)((((frames + 63) & 0xFFFFFFDFu) >> 5) + (((frames + 63) & 0xFFFFFFC1u) >> 1));
	} else {
		const uint32 shift = _audio.frameShift & 31;
		frameOffset = time - pieceStartFrame;
		frames = (uint32)((int32)piece.frames - frameOffset);
		fileOffset = (int32)piece.offset + (frameOffset << shift);
		if (frames >= (uint32)maxSamples)
			frames = (uint32)maxSamples;

		bytes = (int32)(frames << shift);
	}

	if (frames == 0) {
		_host.setError(kInsufficientMemory);
		return kInsufficientMemory;
	}

	if (piece.offset == -1)
		fileOffset = -1;

	out.fileOffset = fileOffset;
	out.dataSize = bytes;
	out.startTime = frameOffset + pieceStartFrame;
	out.duration = 1;
	out.descriptionIndex = 1;
	out.sampleCount = (int32)frames;
	out.flags = 0;

	if (withData) {
		if (piece.offset == -1) {
			// Silence: zeros for signed samples, the middle of the range for the others
			out.data.resize((uint)bytes, _dataKind == kDataTwos ? 0 : 0x80);
		} else if (!readSampleBytes(_host, _trackInfo, (uint64)(uint32)fileOffset, (uint32)bytes, out.data)) {
			result = kInternalQuickTimeError;
		}
	}

	_host.setError(result);
	return result;
}

} // End of namespace QuickTimeLegacy
