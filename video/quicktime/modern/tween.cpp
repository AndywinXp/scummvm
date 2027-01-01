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

#include "video/quicktime/modern/tween.h"

#include "common/compression/deflate.h"
#include "common/endian.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

typedef QuickTime::AtomContainer::Atom Atom;

const OSType kTagInput = 0x0000696E;        // '\0\0in', an input of the input map
const OSType kTagSubInput = MKTAG('s', 'u', 'b', 'i');
const OSType kTagReference = MKTAG('s', 's', 'r', 'c');
const OSType kTagTween = MKTAG('t', 'w', 'e', 'n');
const OSType kTagSequenceEntry = MKTAG('s', 'e', 'q', 'e');
const OSType kTagDuration = MKTAG('t', 'w', 'd', 'u');
const OSType kTagStep = MKTAG('s', 't', 'e', 'p');
const OSType kCompressorZlib = MKTAG('z', 'l', 'i', 'b');

// The most that a sample of tweens is allowed to expand to
const unsigned long kMaxExpandedSize = 16 * 1024 * 1024;

// The error of an atom that has children when its data is asked for
const ComponentResult kAtomHasChildren = -2102;

// A steps of a tween track is a thirtieth of a second; the times are rounded down to a multiple of
// 30 of the units of the media, which is what the track does whatever its time scale is
const int kStepsPerSecond = 30;

class TweenHandlerComponent : public MediaHandlerComponent {
public:
	MediaHandler *createHandler() override { return new TweenMediaHandler(); }
};

// The id of the tween of an input: the sub input atom holds it as a 32 bit number
int32 tweenIdOfInput(const QuickTime::AtomContainer &inputs, Atom subInput) {
	uint32 size = 0;
	const byte *data = inputs.dataOf(subInput, size);
	return data && size >= 4 ? (int32)READ_BE_UINT32(data) : 0;
}

} // End of anonymous namespace

TweenMediaHandler::TweenMediaHandler() : _inputMapDirty(true), _lastMediaTime(-1), _haveSample(false), _sampleTime(0), _sampleDuration(0), _segmentEnd(0),
		_mediaTimeScale(0), _mediaDuration(0) {
}

TweenMediaHandler::~TweenMediaHandler() {
}

ComponentResult TweenMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	// No picture; a task at every time, and the values it makes are sent to other tracks
	setCapabilities(kHandlerNoScheduler | kHandlerWantsTime | kHandlerCanSend, kHandlerNoScheduler | kHandlerWantsTime | kHandlerCanSend);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	_mediaTimeScale = init.mediaTimeScale;
	_mediaDuration = init.mediaDuration;
	_segmentEnd = init.trackDuration;
	_lastMediaTime = -1;
	_inputMapDirty = true;
	return kNoErr;
}

ComponentResult TweenMediaHandler::setActive(bool active) {
	const ComponentResult error = GenericMediaHandler::setActive(active);

	// A movie that was not looked at yet finds the tracks that this one modifies now
	if (active && _inputMapDirty)
		rebuildInputMap();
	else if (!active && _haveSample)
		dropSample();

	return error;
}

void TweenMediaHandler::setActiveSegment(TimeValue start, TimeValue end) {
	_segmentEnd = end;
	GenericMediaHandler::setActiveSegment(start, end);
}

void TweenMediaHandler::trackEdited() {
	_inputMapDirty = true;
	GenericMediaHandler::trackEdited();
}

// The other tracks of the movie are all there when the references are looked at: the tracks that
// this one modifies are found now
void TweenMediaHandler::trackReferencesChanged() {
	_inputMapDirty = true;
	if (isInitialized())
		rebuildInputMap();
}

bool TweenMediaHandler::hasCharacteristic(OSType characteristic) const {
	if (GenericMediaHandler::hasCharacteristic(characteristic))
		return true;

	return characteristic == kTagStep && isInitialized() && host().version() >= kVersion4_12;
}

