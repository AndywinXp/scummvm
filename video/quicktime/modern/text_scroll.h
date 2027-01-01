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

#ifndef VIDEO_QUICKTIME_MODERN_TEXT_SCROLL_H
#define VIDEO_QUICKTIME_MODERN_TEXT_SCROLL_H

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * What the position of scrolling text depends on.
 *
 * The scroll is a straight line between two positions that the sizes of the
 * text and of the box give, run over the time of the sample. The two
 * directions, the three modes (the text scrolls in, scrolls out, or both) and
 * the flags that reverse it or let the text before it scroll on decide which
 * two positions they are.
 */
struct TextScrollInput {
	uint32 displayFlags;                    // The display flags of the sample description: the scroll mode and the flags that go with it.
	bool sideways;                          // The text scrolls horizontally; otherwise it scrolls vertically.
	bool reverse;
	bool continuous;
	int16 justification;                    // Of the text, for the sideways scroll: 0 or -2 left, 1 centre, -1 right.
	QuickTime::TimeValue elapsed;           // The media time since the start of the sample.
	QuickTime::TimeValue sampleDuration;    // From the sample to the next one that starts a text.
	QuickTime::TimeValue delay;             // The time before the scroll starts ('dlay').
	int32 visibleExtent;                    // The height of the box for a vertical scroll, the width for a sideways one.
	int32 textExtent;                       // The height of all the lines for a vertical scroll, the width of the widest for a sideways one.

	TextScrollInput() : displayFlags(0), sideways(false), reverse(false), continuous(false), justification(0), elapsed(0), sampleDuration(0), delay(0),
			visibleExtent(0), textExtent(0) {}
};

/**
 * The offset of the text from the top (or the left) of the box at a time.
 *
 * A vertical scroll that scrolls in starts with the text just below the box
 * and ends with its last line at the bottom (or with its first at the top for
 * a short text); a text that scrolls out leaves through the top. A sideways
 * scroll does the same with the left and right edges. Reverse turns the
 * direction round and continuous lets the text stay where the next sample
 * finds it. The delay holds the text still before it moves, and the time that
 * remains after the delay is the one the scroll takes.
 *
 * @return the offset in pixels; it is 0 for a text that does not scroll
 */
int32 textScrollOffset(const TextScrollInput &input);

} // End of namespace QuickTimeModern

#endif
