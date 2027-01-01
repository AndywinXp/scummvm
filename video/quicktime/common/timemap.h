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

#ifndef VIDEO_QUICKTIME_COMMON_TIMEMAP_H
#define VIDEO_QUICKTIME_COMMON_TIMEMAP_H

#include "common/array.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

/**
 * @file
 * The time mapping of the legacy releases: movie time to track time through
 * the edit list, to media time and to the sample, chunk and offset.
 *
 * The arithmetic is the one of the original, bit for bit. Times are 32 bit
 * and wrap, rates and factors are 16.16.
 */

namespace QuickTime {

/**
 * Multiply and divide with a 64 bit product.
 *
 * The result is value * multiplier / divisor with the quotient rounded half
 * up when @p rounds is set, cut otherwise. A negative result is the one's
 * complement of its magnitude, as in the original.
 *
 * @return the quotient, or 0x80000000 for a zero divisor or a quotient that
 *         does not fit.
 */
int32 legacyMulDiv(int32 value, int32 multiplier, int32 divisor, bool rounds);

/**
 * Multiply two 16.16 numbers.
 *
 * This is (a * b) / 65536 with a 64 bit product, cut toward zero.
 */
Fixed legacyFixedMul(Fixed a, Fixed b);

/**
 * Get the movie ticks of a media tick divided by the rate, as a 16.16 number.
 *
 * This is destScale * 2^32 / (rate * srcScale), cut toward zero and then one
 * more when positive and not exact. For a product rate * srcScale that does
 * not fit 32 bits, or is at most twice destScale in magnitude, the factor is
 * 1, or -1 when the rate is negative.
 */
Fixed legacyTimeScaleFactor(int32 destScale, uint32 srcScale, uint32 rate);

/**
 * Get the inverse of a 16.16 rate.
 *
 * This is 2^32 / rate, or 0xFFFFFFFF for a rate of 0 or 1.
 */
uint32 legacyInverseRate(uint32 rate);

/**
 * Get the earliest of some times after a time.
 *
 * The candidates are compared as unsigned numbers and those from 0x7FFFFFFF on
 * do not count.
 *
 * @return the earliest candidate after @p time, or @p time when there is none.
 */
uint32 earliestTimeAfter(uint32 time, const uint32 *candidates, uint count);

/**
 * Get the latest of some times before a time.
 *
 * Negative candidates do not count.
 *
 * @return the latest candidate before @p time, or @p time when there is none.
 */
int32 latestTimeBefore(int32 time, const int32 *candidates, uint count);

/** An edit of a track in running form. */
struct EditSegment {
	TimeValue movieStart;  // Movie time scale: the durations of the edits before it.
	TimeValue duration;    // Movie time scale.
	TimeValue mediaTime;   // Media time scale, -1 for an empty edit.
	Fixed rate;            // 16.16.
};

/**
 * Get the edits of a track in running form.
 *
 * A track without an edit list has one edit of @p wholeDuration from media
 * time 0 at rate 1: the movie duration for a visual track, the duration of
 * the track header for a sound track. A list that is there and empty stays
 * empty.
 */
void makeEditSegments(const Common::Array<EditEntry> &edits, bool hasEditList, TimeValue wholeDuration, Common::Array<EditSegment> &segments);

/**
 * What a visual track shows when.
 *
 * This is the sample table of the track with its edit list applied, in movie
 * time. It has one record for each sample that an edit uses, in the order the
 * edits play them. An empty edit and a gap at the end are records without a
 * sample, and the last record closes the movie.
 *
 * With f = legacyTimeScaleFactor(movieTS, mediaTS, rate) of an edit:
 * - A record after the first of its edit starts at
 *   movieStart + legacyFixedMul(mediaStart - editMediaTime, f).
 * - An edit ends in media time at
 *   editMediaTime + legacyFixedMul(duration, g), with g = f. For video from
 *   2.01 on g = legacyTimeScaleFactor(legacyFixedMul(mediaTS, rate), movieTS,
 *   0x10000).
 * - The samples of an edit run from the one at its media start, moved back to
 *   the key frame at or before it, to the one at its end. Of an edit that
 *   ends before the movie does, the last ones that start at or after its end
 *   are left out.
 * - The samples that were moved back, and the first of the edit, start at the
 *   movieStart of the edit; the moved ones are hidden.
 * - An edit list that ends before the movie does leaves a hidden gap record at
 *   its end, and the closing record starts at the movie duration.
 * - A single edit from media time 0 that lasts the whole movie only scales
 *   the start of every record by f.
 */
class FrameSchedule {
public:
	enum {
		kHidden = 1,  // Decoded for the records after it but not shown; so is a gap.
		kKey = 2,     // A sync sample.
		kLast = 4     // The closing record.
	};

	/** The sample of the records that have none. */
	static const uint32 kNoSample = 0xFFFFFFFFu;