// A step is a thirtieth of the media's second; the time is first brought to a multiple of 30 (and
// not to a multiple of the step, which is what the name suggests)
TimeValue TweenMediaHandler::nextInterestingTime(uint32 flags, TimeValue mediaTime, Fixed rate, TimeValue *duration) const {
	if (!(flags & kNextTimeStep) || !isInitialized() || host().version() < kVersion4_12)
		return GenericMediaHandler::nextInterestingTime(flags, mediaTime, rate, duration);

	if (duration)
		*duration = 0;

	const bool forward = rate >= 0;
	TimeValue step = _mediaTimeScale / kStepsPerSecond;
	if (step == 0)
		step = 1;

	TimeValue stepTime = (mediaTime / kStepsPerSecond) * kStepsPerSecond;
	if (stepTime == mediaTime && (flags & kNextTimeEdgeOK)) {
		if (!forward) {
			stepTime -= step;
			if (stepTime < 0)
				stepTime = 0;
		}

		return stepTime;
	}

	if (!forward) {
		stepTime -= step;
		return stepTime < 0 ? 0 : stepTime;
	}

	stepTime += stepTime == mediaTime ? step : 2 * step;
	return stepTime > _mediaDuration ? _mediaDuration : stepTime;
}

void TweenMediaHandler::dropSample() {
	for (uint i = 0; i < _sources.size(); i++)
		_sources[i].tween.reset();

	_atoms.clear();
	_haveSample = false;
}

void TweenMediaHandler::rebuildInputMap() {
	dropSample();
	_sources.clear();
	_inputMapDirty = false;

	if (isInitialized()) {
		const MovieInfo &movie = host().movieInfo();
		const TrackInfo &mine = host().trackInfo();
		for (uint t = 0; t < movie.tracks.size(); t++) {
			const TrackInfo &other = movie.tracks[t];
			const TrackReference *references = &other != &mine ? other.reference(kTagReference) : nullptr;
			if (!references)
				continue;

			for (uint r = 0; r < references->trackIds.size(); r++) {
				if (references->trackIds[r] != mine.id)
					continue;

				// The inputs are those of the track that refers to this one, in the container that
				// its media keeps
				QuickTime::AtomContainer inputs;
				if (!inputs.load(other.media.inputMap.data(), other.media.inputMap.size()))
					continue;

				const int32 referenceIndex = (int32)r + 1;
				const Atom input = inputs.findChildById(0, kTagInput, referenceIndex);
				if (input) {
					// The input that has the number of the reference: its sub input names the
					// tween, and the first tween is the default
					Source source;
					source.trackId = other.id;
					source.inputIndex = referenceIndex;
					const Atom subInput = inputs.findChildById(input, kTagSubInput, 1);
					source.tweenId = subInput ? tweenIdOfInput(inputs, subInput) : 1;
					_sources.push_back(source);
					continue;
				}

				// There is none: every input with a negative id and a sub input is a modifier of
				// the track
				for (uint index = 1;; index++) {
					int32 inputId = 0;
					const Atom indexed = inputs.findChild(0, kTagInput, index, &inputId);
					if (!indexed)
						break;

					const Atom subInput = inputs.findChildById(indexed, kTagSubInput, 1);
					if (inputId < 0 && subInput) {
						Source source;
						source.trackId = other.id;
						source.inputIndex = inputId;
						source.tweenId = tweenIdOfInput(inputs, subInput);
						_sources.push_back(source);
					}
				}
			}
		}
	}

	// A track that modifies others is tasked before them, so that what it makes is seen in the same
	// task
	if (isInitialized())
		host().setMatrixDirty(!_sources.empty());

	_lastMediaTime = -1;
}

ComponentResult TweenMediaHandler::rebuildTweens() {
	for (uint i = 0; i < _sources.size(); i++) {
		Source &source = _sources[i];
		source.tween.reset();

		const Atom tweenAtom = _atoms.findChildById(0, kTagTween, source.tweenId);
		if (!tweenAtom)
			continue;

		// A tween of entries takes its duration from the tween of its first entry
		Atom parent = tweenAtom;
		const Atom sequenceAtom = _atoms.findChild(tweenAtom, kTagSequenceEntry, 1);
		if (sequenceAtom) {
			uint32 size = 0;
			const byte *entry = _atoms.dataOf(sequenceAtom, size);
			if (!entry || size != 12)
				return entry ? kParamErr : kAtomHasChildren;

			parent = _atoms.findChildById(tweenAtom, kTagTween, (int32)READ_BE_UINT32(entry + 4));
			if (!parent)
				return kParamErr;
		}

		// A tween lasts as long as the sample, unless its atom says how long
		TimeValue duration = _sampleDuration;
		uint32 size = 0;
		const Atom durationAtom = _atoms.findChild(parent, kTagDuration, 1);
		const byte *data = durationAtom ? _atoms.dataOf(durationAtom, size) : nullptr;
		if (data && size == 4)
			duration = (TimeValue)READ_BE_UINT32(data);

		Common::SharedPtr<Tween> tween(new Tween(_atoms, host().version()));
		if (tween->init(tweenAtom, duration) == kNoErr)
			source.tween = tween;
	}

	return kNoErr;
}

