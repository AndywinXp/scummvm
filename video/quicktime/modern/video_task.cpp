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


#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const Fixed kFixedOne = 0x10000;

// How far back the walk goes to find a key frame, or the samples that continue the one drawn last
const int kLookAheadSamples = 100;

// The largest sample that is made up of zeros when its bytes are not in the data
const uint32 kLargestMissingSample = 256 * 1024 * 1024;

// The flags that draw a key frame that is being decoded alone, and that draw the picture of the
// codec again
const uint32 kKeyFrameFlags = kFrameKeepImageBuffer | kFrameDontOffscreen;
const uint32 kRedisplayFlags = kFrameOnlyScreenUpdate | kFrameKeepImageBuffer | kFrameUseImageBuffer;

} // End of anonymous namespace

ComponentResult VideoMediaHandler::task(uint32 flags, TimeValue movieTime, uint32 &result) {
	result = 0;
	if (!isInitialized() || !_decoder)
		return kNoErr;

	// The pictures that an effect takes from a track are not shown by the track itself
	if (_isEffectSource)
		return kNoErr;

	// The handler serves every task and decides by itself what is due: the sample that the generic
	// handler compares is not looked at
	_inTask = true;
	_taskFlags = flags;
	_taskTime = movieTime;
	const TimeValue mediaTime = host().movieToMediaTime(movieTime - ((flags & kTaskAtEnd) ? 1 : 0));
	const ComponentResult error = serviceMedia(mediaTime, flags, (int32)(++_serviceSerial & 0x7FFFFFFF), result);
	_inTask = false;
	return error;
}

// The codec of the last frame answered that its picture changes by itself and must be decoded again at the next task. The
// releases differ in the answers that count: 3.0 knows the change with the time of the movie, 4.1.2 asks for it while the movie
// plays or when the codec asks for the next idle too, and 5.02 draws again for either of them.
bool VideoMediaHandler::pictureChangesByItself() const {
	if (_version >= kVersion5_02)
		return _updateOnTimeChange || _updateOnNextIdle;

	if (_version >= kVersion4_12)
		return _updateOnTimeChange && (rate() || _updateOnNextIdle);

	return _updateOnTimeChange;
}

// The pictures that the sprites had are gone: the next task draws the sample on show again
void VideoMediaHandler::imagesTakenBack() {
	_drawnSample = 0;
	if (_version < kVersion5_02)
		_referenceSample = 0;
}

// The time that the clock gives, before the range of the movie cuts it, against the track
bool VideoMediaHandler::timeOutsideTrack() {
	TimeRecord unpinned;
	host().timeBase().status(&unpinned);
	const int32 time = (int32)convertTimeScale(unpinned.value, unpinned.scale, host().movieTimeScale());
	return time < 0 || time > host().edits().duration();
}

ComponentResult VideoMediaHandler::runTask(uint32 flags, TimeValue movieTime, uint32 &result) {
	_primedTime = -1;

	TaskPass pass;
	pass.flags = flags;
	pass.result = 0;
	pass.movieTime = movieTime;
	pass.timeOffset = (flags & kTaskAtEnd) ? 1 : 0;
	pass.resetQueue = (flags & kTaskForce) != 0;
	pass.decodedCurrentFrame = false;
	pass.error = kNoErr;

	// From 4.1.2 a task does nothing while the time of the time base is outside the track
	if (activeStart() < 0 || (_version >= kVersion4_12 && timeOutsideTrack())) {
		// The movie leaves the area of a track alone that says so when it draws it again from 5.0.2 on
		if (_version >= kVersion5_02 && pass.resetQueue)
			pass.result |= kResultOutside;
	} else {
		if (_isEffect)
			effectPass(pass);
		else
			taskPass(pass);

		if (pass.error == kNoErr) {
			// What is queued ahead for the next tasks: an eighth of the lookahead after a frame was
			// decoded now
			if (rate()) {
				int32 lookahead = _serviceMode;
				if (pass.decodedCurrentFrame)
					lookahead >>= 3;

				fetchAndQueue(movieTime - pass.timeOffset, lookahead, false);
			}

			if (pass.result & kResultDrew)
				_lastTaskTime = movieTime;
		}
	}

	_stoppedAfterForward = false;
	_taskRate = rate();
	result = pass.result;
	return pass.error;
}

