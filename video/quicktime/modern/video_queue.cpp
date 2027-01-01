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

#include "video/quicktime/modern/video.h"

#include "common/util.h"

#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const Fixed kFixedOne = 0x10000;

// The first argument over the second as a 16.16 number, cut toward zero
int32 fixedQuotient(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return numerator < 0 ? INT32_MIN : INT32_MAX;

	return (int32)(((int64)numerator << 16) / denominator);
}

// A stretch of media time in movie time, through the rate of the edit that it is in (given as the
// movie time of a media time unit)
TimeValue mediaToMovie(int64 mediaDelta, TimeScale mediaScale, TimeScale movieScale, Fixed movieRate) {
	int64 duration = convertTimeScale(mediaDelta, mediaScale, movieScale);
	if (movieRate != kFixedOne)
		duration = mulDivTimeValue(duration, movieRate);

	return (TimeValue)duration;
}

} // End of anonymous namespace

// The entries of the queue

VideoMediaHandler::QueueEntry *VideoMediaHandler::entryOf(int32 id) {
	if (_queue.empty() || id < _queue[0].id || id >= _queue[0].id + (int32)_queue.size())
		return nullptr;

	return &_queue[id - _queue[0].id];
}

int32 VideoMediaHandler::firstEntry() const {
	return _queue.empty() ? -1 : _queue[0].id;
}

int32 VideoMediaHandler::lastEntry() const {
	return _queue.empty() ? -1 : _queue[_queue.size() - 1].id;
}

int32 VideoMediaHandler::nextOf(int32 id) const {
	if (id < 0 || _queue.empty() || id < _queue[0].id)
		return -1;

	const int32 next = id + 1;
	return next < _queue[0].id + (int32)_queue.size() ? next : -1;
}

int32 VideoMediaHandler::previousOf(int32 id) const {
	if (id < 0 || _queue.empty() || id > _queue[0].id + (int32)_queue.size() - 1)
		return -1;

	return id - 1 >= _queue[0].id ? id - 1 : -1;
}

void VideoMediaHandler::flushQueue() {
	_primedTime = -1;
	_queuedTime = -1;
	_queue.clear();
}

// The time of the movie jumped: the queue stays when an entry of it covers the new time, from the
// key frame that the sample there depends on up to the first gap; a queue that does not is dropped
void VideoMediaHandler::rebaseQueue() {
	_primedTime = -1;
	_queuedTime = -1;
	_stoppedAfterForward = false;
	_taskRate = 0;

	const TimeValue movieTime = host().timeBase().getTime(host().movieTimeScale());
	bool kept = false;
	if (host().movieToMediaTime(movieTime) != -1) {
		int32 current = -1;
		for (uint i = 0; i < _queue.size() && current < 0; i++) {
			if (_queue[i].displayTime <= movieTime && _queue[i].displayTime + _queue[i].duration > movieTime)
				current = (int32)i;
		}

		if (current >= 0) {
			kept = true;
			int32 key = current;
			while (key >= 0 && !_queue[key].sync)
				key--;

			bool flush = key < 0;
			if (!flush) {
				// What is before the key frame is not needed, and what follows a gap is not the
				// next picture of the ones before it
				for (int32 i = 0; i < key; i++)
					_queue.remove_at(0);

				current -= key;
				for (uint i = current + 1; i < _queue.size(); i++) {
					TimeValue step = _queue[i - 1].duration;
					if (_version >= kVersion5_02 && rate() < 0)
						step = -step;

					if (step + _queue[i - 1].displayTime != _queue[i].displayTime) {
						_queue.resize(i);
						break;
					}
				}

				// Where the queue reaches now, and every entry waits to be decoded again
				int32 lastSample = 0;
				for (uint i = 0; i < _queue.size(); i++) {
					QueueEntry &entry = _queue[i];
					if (_version >= kVersion5_02) {
						lastSample = 0;
						if (rate() < 0) {
							if (entry.displayTime < _queuedTime || _queuedTime == -1) {
								_queuedTime = entry.displayTime;
								lastSample = entry.sample;
							}
						} else if (entry.displayTime + entry.duration > _queuedTime) {
							_queuedTime = entry.displayTime + entry.duration;
						}
					} else if (rate() < 0) {
						if (_queuedTime > entry.displayTime)
							_queuedTime = entry.displayTime;
					} else if (_queuedTime < entry.displayTime + entry.duration) {
						_queuedTime = entry.displayTime + entry.duration;
					}

					entry.completed = false;
					entry.submitted = false;
				}

				TimeValue start, duration;
				if (lastSample && sampleTime(lastSample, start, duration))
					_queuedMediaTime = start - 1;

				_nextId = _queue[_queue.size() - 1].id + 1;
			}

			if (flush)
				flushQueue();
		}
	}

	if (!kept)
		flushQueue();
}

