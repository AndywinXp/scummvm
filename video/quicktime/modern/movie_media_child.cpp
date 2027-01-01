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

#include "video/quicktime/modern/movie_media.h"

#include "common/endian.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The atoms of the sample of a track of movies
const OSType kTagDataReferenceIndex = MKTAG('d', 'd', 'r', 'i');
const OSType kTagMovieDataReference = MKTAG('m', 'm', 'd', 'r');
const OSType kTagSlaveTime = MKTAG('s', 'l', 't', 'i');
const OSType kTagPlay = MKTAG('p', 'l', 'a', 'y');
const OSType kTagSlaveAudio = MKTAG('s', 'l', 'a', 'u');
const OSType kTagLoop = MKTAG('l', 'o', 'o', 'p');
const OSType kTagSlaveTrack = MKTAG('s', 'l', 't', 'r');
const OSType kTagSlaveGraphics = MKTAG('s', 'l', 'g', 'r');
const OSType kTagBackColor = MKTAG('b', 'k', 'c', 'l');
const OSType kTagEnableFullScreen = MKTAG('e', 'n', 'f', 's');
const OSType kTagClipBegin = MKTAG('c', 'l', 'p', 'b');
const OSType kTagClipDuration = MKTAG('c', 'l', 'p', 'd');
const OSType kTagRegion = MKTAG('r', 'e', 'g', 'i');
const OSType kTagRect = MKTAG('r', 'e', 'c', 't');
const OSType kTagTop = MKTAG('t', 'o', 'p', ' ');
const OSType kTagLeft = MKTAG('l', 'e', 'f', 't');
const OSType kTagHeight = MKTAG('h', 't', ' ', ' ');
const OSType kTagWidth = MKTAG('w', 'd', ' ', ' ');
const OSType kTagFit = MKTAG('f', 'i', 't', ' ');
const OSType kTagPrerollSeconds = MKTAG('p', 'r', 'e', 'r');
const OSType kTagAlternateText = MKTAG('a', 'l', 't', 't');
const OSType kMediaTypeDuration = MKTAG('d', 'u', 'r', 'p');

// The answer when the sample names no data reference that it holds
const ComponentResult kNoDataReferenceInSample = -2050;

// How far ahead of its time the movie of a sample is opened: 15 seconds, or what the sample asks for (5.02)
const int32 kDefaultPrerollSeconds = 15;

// Movies that play movies that play movies: the library stops at a depth that a real movie does not reach
const int kMaxChildDepth = 8;

/** Read the byte that an atom of the sample holds, when it holds one. */
bool readSampleByte(const AtomContainer &sample, OSType type, bool &value) {
	const AtomContainer::Atom atom = sample.findChildById(0, type, 1);
	if (!atom)
		return false;

	byte data = 0;
	if (sample.copyData(atom, &data, 1) < 0)
		return false;

	value = data != 0;
	return true;
}

} // End of anonymous namespace

MovieChild::MovieChild() : owner(nullptr), movie(nullptr), playWhenReady(false), soundEnabled(false), followsParentTime(false), inheritsGraphicsMode(false),
		resizeMediaToDuration(false), enableFullScreen(false), segmentChanged(false), clipApplied(false), showStatusMessage(false), hasPosition(false),
		hasSize(false), layoutTop(0), layoutLeft(0), layoutWidth(0), layoutHeight(0), fit(0), loadState(kMovieLoadPlayable), trackStart(0),
		trackEnd(0), mediaStart(0), mediaEnd(0), segmentStart(0), editRate(0x10000), rate(0x10000), durationLimit(0x7FFFFFFF),
		prerollSeconds(kDefaultPrerollSeconds), mediaResized(false), hasSavedEdits(false) {
	backColor[0] = backColor[1] = backColor[2] = 0xC000;
}

// The references that the samples name are kept by the ID of the atom, which the samples that follow can name again

