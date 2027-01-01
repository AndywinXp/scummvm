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

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The atoms of the media property atom and of an element of its list
const OSType kTagMediaDescription = MKTAG('m', 'm', 'd', 'p');
const OSType kTagNotify = MKTAG('n', 'o', 't', 'i');
const OSType kTagInstantiated = MKTAG('i', 'n', 's', 't');
const OSType kTagElement = MKTAG('m', 'e', 'l', 'm');
const OSType kTagTrackId = MKTAG('t', 'k', 'I', 'D');
const OSType kTagStart = MKTAG('s', 't', 'r', 't');
const OSType kTagEnd = MKTAG('e', 'n', 'd', ' ');
const OSType kTagEndValue = MKTAG('e', 'v', 'a', 'l');
const OSType kTagScale = MKTAG('s', 'c', 'a', 'l');
const OSType kTagIsDuration = MKTAG('i', 's', 'd', 'u');
const OSType kTagFillValue = MKTAG('f', 'v', 'a', 'l');
const OSType kTagSourceIn = MKTAG('s', 'I', 'n', ' ');
const OSType kTagSourceOut = MKTAG('s', 'O', 'u', 't');
const OSType kTagRepeat = MKTAG('r', 'e', 'p', 't');

// Elements that lean on each other without end are cut at this depth
const uint kMaxElementDepth = 64;

/**
 * Copy the data of the only child of an atom that has a type (the calls that read a field of an element): an atom
 * that is not there once, or not at all, leaves the field as it is.
 */
ComponentResult copyChildData(const AtomContainer &atoms, AtomContainer::Atom parent, OSType type, uint size, void *buffer) {
	if (atoms.countChildren(parent, type) != 1)
		return kNoErr;

	const AtomContainer::Atom atom = atoms.findChild(parent, type, 1);
	return atoms.copyData(atom, buffer, size) < 0 ? (ComponentResult)kParamErr : (ComponentResult)kNoErr;
}

} // End of anonymous namespace

ComponentResult MovieElementList::readValues(const AtomContainer &atoms, AtomContainer::Atom parent, OSType type, Common::Array<MovieSyncValue> &values) {
	values.clear();

	const uint count = atoms.countChildren(parent, type);
	for (uint i = 0; i < count; i++) {
		const AtomContainer::Atom atom = atoms.findChild(parent, type, i + 1);
		byte raw[kMovieSyncValueSize];
		if (atoms.copyData(atom, raw, kMovieSyncValueSize) < 0) {
			values.clear();
			return kParamErr;
		}

		MovieSyncValue value;
		value.element = (int32)READ_BE_UINT32(raw);
		value.kind = raw[4];
		value.offset = (int32)READ_BE_UINT32(raw + 6);
		values.push_back(value);
	}

	return kNoErr;
}

bool MovieElementList::contains(const Common::Array<int32> &list, int32 index) {
	for (uint i = 0; i < list.size(); i++) {
		if (list[i] == index)
			return true;
	}

	return false;
}

// The element that a value is counted from learns that this one depends on it
void MovieElementList::registerDependents(int32 index, const Common::Array<MovieSyncValue> &values) {
	for (uint i = 0; i < values.size(); i++) {
		const int32 target = values[i].element;
		if (target == -1 || target == index || target < 0 || (uint)target >= _elements.size())
			continue;

		Common::Array<int32> &dependents = _elements[target].dependents;
		if (!contains(dependents, index))
			dependents.push_back(index);
	}
}

