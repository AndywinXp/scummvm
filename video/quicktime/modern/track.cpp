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

#include "video/quicktime/modern/track.h"

#include "common/endian.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/transfer.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The marker that ends the lists of a QuickDraw region
const int16 kRegionEnd = 0x7FFF;

void toggleBoundary(Common::Array<int16> &row, int16 value) {
	for (uint i = 0; i < row.size(); i++) {
		if (row[i] == value) {
			row.remove_at(i);
			return;
		}

		if (row[i] > value) {
			row.insert_at(i, value);
			return;
		}
	}

	row.push_back(value);
}

} // End of anonymous namespace

// The QuickDraw region of a 'crgn' atom: its size, its bounds and then the rows of the scan line
// form, each a vertical position and the horizontal positions where the pixels of the row differ
// from the row above
bool decodeQuickDrawRegion(const Common::Array<byte> &bytes, Region &region) {
	region.clear();
	if (bytes.size() < 10)
		return false;

	const int size = (int)READ_BE_UINT16(bytes.data());
	const int top = READ_BE_INT16(bytes.data() + 2);
	const int left = READ_BE_INT16(bytes.data() + 4);
	const int bottom = READ_BE_INT16(bytes.data() + 6);
	const int right = READ_BE_INT16(bytes.data() + 8);
	const Common::Rect bounds(left, top, right, bottom);
	if (right <= left || bottom <= top || !bounds.isValidRect())
		return false;

	const uint available = MIN<uint>((uint)size, bytes.size());
	if (size <= 10 || available < 12) {
		region.setRect(bounds);
		return true;
	}

	Common::Array<int16> row;
	int rowTop = top;
	uint position = 10;

	while (position + 2 <= available) {
		const int16 vertical = READ_BE_INT16(bytes.data() + position);
		position += 2;
		if (vertical == kRegionEnd)
			break;

		// What the previous row showed lasts until this one
		for (uint i = 0; i + 1 < row.size() && vertical > rowTop; i += 2)
			region.unionRect(Common::Rect(row[i], rowTop, row[i + 1], vertical));

		while (position + 2 <= available) {
			const int16 horizontal = READ_BE_INT16(bytes.data() + position);
			position += 2;
			if (horizontal == kRegionEnd)
				break;

			toggleBoundary(row, horizontal);
		}

		rowTop = vertical;
	}

	region.intersectRect(bounds);
	return !region.isEmpty();
}

namespace {

// Whether a matrix turns, skews or flips: the case in which the ICM does not just map a rectangle
bool isRotating(const Matrix &matrix) {
	return matrixType(matrix) >= kMatrixRotate || matrix.m[0][0] < 0 || matrix.m[1][1] < 0;
}

// The region of the pixels of the target that the matrix takes from the source: every target pixel
// is mapped back and kept when it lands in the source
Region mapBack(const Region &source, const Common::Rect &target, const Matrix &matrix) {
	Region result;
	Matrix inverse;
	if (!matrixInverse(matrix, inverse))
		return Region(target);

	const Common::Rect sourceBounds = source.bounds();

	for (int y = target.top; y < target.bottom; y++) {
		int runStart = 0;
		bool inside = false;

		for (int x = target.left; x <= target.right; x++) {
			bool hit = false;
			if (x < target.right) {
				Fixed point[2] = {(Fixed)((x << 16) + 0x8000), (Fixed)((y << 16) + 0x8000)};
				transformPoints(inverse, point, 1);
				const int sourceX = point[0] >> 16;
				const int sourceY = point[1] >> 16;
				hit = sourceBounds.contains(sourceX, sourceY) && source.contains(sourceX, sourceY);
			}

			if (hit && !inside) {
				runStart = x;
				inside = true;
			} else if (!hit && inside) {
				result.unionRect(Common::Rect(runStart, y, x, y + 1));
				inside = false;
			}
		}
	}

	return result;
}

} // End of anonymous namespace

Region transformRegion(const Region &source, const Matrix &matrix) {
	if (source.isEmpty())
		return Region();

	if (matrixType(matrix) == kMatrixIdentity)
		return source;

	Common::Rect target = source.bounds();
	transformRect(matrix, target);
	if (target.isEmpty() || !target.isValidRect())
		return Region();

	// The original makes the region of a turned rectangle from the lines between its four rounded
	// corners
	if (source.isRect() && isRotating(matrix)) {
		Region outline;
		outlineRegion(matrix, source.bounds(), outline);
		return outline;
	}

	if (isRotating(matrix) || !source.isRect())
		return mapBack(source, target, matrix);

	return Region(target);
}