ComponentResult MovieMediaHandler::setDataReference(int32 id, OSType type, const Common::Array<byte> &data) {
	if (!id)
		return kParamErr;

	for (uint i = 0; i < _references.size(); i++) {
		if (_references[i].id == id) {
			_references.remove_at(i);
			break;
		}
	}

	MovieDataReference reference;
	reference.id = id;
	reference.type = type;
	reference.data = data;
	_references.push_back(reference);
	return kNoErr;
}

ComponentResult MovieMediaHandler::dataReference(int32 id, int16 index, MovieDataReference &reference, int16 &foundIndex) {
	reference = MovieDataReference();
	foundIndex = 0;

	if (!id) {
		if (index < 1)
			return kParamErr;

		if ((uint)index > _references.size())
			return kNoDataReferenceInSample;

		reference = _references[index - 1];
		foundIndex = index;
		return kNoErr;
	}

	for (uint i = 0; i < _references.size(); i++) {
		if (_references[i].id == id) {
			reference = _references[i];
			foundIndex = (int16)(i + 1);
			return kNoErr;
		}
	}

	return kNoDataReferenceInSample;
}

void MovieMediaHandler::setDataReferencesFromSample(const AtomContainer &sample) {
	const uint count = sample.countChildren(0, kTagMovieDataReference);
	for (uint index = 1; index <= count; index++) {
		int32 id = 0;
		const AtomContainer::Atom atom = sample.findChild(0, kTagMovieDataReference, index, &id);
		uint32 size = 0;
		const byte *data = sample.dataOf(atom, size);
		if (!data || size < 4)
			continue;

		Common::Array<byte> bytes;
		bytes.resize(size - 4);
		if (size > 4)
			memcpy(bytes.data(), data + 4, size - 4);

		if (setDataReference(id, READ_BE_UINT32(data), bytes) != kNoErr)
			return;
	}
}

bool MovieMediaHandler::sameReference(const MovieChild &first, const MovieChild &second) const {
	return first.reference.type == second.reference.type && first.reference.data == second.reference.data;
}

// The sample of the media at a time, with where it starts and ends in the media
ComponentResult MovieMediaHandler::readSampleAtMediaTime(TimeValue mediaTime, MovieChild &child, AtomContainer &sample) {
	uint32 number = 0;
	TimeValue start = 0;
	TimeValue duration = 0;
	if (!host().samples().sampleAtTime(mediaTime, number, &start, &duration))
		return kInvalidTime;

	Common::Array<byte> bytes;
	ComponentResult error = host().samples().read(number, bytes);
	if (error != kNoErr)
		return error;

	if (!sample.load(bytes.data(), bytes.size()))
		return kBadPublicMovieAtom;

	child.mediaStart = start;
	child.mediaEnd = start + duration;
	return kNoErr;
}

