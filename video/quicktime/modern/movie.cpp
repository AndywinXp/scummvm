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
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/transfer.h"
#include "video/quicktime/modern/vr_support.h"
#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_actions_track.h"
#include "video/quicktime/modern/wired_events.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The depth that the quality bits of a media are compared with: a 24 bit display is a 32 bit one
// for the toolbox
int displayDepthOf(const DisplayModel &display) {
	switch (display.depth) {
	case 15:
		return 16;
	case 24:
		return 32;
	default:
		return display.depth;
	}
}

// The stream of the sound of a track, 0 when the track has none: what joins the mix of the movie
SoundOutput *soundOutputOf(ModernTrack *track) {
	MediaHandler *handler = track->handler();
	return handler ? handler->soundOutput() : nullptr;
}

} // End of anonymous namespace

ModernMovie::ModernMovie(ModernRuntime &runtime, const Common::SharedPtr<MovieInfo> &info, const DataRef &dataRef, uint32 streamId) :
		_runtime(runtime), _info(info), _dataRef(dataRef), _streamId(streamId), _timeBase(runtime.timeBases().create()),
		_compositor(new Compositor(runtime.options().display, runtime.version())), _manageCursor(true), _popupInSurface(true),
		_standardController(nullptr), _matrix(info->matrix), _hasClip(false), _hasDisplayClip(false), _autoAlternates(true),
		_volume(info->preferredVolume), _soundVolume(runtime.version() >= kVersion4_12 ? info->preferredVolume : 255), _active(false),
		_hints(0), _previewState(kUsageInMovie), _duration((TimeValue)info->duration), _activeStart(-1), _activeEnd(0), _rate(0), _effectiveRate(0),
		_preparedRate(0), _preparedTime(0), _trackEvaluationDirty(true), _nextTrackTaskTime(-1), _deferredEditsPending(false), _taskTime(0),
		_taskTimeKnown(false), _inTask(false), _settling(false), _screenLocked(false), _stale(true), _paletteReported(false), _language(0),
		_rateCallBack(nullptr), _timeCallBack(nullptr), _masterClockTrack(nullptr), _drawingCompleteProc(nullptr), _drawingCompleteRefCon(nullptr),
		_drawingCompleteFlags(0), _parentTrack(nullptr), _boxValid(false), _hasPendingUncover(false), _hasCompositeArea(false), _hasActiveVisualMedia(false),
		_activationChangesPending(false), _regionInvalidated(false) {
	if (_duration < 0)
		_duration = 0;
}

ModernMovie::~ModernMovie() {
	// The actions go first: they act on the controller, the player and the tracks
	enableWiredActions(false);

	// The player and what it reads go before the tracks that it reads from
	_controller.reset();
	_standardController = nullptr;
	_hiddenController.reset();
	_vr.reset();

	_loop.release(*this);

	// The streams of the sound tracks leave the mix before the handlers that own them go
	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if (!track->inMix())
			continue;

		SoundOutput *output = soundOutputOf(track);
		if (output)
			_audio.removeSource(output);

		track->setInMix(false);
	}

	for (uint i = 0; i < _tracks.size(); i++)
		delete _tracks[i];

	if (_timeBase) {
		// The callbacks belong to the time base; the movie gives them back before it gives the time
		// base back
		if (_rateCallBack)
			_timeBase->disposeCallBack(_rateCallBack);

		if (_timeCallBack)
			_timeBase->disposeCallBack(_timeCallBack);

		_runtime.timeBases().dispose(_timeBase);
	}

	_runtime.streams().remove(_streamId);
}

ComponentResult ModernMovie::assemble() {
	if (!_timeBase)
		return kMemFullErr;

	const TimeScale scale = timeScale();
	if (scale <= 0)
		return kBadPublicMovieAtom;

	_timeBase->setStartTime(TimeRecord(0, scale));
	_timeBase->setStopTime(TimeRecord(_duration, scale));
	_timeBase->setValue((TimeValue)_info->currentTime, scale);

	setBackground();

	_hasClip = !_info->clip.empty() && decodeQuickDrawRegion(_info->clip, _clip);

	for (uint i = 0; i < _info->tracks.size(); i++)
		_tracks.push_back(new ModernTrack(*this, _info->tracks[i], i));

	recomputeDuration();

	// Each media gets its data and its handler; the handler is told what the movie is like
	QuickTime::ComponentManager &manager = _runtime.components();
	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		const TrackInfo &trackInfo = _info->tracks[i];

		if (!trackInfo.matte.empty()) {
			Matte *matte = new Matte();
			if (_runtime.icm().decodeMatte(trackInfo.matte, *matte) == kNoErr) {
				// the picture of the matte holds its light, and the track shows where it is dark
				for (uint k = 0; k < matte->alpha.size(); k++)
					matte->alpha[k] = (byte)(255 - matte->alpha[k]);

				matte->shortRows = true;
				track->setMatte(matte);
			} else {
				delete matte;
			}
		}

		ComponentResult error = track->media().openData(manager, _dataRef, _runtime.options().dataRefs);

		if (error == kNoErr) {
			MediaInit init;
			init.movieTimeScale = scale;
			init.mediaTimeScale = track->media().timeScale();
			init.movieDuration = _duration;
			init.trackDuration = track->duration();
			init.mediaDuration = track->media().duration();
			init.effectiveRate = _effectiveRate;
			init.volume = track->effectiveVolume();
			init.width = track->width();
			init.height = track->height();
			track->updateDisplayMatrix();
			init.displayMatrix = track->displayMatrix();

			error = track->media().openHandler(manager, *track, init);
			if (error == kNoErr) {
				TimeValue start, end;
				activeSegment(start, end);
				track->handler()->setActiveSegment(start < 0 ? 0 : start, end);
				updateAudioSource(track);
			}
		}

		if (error != kNoErr) {
			// The track stays, disabled; a reference that cannot be resolved is not reported
			track->markUnusable();
			if (error != kCouldNotResolveDataRef)
				_runtime.setError(error);
		}
	}

	// A track that has an input map makes the handlers look at the references of the tracks before
	// the first picture
	for (uint i = 0; i < _info->tracks.size(); i++) {
		if (!_info->tracks[i].media.inputMap.empty())
			_deferredEditsPending = true;
	}

	armCallBacks();
	rebuildActiveList();
	selectAlternates();

	// The hints that a track asks for in its preload settings are given to its media, as a movie
	// that is read from its file does once the handlers are in place
	for (uint i = 0; i < _tracks.size() && i < _info->tracks.size(); i++) {
		const uint32 hints = _info->tracks[i].load.defaultHints;
		if (hints && _tracks[i]->handler())
			_tracks[i]->handler()->setPlayHints(hints, hints);
	}

	selectMasterClock();

	// A QuickTime VR movie has a player, which the handlers of its tracks and its controller work
	// with
	_vr.reset(VrSupport::create(*this));
	if (_vr) {
		_vr->setManageCursor(_manageCursor);
		_controller.reset(_vr->makeController());
		_controller->setPopupInSurface(_popupInSurface);
	}

	// The first evaluation makes the box and the pictures of the tracks
	_trackEvaluationDirty = true;
	_boxValid = false;
	evaluateTracks(-1);

	// The view starts in a node, and the movie shows what that node is made of
	if (_vr)
		_vr->movieAssembled();

	return kNoErr;
}

void ModernMovie::setBackground() {
	// What no track covers is white, the colour that the window of a movie is erased with
	const DisplayModel &display = _runtime.options().display;
	if (!display.isIndexed()) {
		_compositor->setBackground(display.frameFormat().RGBToColor(255, 255, 255));
		return;
	}

	// A display that follows the movie shows its colour table
	DescriptionPalette moviePicture;
	if (display.depth == 8 && display.paletteMode == DisplayModel::kPaletteMovie && moviePalette(*_info, moviePicture))
		_compositor->setPalette(moviePicture.rgb, moviePicture.colors, 0);

	const byte *palette = _compositor->palette();
	uint lightest = 0;
	int highest = -1;
	for (uint i = 0; i < display.paletteSize(); i++) {
		const int level = palette[i * 3] + palette[i * 3 + 1] + palette[i * 3 + 2];
		if (level > highest) {
			highest = level;
			lightest = i;
		}
	}

	_compositor->setBackground(lightest);
}

void ModernMovie::recomputeDuration() {
	TimeValue longest = 0;
	for (uint i = 0; i < _tracks.size(); i++)
		longest = MAX(longest, _tracks[i]->duration());

	// A movie without tracks keeps the duration of its header
	if (longest == 0 && (TimeValue)_info->duration > 0)
		longest = (TimeValue)_info->duration;

	_duration = longest;
	const TimeValue stop = _activeStart >= 0 && longest > _activeEnd ? _activeEnd : longest;
	if (_timeBase) {
		_timeBase->setStopTime(TimeRecord(stop, timeScale()));
		forgetTaskTime();
	}
}

// Geometry

Common::Rect ModernMovie::box() const {
	ensureBox();
	return _movieBox;
}

void ModernMovie::ensureBox() const {
	if (_boxValid)
		return;

	ModernMovie *self = const_cast<ModernMovie *>(this);
	self->_trackEvaluationDirty = true;
	self->evaluateTracks(-1);
}

Common::Rect ModernMovie::naturalBounds() const {
	ensureBox();
	return _naturalBox;
}