ComponentResult MovieElementList::load(const AtomContainer &atoms, AtomContainer::Atom parent) {
	_elements.clear();

	const uint16 count = (uint16)atoms.countChildren(parent, kTagElement);
	for (uint16 index = 0; index < count; index++) {
		const AtomContainer::Atom atom = atoms.findChild(parent, kTagElement, index + 1);
		MovieElement element;
		byte raw[4] = {0, 0, 0, 0};

		ComponentResult error = copyChildData(atoms, atom, kTagTrackId, 4, raw);
		if (error != kNoErr) {
			_elements.clear();
			return error;
		}

		element.trackId = (int32)READ_BE_UINT32(raw);
		readValues(atoms, atom, kTagStart, element.starts);
		element.startTime = -1;

		if (atoms.countChildren(atom, kTagEnd) == 1) {
			const AtomContainer::Atom endAtom = atoms.findChild(atom, kTagEnd, 1);
			error = readValues(atoms, endAtom, kTagEndValue, element.ends);
			if (error == kNoErr) {
				byte flag = 0;
				error = copyChildData(atoms, endAtom, kTagScale, 1, &flag);
				element.scaleToFit = flag != 0;
			}

			if (error == kNoErr) {
				byte flag = 0;
				error = copyChildData(atoms, endAtom, kTagIsDuration, 1, &flag);
				element.endIsDuration = flag != 0;
			}

			if (error != kNoErr) {
				_elements.clear();
				return error;
			}
		}

		if (atoms.countChildren(atom, kTagFillValue) > 0) {
			error = readValues(atoms, atom, kTagFillValue, element.fills);
			if (error != kNoErr) {
				_elements.clear();
				return error;
			}
		}

		element.endTime = -1;
		element.trackDuration = -1;

		// The fields that follow are kept as the bytes are, which are read as the words of this machine
		copyChildData(atoms, atom, kTagSourceIn, 4, raw);
		element.sourceIn = (int32)READ_BE_UINT32(raw);
		memset(raw, 0, sizeof(raw));
		copyChildData(atoms, atom, kTagSourceOut, 4, raw);
		element.sourceOut = (int32)READ_BE_UINT32(raw);
		memset(raw, 0, sizeof(raw));
		error = copyChildData(atoms, atom, kTagRepeat, 4, raw);
		if (error != kNoErr) {
			_elements.clear();
			return error;
		}

		element.repeatCount = (int32)READ_BE_UINT32(raw);
		_elements.push_back(element);
	}

	for (uint index = 0; index < _elements.size(); index++) {
		registerDependents((int32)index, _elements[index].starts);
		registerDependents((int32)index, _elements[index].ends);
	}

	return kNoErr;
}

int32 MovieElementList::findByTrack(int32 trackId) const {
	for (uint i = 0; i < _elements.size(); i++) {
		if (_elements[i].trackId == trackId)
			return (int32)i;
	}

	return -1;
}

// The latest of the times of the values, 0 for none
TimeValue MovieElementList::maxTime(ModernMovie &movie, const Common::Array<MovieSyncValue> &values) {
	TimeValue maximum = 0;
	for (uint i = 0; i < values.size(); i++) {
		const TimeValue time = syncTime(movie, values[i]);
		if (time > maximum)
			maximum = time;
	}

	return maximum;
}

TimeValue MovieElementList::syncTime(ModernMovie &movie, const MovieSyncValue &value) {
	if (value.element < 0 || (uint)value.element >= _elements.size())
		return value.offset;

	// Elements that count their times from each other in a circle have no time
	if (_depth >= kMaxElementDepth)
		return 0;

	_depth++;
	TimeValue time = value.offset;
	if (value.kind == 0)
		time += startTime(movie, value.element);
	else if (value.kind == 1)
		time += endTime(movie, value.element);
	else
		time = value.offset;

	_depth--;
	return time;
}

TimeValue MovieElementList::startTime(ModernMovie &movie, int32 index) {
	MovieElement &element = _elements[index];
	if (element.startTime != -1)
		return element.startTime;

	const TimeValue time = maxTime(movie, element.starts);

	// From 5.02 the time is kept as it is worked out
	if (movie.runtime().version() >= kVersion5_02)
		element.startTime = time;

	return time;
}

