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

#ifndef VIDEO_QUICKTIME_MODERN_EDITS_H
#define VIDEO_QUICKTIME_MODERN_EDITS_H

#include "common/array.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * One edit of a track in running form: what plays from where in the movie.
 */
struct Edit {
	QuickTime::TimeValue movieStart; // Movie time scale: the durations of the edits before it.
	QuickTime::TimeValue duration;   // Movie time scale.
	QuickTime::TimeValue mediaTime;  // Media time scale, -1 for an empty edit.
	QuickTime::Fixed rate;           // 16.16: media time per movie time; the mapping takes 0 as 1.0.

	/**
	 * An empty edit shows nothing for its duration: nothing in it maps to a
	 * media time.
	 */
	bool isEmpty() const { return mediaTime < 0; }

	/**
	 * An edit that the list marks as empty, with a media time of -1. The search
	 * for an interesting time, the segment of a track and the question whether a
	 * track has an edit to play take only this one for empty: an edit with a media
	 * time below -1 is empty for the mapping (isEmpty()) but is no gap there.
	 */
	bool isGap() const { return mediaTime == -1; }
};

/**
 * The edit list of a track and the mapping of the movie time to the media
 * time through it.
 *
 * The arithmetic is the modern one: the time scale conversions of
 * convertTimeScale (timebase.h) and 64 bit products, not the rounding of
 * common/timemap.h, which stays with the engine of the earlier releases.
 *
 * The edits of the list are kept as the file has them. The duration of the
 * track is the one of its header, which may differ from the sum of the edits:
 * a time after the last edit and before the end of the track is in that edit,
 * which goes on. A track that has no edit (no list, or an empty one) gets
 * one that plays the whole of its media in the time of the track: see build().
 */
class EditMap {
public:
	EditMap();

	/**
	 * Make the map of a track.
	 *
	 * With edits the map has them as they are. Without, the loader of the
	 * toolbox makes one edit that plays the whole media in the shorter of the
	 * media (in the movie scale) and the duration of the header: its media rate
	 * is the media divided by the media time that the track covers, so that a
	 * media longer than its track is played faster, and its duration is that of
	 * the media at that rate. A media with no duration gives no edit.
	 *
	 * @param entries        The edits of the 'elst' atom.
	 * @param hasEditList    Whether the track has an 'elst' atom; one that is
	 *                       there and empty counts as none.
	 * @param headerDuration The duration of the track header, movie scale.
	 * @param mediaDuration  The duration of the media, media scale.
	 */
	void build(const Common::Array<QuickTime::EditEntry> &entries, bool hasEditList, QuickTime::TimeValue headerDuration, QuickTime::TimeScale movieScale,
		QuickTime::TimeScale mediaScale, QuickTime::TimeValue mediaDuration);

	uint count() const { return _edits.size(); }

	const Edit &edit(uint index) const { return _edits[index]; }

	/**
	 * The duration of the track, movie scale: the header's, or the edit made
	 * for a track without edits.
	 */
	QuickTime::TimeValue duration() const { return _duration; }

	/**
	 * The edit that a movie time is in: the first one whose end is past the time,
	 * or the last one for a time that its end does not reach.
	 *
	 * @return its index counted from 0, or -1 for a time that is negative or
	 *         at or after the duration of the track, and for a track with no edit
	 */
	int editIndexAt(QuickTime::TimeValue movieTime) const;

	/**
	 * Map a movie time to the media time.
	 *
	 * The media time of the edit plus the time since the edit started,
	 * converted to the media scale and multiplied by the rate of the edit; a
	 * time that reaches the end of the media gives the last tick of it.
	 *
	 * @return the media time, or -1 for a time outside the track and for a time
	 *         in an empty edit
	 */
	QuickTime::TimeValue mediaTimeAt(QuickTime::TimeValue movieTime) const;

	/** The rate of the edit that a time is in; 0 outside. */
	QuickTime::Fixed rateAt(QuickTime::TimeValue movieTime) const;

	/**
	 * Convert a stretch of movie time to media time at a rate: scaled to the
	 * media scale and multiplied by the rate unless it is 0 or 1.0.
	 */
	QuickTime::TimeValue movieToMediaDuration(QuickTime::TimeValue movieDelta, QuickTime::Fixed rate) const;

	QuickTime::TimeValue mediaToMovieDuration(QuickTime::TimeValue mediaDelta, QuickTime::Fixed rate) const;

