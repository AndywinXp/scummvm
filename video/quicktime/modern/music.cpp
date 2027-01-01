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

#include "video/quicktime/modern/music.h"

#include "audio/mididrv.h"
#include "common/endian.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/edits.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/samples.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const uint32 kEndMarker = 0x60000000;
const uint32 kEarsCharacteristic = MKTAG('e', 'a', 'r', 's');

// How far ahead the pieces are queued: up to this many segments, and a window of 10 seconds of the
// media
const int kQueuedSegments = 7;
const int kWindowSeconds = 10;

// The tune players are given the pieces with these flags: the first one starts at once and looks
// for the difference
const uint32 kStartFlags = kTuneStartNow | kTunePlayDifference;

// The tunes of the media that are kept, so that a piece that comes again is not read again
const uint kCachedTunes = 8;

// The quotient of a product by a number, rounded to the nearest and away from 0 at the half; a
// result that does not fit is the largest or the smallest number
int32 mulDivRounded(int32 value, int32 multiplier, int32 divisor) {
	const int64 product = (int64)value * multiplier;
	if (divisor == 0)
		return product < 0 ? (int32)0x80000000 : 0x7FFFFFFF;

	const bool negative = (product < 0) != (divisor < 0);
	const uint64 magnitude = (uint64)(product < 0 ? -product : product);
	const uint64 divisorMagnitude = (uint64)(divisor < 0 ? -(int64)divisor : (int64)divisor);
	const uint64 quotient = (magnitude + (divisorMagnitude >> 1)) / divisorMagnitude;
	if (quotient >= 0x80000000ull)
		return negative ? (int32)0x80000000 : 0x7FFFFFFF;

	return negative ? -(int32)quotient : (int32)quotient;
}

// A value of one range in another: from a position of the first to a position of the second, or a
// length to a length
int32 mapRange(int32 value, int32 sourceStart, int32 sourceEnd, int32 destinationStart, int32 destinationEnd, bool length) {
	const int32 mapped = mulDivRounded(length ? value : value - sourceStart, destinationEnd - destinationStart, sourceEnd - sourceStart);
	return length ? mapped : mapped + destinationStart;
}

} // End of anonymous namespace

MusicMediaHandler::MusicMediaHandler(const Common::SharedPtr<MusicDevice> &device) : _synth(device), _movieScale(0), _mediaScale(0), _rate(0),
		_prerollWindow(0), _volume(0), _balance(0), _active(false), _queued(false), _segmentsDirty(true), _descriptionsDirty(true), _playTime(0) {
}

MusicMediaHandler::~MusicMediaHandler() {
	// The players give their channels back before the device goes
	_descriptions.clear();
}

ComponentResult MusicMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	// Called at every task, whatever the sample
	setCapabilities(kHandlerNoScheduler, kHandlerNoScheduler);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	_movieScale = init.movieTimeScale;
	_mediaScale = init.mediaTimeScale;
	if (_synth)
		_synth->setRelease(host.version());

	updatePrerollWindow(init.effectiveRate);
	_segmentsDirty = true;
	_descriptionsDirty = true;
	_active = true;
	setVolume(init.volume);
	return kNoErr;
}

bool MusicMediaHandler::hasCharacteristic(OSType characteristic) const {
	return characteristic == kEarsCharacteristic || GenericMediaHandler::hasCharacteristic(characteristic);
}

TimeValue MusicMediaHandler::movieNow() const {
	return host().timeBase().getTime(_movieScale);
}

void MusicMediaHandler::updatePrerollWindow(Fixed rate) {
	_prerollWindow = fixMul(kWindowSeconds * _mediaScale, rate);
}

void MusicMediaHandler::invalidateSegments() {
	_segments.clear();
	_segmentsDirty = true;
}

const Common::Array<MusicMediaHandler::Segment> &MusicMediaHandler::segments() {
	buildSegments();
	return _segments;
}

