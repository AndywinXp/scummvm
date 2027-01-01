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

#include "video/quicktime/modern/sound.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The least that the handler keeps queued ahead of the movie, milliseconds
const int32 kPreferredQueueMillis = 2100;

// The stretch of the sound that a start prepares at once: 2.0625 seconds of movie time at the rate
// of play (16.16)
const Fixed kPrimingSeconds = 0x21000;

// A frame rate times a rate, both 16.16, as a 16.16 number (the product is unsigned and may use all
// 32 bits of the result)
uint32 fixedMulDivToInt(uint32 a, uint32 b) {
	return (uint32)(((uint64)a * b) >> 16);
}

// A quotient rounded to the nearest, halves away from zero; what does not fit in 32 bits is held to
// the ends
int32 divideRounded(int64 numerator, int32 divisor) {
	const bool negative = (numerator < 0) != (divisor < 0);
	const uint64 magnitude = numerator < 0 ? (uint64)0 - (uint64)numerator : (uint64)numerator;
	const uint64 step = divisor < 0 ? (uint64)0 - (uint64)(int64)divisor : (uint64)divisor;
	if (step == 0)
		return negative ? INT32_MIN : INT32_MAX;

	const uint64 quotient = (magnitude + (step >> 1)) / step;
	if (quotient >= 0x80000000u)
		return negative ? INT32_MIN : INT32_MAX;

	return negative ? -(int32)quotient : (int32)quotient;
}

// a * b / c cut toward zero with a product of 64 bits; a zero divisor gives the largest number
int32 multiplyDivide(int32 a, int32 b, int32 c) {
	if (c == 0)
		return INT32_MAX;

	const int64 quotient = (int64)a * b / c;
	return (int32)CLIP<int64>(quotient, INT32_MIN, INT32_MAX);
}

class SoundHandlerComponent : public MediaHandlerComponent {
public:
	explicit SoundHandlerComponent(SoundClockComponent *soundClock) : _clock(soundClock) {}

	MediaHandler *createHandler() override {
		return new SoundMediaHandler(_clock);
	}

private:
	SoundClockComponent *_clock;
};

} // End of anonymous namespace

SoundMediaHandler::SoundMediaHandler(SoundClockComponent *soundClock) : _clock(soundClock), _output(new SoundOutput(soundClock)), _movieScale(0),
		_mediaScale(0), _volume(0x100), _balance(0), _bass(0), _treble(0), _levelMeter(false), _propertyVolume(0x100), _hasLocalizationBalance(false), _localizationBalance(0), _rateAbs(0),
		_lastRate(0), _forward(true), _segmentStart(-1), _segmentEnd(0), _boundsStart(0),
		_boundsEnd(0), _preferredQueue(0), _lookahead(0), _nextBufferStart(0), _nextBufferEnd(0), _taskTime(0), _requested(-1), _schedulingReady(false),
		_clockTaken(false), _started(false), _anchor(0), _lastEnd(0), _haveLast(false), _allowLoop(false), _callbackState(0), _deferredStart(0),
		_deferredEnd(0), _loopShift(0) {
	memset(&_cursor, 0, sizeof(_cursor));
	_cursor.chunk = -1;
	_cursor.lastSampleEnd = -1;
}

SoundMediaHandler::~SoundMediaHandler() {
}

// Time

TimeValue SoundMediaHandler::pinnedTime() const {
	return host().timeBase().getTime(_movieScale);
}

// The time that the clock gives, before the start and the stop of the time base cut it
TimeValue SoundMediaHandler::unpinnedTime() const {
	TimeRecord record;
	host().timeBase().status(&record);
	return clampTime(convertTimeScale(record.value, record.scale, _movieScale));
}

// A time of the movie as the time of the sound: going backward it is counted back from the end of
// the track
TimeValue SoundMediaHandler::playTime(TimeValue movieTime) const {
	return _forward ? movieTime : _segmentEnd - movieTime;
}

// The movie time that a stretch of the media takes at the rate of the edit being walked
TimeValue SoundMediaHandler::sampleDeltaToMovie(TimeValue delta) const {
	const int32 mediaTicks = divideRounded((int64)delta * _movieScale, _mediaScale);
	return multiplyDivide(mediaTicks, 0x10000, _cursor.editRate ? _cursor.editRate : 0x10000);
}

// The media time that a stretch of the movie time takes at the rate of the edit being walked
TimeValue SoundMediaHandler::movieDeltaToMedia(TimeValue delta) const {
	const int64 mediaTicks = mulDivTimeValue((int64)delta * _mediaScale, _cursor.editRate);
	return divideRounded(mediaTicks, _movieScale);
}

// The microseconds that a stretch of movie time takes to play at the rate of play
int64 SoundMediaHandler::microsOf(TimeValue delta) const {
	if (_movieScale == 0 || _rateAbs == 0)
		return 0;

	return (int64)delta * 1000000 * 65536 / ((int64)_movieScale * _rateAbs);
}

// The movie time that a stretch of the time of the output takes at the rate of play
TimeValue SoundMediaHandler::ticksOf(int64 micros) const {
	return (TimeValue)(micros * _rateAbs * _movieScale / ((int64)1000000 * 65536));
}

// The part of the track that plays