// Make the record of the movie that the sample at a time names, and open the movie. The movie that is on show
// (or the next one) is replaced by it. A movie that the track has open already and that the sample names again
// is handed over instead of being opened again.
void MovieMediaHandler::loadChildAtMediaTime(TimeValue mediaTime, TimeValue movieTime, bool loadNext, const DataRefEntry *givenReference) {
	ModernMovie *owner = host().ownerMovie();
	Common::ScopedPtr<MovieChild> child(new MovieChild());
	child->owner = this;
	ComponentResult error = kNoErr;

	// The sample starts where the track last shows a sample at or before the time, or else where the next one does
	const uint32 start = kNextTimeMediaSample | kNextTimeEdgeOK;
	child->trackStart = host().trackNextInterestingTime(start, movieTime, -1);
	if (child->trackStart == -1) {
		child->trackStart = host().trackNextInterestingTime(start, movieTime, 1);
		if (child->trackStart == -1)
			error = kInvalidTime;
	}

	if (error == kNoErr) {
		const TimeValue startMediaTime = host().edits().mediaTimeAt(child->trackStart);
		child->trackEnd = host().trackNextInterestingTime(kNextTimeMediaSample, child->trackStart, 1);
		if (child->trackEnd == -1)
			child->trackEnd = host().edits().duration();
		else
			child->trackEnd = child->trackEnd - 1;

		error = readSampleAtMediaTime(startMediaTime, *child, child->sample);
	}

	if (error == kNoErr)
		setDataReferencesFromSample(child->sample);

	// Where the movie is: the reference that was given, or the one of the sample
	if (error == kNoErr) {
		if (givenReference) {
			child->reference = *givenReference;
		} else {
			int32 number = 1;
			const AtomContainer::Atom indexAtom = child->sample.findChildById(0, kTagDataReferenceIndex, 1);
			byte raw[4];
			if (indexAtom && child->sample.copyData(indexAtom, raw, 4) >= 0)
				number = (int32)READ_BE_UINT32(raw);

			const AtomContainer::Atom target = child->sample.findChildById(0, kTagMovieDataReference, number);
			uint32 size = 0;
			const byte *data = target ? child->sample.dataOf(target, size) : nullptr;
			if (!target) {
				error = kNoDataReferenceInSample;
			} else if (!data || size < 4) {
				error = kParamErr;
			} else {
				child->reference.type = READ_BE_UINT32(data);
				child->reference.data.resize(size - 4);
				if (size > 4)
					memcpy(child->reference.data.data(), data + 4, size - 4);
			}
		}
	}

	if (error == kNoErr) {
		// The movie is the one that is on show or the next one when the sample names the same place
		MovieChild *source = nullptr;
		const bool sameAsCurrent = !loadNext && _child && !_child->reference.data.empty() && sameReference(*_child, *child);

		if (_nextChild && !_nextChild->reference.data.empty() && sameReference(*_nextChild, *child))
			source = sameAsCurrent ? _child.get() : _nextChild.get();
		else if (sameAsCurrent)
			source = _child.get();
		else if (loadNext && _child && _child->trackStart == child->trackStart && _child->mediaStart == child->mediaStart &&
				!_child->reference.data.empty() && sameReference(*_child, *child))
			source = _child.get();

		if (source) {
			// The edits that the movie had before its clip was applied come back, and are cut again for this sample
			restoreEditState(*source);
			child->movie = source->movie;
			child->savedTrackEdits = source->savedTrackEdits;
			child->hasSavedEdits = source->hasSavedEdits;
			child->showStatusMessage = source->showStatusMessage;
			source->movie = nullptr;
			source->hasSavedEdits = false;
			if (source == _child.get())
				dropChild(_child);
			else
				dropChild(_nextChild);
		} else {
			// A chain of movies that play movies of their own goes on for ever when the last one names the first
			int depth = 0;
			for (ModernTrack *track = owner->parentTrack(); track && depth <= kMaxChildDepth; track = track->ownerMovie()->parentTrack())
				depth++;

			if (depth > kMaxChildDepth)
				error = kCouldNotResolveDataRef;
			else
				child->movie = owner->runtime().openChildMovie(child->reference, error);
		}
	}

	if (error == kNoErr && child->movie) {
		if (!child->hasSavedEdits)
			saveEditState(*child);

		// What the track was told is given to the movie: the play hints that it hands on
		static const uint32 kHandedHints[4] = {0x80000, 0x100, 0x8000, 1};
		for (uint i = 0; i < ARRAYSIZE(kHandedHints); i++)
			child->movie->setPlayHints(_hints & kHandedHints[i], kHandedHints[i]);

		applyClipRange(*child, child->sample);
		readLayoutAtoms(*child, child->sample);
		readSampleByte(child->sample, kTagSlaveTime, child->followsParentTime);
		if (_version >= kVersion5_02)
			readPrerollSeconds(*child);

		child->movie->setParentTrack(host().ownerTrack());
		setupChildControls(*child);
		child->movie->setActive(true);

		readSampleByte(child->sample, kTagPlay, child->playWhenReady);
		readSampleByte(child->sample, kTagSlaveAudio, child->soundEnabled);

		// A movie that plays alone loops as the sample says
		if (!child->followsParentTime) {
			StandardController *controller = child->movie->wiredController();
			const AtomContainer::Atom loopAtom = child->sample.findChildById(0, kTagLoop, 1);
			byte loopMode = 0;
			if (loopAtom && child->sample.copyData(loopAtom, &loopMode, 1) >= 0 && loopMode) {
				controller->doAction(kActionSetLooping, (intptr)1);
				if (loopMode == 2)
					controller->doAction(kActionSetLoopIsPalindrome, (intptr)1);
			}

			if (!loopMode) {
				controller->doAction(kActionSetLooping, (intptr)0);
				controller->doAction(kActionSetLoopIsPalindrome, (intptr)0);
			}
		}

		child->durationLimit = child->movie->duration();
		readSampleByte(child->sample, kTagSlaveTrack, child->resizeMediaToDuration);
		if (child->resizeMediaToDuration)
			resizeMediaToChildDuration(*child);

		setupChildTimeBase(*child);
		readSampleByte(child->sample, kTagSlaveGraphics, child->inheritsGraphicsMode);

		// The colour that the message box is drawn with: the bytes are read as the words of this machine
		const AtomContainer::Atom colorAtom = child->sample.findChildById(0, kTagBackColor, 1);
		byte color[6];
		if (colorAtom && child->sample.copyData(colorAtom, color, 6) >= 0) {
			for (uint i = 0; i < 3; i++)
				child->backColor[i] = (uint16)(color[i * 2] | (color[i * 2 + 1] << 8));
		}

		readSampleByte(child->sample, kTagEnableFullScreen, child->enableFullScreen);
		child->showStatusMessage = true;
	}

	if (error != kNoErr || !child->movie) {
		if (child->movie)
			owner->runtime().closeChildMovie(child->movie);

		child->movie = nullptr;
		child.reset();
	}

	// The record takes the place of the one that it replaces
	MovieChild *loaded = child.get();
	if (loadNext) {
		dropChild(_nextChild);
		_nextChild.reset(child.release());
	} else {
		dropChild(_child);
		_child.reset(child.release());
	}

	if (loaded)
		refreshTimingAndElements(true);
}