// Cut the track into the stretches that each play one tune from one position: every edit is cut
// where a sample of the media ends
void MusicMediaHandler::buildSegments() {
	if (!_segmentsDirty || !isInitialized())
		return;

	_segmentsDirty = false;
	_segments.clear();

	const EditMap &edits = host().edits();
	SampleSource &samples = host().samples();

	// What the movie plays of the track: all of it, or the active segment
	TimeValue activeStart;
	TimeValue activeEnd;
	host().activeSegment(activeStart, activeEnd);
	if (activeStart < 0) {
		activeStart = (TimeValue)0x80000000u;
		activeEnd = 0x7FFFFFFF;
	}

	for (uint e = 0; e < edits.count(); e++) {
		const Edit &edit = edits.edit(e);
		const Fixed editRate = edit.rate ? edit.rate : 0x10000;
		TimeValue sourceStart = edit.movieStart;
		TimeValue editDuration = edit.duration;
		TimeValue destinationStart = edit.mediaTime;
		TimeValue editMediaDuration = edits.movieToMediaDuration(editDuration, editRate);
		TimeValue sourceEnd = sourceStart + editDuration;
		TimeValue mediaEditEnd = destinationStart + editMediaDuration;

		// The part of the edit that is inside the active segment
		if (sourceStart < activeStart) {
			if (destinationStart >= 0) {
				destinationStart = mapRange(activeStart, sourceStart, sourceStart + editDuration, destinationStart,
					destinationStart + editMediaDuration, false);
				editMediaDuration = mediaEditEnd - destinationStart;
			}

			sourceStart = activeStart;
			editDuration = sourceEnd - activeStart;
		}

		if (sourceEnd > activeEnd) {
			if (destinationStart >= 0) {
				mediaEditEnd = mapRange(activeEnd, sourceStart, sourceEnd, destinationStart, mediaEditEnd, false);
				editMediaDuration = mediaEditEnd - destinationStart;
			}

			sourceEnd = activeEnd;
			editDuration = activeEnd - sourceStart;
		}

		if (editDuration <= 0 || editMediaDuration <= 0)
			continue;

		Segment segment;
		memset(&segment, 0, sizeof(segment));
		if (destinationStart == -1) {
			// An empty edit: silence
			segment.movieStart = sourceStart;
			segment.movieDuration = editDuration;
			segment.mediaEnd = editMediaDuration;
			segment.mediaEditEnd = editMediaDuration;
			segment.tuneTime = -1;
			segment.rate = 0x10000;
			_segments.push_back(segment);
			continue;
		}

		const TimeValue editSourceStart = sourceStart;
		const TimeValue editMediaStart = destinationStart;
		bool first = true;
		TimeValue mediaNextTime = destinationStart;
		while (mediaEditEnd > destinationStart) {
			// The tune is the sample that the start is in; the piece ends where the sample does or
			// where the edit does
			uint32 sample = 0;
			TimeValue tuneStart = -1;
			TimeValue tuneDuration = 0;
			mediaNextTime = mediaEditEnd;
			if (samples.sampleAtTime(destinationStart, sample, &tuneStart, &tuneDuration)) {
				if (tuneStart + tuneDuration > destinationStart && tuneStart + tuneDuration < mediaEditEnd)
					mediaNextTime = tuneStart + tuneDuration;
			} else {
				tuneStart = -1;
				tuneDuration = 0;
			}

			segment.movieStart = mapRange(destinationStart, editMediaStart, mediaEditEnd, editSourceStart, sourceEnd, false);
			segment.movieDuration = mapRange(mediaNextTime - destinationStart, editMediaStart, mediaEditEnd, editSourceStart, sourceEnd, true);
			segment.mediaStart = destinationStart;
			segment.mediaEnd = mediaNextTime;
			segment.mediaEditEnd = mediaEditEnd;
			segment.mediaEditStart = editMediaStart;
			segment.tuneTime = tuneStart;
			segment.tuneDuration = tuneDuration;
			segment.rate = editRate;
			segment.queueFlags = first ? kTunePlayDifference : 0;
			segment.sampleDescription = tuneStart >= 0 ? samples.descriptionId(sample) : 0;
			segment.queued = false;
			_segments.push_back(segment);

			destinationStart = mediaNextTime;
			first = false;
		}
	}

	// The track is shorter than the movie: silence at the end
	const TimeValue trackDuration = edits.duration();
	const TimeValue gap = host().movieDuration() - trackDuration;
	if (gap > 0 && _movieScale) {
		Segment segment;
		memset(&segment, 0, sizeof(segment));
		segment.movieStart = trackDuration;
		segment.movieDuration = gap;
		segment.mediaEnd = mulDivRounded(gap, _mediaScale, _movieScale);
		segment.tuneTime = -1;
		segment.rate = 0x10000;
		_segments.push_back(segment);
	}
}

int MusicMediaHandler::findSegmentAtTime(TimeValue movieTime) const {
	for (uint i = 0; i < _segments.size(); i++) {
		if (movieTime >= _segments[i].movieStart && movieTime < _segments[i].movieStart + _segments[i].movieDuration)
			return (int)i;
	}

	return -1;
}

bool MusicMediaHandler::refreshPlayers() {
	if (!_descriptionsDirty)
		return true;

	if (!_synth)
		return false;

	const Common::Array<SampleDescription> &descriptions = host().samples().table().descriptions;
	_descriptions.clear();
	_descriptions.resize(descriptions.size());
	for (uint i = 0; i < descriptions.size(); i++) {
		_descriptions[i].player.reset(new TunePlayer(_synth.get()));

		// The data of the description are the flags of the music and then the events of the header
		const Common::Array<byte> &data = descriptions[i].data;
		if (data.size() > 4)
			_descriptions[i].player->setHeader(data.data() + 4, data.size() - 4);
	}

	_descriptionsDirty = false;
	applyVolumeAndBalance();
	return true;
}