void VideoMediaHandler::decodeAndFlush(TaskPass &pass, int32 sample, bool flushQueueAfter) {
	pass.decodedCurrentFrame = true;
	uint32 drawn = 0;
	pass.error = decodeCurrentFrame(sample, pass.movieTime, true, true, &drawn);
	pass.result |= drawn;
	if (flushQueueAfter)
		flushQueue();
}

void VideoMediaHandler::taskPass(TaskPass &pass) {
	const bool queryOnly = (pass.flags & kTaskReportOnly) != 0;
	const TimeValue queryTime = pass.movieTime - pass.timeOffset;

	if (pass.resetQueue)
		_drawnSample = 0;

	TimeValue mediaTime = host().movieToMediaTime(queryTime);
	if (mediaTime < 0)
		_drawnSample = 0;

	if (_queue.empty()) {
		if (playHints() & kHintScrubMode) {
			if (queryOnly) {
				if (_drawnSample != sampleNumberAt(mediaTime))
					pass.result |= kResultDue;

				return;
			}

			if (decodeIfSampleDue(pass.movieTime)) {
				pass.result |= kResultDrew;
				return;
			}
		}

		pass.decodedCurrentFrame = true;
		if (!rate()) {
			if (mediaTime < 0) {
				_drawnSample = 0;
				return;
			}

			const int32 sample = sampleNumberAt(mediaTime);
			if (_drawnSample != sample) {
				bool exact = false;
				if (resolveSampleWindow(sample, _windowStart, _windowEnd, exact) && (_windowStart == sample || _windowEnd == sample)) {
					if (queryOnly) {
						pass.result |= kResultDue;
						return;
					}

					if (decodeIfSampleDue(pass.movieTime)) {
						pass.result |= kResultDrew;
						return;
					}
				}

				fetchAndQueue(queryTime, 1, false);
			}
		}
	}

	if (mediaTime < 0) {
		_drawnSample = 0;
		return;
	}

	if (pictureChangesByItself()) {
		_drawnSample = 0;
		_referenceSample = 0;
	}

	int32 sample = sampleNumberAt(mediaTime);
	if (_decodeLead && rate() > 0) {
		// The sample that is due a little ahead of now is the one decoded
		TimeValue leadTime = _decodeLead + pass.movieTime;
		if (leadTime >= activeEnd())
			leadTime = activeEnd() - 1;

		if (_edit.index > -1 && leadTime > _edit.end)
			leadTime = _edit.end;

		const int32 leadSample = sampleNumberAt(host().movieToMediaTime(leadTime));
		if (leadSample)
			sample = leadSample;
	}

	if (!sample)
		return;

	const int32 drawn = _drawnSample;
	if (sample == drawn)
		return;

	if (queryOnly) {
		pass.result |= kResultDue;
		return;
	}

	if (_queue.empty()) {
		decodeAndFlush(pass, sample, false);
		return;
	}

	// The queue entry of the sample; of the entries of it that there are, the one that the time is
	// in
	int32 entry = -1;
	for (uint i = 0; i < _queue.size(); i++) {
		const QueueEntry &queued = _queue[i];
		if (queued.sample == sample) {
			entry = queued.id;
			if (pass.movieTime >= queued.displayTime && queued.displayTime + queued.duration > pass.movieTime)
				break;
		}
	}

	if (entry < 0 && _referenceSample != sample) {
		decodeAndFlush(pass, sample, true);
		return;
	}

	const Fixed currentRate = rate();
	const bool playForward = currentRate > 0 || (!currentRate && _stoppedAfterForward && drawn && entry >= 0 && entryOf(entry)->sample > drawn);
	const bool wantAhead = playForward;

	if (currentRate && _drawnSample == sample)
		return;

	if (entry >= 0) {
		const QueueEntry *queued = entryOf(entry);
		if (!((!queued->submitted || queued->completed) && queued->sample != _drawnSample))
			return;
	}

	if (_referenceSample == sample) {
		if (redisplay() == kNoErr) {
			pass.result |= kResultDrew;
			_drawnSample = _referenceSample;
			for (int32 id = entry; id >= 0; id = previousOf(id)) {
				QueueEntry *queued = entryOf(id);
				queued->submitted = true;
				queued->completed = true;
			}

			return;
		}

		_referenceSample = 0;
		_queueNeedsReset = false;
		if (entry < 0)
			return;
	}

	const bool syncOnly = !_requireSyncSample || entryOf(entry)->sync;
	decodeQueue(pass, entry, sample, syncOnly, wantAhead, syncOnly);
}