// The first and the last time of the movie that the track shows media at inside the active segment
// of the movie
void SoundMediaHandler::trackSegment(TimeValue &start, TimeValue &end) const {
	start = -1;
	end = -1;
	if (!isInitialized() || !isActive())
		return;

	const EditMap &edits = host().edits();
	const TimeValue trackDuration = edits.duration();
	TimeValue activeStart = 0;
	TimeValue activeEnd = trackDuration;
	host().activeSegment(activeStart, activeEnd);
	if (activeStart < 0) {
		activeStart = 0;
		activeEnd = trackDuration;
	}

	if (activeEnd > trackDuration)
		activeEnd = trackDuration;

	if (activeEnd < activeStart)
		return;

	TimeValue editStart = 0;
	for (uint i = 0; i < edits.count(); i++) {
		const Edit &edit = edits.edit(i);
		TimeValue editDuration = edit.duration;
		if (editStart >= activeEnd)
			break;

		if (!edit.isEmpty() && !(start < 0 && editStart + editDuration <= activeStart)) {
			if (start < 0) {
				if (editStart < activeStart) {
					editDuration = editStart + editDuration - activeStart;
					editStart = activeStart;
				}

				start = editStart;
			}

			end = editDuration + editStart;
			if (end >= activeEnd) {
				end = activeEnd;
				break;
			}
		}

		editStart += editDuration;
	}
}

// Whether an edit that shows media starts or goes on inside a stretch of the movie time
bool SoundMediaHandler::hasPlayableEdit(TimeValue time, TimeValue duration) const {
	const EditMap &edits = host().edits();
	TimeValue endTime = (TimeValue)((uint32)time + (uint32)duration);

	TimeValue activeStart = 0;
	TimeValue activeEnd = 0;
	host().activeSegment(activeStart, activeEnd);
	if (activeStart >= 0) {
		if (time < activeStart)
			time = activeStart;

		if (endTime > activeEnd)
			endTime = activeEnd;
	}

	const TimeValue trackDuration = edits.duration();
	if (time == trackDuration) {
		if (host().movieDuration() != time)
			return false;
	} else if (!(time < trackDuration)) {
		return false;
	}

	if (endTime >= trackDuration) {
		if (endTime == time)
			time = trackDuration - 1;

		endTime = trackDuration - 1;
	}

	if (endTime != time)
		endTime--;

	const int first = edits.editIndexAt(time);
	const int last = edits.editIndexAt(endTime);
	if (first < 0 || last < 0)
		return false;

	for (int i = first; i <= last; i++) {
		if (!edits.edit(i).isEmpty())
			return true;
	}

	return false;
}

void SoundMediaHandler::recomputeBounds() {
	if (_forward) {
		_boundsStart = _segmentStart - _lookahead;
		_boundsEnd = _segmentEnd;
	} else {
		_boundsStart = _segmentStart;
		_boundsEnd = _segmentEnd + _lookahead;
	}
}

// What plays of the track changed: what was prepared goes when the part that plays starts elsewhere
// or got shorter
void SoundMediaHandler::refreshSegment() {
	TimeValue start, end;
	trackSegment(start, end);

	TimeValue duration = start < 0 ? 0 : end - start;
	if (duration)
		duration += start;
	else
		start = -1;

	if (_segmentStart != start || _segmentEnd > duration)
		flushAll();

	_segmentStart = start;
	_segmentEnd = duration;
	recomputeBounds();

	if (_segmentStart < 0)
		flushAll();
}

// Drop what was prepared and what the output holds, and start the walk of the edits again
void SoundMediaHandler::flushAll() {
	_output->flush();
	_plan.clear();
	_started = false;
	_haveLast = false;
	_nextBufferStart = isInitialized() ? host().edits().duration() : 0;
	_nextBufferEnd = 0;
	_cursor.editIndex = 0;
	_callbackState = 0;
	_deferredStart = 0;
	_deferredEnd = 0;
	_loopShift = 0;
	restartDecoders();
}

void SoundMediaHandler::restartDecoders() {
	for (uint i = 0; i < _decoders.size(); i++)
		_decoders[i].decoder.restart();
}

SoundDecoder *SoundMediaHandler::decoderFor(uint32 descriptionId, const SoundLayout &layout) {
	for (uint i = 0; i < _decoders.size(); i++) {
		if (_decoders[i].id == descriptionId)
			return &_decoders[i].decoder;
	}

	_decoders.push_back(DecoderSlot(descriptionId, layout, host().version() >= kVersion4_12 ? 1024 : 704));
	return &_decoders.back().decoder;
}

// The calls of the movie

ComponentResult SoundMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	// The sound is prepared at every task, whatever the time of the media is
	setCapabilities(kHandlerNoScheduler, kHandlerNoScheduler);

	_output->setOutputRate(host.version() >= kVersion4_12 ? 44100 : 22050);
	_output->setFilteredConversion(host.version() >= kVersion4_12);
	_output->setToneRelease(host.version());
	_output->setToneControls(_bass, _treble);
	if (!_bandFrequencies.empty()) {
		_output->setSpectrumOn(true);
		_output->setSpectrumBands((int16)_bandFrequencies.size(), _bandFrequencies.data());
	}

	_movieScale = init.movieTimeScale;
	_mediaScale = init.mediaTimeScale;
	_volume = init.volume;
	_balance = host.balance();
	_forward = init.effectiveRate >= 0;
	_rateAbs = _forward ? init.effectiveRate : -init.effectiveRate;
	_preferredQueue = clampTime(convertTimeScale(kPreferredQueueMillis, 1000, _movieScale));
	_lookahead = _preferredQueue;
	_output->setVolume(_volume, _balance);
	flushAll();
	return kNoErr;
}

ComponentResult SoundMediaHandler::setActive(bool active) {
	const ComponentResult error = GenericMediaHandler::setActive(active);
	if (!active)
		flushAll();

	refreshSegment();
	return error;
}

void SoundMediaHandler::setActiveSegment(TimeValue start, TimeValue end) {
	GenericMediaHandler::setActiveSegment(start, end);
	if (isInitialized())
		refreshSegment();
}

// A loop that does not turn around is prepared across its end
void SoundMediaHandler::setPlayHints(uint32 hints, uint32 mask) {
	GenericMediaHandler::setPlayHints(hints, mask);

	const bool allow = (playHints() & kHintLoop) != 0 && (playHints() & kHintPalindrome) == 0;
	if (_allowLoop && !allow && _deferredEnd != 0)
		flushAll();

	_allowLoop = allow;
}