void ModernMovie::setBox(const Common::Rect &box) {
	if (!box.isValidRect()) {
		_runtime.setError(kInvalidRect);
		return;
	}

	// A matrix that is not turned is made again from the natural box, keeping the flips
	if (matrixType(_matrix) < kMatrixRotate) {
		const int32 horizontalSign = _matrix.m[0][0] < 0 ? -1 : 1;
		const int32 verticalSign = _matrix.m[1][1] < 0 ? -1 : 1;
		matrixIdentity(_matrix);
		_matrix.m[0][0] *= horizontalSign;
		_matrix.m[1][1] *= verticalSign;
		invalidateDisplay();
	}

	const Common::Rect oldBox = this->box();

	// The box is not scaled while an error that nobody has read is waiting
	if (_runtime.pendingError() != 0) {
		_stale = true;
		return;
	}

	const bool noPicture = _naturalBox.isEmpty();
	Fixed horizontalScale = 0x10000;
	Fixed verticalScale = 0x10000;

	if (oldBox.right == oldBox.left)
		_matrix.m[0][0] = 0;
	else
		horizontalScale = fixDiv(box.right - box.left, oldBox.right - oldBox.left);

	if (oldBox.bottom == oldBox.top)
		_matrix.m[1][1] = 0;
	else
		verticalScale = fixDiv(box.bottom - box.top, oldBox.bottom - oldBox.top);

	matrixScale(_matrix, horizontalScale, verticalScale, (Fixed)((int32)oldBox.left * 65536), (Fixed)((int32)oldBox.top * 65536));
	matrixTranslate(_matrix, (Fixed)((int32)(box.left - oldBox.left) * 65536), (Fixed)((int32)(box.top - oldBox.top) * 65536));
	invalidateDisplay();

	// A movie that shows nothing has no box to scale: the matrix keeps a size
	if (noPicture) {
		if (_matrix.m[0][0] == 0)
			_matrix.m[0][0] = 0x10000;

		if (_matrix.m[1][1] == 0)
			_matrix.m[1][1] = 0x10000;

		invalidateDisplay();
	}

	if (_autoAlternates)
		selectAlternates();

	_stale = true;
}

void ModernMovie::setMatrix(const Matrix &matrix) {
	if (matrixEqual(matrix, _matrix))
		return;

	_matrix = matrix;
	invalidateDisplay();
	_stale = true;
}

void ModernMovie::invalidateDisplay() {
	_trackEvaluationDirty = true;
	_boxValid = false;

	// What was shown before cannot be compared with what will be: nothing is uncovered
	_hasPendingUncover = false;
	_pendingUncover.clear();
	_previousVisible.clear();

	for (uint i = 0; i < _tracks.size(); i++)
		_tracks[i]->invalidateDisplay();
}

// Time

TimeValue ModernMovie::getCurrentTime() const {
	return _timeBase ? _timeBase->getTime(timeScale()) : 0;
}

TimeValue ModernMovie::pictureTime() const {
	return _taskTimeKnown ? _taskTime : getCurrentTime();
}

void ModernMovie::setCurrentTime(TimeValue time) {
	if (!_timeBase)
		return;

	if (_timeCallBack)
		_timeCallBack->cancel();

	const TimeValue oldTime = getCurrentTime();
	if (_preparedRate && _preparedTime != oldTime)
		_preparedRate = 0;

	_timeBase->setValue(time, timeScale());
	forgetTaskTime();

	// A time that moved against the direction of play puts the tracks that ended back in play
	const TimeValue newTime = getCurrentTime();
	if (_effectiveRate >= 0 ? newTime < oldTime : newTime > oldTime)
		_trackEvaluationDirty = true;

	timeChanged(false);
	_stale = true;

	if (_controller)
		_controller->movieChanged();
	else if (_hiddenController)
		_hiddenController->movieChanged();
}

void ModernMovie::setCurrentTimeForNextTask(TimeValue time) {
	setCurrentTime(time);

	// The task that is running made the picture of the time that was, and the next one makes the picture of the new time
	_stale = false;
}

void ModernMovie::timeChanged(bool fromCallBack) {
	if (fromCallBack)
		_trackEvaluationDirty = true;

	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if (track->enabled() && track->handler())
			track->handler()->timeJumped();
	}

	if (_timeCallBack && !_timeCallBack->isArmed())
		_timeCallBack->callMeWhen(timeCallBack, this, 0, 0, 0);
}

Fixed ModernMovie::rate() const {
	return _rate;
}

void ModernMovie::setRate(Fixed rate) {
	if (_rate == rate || !_timeBase)
		return;

	CallBack *callback = _rateCallBack;

	// Going from a stop to a play prepares the handlers first, unless that was done for this rate
	if (rate && !_rate) {
		if (!_preparedRate || rate != _preparedRate)
			preroll(getCurrentTime(), rate);

		_preparedRate = 0;
	}

	if (callback)
		callback->cancel();

	_timeBase->setRate(rate);
	forgetTaskTime();
	rateChanged(callback);

	if (_controller)
		_controller->movieChanged();
	else if (_hiddenController)
		_hiddenController->movieChanged();
}

void ModernMovie::rateChanged(CallBack *callback) {
	forgetTaskTime();
	_rate = _timeBase->rate();
	const Fixed effective = _timeBase->effectiveRate();

	// A turn of the direction puts the tracks that ended in the other direction back in play
	if ((_effectiveRate < 0) != (effective < 0))
		_trackEvaluationDirty = true;

	_effectiveRate = effective;

	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if (track->enabled() && track->handler())
			track->handler()->setRate(effective);
	}

	if (callback)
		callback->callMeWhen(rateCallBack, this, kTriggerRateChange, 0, 0);
}

void ModernMovie::armCallBacks() {
	if (!_timeBase || _rateCallBack)
		return;

	_effectiveRate = _timeBase->effectiveRate();
	_rateCallBack = _timeBase->newCallBack(kCallBackAtRate);
	if (_rateCallBack)
		_rateCallBack->callMeWhen(rateCallBack, this, kTriggerRateChange, 0, 0);

	_timeCallBack = _timeBase->newCallBack(kCallBackAtTimeJump);
	if (_timeCallBack)
		_timeCallBack->callMeWhen(timeCallBack, this, 0, 0, 0);
}

void ModernMovie::rateCallBack(CallBack *callback, void *refCon) {
	((ModernMovie *)refCon)->rateChanged(callback);
}

void ModernMovie::timeCallBack(CallBack *callback, void *refCon) {
	((ModernMovie *)refCon)->timeChanged(true);
}

void ModernMovie::start() {
	if (!_active) {
		const ComponentResult error = activate(true);
		if (error != kNoErr) {
			_runtime.setError(error);
			return;
		}

		// An error that nobody has read yet stops the start after the activation
		if (_runtime.pendingError() != 0)
			return;
	}

	updateTrackMediaTimes(getCurrentTime(), 0);
	setRate(preferredRate());
}

void ModernMovie::stop() {
	setRate(0);
}

bool ModernMovie::isDone() const {
	if (!_timeBase)
		return false;

	const int16 status = _timeBase->status();
	return _rate < 0 ? (status & kTimeBaseBeforeStartTime) != 0 : (status & kTimeBaseAfterStopTime) != 0;
}

void ModernMovie::setLoop(LoopMode mode) {
	_loop.setMode(*this, mode);

	// The controller has the mode too: what it answers and what it does at the end of the range follow the movie
	StandardController *controller = _standardController ? _standardController : _hiddenController.get();
	if (controller)
		controller->loopModeChanged(mode);
}

void ModernMovie::controllerMovieChanged() {
	StandardController *controller = _standardController ? _standardController : _hiddenController.get();
	if (controller)
		controller->movieChanged();
}

void ModernMovie::setActiveSegment(TimeValue start, TimeValue duration) {
	if (!_timeBase)
		return;

	// The same segment as before changes nothing
	if ((start < 0) == (_activeStart < 0)) {
		if (_activeStart < 0)
			return;

		if (start == _activeStart && _activeEnd - duration == _activeStart)
			return;
	}

	TimeValue segmentStart = start;
	TimeValue segmentEnd = start + duration;
	if (start < 0) {
		segmentStart = 0;
		segmentEnd = _duration;
	}

	if (segmentEnd > _duration)
		segmentEnd = _duration;

	if (start >= 0) {
		_activeStart = segmentStart;
		_activeEnd = segmentEnd;
	} else {
		_activeStart = -1;
	}

	_timeBase->setStartTime(TimeRecord(segmentStart, timeScale()));
	_timeBase->setStopTime(TimeRecord(segmentEnd, timeScale()));
	forgetTaskTime();

	for (uint i = 0; i < _tracks.size(); i++) {
		if (_tracks[i]->handler())
			_tracks[i]->handler()->setActiveSegment(segmentStart, segmentEnd);
	}
}

void ModernMovie::activeSegment(TimeValue &start, TimeValue &end) const {
	start = _activeStart;
	end = _activeStart < 0 ? _duration : _activeEnd;
}

void ModernMovie::preroll(TimeValue time, Fixed rate) {
	updateTrackMediaTimes(time, rate == 1 ? 0 : rate);
}

