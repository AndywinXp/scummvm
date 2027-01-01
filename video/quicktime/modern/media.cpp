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

#include "video/quicktime/modern/media.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie_media.h"
#include "video/quicktime/modern/mpeg_media.h"
#include "video/quicktime/modern/music.h"
#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/text.h"
#include "video/quicktime/modern/timecode.h"
#include "video/quicktime/modern/tween.h"
#include "video/quicktime/modern/video.h"
#include "video/quicktime/modern/vr_handler.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The description of the sample at a media time, 0 when no sample is there
uint32 descriptionIdAt(const SampleSource &samples, TimeValue mediaTime) {
	uint32 sample = 0;
	return samples.sampleAtTime(mediaTime, sample) ? samples.descriptionId(sample) : 0;
}

// The depth that the picture of a codec has in the buffer that the codec keeps for the frames that
// depend on the ones before: the pictures of these codecs are kept in words of 15 bits whatever the
// depth of the description says
bool keepsWordsOf15Bits(OSType format) {
	switch (format) {
	case MKTAG('c', 'v', 'i', 'd'):
	case MKTAG('r', 'p', 'z', 'a'):
	case MKTAG('s', 'm', 'c', ' '):
	case MKTAG('f', 'l', 'i', 'c'):
	case MKTAG('S', 'V', 'Q', '1'):
	case MKTAG('m', 's', 'v', 'c'):
	case MKTAG('C', 'R', 'A', 'M'):
	case MKTAG('W', 'H', 'A', 'M'):
		return true;
	default:
		return false;
	}
}

// The pictures that a track gives to the sprites of another are made in a buffer of its own, in the
// depth that its pictures have and in the pixel order that the sprites take: alpha first. A track
// that has frames that depend on the ones before gives the picture that the codec keeps, which
// the sprites then take as it is.
Graphics::PixelFormat feedFormat(const Compositor &compositor, const SampleDescription *description, bool keyFramesOnly) {
	Graphics::PixelFormat format = compositor.display().frameFormat();

	// A display of 256 colours gets the words of the pictures of 16 bits as they are, the words that
	// the codecs that keep them in words give, and the indices of the others
	if (compositor.display().isIndexed()) {
		if (description && description->kind == kMediaVideo) {
			const uint16 depth = description->video.depth;
			const bool indexedWords = description->format == MKTAG('s', 'm', 'c', ' ') || description->format == MKTAG('f', 'l', 'i', 'c');
			if (depth == 16 || (!keyFramesOnly && keepsWordsOf15Bits(description->format) && (depth > 8 || indexedWords)))
				pixelFormatOfTag(kPixel16LE555, format);
		}

		return format;
	}

	DescriptionPalette palette;
	if (description && description->kind == kMediaVideo) {
		uint16 depth = description->video.depth;
		// Apple Graphics and the animation codec of Autodesk keep their pictures in words even when the data are
		// indices; Microsoft Video 1 keeps indices
		const bool indexedWords = description->format == MKTAG('s', 'm', 'c', ' ') || description->format == MKTAG('f', 'l', 'i', 'c');
		if (!keyFramesOnly && keepsWordsOf15Bits(description->format) && (depth > 8 || indexedWords))
			depth = 16;

		if (depth == 16)
			pixelFormatOfTag(kPixel16LE555, format);
		else if (depth == 24)
			pixelFormatOfTag(kPixel24RGB, format);
		else if (depth == 8 && descriptionPalette(*description, palette) && palette.colors > 0)
			format = Graphics::PixelFormat::createFormatCLUT8();

		if (format != compositor.display().frameFormat())
			return format;
	}

	if (format.bytesPerPixel != 4)
		return format;

	pixelFormatOfTag(kPixel32ARGB, format);
	return format;
}

} // End of anonymous namespace

bool matrixNeedsGeneralTransform(const Matrix &matrix) {
	switch (matrixType(matrix)) {
	case kMatrixIdentity:
	case kMatrixTranslate:
		return false;
	case kMatrixScale:
	case kMatrixScaleTranslate:
		return matrix.m[0][0] < 0 || matrix.m[1][1] < 0;
	default:
		return true;
	}
}

bool isTrackOpaque(const GraphicsMode &mode, bool hasMatte) {
	if (hasMatte)
		return false;

	const uint32 plain = mode.mode & ~(uint32)kModeDitherCopy;
	return plain == kModeSrcCopy || plain == kModeNotSrcCopy;
}

bool needsOffscreenLayer(const CompositionFacts &facts) {
	const uint32 caps = facts.capabilities;
	if (!(caps & kHandlerHasSpatial))
		return false;

	const bool cannotDrawMatrix = facts.matrixIsGeneral && !(caps & kHandlerCanHandleComplexMatrix);
	if ((caps & kHandlerNeedsBuffer) || cannotDrawMatrix)
		return true;

	GraphicsMode mode;
	mode.mode = facts.graphicsMode;
	if (isTrackOpaque(mode, facts.hasMatte))
		return false;

	// Modes whose low six bits are 0 are the plain copies; the alpha modes are not told apart from
	// them
	const bool drawsMode = (caps & kHandlerCanTransferMode) != 0 || (facts.graphicsMode & 0x3F) == 0;
	const bool drawsMatte = !facts.hasMatte || (caps & kHandlerCanMatte) != 0;
	return !(drawsMode && drawsMatte);
}

namespace {

// The times of the edits are 32 bit numbers that wrap, like the ones of the toolbox
TimeValue add32(TimeValue a, TimeValue b) {
	return (TimeValue)((uint32)a + (uint32)b);
}

TimeValue sub32(TimeValue a, TimeValue b) {
	return (TimeValue)((uint32)a - (uint32)b);
}

// The number of the sample that a media time is in, -1 when there is none: the times that are in
// the same sample show the same picture
int32 sampleNumberAt(const MediaHandler &media, TimeValue mediaTime) {
	uint32 sample = 0;
	return media.sampleAtMediaTime(mediaTime, sample, nullptr, nullptr) ? (int32)sample : -1;
}

// The search of the next interesting time through the edits of a track: for each edit, from the one
// that the search starts in, the media is asked where its next sample (or key frame) starts, and
// the answer is brought to the time of the movie through the edit
class EditSearch {
public:
	EditSearch(const EditMap &edits, const MediaHandler &media, uint32 flags, Fixed rate, TimeValue startTime, TimeValue comparisonTime) :
			_edits(edits), _media(media), _flags(flags), _rate(rate), _forward(rate >= 0), _startTime(startTime), _comparisonTime(comparisonTime),
			_edgeOK((flags & kNextTimeEdgeOK) != 0), _lookBackAgain(false), _searchTime(startTime), _initialMediaTime(-2) {
	}