	/** The record before the first, for recordAtTime(). */
	static const uint32 kNoRecord = 0xFFFFFFFFu;

	static const uint32 kDefaultMaxRecords = 1 << 22;

	struct Record {
		TimeValue start;  // Movie time scale.
		uint32 sample;    // 0-based sample of the media, or kNoSample.
		uint8 flags;
	};

	FrameSchedule();

	/**
	 * Build the schedule of a visual track.
	 *
	 * @param videoTrack  true for a video track, false for text and sprites
	 * @return false for a track without samples, with fewer start times than
	 *         samples or that needs more than @p maxRecords records.
	 */
	bool build(const SampleTable &samples, const Common::Array<EditSegment> &edits, TimeScale mediaTimeScale, TimeValue mediaDuration,
			TimeScale movieTimeScale, TimeValue movieDuration, bool videoTrack, Version version, uint32 maxRecords = kDefaultMaxRecords);

	/** Build the schedule of a track of a parsed movie. */
	bool build(const MovieInfo &movie, const TrackInfo &track, Version version, uint32 maxRecords = kDefaultMaxRecords);

	/** Number of records, the closing one included. */
	uint32 count() const { return _records.size(); }

	const Record &record(uint32 index) const { return _records[index]; }
	TimeValue movieDuration() const { return _movieDuration; }
	bool isHidden(uint32 index) const { return (_records[index].flags & kHidden) != 0; }
	bool isKey(uint32 index) const { return (_records[index].flags & kKey) != 0; }
	bool isLast(uint32 index) const { return (_records[index].flags & kLast) != 0; }

	/**
	 * Get the record that is current at a time.
	 *
	 * This is the last record that starts at or before the time and, of the
	 * records that start together, the last. For the times from the start of
	 * the last real record on it is that one, and for the times at or below 0
	 * it is the first. The closing record is only answered when it starts
	 * together with the last real one.
	 */
	uint32 recordAtTime(TimeValue time) const;

	/**
	 * Get the record that is current at a time while the movie plays.
	 *
	 * The original looks from the record that is showing: a time that is at
	 * most @p slack ticks away from its start is found by walking from it, and
	 * a time before it, by no more than @p slack, answers that record itself.
	 * SetMovieRate gives the original a slack of 4; before it the slack is 0.
	 *
	 * @param current  the record that is showing, or kNoRecord
	 */
	uint32 recordAtTime(TimeValue time, uint32 current, TimeValue slack) const;

	/**
	 * Get the start of a record.
	 *
	 * An index below 0 or beyond the end answers the first or the closing
	 * record.
	 */
	TimeValue startTime(int32 index) const;

	/**
	 * Get the record to display at a time.
	 *
	 * This is the current record, or the closest one before it that is not
	 * hidden.
	 */
	uint32 displayedRecordAtTime(TimeValue time) const;

	/**
	 * Get the key frame at or before a record.
	 *
	 * The walk stops at @p floor, which answers itself whether it is a key
	 * frame or not. A floor above the record counts as 0.
	 */
	uint32 previousKey(uint32 index, uint32 floor) const;

	/**
	 * Get the key frame at or after a record.
	 *
	 * The walk stops at @p limit. A limit before the record or past the last
	 * record counts as the last record.
	 */
	uint32 nextKey(uint32 index, uint32 limit) const;

	/**
	 * Count the displayable records from @p first to @p last, both included.
	 *
	 * The hidden records and the closing one do not count.
	 */
	uint32 displayableInRange(uint32 first, uint32 last) const;

	/**
	 * Move a record by a number of displayed frames, backward when negative.
	 *
	 * The release decides what happens at the ends of the table.
	 */
	uint32 stepRecord(uint32 index, int32 frames) const;

	/**
	 * Get the start time of the frame some frames after the one at a time.
	 *
	 * Negative frames go backward. The release decides what the ends of the
	 * movie and a step of 0 give.
	 */
	TimeValue timeAfterFrameStep(TimeValue time, int32 frames) const;

	/**
	 * Get the start time of the key frame that is the given number of key
	 * frames after the one at a time, backward when negative. A key frame has
	 * to be shown to count.
	 *
	 * @return the time, or -1 when there is none.
	 */
	TimeValue timeAfterKeyFrameStep(TimeValue time, int32 keyFrames) const;

private:
	Common::Array<Record> _records;
	Common::Array<int32> _starts;  // The start of every record, for the search.
	TimeValue _movieDuration;
	Version _version;