void SoundMediaHandler::trackEdited() {
	GenericMediaHandler::trackEdited();
	if (!isInitialized())
		return;

	_cursor.lastSampleEnd = -1;
	refreshSegment();
	flushAll();
}

// The volume that the output gets is the one of the movie and the track, scaled by what a modifier
// says and held to the range of the sound channel; a balance that a modifier gives counts in place
// of the one of the track
void SoundMediaHandler::updateVolume() {
	int32 volume = _volume;
	if (_propertyVolume != 0x100)
		volume = CLIP<int32>((int32)_volume * _propertyVolume / 256, -255, 255);

	_output->setVolume((int16)volume, _hasLocalizationBalance ? _localizationBalance : _balance);
}

void SoundMediaHandler::setVolume(int16 volume) {
	_volume = volume;
	updateVolume();
}

void SoundMediaHandler::setBalance(int16 balance) {
	if (balance < -128 || balance > 128)
		return;

	_balance = balance;
	updateVolume();
}

// The modifiers that a sound track has are taken back when its references change; they give their
// values again
void SoundMediaHandler::trackReferencesChanged() {
	GenericMediaHandler::trackReferencesChanged();

	if (_propertyVolume != 0x100) {
		_propertyVolume = 0x100;
		updateVolume();
	}

	if (_hasLocalizationBalance) {
		_hasLocalizationBalance = false;
		updateVolume();
	}
}

// The spectrum and the level meter of the track exist in 4.1.2 and 5.02. The bands that the handler was given stay with it,
// and the channel gets them when it is there; a channel that is given no bands has no analysis.
ComponentResult SoundMediaHandler::setSoundEqualizerBands(const uint32 *frequencies, int16 count) {
	if (host().version() < kVersion4_12)
		return kBadComponentSelector;

	_bandFrequencies.clear();
	if (frequencies && count > 0) {
		for (int16 i = 0; i < count; i++)
			_bandFrequencies.push_back(frequencies[i]);
	}

	if (frequencies && count != 0) {
		_output->setSpectrumOn(true);
		_output->setSpectrumBands(count, frequencies);
		return kNoErr;
	}

	_output->setSpectrumOn(false);
	return kNoErr;
}

ComponentResult SoundMediaHandler::getSoundEqualizerBands(int16 &count, uint32 *frequencies) {
	if (host().version() < kVersion4_12)
		return kBadComponentSelector;

	if (!_output->spectrumOn()) {
		count = 0;
		return kNoErr;
	}

	Common::Array<uint32> bands;
	const int32 error = _output->spectrumBands(bands);
	if (error != 0)
		return error;

	const int16 room = count;
	count = (int16)bands.size();
	if (room < count)
		return kParamErr;

	for (uint i = 0; i < bands.size(); i++)
		frequencies[i] = bands[i];

	return kNoErr;
}

ComponentResult SoundMediaHandler::getSoundEqualizerBandLevels(Common::Array<uint8> &levels) {
	levels.clear();
	if (host().version() < kVersion4_12)
		return kBadComponentSelector;

	return _output->spectrumLevels(levels);
}

ComponentResult SoundMediaHandler::setSoundLevelMeteringEnabled(bool enabled) {
	if (host().version() < kVersion4_12)
		return kBadComponentSelector;

	if (_levelMeter == enabled)
		return kNoErr;

	_levelMeter = enabled;
	_output->setLevelMeter(enabled);
	return kNoErr;
}

ComponentResult SoundMediaHandler::getSoundLevelMeteringEnabled(bool &enabled) const {
	if (host().version() < kVersion4_12)
		return kBadComponentSelector;

	enabled = _levelMeter;
	return kNoErr;
}

ComponentResult SoundMediaHandler::getSoundLevelMeterInfo(SoundOutput::LevelMeter &info) {
	if (host().version() < kVersion4_12)
		return kBadComponentSelector;

	return _output->levelMeterInfo(info);
}

ComponentResult SoundMediaHandler::setInputData(int32 inputIndex, const byte *data, uint32 size) {
	switch (inputKindOf(inputIndex)) {
	case kInputVolume: {
		int16 volume = 0x100;
		if (data && size >= sizeof(volume))
			memcpy(&volume, data, sizeof(volume));

		if (_propertyVolume != volume) {
			_propertyVolume = volume;
			updateVolume();
		}

		break;
	}
	case kInputBalance:
		if (data && size >= sizeof(int16)) {
			int16 balance;
			memcpy(&balance, data, sizeof(balance));

			// A value of 0 that follows another one is not applied
			const bool applied = !_hasLocalizationBalance || balance != 0;
			_localizationBalance = balance;
			_hasLocalizationBalance = true;
			if (applied)
				updateVolume();
		} else if (_hasLocalizationBalance) {
			_hasLocalizationBalance = false;
			updateVolume();
		}

		break;
	default:
		break;
	}

	return kNoErr;
}

ComponentResult SoundMediaHandler::preroll(TimeValue movieTime, Fixed rate) {
	const ComponentResult error = startAtMediaTime(movieTime, rate);

	// From 4.1.2 the movie takes the clock of the sound after the first preparation, and a change
	// of the time base closes the channel of a sound that is not playing: what was prepared is
	// dropped, and the first task of the movie prepares the sound again
	if (!_clockTaken && host().version() >= kVersion4_12) {
		const bool prepared = _schedulingReady;
		flushAll();
		_schedulingReady = prepared;
	}

	_clockTaken = true;
	return error;
}