ModernMedia::ModernMedia(const MediaInfo &info) : _info(info), _manager(nullptr), _handlerInstance(nullptr), _handler(nullptr) {
}

ModernMedia::~ModernMedia() {
	if (_handlerInstance && _manager)
		_manager->close(_handlerInstance);
}

ComponentResult ModernMedia::openData(QuickTime::ComponentManager &manager, const DataRef &movieRef, DataRefResolver *resolver) {
	DataRef reference = movieRef;
	bool external = false;

	// The entry that the first sample description names; a media without a table reads the movie
	if (!_info.dataRefs.empty()) {
		uint index = 1;
		if (!_info.samples.descriptions.empty()) {
			const uint named = _info.samples.descriptions[0].dataRefIndex;
			if (named >= 1 && named <= _info.dataRefs.size())
				index = named;
		}

		const DataRefEntry &entry = _info.dataRefs[index - 1];
		if (!entry.selfContained()) {
			if (!resolver)
				return kCouldNotResolveDataRef;

			reference.type = entry.type;
			reference.path = dataRefPath(entry);
			external = true;
		}
	}

	ComponentResult error = kNoErr;
	_data.reset(DataSource::open(manager, reference, error));
	if (!_data)
		return external ? kCouldNotResolveDataRef : error;

	_samples.reset(new SampleSource(_info, *_data));
	return kNoErr;
}

ComponentResult ModernMedia::openHandler(QuickTime::ComponentManager &manager, MediaHost &host, const MediaInit &init) {
	if (_handlerInstance && _manager) {
		_manager->close(_handlerInstance);
		_handlerInstance = nullptr;
		_handler = nullptr;
	}

	// The first component of the type that is registered for the media type, whoever made it
	const ComponentID id = manager.findNext(0, ComponentDescription(kMediaHandlerComponentType, _info.type, 0));
	if (!id)
		return kCantFindHandler;

	ComponentInstance *instance = manager.open(id);
	MediaHandler *handler = instance ? MediaHandlerComponent::handlerOf(instance) : nullptr;
	if (!handler) {
		if (instance)
			manager.close(instance);

		return kCantOpenHandler;
	}

	_manager = &manager;
	_handlerInstance = instance;
	_handler = handler;
	return handler->initialize(host, init);
}

ModernTrack::ModernTrack(ModernMovie &movie, const TrackInfo &info, uint index) : _movie(movie), _info(info), _index(index), _usage(info.flags & 0x0F),
		_layer(info.layer), _volume(info.volume), _balance(info.media.balance), _matrix(info.matrix), _displayMatrix(info.matrix),
		_compositeMatrix(info.matrix), _mediaGeneration(0), _width(info.width), _height(info.height), _hasModifierMode(false), _volumeScale(0x100), _media(info.media),
		_hasVisible(false), _needsComposite(false), _unusable(false), _active(false), _opaque(true), _usesComposite(false), _drawsOver(false),
		_matrixDirty(false), _boundsDirty(false), _displayDirty(true), _displayValid(false), _inMix(false), _nextTaskTime(-1) {
	_graphicsMode.mode = info.media.graphicsMode;
	for (uint i = 0; i < 3; i++)
		_graphicsMode.opColor[i] = info.media.opColor[i];

	_edits.build(info.edits, info.hasEditList, (TimeValue)info.duration, movie.timeScale(), info.media.timeScale, (TimeValue)info.media.duration);

	if (!info.clip.empty()) {
		Region clip;
		if (decodeQuickDrawRegion(info.clip, clip))
			_clip.reset(new Region(clip));
	}

	updateDisplayMatrix();
}

ModernTrack::~ModernTrack() {
}

void ModernTrack::setEnabled(bool enabled) {
	if (_unusable) {
		if (enabled)
			_movie.runtime().setError(kCantEnableTrack);

		return;
	}

	setUsage(enabled ? kUsageEnabled : 0, kUsageEnabled);
}

void ModernTrack::setLayer(int16 layer) {
	if (_layer == layer)
		return;

	_layer = layer;
	_movie.rebuildActiveList();
}

void ModernTrack::setMatrix(const Matrix &matrix) {
	if (matrixEqual(matrix, _matrix))
		return;

	_matrix = matrix;
	invalidateDisplay();
}