	TimeValue run();

private:
	enum Outcome {
		kNextEdit, // nothing in this edit: go on to the next one
		kAnswer,   // the time is found
		kGiveUp    // the media does not know the search: there is no answer
	};

	Outcome searchSamples(const Edit &edit, TimeValue &answer);
	TimeValue stepOffRounding(TimeValue result, TimeValue currentMediaTime, TimeValue nextMediaTime) const;

	const EditMap &_edits;
	const MediaHandler &_media;
	const uint32 _flags;
	const Fixed _rate;
	const bool _forward;
	const TimeValue _startTime;
	const TimeValue _comparisonTime;
	bool _edgeOK;        // a time that is the start of a sample counts too
	bool _lookBackAgain; // a search back for a key frame is made twice
	TimeValue _searchTime;
	TimeValue _initialMediaTime;
};

TimeValue EditSearch::run() {
	const TimeValue trackDuration = _edits.duration();

	// Going back for a key frame without the edge is made from the edge first, and then from before
	// what that found
	_lookBackAgain = (_flags & kNextTimeSyncSample) != 0 && !_edgeOK && !_forward;
	if (_lookBackAgain)
		_edgeOK = true;

	// The end of the track is where the last edit ends: only the edges of the edits are found there
	if (_startTime == trackDuration) {
		if (_edgeOK && (_flags & kNextTimeTrackEdit))
			return _startTime;

		if (_forward && (!_edgeOK || !(_flags & kNextTimeTrackEdit)))
			return -1;

		_searchTime = _startTime - 1;
		if (!_forward)
			_edgeOK = true;
	}

	int index = _edits.editIndexAt(_searchTime);
	while (index >= 0 && (uint)index < _edits.count()) {
		const Edit &edit = _edits.edit(index);

		if (_flags & kNextTimeTrackEdit) {
			// The edges of the edits: where this one starts, or where it ends going forward
			if (_edgeOK && (!_forward || _searchTime == edit.movieStart))
				return edit.movieStart;

			if (_forward)
				return add32(edit.movieStart, edit.duration);

			index--;
			_edgeOK = true;
			_searchTime = edit.movieStart - 1;
			continue;
		}

		// A gap shows no sample
		if (!edit.isGap()) {
			TimeValue answer = -1;
			const Outcome outcome = searchSamples(edit, answer);
			if (outcome == kAnswer)
				return answer;

			if (outcome == kGiveUp)
				return -1;
		}

		if (_forward) {
			index++;
			_searchTime = add32(edit.movieStart, edit.duration);
		} else {
			index--;
			_searchTime = edit.movieStart - 1;
		}

		_edgeOK = _edgeOK || !(_flags & kNextTimeMediaEdit);
	}

	return _forward ? trackDuration : -1;
}

EditSearch::Outcome EditSearch::searchSamples(const Edit &edit, TimeValue &answer) {
	const TimeValue editStart = edit.movieStart;
	const TimeValue editEnd = add32(editStart, edit.duration);
	TimeValue mediaSpan = _edits.movieToMediaDuration(edit.duration, edit.rate);
	if (mediaSpan == 0)
		mediaSpan = 1;

	// The start of an edit is an interesting time for the samples, the key frames and the steps
	const uint32 sampleSearch = kNextTimeMediaSample | kNextTimeSyncSample | kNextTimeStep;

	for (;;) {
		while (_edgeOK && _searchTime == editStart && (_flags & sampleSearch)) {
			if (!_lookBackAgain) {
				answer = editStart;
				return kAnswer;
			}

			_lookBackAgain = false;
			_searchTime = editStart - 1;
		}

		const TimeValue currentMediaTime = _edits.mediaTimeAt(_searchTime);
		if (_initialMediaTime == -2)
			_initialMediaTime = currentMediaTime;

		const uint32 mediaFlags = (_flags & ~(uint32)kNextTimeEdgeOK) | (_edgeOK ? (uint32)kNextTimeEdgeOK : 0);
		const TimeValue comparisonMediaTime = _edits.mediaTimeAt(_comparisonTime);
		bool known = true;
		const TimeValue nextMediaTime = _media.nextInterestingTimeFrom(mediaFlags, currentMediaTime, _rate, comparisonMediaTime, known);
		if (!known)
			return kGiveUp;

		if (nextMediaTime == -1)
			return kNextEdit;

		// Where the movie shows that sample, and whether this edit does
		TimeValue result;
		bool candidate;
		if (edit.mediaTime <= nextMediaTime) {
			result = add32(editStart, _edits.mediaToMovieDuration(sub32(nextMediaTime, edit.mediaTime), edit.rate));
			candidate = !_forward || add32(edit.mediaTime, mediaSpan) > nextMediaTime;
		} else {
			// The media of the edit starts inside a sample that began before the edit
			TimeValue firstStart = -1;
			TimeValue firstDuration = 0;
			uint32 first = 0;
			if (!_media.sampleAtMediaTime(edit.mediaTime, first, &firstStart, &firstDuration)) {
				firstStart = -1;
				firstDuration = 0;
			}

			result = editStart;
			candidate = (firstStart <= nextMediaTime && add32(firstStart, firstDuration) > nextMediaTime) ||
				(_forward && add32(edit.mediaTime, mediaSpan) > nextMediaTime);
		}

		if (!candidate)
			return kNextEdit;

		if (_lookBackAgain) {
			_lookBackAgain = false;
			_searchTime = result - 1;
			continue;
		}

		result = stepOffRounding(result, currentMediaTime, nextMediaTime);

		if (!_forward || _searchTime <= result) {
			if (result >= editStart && result <= editEnd) {
				answer = result;
				return kAnswer;
			}

			return kNextEdit;
		}

		_edgeOK = false;
		_searchTime++;
	}
}

// The media time of a sample start becomes a time of the movie by a conversion that rounds in one
// direction only, so the time that it gives can still be in the sample before (the time scale of
// the media is the finer one) or already in the one after: the time found is moved to the first
// unit that shows the sample
TimeValue EditSearch::stepOffRounding(TimeValue result, TimeValue currentMediaTime, TimeValue nextMediaTime) const {
	const TimeValue earlier = _forward ? -1 : 1;
	const TimeValue later = -earlier;

	if (_edgeOK) {
		// The start of the sample that the search is in: the time must still be in it
		const int32 currentSample = sampleNumberAt(_media, currentMediaTime);
		if (sampleNumberAt(_media, nextMediaTime) == currentSample && sampleNumberAt(_media, _edits.mediaTimeAt(result)) != currentSample)
			result += earlier;

		return result;
	}

	if (_startTime == result)
		return result + later;

	// The time must show another sample than the one that the search started in
	const int32 initialSample = sampleNumberAt(_media, _initialMediaTime);
	const int32 resultSample = sampleNumberAt(_media, _edits.mediaTimeAt(result));
	if (resultSample == initialSample)
		return result + later;

	int32 distance = (int32)((uint32)result - (uint32)_searchTime);
	if (distance < 0)
		distance = (int32)((uint32)_searchTime - (uint32)result);

	if (sampleNumberAt(_media, nextMediaTime) != resultSample && distance > 1)
		result += earlier;

	return result;
}

} // End of anonymous namespace