// Decode the samples of the queue, from the one that the codec continues at (or the key frame) to
// the sample that the time asks for
void VideoMediaHandler::decodeQueue(TaskPass &pass, int32 entry, int32 sample, bool syncOnly, bool wantAhead, bool decodeKey) {
	for (;;) {
		int lookahead = 0;
		int32 walk = entry;
		int32 nextSync = -1;
		bool continuesPrevious = false;

		// The handler plays all frames: the walk back goes as far as there are samples to look at
		if ((syncOnly || wantAhead) && !_queueNeedsReset)
			lookahead = kLookAheadSamples;

		if (entry >= 0) {
			for (;;) {
				const QueueEntry *queued = entryOf(walk);
				if (queued->sync) {
					if (syncOnly && walk == entry) {
						lookahead = 1;
						_queueNeedsReset = false;
					}

					decodeKey = lookahead > 0 && syncOnly;
					wantAhead = lookahead > 0;
					if (_forward) {
						flushQueueUntil(walk);
						queued = entryOf(walk);
					}

					// A scrub draws the key frame that the time reaches
					const bool scrubs = (playHints() & kHintScrubMode) != 0;
					if (syncOnly && scrubs && _drawnSample != queued->sample && (_version < kVersion4_12 || !queued->beforeEdit) &&
							_lastTaskTime <= pass.movieTime) {
						entry = walk;
						sample = queued->sample;
						decodeKey = true;
					}

					const int32 walkSample = queued->sample;
					if (decodeKey) {
						if (_drawnSample == walkSample && (!_temporalCodec || _decodeOrder == walkSample))
							walk = nextOf(walk);
					} else if (_referenceSample == walkSample && (!_temporalCodec || _decodeOrder == walkSample)) {
						walk = nextOf(walk);
					}

					break;
				}

				if (lookahead > 0) {
					if (queued->sample - _drawnSample == 1 && (!_temporalCodec || _decodeOrder == _drawnSample))
						break;
				}

				if (queued->sample - _referenceSample == 1 && (!_temporalCodec || _decodeOrder == _referenceSample)) {
					continuesPrevious = true;
					decodeKey = false;
					break;
				}

				if (queued->endOfSegment) {
					lookahead = 0;
					syncOnly = false;
					wantAhead = false;
				}

				walk = _forward ? previousOf(walk) : nextOf(walk);
				--lookahead;
				if (walk < 0)
					break;
			}
		}

		if (walk < 0) {
			decodeAndFlush(pass, sample, false);
			return;
		}

		// The key frame that comes after the walk, when a late frame may skip to it
		if (_forward && !entryOf(walk)->sync) {
			nextSync = nextOf(walk);
			while (nextSync >= 0) {
				const QueueEntry *following = entryOf(nextSync);
				if (following->endOfSegment || entryOf(walk)->displayTime > following->displayTime) {
					nextSync = -1;
					break;
				}

				if (following->sync)
					break;

				nextSync = nextOf(nextSync);
			}
		}

		bool restart = false;
		for (; walk >= 0; walk = _forward ? nextOf(walk) : previousOf(walk)) {
			QueueEntry *queued = entryOf(walk);
			if (sample < queued->sample)
				break;

			const bool reachedTarget = sample == queued->sample;

			// The options may ask for a frame to be dropped when the time has gone by
			if (!queued->sync && !reachedTarget && host().options().dropLateFrames) {
				const TimeValue now = host().timeBase().getTime(host().movieTimeScale());
				if (_forward) {
					if (nextSync >= 0 && entryOf(nextSync)->displayTime <= now) {
						entry = nextSync;
						decodeKey = true;
						syncOnly = true;
						sample = entryOf(nextSync)->sample;
						restart = true;
						break;
					}
				} else if (queued->duration + queued->displayTime > now) {
					entry = walk;
					decodeKey = true;
					syncOnly = true;
					sample = queued->sample;
					restart = true;
					break;
				}
			}

			queued->reference = !decodeKey;
			queued->completed = false;
			queued->submitted = true;

			uint32 codecFlags = _codecFlags;
			if (_version >= kVersion4_12 && !queued->sync)
				codecFlags |= kFrameNotKey;

			if (!reachedTarget)
				codecFlags |= kFrameCatchUp;

			if (decodeKey) {
				codecFlags |= kFrameDontOffscreen;
			} else {
				codecFlags |= kFrameUseImageBuffer;
				if (!queued->sync)
					codecFlags |= kFrameKeepImageBuffer;

				if (!reachedTarget)
					codecFlags |= kFrameNoScreenUpdate;

				if (continuesPrevious)
					codecFlags |= kFrameKeepImageBuffer;
			}

			DecodedFrame frame;
			pass.error = decompressSample(queued->sample, codecFlags, frame);
			if (pass.error == kNoErr) {
				queued->completed = true;
				queued->submitted = true;
				if (!queued->reference)
					_drawnSample = queued->sample;

				if (queued->reference || frame.usedImageBuffer)
					_referenceSample = queued->sample;

				_drawnTime = queued->displayTime;
				_decodeOrder = queued->sample;
			} else {
				queued->submitted = false;
				if (pass.error != kCodecWouldOffscreenErr) {
					if (pass.error == kCodecNothingToBlitErr)
						pass.error = kNoErr;

					return;
				}

				// The frame cannot go straight into the movie: the chain is walked again to the
				// picture of the codec
				pass.error = kNoErr;
				if (!decodeKey) {
					if (!_referenceSample)
						return;

					_referenceSample = 0;
				}

				syncOnly = false;
				_queueNeedsReset = true;
				decodeKey = false;
				wantAhead = false;
				restart = true;
				break;
			}

			if (decodeKey) {
				_referenceSample = 0;
				pass.result |= kResultDrew;
			}

			if (!reachedTarget)
				continue;

			if (!decodeKey) {
				_drawnSample = _referenceSample;
				pass.result |= kResultDrew;
				if (rate() < 0)
					flushQueueUntil(walk);
			}

			return;
		}

		if (!restart)
			return;
	}
}