	void finishStarts();
	bool isHiddenId(int32 id) const;  // By 1-based number; false outside the table.
	bool isVisibleKey(uint32 index) const;
};

/** A stretch of a sound track that is read and played in one go. */
struct AudioPiece {
	TimeValue movieTime;  // Movie time scale: where it starts.
	int64 offset;         // Of its first frame in the file, -1 for silence.
	uint32 frames;        // Frames of the media.
	Fixed rate;           // 16.16, the rate of its edit.
};

/** What the pieces need to know of the sound of a track. */
struct AudioFormat {
	uint32 frameShift;  // log2 of the bytes of a frame: (bits per sample / 8 * channels) / 2.
	uint32 channels;
	bool ima4;          // 64 frames in 34 bytes a channel.
	uint32 sampleRate;  // Integer Hz of the description.
	uint32 editRate;    // Frames a second of the clock that turns the duration of an edit into frames.
	TimeScale movieTimeScale;
};

const uint32 kDefaultMaxAudioPieces = 1 << 20;

/**
 * Get the format of the sound of a track from its first sample description.
 *
 * @return false when the track has no sound description.
 */
bool audioFormatOf(const MovieInfo &movie, const TrackInfo &track, Version version, AudioFormat &format);

/**
 * Cut the edits of a sound track into the pieces that it plays.
 *
 * Every edit is cut at the end of the chunk that holds its media, where the
 * frames are the media time and a chunk holds samplesPerChunk frames, and at
 * the most bytes of a piece that the release plays at once. An empty edit,
 * and an edit of rate 0 or less, which the original divides by, are silence
 * and cut the same way.
 *
 * With inverse the inverse rate of the edit:
 * - The frames of an edit are legacyMulDiv(duration, editRate, movieTimeScale).
 * - A piece takes from a chunk the rest of the chunk when the edit lasts that
 *   long, that is legacyFixedMul(rest, inverse) frames, else
 *   legacyFixedMul(edit frames, rate). The frames of the edit that a piece uses
 *   up are legacyFixedMul(piece frames, inverse).
 * - The movie time of a piece after the first is the start of the edit +
 *   legacyMulDiv(frames of the edit used up so far, movieTimeScale,
 *   sampleRate). In 1.1 it is the time of the piece before it + legacyMulDiv(
 *   frames used up by that piece + 1, movieTimeScale, sampleRate).
 * - The offset is the one of the chunk + the frames into the chunk shifted by
 *   frameShift. For 'ima4' it adds 34 bytes a channel for each packet of 64
 *   frames, from the packet that holds the frame.
 * - An edit that starts after the last frame gives no pieces.
 *
 * @return false for a track without chunks, or one that needs more than
 *         @p maxPieces pieces.
 */
bool buildAudioPieces(const SampleTable &samples, const Common::Array<EditSegment> &edits, const AudioFormat &format, Version version,
		Common::Array<AudioPiece> &pieces, uint32 maxPieces = kDefaultMaxAudioPieces);

/** Cut the sound track of a parsed movie into pieces. */
bool buildAudioPieces(const MovieInfo &movie, const TrackInfo &track, Version version, Common::Array<AudioPiece> &pieces,
		uint32 maxPieces = kDefaultMaxAudioPieces);

/**
 * Get the last piece that starts at or before a time.
 *
 * The times compare as unsigned numbers and the first piece answers earlier
 * times.
 */
uint32 audioPieceAtTime(const Common::Array<AudioPiece> &pieces, TimeValue time);

/**
 * Get the frames of the media that a piece has played at a movie time.
 *
 * This is legacyMulDiv(time - start, editRate, movieTimeScale).
 */
int32 audioFramesInto(const AudioPiece &piece, TimeValue time, const AudioFormat &format, Version version);

/**
 * Get how far ahead the sound of a movie with a picture is read.
 *
 * The amount comes from the way the data of the two kinds is laid out in the
 * file. At the first and at the last quarter of the movie (from 2 seconds to
 * the end less a quarter, or 6 seconds) the file offsets that the sound and the
 * picture have reached say how many bytes each of them uses in a second and
 * where each is half way, and the amount is the average of how early the sound
 * has to be read for the picture and how late the picture is for the sound at
 * the two ends.
 *
 * A movie that lasts less than 5 seconds, one whose window is shorter than a
 * second and one whose offsets are missing at both ends (a time in silence, past
 * the track or without a sample) keep the amount of their sound track, and so
 * does a negative average.
 *
 * @param pieces         The pieces of the sound track that the offsets are taken from.
 * @param soundDuration  Duration of that sound track in movie time.
 * @param dataRate       Receives the data rate that the original gives its data handler once it has
 *                       worked out how fast the movie reads its file (the span of the window in
 *                       2.12, the rate of the picture or else of the sound in 2.01); -1 when it
 *                       gives none. May be 0.
 * @return the amount in milliseconds, or -1 when the sound track keeps its own.
 */
int32 audioPreloadAmount(const Common::Array<AudioPiece> &pieces, TimeValue soundDuration, const FrameSchedule &video, const SampleTable &videoSamples,
		TimeValue movieDuration, TimeScale movieTimeScale, Version version, int32 *dataRate = nullptr);

} // End of namespace QuickTime

#endif