void MusicMediaHandler::applyVolumeAndBalance() {
	const bool audible = _volume > 0 && _active;
	for (uint i = 0; i < _descriptions.size(); i++) {
		_descriptions[i].player->setVolume(audible ? _volume : 0);
		_descriptions[i].player->setBalance(audible ? _balance : 0);
	}
}

void MusicMediaHandler::stopPlayers() {
	if (_queued) {
		// The notes are cut off, and the players stop twice as they do for a request to stop and
		// one to unroll
		for (uint i = 0; i < _descriptions.size(); i++) {
			_descriptions[i].player->stop(true);
			_descriptions[i].player->stop(true);
		}

		_queued = false;
		_tunes.clear();
	}

	for (uint i = 0; i < _segments.size(); i++)
		_segments[i].queued = false;
}

const Common::Array<byte> *MusicMediaHandler::loadTune(TimeValue time) {
	for (uint i = 0; i < _tunes.size(); i++) {
		if (_tunes[i].time == time)
			return _tunes[i].data.get();
	}

	SampleSource &samples = host().samples();
	uint32 sample = 0;
	CachedTune tune;
	tune.time = time;
	tune.data.reset(new Common::Array<byte>());
	if (!samples.sampleAtTime(time, sample) || samples.read(sample, *tune.data) != kNoErr)
		return nullptr;

	// A tune ends with the marker, and one that does not gets it
	Common::Array<byte> &bytes = *tune.data;
	if (bytes.size() < 4 || READ_BE_UINT32(bytes.data() + bytes.size() - 4) != kEndMarker) {
		const uint size = bytes.size();
		bytes.resize(size + 4);
		WRITE_BE_UINT32(bytes.data() + size, kEndMarker);
	}

	if (_tunes.size() >= kCachedTunes)
		_tunes.remove_at(0);

	_tunes.push_back(tune);
	return _tunes.back().data.get();
}

// Queue the segments that start from a movie time and are within the window ahead of it into the
// tune players
void MusicMediaHandler::queueSegments(TimeValue movieTime) {
	buildSegments();
	if (_segments.empty() || _descriptions.empty())
		return;

	TunePlayer &first = *_descriptions[0].player;
	if (!first.queueSpots() || (first.queueCount() > 1 && _prerollWindow <= first.queueTime()))
		return;

	int index = findSegmentAtTime(movieTime);
	if (index < 0)
		return;

	TimeValue queueTime = movieTime;
	const TimeValue horizon = movieTime + _prerollWindow;
	int counted = 0;
	for (;;) {
		if (!(horizon > queueTime && (uint)index < _segments.size()))
			return;

		Segment &segment = _segments[index];
		if (!segment.queued && segment.movieDuration > 0) {
			_queued = true;
			const uint32 startFlags = counted == 0 ? kStartFlags : 0;
			const int32 span = segment.mediaEnd - segment.mediaStart;
			const int32 mediaPerMovie = mulDivRounded(_mediaScale, span, _movieScale);
			const Fixed scale = fixDiv(mediaPerMovie, segment.movieDuration);

			const Common::Array<byte> *tune = nullptr;
			uint32 startPosition;
			uint32 stopPosition;
			const Fixed passed = fixMul(queueTime - segment.movieStart, scale);
			if (segment.tuneTime == -1) {
				startPosition = 0;
				stopPosition = (uint32)(span - passed);
			} else {
				tune = loadTune(segment.tuneTime);
				if (!tune)
					return;

				startPosition = (uint32)((segment.mediaStart - segment.tuneTime) + passed);
				stopPosition = (uint32)(segment.mediaEditEnd - segment.tuneTime);
			}

			for (uint d = 0; d < _descriptions.size(); d++) {
				// Each description plays its own tune, and the others play the silence of the same
				// length
				if (segment.sampleDescription == d + 1) {
					_descriptions[d].player->queue(tune ? tune->data() : nullptr, tune ? tune->size() : 0, segment.rate, startPosition, stopPosition,
						startFlags | segment.queueFlags);
				} else {
					_descriptions[d].player->queue(nullptr, 0, segment.rate, 0, stopPosition - startPosition, startFlags | segment.queueFlags);
				}
			}

			// The players start over at the movie time where the first piece starts
			if (startFlags)
				_playTime = movieTime;

			segment.queued = true;
		}

		counted++;
		queueTime = segment.movieStart + segment.movieDuration;
		index++;
		if (counted >= kQueuedSegments)
			return;
	}
}

