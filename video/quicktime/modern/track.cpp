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

#include "common/textconsole.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTimeModern {

using namespace QuickTime;

ModernMedia::ModernMedia(const MediaInfo &info) : _info(info), _manager(nullptr), _handlerInstance(nullptr), _handler(nullptr) {
}

ModernMedia::~ModernMedia() {
	if (_handlerInstance && _manager)
		_manager->close(_handlerInstance);
}

ComponentResult ModernMedia::openData(QuickTime::ComponentManager &manager, const DataRef &movieRef, DataRefResolver *resolver) {
	ComponentResult error = kNoErr;
	_data.reset(DataSource::open(manager, movieRef, error));
	if (!_data)
		return error;

	_samples.reset(new SampleSource(_info, *_data));
	return kNoErr;
}

ComponentResult ModernMedia::openHandler(QuickTime::ComponentManager &manager, MediaHost &host, const MediaInit &init) {
	const ComponentID id = manager.findNext(0, describeMediaHandler(_info.type));
	if (!id)
		return kNoMediaHandler;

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
		_layer(info.layer), _volume(info.volume), _balance(info.media.balance), _matrix(info.matrix), _displayMatrix(info.matrix), _media(info.media),
		_active(false), _opaque(true), _displayDirty(true), _nextTaskTime(-1) {
	_graphicsMode.mode = info.media.graphicsMode;
	for (uint i = 0; i < 3; i++)
		_graphicsMode.opColor[i] = info.media.opColor[i];

	_edits.build(info.edits, info.hasEditList, (TimeValue)info.duration, movie.timeScale(), info.media.timeScale, (TimeValue)info.media.duration);
}

ModernTrack::~ModernTrack() {
}

void ModernTrack::setEnabled(bool enabled) {
	setUsage(enabled ? kUsageEnabled : 0, kUsageEnabled);
}

void ModernTrack::setLayer(int16 layer) {
	_layer = layer;
	_movie.trackChanged(this);
}

void ModernTrack::setMatrix(const Matrix &matrix) {
	_matrix = matrix;
	_displayDirty = true;
	_movie.trackChanged(this);
}

void ModernTrack::setVolume(int16 volume) {
	_volume = volume;
}

void ModernTrack::setUsage(uint32 flags, uint32 mask) {
	_usage = (_usage & ~mask) | (flags & mask);
	_movie.trackUsageChanged(this);
}

void ModernTrack::setClip(const Region *clip) {
	_clip.reset(clip ? new Region(*clip) : nullptr);
	_displayDirty = true;
	_movie.trackChanged(this);
}

void ModernTrack::setGraphicsMode(const GraphicsMode &mode) {
	_graphicsMode = mode;
	_movie.trackChanged(this);
}

void ModernTrack::setMatte(Matte *matte) {
	_matte.reset(matte);
}

void ModernTrack::setBalance(int16 balance) {
	_balance = balance;
}

void ModernTrack::evaluate(TrackEvaluation &evaluation) {
	_active = false;
	_opaque = true;
	_nextTaskTime = -1;
}

Common::Rect ModernTrack::displayBounds() const {
	return Common::Rect();
}

Region ModernTrack::displayRegion() const {
	return Region();
}

void ModernTrack::applyDisplayState() {
	_displayDirty = false;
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
	return _clip.get();
}

int16 ModernTrack::effectiveVolume() const {
	if (_movie.volume() <= 0 || _volume <= 0)
		return 0;

	return (int16)((int32)_movie.volume() * _volume / 255);
}

void ModernTrack::setError(int32 error) {
	_movie.runtime().setError(error);
}

} // End of namespace QuickTimeModern