// The movie is played by the track: the controller that it keeps hidden reports to the track what it is told to do, and
// what the track reads of the sample about the controls is put on it
void MovieMediaHandler::setupChildControls(MovieChild &child) {
	StandardController *controller = child.movie->wiredController();

	// The movie cannot be dragged, and a press on its picture does not start or stop it
	controller->doAction(kActionSetDragEnabled, (intptr)0);
	uint32 flags = 0;
	controller->doAction(kActionGetFlags, &flags);
	flags |= (child.followsParentTime ? 0x100u : 0u) | 0x200u;
	controller->doAction(kActionSetFlags, (intptr)flags);
	controller->setActionFilter(childControllerFilter, &child);
}

// The movie of the track ends where the track does, so it is shown only within the part of the movie that the sample asks for
void MovieMediaHandler::saveEditState(MovieChild &child) {
	if (!child.movie || child.loadState < kMovieLoadPlayable)
		return;

	// A movie that has a track of durations keeps its edits as they are
	if (_version < kVersion5_02 && hasMediaType(*child.movie, kMediaTypeDuration))
		return;

	child.savedTrackEdits.clear();
	for (uint i = 0; i < child.movie->trackCount(); i++)
		child.savedTrackEdits.push_back(child.movie->trackAt(i)->editList());

	child.hasSavedEdits = true;
}

void MovieMediaHandler::restoreEditState(MovieChild &child) {
	if (!child.movie || !child.hasSavedEdits)
		return;

	for (uint i = 0; i < child.movie->trackCount() && i < child.savedTrackEdits.size(); i++) {
		ModernTrack *track = child.movie->trackAt(i);
		track->editList() = child.savedTrackEdits[i];
		track->editsChanged();
	}

	child.clipApplied = false;
}