// The movie was set to another time: the sound starts again there when it plays
void SoundMediaHandler::timeJumped() {
	GenericMediaHandler::timeJumped();
	if (!isInitialized())
		return;

	_callbackState = 0;

	// A loop that starts over goes on with the sound prepared across its end, unless the jump is a
	// seek
	if (_allowLoop && _forward && _rateAbs && _deferredEnd != 0 && _output->oldFramesLeft() <= (uint)_output->getRate() / 20) {
		_loopShift = _started ? _loopShift + _segmentEnd - host().timeBase().getStartTime(_movieScale) : 0;
		_nextBufferStart = _deferredStart;
		_nextBufferEnd = _deferredEnd;
		_deferredStart = 0;
		_deferredEnd = 0;
		for (uint i = 0; i < _plan.size(); i++)
			_plan[i].deferred = false;

		if (!_started)
			feedOutput(playTime(pinnedTime()));

		return;
	}

	flushAll();

	// 4.1.2 and later start the sound again at the next task
	if (_rateAbs && !host().capabilities().has(kCapSoundQueueV4))
		startAtMediaTime(pinnedTime(), _forward ? _rateAbs : -_rateAbs);
}

ComponentResult SoundMediaHandler::setRate(Fixed rate) {
	const ComponentResult error = GenericMediaHandler::setRate(rate);
	if (!isInitialized())
		return error;

	// 5.02: the same rate again changes nothing
	if (host().capabilities().has(kCapOffsetTimeBases)) {
		if (_lastRate == rate)
			return error;

		_lastRate = rate;
	}

	const Fixed rateAbs = rate < 0 ? -rate : rate;
	const bool forward = rate >= 0;

	// A turn of the direction and a stop drop what is queued. Another rate in the same direction
	// changes the pitch of the sound that plays, and the sound that waits is made for it when it
	// comes due.
	if (!(_forward == forward && rateAbs)) {
		flushAll();
	} else if (_started && _rateAbs != rateAbs) {
		_anchor += ticksOf(_output->retune(_rateAbs, rateAbs));
	}

	_forward = forward;
	recomputeBounds();
	_lookahead = fixMul(rateAbs ? rateAbs : 0x10000, _preferredQueue);

	// 4.1.2: the sound starts only while the time of the clock is in the range of the segment. The
	// original compares the upper half of the 64 bit time with the start of the range and the lower
	// half with its end.
	bool insideSegment = true;
	if (host().capabilities().has(kCapSoundQueueV4)) {
		TimeRecord record;
		host().timeBase().status(&record);
		const int64 time = convertTimeScale(record.value, record.scale, _movieScale);
		const int32 high = (int32)(time >> 32);
		const uint32 low = (uint32)time;
		insideSegment = high >= _boundsStart && low <= (uint32)_boundsEnd;
	}

	if (insideSegment && !_rateAbs && rateAbs && !_schedulingReady) {
		_rateAbs = rateAbs;
		startAtMediaTime(pinnedTime(), forward ? rateAbs : -rateAbs);
	}

	_rateAbs = rateAbs;
	return error;
}

ComponentResult SoundMediaHandler::task(uint32 flags, TimeValue movieTime, uint32 &result) {
	_taskTime = movieTime;
	return GenericMediaHandler::task(flags, movieTime, result);
}

ComponentID SoundMediaHandler::offeredClock() const {
	if (!_clock || !isInitialized())
		return 0;

	return host().components().findNext(0, ComponentDescription(kClockComponentType, kClockSound, 0));
}

ComponentResult SoundMediaHandler::startAtMediaTime(TimeValue mediaTime, Fixed rate) {
	if (_segmentStart < 0 || _volume <= 0) {
		flushAll();
		_requested = -1;
		return kNoErr;
	}

	flushAll();
	_requested = mediaTime;
	_forward = rate >= 0;
	if (_requested < _segmentStart)
		_requested = _segmentStart;

	if (_requested > _segmentEnd)
		_requested = _segmentEnd;

	const Fixed ticksPerSecond = fixMul(_movieScale, rate);
	const Fixed signedRate = _forward ? ticksPerSecond : -ticksPerSecond;
	const TimeValue scheduleDuration = fixMul(signedRate, kPrimingSeconds);

	TimeValue rangeStart = mediaTime;
	TimeValue rangeEnd;
	if (rate < 0) {
		rangeStart = mediaTime - scheduleDuration;
		if (rangeStart < 0)
			rangeStart = 0;

		rangeEnd = mediaTime;
	} else {
		rangeEnd = scheduleDuration + mediaTime;
		if (rangeEnd > _segmentEnd)
			rangeEnd = _segmentEnd;
	}

	if (hasPlayableEdit(rangeStart, rangeEnd - rangeStart))
		scheduleSamples(_requested, scheduleDuration);
	else
		_requested = -1;

	_schedulingReady = true;
	return kNoErr;
}

// The walk of the edits

// The edit that a movie time is in, counted from 1, and what it plays
bool SoundMediaHandler::findEdit(TimeValue movieTime, int &index, TimeValue &editStart, TimeValue &editDuration, TimeValue &mediaTime, TimeValue &mediaSpan,
		Fixed &rate) const {
	const EditMap &edits = host().edits();
	const int found = edits.editIndexAt(movieTime);
	if (found < 0)
		return false;

	const Edit &edit = edits.edit(found);
	index = found + 1;
	editStart = edit.movieStart;
	editDuration = edit.duration;
	mediaTime = edit.mediaTime;
	mediaSpan = edits.movieToMediaDuration(edit.duration, edit.rate);
	rate = edit.rate;
	return true;
}