ComponentResult ModernMovie::updateTrackMediaTimes(TimeValue movieTime, Fixed rate) {
	const Fixed effective = rate ? rate : preferredRate();
	evaluateTracks(movieTime);

	ComponentResult first = kNoErr;
	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if (!track->enabled() || !track->handler())
			continue;

		if (_trackEvaluationDirty || track->displayStateDirty())
			track->applyDisplayState(track->displayStateDirty(), _trackEvaluationDirty);

		const ComponentResult error = track->handler()->preroll(movieTime, effective);
		if (error != kNoErr && first == kNoErr)
			first = error;
	}

	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if (track->enabled() && track->handler())
			track->handler()->prerollDone();
	}

	_trackEvaluationDirty = false;
	_preparedRate = effective;
	_preparedTime = movieTime;
	_runtime.setError(first);
	return first;
}

void ModernMovie::setPlayHints(uint32 flags, uint32 mask) {
	_hints = (_hints & ~mask) | (flags & mask);

	for (uint i = 0; i < _tracks.size(); i++) {
		if (_tracks[i]->handler())
			_tracks[i]->handler()->setPlayHints(flags, mask);
	}
}

Fixed ModernMovie::preferredRate() const {
	return _info->preferredRate ? _info->preferredRate : 0x10000;
}

// Activity, selection and status

ComponentResult ModernMovie::activate(bool active) {
	if (_active == active)
		return kNoErr;

	_active = active;

	if (!active) {
		// What was worked out for a movie that played is not kept
		_trackEvaluationDirty = true;
		_preparedRate = 0;
		_visible.clear();
		_previousVisible.clear();
		_compositeArea.clear();
		_hasCompositeArea = false;
		_hasPendingUncover = false;
		_pendingUncover.clear();
	}

	ComponentResult first = kNoErr;
	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if (!track->enabled() || !track->handler())
			continue;

		const ComponentResult error = track->handler()->setActive(active);
		if (error != kNoErr && first == kNoErr)
			first = error;
	}

	return first;
}

void ModernMovie::setActive(bool active) {
	_runtime.setError(activate(active));
}

int32 ModernMovie::status() const {
	return statusWithTrack(nullptr);
}

int32 ModernMovie::statusWithTrack(Track **firstProblem) const {
	if (firstProblem)
		*firstProblem = nullptr;

	for (uint i = 0; i < _tracks.size(); i++) {
		if (!_tracks[i]->enabled() || !_tracks[i]->handler())
			continue;

		const int32 answer = _tracks[i]->handler()->status();
		if (answer != kNoErr) {
			if (firstProblem)
				*firstProblem = _tracks[i];

			return answer;
		}
	}

	return kNoErr;
}

// Sound

void ModernMovie::setVolume(int16 volume) {
	_volume = volume;
	_soundVolume = volume;

	for (uint i = 0; i < _tracks.size(); i++)
		_tracks[i]->applyEffectiveVolume();
}

Audio::AudioStream *ModernMovie::audioStream() {
	return _audio.sourceCount() ? &_audio : nullptr;
}

void ModernMovie::updateAudioSource(ModernTrack *track) {
	SoundOutput *output = soundOutputOf(track);
	if (!output)
		return;

	const bool wanted = track->enabled() && track->usable();
	if (wanted && !track->inMix())
		_audio.addSource(output);
	else if (!wanted && track->inMix())
		_audio.removeSource(output);

	track->setInMix(wanted);
}

// Tracks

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

void ModernMovie::trackChanged(ModernTrack *track) {
	_trackEvaluationDirty = true;
	_boxValid = false;
}

void ModernMovie::trackEditsChanged(ModernTrack *track) {
	recomputeDuration();
	_trackEvaluationDirty = true;
	_boxValid = false;
}

void ModernMovie::trackUsageChanged(ModernTrack *track) {
	_deferredEditsPending = true;
	_trackEvaluationDirty = true;
}

void ModernMovie::processDeferredEdits() {
	if (!_deferredEditsPending)
		return;

	_deferredEditsPending = false;
	for (uint i = 0; i < _tracks.size(); i++) {
		if (_tracks[i]->handler())
			_tracks[i]->handler()->trackReferencesChanged();
	}
}

void ModernMovie::rebuildActiveList() {
	_trackEvaluationDirty = true;
	_boxValid = false;

	// Highest layer first (it is drawn first, at the back), tracks of a layer in file order; the
	// tracks that change their own matrix come before the others
	Common::Array<ModernTrack *> moving;
	Common::Array<ModernTrack *> still;

	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if (!track->enabled() || !(_previewState & track->usage()) || !track->handler())
			continue;

		Common::Array<ModernTrack *> &list = track->matrixDirty() ? moving : still;
		uint place = 0;
		while (place < list.size() && list[place]->layer() >= track->layer())
			place++;

		list.insert_at(place, track);
	}

	_activeTracks = moving;
	for (uint i = 0; i < still.size(); i++)
		_activeTracks.push_back(still[i]);
}

void ModernMovie::selectAlternates() {
	selectAlternatesBy(false);
}

void ModernMovie::setLanguage(int32 language) {
	_language = language;
	selectAlternatesBy(true);
}

void ModernMovie::selectAlternatesBy(bool requireLanguageMatch) {
	const int effectiveDepth = displayDepthOf(_runtime.options().display);
	uint32 previous = 0;

	for (;;) {
		// The next group, in increasing order, that has a track that can play
		uint32 group = 0;
		for (uint i = 0; i < _tracks.size(); i++) {
			const uint32 candidate = _tracks[i]->alternateGroup();
			if (_tracks[i]->usable() && candidate > previous && (candidate < group || !group))
				group = candidate;
		}

		if (!group)
			return;

		previous = group;

		Common::Array<ModernTrack *> members;
		for (uint i = 0; i < _tracks.size(); i++) {
			if (_tracks[i]->usable() && (uint32)_tracks[i]->alternateGroup() == group)
				members.push_back(_tracks[i]);
		}

		ModernTrack *firstEnabled = nullptr;
		ModernTrack *languageTrack = nullptr;
		uint languageCount = 0;
		for (uint i = 0; i < members.size(); i++) {
			if (!firstEnabled && members[i]->enabled())
				firstEnabled = members[i];

			if ((int32)members[i]->media().info().language == _language) {
				languageCount++;
				languageTrack = members[i];
			}
		}

		ModernTrack *selected = nullptr;
		if (firstEnabled && (languageCount || !requireLanguageMatch)) {
			int32 selectedLanguage;
			if (languageTrack) {
				selected = languageTrack;
				selectedLanguage = _language;
			} else {
				selected = firstEnabled;
				selectedLanguage = firstEnabled->media().info().language;
			}

			// More than one candidate of the language: the one whose depths fit the display best
			if (languageCount != 1) {
				int selectedDepth = 0;
				ModernTrack *depthFallback = nullptr;

				for (uint i = 0; i < members.size(); i++) {
					const MediaInfo &media = members[i]->media().info();
					if ((int32)media.language != selectedLanguage)
						continue;

					const int depthFlags = media.quality & 0x3F;
					for (int bit = 0; bit <= 5 && depthFlags; bit++) {
						const int depth = depthFlags & (1 << bit);
						if (!depth)
							continue;

						depthFallback = members[i];
						if (selectedDepth < depth && depth <= effectiveDepth) {
							selectedDepth = depth;
							selected = members[i];
						}
					}
				}

				if (!selectedDepth)
					selected = depthFallback;
			}
		}

		if (selected) {
			selected->setUsage(kUsageEnabled, kUsageEnabled);
			for (uint i = 0; i < members.size(); i++) {
				if (members[i] != selected)
					members[i]->setUsage(0, kUsageEnabled);
			}
		}
	}
}

void ModernMovie::selectMasterClock() {
	QuickTime::ComponentManager &manager = _runtime.components();
	ModernTrack *offering = nullptr;
	ComponentID clockId = 0;

	for (uint i = 0; i < _tracks.size() && !clockId; i++) {
		MediaHandler *handler = _tracks[i]->handler();
		if (!handler)
			continue;

		clockId = handler->offeredClock();
		if (clockId)
			offering = _tracks[i];
	}

	if (clockId && _timeBase) {
		ComponentInstance *instance = manager.open(clockId);
		if (instance) {
			_masterClockTrack = offering;
			_timeBase->setMasterClock(new ClockSource(manager, instance), nullptr);
			forgetTaskTime();
			return;
		}
	}

	// The track that gave the clock is gone: back to the clock of the system
	if (_masterClockTrack && _timeBase) {
		_timeBase->setMasterClock(ClockSource::openDefault(manager), nullptr);
		_masterClockTrack = nullptr;
		forgetTaskTime();
	}
}

void ModernMovie::setDrawingCompleteProc(DrawingCompleteProc proc, void *refCon, uint32 flags) {
	_drawingCompleteProc = proc;
	_drawingCompleteRefCon = refCon;
	_drawingCompleteFlags = flags;
}

// Evaluation of the tracks