// With a scrub hint, the key frame that a time reaches is drawn at once, when it is not one that
// the codec drew already
bool VideoMediaHandler::decodeIfSampleDue(TimeValue movieTime) {
	TimeValue mediaTime = host().movieToMediaTime(movieTime);
	if (mediaTime == -1) {
		if (movieTime == activeEnd())
			mediaTime = host().movieToMediaTime(activeEnd() - 1);
		else if (host().movieDuration() == movieTime)
			mediaTime = host().movieToMediaTime(movieTime - 1);

		if (mediaTime == -1)
			return false;
	}

	const int32 sample = sampleNumberAt(mediaTime);
	if (_drawnSample == sample)
		return true;

	if (_referenceSample == sample && redisplay() == kNoErr) {
		_drawnSample = sample;
		return true;
	}

	int32 rangeStart = 0;
	int32 rangeEnd = 0;
	bool exact = false;
	if (!resolveSampleWindow(sample, rangeStart, rangeEnd, exact))
		return false;

	int32 keySample;
	if (rangeStart == sample)
		keySample = rangeStart;
	else if (sample == rangeEnd)
		keySample = rangeEnd;
	else
		keySample = _drawnTime > movieTime ? rangeEnd : rangeStart;

	// Every sample that is no key frame is decoded through the queue: the handler plays all frames
	if (sample != keySample)
		return false;

	if (_drawnSample == keySample)
		return false;

	if (_drawnSample) {
		int32 drawnStart = 0;
		int32 drawnEnd = 0;
		if (resolveSampleWindow(_drawnSample, drawnStart, drawnEnd, exact) && drawnStart == keySample)
			return false;
	}

	TimeValue keyStart = 0;
	TimeValue keyDuration = 0;
	sampleTime(keySample, keyStart, keyDuration);

	EditSpan edit;
	if (editInfo(editIndexAt(movieTime), edit)) {
		// The key frame is of this edit when it overlaps the media that the edit plays
		const TimeValue mediaEnd = edit.mediaTime + host().edits().movieToMediaDuration(edit.end - edit.start, edit.rate);
		if (!(keyStart + keyDuration > edit.mediaTime && keyStart < mediaEnd))
			return false;
	}

	const TimeValue chunkStart = sampleStartInMovie(keySample, edit.mediaTime, edit.start, kFixedOne);
	if (!editIndexAt(chunkStart))
		return false;

	if (_referenceSample == keySample && redisplay() == kNoErr) {
		_drawnSample = keySample;
		_drawnTime = chunkStart;
		return true;
	}

	DecodedFrame frame;
	if (decompressSample(keySample, kKeyFrameFlags, frame) == kNoErr) {
		_referenceSample = 0;
		_drawnSample = keySample;
	} else if (decompressSample(keySample, kFrameUseImageBuffer, frame) == kNoErr) {
		_drawnSample = keySample;
		_referenceSample = keySample;
	} else {
		return false;
	}

	_decodeOrder = keySample;
	_drawnTime = chunkStart;
	return true;
}