TimeValue MovieElementList::endTime(ModernMovie &movie, int32 index) {
	MovieElement &element = _elements[index];
	if (element.endTime != -1)
		return element.endTime;

	TimeValue time;
	if (!element.ends.empty()) {
		if (element.endIsDuration)
			time = startTime(movie, index) + _elements[index].ends[0].offset;
		else
			time = maxTime(movie, element.ends);
	} else {
		ModernTrack *track = movie.trackById((uint32)element.trackId);
		const TimeValue start = startTime(movie, index);
		time = start - (track ? track->editList().offset() : 0) + (track ? track->duration() : 0);
	}

	if (movie.runtime().version() >= kVersion5_02)
		_elements[index].endTime = time;

	return time;
}

TimeValue MovieElementList::fillEndTime(ModernMovie &movie, int32 index) {
	if (_elements[index].fills.empty())
		return 0;

	return maxTime(movie, _elements[index].fills);
}

void MovieElementList::collect(Common::Array<int32> &collected, const Common::Array<int32> &dependents) const {
	for (uint i = 0; i < dependents.size(); i++) {
		const int32 index = dependents[i];
		if (contains(collected, index))
			continue;

		collected.push_back(index);
		collect(collected, _elements[index].dependents);
	}
}

// Move the tracks of the movie to where the elements put them
ComponentResult MovieElementList::update(ModernMovie &movie, bool &changed) {
	changed = false;
	if (_elements.empty())
		return kNoErr;

	const Version version = movie.runtime().version();
	Common::Array<int32> moved;
	Common::Array<int32> collected;

	// The elements whose track is not where they put it
	for (uint i = 0; i < _elements.size(); i++) {
		ModernTrack *track = movie.trackById((uint32)_elements[i].trackId);
		if (!track)
			continue;

		if (track->editList().offset() == _elements[i].startTime && track->duration() == _elements[i].trackDuration)
			continue;

		_elements[i].endTime = -1;
		_elements[i].startTime = -1;
		_elements[i].trackDuration = -1;
		moved.push_back((int32)i);
	}

	if (moved.empty())
		return kNoErr;

	// They and the elements that lean on them are worked out again
	for (uint i = 0; i < moved.size(); i++) {
		if (_elements[moved[i]].dependents.empty())
			continue;

		collect(collected, _elements[moved[i]].dependents);
	}

	for (uint i = 0; i < moved.size(); i++) {
		if (!contains(collected, moved[i]))
			collected.push_back(moved[i]);
	}

	// The track of movies that the movie is at is kept at its place in it: the track with the latest start that holds the time
	const TimeValue movieTime = movie.getCurrentTime();
	ModernTrack *anchorTrack = nullptr;
	TimeValue anchorDistance = 0x7FFFFFFF;
	const int16 trackCount = (int16)movie.trackCount();

	for (int16 trackIndex = 0; trackIndex + 1 < trackCount; trackIndex++) {
		ModernTrack *track = movie.trackAt((uint)trackIndex);
		if (track->mediaType() != kMovieMediaType)
			continue;

		const TimeValue trackOffset = track->editList().offset();
		if (trackOffset <= movieTime && movieTime < track->duration() && movieTime - trackOffset < anchorDistance) {
			anchorDistance = movieTime - trackOffset;
			anchorTrack = track;
		}
	}

	for (uint k = 0; k < collected.size(); k++) {
		MovieElement &element = _elements[collected[k]];
		element.startTime = -1;
		element.endTime = -1;
		element.trackDuration = -1;
	}

	for (uint k = 0; k < collected.size(); k++) {
		const int32 index = collected[k];
		ModernTrack *track = movie.trackById((uint32)_elements[index].trackId);
		const TimeValue start = startTime(movie, index);
		const TimeValue end = endTime(movie, index);
		const TimeValue fillEnd = fillEndTime(movie, index);

		_elements[index].startTime = start;
		if (!track)
			continue;

		if (track->editList().setOffset(start, version < kVersion4_12))
			track->editsChanged();

		TimeValue duration = track->duration();
		_elements[index].endTime = end;

		if (!_elements[index].ends.empty()) {
			if (_elements[index].scaleToFit) {
				if (track->editList().scaleSegment(start, duration - start, end - start))
					track->editsChanged();
			} else if (duration > end) {
				if (track->editList().deleteSegment(end, duration - end))
					track->editsChanged();
			}
		}

		if (fillEnd && fillEnd > end) {
			duration = track->duration();
			bool edited = false;
			if (_elements[index].scaleToFit)
				edited = track->editList().scaleSegment(start, duration - start, fillEnd - start);
			else if (version < kVersion5_02)
				edited = track->editList().scaleSegment(duration - 1, 1, fillEnd - duration + 1);

			if (edited)
				track->editsChanged();
		}

		_elements[index].trackDuration = track->duration();
	}

	if (anchorTrack) {
		const TimeValue newTime = anchorDistance + anchorTrack->editList().offset();
		if (movieTime != newTime)
			movie.setCurrentTime(newTime);
	}

	changed = true;
	return kNoErr;
}

