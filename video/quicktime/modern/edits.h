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
	QuickTime::Fixed rate;           // 16.16: media time per movie time; 0 freezes the image.

	/** An empty edit shows nothing for its duration. */
	bool isEmpty() const { return mediaTime < 0; }
};

/**
 * The edit list of a track and the mapping of the movie time to the media
 * time through it (the Track functions of the toolbox: TrackTimeToMediaTime,
 * GetTrackEditRate, TrackEdit_GetEditInfo...).
 *
 * The arithmetic is the modern one: the time scale conversions of
 * convertTimeScale (timebase.h) and 64 bit products, not the legacy rounding
 * of common/timemap.h, which stays with the legacy engine. A track without an
 * edit list gets one edit that starts at media time 0 and lasts the shorter
 * of its media (in the movie scale) and the duration of its header.
 */
class EditMap {
public:
	EditMap();

	/**
	 * Make the map of a track.
	 *
	 * @param entries        The edits of the 'elst' atom.
	 * @param hasEditList    Whether the track has an 'elst' atom; one that is
	 *                       there and empty stays empty.
	 * @param headerDuration The duration of the track header, movie scale.
	 * @param mediaDuration  The duration of the media, media scale.
	 */
	void build(const Common::Array<QuickTime::EditEntry> &entries, bool hasEditList, QuickTime::TimeValue headerDuration, QuickTime::TimeScale movieScale,
		QuickTime::TimeScale mediaScale, QuickTime::TimeValue mediaDuration);

	uint count() const { return _edits.size(); }

	const Edit &edit(uint index) const { return _edits[index]; }

	/** The duration of the track: the sum of its edits, movie scale. */
	QuickTime::TimeValue duration() const { return _duration; }

	/**
	 * The edit that a movie time is in (TrackEdit_MovieTimeToEditIndex).
	 *
	 * @return its index counted from 0, or -1 for a time that is negative or
	 *         at or after the duration of the track
	 */
	int editIndexAt(QuickTime::TimeValue movieTime) const;

	/**
	 * Map a movie time to the media time, as TrackTimeToMediaTime does.
	 *
	 * The media time of the edit plus the time since the edit started,
	 * converted to the media scale and multiplied by the rate of the edit; a
	 * time that reaches the end of the media gives the last tick of it.
	 *
	 * @return the media time, or -1 for a time outside the track and for a time
	 *         in an empty edit
	 */
	QuickTime::TimeValue mediaTimeAt(QuickTime::TimeValue movieTime) const;

	/** The rate of the edit that a time is in (GetTrackEditRate); 0 outside. */
	QuickTime::Fixed rateAt(QuickTime::TimeValue movieTime) const;

	/**
	 * Convert a stretch of movie time to media time at a rate
	 * (ConvertTrackDurationToMediaDurationWithRate): scaled to the media scale
	 * and multiplied by the rate unless it is 0 or 1.0.
	 */
	QuickTime::TimeValue movieToMediaDuration(QuickTime::TimeValue movieDelta, QuickTime::Fixed rate) const;

	/**
	 * Convert a stretch of media time to movie time at a rate
	 * (ConvertMediaDeltaToMovieScaleWithRate).
	 */
	QuickTime::TimeValue mediaToMovieDuration(QuickTime::TimeValue mediaDelta, QuickTime::Fixed rate) const;

	/**
	 * The next movie time at which the track starts or stops showing media
	 * (an edit of the other kind starts), the time the movie evaluates its
	 * tracks again.
	 *
	 * @param movieTime  Where to start.
	 * @param forward    The direction of play.
	 * @return the movie time, or -1 when the track does not change again
	 */
	QuickTime::TimeValue nextActivityChange(QuickTime::TimeValue movieTime, bool forward) const;

	/**
	 * The movie time of the media time at the first edit that shows it
	 * (the inverse of mediaTimeAt, for the interesting times of a media).
	 *
	 * @param from       The movie time to start looking from.
	 * @param forward    The direction of play.
	 * @return the movie time, or -1 when no edit shows that media time
	 */
	QuickTime::TimeValue movieTimeOfMediaTime(QuickTime::TimeValue mediaTime, QuickTime::TimeValue from, bool forward) const;

private:
	QuickTime::TimeScale _movieScale;
	QuickTime::TimeScale _mediaScale;
	QuickTime::TimeValue _mediaDuration;
	QuickTime::TimeValue _duration;
	Common::Array<Edit> _edits;
};

} // End of namespace QuickTimeModern

#endif