// The entries before an entry leave the queue; every entry when it is not there
void VideoMediaHandler::flushQueueUntil(int32 id) {
	while (!_queue.empty() && _queue[0].id != id)
		_queue.remove_at(0);
}

// The queue holds the samples of a second and a half of the movie, one and a half times: at least
// 30 entries and at most 100
void VideoMediaHandler::sizeQueue() {
	const SampleSource &samples = host().samples();
	int32 entries = 0;

	const int32 count = (int32)samples.sampleCount();
	if (count) {
		const int32 averageDuration = (int32)(((int64)samples.media().duration << 16) / count);
		const int32 queueDuration = (TimeValue)convertTimeScale(1500, 1000, samples.timeScale());
		const int32 frames = averageDuration ? (int32)(((int64)queueDuration << 16) / averageDuration) : 0;
		entries = (frames >> 1) + frames;
	}

	_poolSize = entries >= 30 ? MIN<int32>(entries, 100) : 30;
}

// An entry for another sample: when the queue is full, the first sample that was decoded leaves it
// with all that is before it
bool VideoMediaHandler::makeRoomForEntry() {
	if ((int32)_queue.size() < _poolSize)
		return true;

	for (uint i = 0; i < _queue.size(); i++) {
		if (_queue[i].completed) {
			for (uint j = 0; j <= i; j++)
				_queue.remove_at(0);

			return true;
		}
	}

	return false;
}

// What was drawn is not valid any more: the next task draws the sample again
void VideoMediaHandler::markQueueDirty() {
	_drawnSample = 0;
	_queueNeedsReset = false;
}

// The edits and the sample table

bool VideoMediaHandler::editInfo(int32 index, EditSpan &span) const {
	const EditMap &edits = host().edits();
	if (index < 1 || (uint)index > edits.count())
		return false;

	const Edit &edit = edits.edit((uint)index - 1);
	span.index = index;
	span.start = edit.movieStart;
	span.end = edit.movieStart + edit.duration;
	span.mediaTime = edit.mediaTime;
	span.rate = edit.rate ? edit.rate : kFixedOne;
	return true;
}

// The edit that a movie time is in, counted from 1; the end of the active segment is in the last
// edit before it
int32 VideoMediaHandler::editIndexAt(TimeValue movieTime) const {
	int index = host().edits().editIndexAt(movieTime);
	if (index < 0 && activeEnd() == movieTime)
		index = host().edits().editIndexAt(movieTime - 1);

	return index + 1;
}

void VideoMediaHandler::cacheEdit(const EditSpan &span) {
	_edit = span;
}

// The movie time that a media time unit takes at the rate of an edit
Fixed VideoMediaHandler::invertRate(Fixed rate) {
	return rate != kFixedOne ? fixedQuotient(kFixedOne, rate) : kFixedOne;
}

int32 VideoMediaHandler::sampleNumberAt(TimeValue mediaTime) const {
	uint32 sample = 0;
	if (mediaTime < 0 || !host().samples().sampleAtTime(mediaTime, sample))
		return 0;

	return (int32)sample + 1;
}

bool VideoMediaHandler::sampleTime(int32 sample, TimeValue &start, TimeValue &duration) const {
	return sample >= 1 && host().samples().sampleTiming((uint32)sample - 1, start, duration);
}

// The key frames around a sample: the answer of an earlier call for the same interval is kept
bool VideoMediaHandler::resolveSampleWindow(int32 sample, int32 &rangeStart, int32 &rangeEnd, bool &exact) {
	bool cached;
	if (rate() < 0) {
		cached = _windowStart < sample && sample <= _windowEnd;
		if (cached)
			exact = sample == _windowEnd;
	} else {
		cached = sample >= _windowStart && _windowEnd > sample;
		if (cached)
			exact = sample == _windowStart;
	}

	if (cached) {
		rangeStart = _windowStart;
		rangeEnd = _windowEnd;
		return true;
	}

	return sample >= 1 && syncRange((uint32)sample, _forward, rangeStart, rangeEnd, exact);
}