void ModernMovie::evaluateTracks(TimeValue requestedTime) {
	if (!_timeBase)
		return;

	TimeValue movieTime = requestedTime == -1 ? getCurrentTime() : requestedTime;

	// The last tick shows the last picture
	if (_duration == movieTime)
		movieTime--;

	TrackEvaluation evaluation;
	evaluation.rate = _rate;
	evaluation.movieTime = movieTime;
	evaluation.activeEnd = _duration;
	evaluation.usageMask = _previewState;
	evaluation.hasNonOpaqueTrack = _hasActiveVisualMedia;

	bool evaluated = false;

	if (_trackEvaluationDirty) {
		evaluated = true;
		evaluation.hasNonOpaqueTrack = false;
		for (uint i = 0; i < _tracks.size(); i++)
			_tracks[i]->evaluate(evaluation);

		_nextTrackTaskTime = evaluation.nextTaskTime;
	} else if (_nextTrackTaskTime >= 0) {
		// Only the tracks that asked to be looked at again, when the time has come, are evaluated
		// again
		const bool backwards = _rate < 0;
		bool due;
		if (backwards) {
			due = movieTime < _nextTrackTaskTime;
		} else if (movieTime >= _nextTrackTaskTime) {
			const bool atEnd = _activeStart < 0 ? movieTime >= _duration && _duration == _nextTrackTaskTime : _activeEnd <= movieTime;
			due = !atEnd;
		} else {
			due = false;
		}

		if (due) {
			evaluated = true;
			evaluation.hasNonOpaqueTrack = false;

			for (uint i = 0; i < _activeTracks.size(); i++) {
				ModernTrack *track = _activeTracks[i];
				const TimeValue next = track->nextTaskTime();

				if (next >= 0) {
					const bool waiting = backwards ? movieTime >= next : movieTime < next;
					if (!waiting)
						track->evaluate(evaluation);
					else if (evaluation.nextTaskTime < 0 || (backwards ? next > evaluation.nextTaskTime : next < evaluation.nextTaskTime))
						evaluation.nextTaskTime = next;
				}

				evaluation.hasNonOpaqueTrack = evaluation.hasNonOpaqueTrack || !track->isOpaque();
			}
		}
	}

	if (!evaluated)
		return;

	_nextTrackTaskTime = evaluation.nextTaskTime;
	buildDisplayRegions(movieTime);
	_trackEvaluationDirty = false;
	_activationChangesPending = true;

	// Pictures that hide nothing need the area that they cover erased before they draw again
	if (!_hasCompositeArea)
		evaluation.hasNonOpaqueTrack = false;

	if (evaluation.hasNonOpaqueTrack) {
		_hasActiveVisualMedia = true;
	} else if (_hasActiveVisualMedia) {
		_hasActiveVisualMedia = false;
		_compositeArea.clear();
		_hasCompositeArea = false;
	}
}

void ModernMovie::buildDisplayRegions(TimeValue movieTime) {
	processDeferredEdits();

	// The box starts as the point where the movie matrix puts the origin
	const int originX = fixRound(_matrix.m[2][0]);
	const int originY = fixRound(_matrix.m[2][1]);
	Common::Rect movieBounds(originX, originY, originX, originY);
	Common::Rect naturalBounds;

	Region opaqueCoverage;

	// What the pictures in front hide of the track: a track that draws only what it shows hides its area all the same
	Region hidden;
	Region result;
	Region composite;
	bool haveComposite = false;
	uint compositeTracks = 0;
	const uint32 usage = _previewState | kUsageEnabled;
	const int count = (int)_activeTracks.size();

	// From the front to the back: what an opaque track covers is not visible in the tracks behind
	// it
	// The clip of the movie is placed by the matrix of the movie, and it limits what the tracks show and the box
	Region clipPlaced;
	Region tracksUnion;
	if (_hasClip)
		clipPlaced = transformRegion(_clip, _matrix);

	for (int i = count - 1; i >= 0; i--) {
		ModernTrack *track = _activeTracks[i];
		track->refreshModifierMatrix();
		if (!track->displayMatrixValid())
			track->updateDisplayMatrix();

		const Matrix &matrix = track->displayMatrix();
		Common::Rect bounds;
		Region modifier;
		Region region = track->ownRegion(bounds, track->modifierRegion(movieTime, modifier) ? &modifier : nullptr);

		// A track with nothing to draw has no picture, but its size is part of the box of the movie
		// and of what the clip of the movie leaves of the tracks
		if (bounds.isEmpty() && track->matrixDirty() && track->handler()->drawsNothing()) {
			Common::Rect sizeBounds;
			Region size = track->sizeRegion(sizeBounds);

			if (!sizeBounds.isEmpty() && !_boxValid && track->enabled() && (_previewState & track->usage())) {
				Common::Rect natural = sizeBounds;
				Common::Rect inMovie = sizeBounds;
				transformRect(track->matrix(), natural);
				transformRect(track->compositeMatrix(), inMovie);
				if (movieBounds.isEmpty())
					movieBounds = inMovie;
				else
					movieBounds.extend(inMovie);

				if (naturalBounds.isEmpty())
					naturalBounds = natural;
				else
					naturalBounds.extend(natural);
			}

			if (!sizeBounds.isEmpty() && !_boxValid && (track->usage() & usage) == usage)
				tracksUnion.unionWith(transformRegion(size, track->compositeMatrix()));
		}

		if (!bounds.isEmpty()) {
			if (!_boxValid && track->enabled() && (_previewState & track->usage())) {
				Common::Rect natural = bounds;
				Common::Rect inMovie = bounds;
				transformRect(track->matrix(), natural);
				transformRect(track->compositeMatrix(), inMovie);

				if (movieBounds.isEmpty())
					movieBounds = inMovie;
				else
					movieBounds.extend(inMovie);

				if (naturalBounds.isEmpty())
					naturalBounds = natural;
				else
					naturalBounds.extend(natural);
			}

			// The clip of the movie cuts the tracks as they are, without what a modifier makes of them,
			// placed by the matrices of the track and of the movie; a track counts when it has every
			// usage bit that the movie asks for
			if (!_boxValid && (track->usage() & usage) == usage) {
				Common::Rect plainBounds;
				tracksUnion.unionWith(transformRegion(track->ownRegion(plainBounds, nullptr), track->compositeMatrix()));
			}

			if (!track->hasPlayableEdit(usage, movieTime)) {
				region.clear();
			} else {
				region = transformRegion(region, matrix);

				// What the clip of the movie leaves out is not shown
				if (_hasClip)
					region.intersectWith(clipPlaced);

				region.subtract(hidden);

				if (!region.isEmpty() && !track->isOpaque())
					haveComposite = true;

				if (track->isOpaque() && !track->usesComposite())
					opaqueCoverage.unionWith(region);

				if ((track->isOpaque() || track->drawsOver()) && !track->usesComposite())
					hidden.unionWith(region);

				result.unionWith(region);
			}
		} else {
			region.clear();
		}

		// A track is drawn through the composite when a track in front of it, or itself, hides
		// nothing over its picture
		bool needsComposite = false;
		if (haveComposite) {
			for (int j = i; j < count && !needsComposite; j++) {
				const ModernTrack *front = _activeTracks[j];
				if (front->isOpaque())
					continue;

				Region common = region;
				common.intersectWith(j == i ? region : front->visibleRegion());
				needsComposite = !common.isEmpty();
			}

			if (!needsComposite) {
				composite.subtract(region);
			} else {
				compositeTracks++;
				composite.unionWith(region);
				if (compositeTracks == 1)
					composite.subtract(opaqueCoverage);
			}
		}

		// What the display clip of the movie leaves out is not drawn, though it still hides what lies behind it
		if (_hasDisplayClip)
			region.intersectWith(_displayClip);

		track->setVisible(region, needsComposite);
	}

	if (!_boxValid) {
		// What the clip leaves of the tracks limits the box, and the clip as it is limits the natural one
		if (_hasClip) {
			Region limit = tracksUnion;
			limit.intersectWith(clipPlaced);
			if (!movieBounds.isEmpty())
				movieBounds.clip(limit.bounds());

			if (!naturalBounds.isEmpty())
				naturalBounds.clip(_clip.bounds());
		}

		_movieBox = movieBounds;
		_naturalBox = naturalBounds;
		_boxValid = true;
		updateCompositor(movieBounds);
	}

	if (_hasDisplayClip) {
		composite.intersectWith(_displayClip);
		result.intersectWith(_displayClip);
	}

	_compositeArea = composite;
	_hasCompositeArea = haveComposite;
	saveVisibleRegion(result);
}

void ModernMovie::saveVisibleRegion(const Region &current) {
	// What was shown before this evaluation stays until the uncovered part of it has been erased
	if (!_hasPendingUncover && !_previousVisible.isEmpty()) {
		_pendingUncover = _previousVisible;
		_hasPendingUncover = true;
	}

	_visible = current;
	_previousVisible = current;
}

void ModernMovie::handleActivationChanges() {
	_activationChangesPending = false;
	if (!_hasPendingUncover)
		return;

	Region uncovered = _pendingUncover;
	_pendingUncover.clear();
	_hasPendingUncover = false;

	// What was visible and is not any more shows the background
	uncovered.subtract(_previousVisible);
	_uncovered = uncovered;
	if (!uncovered.isEmpty())
		eraseRegion(uncovered);
}

void ModernMovie::eraseRegion(const Region &area, bool quickDraw) {
	if (area.isEmpty() || _compositor->box().isEmpty())
		return;

	_compositor->erase(area, quickDraw);
}

Common::Rect ModernMovie::pictureBox(const Common::Rect &movieBox) const {
	if (!_controller || !_controller->isVisible())
		return movieBox;

	// The bar hangs under the movie; a movie without a picture is the bar alone
	if (movieBox.isEmpty())
		return Common::Rect(0, 0, _controller->widthWithoutPicture(), _controller->extraHeight());

	return Common::Rect(movieBox.left, movieBox.top, movieBox.right, movieBox.bottom + _controller->extraHeight());
}

