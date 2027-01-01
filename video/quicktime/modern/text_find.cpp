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

#include "video/quicktime/modern/text.h"

#include "common/endian.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

// The search for a text in the samples of a track.

namespace {

// The flags of a search
const int32 kSearchStartTimeFirst = 1;    // The sample at the start time is looked at first (4.1.2 and later).
const int32 kSearchCaseSensitive = 2;
const int32 kSearchBackwards = 4;
const int32 kSearchWrap = 8;
const int32 kSearchFromOffset = 0x10;     // The search in the first sample starts at the offset that the caller gives.

// The offset that a search backwards from the end of a sample starts at
const int32 kOffsetToTheEnd = 0x7FFF;

byte lowercase(byte character) {
	return character >= 'A' && character <= 'Z' ? (byte)(character + ('a' - 'A')) : character;
}

// The place of a text in a run of bytes at or after an offset, -1 for none
int32 find(const Common::Array<byte> &bytes, int32 offset, const Common::Array<byte> &pattern) {
	const int32 size = (int32)bytes.size();
	const int32 length = (int32)pattern.size();
	if (offset < 0 || offset + length > size)
		return -1;

	for (int32 start = offset; start + length <= size; start++) {
		int32 i = 0;
		while (i < length && bytes[start + i] == pattern[i])
			i++;

		if (i == length)
			return start;
	}

	return -1;
}

// The time at which the track starts to show media: the length of the empty edit that starts it
TimeValue trackOffset(const ModernTrack &track) {
	const EditMap &edits = track.edits();
	return edits.count() && edits.edit(0).isGap() ? edits.edit(0).duration : 0;
}

} // End of anonymous namespace

ComponentResult TextMediaHandler::findText(const Common::Array<byte> &text, int32 flags, TimeValue startTime, TimeValue &foundTime, int32 &foundOffset) {
	const Version version = host().version();
	ModernTrack &track = static_cast<ModernTrack &>(host());
	const bool backwards = (flags & kSearchBackwards) != 0;

	int32 initialOffset = 0;
	foundTime = -1;
	if (flags & kSearchFromOffset)
		initialOffset = foundOffset;

	foundOffset = -1;
	if (!track.duration())
		return kNoErr;

	// Unless the case counts, both the text and the samples are read in lower case
	Common::Array<byte> pattern = text;
	if (!(flags & kSearchCaseSensitive)) {
		for (uint i = 0; i < pattern.size(); i++)
			pattern[i] = lowercase(pattern[i]);
	}

	const int32 searchSize = (int32)pattern.size();
	const Fixed rate = backwards ? -0x10000 : 0x10000;
	uint32 interestingFlags = kNextTimeSyncSample | ((flags & (kSearchStartTimeFirst | kSearchFromOffset)) ? kNextTimeEdgeOK : 0);

	// The search starts at the sample that starts at or before the time, and in front of or past the track it starts at an end
	TimeValue cursorTime = trackOffset(track);
	if (startTime >= cursorTime) {
		cursorTime = track.duration();
		if (startTime <= cursorTime) {
			cursorTime = track.nextInterestingTime(kNextTimeSyncSample | kNextTimeEdgeOK, startTime, -0x10000);
		} else {
			if ((flags & kSearchFromOffset) && backwards)
				initialOffset = kOffsetToTheEnd;

			interestingFlags |= kNextTimeEdgeOK;
		}
	} else {
		interestingFlags |= kNextTimeEdgeOK;
	}

	bool found = false;
	bool firstIteration = true;
	bool firstSample = true;
	int32 matchOffset = -1;
	TimeValue firstTime = -1;
	for (;;) {
		bool useStartTime = false;
		if (version >= kVersion4_12 && firstIteration) {
			firstIteration = false;
			useStartTime = (flags & kSearchStartTimeFirst) != 0;
		}

		TimeValue movieTime = useStartTime ? cursorTime : track.nextInterestingTime(interestingFlags, cursorTime, rate);

		// The end of the track is a time that the search of the track can answer, at which no sample starts: there is nothing more
		uint32 sample = 0;
		Common::Array<byte> bytes;
		if (movieTime >= 0) {
			if (!host().samples().sampleAtTime(track.edits().mediaTimeAt(movieTime), sample))
				movieTime = -1;
			else if (host().samples().read(sample, bytes) != kNoErr)
				return kInvalidMedia;
		}

		bool report = false;
		if (movieTime >= 0) {
			const SampleDescription *description = host().samples().description(sample);
			const OSType format = description ? description->format : 0;

			// The text of a sample that starts with its length, or all of a sample that does not
			int16 textLength;
			int32 textOffset;
			int32 searchOffset;
			if (format == MKTAG('t', 'e', 'x', 't')) {
				textLength = bytes.size() >= 2 ? (int16)READ_BE_UINT16(bytes.data()) : 0;
				textOffset = 2;
				searchOffset = 2;
			} else if (format == MKTAG('t', 'e', 'X', 't')) {
				textLength = (int16)bytes.size();
				textOffset = 0;
				searchOffset = 0;
			} else {
				break;
			}

			if ((flags & kSearchFromOffset) && backwards && firstSample) {
				// The first sample of a search backwards from an offset is looked at up to the offset
				firstSample = false;
				if (initialOffset >= 0 && textLength >= initialOffset)
					textLength = (int16)initialOffset;
			} else {
				searchOffset = initialOffset + searchOffset;
			}

			if (searchSize <= textLength) {
				// What is searched is the text, without the atoms that come after it
				bytes.resize(textOffset + textLength);
				if (!(flags & kSearchCaseSensitive)) {
					for (int32 i = 0; i < textLength; i++)
						bytes[textOffset + i] = lowercase(bytes[textOffset + i]);
				}

				const int32 handleSize = version >= kVersion4_12 ? (int32)bytes.size() : 0;
				if (version >= kVersion4_12 && searchSize + searchOffset > handleSize) {
					found = false;
				} else {
					int32 match = find(bytes, searchOffset, pattern);
					matchOffset = match - textOffset;
					found = matchOffset >= 0;

					// Backwards, the last place of the text in the sample is the one that counts
					if (matchOffset >= 0 && backwards) {
						int32 lastMatch;
						do {
							lastMatch = matchOffset;
							match = find(bytes, searchOffset + searchSize + matchOffset, pattern);
							matchOffset = match - textOffset;
						} while (matchOffset >= 0 && (version < kVersion5_02 || searchOffset + searchSize + matchOffset <= handleSize));

						found = true;
						matchOffset = lastMatch;
					}
				}

				initialOffset = 0;
				if (movieTime == cursorTime && !(interestingFlags & kNextTimeEdgeOK))
					report = true;
			}

			if (!report) {
				cursorTime = movieTime;
				if (firstTime == movieTime) {
					report = true;
				} else {
					if (firstTime < 0)
						firstTime = movieTime;

					interestingFlags &= ~(uint32)kNextTimeEdgeOK;
				}
			}
		} else if (!(flags & kSearchWrap)) {
			report = true;
		} else {
			// Around the end: the search goes on from the other end of the track
			cursorTime = rate <= 0 ? track.duration() - 1 : 0;
			interestingFlags |= kNextTimeEdgeOK;
		}

		if (found)
			report = true;

		if (report) {
			if (found) {
				foundTime = cursorTime;
				foundOffset = matchOffset;
			}

			break;
		}
	}

	return kNoErr;
}

} // End of namespace QuickTimeModern