bool SoundMediaHandler::chunkLayout(uint32 index, ChunkInfo &chunk, SoundLayout &layout) const {
	SampleSource &samples = host().samples();
	if (!samples.chunk(index, chunk))
		return false;

	const Common::Array<SampleDescription> &descriptions = samples.table().descriptions;
	if (chunk.descriptionId < 1 || chunk.descriptionId > descriptions.size())
		return false;

	if (!layout.setFromDescription(descriptions[chunk.descriptionId - 1]))
		return false;

	// What a release has no decompressor for is not played
	if ((layout.format == kSoundFormatMsAdpcm || layout.format == kSoundFormatImaWav) && host().version() < kVersion4_12)
		return false;

	if ((layout.format == kSoundFormatQdm2 || layout.isMp3()) && host().version() < kVersion4_12)
		return false;

	// The samples of a track with variable compression are groups of packets (or packets of any
	// size), which 4.1.2 and 5.02 play and 3.0 does not
	if (layout.grouped || layout.variablePackets) {
		if (host().version() < kVersion4_12)
			return false;

		return framesOfGroups(chunk);
	}

	return true;
}

// The sample tables of a track with variable compression count groups of packets and give the
// duration of each in frames. The chunk is turned into a chunk of frames: it starts at the media
// time of its first group and has the frames that the durations of its groups add up to.
bool SoundMediaHandler::framesOfGroups(ChunkInfo &chunk) const {
	SampleSource &samples = host().samples();
	const uint32 last = MIN<uint32>(chunk.firstSample + chunk.sampleCount, samples.sampleCount());
	TimeValue start = 0;
	TimeValue duration = 0;
	if (last <= chunk.firstSample || !samples.sampleTiming(chunk.firstSample, start, duration))
		return false;

	TimeValue end = start;
	if (samples.sampleTiming(last, end, duration)) {
		// the time of the group after the chunk
	} else if (samples.sampleTiming(last - 1, end, duration)) {
		end += duration;
	} else {
		return false;
	}

	if (end <= start)
		return false;

	chunk.firstSample = (uint32)start;
	chunk.sampleCount = (uint32)(end - start);
	return true;
}

// The sample that a media time is in, taken back to the start of its packet, and the chunk that
// holds it
bool SoundMediaHandler::locateSample(TimeValue mediaTime, uint32 &sample, ChunkInfo &chunk) const {
	SampleSource &samples = host().samples();
	uint32 found = 0;
	if (!samples.sampleAtTime(mediaTime, found))
		return false;

	ChunkInfo holder;
	if (!samples.chunkOfSample(found, holder))
		return false;

	SoundLayout layout;
	if (!chunkLayout(holder.index, holder, layout))
		return false;

	if (layout.grouped || layout.variablePackets) {
		// the position is a frame of the chunk, taken back to the start of its packet
		chunk = holder;
		const uint32 inChunk = (uint32)mediaTime - holder.firstSample;
		sample = holder.firstSample + inChunk - inChunk % layout.framesPerPacket;
		return (uint32)mediaTime >= holder.firstSample && inChunk < holder.sampleCount;
	}

	if (layout.framesPerPacket > 1)
		found -= found % layout.framesPerPacket;

	if (!samples.chunkOfSample(found, chunk))
		return false;

	sample = found;
	return true;
}

// The media time at which a run of frames of a chunk ends: where the frame after it starts, and
// where the last frame of the media starts when there is none
TimeValue SoundMediaHandler::runEndTime(const ChunkInfo &chunk, uint32 offset, uint32 count) const {
	SampleSource &samples = host().samples();

	// the frames of a chunk of groups are media times
	ChunkInfo same;
	SoundLayout layout;
	if (chunkLayout(chunk.index, same, layout) && (layout.grouped || layout.variablePackets))
		return (TimeValue)(chunk.firstSample + offset + count);

	const uint32 after = chunk.firstSample + offset + count;
	TimeValue start = 0;
	TimeValue duration = 0;
	if (!samples.sampleTiming(after, start, duration) && after > 0)
		samples.sampleTiming(after - 1, start, duration);

	return start;
}

void SoundMediaHandler::appendEntry(const ChunkInfo &chunk, uint32 offset, uint32 count, TimeValue start, TimeValue end, bool deferred) {
	Entry entry;
	entry.start = start;
	entry.end = end;
	entry.chunk = chunk.index;
	entry.offset = _forward ? offset : chunk.sampleCount - count - offset;
	entry.count = count;
	entry.editRate = _cursor.editRate;
	entry.deferred = deferred;
	_plan.push_back(entry);

	if (deferred) {
		if (_deferredEnd == 0)
			_deferredStart = start;

		_deferredEnd = end;
		return;
	}

	_nextBufferEnd = end;
	if (_nextBufferStart > start)
		_nextBufferStart = start;
}

void SoundMediaHandler::scheduleSamples(TimeValue mediaStart, TimeValue duration) {
	if (!duration)
		return;

	if (_forward)
		scheduleForward(mediaStart, duration);
	else
		scheduleBackward(mediaStart, duration);
}