void ModernMovie::updateCompositor(const Common::Rect &movieBox) {
	const Common::Rect newBox = pictureBox(movieBox);

	if (_controller)
		_controller->layoutChanged();

	if (newBox == _compositor->box())
		return;

	// A new surface is empty: every track draws again
	_compositor->setBox(newBox);
	_regionInvalidated = true;
	_stale = true;
	for (uint i = 0; i < _tracks.size(); i++)
		_tracks[i]->requestRedraw();
}

// Task

bool ModernMovie::taskMovie(uint32 flags) {
	return (runTask(flags) & kResultDrew) != 0;
}

// The loops of a task that come after the actions walk the chain of tracks from the head that the task read at its start: the
// actions may have put the tracks in another order, and the tracks that are now before that head are not visited
static uint startOfChain(const Common::Array<ModernTrack *> &chain, const ModernTrack *head) {
	if (!head)
		return chain.size();

	for (uint i = 0; i < chain.size(); i++) {
		if (chain[i] == head)
			return i;
	}

	return 0;
}

uint32 ModernMovie::runTask(uint32 taskFlags) {
	if (_inTask && _runtime.version() >= kVersion4_12)
		return 0;

	_inTask = true;
	const bool screenLock = (taskFlags & kMovieTaskScreenLocked) != 0;
	_screenLocked = screenLock;

	if (!screenLock)
		_runtime.timeBases().dispatchPending(0);

	uint32 result = 0;
	bool drewFrame = false;
	bool drewVisualFrame = false;

	if (_active && _timeBase) {
		processDeferredEdits();

		TimeValue movieTime = 0;
		uint32 flagsIn = 0;
		taskTimeAndFlags(taskFlags, movieTime, flagsIn);

		ModernTrack *chainHead = _activeTracks.empty() ? nullptr : _activeTracks[0];

		// The tracks that move by themselves are first; a track that has idle actions to run says so
		bool idleActionsPending = false;
		uint selfMoving = 0;
		while (selfMoving < _activeTracks.size() && _activeTracks[selfMoving]->matrixDirty()) {
			uint32 trackResult = 0;
			_activeTracks[selfMoving]->handler()->task(flagsIn, movieTime, trackResult);
			idleActionsPending = idleActionsPending || (trackResult & kResultActions) != 0;
			selfMoving++;
		}

		// From 4.1.2 a task that is asked to skip the actions does no more than that
		const bool skipRest = _runtime.version() >= kVersion4_12 && (taskFlags & kMovieTaskSkipActions);
		if (!skipRest) {
			// The idle actions that the tracks queued run before the tracks are looked at, unless the movie is a
			// movie of a track: each track that has actions is asked whether it has some, without drawing
			if (_wired && _runtime.version() >= kVersion4_12 && !(taskFlags & kMovieTaskChildMovie)) {
				bool actionsRan = false;
				for (uint i = 0; i < _tracks.size(); i++) {
					MediaHandler *handler = _tracks[i]->handler();
					if (!handler || !handler->hasCharacteristic(MKTAG('a', 'c', 't', 'n')))
						continue;

					uint32 trackResult = 0;
					handler->task(flagsIn | kTaskNoDraw | kTaskReportOnly, movieTime, trackResult);
					if (trackResult & kResultActions) {
						handler->doIdleActions();
						actionsRan = true;
					}
				}

				// The actions may have moved the movie
				if (actionsRan)
					taskTimeAndFlags(taskFlags, movieTime, flagsIn);
			}

			bool displayStateChanged = _trackEvaluationDirty;
			_uncovered.clear();
			evaluateTracks(movieTime);

			if (_activationChangesPending && !screenLock) {
				displayStateChanged = true;
				handleActivationChanges();
			}

			const uint firstTrack = startOfChain(_activeTracks, chainHead);
			bool direct = _hasActiveVisualMedia;
			Common::Rect dirtyRect;

			if (_hasActiveVisualMedia) {
				const Common::Rect movieBounds = _hasCompositeArea ? _compositeArea.bounds() : _movieBox;

				if (_regionInvalidated || displayStateChanged) {
					dirtyRect = movieBounds;
					direct = false;
				} else {
					// A track that is drawn through the composite and has a frame due makes the whole
					// composite area draw again
					for (uint i = firstTrack; i < _activeTracks.size(); i++) {
						ModernTrack *track = _activeTracks[i];
						if (!track->needsComposite() || !track->width() || !track->height())
							continue;

						uint32 dirtyFlags = 0;
						track->handler()->task(flagsIn | kTaskReportOnly | kTaskVisible, movieTime, dirtyFlags);

						const Common::Rect trackBounds = track->visibleRegion().bounds();
						if ((dirtyFlags & kResultDue) || (!dirtyRect.isEmpty() && dirtyRect.intersects(trackBounds))) {
							direct = false;
							dirtyRect = movieBounds;
							break;
						}
					}
				}

				// The area of the pictures that hide nothing starts again from the background
				if (!direct && _hasCompositeArea) {
					Region area = _compositeArea;
					area.intersectRect(dirtyRect);

					// A picture seen through a matte is drawn with QuickDraw, which erases what is under it as well
					bool matted = false;
					for (uint i = 0; i < _activeTracks.size(); i++)
						matted = matted || (_activeTracks[i]->needsComposite() && _activeTracks[i]->matte());

					eraseRegion(area, matted);
				}
			} else {
				direct = false;
			}

			if (displayStateChanged && !direct) {
				for (uint i = firstTrack; i < _activeTracks.size(); i++) {
					ModernTrack *track = _activeTracks[i];
					if (track->width() && track->height())
						track->applyDisplayState(track->displayStateDirty(), displayStateChanged);
				}

				displayStateChanged = false;
			}

			for (uint i = firstTrack; i < _activeTracks.size(); i++) {
				ModernTrack *track = _activeTracks[i];
				MediaHandler *handler = track->handler();
				bool taskTrack = true;

				if (track->width() && track->height()) {
					if (!screenLock || handler->hasCharacteristic(kAudioCharacteristic)) {
						const bool update = track->displayStateDirty() || displayStateChanged;
						if (update && direct)
							taskTrack = false;
						else if (update)
							track->applyDisplayState(track->displayStateDirty(), displayStateChanged);
					} else {
						taskTrack = false;
					}
				}

				if (!taskTrack)
					continue;

				uint32 trackFlags = flagsIn;
				if (track->boundsDirty() && _rate == 0)
					trackFlags |= kTaskForce;

				const bool inComposite = track->needsComposite();
				if (inComposite) {
					trackFlags |= kTaskVisible;
					if (drewVisualFrame || (!dirtyRect.isEmpty() && dirtyRect.intersects(track->visibleRegion().bounds())))
						trackFlags |= kTaskForce;
				}

				uint32 handlerFlags = 0;
				handler->task(trackFlags, movieTime, handlerFlags);

				if (handlerFlags & kResultDrew) {
					drewFrame = true;
					if (inComposite)
						drewVisualFrame = true;
				} else if (!track->usesComposite() && track->hasVisibleRegion() && (trackFlags & kTaskForce) && !_screenLocked &&
						!(_runtime.version() >= kVersion5_02 && (handlerFlags & kResultOutside))) {
					// The track was asked to draw and shows nothing: its area shows the background
					eraseRegion(track->visibleRegion());
				}

				result |= handlerFlags & (kResultDrew | kResultDue);
				idleActionsPending = idleActionsPending || (handlerFlags & kResultActions) != 0;
				track->setBoundsDirty(false);
			}

			if (_drawingCompleteProc && (drewFrame || (_drawingCompleteFlags & 1)))
				_drawingCompleteProc(*this, _drawingCompleteRefCon);

			_regionInvalidated = false;

			// The idle actions that the tracks queued while they were tasked run now, for the tracks that
			// are not driven by their own matrix
			if (idleActionsPending && _runtime.version() >= kVersion4_12) {
				for (uint i = MAX(selfMoving, firstTrack); i < _activeTracks.size(); i++)
					_activeTracks[i]->handler()->doIdleActions();
			}
		}

		// What the actions changed after the drawing is drawn by the next task
		if (drewFrame && _vr && _vr->viewLagsTask())
			_stale = false;

		_loop.handleEnd(*this);

		// The controller brings its bar up to date and stops a movie that played to its end; one that is hidden does
		// it for the badge
		if (_controller)
			_controller->idle();
		else if (_hiddenController && _hiddenController->usesBadge())
			_hiddenController->idle();
	}

	_inTask = false;
	return result;
}

void ModernMovie::taskTimeAndFlags(uint32 taskFlags, TimeValue &movieTime, uint32 &flagsIn) {
	movieTime = getCurrentTime();
	rememberTaskTime(movieTime);
	if (movieTime > _duration)
		movieTime = _duration;

	// The task of the tracks knows that the movie is at the end of its segment and that
	// somebody waits for the drawing
	const TimeValue segmentEnd = _activeStart < 0 ? _duration : _activeEnd;
	flagsIn = taskFlags | (movieTime < segmentEnd ? 0 : kTaskAtEnd);
	if (_drawingCompleteProc)
		flagsIn |= kTaskVisible;
}

void ModernMovie::updateMovie() {
	invalidateRegion(nullptr);
}