void MusicMediaHandler::queueFromMovieTime(TimeValue movieTime) {
	if (!_synth)
		return;

	// The track plays forward only
	if (_rate > 0) {
		buildSegments();
		if (refreshPlayers())
			queueSegments(movieTime);
	} else {
		stopPlayers();
	}
}

// Let the time that has gone by since the last call pass in the players: it is the movie time,
// converted to the time scale of the tunes
void MusicMediaHandler::advancePlayers(TimeValue movieTime) {
	const TimeValue delta = movieTime - _playTime;
	if (delta < 0) {
		// The movie went back without saying so
		stopPlayers();
		queueFromMovieTime(movieTime);
		return;
	}

	if (!delta || !_movieScale)
		return;

	_playTime = movieTime;
	const int64 ticks = (int64)delta * _mediaScale * 0x10000 / _movieScale;
	for (uint i = 0; i < _descriptions.size(); i++)
		_descriptions[i].player->advance(ticks);
}

ComponentResult MusicMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;
	if (!_synth)
		return kNoErr;

	const TimeValue now = movieNow();
	queueFromMovieTime(now);
	if (_queued)
		advancePlayers(now);

	return kNoErr;
}

ComponentResult MusicMediaHandler::setActive(bool active) {
	const ComponentResult error = GenericMediaHandler::setActive(active);
	_active = active;
	if (active && _synth) {
		stopPlayers();
		queueFromMovieTime(movieNow());
	}

	applyVolumeAndBalance();
	return error;
}

void MusicMediaHandler::timeJumped() {
	GenericMediaHandler::timeJumped();
	stopPlayers();
	queueFromMovieTime(movieNow());
}

ComponentResult MusicMediaHandler::setRate(Fixed rate) {
	const ComponentResult error = GenericMediaHandler::setRate(rate);
	updatePrerollWindow(rate);

	// The notes stop when the movie stops or turns around
	if ((_rate > 0 && rate <= 0) || (_rate < 0 && rate >= 0))
		stopPlayers();

	_rate = rate;
	queueFromMovieTime(movieNow());
	return error;
}

ComponentResult MusicMediaHandler::preroll(TimeValue movieTime, Fixed rate) {
	if (!_synth)
		return kNoErr;

	buildSegments();
	refreshPlayers();
	applyVolumeAndBalance();
	return kNoErr;
}

ComponentResult MusicMediaHandler::tunePlayerFor(int32 sampleDescription, TunePlayer *&player) {
	player = nullptr;

	const ComponentResult error = preroll(0, 0x10000);
	if (error != kNoErr)
		return error;

	if (sampleDescription < 1 || (uint)sampleDescription > host().samples().table().descriptions.size())
		return kParamErr;

	// Without a device there are no players, and the notes have nowhere to go
	if (!_synth || (uint)sampleDescription > _descriptions.size())
		return kNoErr;

	player = _descriptions[sampleDescription - 1].player.get();
	return kNoErr;
}

void MusicMediaHandler::setActiveSegment(TimeValue start, TimeValue end) {
	GenericMediaHandler::setActiveSegment(start, end);
	stopPlayers();
	invalidateSegments();
	queueFromMovieTime(movieNow());
}

void MusicMediaHandler::trackEdited() {
	GenericMediaHandler::trackEdited();
	stopPlayers();
	invalidateSegments();
	_descriptionsDirty = true;
	queueFromMovieTime(movieNow());
}

void MusicMediaHandler::setVolume(int16 volume) {
	_volume = (Fixed)(((uint32)(int32)volume << 8) | (uint8)volume);
	applyVolumeAndBalance();
}

void MusicMediaHandler::setBalance(int16 balance) {
	if (balance < -128 || balance > 128)
		return;

	if (_balance != balance) {
		_balance = balance;
		for (uint i = 0; i < _descriptions.size(); i++)
			_descriptions[i].player->setBalance(balance);
	}
}

MusicHandlerComponent::MusicHandlerComponent(MusicOutput *output, DisposeAfterUse::Flag dispose) {
	if (output)
		_synth.reset(new GeneralMidiSynth(output, dispose));
}

MusicHandlerComponent::MusicHandlerComponent(MusicDevice *device) : _synth(device) {
}

// The one place that picks the output: the host's MIDI device, or none.
MusicOutput *createMusicOutput(const MediaServices &services) {
	if (services.midi)
		return new MidiDriverOutput(services.midi);

	return nullptr;
}

MediaHandler *MusicHandlerComponent::createHandler() {
	return new MusicMediaHandler(_synth);
}

MediaHandlerComponent *createMusicHandlerComponent(const MediaServices &services) {
	return new MusicHandlerComponent(createMusicDevice(services, services.version));
}

} // End of namespace QuickTimeModern
