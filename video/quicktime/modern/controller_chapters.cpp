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

#include "video/quicktime/modern/controller.h"

#include "common/endian.h"
#include "common/str.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/samples.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

// The chapters of a movie. A track that refers to a text track as its chapters gives the movie one chapter for
// each sample of the text, at the time the sample starts; from 4.1.2 a track that has a chapter name in its user data
// is a chapter too, at the time the track starts. The controller keeps the times and reads the names when they are
// asked for.

namespace {

const OSType kChapterReference = MKTAG('c', 'h', 'a', 'p');
const OSType kChapterUserData = MKTAG((char)0xA9, 'c', 'h', 'p');
const OSType kChapterModeUserData = MKTAG('c', 'h', 'm', 'd');

// The text of a sample that has no length in front of it
const OSType kPlainTextFormat = MKTAG('t', 'e', 'X', 't');

// The search for the next sample of the chapter track looks at the whole movie, whatever its active segment is
const uint32 kNextSample = kNextTimeMediaSample | kNextTimeIgnoreActiveSegment;
const uint32 kNextSampleEdgeOk = kNextSample | kNextTimeEdgeOK;
const Fixed kForwardRate = 0x10000;

// The text of an item of the user data of a track: a length and a language come before it
bool userDataText(const UserDataItem &item, byte *pascal) {
	if (item.data.size() < 4)
		return false;

	const uint length = MIN<uint>((uint16)READ_BE_UINT16(item.data.data()), item.data.size() - 4);
	pascal[0] = (byte)length;
	memcpy(pascal + 1, item.data.data() + 4, MIN<uint>(length, 255));
	return true;
}

const UserDataItem *chapterItemOf(const TrackInfo &info) {
	for (uint i = 0; i < info.userData.size(); i++) {
		if (info.userData[i].type == kChapterUserData)
			return &info.userData[i];
	}

	return nullptr;
}

TimeValue trackOffset(const ModernTrack &track) {
	const EditMap &edits = track.edits();
	if (edits.count() && edits.edit(0).isGap())
		return edits.edit(0).duration;

	return 0;
}

// A Pascal string as the C string of its bytes up to the first zero
Common::String cStringOf(const byte *pascal) {
	char text[256];
	memcpy(text, pascal + 1, pascal[0]);
	text[pascal[0]] = 0;
	return Common::String(text);
}

// The names of the chapters are compared as the release compares them: 3.0 wants the same length and compares the letters
// without regard to their case up to a zero byte, 4.1.2 compares the letters of the shorter name without regard to case and
// then the lengths, and 5.02 compares the bytes up to a zero byte with the case.
bool sameName(Version version, const byte *wanted, const byte *candidate) {
	if (version >= kVersion5_02)
		return cStringOf(wanted) == cStringOf(candidate);

	if (version >= kVersion4_12) {
		const uint8 wantedLength = wanted[0];
		const uint8 candidateLength = candidate[0];
		const uint8 compared = candidateLength >= wantedLength ? wantedLength : candidateLength;

		const int order = scumm_strnicmp((const char *)(wanted + 1), (const char *)(candidate + 1), compared);
		if (order != 0)
			return false;

		return candidateLength == wantedLength;
	}

	if (wanted[0] != candidate[0])
		return false;

	for (uint i = 1; i <= wanted[0]; i++) {
		if (!wanted[i] || !candidate[i])
			return true;

		if (toupper(wanted[i]) != toupper(candidate[i]))
			return false;
	}

	return true;
}

} // End of anonymous namespace

ControllerTime StandardController::chapterStartTime(int index) const {
	if (index < 1 || index > (int)_chapters.size())
		return ControllerTime(0, _movie->timeScale());

	return ControllerTime(_chapters[index - 1].movieTime, _movie->timeScale());
}