TimeValue findNextInterestingMovieTime(const EditMap &edits, const MediaHandler &media, uint32 flags, TimeValue startTime, Fixed rate,
		TimeValue comparisonTime) {
	EditSearch search(edits, media, flags, rate, startTime, comparisonTime);
	return search.run();
}

GenericMediaHandler::GenericMediaHandler() : _host(nullptr), _active(false), _rate(0), _hints(0), _capabilities(0), _activeStart(-1), _activeEnd(0),
		_taskTime(-1), _shownSample(-1), _lastTaskTime(-1), _nextInterestingTime(-1), _needsUpdate(false), _endOfMediaNotified(false), _layer(nullptr),
		_layerSample(-1), _layerIdentity(false), _feedsImages(false), _feedExtraColumns(0), _feedExtraRows(0),
		_consumerSample(0), _consumersKnown(false), _imageSeed(0), _imageWidth(0),
		_imageHeight(0), _hasModifierGraphics(false), _inputMapLoaded(false), _hasModifierMatrix(false), _modifierGeneration(0),
		_hasModifierClip(false), _hasModifierBalance(false), _modifierBalance(0) {
	matrixIdentity(_drawMatrix);
	matrixIdentity(_composeMatrix);
	matrixIdentity(_modifierMatrix);
}

GenericMediaHandler::~GenericMediaHandler() {
	dropLayer();
}

ComponentResult GenericMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	_host = &host;
	_init = init;
	_rate = init.effectiveRate;
	_lastTaskTime = -1;
	_nextInterestingTime = -1;
	return kNoErr;
}

ComponentResult GenericMediaHandler::setActive(bool active) {
	_shownSample = -1;
	_active = active;
	if (active) {
		if (_capabilities & kHandlerHasSpatial)
			_needsUpdate = true;

		if (_host) {
			refreshActiveSegment();

			// A movie that was not looked at yet finds the tracks that this one gives values to now;
			// a track that makes values itself finds the tracks that it modifies by its own
			if (!_consumersKnown && !(_capabilities & kHandlerCanSend))
				findConsumers();
		}
	}

	return kNoErr;
}

ComponentResult GenericMediaHandler::setRate(Fixed rate) {
	if ((_rate >= 0) != (rate >= 0))
		_nextInterestingTime = -1;

	_rate = rate;
	return kNoErr;
}

void GenericMediaHandler::timeJumped() {
	// What is on show stays: a seek inside the sample on show draws nothing
	_lastTaskTime = -1;
	_nextInterestingTime = -1;
}

void GenericMediaHandler::setActiveSegment(TimeValue start, TimeValue end) {
	_activeStart = start;
	_activeEnd = end;
}

void GenericMediaHandler::setPlayHints(uint32 hints, uint32 mask) {
	_hints = (_hints & ~mask) | (hints & mask);
}

void GenericMediaHandler::displayStateChanged(bool matrix, bool clip) {
	if (!(_capabilities & kHandlerHasSpatial))
		return;

	if (matrix || clip)
		_shownSample = -1;

	if (clip)
		_needsUpdate = true;
}

void GenericMediaHandler::graphicsModeChanged() {
	_shownSample = -1;
	_layerSample = -1;
	_needsUpdate = true;
}

void GenericMediaHandler::trackEdited() {
	_nextInterestingTime = -1;
	_lastTaskTime = -1;
	_shownSample = -1;
	if (_active && _host)
		refreshActiveSegment();
}

void GenericMediaHandler::invalidate() {
	_shownSample = -1;
	_layerSample = -1;
	_needsUpdate = true;
}

void GenericMediaHandler::setCapabilities(uint32 flags, uint32 mask) {
	_capabilities = (_capabilities & ~mask) | (flags & mask);
}

void GenericMediaHandler::getTrackOpaque(bool &opaque, bool &usesComposite) const {
	opaque = !_host || isTrackOpaque(_host->graphicsMode(), _host->matte() != nullptr && !_host->matte()->isEmpty());
	usesComposite = false;
}

bool GenericMediaHandler::hasCharacteristic(OSType characteristic) const {
	return characteristic == kVisualCharacteristic && (_capabilities & kHandlerHasSpatial) != 0;
}

int32 GenericMediaHandler::sampleAt(TimeValue mediaTime) const {
	uint32 sample = 0;
	if (!_host || !_host->samples().sampleAtTime(mediaTime, sample))
		return -1;

	return (int32)sample;
}