// Walk the edits forward from a time for a stretch of time: one entry for the part of every chunk
// that plays
void SoundMediaHandler::scheduleForward(TimeValue mediaStart, TimeValue duration) {
	TimeValue endTime = mediaStart + duration;
	bool followsFirstChunk;
	bool deferred = false;
	uint32 sampleOffset = 0;
	uint32 sampleCount = 0;
	SampleSource &samples = host().samples();

	// What is prepared across the end of a loop goes on from where it stopped, one chunk at a time
	if (_callbackState) {
		if (_callbackState >= mediaStart)
			return;

		mediaStart = _callbackState;
		deferred = true;
		endTime = duration + host().timeBase().getStartTime(_movieScale);
		if (mediaStart >= endTime)
			return;

		if (endTime > _callbackState)
			endTime = _callbackState;
	}

	if (_cursor.editIndex) {
		followsFirstChunk = true;
	} else {
		followsFirstChunk = false;
		if (_segmentEnd <= mediaStart || _segmentStart - _lookahead > mediaStart) {
			if (!_allowLoop || _segmentEnd > mediaStart)
				return;

			// Past the end of a loop the sound of its next turn is prepared, from the start of the
			// time base
			deferred = true;
			mediaStart = host().timeBase().getStartTime(_movieScale);
			endTime = mediaStart + 1;
		}

		int index = 0;
		TimeValue editStart = 0;
		TimeValue editDuration = 0;
		TimeValue editMedia = 0;
		TimeValue mediaSpan = 0;
		Fixed rate = 0;

		// The edits that show nothing are stepped over while the window reaches past them
		if (endTime > mediaStart) {
			do {
				if (!findEdit(mediaStart, index, editStart, editDuration, editMedia, mediaSpan, rate))
					return;

				_cursor.editIndex = index;
				_cursor.editRate = rate;
				if (editMedia != -1)
					break;

				mediaStart = editStart + editDuration;
			} while (endTime > editStart + editDuration);
		}

		if (editMedia == -1) {
			if (deferred)
				_callbackState = editStart + editDuration;
			else
				_nextBufferEnd = editStart + editDuration;

			_cursor.editIndex = 0;
			return;
		}

		if (editStart + editDuration > _segmentEnd) {
			const TimeValue overshoot = editDuration - _segmentEnd + editStart;
			editDuration -= overshoot;
			mediaSpan -= movieDeltaToMedia(overshoot);
		}

		_cursor.editMovieEnd = editStart + editDuration;
		_cursor.editMovieStart = editStart;
		_cursor.editMediaStart = editMedia;
		const TimeValue mapped = movieDeltaToMedia(mediaStart - editStart);
		editMedia += mapped;

		if (_cursor.lastSampleEnd == mediaStart && _cursor.previousEditIndex == _cursor.editIndex)
			editMedia = _cursor.resumeSample;

		_cursor.samplesRemaining = mediaSpan - mapped;

		uint32 sample = 0;
		ChunkInfo chunk;
		if (!locateSample(editMedia, sample, chunk))
			return;

		sampleOffset = sample - chunk.firstSample;
		sampleCount = chunk.sampleCount - sampleOffset;
		_cursor.chunk = (int32)chunk.index - 1;
	}

	while (_cursor.samplesRemaining > 0) {
		ChunkInfo chunk;
		SoundLayout layout;
		_cursor.chunk++;
		if (!samples.chunk((uint32)_cursor.chunk, chunk)) {
			_cursor.chunk--;
			return;
		}

		if (!chunkLayout(chunk.index, chunk, layout)) {
			_cursor.chunk--;
			return;
		}

		if (followsFirstChunk) {
			sampleOffset = 0;
			sampleCount = chunk.sampleCount;
		}

		const uint32 samplesPerPacket = layout.framesPerPacket;
		bool alignToPacket = false;
		if ((int32)sampleCount > _cursor.samplesRemaining) {
			if ((int32)samplesPerPacket > _cursor.samplesRemaining) {
				_cursor.samplesRemaining = (int32)samplesPerPacket;
				alignToPacket = true;
			}

			sampleCount = (uint32)_cursor.samplesRemaining;
		}

		if (samplesPerPacket > 1) {
			const uint32 partialPacket = sampleCount % samplesPerPacket;
			if (partialPacket) {
				sampleCount -= partialPacket;
				_cursor.samplesRemaining -= (int32)partialPacket;
				alignToPacket = true;
			}
		}

		const bool runEndsEdit = (uint32)_cursor.samplesRemaining == sampleCount;
		_cursor.samplesRemaining -= (int32)sampleCount;

		TimeValue mappedEnd;
		if (!runEndsEdit || alignToPacket) {
			const TimeValue runEnd = runEndTime(chunk, sampleOffset, sampleCount);
			mappedEnd = sampleDeltaToMovie(runEnd - _cursor.editMediaStart) + _cursor.editMovieStart;
			_cursor.lastSampleEnd = mappedEnd;
			_cursor.resumeSample = runEnd;
			_cursor.previousEditIndex = _cursor.editIndex;
		} else {
			_cursor.lastSampleEnd = -1;
			mappedEnd = _cursor.editMovieEnd;
		}

		if (!_cursor.samplesRemaining)
			_cursor.editIndex = 0;

		appendEntry(chunk, sampleOffset, sampleCount, mediaStart, mappedEnd, deferred);
		if (deferred)
			_callbackState = mappedEnd;

		if (endTime <= mappedEnd)
			return;

		followsFirstChunk = true;
		mediaStart = mappedEnd;
	}

	_cursor.editIndex = 0;
}