void ModernMovie::invalidateRegion(const Region *region) {
	bool invalidate = true;

	// A part that none of the tracks shows needs no new picture
	if (region && !_trackEvaluationDirty) {
		Region shown = *region;
		shown.intersectWith(_previousVisible);
		invalidate = !shown.isEmpty();
	}

	if (invalidate) {
		_regionInvalidated = true;

		for (uint i = 0; i < _tracks.size(); i++) {
			ModernTrack *track = _tracks[i];
			if (!track->enabled() || track->needsComposite())
				continue;

			if (!region || !track->hasVisibleRegion() || region->bounds().intersects(track->visibleRegion().bounds()))
				track->setBoundsDirty(true);
		}
	}

	_stale = true;
}

// Output

bool ModernMovie::needsRender() const {
	return _compositor->needsRender() || _stale || (_controller && _controller->needsDraw()) ||
		(!_controller && _hiddenController && _hiddenController->badgeNeedsDraw());
}

const Graphics::Surface *ModernMovie::render() {
	if (_stale && _rate == 0)
		settle();

	_stale = false;

	// The bar is drawn over the rows that the tracks never touch, and the badge over the picture
	if ((_controller && _controller->isVisible()) || badgeController())
		drawControllerBar();

	_paletteReported = _compositor->paletteChanged();
	_compositor->clearDamage();
	return &_compositor->surface().rawSurface();
}

StandardController *ModernMovie::badgeController() const {
	if (_controller && _controller->isVisible())
		return nullptr;

	StandardController *standard = _standardController ? _standardController : _hiddenController.get();
	return standard && standard->badgeShown() ? standard : nullptr;
}

void ModernMovie::drawControllerBar() {
	Graphics::ManagedSurface &surface = _compositor->surface();
	const DisplayModel &display = _compositor->display();
	StandardController *badge = badgeController();
	if (!display.isIndexed()) {
		if (badge)
			badge->drawBadge(surface);
		else
			_controller->drawBar(surface);

		return;
	}

	// The bar is drawn in colours and goes to a display of indexes through the table of its colours, as
	// QuickDraw copies a picture to a device of 256 colours or fewer
	Graphics::ManagedSurface work(surface.w, surface.h, Graphics::PixelFormat::createFormatRGBA32());
	const byte *palette = _compositor->palette();
	Common::Rect areas[2];
	areas[0] = (badge ? badge->badgeRect() : _controller->barRect()).findIntersectingRect(Common::Rect(surface.w, surface.h));
	if (!badge && _standardController && _popupInSurface)
		areas[1] = _standardController->volumePopupArea().findIntersectingRect(Common::Rect(surface.w, surface.h));

	for (int i = 0; i < 2; i++) {
		for (int y = areas[i].top; y < areas[i].bottom; y++) {
			for (int x = areas[i].left; x < areas[i].right; x++) {
				const byte index = *(const byte *)surface.getBasePtr(x, y);
				work.setPixel(x, y, work.format.RGBToColor(palette[index * 3], palette[index * 3 + 1], palette[index * 3 + 2]));
			}
		}
	}

	if (badge)
		badge->drawBadge(work);
	else
		_controller->drawBar(work);

	TransferOptions options;
	options.path = kPathCopyBits;
	for (int i = 0; i < 2; i++) {
		if (!areas[i].isEmpty())
			transferRect(TransferSource(*work.surfacePtr()), areas[i], TransferTarget(*surface.surfacePtr(), display.depth, palette, display.paletteSize()), areas[i],
				options, _runtime.version());
	}
}

void ModernMovie::settle() {
	if (!_active)
		setActive(true);

	// The time that was asked for is prerolled, also when the time base cut it to the end of the movie
	TimeRecord unpinned;
	_timeBase->status(&unpinned);
	preroll((TimeValue)convertTimeScale(unpinned.value, unpinned.scale, timeScale()), 0x10000);

	// A frame that was due and not drawn is asked for again, until nothing is due
	// The original makes every copy of every pass; see Compositor::canDefer()
	_settling = true;
	_compositor->beginDeferral();
	for (uint pass = 0; pass < settleLimit(); pass++) {
		const uint32 result = runTask(0);
		if (!(result & (kResultDrew | kResultDue)))
			break;
	}

	_compositor->endDeferral();
	_settling = false;
	updateMovie();
}

bool ModernMovie::paletteChanged() const {
	return _paletteReported;
}

const byte *ModernMovie::palette() const {
	return runtime().options().display.isIndexed() ? _compositor->palette() : nullptr;
}

// Interesting times

// The nearest time of the movie that any of the tracks that the filter wants has, in the direction of
// the rate. A track that ends before the search starts has its end as the time going backward, and the
// end of the movie going forward.
TimeValue ModernMovie::nearestInterestingTime(uint32 flags, TimeValue searchTime, Fixed rate, TimeValue comparisonTime, const TrackFilter &filter) const {
	const bool forward = rate >= 0;
	TimeValue nearest = -1;

	for (uint i = 0; i < _tracks.size(); i++) {
		const ModernTrack *track = _tracks[i];
		if (!filter.wants(*track))
			continue;

		TimeValue candidate = track->duration();
		if (searchTime <= candidate)
			candidate = track->nextInterestingTimeCompared(flags, searchTime, rate, comparisonTime);
		else if (forward)
			candidate = _duration;

		if (candidate != -1 && (nearest == -1 || (forward ? candidate < nearest : candidate > nearest)))
			nearest = candidate;
	}

	return nearest;
}

// Whether a time that the search found is one at which the movie shows other pictures than at the
// time that the search started from: a track that shows the same sample at both has not changed.
// A search for key frames asks for the same key frame too, and one for edges of tracks only wants
// a time that is not the one it started from.
bool ModernMovie::picturesChange(uint32 flags, TimeValue startTime, TimeValue foundTime, const TrackFilter &filter) const {
	const uint32 sampleSearch = kNextTimeMediaSample | kNextTimeMediaEdit | kNextTimeSyncSample | kNextTimeStep;

	for (uint i = 0; i < _tracks.size(); i++) {
		const ModernTrack *track = _tracks[i];
		if (!filter.wants(*track))
			continue;

		if (flags & sampleSearch) {
			if (track->sampleShownAt(foundTime) == track->sampleShownAt(startTime))
				continue;

			if ((flags & kNextTimeSyncSample) && track->keyFrameShownAt(foundTime) == track->keyFrameShownAt(startTime))
				continue;
		} else if ((flags & kNextTimeTrackEdit) && foundTime == startTime) {
			continue;
		}

		return true;
	}

	return false;
}

// The tracks that a search looks at: the ones that are enabled and have a handler, and of those the
// ones of one of the media types or with one of the characteristics, or all of them when none is asked for.
bool ModernMovie::TrackFilter::wants(const ModernTrack &track) const {
	const MediaHandler *playing = track.handler();
	if (!track.enabled() || !playing)
		return false;

	if (!types || typeCount <= 0)
		return true;

	for (int16 i = 0; i < typeCount; i++) {
		if (types[i] == playing->mediaType() || playing->hasCharacteristic(types[i]))
			return true;
	}

	return false;
}

bool ModernMovie::hasTrackOfTypes(const OSType *types, int16 typeCount) const {
	const TrackFilter filter(types, typeCount);
	for (uint i = 0; i < _tracks.size(); i++) {
		if (filter.wants(*_tracks[i]))
			return true;
	}

	return false;
}

TimeValue ModernMovie::nextInterestingTime(uint32 flags, TimeValue from, Fixed rate, TimeValue *duration) const {
	const OSType visual = kVisualCharacteristic;
	return nextInterestingTimeOfTypes(flags, from, rate, duration, &visual, 1);
}

TimeValue ModernMovie::nextInterestingTimeOfTypes(uint32 flags, TimeValue from, Fixed rate, TimeValue *duration, const OSType *types, int16 typeCount) const {
	const TrackFilter filter(types, typeCount);
	if (duration)
		*duration = 0;

	if (from < 0 || from > _duration)
		return -1;

	const bool forward = rate >= 0;
	const TimeValue beyond = forward ? 1 : -1;
	const bool ignoreSegment = (flags & kNextTimeIgnoreActiveSegment) != 0;
	uint32 searchFlags = flags;
	TimeValue searchTime = from;
	TimeValue found = -1;
	TimeValue length = 0;

	// Each round finds a time at which a picture starts and cuts it to the active segment. A time
	// outside the segment sends the search on from there, with the edge allowed because the picture
	// that starts there may be the answer
	for (;;) {
		if (!(searchFlags & kNextTimeEdgeOK) && searchTime == (forward ? _duration : 0)) {
			found = -1;
			break;
		}

		const uint32 edgeFlags = searchFlags | kNextTimeEdgeOK;
		found = nearestInterestingTime(edgeFlags, searchTime, rate, from, filter);
		if (found == -1)
			break;

		// Without the edge, the time that the search started from is not an answer, and neither is
		// one where nothing changes
		if (!(searchFlags & kNextTimeEdgeOK) && !picturesChange(searchFlags, from, found, filter)) {
			found = nearestInterestingTime(searchFlags, searchTime, rate, from, filter);
			if (found == -1)
				break;
		}

		if (!duration && ignoreSegment)
			break;

		// How long it lasts: until the next one in the same direction, or until the end of the
		// movie or of the active segment
		TimeValue adjacent = nearestInterestingTime(edgeFlags, found + beyond, rate, found, filter);
		if (adjacent == -1) {
			TimeValue lowest = 0;
			adjacent = _duration;
			if (!ignoreSegment && _activeStart != -1) {
				lowest = _activeStart;
				adjacent = _activeEnd;
			}

			if (!forward)
				adjacent = lowest;
		}

		length = found > adjacent ? found - adjacent : adjacent - found;
		if (ignoreSegment)
			break;

		bool inSegment = false;
		for (uint i = 0; i < _tracks.size() && !inSegment; i++) {
			if (filter.wants(*_tracks[i]))
				inSegment = _tracks[i]->hasInterestingTimeWithin(searchFlags, found, length, rate);
		}

		if (inSegment)
			break;

		searchFlags = edgeFlags;
		searchTime = found + beyond;
	}

	// The end of the movie is a time only for a search of the edges of the tracks
	if (found == _duration && !(searchFlags & kNextTimeTrackEdit))
		found = -1;

	if (duration)
		*duration = found == -1 ? 0 : length;

	return found;
}