void ModernTrack::setSize(Fixed width, Fixed height) {
	if (width == _width && height == _height)
		return;

	_width = width;
	_height = height;
	invalidateDisplay();
}

void ModernTrack::editsChanged() {
	_movie.trackEditsChanged(this);
	if (handler())
		handler()->trackEdited();
}

void ModernTrack::setVolume(int16 volume) {
	if (_volume == volume)
		return;

	_volume = volume;
	applyEffectiveVolume();
}

void ModernTrack::setUsage(uint32 flags, uint32 mask) {
	const uint32 before = _usage;
	const uint32 after = (flags & mask) | (before & ~mask);
	if (after == before)
		return;

	_usage = after;
	_movie.rebuildActiveList();

	if (!((after ^ before) & kUsageEnabled))
		return;

	const bool on = (after & kUsageEnabled) != 0;
	MediaHandler *playing = handler();

	if (playing && _movie.isActive()) {
		if (on)
			playing->setRate(_movie.effectiveRate());

		playing->setActive(on);
	}

	if (!on)
		dropVisible();

	_movie.updateAudioSource(this);
	_movie.trackUsageChanged(this);
}

void ModernTrack::markUnusable() {
	setUsage(0, kUsageEnabled);
	_unusable = true;
}

void ModernTrack::setClip(const Region *clip) {
	if (!clip && !_clip)
		return;

	if (clip && _clip && *clip == *_clip)
		return;

	_clip.reset(clip ? new Region(*clip) : nullptr);
	invalidateDisplay();
}

void ModernTrack::setGraphicsMode(const GraphicsMode &mode) {
	_graphicsMode = mode;
	_movie.trackChanged(this);

	if (handler())
		handler()->graphicsModeChanged();
}

void ModernTrack::setMatte(Matte *matte) {
	_matte.reset(matte);
	_movie.trackChanged(this);

	if (handler())
		handler()->graphicsModeChanged();
}

void ModernTrack::setModifierGraphicsMode(const GraphicsMode *mode) {
	const bool matte = _matte && !_matte->isEmpty();
	const bool wasOpaque = isTrackOpaque(graphicsMode(), matte);

	_hasModifierMode = mode != nullptr;
	if (mode)
		_modifierMode = *mode;

	// A track that comes to hide what is below it, or stops doing it, changes the display
	if (isTrackOpaque(graphicsMode(), matte) != wasOpaque)
		_movie.invalidateEvaluation();

	if (handler())
		handler()->graphicsModeChanged();
}

void ModernTrack::setVolumeScale(int16 scale) {
	if (_volumeScale == scale)
		return;

	_volumeScale = scale;
	applyEffectiveVolume();
}

void ModernTrack::invalidateTracks() {
	_movie.invalidateEvaluation();
}

void ModernTrack::setBalance(int16 balance) {
	_balance = balance;

	if (handler())
		handler()->setBalance(balance);
}

void ModernTrack::setMatrixDirty(bool dirty) {
	if (_matrixDirty == dirty)
		return;

	_matrixDirty = dirty;
	_movie.rebuildActiveList();
	invalidateDisplay();
}

void ModernTrack::invalidateDisplay() {
	_displayDirty = true;
	_displayValid = false;
	_movie.trackChanged(this);
}

void ModernTrack::updateDisplayMatrix() {
	_compositeMatrix = _matrix;
	matrixConcat(_movie.matrix(), _compositeMatrix);
	_displayMatrix = _compositeMatrix;

	// A matrix that a modifier gave comes before the matrix of the track
	Matrix modifier;
	uint32 generation = _mediaGeneration;
	if (handler() && handler()->modifierMatrix(generation, modifier)) {
		_displayMatrix = modifier;
		matrixConcat(_matrix, _displayMatrix);
		matrixConcat(_movie.matrix(), _displayMatrix);
	}

	_displayValid = true;
}

void ModernTrack::refreshModifierMatrix() {
	Matrix ignored;
	uint32 generation = _mediaGeneration;
	if (handler())
		handler()->modifierMatrix(generation, ignored);

	if (generation == _mediaGeneration)
		return;

	_mediaGeneration = generation;
	_displayValid = false;
	_displayDirty = true;
}

bool ModernTrack::modifierRegion(TimeValue movieTime, Region &region) const {
	MediaHandler *playing = handler();
	return playing && _edits.mediaTimeAt(movieTime) != -1 && playing->modifierClip(region);
}