// The media property atom of the track: the list of elements that place the tracks of the movie, whether the movie notifies
// that it changed, and whether the movie is made when the track is
ComponentResult MovieMediaHandler::loadMediaProperties() {
	if (_elementsLoaded && !_elements.empty())
		return kNoErr;

	_hasElements = false;
	_elementsLoaded = true;

	const Common::Array<byte> &bytes = host().trackInfo().media.propertyAtoms;
	AtomContainer atoms;
	if (bytes.empty() || !atoms.load(bytes.data(), bytes.size()))
		return kNoErr;

	ComponentResult error = kNoErr;
	const AtomContainer::Atom description = atoms.findChildById(0, kTagMediaDescription, 1);
	if (description) {
		error = _elements.load(atoms, description);
		_hasElements = true;
	}

	const AtomContainer::Atom notify = atoms.findChildById(0, kTagNotify, 1);
	if (notify) {
		uint32 size = 0;
		const byte *data = atoms.dataOf(notify, size);
		if (data && size)
			_hasElements = data[0] != 0;
	}

	return error;
}

void MovieMediaHandler::loadInstantiatedFlag() {
	_instantiated = false;

	const Common::Array<byte> &bytes = host().trackInfo().media.propertyAtoms;
	AtomContainer atoms;
	if (bytes.empty() || !atoms.load(bytes.data(), bytes.size()))
		return;

	const AtomContainer::Atom atom = atoms.findChildById(0, kTagInstantiated, 1);
	uint32 size = 0;
	const byte *data = atom ? atoms.dataOf(atom, size) : nullptr;
	if (data && size)
		_instantiated = data[0] != 0;
}

// The tracks of the movie are put where the elements say. A track of movies that has no list asks the others to do it
// (selector 0x109), and the program is told when a track was moved.
ComponentResult MovieMediaHandler::refreshTimingAndElements(bool notifyMedia) {
	bool changed = false;
	bool hasList = false;
	ComponentResult error = kNoErr;
	ModernMovie *owner = host().ownerMovie();

	// The tracks that take the duration of their movie do it again when the movie changed
	MovieChild *children[2] = {_child.get(), _nextChild.get()};
	for (uint i = 0; i < 2; i++) {
		if (children[i] && children[i]->resizeMediaToDuration && (!children[i]->mediaResized || children[i]->movie->duration() != children[i]->durationLimit))
			resizeMediaToChildDuration(*children[i]);
	}

	if (_elements.empty())
		error = loadMediaProperties();

	if (error == kNoErr && !_elements.empty()) {
		_internalEdit = true;
		error = _elements.update(*owner, changed);
		_internalEdit = false;
		hasList = error == kNoErr;
	}

	if (!hasList && notifyMedia) {
		for (uint i = 0; i < owner->trackCount(); i++) {
			ModernTrack *track = owner->trackAt(i);
			if (track->mediaType() == kMovieMediaType && track->handler())
				static_cast<MovieMediaHandler *>(track->handler())->refreshTiming();
		}
	}

	if (changed)
		sendMovieChanged();

	return error;
}

ComponentResult MovieMediaHandler::refreshTiming() {
	if (!_elements.empty())
		return refreshTimingAndElements(false);

	return kNoErr;
}

} // End of namespace QuickTimeModern