bool MovieMediaHandler::hasMediaType(ModernMovie &movie, OSType type) const {
	for (uint i = 0; i < movie.trackCount(); i++) {
		if (movie.trackAt(i)->mediaType() == type)
			return true;
	}

	return false;
}

// The part of the movie that the sample asks for ('clpb' and 'clpd': the start and the length) is all that is kept
void MovieMediaHandler::applyClipRange(MovieChild &child, const AtomContainer &sample) {
	if (!child.hasSavedEdits)
		saveEditState(child);

	if (!child.hasSavedEdits || child.clipApplied)
		return;

	ModernMovie &movie = *child.movie;
	TimeValue startTime = 0;
	TimeValue endTime = -1;

	const AtomContainer::Atom beginAtom = sample.findChildById(0, kTagClipBegin, 1);
	uint32 size = 0;
	const byte *data = beginAtom ? sample.dataOf(beginAtom, size) : nullptr;
	if (data && size >= 12) {
		const int64 value = (int64)(((uint64)READ_BE_UINT32(data + 4) << 32) | READ_BE_UINT32(data));
		startTime = (TimeValue)convertTimeScale(value, (TimeScale)READ_BE_UINT32(data + 8), movie.timeScale());
		endTime = -1;
	}

	const AtomContainer::Atom durationAtom = sample.findChildById(0, kTagClipDuration, 1);
	data = durationAtom ? sample.dataOf(durationAtom, size) : nullptr;
	if (data && size >= 12) {
		const int64 value = (int64)(((uint64)READ_BE_UINT32(data + 4) << 32) | READ_BE_UINT32(data));
		endTime = (TimeValue)convertTimeScale(value, (TimeScale)READ_BE_UINT32(data + 8), movie.timeScale());
	}

	if (startTime) {
		for (uint i = 0; i < movie.trackCount(); i++) {
			if (movie.trackAt(i)->editList().deleteSegment(0, startTime))
				movie.trackAt(i)->editsChanged();
		}
	}

	if (endTime != -1) {
		const TimeValue duration = movie.duration();
		if (duration > endTime) {
			for (uint i = 0; i < movie.trackCount(); i++) {
				if (movie.trackAt(i)->editList().deleteSegment(endTime, duration - endTime))
					movie.trackAt(i)->editsChanged();
			}
		}
	}

	child.clipApplied = true;
}

// The track takes the duration of the movie that plays in it: the part of the track that the sample has is as long as the
// movie, in the time of the media. A movie that is longer than the sample asks for a longer sample; the samples of the media
// are read as they are, so a sample that no other follows is made longer in the edits of the track, which read it up to its
// end, and one that others follow is left as it is.
void MovieMediaHandler::resizeMediaToChildDuration(MovieChild &child) {
	if (child.loadState < kMovieLoadPlayable || hasMediaType(*child.movie, kMediaTypeDuration))
		return;

	child.mediaResized = true;
	child.durationLimit = child.movie->duration();

	TimeValue mediaDuration = (TimeValue)convertTimeScale(child.durationLimit, child.movie->timeScale(), host().samples().timeScale());
	if (!mediaDuration)
		mediaDuration = 1;

	if (mediaDuration == child.mediaEnd - child.mediaStart)
		return;

	uint32 number = 0;
	TimeValue sampleStart = 0;
	TimeValue sampleDuration = 0;
	if (!host().samples().sampleAtTime(child.mediaStart, number, &sampleStart, &sampleDuration))
		return;

	if (mediaDuration > sampleDuration && number + 1 < host().samples().sampleCount())
		return;

	ModernTrack *track = host().ownerTrack();
	EditMap &edits = track->editList();
	const TimeValue mediaTime = child.mediaStart;

	_internalEdit = true;
	if (edits.deleteSegment(child.trackStart, child.trackEnd - child.trackStart))
		track->editsChanged();

	child.mediaStart = mediaTime;
	child.mediaEnd = mediaTime + mediaDuration;

	TimeValue trackDuration = edits.duration();
	if (child.trackStart > trackDuration)
		trackDuration = child.trackStart;

	if ((TimeValue)((uint32)trackDuration + (uint32)mediaDuration) < trackDuration)
		mediaDuration = 0x7FFFFFFF - trackDuration;

	child.trackEnd = child.trackStart + mediaDuration;

	// The stretch of media goes in at the start of the sample, at the rate of 1.0
	TimeValue inserted = edits.mediaToMovieDuration(mediaDuration, 0x10000);
	if (!inserted)
		inserted = 1;

	if (edits.insertMedia(child.trackStart, mediaTime, inserted, 0x10000)) {
		track->editsChanged();
		applyActiveSegment(child);
	}

	_internalEdit = false;
}