void ModernMovie::step(int32 frames) {
	if (frames == 0)
		return;

	TimeValue time = getCurrentTime();
	const Fixed direction = frames < 0 ? -0x10000 : 0x10000;

	for (int32 left = ABS(frames); left > 0; left--) {
		const TimeValue next = nextInterestingTime(kNextTimeStep | kNextTimeIgnoreActiveSegment, time, direction, nullptr);
		if (next < 0)
			break;

		time = next;
	}

	setCurrentTime(time);
}

// The standard controller

void ModernMovie::setControllerVisible(bool visible) {
	if (!_controller) {
		if (!visible) {
			// A controller that was never shown is a hidden one: it takes the keys and the presses that the host gives
			// the movie, as the host has made it for that
			wiredController()->doAction(kActionSetKeysEnabled, (intptr)1);
			return;
		}

		// The controller that the wired actions use takes the place of a new one, so that the movie has one
		// controller whose state they and the host share
		_standardController = _hiddenController ? _hiddenController.release() : new StandardController(*this);
		_controller.reset(_standardController);
		_controller->setPopupInSurface(_popupInSurface);

		// A host that shows the controller of its movie wants the keyboard to work, as a player
		// does when it activates its window
		_standardController->doAction(kActionSetKeysEnabled, (intptr)1);
	}

	if (_controller->isVisible() == visible)
		return;

	_controller->setVisible(visible);

	updateCompositor(box());
	_stale = true;
}

bool ModernMovie::controllerVisible() const {
	return _controller && _controller->isVisible();
}

Common::Rect ModernMovie::controllerRect() const {
	return _controller ? _controller->barRect() : Common::Rect();
}

bool ModernMovie::popupImage(QuickTime::PopupImage &image) {
	if (!_controller || !_controller->popupImage(image))
		return false;

	// On a display of indexes the slider has the colours that the table of the display makes of it
	const DisplayModel &display = _compositor->display();
	const int width = image.rect.width();
	const int height = image.rect.height();
	if (!display.isIndexed() || width <= 0 || height <= 0)
		return true;

	Graphics::ManagedSurface colours(width, height, Graphics::PixelFormat::createFormatRGBA32());
	memcpy(colours.getBasePtr(0, 0), image.pixels.data(), image.pixels.size() * sizeof(uint32));

	Graphics::ManagedSurface indexes(width, height, Graphics::PixelFormat::createFormatCLUT8());
	const byte *palette = _compositor->palette();
	TransferOptions options;
	options.path = kPathCopyBits;
	const Common::Rect all(0, 0, width, height);
	transferRect(TransferSource(*colours.surfacePtr()), all, TransferTarget(*indexes.surfacePtr(), display.depth, palette, display.paletteSize()), all, options,
		_runtime.version());

	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const byte index = *(const byte *)indexes.getBasePtr(x, y);
			image.pixels[y * width + x] = colours.format.RGBToColor(palette[index * 3], palette[index * 3 + 1], palette[index * 3 + 2]);
		}
	}

	return true;
}

void ModernMovie::setPopupInSurface(bool inSurface) {
	_popupInSurface = inSurface;
	if (_controller)
		_controller->setPopupInSurface(inSurface);
}

void ModernMovie::setManageCursor(bool manage) {
	_manageCursor = manage;
	if (_vr)
		_vr->setManageCursor(manage);

	// The cursors that the wired actions of the tracks set follow the same rule
	if (_wired) {
		WiredActionCursor *cursor = wiredActionCursor(*_wired);
		if (cursor)
			cursor->setManaged(manage);
	}
}

bool ModernMovie::handleEvent(const Common::Event &event) {
	// A link in the user data of the movie or of the track under the pointer is looked at before the objects: the original
	// gives the press to the controller first
	if (event.type == Common::EVENT_LBUTTONDOWN && linkPressed(event))
		return true;

	// The objects of the tracks that have wired actions are in front of the controller, whichever it is, or when
	// there is none: a click on one, the pointer over it and the keys are theirs when they take them
	if (wiredHandleHostEvent(*this, event))
		return true;

	// The tracks that play movies give the pointer to the movie that they show
	if (handleTrackEvent(event))
		return true;

	if (_controller)
		return _controller->handleEvent(event);

	// A movie whose bar was never shown has a controller that is hidden
	return wiredController()->handleEvent(event);
}

// The tracks that take the events of the mouse themselves are asked from the front to the back. Only the releases that have
// them (4.1.2 and later) ask.
bool ModernMovie::handleTrackEvent(const Common::Event &event) {
	if (_runtime.version() < kVersion4_12)
		return false;

	switch (event.type) {
	case Common::EVENT_LBUTTONDOWN:
	case Common::EVENT_LBUTTONUP:
	case Common::EVENT_RBUTTONDOWN:
	case Common::EVENT_RBUTTONUP:
	case Common::EVENT_MOUSEMOVE:
		break;
	default:
		return false;
	}

	// The pointer is in the picture; the tracks work in the coordinates of the movie
	const Common::Rect movieBox = box();
	const Common::Point where(event.mouse.x + movieBox.left, event.mouse.y + movieBox.top);
	for (uint i = _activeTracks.size(); i > 0; i--) {
		MediaHandler *handler = _activeTracks[i - 1]->handler();
		if (handler && handler->handleHostEvent(event, where))
			return true;
	}

	return false;
}

bool ModernMovie::linkPressed(const Common::Event &event) {
	StandardController *controller = _standardController ? _standardController : wiredController();
	return controller->linkPress(event);
}

void ModernMovie::holdViewFrame(bool hold) {
	if (_vr)
		_vr->holdFrame(hold);
}

QuickTimeVr::Player *ModernMovie::vr() {
	if (_vr)
		_vr->attach();

	return _vr ? _vr->player() : nullptr;
}

void ModernMovie::enableWiredActions(bool enable) {
	if (!enable) {
		// The handlers stop sending their events before the engine is gone
		if (_wired)
			attachWiredSinks(nullptr);

		_wired.reset();
		return;
	}

	if (_wired)
		return;

	_wired.reset(new WiredEngine(*this, _runtime.wiredHost()));
	attachWiredSinks(_wired.get());

	WiredActionCursor *cursor = wiredActionCursor(*_wired);
	if (cursor)
		cursor->setManaged(_manageCursor);

	// The first node of a QuickTime VR movie was entered before the engine was there
	if (_vr)
		_vr->wiredActionsEnabled();
}

void ModernMovie::attachWiredSinks(WiredEventSink *sink) {
	// The tracks that are enabled and carry actions send their events to the engine
	for (uint i = 0; i < _tracks.size(); i++) {
		MediaHandler *handler = _tracks[i]->handler();
		// A track of movies has actions once its movie is on show, which it may not be yet
		if (handler && (!sink || _tracks[i]->enabled()) && (handler->hasCharacteristic(MKTAG('a', 'c', 't', 'n')) || handler->mediaType() == MKTAG('m', 'o', 'o', 'v')))
			handler->setWiredSink(sink);
	}
}

void ModernMovie::setPreviewMode(bool preview) {
	const uint32 state = preview ? kUsageInPreview : kUsageInMovie;
	if (state == _previewState)
		return;

	_previewState = state;

	// The movie plays the preview segment of its header while it previews, and the whole of itself otherwise
	if (preview)
		setActiveSegment(_info->previewTime, _info->previewDuration);
	else
		setActiveSegment(-1, -1);

	rebuildActiveList();
	controllerMovieChanged();
}

bool ModernMovie::containsPoint(const Common::Point &where) const {
	if (_hasDisplayClip && !_displayClip.contains(where.x, where.y))
		return false;

	for (uint i = 0; i < _activeTracks.size(); i++) {
		const ModernTrack *track = _activeTracks[i];
		if (track->width() && track->height() && track->displayRegion().contains(where.x, where.y))
			return true;
	}

	return false;
}

bool ModernMovie::hasTracksWith(OSType characteristic) const {
	for (uint i = 0; i < _tracks.size(); i++) {
		const ModernTrack *track = _tracks[i];
		if (track->enabled() && track->handler() && track->handler()->hasCharacteristic(characteristic))
			return true;
	}

	return false;
}

UserDataView ModernMovie::userData() const {
	return UserDataView(&_info->userData, _runtime.version());
}

Track *ModernMovie::trackWithId(uint32 id) {
	ModernTrack *found = trackById(id);
	if (!found)
		_runtime.setError(kTrackIDNotFound);

	return found;
}