void ModernTrack::evaluate(TrackEvaluation &evaluation) {
	if (!enabled() || !_width || !_height || (_usage & evaluation.usageMask) != evaluation.usageMask) {
		_opaque = true;
		_drawsOver = false;
		_active = false;
		_nextTaskTime = -1;
		return;
	}

	const int editCount = (int)_edits.count();
	int editIndex = _edits.editIndexAt(evaluation.movieTime) + 1; // counted from 1, 0 for a time outside the track
	TimeValue edgeStart = -1;
	TimeValue edgeDuration = 0;
	bool nonEmpty = false;
	bool search = true;

	if (editIndex) {
		edgeStart = _edits.edit(editIndex - 1).movieStart;
		nonEmpty = !_edits.edit(editIndex - 1).isEmpty();
	} else if (evaluation.rate >= 0) {
		search = false;
	} else {
		// Playing backwards from beyond the end: start at the last edit
		editIndex = editCount;
		edgeStart = duration();
	}

	// The next time at which an edit of the other kind (empty or not) starts, in the direction of
	// play
	if (search) {
		bool haveBoundary = false;

		if (evaluation.rate < 0) {
			while (editIndex > 0) {
				const Edit &edit = _edits.edit(editIndex - 1);
				if (edit.isEmpty() == nonEmpty) {
					edgeStart += edgeDuration;
					haveBoundary = true;
					break;
				}

				edgeDuration = edit.duration;
				edgeStart -= edit.duration;
				editIndex--;
			}

			if (!haveBoundary)
				edgeStart = -1;
		} else {
			bool pastLastEdit = true;

			while (editIndex >= 1 && editIndex <= editCount) {
				const Edit &edit = _edits.edit(editIndex - 1);
				edgeDuration = edit.duration;
				if (edit.isEmpty() == nonEmpty) {
					pastLastEdit = false;
					break;
				}

				editIndex++;
				edgeStart += edgeDuration;
			}

			if (pastLastEdit && evaluation.activeEnd <= edgeStart)
				edgeStart = -1;
			else
				haveBoundary = true;
		}

		if (haveBoundary) {
			if (evaluation.nextTaskTime < 0)
				evaluation.nextTaskTime = edgeStart;
			else if (evaluation.rate >= 0)
				evaluation.nextTaskTime = MIN(evaluation.nextTaskTime, edgeStart);
			else
				evaluation.nextTaskTime = MAX(evaluation.nextTaskTime, edgeStart);
		}
	}

	MediaHandler *playing = handler();
	const TimeValue handlerTime = playing ? playing->nextTaskTime() : -1;
	if (handlerTime != -1) {
		const bool earlier = evaluation.rate < 0 ? evaluation.nextTaskTime < handlerTime
			: (evaluation.nextTaskTime < 0 || handlerTime < evaluation.nextTaskTime);
		if (earlier) {
			edgeStart = handlerTime;
			evaluation.nextTaskTime = handlerTime;
		}
	}

	if (nonEmpty && playing) {
		bool opaque = true;
		bool composes = false;
		playing->getTrackOpaque(opaque, composes);
		_opaque = opaque;
		_usesComposite = composes;
		_drawsOver = playing->drawsOver();

		if (!opaque)
			evaluation.hasNonOpaqueTrack = true;
	} else {
		_opaque = true;
		_drawsOver = false;
	}

	_active = nonEmpty;

	// A track that shows media with nothing to change before the end looks again at the end of its
	// direction
	if (edgeStart == -1 && nonEmpty)
		_nextTaskTime = evaluation.rate < 0 ? 0 : evaluation.activeEnd;
	else
		_nextTaskTime = edgeStart;
}

Region ModernTrack::ownRegion(Common::Rect &bounds, const Region *modifier) const {
	bounds = Common::Rect();
	if (_matrixDirty)
		return Region();

	return sizeRegion(bounds, modifier);
}

Region ModernTrack::sizeRegion(Common::Rect &bounds, const Region *modifier) const {
	bounds = Common::Rect();
	if (!_width || !_height)
		return Region();

	Common::Rect rect(0, 0, fixRound(_width), fixRound(_height));
	if (rect.isEmpty() || !rect.isValidRect())
		return Region();

	Region region(rect);
	bounds = rect;

	// The region of a modifier replaces the whole size, but never goes out of it
	if (modifier) {
		region = *modifier;
		region.intersectRect(rect);
	}

	if (_clip) {
		region.intersectWith(*_clip);
		const Common::Rect clipBounds = _clip->bounds();
		if (!clipBounds.isEmpty() && bounds.intersects(clipBounds))
			bounds.clip(clipBounds);
		else
			bounds = Common::Rect();
	}

	return region;
}