// Decode the samples from the key frame, or from the one after the sample that the codec is at, up
// to a sample
ComponentResult VideoMediaHandler::decodeCurrentFrame(int32 sample, TimeValue movieTime, bool forceDraw, bool allowAsync, uint32 *drawn) {
	uint32 codecFlags = _codecFlags;
	if (allowAsync)
		flushQueue();

	bool exact = false;
	if (!resolveSampleWindow(sample, _windowStart, _windowEnd, exact))
		return kInvalidSampleNum;

	int32 decodeStart = _windowStart;
	const bool atWindowEdge = sample == decodeStart || _windowEnd == sample;

	EditSpan edit;
	if (!editInfo(editIndexAt(movieTime), edit))
		return kBadEditIndex;

	TimeValue offset = edit.start;
	TimeValue baseTime = edit.mediaTime;
	const Fixed editRate = edit.rate;

	bool startFromRange = false;
	if (forceDraw) {
		if (atWindowEdge) {
			decodeStart = sample;
			startFromRange = true;
		} else if (rate() > 0) {
			if (offset < activeStart()) {
				offset = activeStart();
				baseTime = host().movieToMediaTime(offset);
			}

			if (decodeStart < sampleNumberAt(baseTime))
				codecFlags |= kFrameUseImageBuffer;

			if (decodeStart + kLookAheadSamples >= sample)
				startFromRange = true;
		} else if (_drawnSample - sample == -1 || decodeStart == sample) {
			startFromRange = true;
		}
	}

	if (!startFromRange)
		codecFlags |= kFrameUseImageBuffer;

	const int32 firstSample = decodeStart;
	ComponentResult error = kNoErr;
	bool restart;
	do {
		restart = false;

		const int32 reference = (codecFlags & kFrameUseImageBuffer) ? _referenceSample : _drawnSample;
		if (reference && decodeStart <= reference && reference < sample)
			decodeStart = reference + 1;

		uint32 decodeFlags;
		if (codecFlags & kFrameUseImageBuffer) {
			codecFlags |= kFrameNoScreenUpdate;
			decodeFlags = codecFlags | kFrameCatchUp;
			if (_referenceSample && decodeStart != firstSample)
				decodeFlags |= kFrameKeepImageBuffer;
		} else {
			decodeFlags = codecFlags | kFrameDontOffscreen;
		}

		if (decodeStart > sample)
			break;

		for (;;) {
			const bool isTarget = decodeStart == sample;

			uint32 submittedFlags = decodeFlags;
			if (isTarget)
				submittedFlags = decodeFlags & ~(allowAsync ? (uint32)kFrameNoScreenUpdate : 0u) & ~(uint32)kFrameCatchUp;

			if ((decodeFlags & kFrameUseImageBuffer) && _referenceSample && decodeStart != firstSample)
				decodeFlags |= kFrameKeepImageBuffer;

			// A codec that wants its frames in order has each of them decoded in its picture, after
			// one went there
			if (_requireSyncSample)
				submittedFlags |= kFrameUseImageBuffer;

			const TimeValue chunkStart = sampleStartInMovie(decodeStart, baseTime, offset, editRate);
			if (!editIndexAt(chunkStart))
				break;

			if (_version >= kVersion4_12 && decodeStart != _windowStart && decodeStart != _windowEnd)
				submittedFlags |= kFrameNotKey;

			DecodedFrame frame;
			error = decompressSample(decodeStart, submittedFlags, frame);
			if (error != kNoErr) {
				if (error == kCodecNothingToBlitErr) {
					error = kNoErr;
				} else if (error == kCodecWouldOffscreenErr) {
					if (decodeFlags & kFrameKeepImageBuffer) {
						codecFlags = decodeFlags & ~(uint32)kFrameKeepImageBuffer;
						decodeStart = firstSample;
						_referenceSample = 0;
						restart = true;
					} else if (!(decodeFlags & kFrameUseImageBuffer)) {
						codecFlags = kFrameUseImageBuffer;
						decodeStart = firstSample;
						if (_referenceSample && firstSample < _referenceSample && sample > _referenceSample)
							decodeStart = _referenceSample;

						restart = true;
					}
				}

				break;
			}

			_decodeOrder = decodeStart;
			if (!(decodeFlags & kFrameUseImageBuffer)) {
				if (!frame.usedImageBuffer) {
					_drawnSample = decodeStart;
					_drawnTime = chunkStart;
					_referenceSample = 0;
					_queueNeedsReset = false;
				} else {
					decodeFlags |= kFrameCatchUp | kFrameUseImageBuffer;
					_referenceSample = decodeStart;
					_drawnSample = decodeStart;
					_drawnTime = chunkStart;
				}

				if (drawn)
					*drawn |= kResultDrew;
			} else {
				_referenceSample = decodeStart;
				if (isTarget && allowAsync) {
					_drawnSample = decodeStart;
					_drawnTime = chunkStart;
					if (drawn)
						*drawn |= kResultDrew;
				}
			}

			if (isTarget)
				break;

			++decodeStart;
			if (decodeStart > sample)
				break;
		}
	} while (restart);

	return error;
}