// The text of a sample of the chapter track: the whole sample for the old text, else what the length at its start says, at most 255
// bytes
bool StandardController::readChapterSample(TimeValue mediaTime, byte *pascal) const {
	pascal[0] = 0;
	if (!_chapterTrack)
		return false;

	SampleSource *samples = _chapterTrack->media().samples();
	uint32 sample = 0;
	if (!samples || !samples->sampleAtTime(mediaTime, sample))
		return false;

	const SampleDescription *entry = samples->description(sample);
	Common::Array<byte> bytes;
	if (!entry || samples->read(sample, bytes) != kNoErr)
		return false;

	if (entry->format == kPlainTextFormat) {
		pascal[0] = (byte)bytes.size();
		memcpy(pascal + 1, bytes.data(), MIN<uint>(pascal[0], bytes.size()));
		return true;
	}

	// The length is compared as a signed number, so that a length above 32767 counts as negative and is cut to its low byte
	const uint16 length = bytes.size() >= 2 ? READ_BE_UINT16(bytes.data()) : 0;
	pascal[0] = (int16)length <= 255 ? (byte)length : 255;
	if (bytes.size() > 2)
		memcpy(pascal + 1, bytes.data() + 2, MIN<uint>(pascal[0], bytes.size() - 2));

	return true;
}

// The name of a chapter, a Pascal string; 0 for a name that was read, else an error
int StandardController::chapterName(int index, byte *pascal) const {
	pascal[0] = 0;
	if (_chapterCount < index || index < 1 || (uint)index > _chapters.size())
		return kParamErr;

	const ChapterEntry &entry = _chapters[index - 1];
	if (_version >= kVersion4_12 && entry.mediaTime == -1) {
		// The chapter is the name in the user data of a track
		const ModernTrack *track = _movie->trackById(entry.trackId);
		const UserDataItem *item = track ? chapterItemOf(track->trackInfo()) : nullptr;
		if (!item || !userDataText(*item, pascal))
			return kInvalidMedia;

		return 0;
	}

	return readChapterSample(entry.mediaTime, pascal) ? 0 : kInvalidMedia;
}

// The number of the first chapter that has the name, from 1; 0 when none has it
int StandardController::findChapter(const byte *name) const {
	byte candidate[256];
	for (int index = 1; index <= _chapterCount; index++) {
		chapterName(index, candidate);
		if (sameName(_version, name, candidate))
			return index;
	}

	return 0;
}

void StandardController::rebuildChapters() {
	_chapters.clear();
	_chapterCount = 0;
	_chapterTrack = nullptr;

	if (!_movie)
		return;

	ModernMovie &movie = *_movie;
	_chapterModeSlider = false;
	if (_version >= kVersion4_12) {
		const UserDataItem *mode = nullptr;
		const MovieInfo &info = movie.info();
		for (uint i = 0; i < info.userData.size() && !mode; i++) {
			if (info.userData[i].type == kChapterModeUserData)
				mode = &info.userData[i];
		}

		_chapterModeSlider = mode && !mode->data.empty() && mode->data[0] == 1;
	}

	// The first enabled track that refers to a chapter track
	for (uint i = 0; i < movie.trackCount() && !_chapterTrack; i++) {
		const ModernTrack *track = movie.trackAt(i);
		if (!track->enabled())
			continue;

		const TrackReference *reference = track->trackInfo().reference(kChapterReference);
		if (reference && !reference->trackIds.empty())
			_chapterTrack = movie.trackById(reference->trackIds[0]);
	}

	if (_version >= kVersion4_12)
		rebuildChapters412();
	else
		rebuildChapters30();
}

// 3.0 counts the chapters as it finds them: a sample that cannot be read is counted and has no entry
void StandardController::rebuildChapters30() {
	if (!_chapterTrack)
		return;

	_movie->setActiveSegment(-1, 0);

	byte text[256];
	const TimeValue duration = _chapterTrack->duration();
	TimeValue movieTime = 0;
	do {
		if (duration <= movieTime)
			break;

		const TimeValue mediaTime = _chapterTrack->edits().mediaTimeAt(movieTime);
		if (mediaTime != -1) {
			_chapterCount++;
			if (readChapterSample(mediaTime, text)) {
				ChapterEntry entry;
				entry.movieTime = movieTime;
				entry.mediaTime = mediaTime;
				entry.trackId = 0;
				_chapters.push_back(entry);
			}
		}

		movieTime = _chapterTrack->nextInterestingTime(kNextSample, movieTime, kForwardRate);
	} while (movieTime != -1);
}