Common::Rect ModernTrack::displayBounds() const {
	Common::Rect bounds;
	ownRegion(bounds);
	if (bounds.isEmpty())
		return bounds;

	Matrix matrix = _matrix;
	matrixConcat(_movie.matrix(), matrix);
	transformRect(matrix, bounds);

	if (_movie.clip())
		bounds.clip(_movie.clip()->bounds());

	return bounds;
}

Region ModernTrack::displayRegion() const {
	Common::Rect bounds;
	const Region own = ownRegion(bounds);
	Matrix matrix = _matrix;
	matrixConcat(_movie.matrix(), matrix);
	Region region = transformRegion(own, matrix);

	// What the clip of the movie leaves out is not shown
	if (_movie.clip())
		region.intersectWith(*_movie.clip());

	return region;
}

TimeValue ModernTrack::nextInterestingTime(uint32 flags, TimeValue from, Fixed rate) const {
	return nextInterestingTimeCompared(flags, from, rate, from);
}

TimeValue ModernTrack::nextInterestingTimeCompared(uint32 flags, TimeValue from, Fixed rate, TimeValue comparisonTime) const {
	MediaHandler *playing = handler();
	if (!playing)
		return -1;

	return findNextInterestingMovieTime(_edits, *playing, flags, from, rate, comparisonTime);
}

bool ModernTrack::hasPictures() const {
	const MediaHandler *playing = handler();
	return enabled() && playing && playing->hasCharacteristic(kVisualCharacteristic);
}

int32 ModernTrack::sampleShownAt(TimeValue movieTime) const {
	const MediaHandler *playing = handler();
	uint32 sample = 0;
	return playing && playing->sampleAtMediaTime(_edits.mediaTimeAt(movieTime), sample, nullptr, nullptr) ? (int32)sample : -1;
}

int32 ModernTrack::keyFrameShownAt(TimeValue movieTime) const {
	const MediaHandler *playing = handler();
	uint32 sample = 0;
	if (!playing || !playing->sampleAtMediaTime(_edits.mediaTimeAt(movieTime), sample, nullptr, nullptr))
		return -1;

	// A media that has no table of key frames is made of them
	uint32 keyFrame = 0;
	return _media.samples()->syncAtOrBefore(sample, keyFrame) ? (int32)keyFrame : (int32)sample;
}

bool ModernTrack::hasInterestingTimeWithin(uint32 flags, TimeValue &time, TimeValue &distance, Fixed rate) const {
	if (time == -1)
		return true;

	const bool forward = rate >= 0;
	TimeValue rangeStart = forward ? time : time - distance;
	TimeValue rangeEnd = forward ? time + distance : time;

	TimeValue activeStart, activeEnd;
	_movie.activeSegment(activeStart, activeEnd);
	if ((flags & kNextTimeIgnoreActiveSegment) || activeStart == -1)
		return true;

	const uint32 edgeSearch = kNextTimeMediaEdit | kNextTimeTrackEdit;
	bool inSegment = false;
	if (!forward) {
		if (rangeEnd < activeStart) {
			rangeStart = -1;
			inSegment = true;
		} else if (rangeEnd <= activeEnd) {
			inSegment = true;
		} else if ((flags & edgeSearch) != 0 && rangeStart <= activeEnd) {
			inSegment = true;
		}
	} else if (rangeStart > activeEnd) {
		rangeStart = -1;
		inSegment = true;
	} else if (rangeStart >= activeStart) {
		inSegment = true;
	} else if ((flags & edgeSearch) != 0) {
		inSegment = rangeEnd >= activeStart;
	} else if ((flags & (kNextTimeMediaSample | kNextTimeSyncSample | kNextTimeStep)) != 0 && rangeEnd >= activeStart) {
		// A picture that starts before the segment and goes on into it is in it
		inSegment = sampleShownAt(rangeStart) == sampleShownAt(activeStart);
	}

	if (rangeStart == -1) {
		time = -1;
		distance = 0;
		return inSegment;
	}

	if (inSegment) {
		rangeStart = MAX(rangeStart, activeStart);
		rangeEnd = MIN(rangeEnd, activeEnd);
	}

	distance = rangeEnd - rangeStart;
	time = forward ? rangeStart : rangeStart + distance;
	return inSegment;
}