void GenericMediaHandler::refreshActiveSegment() {
	const EditMap &edits = _host->edits();
	const TimeValue trackDuration = edits.duration();
	TimeValue activeStart = 0;
	TimeValue activeEnd = trackDuration;
	_host->activeSegment(activeStart, activeEnd);
	if (activeStart < 0) {
		activeStart = 0;
		activeEnd = trackDuration;
	}

	if (activeEnd > trackDuration)
		activeEnd = trackDuration;

	TimeValue first = -1;
	TimeValue last = -1;
	if (activeEnd >= activeStart) {
		TimeValue editStart = 0;
		for (uint i = 0; i < edits.count(); i++) {
			const Edit &edit = edits.edit(i);
			TimeValue editDuration = edit.duration;
			if (editStart >= activeEnd)
				break;

			if (!edit.isGap() && !(first < 0 && editStart + editDuration <= activeStart)) {
				if (first < 0) {
					if (editStart < activeStart) {
						editDuration = editStart + editDuration - activeStart;
						editStart = activeStart;
					}

					first = editStart;
				}

				last = editDuration + editStart;
				if (last >= activeEnd) {
					last = activeEnd;
					break;
				}
			}

			editStart += editDuration;
		}
	}

	if (first != _activeStart || last != _activeEnd)
		setActiveSegment(first, last);
}

void GenericMediaHandler::calculateNextInterestingTime(TimeValue trackTime) {
	if (_nextInterestingTime >= 0)
		return;

	TimeValue duration = 0;
	TimeValue time = nextSampleChange(trackTime, _rate, &duration);
	if (time == -1)
		time = _rate < 0 ? _activeStart : _activeEnd;
	else if (_rate < 0)
		time += duration - 1;

	_nextInterestingTime = time;
}

ComponentResult GenericMediaHandler::task(uint32 flags, TimeValue movieTime, uint32 &result) {
	result = 0;
	if (!_host)
		return kNoErr;

	_taskTime = movieTime;

	enum Step {
		kCompare,     // compare the sample of the media time with the one on show
		kServe,       // serve the media whatever the sample
		kLookAhead,   // find out whether the next interesting time has come
		kWaitForTime  // serve only a handler that wants every task
	};

	TimeValue trackTime = movieTime;
	TimeValue mediaTime;
	int32 sample = -1;
	Step step;

	// The track time is mapped again one tick earlier when it is the end of the active segment and
	// has no media
	for (;;) {
		mediaTime = _host->movieToMediaTime(trackTime);

		if (_capabilities & kHandlerNoScheduler) {
			_endOfMediaNotified = false;
			if (mediaTime == -1 && (flags & kTaskAtEnd)) {
				if (_host->version() >= kVersion4_12)
					mediaTime = _host->movieToMediaTime(_host->movieDuration() - 1);
				else
					mediaTime = _host->movieToMediaTime(_activeEnd - 1);
			}

			step = kServe;
			break;
		}

		if (mediaTime == -1) {
			if ((flags & kTaskAtEnd) && _activeEnd == trackTime) {
				_nextInterestingTime = --trackTime;
				continue;
			}

			if (!_endOfMediaNotified) {
				endOfMedia();
				_endOfMediaNotified = true;
			}

			_lastTaskTime = -1;
			_nextInterestingTime = -1;
			return kNoErr;
		}

		_endOfMediaNotified = false;
		sample = sampleAt(mediaTime);
		if (flags & kTaskForce) {
			_needsUpdate = true;
			_shownSample = -1;
		}

		if (_lastTaskTime == -1) {
			_needsUpdate = true;
			step = kCompare;
		} else if (_needsUpdate) {
			_shownSample = -1;
			step = kCompare;
		} else if (trackTime != _lastTaskTime) {
			step = kLookAhead;
		} else {
			step = kWaitForTime;
		}

		break;
	}

	if (step == kLookAhead) {
		calculateNextInterestingTime(trackTime);
		if (_rate < 0)
			step = _nextInterestingTime >= trackTime ? kCompare : kWaitForTime;
		else
			step = _nextInterestingTime <= trackTime ? kCompare : kWaitForTime;
	}

	if (step == kCompare) {
		if (_shownSample == sample) {
			if (!(_capabilities & kHandlerWantsTime))
				return kNoErr;
		} else {
			if (flags & kTaskReportOnly) {
				result |= kResultDue;
				return kNoErr;
			}

			flags |= kTaskForce;
			_nextInterestingTime = -1;
		}
	} else if (step == kWaitForTime) {
		if (!(_capabilities & kHandlerWantsTime))
			return kNoErr;
	}

	const ComponentResult error = serviceMedia(mediaTime, flags, sample, result);
	result &= ~(uint32)kResultAgain;
	if (error != kNoErr)
		_needsUpdate = true;
	else
		_shownSample = sample;

	if ((_capabilities & kHandlerNoScheduler) && !(result & kResultDrew))
		return error;

	_lastTaskTime = trackTime;
	if (_nextInterestingTime < 0)
		calculateNextInterestingTime(trackTime);

	return error;
}

ComponentResult GenericMediaHandler::forceUpdate(TimeValue mediaTime, TimeValue movieTime) {
	if (!_host || !(_capabilities & (kHandlerHasSpatial | kHandlerCanSend)))
		return kNoErr;

	const int32 sample = sampleAt(mediaTime);
	_shownSample = -1;
	_layerSample = -1;

	uint32 result = 0;
	const ComponentResult error = serviceMedia(mediaTime, kTaskForce, sample, result);
	_shownSample = -1;
	return error;
}