Track *ModernMovie::trackOfType(int32 index, OSType type, uint32 flags) {
	enum {
		kByMediaType = 1,
		kByCharacteristic = 2,
		kEnabledOnly = 4
	};

	// One way of choosing is asked for, by the type or by the characteristic
	if (!index || !type || !flags || ((flags & kByCharacteristic) && (flags & kByMediaType))) {
		_runtime.setError(kParamErr);
		return nullptr;
	}

	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *track = _tracks[i];
		if ((flags & kEnabledOnly) && !track->enabled())
			continue;

		if (!(_previewState & track->usage()))
			continue;

		if (flags & kByMediaType) {
			if (track->media().type() == type)
				index--;
		} else if (flags & kByCharacteristic) {
			if (track->handler() && track->handler()->hasCharacteristic(type))
				index--;
		}

		if (!index)
			return track;
	}

	return nullptr;
}

void ModernMovie::getPreviewTime(TimeValue &start, TimeValue &duration) const {
	start = _info->previewTime;
	duration = _info->previewDuration;
}

void ModernMovie::setPreviewTime(TimeValue start, TimeValue duration) {
	_info->previewTime = start;
	_info->previewDuration = duration;

	if (previewMode())
		setActiveSegment(start, duration);

	// The slider of the controller follows the segment
	controllerMovieChanged();
}

void ModernMovie::getActiveSegment(TimeValue &start, TimeValue &duration) const {
	start = _activeStart;
	duration = _activeStart >= 0 ? _activeEnd - _activeStart : -1;
}

int32 ModernMovie::getSelection(TimeValue &start, TimeValue &duration) const {
	start = _info->selectionTime;
	duration = _info->selectionDuration;
	return kNoErr;
}

int32 ModernMovie::setSelection(TimeValue start, TimeValue duration) {
	int32 result = kNoErr;

	if (start < 0 || start > _duration) {
		result = kInvalidTime;
	} else if (duration < 0) {
		result = kInvalidDuration;
	} else {
		if (start + duration > _duration)
			duration = _duration - start;

		_info->selectionTime = start;
		_info->selectionDuration = duration;
	}

	_runtime.setError(result);
	return result;
}

void ModernMovie::setClip(const Region *clip) {
	const bool same = clip ? (_hasClip && *clip == _clip) : !_hasClip;
	if (same)
		return;

	_hasClip = clip != nullptr;
	if (clip)
		_clip = *clip;
	else
		_clip.clear();

	invalidateDisplay();
	_stale = true;
}

void ModernMovie::setDisplayClip(const Region *clip) {
	const bool same = clip ? (_hasDisplayClip && *clip == _displayClip) : !_hasDisplayClip;
	if (same)
		return;

	_hasDisplayClip = clip != nullptr;
	if (clip)
		_displayClip = *clip;
	else
		_displayClip.clear();

	_trackEvaluationDirty = true;
	for (uint i = 0; i < _tracks.size(); i++)
		_tracks[i]->invalidateDisplay();

	_stale = true;
}

void ModernMovie::setAutoAlternates(bool enable) {
	_autoAlternates = enable;
	if (enable)
		selectAlternates();
}

void ModernMovie::playPreview(bool (*callOut)(void *refCon), void *refCon) {
	const bool wasPreviewing = previewMode();
	const TimeValue time = getCurrentTime();
	const Fixed rate = _rate;
	TimeValue segmentStart, segmentDuration;
	getActiveSegment(segmentStart, segmentDuration);

	setPreviewMode(true);

	// From the start of the time base, at the normal rate, until the movie is done or the procedure says enough
	if (_timeBase)
		setCurrentTime(_timeBase->getStartTime(timeScale()));

	setRate(0x10000);

	bool stop = false;
	do {
		taskMovie(0);
		stop = isDone();
		if (stop)
			break;

		if (callOut)
			stop = callOut(refCon);
	} while (!stop);

	if (rate)
		setCurrentTime(time);

	setRate(rate);
	setPreviewMode(wasPreviewing);
	setActiveSegment(segmentStart, segmentDuration);
}

// Pictures

void ModernMovie::setPreviewState(uint32 state) {
	if (state == _previewState)
		return;

	_previewState = state;
	rebuildActiveList();
	invalidateDisplay();
}

void ModernMovie::beginCapture(Capture &capture, uint32 previewState) {
	capture.active = _active;
	capture.rate = _rate;
	capture.time = getCurrentTime();
	capture.segmentStart = _activeStart;
	capture.segmentDuration = _activeStart >= 0 ? _activeEnd - _activeStart : -1;
	capture.previewState = _previewState;

	// The picture of the time that is asked for is drawn with the movie standing, over the whole of it
	if (_rate)
		setRate(0);

	setActiveSegment(-1, -1);
	setPreviewState(previewState);
}

void ModernMovie::drawAt(TimeValue time) {
	// The end of the movie is the last tick that shows something
	TimeValue at = time;
	if (_duration && _duration == at)
		at = time - 1;

	setCurrentTime(at);
	settle();
}

void ModernMovie::endCapture(const Capture &capture) {
	setActiveSegment(capture.segmentStart, capture.segmentDuration);
	setPreviewState(capture.previewState);
	setCurrentTime(capture.time);
	activate(capture.active);

	if (capture.rate)
		setRate(capture.rate);

	// The surface holds the picture that was asked for: the movie draws its own again
	updateMovie();
	_stale = true;
}

Graphics::Surface *ModernMovie::copyPicture(const Common::Rect &area) {
	const Graphics::ManagedSurface &source = _compositor->surface();
	Graphics::Surface *picture = new Graphics::Surface();
	picture->create(MAX<int16>(area.width(), 0), MAX<int16>(area.height(), 0), source.format);

	// The surface starts at the corner of the box of the compositor
	const Common::Rect box = _compositor->box();
	const Common::Rect wanted(area.left - box.left, area.top - box.top, area.right - box.left, area.bottom - box.top);
	const Common::Rect inside(0, 0, source.w, source.h);
	Common::Rect part = wanted;
	part.clip(inside);

	if (part.isEmpty())
		return picture;

	const int bytes = source.format.bytesPerPixel;
	for (int y = part.top; y < part.bottom; y++) {
		const byte *from = (const byte *)source.getBasePtr(part.left, y);
		byte *to = (byte *)picture->getBasePtr(part.left - wanted.left, y - wanted.top);
		memcpy(to, from, part.width() * bytes);
	}

	return picture;
}

Graphics::Surface *ModernMovie::pictureAt(TimeValue time, int32 &error) {
	Capture capture;
	beginCapture(capture, _previewState);
	drawAt(time);

	Graphics::Surface *result = copyPicture(box());
	endCapture(capture);

	error = kNoErr;
	return result;
}

Graphics::Surface *ModernMovie::posterImage(int32 &error) {
	// The tracks that are for the poster play, and nothing else does
	Capture capture;
	beginCapture(capture, kUsageInPoster | kUsageEnabled);
	drawAt(_info->posterTime);

	Graphics::Surface *result = copyPicture(box());
	endCapture(capture);

	error = kNoErr;
	return result;
}

void ModernMovie::showPoster() {
	Capture capture;
	beginCapture(capture, kUsageInPoster);
	drawAt(_info->posterTime);
	endCapture(capture);

	// The poster stays on the picture until the movie draws again
	_stale = false;
}

Graphics::Surface *ModernMovie::trackPicture(ModernTrack &track, TimeValue time, int32 &error) {
	if (time < 0 || track.duration() < time) {
		error = kInvalidTime;
		_runtime.setError(error);
		return nullptr;
	}

	TimeValue pictureTime = time;
	if (track.duration() && track.duration() == time)
		pictureTime = time - 1;

	// The place that the track has in the movie
	const Common::Rect area = track.displayBounds();

	// The track draws alone, besides the ones that move by themselves
	Common::Array<ModernTrack *> silenced;
	for (uint i = 0; i < _tracks.size(); i++) {
		ModernTrack *other = _tracks[i];
		if (other != &track && other->enabled() && !other->matrixDirty())
			silenced.push_back(other);
	}

	// The usage that the track has is the one that the movie asks for, and the track is enabled
	const uint32 before = track.usage();
	uint32 state = before & (kUsageInMovie | kUsageInPreview | kUsageInPoster);
	if (!state)
		state = kUsageInMovie;

	Capture capture;
	beginCapture(capture, state);

	for (uint i = 0; i < silenced.size(); i++)
		silenced[i]->setUsage(0, kUsageEnabled);

	track.setUsage(state | kUsageEnabled, state | kUsageEnabled);
	drawAt(pictureTime);

	Graphics::Surface *result = copyPicture(area);

	track.setUsage(before, state | kUsageEnabled);
	for (uint i = 0; i < silenced.size(); i++)
		silenced[i]->setUsage(kUsageEnabled, kUsageEnabled);

	endCapture(capture);

	error = kNoErr;
	return result;
}

ComponentResult ModernMovie::doAction(int16 action, void *parameter) {
	return wiredController()->doAction(action, parameter);
}

StandardController *ModernMovie::wiredController() {
	if (_standardController)
		return _standardController;

	if (!_hiddenController)
		_hiddenController.reset(new StandardController(*this));

	return _hiddenController.get();
}

} // End of namespace QuickTimeModern