// What GetTrackNextInterestingTime finds: the edits of the track are searched from the time on, the part that the active
// segment of the movie leaves of what is found is kept, and a search that found nothing in the direction of the rate goes
// the other way. The end of the track is a time when the flags ask for the edits of the track.
TimeValue ModernTrack::trackNextInterestingTime(uint32 flags, TimeValue startTime, Fixed rate) const {
	TimeValue result = -1;
	TimeValue duration = 0;
	TimeValue searchTime = startTime;
	const TimeValue trackDuration = _edits.duration();
	bool reversedSearch = false;

	if (startTime >= 0 && startTime <= trackDuration && handler()) {
		bool finishReversedSearch = false;

		for (;;) {
			if (!(flags & kNextTimeEdgeOK)) {
				if ((rate < 0 && searchTime == 0) || (rate >= 0 && searchTime == trackDuration)) {
					result = -1;
					break;
				}
			}

			result = nextInterestingTimeCompared(flags, searchTime, rate, startTime);
			if (result == -1)
				break;

			const bool ignoreActiveSegment = (flags & kNextTimeIgnoreActiveSegment) != 0;
			if (!ignoreActiveSegment) {
				TimeValue adjustedTime = searchTime;
				TimeValue distance = rate < 0 ? searchTime - result : result - searchTime;
				hasInterestingTimeWithin(flags, adjustedTime, distance, rate);

				if (adjustedTime == -1) {
					result = -1;
					break;
				}

				result = rate < 0 ? adjustedTime - distance : adjustedTime + distance;
			}

			// The distance to the time on the other side is how long the picture lasts
			TimeValue adjacent = nextInterestingTimeCompared(flags & ~(uint32)kNextTimeEdgeOK, result, rate, result);
			if (adjacent == -1) {
				TimeValue editStart;
				TimeValue editEnd;
				const int index = _edits.editIndexAt(result);
				if (index >= 0) {
					editStart = _edits.edit((uint)index).movieStart;
					editEnd = editStart + _edits.edit((uint)index).duration;
				} else {
					editStart = _edits.offset();
					editEnd = trackDuration;
				}

				adjacent = rate < 0 ? editStart : editEnd;
			}

			duration = (TimeValue)((uint32)result - (uint32)adjacent);
			if (duration < 0)
				duration = (TimeValue)(0u - (uint32)duration);

			if (ignoreActiveSegment)
				break;

			searchTime = result;
			if (!hasInterestingTimeWithin(flags, result, duration, rate)) {
				if (reversedSearch) {
					result = -1;
					finishReversedSearch = true;
					break;
				}

				flags |= kNextTimeEdgeOK;
				searchTime = result + (rate < 0 ? -1 : 1);
				continue;
			}

			if (result != -1 || reversedSearch) {
				finishReversedSearch = true;
				break;
			}

			result = searchTime;
			reversedSearch = true;
			flags |= kNextTimeEdgeOK;
			rate = rate < 0 ? 1 : -1;
		}

		if (finishReversedSearch && reversedSearch) {
			duration = 0;
			if (rate < 0) {
				if (result < startTime)
					result = -1;
			} else if (result > startTime) {
				result = -1;
			}
		}
	} else {
		result = -1;
	}

	if (result == trackDuration && !(flags & kNextTimeTrackEdit))
		result = -1;

	return result;
}

bool ModernTrack::hasPlayableEdit(uint32 usageMask, TimeValue movieTime) const {
	if ((_usage & usageMask) != usageMask)
		return false;

	TimeValue time = movieTime;
	TimeValue endTime = time;
	TimeValue segmentStart, segmentEnd;
	_movie.activeSegment(segmentStart, segmentEnd);

	if (segmentStart >= 0) {
		if (time < segmentStart)
			time = segmentStart;

		if (endTime > segmentEnd)
			endTime = segmentEnd;
	}

	const TimeValue length = duration();
	if (time == length) {
		if (_movie.duration() != time)
			return false;
	} else if (!(time < length)) {
		return false;
	}

	if (endTime >= length) {
		if (endTime == time)
			time = length - 1;

		endTime = length - 1;
	}

	if (endTime != time)
		endTime--;

	const int first = _edits.editIndexAt(time) + 1;
	const int last = _edits.editIndexAt(endTime) + 1;

	// An index of 0 stands for a slot that is not an edit; the original counts it as one that shows
	// media
	for (int index = first; index <= last; index++) {
		if (index == 0 || !_edits.edit(index - 1).isGap())
			return true;
	}

	return false;
}