ComponentResult GenericMediaHandler::serviceMedia(TimeValue mediaTime, uint32 flags, int32 sample, uint32 &result) {
	// A track that gives values to other tracks gives them its samples in place of showing them
	if (!_consumers.empty() && serveConsumers(mediaTime))
		return kNoErr;

	updateLayer();
	if (!_active || (_capabilities & kHandlerNoIdle))
		return kNoErr;

	// The handler may ask for a second pass after it changed what it needs
	ComponentResult error = kNoErr;
	for (uint pass = 0; pass < 2; pass++) {
		if (_needsUpdate)
			flags |= kTaskForce;

		_needsUpdate = false;
		result = 0;

		Layer *shared = _host->compositor().composite();
		if (!_layer) {
			error = idle(mediaTime, flags, (_capabilities & kHandlerHasSpatial) ? shared : nullptr, result);
		} else {
			bool redrawn = false;
			bool prefilled = false;
			if (_layerSample != sample || (_capabilities & kHandlerNoScheduler)) {
				if (!(flags & kTaskReportOnly)) {
					prefillLayer(shared);
					prefilled = true;
				}

				error = idle(mediaTime, flags, _layer, result);
				redrawn = (result & kResultDrew) != 0;
			} else {
				// What the layer shows is still right: only put it into the movie again
				result = kResultDrew;
			}

			if (!(result & kResultAgain)) {
				if (error == kNoErr && _feedsImages) {
					// The pictures go to the sprites that show them; the track is not put into the movie.
					// A layer that was made ready and not drawn has no picture to give.
					if ((result & kResultDrew) || ((flags & kTaskForce) && !prefilled)) {
						feedImage(sampleAt(mediaTime), redrawn);
						if (!(flags & kTaskReportOnly))
							_layerSample = (_capabilities & (kHandlerNoScheduler | kHandlerWantsTime)) ? -1 : sample;
					}
				} else if (error == kNoErr && ((flags & kTaskForce) || (result & kResultDrew))) {
					GraphicsMode mode = _host->graphicsMode();
					if (_layerIdentity && (_capabilities & kHandlerCanTransferMode))
						mode.mode = kModeDitherCopy;

					composeLayer(*_layer, _composeMatrix, mode, shared);
					if (!(flags & kTaskReportOnly))
						_layerSample = (_capabilities & (kHandlerNoScheduler | kHandlerWantsTime)) ? -1 : sample;
				}

				return error;
			}
		}

		if (!(result & kResultAgain))
			break;

		updateLayer();
	}

	return error;
}

Layer *GenericMediaHandler::drawTarget() {
	updateLayer();
	if (_layer)
		return _layer;

	return (_capabilities & kHandlerHasSpatial) ? _host->compositor().composite() : nullptr;
}

void GenericMediaHandler::composeLayer(const Layer &layer, const Matrix &matrix, const GraphicsMode &mode, Layer *destination) {
	const Common::Rect source(layer.bounds().width(), layer.bounds().height());
	const Matte *matte = _host->matte();
	_host->compositor().draw(layer, source, matrix, _host->displayClip(), matte && !matte->isEmpty() ? matte : nullptr, mode, destination);
}

void GenericMediaHandler::dropLayer() {
	if (_layer && _host)
		_host->compositor().releaseLayer(_layer);

	_layer = nullptr;
	_layerSample = -1;
}

// Decide again whether the track is drawn through a layer, and make or drop the layer
void GenericMediaHandler::updateLayer() {
	const Matrix &display = _host->displayMatrix();
	CompositionFacts facts;
	facts.capabilities = _capabilities;
	facts.matrixIsGeneral = matrixNeedsGeneralTransform(display);
	facts.hasMatte = _host->matte() != nullptr && !_host->matte()->isEmpty();
	facts.graphicsMode = _host->graphicsMode().mode;

	_drawMatrix = display;
	_layerIdentity = false;

	// A track that gives its pictures to the sprites of another draws by itself, whatever it is
	if (!needsOffscreenLayer(facts) && !(_feedsImages && (_capabilities & kHandlerHasSpatial))) {
		dropLayer();
		return;
	}

	// A layer of the size of the track is put into the movie through the whole matrix when the
	// handler cannot draw it or a matte is applied; otherwise the layer is the area of the movie
	// that the track covers, at its place
	const Common::Rect original(0, 0, fixRound(_host->trackInfo().width), fixRound(_host->trackInfo().height));
	Common::Rect natural = original;
	transformRect(display, natural);
	const bool cannotDrawMatrix = facts.matrixIsGeneral && !(_capabilities & kHandlerCanHandleComplexMatrix);
	_layerIdentity = cannotDrawMatrix || facts.hasMatte || _feedsImages;

	Matrix drawMatrix;
	Matrix composeMatrix;
	Common::Rect area;
	if (_layerIdentity) {
		matrixIdentity(drawMatrix);
		composeMatrix = display;
		area = original;
	} else {
		drawMatrix = display;
		matrixTranslate(drawMatrix, -(natural.left << 16), -(natural.top << 16));
		matrixIdentity(composeMatrix);
		matrixTranslate(composeMatrix, natural.left << 16, natural.top << 16);
		area = natural;
	}

	if (area.isEmpty() || !area.isValidRect()) {
		dropLayer();
		return;
	}

	// The pictures that a track gives to the sprites are the whole buffer of its codec, when frames depend on the ones before
	uint16 extraColumns = 0;
	uint16 extraRows = 0;
	const SampleDescription *first = _feedsImages ? _host->samples().description(0) : nullptr;
	bool keyFramesOnly = true;
	for (uint32 i = 0; _feedsImages && i < _host->samples().sampleCount() && keyFramesOnly; i++)
		keyFramesOnly = _host->samples().isSync(i);

	if (_feedsImages && !keyFramesOnly && first && first->kind == kMediaVideo && fixRound(_host->trackInfo().width) == first->video.width &&
			fixRound(_host->trackInfo().height) == first->video.height)
		codecFeedExtension(first->format, _host->version(), first->video.width, first->video.height, extraColumns, extraRows);

	_feedExtraColumns = extraColumns;
	_feedExtraRows = extraRows;
	if (_layer && (_layer->bounds().width() != area.width() + extraColumns || _layer->bounds().height() != area.height() + extraRows))
		dropLayer();

	if (_layer && !matrixEqual(_drawMatrix, drawMatrix))
		_layerSample = -1;

	if (!_layer) {
		Compositor &compositor = _host->compositor();
		_layer = compositor.newLayer(Common::Rect(area.width() + extraColumns, area.height() + extraRows),
			_feedsImages ? feedFormat(compositor, first, keyFramesOnly) : compositor.display().frameFormat());
		if (compositor.display().isIndexed() && _layer->surface().format.bytesPerPixel == 1) {
			_layer->setPalette(compositor.palette(), 256, 0);
		} else if (_layer->surface().format.bytesPerPixel == 1) {
			// the picture of an indexed track keeps its indices, and the colour table of the track
			DescriptionPalette palette;
			if (first && descriptionPalette(*first, palette))
				_layer->setPalette(palette.rgb, palette.colors, first->video.colorTable.seed);
		}
	}

	_layerArea = area;
	_drawMatrix = drawMatrix;
	_composeMatrix = composeMatrix;
}