// The seconds that a sample asks for its movie to be kept ('prer'): 15 without the atom. The four bytes are read as the
// words of this machine, as they are kept.
static int32 prerollSecondsOf(const AtomContainer &sample) {
	const AtomContainer::Atom atom = sample.findChildById(0, kTagPrerollSeconds, 1);
	if (!atom)
		return kDefaultPrerollSeconds;

	byte bytes[4] = {0, 0, 0, 0};
	sample.copyData(atom, bytes, 4);
	return (int32)((uint32)bytes[0] | ((uint32)bytes[1] << 8) | ((uint32)bytes[2] << 16) | ((uint32)bytes[3] << 24));
}

void MovieMediaHandler::readPrerollSeconds(MovieChild &child) {
	child.prerollSeconds = prerollSecondsOf(child.sample);
}

// The place and the size that the sample asks for, and how the movie fits in it
void MovieMediaHandler::readLayoutAtoms(MovieChild &child, const AtomContainer &sample) const {
	if (child.movie)
		child.naturalBounds = child.movie->naturalBounds();
	else
		child.naturalBounds = Common::Rect(0, 0, 160, 120);

	const AtomContainer::Atom region = sample.findChildById(0, kTagRegion, 1);
	AtomContainer::Atom parent = region;
	if (region) {
		const AtomContainer::Atom rect = sample.findChildById(region, kTagRect, 1);
		if (rect) {
			const AtomContainer::Atom top = sample.findChildById(rect, kTagTop, 1);
			const AtomContainer::Atom left = sample.findChildById(rect, kTagLeft, 1);

			if (top && left) {
				child.hasPosition = true;
				uint32 size = 0;
				const byte *data = sample.dataOf(top, size);
				if (data && size >= 4)
					child.layoutTop = (int32)READ_BE_UINT32(data);

				data = sample.dataOf(left, size);
				if (data && size >= 4)
					child.layoutLeft = (int32)READ_BE_UINT32(data);
			}

			const AtomContainer::Atom height = sample.findChildById(rect, kTagHeight, 1);
			const AtomContainer::Atom width = sample.findChildById(rect, kTagWidth, 1);
			if (height && width) {
				child.hasSize = true;
				uint32 size = 0;
				const byte *data = sample.dataOf(height, size);
				if (data && size >= 4)
					child.layoutHeight = (int32)READ_BE_UINT32(data);

				data = sample.dataOf(width, size);
				if (data && size >= 4)
					child.layoutWidth = (int32)READ_BE_UINT32(data);
			}

			parent = region;
		}
	}

	const AtomContainer::Atom fit = sample.findChildById(parent, kTagFit, 1);
	if (fit) {
		uint32 size = 0;
		const byte *data = sample.dataOf(fit, size);
		if (data && size >= 4)
			child.fit = READ_BE_UINT32(data);
	}
}

// Forget a movie that the track had: its sound leaves the mix of the track and the movie is closed
void MovieMediaHandler::dropChild(Common::ScopedPtr<MovieChild> &slot) {
	if (!slot)
		return;

	MovieChild *child = slot.get();
	const bool wasOnShow = child == _child.get();
	if (wasOnShow && _sound)
		_sound->setSource(nullptr);

	if (child->movie) {
		child->movie->setParentTrack(nullptr);
		child->movie->wiredController()->setActionFilter(nullptr, nullptr);
		if (_runtime)
			_runtime->closeChildMovie(child->movie);

		child->movie = nullptr;
	}

	slot.reset();
}