void ModernTrack::setVisible(const Region &region, bool needsComposite) {
	_visible = region;
	_hasVisible = true;
	_needsComposite = needsComposite;
}

void ModernTrack::dropVisible() {
	_visible.clear();
	_hasVisible = false;
}

void ModernTrack::applyDisplayState() {
	applyDisplayState(true, true);
}

void ModernTrack::applyDisplayState(bool matrix, bool clip) {
	MediaHandler *playing = handler();
	if (!playing)
		return;

	if (matrix && !_displayValid)
		updateDisplayMatrix();

	playing->displayStateChanged(matrix, clip);

	if (matrix)
		_displayDirty = false;
}

void ModernTrack::applyEffectiveVolume() {
	if (handler())
		handler()->setVolume(effectiveVolume());
}

Version ModernTrack::version() const {
	return _movie.runtime().version();
}

const ModernCapabilities &ModernTrack::capabilities() const {
	return _movie.runtime().capabilities();
}

const Options &ModernTrack::options() const {
	return _movie.runtime().options();
}

QuickTime::ComponentManager &ModernTrack::components() {
	return _movie.runtime().components();
}

ImageCodecManager &ModernTrack::icm() {
	return _movie.runtime().icm();
}

Compositor &ModernTrack::compositor() {
	return _movie.compositor();
}

TimeBase &ModernTrack::timeBase() {
	return _movie.timeBase();
}

TimeScale ModernTrack::movieTimeScale() const {
	return _movie.timeScale();
}

TimeValue ModernTrack::movieDuration() const {
	return _movie.duration();
}

void ModernTrack::activeSegment(TimeValue &start, TimeValue &end) const {
	_movie.activeSegment(start, end);
}

const MovieInfo &ModernTrack::movieInfo() const {
	return _movie.info();
}

SampleSource &ModernTrack::samples() {
	return *_media.samples();
}

TimeValue ModernTrack::movieToMediaTime(TimeValue movieTime) const {
	TimeValue start, end;
	_movie.activeSegment(start, end);
	if (start >= 0 && (movieTime < start || movieTime >= end))
		return -1;

	return _edits.mediaTimeAt(movieTime);
}

const Region *ModernTrack::displayClip() const {
	// A track that moves by itself has no limit; the others are limited to what shows them
	return _hasVisible && !_matrixDirty ? &_visible : nullptr;
}

int16 ModernTrack::effectiveVolume() const {
	if (_movie.soundVolume() <= 0 || _volume <= 0)
		return 0;

	// A modifier scales the volume that the movie and the track make
	const int32 volume = (int32)_movie.soundVolume() * _volume / 255;
	return (int16)(volume * _volumeScale / 256);
}

void ModernTrack::setError(int32 error) {
	_movie.runtime().setError(error);
}

TimeValue ModernTrack::offset() const {
	if (_edits.count() && _edits.edit(0).isGap())
		return _edits.edit(0).duration;

	return 0;
}

void ModernTrack::dimensions(Fixed &width, Fixed &height) const {
	width = _width;
	height = _height;
}

Track *ModernTrack::alternate() {
	const uint16 group = _info.alternateGroup;
	if (!group)
		return this;

	// The next track of the group after this one, counting on from the last track to the first
	const uint count = _movie.trackCount();
	uint index = _index;
	ModernTrack *candidate;
	do {
		index = index + 1 == count ? 0 : index + 1;
		candidate = _movie.trackAt(index);
	} while (candidate->alternateGroup() != (int16)group && candidate != this);

	return candidate;
}

bool ModernTrack::containsPoint(const Common::Point &where) const {
	const Region *displayClip = _movie.displayClip();
	if (displayClip && !displayClip->contains(where.x, where.y))
		return false;

	return _active && _info.width && _info.height && displayRegion().contains(where.x, where.y);
}

bool ModernTrack::getTrackMatte(Common::Rect &bounds, Common::Array<byte> &alpha) const {
	if (!_matte || _matte->isEmpty())
		return false;

	bounds = _matte->bounds;
	alpha = _matte->alpha;
	return true;
}

void ModernTrack::setTrackMatte(const Common::Rect &bounds, const Common::Array<byte> &alpha) {
	if (alpha.empty()) {
		setMatte(nullptr);
		return;
	}

	Matte *matte = new Matte();
	matte->bounds = bounds;
	matte->alpha = alpha;
	setMatte(matte);
}