// The same backward: the times are counted back from the end of the track and the chunks are taken
// from the last to the first
void SoundMediaHandler::scheduleBackward(TimeValue mediaStart, TimeValue duration) {
	const TimeValue endTime = mediaStart - duration;
	bool followsFirstChunk;
	uint32 sampleOffset = 0;
	uint32 sampleCount = 0;
	SampleSource &samples = host().samples();

	if (_cursor.editIndex == 0) {
		followsFirstChunk = false;
		if (_segmentStart >= mediaStart || _segmentEnd + _lookahead < mediaStart)
			return;

		int index = 0;
		TimeValue editStart = 0;
		TimeValue editDuration = 0;
		TimeValue editMedia = 0;
		TimeValue mediaSpan = 0;
		Fixed rate = 0;
		if (!findEdit(mediaStart - 1, index, editStart, editDuration, editMedia, mediaSpan, rate))
			return;

		_cursor.editIndex = index;
		_cursor.editRate = rate;
		if (editMedia == -1) {
			_cursor.editIndex = 0;

			// 3.0 moves the start of the next stretch, later versions its end
			if (host().capabilities().has(kCapSoundQueueV4))
				_nextBufferEnd = _segmentEnd - editStart;
			else
				_nextBufferStart = _segmentEnd - editStart;

			return;
		}

		editStart += editDuration;
		editMedia += mediaSpan;
		if (editStart - editDuration < _segmentStart) {
			const TimeValue clipped = editDuration - editStart + _segmentStart;
			editDuration -= clipped;
			mediaSpan -= movieDeltaToMedia(clipped);
		}

		_cursor.editMovieEnd = editStart - editDuration;
		const TimeValue mapped = movieDeltaToMedia(editStart - mediaStart + 1);
		editMedia -= mapped;
		_cursor.samplesRemaining = mediaSpan - mapped;

		uint32 sample = 0;
		ChunkInfo chunk;
		if (!locateSample(editMedia, sample, chunk))
			return;

		sampleOffset = 0;
		sampleCount = sample - chunk.firstSample;
		_cursor.chunk = (int32)chunk.index + 1;
	} else {
		followsFirstChunk = true;
	}

	while (_cursor.samplesRemaining > 0) {
		ChunkInfo chunk;
		SoundLayout layout;
		_cursor.chunk--;
		if (_cursor.chunk < 0 || !samples.chunk((uint32)_cursor.chunk, chunk)) {
			_cursor.chunk++;
			return;
		}

		if (!chunkLayout(chunk.index, chunk, layout)) {
			_cursor.chunk++;
			return;
		}

		if (followsFirstChunk) {
			sampleOffset = 0;
			sampleCount = chunk.sampleCount;
		}

		const int32 remaining = _cursor.samplesRemaining;
		if (remaining < (int32)sampleCount) {
			sampleOffset = sampleCount - (uint32)remaining;
			sampleCount = (uint32)remaining;
		}

		_cursor.samplesRemaining = remaining - (int32)sampleCount;

		TimeValue mappedEnd;
		if (_cursor.samplesRemaining) {
			mappedEnd = mediaStart - sampleDeltaToMovie((TimeValue)sampleCount);
		} else {
			mappedEnd = _cursor.editMovieEnd;
			_cursor.editIndex = 0;
		}

		appendEntry(chunk, sampleOffset, sampleCount, _segmentEnd - mediaStart, _segmentEnd - mappedEnd, false);

		if (endTime >= mappedEnd)
			return;

		followsFirstChunk = true;
		mediaStart = mappedEnd;
	}

	_cursor.editIndex = 0;
}

// The sound reaches the output

// The packets of a chunk with packets of any size that cover a stretch of its frames: from the one
// that holds the first frame to the one that holds the last, with their bytes counted from the
// start of the chunk
bool SoundMediaHandler::packetRange(const ChunkInfo &chunk, uint32 offset, uint32 count, PacketRange &range) const {
	SampleSource &samples = host().samples();
	ChunkInfo raw;
	if (!samples.chunk(chunk.index, raw))
		return false;

	const TimeValue chunkStart = (TimeValue)chunk.firstSample;
	uint32 first = 0;
	uint32 last = 0;
	TimeValue firstStart = 0;
	TimeValue lastStart = 0;
	TimeValue lastDuration = 0;
	if (!samples.sampleAtTime(chunkStart + (TimeValue)offset, first, &firstStart) ||
			!samples.sampleAtTime(chunkStart + (TimeValue)(offset + count - 1), last, &lastStart, &lastDuration) || last < first || first < raw.firstSample ||
			last >= raw.firstSample + raw.sampleCount)
		return false;

	range.byteOffset = 0;
	for (uint32 i = raw.firstSample; i < first; i++)
		range.byteOffset += samples.sampleSize(i);

	range.byteCount = 0;
	for (uint32 i = first; i <= last; i++)
		range.byteCount += samples.sampleSize(i);

	range.frames = (uint32)(lastStart + lastDuration - firstStart);
	return true;
}

// Turn a stretch of an entry into a piece of the output: decode it and give it the rate that it
// plays at
bool SoundMediaHandler::buildPiece(const Entry &entry, uint32 offset, uint32 count, SoundPiece &piece) {
	ChunkInfo chunk;
	SoundLayout layout;
	if (!chunkLayout(entry.chunk, chunk, layout) || count == 0)
		return false;

	const bool packets = layout.framesPerPacket > 1;
	const bool ofAnySize = layout.variablePackets || layout.grouped;
	const uint32 frames = packets && !ofAnySize ? count - count % layout.framesPerPacket : count;
	if (frames == 0)
		return false;

	SampleSource &samples = host().samples();
	Common::Array<byte> bytes;

	SoundDecoder *decoder = decoderFor(chunk.descriptionId, layout);
	Common::Array<int16> pcm;
	if (ofAnySize) {
		// The packets that hold the frames, from the one that the first frame is in to the one that
		// holds the last, whole. A sound that is turned around has its bytes turned in the chunk
		// as a whole (only MACE), and the packets are found in the table of the chunk as it was
		// before.
		PacketRange range;
		if (!packetRange(chunk, offset, frames, range))
			return false;

		const bool turned = !_forward && layout.isMace();
		if (turned) {
			ChunkInfo raw;
			if (!samples.chunk(chunk.index, raw))
				return false;

			uint32 chunkBytes = 0;
			for (uint32 i = 0; i < raw.sampleCount; i++)
				chunkBytes += samples.sampleSize(raw.firstSample + i);

			if (samples.readChunkBytes(chunk.index, 0, chunkBytes, bytes) != kNoErr || range.byteOffset + range.byteCount > bytes.size())
				return false;

			reverseChunk(bytes, layout);
			decoder->decode(bytes.data() + range.byteOffset, range.frames, pcm);
		} else {
			if (samples.readChunkBytes(chunk.index, range.byteOffset, range.byteCount, bytes) != kNoErr || bytes.size() != range.byteCount)
				return false;

			if (layout.variablePackets)
				decoder->decodePackets(bytes.data(), bytes.size(), pcm);
			else
				decoder->decode(bytes.data(), range.frames, pcm);
		}
	} else if (_forward) {
		const uint32 byteOffset = layout.framesToBytes(offset);
		const uint32 byteCount = layout.framesToBytes(frames);
		if (samples.readChunkBytes(chunk.index, byteOffset, byteCount, bytes) != kNoErr)
			return false;

		decoder->decode(bytes.data(), frames, pcm);
	} else {
		// The chunk is turned around as a whole, and the frames of the entry are counted in the
		// turned data
		const uint32 chunkBytes = layout.framesToBytes(chunk.sampleCount);
		if (samples.readChunkBytes(chunk.index, 0, chunkBytes, bytes) != kNoErr)
			return false;

		reverseChunk(bytes, layout);
		decoder->decode(bytes.data() + layout.framesToBytes(offset), frames, pcm);
	}

	// The rate of the sound at the output: the rate of the edit times the rate of play, applied to
	// the frame rate of the description
	EntryRates rates;
	if (!entryRates(entry.editRate, _rateAbs, layout.rate16, rates))
		return false;

	// The expansion of a track of variable compression leaves as 16 bit numbers: the signed byte
	// in both halves of the word
	if (layout.grouped) {
		for (uint i = 0; i < pcm.size(); i++) {
			const uint8 signedByte = (uint8)(pcm[i] ^ 0x80);
			pcm[i] = (int16)(uint16)((signedByte << 8) | signedByte);
		}
	}

	piece.channels = layout.channels;
	piece.sampleBits = layout.grouped ? 16 : layout.decodedBits();
	piece.pcm.swap(pcm);
	piece.rate16 = rates.rate16;
	piece.rate = rates.rate16 >> 16;
	piece.rateMultiplier = rates.multiplier;
	piece.editRate = entry.editRate;
	piece.sourceRate16 = layout.rate16;
	return true;
}