// The movie is made the one that shows: what the track was told is given to it and it is put in its place
void MovieMediaHandler::activateChild(MovieChild &child) {
	if (child.loadState >= kMovieLoadPlayable) {
		child.segmentChanged = false;
		_statusText.clear();
		_statusSampleNumber = 0;
		child.movie->invalidateRegion(nullptr);

		if (child.soundEnabled) {
			child.movie->setVolume(_volume);
			setBalance(_balance);
			setBassAndTreble(_bass, _treble);
			setLevelMetering(_meteringEnabled);
		}

		// The mode of the track is put on the picture of the movie when it is drawn; a movie that takes the mode
		// makes the track draw with it until 5.02, which always does
		if (_version < kVersion5_02)
			setCapabilities(child.inheritsGraphicsMode ? kHandlerCanTransferMode : 0, kHandlerCanTransferMode);

		_childActivated = true;
		setSoundSource();
	} else if (_statusText.empty()) {
		const AtomContainer::Atom atom = child.sample.findChildById(0, kTagAlternateText, 1);
		uint32 size = 0;
		const byte *data = atom ? child.sample.dataOf(atom, size) : nullptr;
		if (data)
			_statusText = Common::String((const char *)data, size);
	}

	applySpatialAdjustment(child, true);
	updateChildBox(child);

	// From 5.02 the clip is set as if the movie could be shown, whatever it says
	if (_version >= kVersion5_02) {
		const bool showStatusMessage = child.showStatusMessage;
		child.showStatusMessage = false;
		setChildDisplayClip(child);
		child.showStatusMessage = showStatusMessage;
	} else {
		setChildDisplayClip(child);
	}
}

// The part of the movie that the track shows: the movie is not drawn while it shows its message. The clip of the track is
// the one that cuts the picture, so there is nothing to set on the movie.
void MovieMediaHandler::setChildDisplayClip(MovieChild &child) {
	if (!child.showStatusMessage)
		invalidate();
}

// Whether the pictures of the track hide what is below them: a plain copy, and the tracks of the movie hide it too
bool MovieMediaHandler::currentlyOpaque() const {
	const uint16 mode = host().graphicsMode().mode & ~kModeDitherCopy;
	bool opaque = mode == kModeSrcCopy || mode == kModeNotSrcCopy;

	if (opaque && _child && _child->movie) {
		for (uint i = 0; i < _child->movie->trackCount() && opaque; i++) {
			MediaHandler *handler = _child->movie->trackAt(i)->handler();
			bool trackOpaque = true;
			bool usesComposite = false;
			if (handler)
				handler->getTrackOpaque(trackOpaque, usesComposite);

			opaque = trackOpaque;
		}
	}

	return opaque;
}

// The movie that the sample at a movie time names is on show, and the one that the next sample names is being opened. The
// media time is the one of the movie time in the media, -1 where the track shows no media.
void MovieMediaHandler::selectChildAtMovieTime(TimeValue movieTime) {
	selectChildAtMediaTime(host().edits().mediaTimeAt(movieTime), movieTime, false);
}