// The movie time at which a sample starts in the edit that begins at a movie time and at a media
// time
TimeValue VideoMediaHandler::sampleStartInMovie(int32 sample, TimeValue baseTime, TimeValue offset, Fixed rate) const {
	TimeValue start = 0;
	TimeValue duration = 0;
	sampleTime(sample, start, duration);

	int64 delta = convertTimeScale((int64)start - baseTime, host().samples().timeScale(), host().movieTimeScale());
	if (_version >= kVersion4_12 && rate != kFixedOne)
		delta = mulDivTimeValue(delta, invertRate(rate));

	return delta < 0 ? offset : offset + (TimeValue)delta;
}

// The samples to queue when the first one is not a key frame: the ones from the key frame, unless
// the decoder or the queue holds the way up to it
int32 VideoMediaHandler::rewoundStart(bool force, TimeValue fetchTime, TimeValue editBaseMediaTime, TimeValue mediaStart, int32 tail, int32 requested) {
	int32 rangeStart = 0;
	int32 rangeEnd = 0;
	bool exact = false;
	syncRange((uint32)requested, true, rangeStart, rangeEnd, exact);
	if (rangeStart == requested || rangeEnd == requested)
		return requested;

	if (force) {
		if (!_queueNeedsReset && requested == _drawnSample) {
			rangeStart = _drawnSample + 1;
		} else if (_referenceSample && requested >= _referenceSample && _drawnSample >= rangeStart) {
			rangeStart = _referenceSample + 1;
		}
	} else if (_queue.empty()) {
		if (!_drawnSample || _queueNeedsReset) {
			if (_referenceSample && requested >= _referenceSample && rangeStart <= _drawnSample)
				rangeStart = _referenceSample + 1;
		} else if (requested >= _drawnSample && rangeStart <= _drawnSample) {
			rangeStart = _drawnSample + 1;
		}
	}

	TimeValue rewoundTime = 0;
	TimeValue duration = 0;
	if (!sampleTime(rangeStart, rewoundTime, duration))
		return 0;

	bool resume;
	if (editBaseMediaTime > rewoundTime) {
		resume = tail >= 0 && rangeStart <= entryOf(tail)->sample && requested > entryOf(tail)->sample;
	} else {
		const int64 lead = convertTimeScale((int64)(uint32)(mediaStart - rewoundTime), host().samples().timeScale(), host().movieTimeScale());
		resume = tail >= 0 && entryOf(tail)->displayTime >= fetchTime - (int32)lead;
	}

	return resume ? entryOf(tail)->sample + 1 : rangeStart;
}