void SoundMediaHandler::giveToOutput(const Entry &entry, uint32 offset, uint32 count, TimeValue start, bool contiguous) {
	SoundPiece piece;
	if (!buildPiece(entry, offset, count, piece))
		return;

	piece.contiguous = contiguous;
	piece.afterLoop = entry.deferred;
	piece.startMicros = contiguous ? 0 : microsOf(start + _loopShift - _anchor);
	_output->queue(piece);
}

// Hand the entries that wait to the output. The first one of a sound waits for the time of the
// movie to reach its start; when that time is past (the movie started a few ticks ago) the frames
// of the time that went by are cut from its start.
void SoundMediaHandler::feedOutput(TimeValue now) {
	if (!_started) {
		// What is over is not played, and the next turn of a loop waits for the movie to start over
		while (!_plan.empty() && !_plan[0].deferred && _plan[0].end <= now && _plan[0].start != now)
			_plan.remove_at(0);

		if (_plan.empty()) {
			_nextBufferStart = _segmentEnd;
			return;
		}

		if (_plan[0].deferred)
			return;

		const Entry head = _plan[0];
		_plan.remove_at(0);

		uint32 offset = head.offset;
		uint32 count = head.count;
		TimeValue start = head.start;
		if (now > head.start) {
			ChunkInfo chunk;
			SoundLayout layout;
			if (chunkLayout(head.chunk, chunk, layout)) {
				const TimeScale soundScale = (TimeScale)fixedMulDivToInt(layout.rate16 >> 16, (uint32)head.editRate);
				const int64 left = convertTimeScale(head.end - now, _movieScale, soundScale);
				const uint32 remaining = (uint32)CLIP<int64>(left, 0, count);
				offset += count - remaining;
				count = remaining;
			}

			start = now;
		}

		_anchor = now;
		_started = true;
		_haveLast = true;
		_lastEnd = head.end;
		giveToOutput(head, offset, count, start, false);
	}

	for (uint i = 0; i < _plan.size(); i++) {
		const Entry &entry = _plan[i];
		// The next turn of a loop goes on from the end of the sound that plays
		const bool contiguous = _haveLast && (entry.start == _lastEnd || entry.deferred);
		giveToOutput(entry, entry.offset, entry.count, entry.start, contiguous);
		_haveLast = true;
		_lastEnd = entry.end;
	}

	_plan.clear();
}

// What the movie asks of the handler at every task: keep the sound queued ahead of the time
ComponentResult SoundMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;

	const bool live = host().version() >= kVersion4_12;
	const TimeValue taskNow = live ? unpinnedTime() : _taskTime;
	if (_segmentStart < 0)
		return kNoErr;

	if (!(_volume > 0 && _rateAbs && taskNow >= _boundsStart && taskNow <= _boundsEnd))
		return kNoErr;

	_schedulingReady = false;
	TimeValue now = playTime(live ? unpinnedTime() : pinnedTime());

	// The time base has to be in its range for the sound to start (4.1.2)
	const int16 outOfRange = kTimeBaseBeforeStartTime | kTimeBaseAfterStopTime;
	const bool timeBaseRunning = !host().capabilities().has(kCapSoundQueueV4) || !(host().timeBase().status() & outOfRange);

	if (!_started && now >= _nextBufferStart && timeBaseRunning)
		feedOutput(now);

	TimeValue queuedEnd = _nextBufferEnd;
	TimeValue window = _lookahead;
	if (now < queuedEnd - window)
		return kNoErr;

	if (now > queuedEnd) {
		_cursor.editIndex = 0;
	} else {
		window += now - queuedEnd;
		now = _nextBufferEnd;
	}

	scheduleSamples(_forward ? now : _segmentEnd - now, window);

	if (_started) {
		feedOutput(now);
	} else if (timeBaseRunning) {
		const TimeValue timeNow = playTime(pinnedTime());
		feedOutput(timeNow);
	}

	return kNoErr;
}

MediaHandlerComponent *createSoundHandlerComponent(const MediaServices &services) {
	return new SoundHandlerComponent(services.soundClock);
}

} // End of namespace QuickTimeModern