void MovieMediaHandler::selectChildAtMediaTime(TimeValue mediaTime, TimeValue movieTime, bool loadNext) {
	// A sample that the edits changed is loaded again
	if (_child && _child->segmentChanged) {
		if (isChildSegmentChanged(*_child)) {
			loadChildAtMediaTime(mediaTime, movieTime, false, nullptr);
			if (_child)
				activateChild(*_child);
		} else {
			_child->segmentChanged = false;
		}
	}

	if (_nextChild && _nextChild->segmentChanged) {
		if (isChildSegmentChanged(*_nextChild))
			loadChildAtMediaTime(mediaTime, movieTime, true, nullptr);
		else
			_nextChild->segmentChanged = false;
	}

	// The last tick of the movie is the last tick of the track
	if (movieTime == host().movieDuration())
		mediaTime = host().edits().mediaTimeAt(host().movieDuration() - 1);

	disposeChildIfFarFromTime(_nextChild, movieTime);
	if (mediaTime == -1) {
		disposeChildIfFarFromTime(_child, movieTime);
	} else if (!_child || (uint32)movieTime < (uint32)_child->trackStart || (uint32)movieTime > (uint32)_child->trackEnd) {
		const bool wasOpaque = currentlyOpaque();

		// The movie that was loaded for the time is the one to show
		if (_nextChild && (uint32)_nextChild->trackStart <= (uint32)movieTime && (uint32)movieTime < (uint32)_nextChild->trackEnd) {
			dropChild(_child);
			_child.reset(_nextChild.release());
			activateChild(*_child);
			return;
		}

		const int32 oldStatusSample = _statusSampleNumber;
		loadChildAtMediaTime(mediaTime, movieTime, false, nullptr);

		if (_child) {
			activateChild(*_child);
		} else {
			// The sample names no movie that can be opened: its alternate text is the message, and the track takes the
			// place that the sample gives it
			MovieChild layout;
			AtomContainer sample;
			uint32 number = 0;
			if (readSampleAtMediaTime(mediaTime, layout, sample) == kNoErr) {
				const AtomContainer::Atom atom = sample.findChildById(0, kTagAlternateText, 1);
				uint32 size = 0;
				const byte *data = atom ? sample.dataOf(atom, size) : nullptr;
				_statusText = data ? Common::String((const char *)data, size) : Common::String();

				if (host().samples().sampleAtTime(mediaTime, number))
					_statusSampleNumber = (int32)number + 1;

				readLayoutAtoms(layout, sample);
				applySpatialAdjustment(layout, false);
			}
		}

		if (oldStatusSample != _statusSampleNumber)
			invalidate();

		if (currentlyOpaque() != wasOpaque)
			host().invalidateTracks();

		return;
	}

	if (!loadNext || _nextChild)
		return;

	// The movie of the next sample is opened when its time is close: within 15 seconds, or what that sample asks for
	if (!_rate && !_inSelect && !_instantiated)
		return;

	const TimeValue nextTime = host().trackNextInterestingTime(kNextTimeMediaSample, movieTime, _rate);
	if (nextTime == -1)
		return;

	const TimeValue distance = nextTime - movieTime;
	const TimeScale scale = host().movieTimeScale();

	if (_version >= kVersion5_02) {
		if (!_instantiated && !_nextPrerollRead) {
			AtomContainer next;
			MovieChild nextInfo;
			const TimeValue sampleMediaTime = host().edits().mediaTimeAt(nextTime);
			if (sampleMediaTime == -1)
				return;

			if (readSampleAtMediaTime(sampleMediaTime, nextInfo, next) == kNoErr)
				_nextPrerollSeconds = prerollSecondsOf(next);
			else
				_nextPrerollSeconds = kDefaultPrerollSeconds;

			_nextPrerollRead = true;
		}

		const TimeValue window = (TimeValue)((uint32)scale * (uint32)_nextPrerollSeconds);
		if (!_instantiated) {
			if (_rate < 0) {
				if (-distance > window)
					return;
			} else if (distance > window) {
				return;
			}
		}
	} else if (!_instantiated) {
		if (_rate >= 0) {
			if (distance > 15 * scale)
				return;
		} else if (-distance > 15 * scale) {
			return;
		}
	}

	const TimeValue nextMediaTime = host().edits().mediaTimeAt(nextTime);
	if (nextMediaTime != -1) {
		loadChildAtMediaTime(nextMediaTime, nextTime, true, nullptr);
		if (_version >= kVersion5_02)
			_nextPrerollRead = false;
	}
}

} // End of namespace QuickTimeModern