// A handler that draws over what is behind it is given those pixels first
void GenericMediaHandler::prefillLayer(Layer *destination) {
	const GraphicsMode &mode = _host->graphicsMode();
	const bool wantsBehind = (_capabilities & kHandlerWantsDestinationPixels) != 0 ||
		((_capabilities & kHandlerCanTransferMode) != 0 && (mode.mode & ~(uint32)kModeDitherCopy) != 0);
	if (!wantsBehind || _layerIdentity || !_layer)
		return;

	Compositor &compositor = _host->compositor();
	const Graphics::ManagedSurface &from = destination ? destination->surface() : compositor.surface();
	Common::Rect area = _layerArea;
	area.translate(-compositor.box().left, -compositor.box().top);

	Common::Rect visible = area;
	visible.clip(Common::Rect(from.w, from.h));
	if (visible.isEmpty())
		return;

	_layer->surface().blitFrom(from, visible, Common::Point(visible.left - area.left, visible.top - area.top));
}

Graphics::ManagedSurface &GenericMediaHandler::surfaceOf(Layer *target) const {
	return target ? target->surface() : _host->compositor().surface();
}

Common::Rect GenericMediaHandler::boundsOf(const Layer *target) const {
	if (!target || target == _host->compositor().composite())
		return _host->compositor().box();

	return target->bounds();
}

TimeValue GenericMediaHandler::nextSampleChange(TimeValue startTime, Fixed rate, TimeValue *duration) const {
	if (duration)
		*duration = 0;

	if (!_host)
		return -1;

	const EditMap &edits = _host->edits();
	const TimeValue trackDuration = edits.duration();
	if (startTime < 0 || startTime > trackDuration)
		return -1;

	if ((rate < 0 && startTime == 0) || (rate >= 0 && startTime == trackDuration))
		return -1;

	TimeValue result = nextInEdits(startTime, rate, startTime);
	if (result == -1)
		return -1;

	TimeValue length = 0;
	if (rate < 0) {
		// How long the sample lasts: up to the next change the other way, or to the end of its edit
		TimeValue adjacent = nextInEdits(result, rate, result);
		if (adjacent == -1) {
			TimeValue editStart = 0;
			TimeValue editEnd = trackDuration;
			const int index = edits.editIndexAt(result);
			if (index >= 0) {
				editStart = edits.edit(index).movieStart;
				editEnd = editStart + edits.edit(index).duration;
			}

			adjacent = rate < 0 ? editStart : editEnd;
		}

		length = result - adjacent;
		if (length < 0)
			length = -length;
	}

	if (result == trackDuration)
		return -1;

	if (duration)
		*duration = length;

	return result;
}

TimeValue GenericMediaHandler::nextInEdits(TimeValue startTime, Fixed rate, TimeValue comparisonTime) const {
	return findNextInterestingMovieTime(_host->edits(), *this, kNextTimeMediaSample, startTime, rate, comparisonTime);
}

TimeValue GenericMediaHandler::nextInterestingTime(uint32 flags, TimeValue mediaTime, Fixed rate, TimeValue *duration) const {
	if (duration)
		*duration = 0;

	if (!_host)
		return -1;

	// The media of the track is as long as its header says
	const TimeValue mediaDuration = _init.mediaDuration;
	if (mediaTime < 0 || mediaDuration < mediaTime)
		return -1;

	if (!(flags & kNextTimeEdgeOK)) {
		if ((rate < 0 && mediaTime == 0) || (rate >= 0 && mediaDuration == mediaTime))
			return -1;
	}

	bool known = true;
	const TimeValue result = storageNextTime(flags, mediaTime, rate, mediaTime, known);
	if (!known || result == -1)
		return -1;

	if (duration) {
		// The duration is the distance to the interesting time on the other side
		bool adjacentKnown = true;
		TimeValue adjacent = storageNextTime(flags & ~(uint32)kNextTimeEdgeOK, result, rate, result, adjacentKnown);
		if (!adjacentKnown || adjacent == -1)
			adjacent = rate < 0 ? 0 : mediaDuration;

		TimeValue length = result - adjacent;
		if (length < 0)
			length = adjacent - result;

		*duration = length;
	}

	return result;
}

TimeValue GenericMediaHandler::nextInterestingTimeFrom(uint32 flags, TimeValue mediaTime, Fixed rate, TimeValue comparisonTime, bool &known) const {
	known = true;
	if (!_host)
		return -1;

	// A handler that has steps of its own answers the step search through nextInterestingTime();
	// the tables answer the others
	if (flags & kNextTimeStep)
		return nextInterestingTime(flags, mediaTime, rate, nullptr);

	return storageNextTime(flags, mediaTime, rate, comparisonTime, known);
}

bool GenericMediaHandler::sampleAtMediaTime(TimeValue mediaTime, uint32 &sample, TimeValue *start, TimeValue *duration) const {
	return _host && _host->samples().sampleAtTime(mediaTime, sample, start, duration);
}

