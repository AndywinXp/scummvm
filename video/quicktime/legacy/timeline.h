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

#ifndef VIDEO_QUICKTIME_LEGACY_TIMELINE_H
#define VIDEO_QUICKTIME_LEGACY_TIMELINE_H

#include "video/quicktime/common/timemap.h"
#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

using QuickTime::TimeValue;

/**
 * The frame calls of the legacy toolbox over the FrameSchedule of a visual
 * track.
 *
 * The searches of the schedule are in common/timemap.h; the validation and the
 * counting that the toolbox put around them are here. Records are the 0-based
 * indexes of the schedule, and a frame is a record that is neither hidden nor
 * the closing one. The three legacy releases answer alike.
 */

/**
 * Return the number of the frame that is current at @p time: the frames shown
 * up to and including the current record, so 1 for the first frame.
 *
 * A schedule that was not built answers 0.
 */
int32 framesBefore(const QuickTime::FrameSchedule &schedule, TimeValue time);

/**
 * Return the number of frames that start inside [time, time + duration).
 *
 * A @p time of -1 counts every frame of the track. A range that ends before the
 * end of the movie loses its last instant, the end being exclusive, and an
 * empty range counts nothing.
 *
 * @param movieDuration  The duration of the movie, the limit of the range.
 * @param error          Set to kInvalidTime or kInvalidDuration for a range
 *                       that is outside the movie, and to 0 otherwise.
 * @return The number of frames, or -1 for a range outside the movie.
 */
int32 framesInRange(const QuickTime::FrameSchedule &schedule, TimeValue time, TimeValue duration, TimeValue movieDuration, int32 &error);

} // End of namespace QuickTimeLegacy

#endif
