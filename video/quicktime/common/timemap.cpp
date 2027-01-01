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

#include "common/util.h"

#include "video/quicktime/common/timemap.h"

namespace QuickTime {

namespace {

const int32 kInt32Min = (int32)0x80000000u;
const int32 kInt32Max = 0x7FFFFFFF;

int32 add32(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

int32 sub32(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

uint32 magnitude(int32 value) {
	return value < 0 ? 0u - (uint32)value : (uint32)value;
}

// The last of the records from index on that start together.
uint32 endOfRun(const int32 *start, uint32 count, uint32 index) {
	while (index + 1 < count && start[index + 1] == start[index])
		index++;
	return index;
}

// The record of a sorted table of start times that is current at a time: the last record that
// starts at or before it, the last real one (count - 2) for times from its start on, and of equal
// starts the last. The count includes the closing record.
uint32 findRecord(const int32 *start, uint32 count, int32 time) {
	if (count < 2)
		return 0;

	uint32 index = 0;
	if (time > 0) {
		uint32 last = count - 2;
		if (start[last] <= time)
			return last;

		uint32 low = 0;
		uint32 high = last;
		while (high - low > 1) {
			uint32 middle = (low + high) / 2;
			if (start[middle] <= time)
				low = middle;
			else
				high = middle;
		}
		index = low;
	}

	return endOfRun(start, count, index);
}

} // End of anonymous namespace

int32 legacyMulDiv(int32 value, int32 multiplier, int32 divisor, bool rounds) {
	if (divisor == 0)
		return kInt32Min;

	uint32 negatives = (divisor < 0) + (value < 0) + (multiplier < 0);
	uint32 magnitudeDivisor = magnitude(divisor);
	uint64 product = (uint64)magnitude(value) * magnitude(multiplier);

	if ((uint32)(product >> 32) >= ((magnitudeDivisor + 1u) >> 1))
		return kInt32Min;

	uint32 quotient = (uint32)(product / magnitudeDivisor);
	uint32 remainder = (uint32)(product % magnitudeDivisor);
	if (rounds && (uint64)remainder * 2u >= magnitudeDivisor)
		quotient++;

	return (negatives & 1) ? (int32)~quotient : (int32)quotient;
}

Fixed legacyFixedMul(Fixed a, Fixed b) {
	int64 product = (int64)a * (int64)b;
	return (Fixed)(uint32)(product / 65536);
}

Fixed legacyTimeScaleFactor(int32 destScale, uint32 srcScale, uint32 rate) {
	Fixed saturated = (rate & 0x80000000u) ? -1 : 1;
	int64 product64 = (int64)(int32)rate * (int64)(int32)srcScale;

	if (product64 < kInt32Min || product64 > kInt32Max)
		return saturated;

	int32 product = (int32)product64;
	int32 twice = add32(destScale, destScale);
	int32 negatedTwice = (int32)(0u - (uint32)twice);
	if (product == 0 || (product <= twice && product >= negatedTwice))
		return saturated;

	int64 dividend = (int64)destScale * ((int64)1 << 32);
	if (product == -1 && dividend == -0x7FFFFFFFFFFFFFFFLL - 1)
		return saturated;

	int64 quotient = dividend / product;
	int64 remainder = dividend % product;
	if (quotient >= 0 && remainder != 0)
		quotient++;

	if (quotient < kInt32Min || quotient > kInt32Max)
		return saturated;
	return (Fixed)quotient;
}

uint32 legacyInverseRate(uint32 rate) {
	if (rate <= 1)
		return 0xFFFFFFFFu;
	return (uint32)(((uint64)1 << 32) / rate);
}

uint32 earliestTimeAfter(uint32 time, const uint32 *candidates, uint count) {
	uint32 result = 0x7FFFFFFFu;
	for (uint i = 0; i < count; i++) {
		if (candidates[i] > time && candidates[i] < result)
			result = candidates[i];
	}
	return result == 0x7FFFFFFFu ? time : result;
}

int32 latestTimeBefore(int32 time, const int32 *candidates, uint count) {
	int32 result = -1;
	for (uint i = 0; i < count; i++) {
		if (candidates[i] < time && candidates[i] > result)
			result = candidates[i];
	}
	return result == -1 ? time : result;
}

void makeEditSegments(const Common::Array<EditEntry> &edits, bool hasEditList, TimeValue wholeDuration, Common::Array<EditSegment> &segments) {
	segments.clear();

	if (!hasEditList) {
		EditSegment whole;
		whole.movieStart = 0;
		whole.duration = wholeDuration;
		whole.mediaTime = 0;
		whole.rate = 0x10000;
		segments.push_back(whole);
		return;
	}

	TimeValue position = 0;
	segments.reserve(edits.size());
	for (uint i = 0; i < edits.size(); i++) {
		EditSegment segment;
		segment.movieStart = position;
		segment.duration = (TimeValue)edits[i].duration;
		segment.mediaTime = edits[i].mediaTime;
		segment.rate = edits[i].rate;
		segments.push_back(segment);
		position = add32(position, segment.duration);
	}
}

const uint32 FrameSchedule::kNoSample;
const uint32 FrameSchedule::kNoRecord;
const uint32 FrameSchedule::kDefaultMaxRecords;

FrameSchedule::FrameSchedule() : _movieDuration(0), _version(kVersion2_12) {
}

bool FrameSchedule::build(const MovieInfo &movie, const TrackInfo &track, Version version, uint32 maxRecords) {
	Common::Array<EditSegment> segments;
	makeEditSegments(track.edits, track.hasEditList, (TimeValue)movie.duration, segments);
	return build(track.media.samples, segments, track.media.timeScale, (TimeValue)track.media.duration, movie.timeScale,
			(TimeValue)movie.duration, track.media.kind == kMediaVideo, version, maxRecords);
}

bool FrameSchedule::build(const SampleTable &samples, const Common::Array<EditSegment> &edits, TimeScale mediaTimeScale, TimeValue mediaDuration,
		TimeScale movieTimeScale, TimeValue movieDuration, bool videoTrack, Version version, uint32 maxRecords) {
	_records.clear();
	_starts.clear();
	_version = version;
	_movieDuration = movieDuration;

	uint32 sampleCount = samples.sampleCount();
	if (sampleCount == 0 || !samples.timingCoversAllSamples() || sampleCount >= maxRecords)
		return false;

	// the table in media time: a record per sample and the closing one
	Common::Array<int32> start;
	Common::Array<uint8> flags;
	start.resize(sampleCount + 1);
	flags.resize(sampleCount + 1);
	for (uint32 i = 0; i < sampleCount; i++) {
		uint64 sampleStart = 0;
		uint32 duration = 0;
		samples.sampleTiming(i, sampleStart, duration);
		start[i] = (int32)(uint32)sampleStart;
		flags[i] = samples.isSyncSample(i) ? kKey : 0;
	}
	start[sampleCount] = mediaDuration;
	flags[sampleCount] = kLast;

	Record closing;
	closing.start = movieDuration;
	closing.sample = kNoSample;
	closing.flags = kLast;

	// a single edit of the whole movie only scales the start times
	if (edits.size() == 1 && edits[0].mediaTime == 0 && edits[0].duration == movieDuration) {
		Fixed factor = legacyTimeScaleFactor(movieTimeScale, mediaTimeScale, edits[0].rate);
		_records.reserve(sampleCount + 1);
		for (uint32 i = 0; i < sampleCount; i++) {
			Record r;
			r.start = legacyFixedMul(start[i], factor);
			r.sample = i;
			r.flags = flags[i];
			_records.push_back(r);
		}
		_records.push_back(closing);
		finishStarts();
		return true;
	}

	// what each edit uses of the media
	struct Use {
		TimeValue movieStart;
		TimeValue mediaTime;
		Fixed factor;
		uint32 first;
		uint32 last;
		uint32 hidden;
		bool empty;
	};

	Common::Array<Use> uses;
	uses.resize(edits.size());
	TimeValue movieTime = 0;
	uint64 total = 0;

	for (uint e = 0; e < edits.size(); e++) {
		const EditSegment &edit = edits[e];
		Use &use = uses[e];
		use.movieStart = movieTime;
		use.mediaTime = edit.mediaTime;
		use.factor = 0;
		use.first = 0;
		use.last = 0;
		use.hidden = 0;
		use.empty = edit.mediaTime == -1;

		if (!use.empty) {
			use.factor = legacyTimeScaleFactor(movieTimeScale, mediaTimeScale, edit.rate);

			TimeValue scaledDuration;
			if (videoTrack && version >= kVersion2_01) {
				Fixed scaledRate = legacyFixedMul(mediaTimeScale, edit.rate);
				Fixed durationScale = legacyTimeScaleFactor(scaledRate, movieTimeScale, 0x10000);
				scaledDuration = legacyFixedMul(edit.duration, durationScale);
			} else {
				scaledDuration = legacyFixedMul(edit.duration, use.factor);
			}

			use.first = findRecord(start.data(), sampleCount + 1, edit.mediaTime);
			use.last = findRecord(start.data(), sampleCount + 1, add32(scaledDuration, edit.mediaTime));
			if (use.last < use.first)
				use.last = use.first;

			// an edit that ends before the movie does gives up the samples that start at or after
			// its end
			TimeValue editEnd = add32(movieTime, edit.duration);
			if (editEnd < movieDuration) {
				while (use.first < use.last) {
					TimeValue shown = add32(legacyFixedMul(sub32(start[use.last], edit.mediaTime), use.factor), use.movieStart);
					if (shown < editEnd)
						break;
					use.last--;
				}
			}

			// the decoder has to start at a key frame
			while (use.first > 0 && !(flags[use.first] & kKey)) {
				use.first--;
				use.hidden++;
			}
		}

		total += use.last - use.first + 1;
		movieTime = add32(movieTime, edit.duration);
		if (total + 2 > maxRecords)
			return false;
	}

	_records.reserve((uint32)total + 2);
	for (uint e = 0; e < edits.size(); e++) {
		const Use &use = uses[e];

		if (use.empty) {
			Record gap;
			gap.start = use.movieStart;
			gap.sample = kNoSample;
			gap.flags = kHidden;
			_records.push_back(gap);
			continue;
		}

		for (uint32 k = 0; k <= use.last - use.first; k++) {
			uint32 source = use.first + k;
			Record r;
			r.sample = source < sampleCount ? source : kNoSample;
			r.flags = flags[source];
			if (k < use.hidden) {
				r.start = use.movieStart;
				r.flags |= kHidden;
			} else if (k == use.hidden) {
				r.start = use.movieStart;
			} else {
				r.start = add32(legacyFixedMul(sub32(start[source], use.mediaTime), use.factor), use.movieStart);
			}
			_records.push_back(r);
		}
	}

	if (add32(movieTime, 1) < movieDuration) {
		Record gap;
		gap.start = movieTime;
		gap.sample = kNoSample;
		gap.flags = kHidden;
		_records.push_back(gap);
	}

	_records.push_back(closing);
	finishStarts();
	return true;
}

void FrameSchedule::finishStarts() {
	_starts.resize(_records.size());
	for (uint i = 0; i < _records.size(); i++)
		_starts[i] = _records[i].start;
}

uint32 FrameSchedule::recordAtTime(TimeValue time) const {
	return findRecord(_starts.data(), _starts.size(), time);
}

uint32 FrameSchedule::recordAtTime(TimeValue time, uint32 current, TimeValue slack) const {
	uint32 count = _starts.size();
	if (count < 2 || time <= 0)
		return recordAtTime(time);

	const int32 *start = _starts.data();
	uint32 last = count - 2;
	if (start[last] <= time)
		return last;

	int32 cur = (current == kNoRecord || current >= count) ? 0 : (int32)current;
	int32 startTime = start[cur];

	if (time >= startTime) {
		if (add32(startTime, slack) >= time) {
			do {
				++cur;
			} while ((uint32)cur < last && start[cur] <= time);

			return endOfRun(start, count, cur - 1);
		}
	} else if (sub32(startTime, slack) <= time) {
		do {
			--cur;
		} while (cur > 0 && start[cur] >= time);

		return endOfRun(start, count, cur + 1);
	}

	return recordAtTime(time);
}

TimeValue FrameSchedule::startTime(int32 index) const {
	if (_records.empty())
		return 0;
	if (index < 0)
		index = 0;
	if ((uint32)index >= _records.size())
		index = _records.size() - 1;
	return _records[index].start;
}

bool FrameSchedule::isHiddenId(int32 id) const {
	return id >= 1 && (uint32)id <= _records.size() && isHidden(id - 1);
}

bool FrameSchedule::isVisibleKey(uint32 index) const {
	return (_records[index].flags & (kKey | kHidden)) == kKey;
}

uint32 FrameSchedule::displayedRecordAtTime(TimeValue time) const {
	int32 count = _records.size();
	int32 id = (int32)recordAtTime(time) + 1;

	if (id <= 1)
		return 0;
	if (id >= count)
		return count - 1;

	if (count - id != 1 && isHiddenId(id)) {
		do {
			if (id <= 1)
				break;
			--id;
		} while (isHiddenId(id));
	}
	return id - 1;
}

uint32 FrameSchedule::previousKey(uint32 index, uint32 floor) const {
	if (_records.empty())
		return 0;
	if (index >= _records.size())
		index = _records.size() - 1;
	if (floor > index)
		floor = 0;
	while (floor < index) {
		if (isKey(index))
			break;
		--index;
	}
	return index;
}

uint32 FrameSchedule::nextKey(uint32 index, uint32 limit) const {
	uint32 count = _records.size();
	if (count == 0)
		return 0;
	if (index >= count)
		index = count - 1;
	if (limit < index || limit + 1 > count)
		limit = count - 1;
	while (limit > index) {
		if (isKey(index))
			break;
		++index;
	}
	return index;
}

uint32 FrameSchedule::displayableInRange(uint32 first, uint32 last) const {
	uint32 count = 0;
	if (last >= _records.size())
		last = _records.size() - 1;
	for (uint32 i = first; i <= last && i < _records.size(); i++) {
		if (!(_records[i].flags & (kHidden | kLast)))
			count++;
	}
	return count;
}

uint32 FrameSchedule::stepRecord(uint32 index, int32 frames) const {
	int32 count = _records.size();
	int32 last = count - 1;
	int32 id = (int32)index + 1;
	int32 result = id;
	bool atEnd = _version >= kVersion2_01;

	if (count < 2)
		return 0;
	if (last < id)
		return last - 1;
	if (frames == 0)
		return index;

	if (frames > 0) {
		if (last > result) {
			for (;;) {
				bool skipped = isHiddenId(result + 1) && (!atEnd || count - 2 > result);
				if (!skipped && --frames == 0)
					return result;

				++result;
				if (last <= result)
					break;
			}
		}

		if (isHiddenId(result + 1) && (!atEnd || count - 2 > result)) {
			do {
				--result;
			} while (isHiddenId(result + 1));
		}
		return result < 0 ? 0 : result;
	}

	if (result > 1) {
		for (;;) {
			if (!isHiddenId(result - 1) && ++frames == 0)
				return result - 2;

			--result;
			if (result <= 1)
				break;
		}
	}

	if (_version >= kVersion2_01)
		return 0;

	result = 1;
	while (isHiddenId(result))
		++result;
	return result - 1;
}

TimeValue FrameSchedule::timeAfterFrameStep(TimeValue time, int32 frames) const {
	if (_records.empty() || (frames == 0 && _version >= kVersion2_01))
		return time;

	int32 step = frames;
	if (frames < 0 && _version >= kVersion2_01 && _movieDuration <= time)
		step = frames + 1;

	return startTime((int32)stepRecord(recordAtTime(time), step));
}

TimeValue FrameSchedule::timeAfterKeyFrameStep(TimeValue time, int32 keyFrames) const {
	int32 count = _records.size();
	if (count < 2)
		return -1;

	int32 id = (int32)recordAtTime(time) + 1;
	int32 remaining = keyFrames;
	int32 found;

	if (keyFrames > 0) {
		if (!(_records[id - 1].start == time && isVisibleKey(id - 1))) {
			if (id >= count)
				return -1;

			do {
				if (isVisibleKey(id - 1))
					break;
				++id;
			} while (id < count);

			if (id >= count)
				return -1;
			remaining = keyFrames - 1;
		}

		found = id;
		for (; remaining > 0 && id < count; id++) {
			if (isVisibleKey(id - 1)) {
				remaining--;
				found = id;
			}
		}
		return _records[found - 1].start;
	}

	if (id <= 0)
		return -1;

	do {
		if (isVisibleKey(id - 1))
			break;
		--id;
	} while (id > 0);

	if (id <= 0)
		return -1;

	found = id;
	if (keyFrames < 0) {
		do {
			if (id <= 0)
				break;
			if (isVisibleKey(id - 1)) {
				remaining++;
				found = id;
			}
			--id;
		} while (remaining < 0);
	}
	return _records[found - 1].start;
}

bool audioFormatOf(const MovieInfo &movie, const TrackInfo &track, Version version, AudioFormat &format) {
	const SampleTable &table = track.media.samples;
	if (table.descriptions.empty() || table.descriptions[0].kind != kMediaSound)
		return false;

	const SampleDescription &description = table.descriptions[0];
	format.channels = description.sound.channels;
	format.frameShift = (((uint32)(description.sound.sampleSize >> 3) * description.sound.channels) >> 1) & 31;
	format.ima4 = description.format == MKTAG('i', 'm', 'a', '4');
	format.sampleRate = description.sound.sampleRate >> 16;
	format.editRate = version < kVersion2_01 ? (uint32)track.media.timeScale : format.sampleRate;
	format.movieTimeScale = movie.timeScale;
	return true;
}

namespace {

// The chunk that holds a frame of the media: the last one that starts at or before it.
bool findChunk(const SampleTable &samples, uint32 frame, ChunkInfo &chunk) {
	uint32 count = samples.chunkCount();
	if (count == 0)
		return false;

	uint32 low = 0;
	uint32 high = count;
	ChunkInfo probe;
	while (high - low > 1) {
		uint32 middle = (low + high) / 2;
		if (!samples.chunk(middle, probe))
			return false;
		if (probe.firstSample <= frame)
			low = middle;
		else
			high = middle;
	}
	return samples.chunk(low, chunk);
}

// Bytes from the start of a chunk to a frame of an 'ima4' chunk: the packet that holds the frame,
// whole, 34 bytes a channel.
int64 ima4Bytes(uint32 frames, uint32 channels) {
	uint32 packetFrames = (frames & ~0x3Fu) + 63;
	uint32 perChannel = ((packetFrames & ~0x3Eu) >> 1) + ((packetFrames & ~0x20u) >> 5);
	return (int64)((uint64)perChannel << ((channels ? channels - 1 : 0) & 31));
}

} // End of anonymous namespace

bool buildAudioPieces(const SampleTable &samples, const Common::Array<EditSegment> &edits, const AudioFormat &format, Version version,
		Common::Array<AudioPiece> &pieces, uint32 maxPieces) {
	pieces.clear();
	if (samples.chunkCount() == 0)
		return false;

	const int32 maxBytes = (int32)(version >= kVersion2_01 ? 0x1F00 : 0xB3B0);
	const bool rounds = version >= kVersion2_01;
	const uint32 shift = format.frameShift & 31;

	for (uint e = 0; e < edits.size(); e++) {
		const EditSegment &edit = edits[e];
		int32 editFrames = legacyMulDiv(edit.duration, (int32)format.editRate, format.movieTimeScale, rounds);

		// the original divides by the rate: an edit that does not move forward is silence
		bool silent = edit.mediaTime == -1 || edit.rate <= 0;
		Fixed rate = edit.rate <= 0 ? 0x10000 : edit.rate;
		uint32 inverse = legacyInverseRate((uint32)rate);

		uint32 mediaPosition = silent ? 0 : (uint32)edit.mediaTime;
		uint32 offsetInChunk = 0;
		int32 used = 0;
		TimeValue position = edit.movieStart;
		uint32 previousChunk = 0xFFFFFFFFu;
		ChunkInfo chunk = ChunkInfo();

		while (editFrames != 0) {
			int32 available;

			if (silent) {
				previousChunk = 0xFFFFFFFFu;
				available = legacyFixedMul(editFrames, rate);
			} else {
				if (!findChunk(samples, mediaPosition, chunk))
					break;

				// an edit that starts after the last frame has nothing to play
				if (mediaPosition - chunk.firstSample >= chunk.sampleCount)
					break;

				offsetInChunk = mediaPosition - chunk.firstSample;
				int32 chunkFramesToEnd = sub32((int32)chunk.sampleCount, (int32)offsetInChunk);
				if (inverse != 0x10000)
					chunkFramesToEnd = legacyFixedMul(chunkFramesToEnd, (Fixed)inverse);

				if (editFrames >= chunkFramesToEnd)
					available = sub32((int32)chunk.sampleCount, (int32)offsetInChunk);
				else
					available = legacyFixedMul(editFrames, rate);

				if (chunk.index == previousChunk) {
					available = 0;
					editFrames = 0;
				}
				previousChunk = chunk.index;
			}

			if (available <= 0)
				break;

			while (available > 0) {
				int64 wanted = (int64)available << shift;
				int32 pieceBytes = wanted > maxBytes ? maxBytes : (int32)wanted;
				int32 pieceFrames = pieceBytes >> shift;
				if (pieceFrames <= 0 || pieces.size() >= maxPieces)
					return false;

				AudioPiece piece;
				piece.movieTime = position;
				piece.frames = (uint32)pieceFrames;
				piece.rate = rate;
				if (silent)
					piece.offset = -1;
				else if (format.ima4 && version >= kVersion2_01)
					piece.offset = (int64)chunk.offset + ima4Bytes(offsetInChunk, format.channels);
				else
					piece.offset = (int64)chunk.offset + (int64)((uint64)offsetInChunk << shift);
				pieces.push_back(piece);

				int32 step = inverse == 0x10000 ? pieceFrames : legacyFixedMul(pieceFrames, (Fixed)inverse);
				used = add32(used, step);
				if (version < kVersion2_01)
					position = add32(position, legacyMulDiv(add32(step, 1), format.movieTimeScale, (int32)format.sampleRate, rounds));
				else
					position = add32(edit.movieStart, legacyMulDiv(used, format.movieTimeScale, (int32)format.sampleRate, rounds));

				if (!silent) {
					mediaPosition += pieceFrames;
					offsetInChunk += pieceFrames;
				}
				editFrames = sub32(editFrames, step);
				available -= pieceFrames;
			}
		}
	}

	return true;
}

bool buildAudioPieces(const MovieInfo &movie, const TrackInfo &track, Version version, Common::Array<AudioPiece> &pieces, uint32 maxPieces) {
	pieces.clear();

	AudioFormat format;
	if (!audioFormatOf(movie, track, version, format))
		return false;

	Common::Array<EditSegment> edits;
	makeEditSegments(track.edits, track.hasEditList, (TimeValue)track.duration, edits);
	return buildAudioPieces(track.media.samples, edits, format, version, pieces, maxPieces);
}

uint32 audioPieceAtTime(const Common::Array<AudioPiece> &pieces, TimeValue time) {
	if (pieces.empty())
		return 0;

	// the first piece that starts after the time, minus one
	uint32 low = 0;
	uint32 high = pieces.size();
	while (low < high) {
		uint32 middle = (low + high) / 2;
		if ((uint32)pieces[middle].movieTime <= (uint32)time)
			low = middle + 1;
		else
			high = middle;
	}
	return low == 0 ? 0 : low - 1;
}

int32 audioFramesInto(const AudioPiece &piece, TimeValue time, const AudioFormat &format, Version version) {
	return legacyMulDiv(sub32(time, piece.movieTime), (int32)format.editRate, format.movieTimeScale, version >= kVersion2_01);
}

namespace {

// The first piece that starts after a time is found by the search of the original, which narrows a
// range whose ends move in steps of one; it answers the file offset of the piece before it. A
// silent piece and a time past the end of the track have none.
int32 soundOffsetAt(const Common::Array<AudioPiece> &pieces, TimeValue soundDuration, TimeValue time) {
	if ((uint32)soundDuration < (uint32)time || pieces.size() < 2)
		return -1;

	int32 low = 1;
	int32 high = (int32)pieces.size();
	int32 id = high / 2;

	do {
		if ((uint32)time >= (uint32)pieces[id].movieTime) {
			if (id == low)
				++low;
			else
				low = id;
		} else {
			if ((uint32)pieces[id - 1].movieTime <= (uint32)time)
				break;

			high = id;
		}

		id = low + (high - low) / 2;
	} while (high != low);

	return (int32)pieces[id - 1].offset;
}

// The same for the picture: the file offset of the sample that starts at or before the time, and
// none for a time after the last record or a record that has no sample.
int32 pictureOffsetAt(const FrameSchedule &video, const SampleTable &samples, TimeValue time) {
	const int32 count = (int32)video.count();
	if (count < 2)
		return -1;

	int32 low = 1;
	int32 high = count;
	int32 id = high / 2;

	do {
		if (video.record(id).start <= time) {
			if (id == low)
				++low;
			else
				low = id;
		} else {
			if (video.record(id - 1).start <= time)
				break;

			high = id;
		}

		id = low + (high - low) / 2;
	} while (high != low);

	if (video.record(count - 1).start < time)
		return -1;

	const FrameSchedule::Record &record = video.record(id - 1);
	SampleLocation location;
	if (record.sample == FrameSchedule::kNoSample || !samples.sampleLocation(record.sample, location))
		return -1;

	return (int32)location.offset;
}

} // End of anonymous namespace

int32 audioPreloadAmount(const Common::Array<AudioPiece> &pieces, TimeValue soundDuration, const FrameSchedule &video, const SampleTable &videoSamples,
		TimeValue movieDuration, TimeScale movieTimeScale, Version version, int32 *dataRate) {
	if (dataRate)
		*dataRate = -1;

	const bool rounds = version >= kVersion2_01;
	const int32 movieMs = legacyMulDiv((int32)movieDuration, 1000, movieTimeScale, rounds);
	if (movieMs < 5000)
		return -1;

	// the window is the middle half of the movie, at least from 2 to 6 seconds
	int32 quarterPoint = movieMs >> 2;
	int32 lastPoint = movieMs - (movieMs >> 2);
	if (quarterPoint <= 2000)
		quarterPoint = 2000;
	if (lastPoint <= 6000)
		lastPoint = 6000;

	const int32 window = lastPoint - quarterPoint;
	const int32 halfWindow = window >> 1;
	if (window < 1000 || lastPoint > movieMs)
		return -1;

	const TimeValue quarterTime = legacyMulDiv(quarterPoint, movieTimeScale, 1000, rounds);
	const TimeValue lastTime = legacyMulDiv(lastPoint, movieTimeScale, 1000, rounds);

	const int32 soundAtQuarter = soundOffsetAt(pieces, soundDuration, quarterTime);
	const int32 soundAtLast = soundOffsetAt(pieces, soundDuration, lastTime);
	if (soundAtQuarter == -1 && soundAtLast == -1)
		return -1;

	// how many bytes of the file each kind has read in a second, and where it is half way
	int32 soundRate = -1;
	int32 soundMiddle = -1;
	if (soundAtQuarter != -1 && soundAtLast != -1) {
		soundRate = legacyMulDiv(sub32(soundAtLast, soundAtQuarter), 1000, window, rounds);
		soundMiddle = soundAtQuarter / 2 + soundAtLast / 2;
	}

	const int32 pictureAtQuarter = pictureOffsetAt(video, videoSamples, quarterTime);
	const int32 pictureAtLast = pictureOffsetAt(video, videoSamples, lastTime);
	if (pictureAtQuarter == -1 && pictureAtLast == -1)
		return -1;

	int32 pictureRate = -1;
	int32 pictureMiddle = -1;
	if (pictureAtQuarter != -1 && pictureAtLast != -1) {
		pictureRate = legacyMulDiv(sub32(pictureAtLast, pictureAtQuarter), 1000, window, rounds);
		pictureMiddle = pictureAtLast / 2 + pictureAtQuarter / 2;
	}

	if (pictureRate == -1 && soundRate == -1)
		return -1;

	if (dataRate)
		*dataRate = version >= kVersion2_12 ? window : (pictureRate != -1 ? pictureRate : soundRate);

	// how early the sound has to be read for the picture, and how late the picture is for the
	// sound, at both ends of the window
	int32 soundFirst = -1;
	int32 soundLast = -1;
	int32 pictureFirst = -1;
	int32 pictureLast = -1;

	if (pictureRate != -1) {
		if (soundAtQuarter != -1)
			soundFirst = sub32(legacyMulDiv(sub32(pictureMiddle, soundAtQuarter), 1000, pictureRate, rounds), halfWindow);
		if (soundAtLast != -1)
			soundLast = sub32(halfWindow, legacyMulDiv(sub32(soundAtLast, pictureMiddle), 1000, pictureRate, rounds));
	}

	if (soundRate != -1) {
		if (pictureAtQuarter != -1)
			pictureFirst = sub32(halfWindow, legacyMulDiv(sub32(soundMiddle, pictureAtQuarter), 1000, soundRate, rounds));
		if (pictureAtLast != -1)
			pictureLast = sub32(legacyMulDiv(sub32(pictureAtLast, soundMiddle), 1000, soundRate, rounds), halfWindow);
	}

	// a measure that happens to be -1 does not count
	int32 measures = 0;
	int32 sum = 0;
	const int32 measure[4] = {pictureFirst, pictureLast, soundFirst, soundLast};
	for (uint i = 0; i < ARRAYSIZE(measure); i++) {
		if (measure[i] != -1) {
			measures++;
			sum = add32(sum, measure[i]);
		}
	}

	if (measures == 0)
		return -1;

	// a negative average leaves the amount of the sound track as it is
	const int32 amount = sum / measures;
	return amount >= 0 ? amount : -1;
}

} // End of namespace QuickTime