	/**
	 * The next movie time at which the track starts or stops showing media
	 * (an edit of the other kind starts), the time the movie evaluates its
	 * tracks again.
	 *
	 * Going forward from inside the track it is the start of the next edit that
	 * is not of the kind of the one the time is in, or the end of the track when
	 * it comes before the end of the movie. Going backward it is the start of
	 * the run of edits of the kind the time is in (the toolbox counts it from the
	 * durations of the edits as it walks back, which is not the start of the run
	 * when the edits of the run last differently, and so does this); from past
	 * the end of the track the end of the track when the last edit shows media.
	 * Outside the track going forward there is none.
	 *
	 * @param movieTime  Where to start.
	 * @param forward    The direction of play.
	 * @return the movie time, or -1 when the track does not change again
	 */
	QuickTime::TimeValue nextActivityChange(QuickTime::TimeValue movieTime, bool forward) const {
		return nextChange(movieTime, forward, -1);
	}

	/**
	 * The same, for a movie that ends at a time: an end of the track at or
	 * after it is no change.
	 *
	 * @param movieEnd   The duration of the movie, or -1 when it is not known.
	 */
	QuickTime::TimeValue nextChange(QuickTime::TimeValue movieTime, bool forward, QuickTime::TimeValue movieEnd) const;

	/**
	 * The movie time at which a media time is shown, at the first edit that
	 * shows it in the direction of play from a time: the start of the edit plus
	 * the media time since the edit's media time, converted back to the movie
	 * scale at the rate of the edit (the inverse of mediaTimeAt, for the
	 * interesting times of a media). The edit that the time is in counts when
	 * the media time is shown at or after (before, going backward) that time.
	 *
	 * @param from       The movie time to start looking from.
	 * @param forward    The direction of play.
	 * @return the movie time, or -1 when no edit shows that media time
	 */
	QuickTime::TimeValue movieTimeOfMediaTime(QuickTime::TimeValue mediaTime, QuickTime::TimeValue from, bool forward) const;

	// Editing the list: what the calls of the toolbox that cut and move a track do to its edits. Each answers whether
	// the edits changed; the track that owns the map tells the movie and the handler.

	/**
	 * The offset of the track (GetTrackOffset): the duration of the empty edit that the list starts with,
	 * 0 when it does not.
	 */
	QuickTime::TimeValue offset() const;

	/**
	 * Move the start of the track (SetTrackOffset): the empty edit at the front is made as long as the offset,
	 * or taken away for an offset of 0; a track that has no such edit gets one.
	 *
	 * @param alwaysWork  Whether a call that sets the offset that the track has goes on (the releases before
	 *                    4.1.2 do).
	 */
	bool setOffset(QuickTime::TimeValue offset, bool alwaysWork);

	/**
	 * Take a stretch of the track out (DeleteTrackSegment): the edits after it move up and the track is that
	 * much shorter.
	 */
	bool deleteSegment(QuickTime::TimeValue start, QuickTime::TimeValue duration);

	/**
	 * Make a stretch of the track last another time (ScaleTrackSegment): the rate of the edits in it is scaled.
	 */
	bool scaleSegment(QuickTime::TimeValue start, QuickTime::TimeValue oldDuration, QuickTime::TimeValue newDuration);

	/**
	 * Put a stretch of media into the track at a time (InsertMediaIntoTrack): the edits from the time on move
	 * later by its length, and a time past the end of the track gets an empty edit up to it.
	 *
	 * @param trackStart  Where in the track, movie scale.
	 * @param mediaTime   Where in the media the stretch starts.
	 * @param duration    How long it is in the track.
	 * @param rate        The rate at which the media plays, 16.16.
	 */
	bool insertMedia(QuickTime::TimeValue trackStart, QuickTime::TimeValue mediaTime, QuickTime::TimeValue duration, QuickTime::Fixed rate);

private:
	void refreshStarts();

	/**
	 * Cut the edit that a time is in at the time (TrackEdit_SplitEditAtMovieTime): a time past the end of the
	 * track gets an empty edit up to it first.
	 *
	 * @return the edit that starts at the time, counted from 1
	 */
	int splitAt(QuickTime::TimeValue movieTime);

	/** Drop the edits of no length, join the neighbours that are one run of media, and drop an empty edit at the end. */
	void compact();

	QuickTime::TimeScale _movieScale;
	QuickTime::TimeScale _mediaScale;
	QuickTime::TimeValue _mediaDuration;
	QuickTime::TimeValue _duration;
	Common::Array<Edit> _edits;
};

} // End of namespace QuickTimeModern

#endif