// The next interesting time of the tables: the start of a sample, a key frame, or the sample where
// the description changes
TimeValue GenericMediaHandler::storageNextTime(uint32 flags, TimeValue startTime, Fixed rate, TimeValue endTime, bool &known) const {
	known = true;
	const SampleSource &samples = _host->samples();
	const bool forward = rate >= 0;
	bool includeEdge = (flags & kNextTimeEdgeOK) != 0;

	// Only the low byte of the flags names the kind of search, and a step is a search for the next
	// sample
	uint32 search = flags & 0xFF;
	if (flags & kNextTimeStep)
		search |= kNextTimeMediaSample;

	TimeValue interesting = 0;
	uint32 sample = 0;
	TimeValue start = 0;
	TimeValue length = 0;

	if (search & kNextTimeMediaSample) {
		TimeValue searchTime = startTime;
		for (;;) {
			if (!samples.sampleAtTime(searchTime, sample, &start, &length))
				return -1;

			if (includeEdge || forward) {
				interesting = start;
				if ((!includeEdge || start != searchTime) && forward) {
					// There is no time after the last sample
					if (sample + 1 == samples.sampleCount())
						interesting = -1;
					else
						interesting += length;
				}

				return interesting;
			}

			includeEdge = true;
			searchTime = start - 1;
		}
	}

	if (search & kNextTimeSyncSample) {
		TimeValue searchTime = startTime;
		for (;;) {
			if (!samples.sampleAtTime(searchTime, sample, &start, &length))
				return -1;

			int32 rangeStart = 0;
			int32 rangeEnd = 0;
			bool exact = false;
			if (!syncRange(sample + 1, forward, rangeStart, rangeEnd, exact))
				return -1;

			if (!rangeStart)
				rangeStart = rangeEnd;

			if (!rangeEnd)
				rangeEnd = rangeStart;

			if (!rangeStart)
				return -1;

			TimeValue rangeStartTime = 0;
			TimeValue rangeEndTime = 0;
			TimeValue ignored;
			if (!samples.sampleTiming((uint32)rangeStart - 1, rangeStartTime, ignored))
				rangeStartTime = 0;

			if (!samples.sampleTiming((uint32)rangeEnd - 1, rangeEndTime, ignored))
				rangeEndTime = 0;

			if (includeEdge || forward || (int32)(sample + 1) == rangeEnd) {
				interesting = rangeStartTime;
				if (includeEdge) {
					if (!forward) {
						if ((int32)(sample + 1) == rangeEnd)
							interesting = rangeEndTime;

						return interesting;
					}

					if (rangeStartTime == searchTime)
						return interesting;
				}

				if (rangeEndTime == rangeStartTime)
					return -1;

				return forward ? rangeEndTime : rangeStartTime;
			}

			searchTime = rangeStartTime;
		}
	}

	if (!(search & kNextTimeMediaEdit)) {
		known = false;
		return -1;
	}

	// The change of the sample description: the time of the sample where the tables switch to
	// another description
	if (!samples.sampleAtTime(startTime, sample, &start, &length))
		return -1;

	const TimeValue initialSampleTime = start;
	const bool exact = start == startTime;
	uint32 descriptionId = samples.descriptionId(sample);
	int32 boundary = 0;
	bool haveBoundary = false;
	interesting = (TimeValue)(sample + 1);

	if (endTime == -1) {
		boundary = (int32)(sample + 1);
		haveBoundary = true;
	} else {
		if (endTime != startTime)
			descriptionId = descriptionIdAt(samples, endTime);

		uint32 endSample = 0;
		if (!samples.sampleAtTime(endTime, endSample))
			return -1;

		if (includeEdge && !forward && _init.mediaDuration != startTime && descriptionIdAt(samples, initialSampleTime - 1) != descriptionId) {
			boundary = (int32)(sample + 1);
			haveBoundary = true;
		} else if (includeEdge && forward && startTime >= 0 && exact && descriptionIdAt(samples, startTime - 1) != descriptionId) {
			interesting = startTime;
		} else {
			if (includeEdge && !forward)
				++descriptionId;

			boundary = descriptionBoundary(sample, descriptionId, forward);
			haveBoundary = true;
		}
	}

	if (haveBoundary) {
		// A boundary that is no sample (there is none past the last one) is no time
		TimeValue boundaryStart = 0;
		TimeValue boundaryLength = 0;
		if (boundary < 1 || !samples.sampleTiming((uint32)boundary - 1, boundaryStart, boundaryLength))
			return -1;

		interesting = boundaryStart;
	}

	return interesting;
}

bool GenericMediaHandler::syncRange(uint32 sampleNumber, bool next, int32 &rangeStart, int32 &rangeEnd, bool &exact) const {
	const SampleSource &samples = _host->samples();
	const uint32 sampleCount = samples.sampleCount();
	if (sampleNumber < 1 || sampleNumber > sampleCount)
		return false;

	const Common::Array<uint32> &entries = samples.table().syncSamples;
	if (entries.empty()) {
		// Every sample is a key frame
		rangeStart = rangeEnd = (int32)sampleNumber;
		if (next) {
			if (sampleNumber != sampleCount)
				++rangeEnd;
		} else {
			rangeStart = (int32)sampleNumber - 1;
		}

		exact = true;
		return true;
	}

	// The entries are the sample numbers of the file, so that 0 stands for none
	const uint count = entries.size();
	uint index = 0;
	if (count == 1 || sampleNumber == 1) {
		index = 0;
	} else if (sampleNumber == sampleCount) {
		index = count - 1;
	} else {
		while (index + 1 < count && entries[index + 1] + 1 <= sampleNumber)
			++index;
	}

	const int32 here = (int32)(entries[index] + 1);
	if (here == (int32)sampleNumber) {
		if (next) {
			rangeStart = (int32)sampleNumber;
			rangeEnd = index + 1 == count ? (int32)sampleNumber : (int32)(entries[index + 1] + 1);
		} else {
			rangeStart = index == 0 ? (int32)sampleNumber : (int32)(entries[index - 1] + 1);
			rangeEnd = (int32)sampleNumber;
		}

		exact = true;
		return true;
	}

	exact = false;
	rangeStart = here;
	rangeEnd = index + 1 == count ? rangeStart : (int32)(entries[index + 1] + 1);
	return true;
}