UserDataView ModernTrack::userData() const {
	return UserDataView(&_info.userData, _movie.runtime().version());
}

ComponentResult ModernTrack::mediaSample(TimeValue mediaTime, bool withData, MediaSample &out) {
	ComponentResult result = kNoErr;
	SampleSource *source = _media.samples();
	uint32 number = 0;
	TimeValue start = 0;
	TimeValue duration = 0;
	SampleLocation where = SampleLocation();

	if (!source)
		result = kInvalidMedia;
	else if (!source->sampleAtTime(mediaTime, number, &start, &duration))
		result = kInvalidTime;
	else if (!source->location(number, where))
		result = kInvalidSampleNum;

	out = MediaSample();
	if (result == kNoErr) {
		out.fileOffset = (int32)where.offset;
		out.dataSize = (int32)where.size;
		out.startTime = start;
		out.duration = duration;
		out.descriptionIndex = (int32)where.descriptionId;
		out.sampleCount = 1;
		out.flags = source->isSync(number) ? 0 : 1;

		if (withData)
			result = source->read(number, out.data);
	}

	_movie.runtime().setError(result);
	return result;
}

const SampleDescription *ModernTrack::sampleDescription(int32 index) const {
	return index < 1 ? nullptr : _info.media.samples.description((uint32)index);
}

ComponentResult ModernTrack::mediaTimeToSample(TimeValue mediaTime, int32 &sample, TimeValue *start, TimeValue *duration) const {
	SampleSource *source = _media.samples();
	uint32 number = 0;
	TimeValue found = 0;
	TimeValue length = 0;
	ComponentResult result = kNoErr;

	sample = 0;
	if (!source)
		result = kInvalidMedia;
	else if (!source->sampleAtTime(mediaTime, number, &found, &length))
		result = kInvalidTime;

	if (result == kNoErr) {
		sample = (int32)number + 1;
		if (start)
			*start = found;

		if (duration)
			*duration = length;
	}

	_movie.runtime().setError(result);
	return result;
}

ComponentResult ModernTrack::sampleToMediaTime(int32 sample, TimeValue &start, TimeValue &duration) const {
	SampleSource *source = _media.samples();
	ComponentResult result = kNoErr;

	if (!source)
		result = kInvalidMedia;
	else if (sample < 1 || !source->sampleTiming((uint32)sample - 1, start, duration))
		result = kInvalidSampleNum;

	_movie.runtime().setError(result);
	return result;
}

int32 ModernTrack::sampleCount() const {
	return (int32)_info.media.samples.sampleCount();
}

int32 ModernTrack::syncSampleCount() const {
	// A media with no table of key frames counts all of its samples
	const uint32 count = (uint32)_info.media.samples.syncSamples.size();
	return (int32)(count ? count : _info.media.samples.sampleCount());
}

Track *ModernTrack::trackReference(OSType type, int32 index) {
	// A track without references answers nothing and raises no error, whatever the arguments
	if (_info.references.empty())
		return nullptr;

	if (!type || !index) {
		_movie.runtime().setError(kParamErr);
		return nullptr;
	}

	const TrackReference *reference = _info.reference(type);
	if (!reference || index < 1 || index > (int32)reference->trackIds.size())
		return nullptr;

	return _movie.trackById(reference->trackIds[index - 1]);
}

OSType ModernTrack::nextTrackReferenceType(OSType type) const {
	const Common::Array<TrackReference> &references = _info.references;
	uint next = 0;

	if (type) {
		while (next < references.size() && references[next].type != type)
			next++;

		if (next == references.size())
			return 0;

		next++;
	}

	return next < references.size() ? references[next].type : 0;
}

int32 ModernTrack::trackReferenceCount(OSType type) {
	if (!type) {
		_movie.runtime().setError(kParamErr);
		return 0;
	}

	const TrackReference *reference = _info.reference(type);
	return reference ? (int32)reference->trackIds.size() : 0;
}

Graphics::Surface *ModernTrack::pictureAt(TimeValue movieTime, int32 &error) {
	return _movie.trackPicture(*this, movieTime, error);
}

MediaHandler *ModernTrack::trackHandler(uint32 trackId) {
	ModernTrack *other = _movie.trackById(trackId);
	return other ? other->handler() : nullptr;
}

} // End of namespace QuickTimeModern
