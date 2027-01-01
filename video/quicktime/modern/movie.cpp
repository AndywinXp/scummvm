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

#include "video/quicktime/modern/movie.h"

#include "common/textconsole.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTimeModern {

using namespace QuickTime;

ModernMovie::ModernMovie(ModernRuntime &runtime, const Common::SharedPtr<MovieInfo> &info, const DataRef &dataRef, uint32 streamId) :
		_runtime(runtime), _info(info), _dataRef(dataRef), _streamId(streamId), _timeBase(runtime.timeBases().create()),
		_compositor(new Compositor(runtime.options().display, runtime.version())), _matrix(info->matrix), _volume(info->preferredVolume),
				_active(false),
		_hints(0), _activeStart(-1), _activeEnd(0), _rate(0), _preparedRate(0), _preparedTime(0), _trackEvaluationDirty(true), _nextTrackTaskTime(-1),
		_deferredEditsPending(false), _inTask(false), _stale(true), _language(0), _rateCallBack(nullptr), _timeCallBack(nullptr) {
}

ModernMovie::~ModernMovie() {
	for (uint i = 0; i < _tracks.size(); i++)
		delete _tracks[i];

	if (_timeBase) {
		// The callbacks belong to the time base; the movie gives them back before it goes
		if (_rateCallBack)
			_timeBase->disposeCallBack(_rateCallBack);

		if (_timeCallBack)
			_timeBase->disposeCallBack(_timeCallBack);

		_runtime.timeBases().dispose(_timeBase);
	}

	_runtime.streams().remove(_streamId);
}

ComponentResult ModernMovie::assemble() {
	warning("QuickTimeModern: the loader of the movie is not written yet");
	return kNoErr;
}

Common::Rect ModernMovie::box() const {
	return _compositor->box();
}

void ModernMovie::setBox(const Common::Rect &box) {
	_compositor->setBox(box);
}

void ModernMovie::setMatrix(const Matrix &matrix) {
	_matrix = matrix;
	_trackEvaluationDirty = true;
}

Common::Rect ModernMovie::naturalBounds() const {
	return Common::Rect();
}

TimeValue ModernMovie::getCurrentTime() const {
	return _timeBase ? _timeBase->getTime(timeScale()) : 0;
}

void ModernMovie::setCurrentTime(TimeValue time) {
	if (_timeBase)
		_timeBase->setValue(time, timeScale());

	_stale = true;
}

Fixed ModernMovie::rate() const {
	return _rate;
}

void ModernMovie::setRate(Fixed rate) {
	_rate = rate;
	if (_timeBase)
		_timeBase->setRate(rate);
}

void ModernMovie::start() {
	if (!_active)
		setActive(true);

	setRate(preferredRate());
}

void ModernMovie::stop() {
	setRate(0);
}

bool ModernMovie::isDone() const {
	return false;
}

void ModernMovie::setLoop(LoopMode mode) {
	_loop.setMode(*this, mode);
}

void ModernMovie::setActiveSegment(TimeValue start, TimeValue duration) {
	_activeStart = start;
	_activeEnd = start < 0 ? 0 : start + duration;
}

void ModernMovie::preroll(TimeValue time, Fixed rate) {
	updateTrackMediaTimes(time, rate == 1 ? 0 : rate);
}

void ModernMovie::step(int32 frames) {
}

TimeValue ModernMovie::nextInterestingTime(uint32 flags, TimeValue from, Fixed rate, TimeValue *duration) const {
	return -1;
}

void ModernMovie::setPlayHints(uint32 flags, uint32 mask) {
	_hints = (_hints & ~mask) | (flags & mask);
}

void ModernMovie::setActive(bool active) {
	_active = active;
}

int32 ModernMovie::status() const {
	return kNoErr;
}

void ModernMovie::setVolume(int16 volume) {
	_volume = volume;
}

Audio::AudioStream *ModernMovie::audioStream() {
	return _audio.sourceCount() ? &_audio : nullptr;
}

QuickTime::Track *ModernMovie::track(uint index) {
	return index < _tracks.size() ? _tracks[index] : nullptr;
}

ModernTrack *ModernMovie::trackById(uint32 id) {
	for (uint i = 0; i < _tracks.size(); i++) {
		if (_tracks[i]->id() == id)
			return _tracks[i];
	}

	return nullptr;
}

bool ModernMovie::needsRender() const {
	return _compositor->needsRender() || _stale;
}

const Graphics::Surface *ModernMovie::render() {
	warning("QuickTimeModern: the movie does not draw yet");
	_stale = false;
	_compositor->clearDamage();
	return &_compositor->surface().rawSurface();
}

bool ModernMovie::paletteChanged() const {
	return _compositor->paletteChanged();
}

const byte *ModernMovie::palette() const {
	return runtime().options().display.isIndexed() ? _compositor->palette() : nullptr;
}

Fixed ModernMovie::preferredRate() const {
	return _info->preferredRate ? _info->preferredRate : 0x10000;
}

void ModernMovie::activeSegment(TimeValue &start, TimeValue &end) const {
	start = _activeStart;
	end = _activeStart < 0 ? duration() : _activeEnd;
}

bool ModernMovie::taskMovie(uint32 flags) {
	if (_inTask && _runtime.version() >= kVersion4_12)
		return false;

	_inTask = true;
	_inTask = false;
	return false;
}

void ModernMovie::updateMovie() {
	_stale = true;
}

void ModernMovie::invalidateRegion(const Region *region) {
	_stale = true;
}

ComponentResult ModernMovie::updateTrackMediaTimes(TimeValue movieTime, Fixed rate) {
	_preparedTime = movieTime;
	_preparedRate = rate ? rate : preferredRate();
	return kNoErr;
}

void ModernMovie::selectAlternates() {
}

void ModernMovie::setLanguage(int32 language) {
	_language = language;
	selectAlternates();
}

void ModernMovie::trackChanged(ModernTrack *track) {
	_trackEvaluationDirty = true;
	_nextTrackTaskTime = -1;
}

void ModernMovie::trackUsageChanged(ModernTrack *track) {
	_deferredEditsPending = true;
	_trackEvaluationDirty = true;
}

void ModernMovie::selectMasterClock() {
}

} // End of namespace QuickTimeModern