// The sample that holds a time: its atoms, expanded when the description of the media names a
// compressor
ComponentResult TweenMediaHandler::loadSample(TimeValue mediaTime) {
	SampleSource &samples = host().samples();
	uint32 sample = 0;
	TimeValue start = 0;
	TimeValue length = 0;
	if (!samples.sampleAtTime(mediaTime, sample, &start, &length))
		return kTimeNotInMedia;

	Common::Array<byte> bytes;
	ComponentResult error = samples.read(sample, bytes);
	if (error != kNoErr)
		return error;

	// The description is a version and the compressor of the samples, which is none for a
	// description that is not long enough to name one
	const SampleDescription *description = samples.description(sample);
	const OSType compressor = description && description->data.size() >= 8 ? READ_BE_UINT32(&description->data[4]) : 0;
	if (compressor) {
		if (compressor != kCompressorZlib)
			return kCantFindHandler;

		if (bytes.size() < 4)
			return kBadPublicMovieAtom;

		// The size that the sample has expanded is as much as the sample says, which a damaged one
		// makes too large
		unsigned long expandedSize = READ_BE_UINT32(bytes.data());
		if (expandedSize > kMaxExpandedSize)
			return kBadPublicMovieAtom;

		Common::Array<byte> expanded;
		expanded.resize(expandedSize);
		if (!Common::inflateZlib(expanded.data(), &expandedSize, bytes.data() + 4, bytes.size() - 4))
			return kCodecBadDataErr;

		bytes = expanded;
		bytes.resize(expandedSize);
	}

	_atoms.load(bytes.data(), bytes.size());
	_sampleTime = start;
	_sampleDuration = length;
	_haveSample = true;
	return kNoErr;
}

// The tracks that took a value from this one are told that there is none any more
void TweenMediaHandler::clearInputs() {
	for (uint i = 0; i < _sources.size(); i++) {
		if (_sources[i].tween) {
			MediaHandler *target = host().trackHandler(_sources[i].trackId);
			if (target)
				target->setInputData(_sources[i].inputIndex, nullptr, 0);
		}
	}
}

void TweenMediaHandler::deliver(const Source &source, const TweenOutput &output) {
	if (output.isEmpty())
		return;

	MediaHandler *target = host().trackHandler(source.trackId);
	if (target)
		target->setInputData(source.inputIndex, output.data(), output.size());
}

ComponentResult TweenMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;
	if (flags & kTaskReportOnly)
		return kNoErr;

	if (_inputMapDirty)
		rebuildInputMap();

	// At the end of the segment the last tick of it is the time
	if (flags & kTaskAtEnd)
		mediaTime = host().movieToMediaTime(_segmentEnd - 1);

	if (mediaTime == -1) {
		if (_lastMediaTime != -1) {
			clearInputs();
			_lastMediaTime = -1;
		}
	} else if (!_sources.empty() && isActive()) {
		if (_lastMediaTime != mediaTime) {
			if (!_haveSample || mediaTime < _sampleTime || _sampleTime + _sampleDuration <= mediaTime) {
				dropSample();
				const ComponentResult error = loadSample(mediaTime);
				if (error != kNoErr)
					return error;

				rebuildTweens();
			}

			TweenOutput output;
			for (uint i = 0; i < _sources.size(); i++) {
				if (_sources[i].tween && _sources[i].tween->doTween(mediaTime - _sampleTime, output) == kNoErr)
					deliver(_sources[i], output);
			}

			_lastMediaTime = mediaTime;
		}

		return kNoErr;
	}

	if (_haveSample)
		dropSample();

	return kNoErr;
}

MediaHandlerComponent *createTweenHandlerComponent(const MediaServices &services) {
	return new TweenHandlerComponent();
}

} // End of namespace QuickTimeModern