ComponentResult VideoMediaHandler::decompressSample(int32 sample, uint32 flags, DecodedFrame &frame) {
	frame = DecodedFrame();
	if (sample < 1)
		return kInvalidSampleNum;

	SampleSource &samples = host().samples();
	Common::Array<byte> data;
	ComponentResult error = samples.read((uint32)sample - 1, data);

	// A sample that the data does not hold is decoded from a buffer of zeros of its size
	const uint32 size = samples.sampleSize((uint32)sample - 1);
	if (error == kEndOfDataReached && size != 0 && size <= kLargestMissingSample) {
		data.clear();
		data.resize(size);
		error = kNoErr;
	}

	if (error != kNoErr)
		return error;

	const uint32 descriptionId = samples.descriptionId((uint32)sample - 1);
	const ComponentResult result = _decoder->decodeFrame((uint32)sample, descriptionId, data, flags | kFrameSupportDisable, _target, frame);
	_temporalCodec = _decoder->temporalCodec();

	// A codec that wants its frames in order, and that decoded into its picture, has the next delta
	// frame decoded there as well
	if (result == kNoErr)
		_requireSyncSample = frame.sequenceSensitive && frame.usedImageBuffer;

	// What the codec says of the picture that it made: drawn again by itself, at the next task
	if (result == kNoErr && !(flags & kFrameOnlyScreenUpdate)) {
		_updateOnTimeChange = (frame.completion & kCompletionUpdateOnTimeChange) != 0;
		if (_version >= kVersion4_12)
			_updateOnNextIdle = (frame.completion & kCompletionUpdateOnNextIdle) != 0;
	}

	return result;
}

ComponentResult VideoMediaHandler::redisplay() {
	return _decoder->redrawFrame(kRedisplayFlags | kFrameSupportDisable, _target);
}

// The picture on show, drawn again: from the image buffer when the codec holds it, else made again
// from its key frame
ComponentResult VideoMediaHandler::repaint(TimeValue mediaTime, Layer *target, uint32 &result) {
	if (_drawnSample && _referenceSample == _drawnSample && redisplay() == kNoErr) {
		result |= kResultDrew;
		return kNoErr;
	}

	return updateSample(mediaTime, target, result);
}

} // End of namespace QuickTimeModern