// The sample numbers (from 1, 0 for none) where the entries of 'stsc' change description
int32 GenericMediaHandler::descriptionBoundary(uint32 sample, uint32 descriptionId, bool forward) const {
	const SampleTable &table = _host->samples().table();
	const uint32 sampleCount = _host->samples().sampleCount();
	if (table.descriptions.size() < 2)
		return forward ? (int32)sampleCount + 1 : 0;

	// The first sample and the description of each entry of 'stsc'
	struct Run {
		uint32 firstSample;
		uint32 descriptionId;
	};
	Common::Array<Run> runs;
	uint64 first = 0;
	for (uint i = 0; i < table.sampleToChunk.size(); i++) {
		const SampleToChunkEntry &entry = table.sampleToChunk[i];
		const uint32 last = i + 1 < table.sampleToChunk.size() ? table.sampleToChunk[i + 1].firstChunk : table.chunkCount();
		Run run;
		run.firstSample = (uint32)MIN<uint64>(first + 1, 0xFFFFFFFFu);
		run.descriptionId = entry.descriptionId;
		runs.push_back(run);
		if (last > entry.firstChunk)
			first += (uint64)(last - entry.firstChunk) * entry.samplesPerChunk;
	}

	if (runs.empty())
		return forward ? (int32)sampleCount + 1 : 0;

	SampleLocation where = SampleLocation();
	if (!table.sampleLocation(sample, where))
		return forward ? (int32)sampleCount + 1 : 0;

	const uint32 wanted = descriptionId ? descriptionId : where.descriptionId;
	if (forward && where.descriptionId != wanted)
		return (int32)(sample + 1);

	uint index = 0;
	while (index + 1 < runs.size() && runs[index + 1].firstSample <= sample + 1)
		++index;

	if (forward) {
		while (index + 1 < runs.size() && runs[index].descriptionId == wanted)
			++index;

		if (index + 1 < runs.size() || runs[index].descriptionId != wanted)
			return (int32)runs[index].firstSample;

		return (int32)sampleCount + 1;
	}

	while (index > 0 && runs[index].descriptionId == wanted)
		--index;

	return index == 0 && runs[0].descriptionId == wanted ? 0 : (int32)runs[index].firstSample;
}

ComponentResult MediaHandlerComponent::open(ComponentInstance *instance) {
	MediaHandler *handler = createHandler();
	if (!handler)
		return kCantOpenHandler;

	setStorage(instance, handler);
	return kNoErr;
}

void MediaHandlerComponent::close(ComponentInstance *instance) {
	delete handlerOf(instance);
	setStorage(instance, nullptr);
}

bool MediaHandlerComponent::canDo(int16 selector) const {
	return false;
}

ComponentResult MediaHandlerComponent::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	// The raw selectors of the component interface are not decoded: the typed protocol is the way
	// in
	return kBadComponentSelector;
}

MediaHandler *MediaHandlerComponent::handlerOf(ComponentInstance *instance) {
	return (MediaHandler *)storage(instance);
}

ComponentDescription describeMediaHandler(OSType mediaType) {
	return ComponentDescription(kMediaHandlerComponentType, mediaType, MKTAG('a', 'p', 'p', 'l'));
}

namespace {

const MediaHandlerRegistration kBuiltinHandlers[] = {
	{MKTAG('v', 'i', 'd', 'e'), "QT3 Video Media", createVideoHandlerComponent, 0},
	{MKTAG('s', 'o', 'u', 'n'), "QT3 Sound Media", createSoundHandlerComponent, 0},
	{MKTAG('t', 'e', 'x', 't'), "QT3 Text Media", createTextHandlerComponent, 0},
	{MKTAG('s', 'p', 'r', 't'), "QT3 Sprite Media", createSpriteHandlerComponent, 0},
	{MKTAG('t', 'w', 'e', 'n'), "QT3 Tween Media", createTweenHandlerComponent, 0},
	{MKTAG('t', 'm', 'c', 'd'), "QT3 Timecode Media", createTimecodeHandlerComponent, 0},
	{MKTAG('m', 'u', 's', 'i'), "QT3 Music Media", createMusicHandlerComponent, 0},
	{MKTAG('q', 't', 'v', 'r'), "QT3 QuickTime VR Media", createVrWorldHandlerComponent, 0},
	{MKTAG('o', 'b', 'j', 'e'), "QT3 QuickTime VR Object Media", createVrObjectHandlerComponent, 0},
	{MKTAG('p', 'a', 'n', 'o'), "QT3 QuickTime VR Panorama Media", createVrPanoramaHandlerComponent, 0},
	{MKTAG('S', 'T', 'p', 'n'), "QT3 QuickTime VR Panorama Media (first format)", createVrFirstFormatHandlerComponent, 0},
	{MKTAG('M', 'P', 'E', 'G'), "QT5 MPEG Media", createMpegSystemHandlerComponent, kCapMpegMedia},
	{MKTAG('m', '1', 'v', ' '), "QT5 MPEG Video Media", createMpegVideoHandlerComponent, kCapMpegMedia},
	{MKTAG('m', '1', 'a', ' '), "QT5 MPEG Audio Media", createMpegAudioHandlerComponent, kCapMpegMedia},
	{MKTAG('m', 'o', 'o', 'v'), "QT4 Movie Media", createMovieHandlerComponent, kCapMovieMedia}
};

} // End of anonymous namespace

const MediaHandlerRegistration *builtinMediaHandlers(uint &count) {
	count = ARRAYSIZE(kBuiltinHandlers);
	return kBuiltinHandlers;
}

uint registerMediaHandlers(QuickTime::ComponentManager &manager, const MediaServices &services) {
	uint registered = 0;
	uint count = 0;
	const MediaHandlerRegistration *rows = builtinMediaHandlers(count);

	for (uint i = 0; i < count; i++) {
		if (!rows[i].create || (rows[i].capability && !services.capabilities->has((Capability)rows[i].capability)))
			continue;

		MediaHandlerComponent *component = rows[i].create(services);
		ComponentInfo info;
		info.name = rows[i].name;
		if (manager.registerComponent(describeMediaHandler(rows[i].mediaType), info, component, kRegisterOwned))
			registered++;
		else
			delete component;
	}

	return registered;
}

} // End of namespace QuickTimeModern