void StandardController::rebuildChapters412() {
	ModernMovie &movie = *_movie;
	byte text[256];

	const TimeValue duration = _chapterTrack ? _chapterTrack->duration() : 0;
	TimeValue movieTime = 0;
	if (movieTime < duration) {
		do {
			const TimeValue mediaTime = _chapterTrack->edits().mediaTimeAt(movieTime);
			if (mediaTime != -1 && readChapterSample(mediaTime, text)) {
				ChapterEntry entry;
				entry.movieTime = movieTime;
				entry.mediaTime = mediaTime;
				entry.trackId = 0;
				_chapters.push_back(entry);
				_chapterCount++;
			}

			// The next sample; a time that is the same one asks again from the tick after it
			const TimeValue found = _chapterTrack->nextInterestingTime(kNextSample, movieTime, kForwardRate);
			if (found == movieTime)
				movieTime = _chapterTrack->nextInterestingTime(kNextSampleEdgeOk, movieTime + 1, kForwardRate);
			else
				movieTime = found;
		} while (movieTime != -1 && movieTime < duration);
	}

	// A track that has a chapter name in its user data is a chapter at the time the track starts
	for (uint i = 0; i < movie.trackCount(); i++) {
		const ModernTrack *track = movie.trackAt(i);
		const UserDataItem *item = chapterItemOf(track->trackInfo());
		if (!item || !userDataText(*item, text))
			continue;

		ChapterEntry entry;
		entry.movieTime = trackOffset(*track);
		entry.mediaTime = -1;
		entry.trackId = track->id();
		_chapters.push_back(entry);
		_chapterCount++;
	}

	// The chapters are put in the order of their times, all but the first one (which is where the tracks that came first in the
	// file left it)
	for (uint first = 1; first < _chapters.size(); first++) {
		for (uint second = first + 1; second < _chapters.size(); second++) {
			if (_chapters[first].movieTime > _chapters[second].movieTime)
				SWAP(_chapters[first], _chapters[second]);
		}
	}
}

// The chapter that the movie is in: the last one that started, counted from 1; the count when the movie is past them all and 0 when there
// are none
int StandardController::currentChapter() const {
	const TimeValue now = _movie->getCurrentTime();

	if (_version >= kVersion4_12) {
		const int count = _chapterCount;
		if (count - 1 <= 0)
			return count;

		for (int chapter = 0; chapter < count - 1 && chapter + 1 < (int)_chapters.size(); chapter++) {
			if (_chapters[chapter].movieTime <= now && now < _chapters[chapter + 1].movieTime)
				return chapter + 1;
		}

		return count;
	}

	// 3.0 walks the samples of the chapter track: the chapter is the one whose sample covers the time
	if (!_chapterTrack)
		return 1;

	int index = 1;
	TimeValue previous = 0;
	const TimeValue duration = _chapterTrack->duration();
	for (;;) {
		TimeValue next = _chapterTrack->nextInterestingTime(kNextSample, previous, kForwardRate);
		if (next == -1)
			break;

		if (duration == next)
			next++;

		if (now >= previous && now < next)
			break;

		index++;
		previous = next;
	}

	return index;
}

// The range of the time slider: the preview of a movie that previews, else the chapter that the movie is in, when the movie says that
// the slider stands for a chapter, else the whole movie
void StandardController::sliderRange(TimeValue &start, TimeValue &duration) const {
	start = 0;
	duration = _movie->duration();

	if (_previewStart >= 0) {
		start = _previewStart;
		duration = _previewEnd - _previewStart;
		return;
	}

	if (!_chapterModeSlider || !_chapterCount)
		return;

	const int chapter = currentChapter();
	if (!chapter)
		return;

	const TimeValue first = chapterStartTime(chapter).value;
	const TimeValue end = chapter >= _chapterCount ? _movie->duration() : chapterStartTime(chapter + 1).value;
	start = first;
	duration = end - first;
}

// Where the movie goes to when a key asks for the next time that the movie has a reason to stop at: the next chapter, or the end of
// the movie, and the way back the chapter that is started, or the one before it when the movie is at the start of the one it is in, or
// the start of the movie. The selection of a movie that may be edited comes into it too, which this controller has no way to say.
TimeValue StandardController::nextBoundary(int direction) const {
	const TimeValue now = _movie->getCurrentTime();

	if (_version < kVersion4_12)
		return direction > 0 ? _movie->duration() : 0;

	int chapter = 0;
	if (_chapterModeSlider && _chapterCount)
		chapter = currentChapter();

	if (direction > 0) {
		if (chapter && chapter < _chapterCount)
			return _chapters[chapter].movieTime;

		return _movie->duration();
	}

	if (chapter < 2)
		return 0;

	TimeValue boundary = _chapters[chapter - 1].movieTime;
	if (boundary == now)
		boundary = _chapters[chapter - 2].movieTime;

	return boundary;
}

} // End of namespace QuickTimeModern