// Put the samples that the time asks for, and the ones that follow within the lookahead, in the
// queue
void VideoMediaHandler::fetchAndQueue(TimeValue fetchTime, int32 lookahead, bool force) {
	SampleSource &samples = host().samples();
	const TimeScale mediaScale = samples.timeScale();
	const TimeScale movieScale = host().movieTimeScale();
	const int32 sampleCount = (int32)samples.sampleCount();
	const TimeValue segmentStart = activeStart();
	const TimeValue segmentEnd = activeEnd();

	// A queue that is full of samples that nobody decoded takes no more
	if (!makeRoomForEntry())
		return;

	TimeValue horizon = fetchTime + (_forward ? lookahead : -lookahead);
	if (horizon >= 0) {
		if (horizon > segmentEnd)
			horizon = segmentEnd;
	} else {
		horizon = 0;
	}

	TimeValue resumeMediaTime = -1;
	if (_queuedTime >= 0 && (_forward ? _queuedTime >= fetchTime : _queuedTime <= fetchTime)) {
		fetchTime = _queuedTime;
		resumeMediaTime = _queuedMediaTime;
	}

	EditSpan edit;
	if (_edit.index > 0 && _edit.start <= fetchTime && _edit.end > fetchTime)
		edit = _edit;

	if (edit.start == -1) {
		_queuedMediaTime = -1;
		resumeMediaTime = -1;
		const int32 index = segmentEnd < fetchTime ? 0 : editIndexAt(fetchTime);
		if (!index)
			return;

		if (index == _edit.index) {
			edit = _edit;
		} else {
			if (!editInfo(index, edit))
				return;

			cacheEdit(edit);
		}
	}

	if ((force ? _prerollRate < 0 : rate() < 0) && edit.start == fetchTime) {
		// 5.02 steps back only when the queue holds the sample that starts the edit
		bool queued = _version < kVersion5_02;
		for (uint i = 0; i < _queue.size() && !queued; i++)
			queued = _queue[i].displayTime == edit.start;

		if (queued) {
			if (_version >= kVersion5_02 && edit.index == 1)
				return;

			_queuedMediaTime = -1;
			resumeMediaTime = -1;
			if (fetchTime > 0)
				--fetchTime;

			const int32 index = editIndexAt(fetchTime);
			if (!index || !editInfo(index, edit))
				return;

			cacheEdit(edit);
		}
	}

	// A forward queue starts at the start of the sample that the time is in
	if (resumeMediaTime == -1 && _forward && segmentEnd != fetchTime) {
		// The search stays in the active segment, and the start of the segment is an edge that it
		// can end at
		const uint32 searchFlags = kNextTimeMediaSample | kNextTimeEdgeOK;
		TimeValue interesting = findNextInterestingMovieTime(host().edits(), *this, searchFlags, fetchTime, -kFixedOne, fetchTime);
		if (interesting != -1 && segmentStart >= 0 && interesting < segmentStart && fetchTime >= segmentStart)
			interesting = segmentStart;

		if (interesting != -1) {
			fetchTime = interesting;
			if (edit.start > interesting)
				fetchTime = edit.start;
		}
	}

	TimeValue backwardSlack = 0;
	if (!_forward) {
		const TimeValue interesting = findNextInterestingMovieTime(host().edits(), *this, kNextTimeMediaSample, fetchTime, kFixedOne, fetchTime);
		if (interesting != -1)
			backwardSlack = interesting - fetchTime;
	}

	Fixed movieRate = invertRate(edit.rate);
	TimeValue passEnd = horizon;
	bool nextEdit = false;
	for (;;) {
		if (nextEdit) {
			fetchTime = horizon;
			if (_queuedTime != -1)
				fetchTime = _queuedTime;

			if (horizon != passEnd) {
				const int32 index = edit.index + (_forward ? 1 : -1);
				if (!editInfo(index, edit))
					return;

				if (_version >= kVersion5_02) {
					// the queue is looked up again at the time that the pass left, which a forward
					// play does not let go back into the edit before
					_queuedMediaTime = -1;
					if (fetchTime) {
						if (!_forward)
							--fetchTime;
						else if (fetchTime < _edit.end)
							fetchTime = _edit.end;
					}
				} else {
					resumeMediaTime = edit.mediaTime;
					if (!_forward && fetchTime)
						--fetchTime;
				}

				cacheEdit(edit);
				movieRate = invertRate(edit.rate);
			}
		}

		if (_forward ? horizon <= fetchTime : fetchTime + backwardSlack <= horizon)
			return;

		if (_version >= kVersion5_02)
			backwardSlack = 0;

		const TimeValue editStart = edit.start;
		TimeValue editEnd = edit.end;
		TimeValue clampedStart = edit.start;
		passEnd = horizon;
		if (_forward) {
			if (editEnd > segmentEnd)
				editEnd = segmentEnd;

			if (horizon > editEnd)
				passEnd = editEnd;
		} else {
			if (clampedStart < segmentStart)
				clampedStart = segmentStart;

			if (horizon < clampedStart)
				passEnd = clampedStart;
		}

		TimeValue mediaStart;
		if (resumeMediaTime == -1) {
			mediaStart = host().movieToMediaTime(segmentEnd > fetchTime ? fetchTime : fetchTime - 1);
		} else {
			mediaStart = resumeMediaTime;
			resumeMediaTime = -1;
		}

		if (mediaStart == -1) {
			_queuedTime = _forward ? editEnd : clampedStart;
			nextEdit = true;
			continue;
		}

		EditSpan base;
		if (!editInfo(editIndexAt(clampedStart), base))
			return;

		const TimeValue editBaseMediaTime = base.mediaTime;
		const int32 editFirstSample = sampleNumberAt(editBaseMediaTime);
		int32 startSample = sampleNumberAt(mediaStart);
		if (!startSample)
			return;

		if (_forward) {
			const int32 tail = lastEntry();
			if (tail < 0 || startSample - entryOf(tail)->sample != 1) {
				startSample = rewoundStart(force, fetchTime, editBaseMediaTime, mediaStart, tail, startSample);
				if (!startSample)
					return;
			}
		}

		const int32 lastSample = sampleNumberAt(host().movieToMediaTime(passEnd - (_forward ? 1 : 0)));
		if (!lastSample)
			return;

		if (_version >= kVersion5_02) {
			// the queue of 5.02 works backward as well: nothing is left to queue when the first
			// sample is past the last in the direction of play
			if (_forward ? startSample > lastSample : startSample < lastSample) {
				if (!_forward) {
					if (passEnd == clampedStart) {
						_queuedMediaTime = -1;
						_queuedTime = clampedStart - 1;
					}
				} else if (passEnd == editEnd) {
					_queuedMediaTime = -1;
					_queuedTime = editEnd;
				}

				return;
			}
		} else if (lastSample < startSample) {
			if (passEnd == editEnd) {
				_queuedMediaTime = -1;
				_queuedTime = editEnd;
			}

			return;
		}

		int32 sampleIndex = startSample;
		TimeValue sampleMediaTime = 0;
		TimeValue sampleDuration = 0;
		TimeValue displayTime = 0;
		bool reachedMediaEnd = false;
		bool full = false;
		for (;;) {
			if (!sampleTime(sampleIndex, sampleMediaTime, sampleDuration)) {
				// A sample number inside the media that has no times is an error; one past either
				// end is the end of the media
				if (_forward ? sampleCount >= sampleIndex : sampleIndex >= 1)
					return;

				_queuedTime = _forward ? editEnd : clampedStart;
				if (_version >= kVersion5_02 && !_forward) {
					backwardSlack = 0;
					if (clampedStart > 0)
						_queuedTime = clampedStart - 1;
				}

				reachedMediaEnd = true;
				break;
			}

			int64 sinceEditStart = (int64)sampleMediaTime - editBaseMediaTime;
			if (sinceEditStart < 0)
				sinceEditStart = 0;

			displayTime = editStart + mediaToMovie(sinceEditStart, mediaScale, movieScale, movieRate);
			TimeValue leadIn = 0;
			if (_forward && editBaseMediaTime > sampleMediaTime) {
				displayTime = editStart;
				leadIn = mediaToMovie((int64)editBaseMediaTime - sampleMediaTime, mediaScale, movieScale, movieRate);
			}

			const bool room = makeRoomForEntry();
			if (_forward ? sampleIndex > lastSample : sampleIndex < lastSample)
				break;

			if (!room) {
				full = true;
				break;
			}

			TimeValue queuedDuration = mediaToMovie(sampleDuration, mediaScale, movieScale, movieRate);
			if ((uint32)(displayTime + queuedDuration - leadIn) > (uint32)editEnd)
				queuedDuration = editEnd - displayTime;
			else
				queuedDuration -= leadIn;

			QueueEntry entry;
			entry.id = _nextId++;
			entry.sample = sampleIndex;
			if (_allKeyFrames) {
				entry.sync = true;
			} else {
				int32 rangeStart = 0;
				int32 rangeEnd = 0;
				bool exact = false;
				entry.sync = !syncRange((uint32)sampleIndex, true, rangeStart, rangeEnd, exact) || sampleIndex == rangeStart || sampleIndex == rangeEnd;
			}

			if (_forward) {
				if (displayTime == editStart && edit.index > 1) {
					EditSpan previous;
					if (editInfo(edit.index - 1, previous))
						entry.endOfSegment = previous.mediaTime == -1;
				}

				if (sampleIndex < editFirstSample) {
					entry.endOfSegment = true;
					entry.beforeEdit = true;
				}
			} else {
				EditSpan following;
				if (displayTime == editEnd && editInfo(edit.index + 1, following))
					entry.endOfSegment = following.mediaTime == -1;

				if (!entry.endOfSegment)
					entry.endOfSegment = !entry.sync;
			}

			entry.displayTime = displayTime;
			entry.duration = queuedDuration;
			_queue.push_back(entry);

			_queuedTime = _forward ? displayTime + queuedDuration : displayTime;
			_queuedMediaTime = sampleMediaTime + (_forward ? sampleDuration : 0);
			sampleIndex += _forward ? 1 : -1;
		}

		if (!reachedMediaEnd) {
			_queuedTime = displayTime;
			_queuedMediaTime = sampleMediaTime;
			if (_forward) {
				if ((uint32)displayTime > (uint32)editEnd)
					_queuedTime = editEnd;
			} else if ((uint32)displayTime < (uint32)clampedStart) {
				_queuedTime = clampedStart;
			}
		}

		if (full)
			return;

		nextEdit = true;
	}
}

} // End of namespace QuickTimeModern
