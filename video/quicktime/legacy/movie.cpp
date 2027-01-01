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

#include "video/quicktime/legacy/movie.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/timemap.h"
#include "video/quicktime/legacy/data_handler.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/legacy/sound.h"
#include "video/quicktime/legacy/video.h"

namespace QuickTimeLegacy {

typedef Common::Array<MediaPlayer *> PlayerList;

namespace {

const int32 kMatrixOne30 = 0x40000000;

// The visual kinds in the order in which SetMovieBox places them.
const PlayerKind kPlacementOrder[] = {kPlayerVideo, kPlayerText, kPlayerSprite, kPlayerMpeg};

bool isEmptyBox(const Common::Rect &rect) {
	return rect.right <= rect.left || rect.bottom <= rect.top;
}

// A rectangle that may be inverted, which the constructor of Common::Rect refuses.
Common::Rect makeRect(int left, int top, int right, int bottom) {
	Common::Rect rect;
	rect.left = left;
	rect.top = top;
	rect.right = right;
	rect.bottom = bottom;
	return rect;
}

bool isShown(const QuickTime::FrameSchedule &schedule, uint32 index) {
	return !schedule.isHidden(index) && !schedule.isLast(index);
}

// The start of the frame that is shown next in the direction: after the time, or at it when the
// edge is allowed.
bool nextShownStart(const QuickTime::FrameSchedule &schedule, TimeValue from, bool forward, bool edgeOk, TimeValue &start, TimeValue &length) {
	if (schedule.count() == 0)
		return false;

	int32 index = (int32)schedule.recordAtTime(from);
	int32 step = forward ? 1 : -1;

	for (int32 i = index; i >= 0 && i < (int32)schedule.count(); i += step) {
		TimeValue time = schedule.record(i).start;
		if (!isShown(schedule, i))
			continue;

		bool beyond = forward ? time > from : time < from;
		if (beyond || (edgeOk && time == from)) {
			start = time;
			length = schedule.startTime(i + 1) - time;
			return true;
		}
	}

	return false;
}

} // End of anonymous namespace

LegacyMovie::LegacyMovie(LegacyRuntime &runtime, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose,
		const Common::SharedPtr<QuickTime::MovieInfo> &info)
		: _runtime(runtime), _stream(stream, dispose), _reader(nullptr), _info(info), _time(runtime.math()), _output(runtime.options().display),
		_loop(QuickTime::kLoopNone), _selectionStart(0), _selectionDuration(0), _hints(0), _volume(0), _active(false), _prerollDone(false),
		_updateFlag(false), _popupInSurface(true), _stale(false), _paletteReported(false), _inTask(false), _forcedTask(false), _taskClock(0), _enabledMask(0) {
	// The movie is opened as a file by its name, which is what a player does with a path
	if (stream)
		_reader = _runtime.dataHandlers().openFile(Common::String::format("movie %p", (const void *)this), stream, DisposeAfterUse::NO);

	memset(&_matrix, 0, sizeof(_matrix));
	_matrix.m[0][0] = 0x10000;
	_matrix.m[1][1] = 0x10000;
	_matrix.m[2][2] = kMatrixOne30;

	if (_info) {
		_time.init(_info->timeScale, _info->duration, _info->preferredRate);
		_matrix = _info->matrix;
		_selectionStart = _info->selectionTime;
		_selectionDuration = _info->selectionDuration;
	}
}

LegacyMovie::~LegacyMovie() {
	_runtime.scheduler().remove(this);

	for (uint i = 0; i < _tracks.size(); i++)
		_tracks[i]->player()->flush();
	for (uint i = 0; i < _tracks.size(); i++)
		delete _tracks[i];

	for (uint i = 0; i < _external.size(); i++)
		_runtime.dataHandlers().close(_external[i].reader);

	if (_reader)
		_runtime.dataHandlers().close(_reader);
}

void LegacyMovie::addExternalFile(const Common::String &name, Common::SeekableReadStream *stream) {
	ExternalFile file;
	file.name = name;
	file.reader = _runtime.dataHandlers().openFile(name, stream, DisposeAfterUse::YES);
	if (!file.reader) {
		delete stream;
		return;
	}

	_external.push_back(file);
}

// The data reference that the first sample description of the media names tells where its data is;
// a media without one reads the file of the movie.
DataReader *LegacyMovie::dataReader(const QuickTime::TrackInfo &track) {
	const QuickTime::MediaInfo &media = track.media;
	if (!media.dataRefs.empty()) {
		uint index = 1;
		if (!media.samples.descriptions.empty()) {
			const uint named = media.samples.descriptions[0].dataRefIndex;
			if (named >= 1 && named <= media.dataRefs.size())
				index = named;
		}

		const QuickTime::DataRefEntry &entry = media.dataRefs[index - 1];
		if (!entry.selfContained()) {
			const Common::String name = QuickTime::dataRefPath(entry);
			for (uint i = 0; i < _external.size(); i++) {
				if (_external[i].name == name)
					return _external[i].reader;
			}
		}
	}

	return _reader;
}

uint32 LegacyMovie::visualBitOf(PlayerKind kind) {
	switch (kind) {
	case kPlayerVideo:
		return kVisualVideo;
	case kPlayerText:
		return kVisualText;
	case kPlayerMpeg:
		return kVisualMpeg;
	case kPlayerSprite:
		return kVisualSprite;
	default:
		return 0;
	}
}

void LegacyMovie::addTrack(LegacyTrack *track) {
	uint position = _tracks.size();
	while (position > 0 && _tracks[position - 1]->kind() > track->kind())
		position--;
	_tracks.insert_at(position, track);

	uint32 bit = visualBitOf(track->kind());
	if (bit && track->enabled())
		_enabledMask |= bit;

	linkSoundTracks();
}

void LegacyMovie::linkSoundTracks() {
	SoundMedia *previous = nullptr;

	for (uint i = 0; i < _tracks.size(); i++) {
		SoundMedia *sound = _tracks[i]->sound();
		if (!sound)
			continue;

		if (previous)
			previous->setNext(sound);
		sound->setNext(nullptr);
		previous = sound;
	}
}

LegacyTrack *LegacyMovie::visualTrack(uint32 bit) const {
	for (uint i = 0; i < _tracks.size(); i++) {
		if (visualBitOf(_tracks[i]->kind()) == bit)
			return _tracks[i];
	}

	return nullptr;
}

bool LegacyMovie::hasVisualTrack() const {
	for (uint i = 0; i < _tracks.size(); i++) {
		if (visualBitOf(_tracks[i]->kind()) != 0)
			return true;
	}

	return false;
}

LegacyTrack *LegacyMovie::firstEnabledSoundTrack() const {
	for (uint i = 0; i < _tracks.size(); i++) {
		if (_tracks[i]->kind() == kPlayerSound && _tracks[i]->player()->enabled())
			return _tracks[i];
	}

	return nullptr;
}

void LegacyMovie::finishAssembly(TimeValue startTime) {
	layoutTracks();

	// the loader of 2.x marks the whole movie as the active segment when it has a video track, the
	// others leave the mark clear
	const bool entire = version() >= QuickTime::kVersion2_01 && !playersOfKind(kPlayerVideo).empty();
	_time.setActiveSegment(0, _time.duration(), entire);
	applyActiveSegment();
	restartSystem(startTime);
	setVolume(_info ? _info->preferredVolume : 0);

	if (version() >= QuickTime::kVersion2_01)
		_prerollDone = true;
}

void LegacyMovie::layoutTracks() {
	const bool inProportion = version() >= QuickTime::kVersion2_01;
	const uint32 allMask = version() >= QuickTime::kVersion2_12 ? 15 : 7;
	const PlayerKind kinds[] = {kPlayerVideo, kPlayerText, kPlayerMpeg, kPlayerSprite};

	Common::Rect boxes[4];
	LegacyTrack *tracks[4];
	Common::Rect movieBox;

	for (uint i = 0; i < 4; i++) {
		tracks[i] = visualTrack(visualBitOf(kinds[i]));
		if (tracks[i]) {
			boxes[i] = trackBox(tracks[i]->width(), tracks[i]->height(), tracks[i]->matrix(), _matrix, math());
			movieBox = unionOfBoxes(movieBox, boxes[i]);
		}
	}

	_output.setBox(movieBox);

	if (!inProportion) {
		if (tracks[0])
			tracks[0]->player()->setBox(movieBox);
		return;
	}

	// The tracks as fractions of the movie box, and the movie box as fractions of each set of
	// tracks that can be enabled
	Common::Rect atOrigin = movieBox;
	atOrigin.translate(-movieBox.left, -movieBox.top);
	Common::Rect relative[4];

	for (uint i = 0; i < 4; i++) {
		if (!tracks[i])
			continue;

		relative[i] = boxes[i];
		relative[i].translate(-movieBox.left, -movieBox.top);
		fractionsOf(tracks[i]->fractions(), atOrigin, relative[i], math());
	}

	for (uint32 mask = 1; mask < allMask; mask++) {
		Common::Rect together;
		for (uint i = 0; i < 4; i++) {
			if (mask & (1u << i))
				together = unionOfBoxes(together, relative[i]);
		}

		fractionsOf(_otherBoxes[mask], boxIncludingPoint(together, 0, 0), atOrigin, math());
	}

	fractionsOf(_otherBoxes[allMask], movieBox, movieBox, math());

	// The tracks that the header disables: the mask lost their bit when they were added, the MPEG
	// track has to be told
	LegacyTrack *disabledOrder[] = {tracks[2], tracks[1], tracks[3], tracks[0]};
	for (uint i = 0; i < ARRAYSIZE(disabledOrder); i++) {
		if (disabledOrder[i] && !disabledOrder[i]->enabled() && disabledOrder[i]->kind() == kPlayerMpeg)
			disabledOrder[i]->player()->setEnabled(false);
	}

	// The movie box shrinks to the tracks that are enabled (and the corner of the box it had)
	if (hasVisualTrack()) {
		Common::Rect enabledBox;

		for (uint i = 0; i < 4; i++) {
			if (tracks[i] && (_enabledMask & visualBitOf(kinds[i])))
				enabledBox = unionOfBoxes(enabledBox, boxes[i]);
		}

		setMovieBox(boxIncludingPoint(enabledBox, movieBox.left, movieBox.top));
	}
}

void LegacyMovie::setMovieBox(const Common::Rect &box) {
	_output.setBox(box);

	if (isEmptyBox(box) && _enabledMask == 0)
		return;

	placeTracks(box);
}

void LegacyMovie::placeTracks(const Common::Rect &box) {
	const int left = box.left;
	const int top = box.top;
	Common::Rect atOrigin = makeRect(0, 0, box.right - left, box.bottom - top);
	Common::Rect enabledBox = rectOfFractions(atOrigin, _otherBoxes[_enabledMask], math());

	_covered.clear();

	for (uint i = 0; i < ARRAYSIZE(kPlacementOrder); i++) {
		uint32 bit = visualBitOf(kPlacementOrder[i]);
		LegacyTrack *track = visualTrack(bit);
		if (!track)
			continue;

		Common::Rect placed = rectOfFractions(enabledBox, track->fractions(), math());
		placed.translate(left, top);
		track->player()->setBox(placed);

		if (_enabledMask & bit)
			_covered.push_back(placed);
	}
}

void LegacyMovie::setBox(const Common::Rect &box) {
	if (!hasVisualTrack()) {
		setError(kNoVideoTrackInMovie);
		return;
	}

	bool invalid = version() < QuickTime::kVersion2_01 ? isEmptyBox(box) : (box.right < box.left || box.bottom < box.top);
	if (invalid) {
		setError(kInvalidRect);
		return;
	}

	if (version() >= QuickTime::kVersion2_01) {
		setMovieBox(box);
	} else {
		_output.setBox(box);
		PlayerList videos = playersOfKind(kPlayerVideo);
		for (uint i = 0; i < videos.size(); i++)
			videos[i]->setBox(box);
	}

	// The bar is as wide as the box and under it
	if (_controller)
		_controller->layoutChanged();

	_stale = true;
}

void LegacyMovie::setMatrix(const QuickTime::Matrix &matrix) {
	setError(kFeatureUnsupported);
}

TimeValue LegacyMovie::getCurrentTime() const {
	const TimeValue time = _time.timeAt(clockNow());

	// every reader of the time makes the video tracks forget a key frame that failed, when the
	// movie is back at its start
	if (_time.activeStart() >= time) {
		PlayerList videos = playersOfKind(kPlayerVideo);
		for (uint i = 0; i < videos.size(); i++)
			videos[i]->movieTimeAtStart();
	}

	return time;
}

void LegacyMovie::setCurrentTime(TimeValue time) {
	if (version() >= QuickTime::kVersion2_01)
		_prerollDone = false;

	restartSystem(time);
}

void LegacyMovie::goToTime(TimeValue time) {
	setCurrentTime(time);
	_runtime.scheduler().moviesTask(this, clockNow());
}

void LegacyMovie::restartSystem(TimeValue start) {
	_time.restart(start, clockNow());

	PlayerList restarted = players(kOpRestart);
	for (uint i = 0; i < restarted.size(); i++)
		restarted[i]->restart(_time.baseTime());

	_time.setBaseClock(MovieTimeBase::correctedBaseClock(_time.baseClock(), clockNow()));

	if (version() >= QuickTime::kVersion2_01 && _active && _time.rate() != 0 && !_prerollDone)
		preroll(start, _time.preferredRate());

	scheduleUpdate(0xFFFFFFFFu);
	_stale = true;
}

void LegacyMovie::scheduleUpdate(uint32 wantedClock) {
	LegacyScheduler &scheduler = _runtime.scheduler();
	if (!scheduler.isScheduled(this))
		return;

	const uint32 wanted = MovieTimeBase::wantedClock(wantedClock, clockNow());
	uint32 alarm = wanted;

	if (_time.rate() != 0) {
		PlayerList videos = playersOfKind(kPlayerVideo);
		TimeValue boundary = 0;

		// The time is read only when a sample is in progress: reading it at the start of the
		// segment makes the video track forget a key frame that failed
		if (!videos.empty() && videos[0]->nextBoundary(boundary, _time.rate() > 0) && _time.hasSegmentAhead(getCurrentTime()))
			alarm = _time.alarmAt(boundary, wanted);
	}

	scheduler.setAlarm(this, alarm);
}

void LegacyMovie::setRate(Fixed rate) {
	_runtime.scheduler().setRate(this, rate);
}

void LegacyMovie::start() {
	_runtime.scheduler().start(this);
}

void LegacyMovie::stop() {
	_runtime.scheduler().stop(this);
}

bool LegacyMovie::isDone() const {
	// IsMovieDone reads the time as GetMovieTime does
	getCurrentTime();
	return _time.isOutsideActiveSegment(clockNow());
}

void LegacyMovie::setLoop(QuickTime::LoopMode mode) {
	_loop = mode;

	if (version() >= QuickTime::kVersion2_12)
		setPlayHints(mode != QuickTime::kLoopNone ? kPlayHintLoop : 0, kPlayHintLoop);
}

void LegacyMovie::handleEndOfSegment() {
	wrapAtEnd();

	// The controller stops a movie that played to its end and brings its bar up to date
	if (_controller)
		_controller->idleAfterTask();
}

void LegacyMovie::wrapAtEnd() {
	if (_loop == QuickTime::kLoopNone || _time.rate() == 0 || !isDone())
		return;

	Fixed rate = _time.rate();

	if (_loop == QuickTime::kLoopPalindrome) {
		rate = -rate;
		if (rate >= 0)
			preroll(getCurrentTime(), rate);

		setRate(rate);
	} else if (rate < 0) {
		goToTime(_time.activeEnd());
	} else {
		goToTime(_time.activeStart());
		if (version() < QuickTime::kVersion2_12)
			preroll(getCurrentTime(), rate);
	}
}

void LegacyMovie::setActiveSegment(TimeValue start, TimeValue duration) {
	const TimeValue movieDuration = _time.duration();

	if (start == -1) {
		_time.setActiveSegment(0, movieDuration, true);
		applyActiveSegment();
		_stale = true;
		return;
	}

	if (start < 0 || start > movieDuration) {
		setError(kInvalidTime);
		return;
	}

	const TimeValue end = (TimeValue)((uint32)start + (uint32)duration);
	if (duration < 0 || duration > movieDuration || end > movieDuration) {
		setError(kInvalidDuration);
		return;
	}

	_time.setActiveSegment(start, end, false);
	applyActiveSegment();
	_stale = true;
}

void LegacyMovie::applyActiveSegment() {
	PlayerList segment = players(kOpActiveSegment);

	for (uint i = 0; i < segment.size(); i++)
		segment[i]->setActiveSegment(_time.activeStart(), _time.activeEnd());
}

void LegacyMovie::preroll(TimeValue time, Fixed rate) {
	if (version() >= QuickTime::kVersion2_12 && (_hints & kPlayHintLoop)) {
		_prerollDone = true;
		return;
	}

	// 2.01 and 2.12 forget what the cache of the data handler holds
	if (version() >= QuickTime::kVersion2_01 && _reader)
		_reader->flushCache();

	PlayerList prepared = players(kOpPreroll);
	int32 error = QuickTime::kNoErr;

	for (uint i = 0; i < prepared.size() && error == QuickTime::kNoErr; i++)
		error = prepared[i]->preroll(time, rate);

	if (version() >= QuickTime::kVersion2_01 && error == QuickTime::kNoErr)
		_prerollDone = true;

	_stale = true;
}

void LegacyMovie::step(int32 frames) {
	const QuickTime::FrameSchedule *schedule = videoSchedule();
	if (!schedule) {
		setError(kNoVideoTrackInMovie);
		return;
	}

	setCurrentTime(schedule->timeAfterFrameStep(getCurrentTime(), frames));
}

TimeValue LegacyMovie::nextInterestingTime(uint32 flags, TimeValue from, Fixed rate, TimeValue *duration) const {
	if (duration)
		*duration = 0;

	const QuickTime::FrameSchedule *schedule = videoSchedule();
	if (!schedule)
		return -1;

	const bool forward = rate >= 0;
	bool found = false;
	TimeValue best = -1;
	TimeValue length = 0;

	if (flags & QuickTime::kNextTimeMediaSample) {
		found = nextShownStart(*schedule, from, forward, (flags & QuickTime::kNextTimeEdgeOK) != 0, best, length);
	}

	TimeValue candidates[2];
	uint candidateCount = 0;
	if (flags & QuickTime::kNextTimeStep)
		candidates[candidateCount++] = schedule->timeAfterFrameStep(from, forward ? 1 : -1);
	if (flags & QuickTime::kNextTimeSyncSample)
		candidates[candidateCount++] = schedule->timeAfterKeyFrameStep(from, forward ? 1 : -1);

	for (uint i = 0; i < candidateCount; i++) {
		TimeValue time = candidates[i];
		bool beyond = forward ? time > from : (time >= 0 && time < from);
		if (!beyond)
			continue;

		if (!found || (forward ? time < best : time > best)) {
			best = time;
			length = ABS(time - from);
			found = true;
		}
	}

	if (!found)
		return -1;

	if (!(flags & QuickTime::kNextTimeIgnoreActiveSegment)) {
		if (best < _time.activeStart() || best >= _time.activeEnd())
			return -1;
	}

	if (duration)
		*duration = length;
	return best;
}

void LegacyMovie::setPlayHints(uint32 flags, uint32 mask) {
	if (version() >= QuickTime::kVersion2_12)
		_hints = (flags & mask) | (_hints & ~mask);

	// The original hands the sound hints to the head of the track list once for every sound track:
	// the first track gets them
	PlayerList hinted = players(kOpPlayHints);
	bool soundDone = false;

	for (uint i = 0; i < hinted.size(); i++) {
		if (hinted[i]->kind() == kPlayerSound) {
			if (soundDone)
				continue;
			soundDone = true;
		}

		hinted[i]->setPlayHints(flags, mask);
	}
}

void LegacyMovie::setVolume(int16 volume) {
	_volume = CLIP<int16>(volume, -256, 256);

	PlayerList voiced = players(kOpVolume);
	for (uint i = 0; i < voiced.size(); i++)
		voiced[i]->setVolume(_volume);
}

Audio::AudioStream *LegacyMovie::audioStream() {
	LegacyTrack *track = firstEnabledSoundTrack();
	return track && track->sound() ? track->sound()->stream() : nullptr;
}

QuickTime::Track *LegacyMovie::track(uint index) {
	return index < _tracks.size() ? _tracks[index] : nullptr;
}

void LegacyMovie::trackEnabledChanged(LegacyTrack *track, bool enabled) {
	const uint32 bit = visualBitOf(track->kind());
	if (enabled)
		_enabledMask |= bit;
	else
		_enabledMask &= ~bit;

	PlayerKind kind = track->kind();
	if (kind == kPlayerSound || kind == kPlayerMpeg || kind == kPlayerMusic)
		track->player()->setEnabled(enabled);

	_stale = true;
}

const QuickTime::FrameSchedule *LegacyMovie::videoSchedule() const {
	for (uint i = 0; i < _tracks.size(); i++) {
		if (_tracks[i]->video())
			return &_tracks[i]->video()->schedule();
	}

	return nullptr;
}

const Graphics::Surface *LegacyMovie::render() {
	if (_stale && !_active)
		_runtime.scheduler().forceTask(this, _runtime.timeSource().millis());

	// the host reads the palette after the picture: it is told what changed since the picture
	// before
	_paletteReported = _output.paletteChanged();
	_output.clearPaletteChanged();
	_stale = false;
	_output.clearDamage();

	if (_controller && _controller->isVisible())
		return _controller->compose(_output);

	// A movie with a hidden bar that stands shows the badge, when the host asked for it
	if (_controller) {
		const Graphics::Surface *badge = _controller->composeBadge(_output);
		if (badge)
			return badge;
	}

	return &_output.surface().rawSurface();
}

void LegacyMovie::setControllerVisible(bool visible) {
	if (!_controller) {
		_controller.reset(new StandardController(*this));
		_controller->setPopupInSurface(_popupInSurface);

		// A player has no grow box in a picture it does not own, takes the keys and runs the movie
		Common::Rect noGrowBox;
		_controller->doAction(kActionSetGrowBoxBounds, &noGrowBox);
		_controller->doAction(kActionSetKeysEnabled, (intptr)1);
		if (visible)
			setActive(true);
	}

	if (_controller->isVisible() == visible)
		return;

	_controller->setVisible(visible);
	_stale = true;
}

bool LegacyMovie::popupImage(QuickTime::PopupImage &image) {
	return _controller && _controller->isVisible() && _controller->popupImage(image, _output.display());
}

void LegacyMovie::setPopupInSurface(bool inSurface) {
	_popupInSurface = inSurface;
	if (_controller) {
		_controller->setPopupInSurface(inSurface);
		_stale = true;
	}
}

bool LegacyMovie::controllerVisible() const {
	return _controller && _controller->isVisible();
}

Common::Rect LegacyMovie::controllerRect() const {
	return _controller ? _controller->barRect() : Common::Rect();
}

bool LegacyMovie::handleEvent(const Common::Event &event) {
	return _controller && _controller->handleEvent(event);
}

ComponentResult LegacyMovie::doAction(int16 action, void *parameter) {
	// A movie that was not given a controller gets one that is hidden
	if (!_controller)
		setControllerVisible(false);

	return _controller->doAction(action, parameter);
}

void LegacyMovie::setActive(bool active) {
	if (_active == active)
		return;

	const bool tracksPreroll = version() >= QuickTime::kVersion2_01;
	bool wasInactive = false;

	if (tracksPreroll) {
		if (!active)
			_prerollDone = false;
		else
			wasInactive = !_active;
	}

	_active = active;

	PlayerList activated = players(kOpSetActive);
	for (uint i = 0; i < activated.size(); i++)
		activated[i]->setActive(active);

	if (active) {
		_runtime.scheduler().add(this);
		scheduleUpdate(0);
	} else {
		_runtime.scheduler().remove(this);
	}

	if (wasInactive && !_prerollDone && _time.rate() != 0)
		preroll(getCurrentTime(), _time.rate());
}

int32 LegacyMovie::getSelection(TimeValue &start, TimeValue &duration) const {
	start = _selectionStart;
	duration = _selectionDuration;
	return QuickTime::kNoErr;
}

int32 LegacyMovie::setSelection(TimeValue start, TimeValue duration) {
	if (!(version() == QuickTime::kVersion2_01 || version() == QuickTime::kVersion2_12))
		return QuickTime::kBadComponentSelector;

	const TimeValue movieDuration = _time.duration();

	if (start < -1 || start > movieDuration) {
		setError(kInvalidTime);
		return kInvalidTime;
	}

	if (start == -1)
		duration = 0;

	if (duration < 0) {
		setError(kInvalidDuration);
		return kInvalidDuration;
	}

	if ((TimeValue)((uint32)start + (uint32)duration) > movieDuration)
		duration = movieDuration - start;

	_selectionStart = start;
	_selectionDuration = duration;
	return QuickTime::kNoErr;
}

bool LegacyMovie::containsPoint(const Common::Point &where) const {
	return _output.box().contains(where.x, where.y);
}

// The loader takes an hour off the times of the header and moves them to the epoch of the releases
uint32 LegacyMovie::getCreationTime() const {
	return _info ? _info->creationTime - 3600u + 126230400u : 0;
}

uint32 LegacyMovie::getModificationTime() const {
	return _info ? _info->modificationTime - 3600u + 126230400u : 0;
}

void LegacyMovie::getActiveSegment(TimeValue &start, TimeValue &duration) const {
	// A movie that is active as a whole writes the start only
	if (_time.entireMovieActive()) {
		start = -1;
		return;
	}

	start = _time.activeStart();
	duration = _time.activeEnd() - _time.activeStart();
}

QuickTime::UserDataView LegacyMovie::userData() const {
	return _info ? QuickTime::UserDataView(&_info->userData, version()) : QuickTime::UserDataView();
}

QuickTime::Track *LegacyMovie::trackOfType(int32 index, OSType type, uint32 flags) {
	enum {
		kByMediaType = 1,
		kByCharacteristic = 2,
		kEnabledOnly = 4
	};

	// The releases from 2.01 have the call
	if (version() < QuickTime::kVersion2_01)
		return nullptr;

	// Only the choice by the type of the media, a type that is a sound has a list of tracks and the others one track
	const uint8 selection = (uint8)flags;
	if (!((selection & kByMediaType) && !(selection & kByCharacteristic) && index >= 1 && (type == MKTAG('s', 'o', 'u', 'n') || index <= 1))) {
		setError(kParamErr);
		return nullptr;
	}

	PlayerKind kind;
	if (type == MKTAG('v', 'i', 'd', 'e'))
		kind = kPlayerVideo;
	else if (type == MKTAG('m', 'p', 'e', 'g'))
		kind = kPlayerMpeg;
	else if (type == MKTAG('m', 'u', 's', 'i'))
		kind = kPlayerMusic;
	else if (type == MKTAG('s', 'o', 'u', 'n'))
		kind = kPlayerSound;
	else if (type == MKTAG('s', 'p', 'r', 't'))
		kind = kPlayerSprite;
	else if (type == MKTAG('t', 'e', 'x', 't'))
		kind = kPlayerText;
	else
		return nullptr;

	int32 remaining = index;
	for (uint i = 0; i < _tracks.size(); i++) {
		LegacyTrack *track = _tracks[i];
		if (track->kind() != kind)
			continue;

		if (kind == kPlayerSound) {
			if ((selection & kEnabledOnly) && !track->enabled())
				continue;

			if (remaining == 1)
				return track;

			remaining--;
			continue;
		}

		// A track of a visual kind that is not enabled is not one to ask for
		if ((selection & kEnabledOnly) && kind != kPlayerMusic && !track->enabled())
			return nullptr;

		return track;
	}

	return nullptr;
}

int32 LegacyMovie::status() const {
	PlayerList asked = players(kOpStatus);

	for (uint i = 0; i < asked.size(); i++) {
		int32 answer = asked[i]->status();
		if (answer != QuickTime::kNoErr)
			return answer;
	}

	return QuickTime::kNoErr;
}

void LegacyMovie::invalidate() {
	PlayerList drawn = players(kOpInvalidate);

	if (version() < QuickTime::kVersion2_01 && playersOfKind(kPlayerVideo).empty())
		return;

	for (uint i = 0; i < drawn.size(); i++)
		drawn[i]->invalidate();

	scheduleUpdate(0);
	_updateFlag = true;
	_stale = true;
}

int32 LegacyMovie::dataSize(TimeValue start, TimeValue duration) {
	const TimeValue movieDuration = _time.duration();

	if (start > movieDuration) {
		setError(kInvalidTime);
		return 0;
	}

	TimeValue end = (TimeValue)((uint32)start + (uint32)duration);
	if (duration <= 0 || duration > movieDuration || end > movieDuration) {
		setError(kInvalidDuration);
		return 0;
	}

	if (end == start) {
		if (end < movieDuration)
			return 0;
	} else if (end < movieDuration) {
		end--;
	}

	int32 total = 0;
	PlayerList measured = players(kOpDataSize);
	for (uint i = 0; i < measured.size(); i++)
		total += measured[i]->dataSize(start, end);

	return total;
}

PlayerList LegacyMovie::players(MovieOperation operation) const {
	PlayerList result;
	uint count = 0;
	const PlayerStep *steps = playerSteps(operation, count);

	for (uint s = 0; s < count; s++) {
		const uint32 bit = visualBitOf(steps[s].kind);

		for (uint t = 0; t < _tracks.size(); t++) {
			MediaPlayer *player = _tracks[t]->player();
			if (player->kind() != steps[s].kind)
				continue;

			// A visual track that is switched off is not drawn by the task
			if (operation == kOpTask && bit && !(_enabledMask & bit))
				continue;

			if (steps[s].firstEnabledOnly && !player->enabled())
				continue;

			result.push_back(player);
			if (steps[s].firstEnabledOnly)
				break;
		}
	}

	return result;
}

PlayerList LegacyMovie::playersOfKind(PlayerKind kind) const {
	PlayerList result;

	for (uint i = 0; i < _tracks.size(); i++) {
		if (_tracks[i]->kind() == kind)
			result.push_back(_tracks[i]->player());
	}

	return result;
}

void LegacyMovie::beginTask(uint32 now) {
	_inTask = true;
	_taskClock = now;
}

void LegacyMovie::endTask() {
	_inTask = false;
}

void LegacyMovie::fillExposed() {
	_output.fillOutside(_covered.data(), _covered.size());
}

QuickTime::Version LegacyMovie::version() const {
	return _runtime.version();
}

const QuickTime::Options &LegacyMovie::options() const {
	return _runtime.options();
}

const FixMath &LegacyMovie::math() const {
	return _runtime.math();
}

QuickTime::ComponentManager &LegacyMovie::components() {
	return _runtime.components();
}

QuickTime::Clock &LegacyMovie::timeSource() {
	return _runtime.timeSource();
}

uint32 LegacyMovie::clockNow() const {
	return (_inTask && !options().dropLateFrames) ? _taskClock : _runtime.timeSource().millis();
}

PlayState LegacyMovie::playState() const {
	PlayState state;
	state.now = clockNow();
	state.movieTime = _time.timeAt(state.now);
	state.rate = _time.rate();
	state.timeScale = _time.timeScale();
	state.duration = _time.duration();
	state.activeStart = _time.activeStart();
	state.activeEnd = _time.activeEnd();
	state.playHints = _hints;
	state.active = taskRuns();
	return state;
}

void LegacyMovie::setError(int32 error) {
	_runtime.setError(error);
}

void LegacyMovie::updateSound() {
	if (_runtime.version() < QuickTime::kVersion2_01)
		return;

	_runtime.dataHandlers().task();

	LegacyTrack *track = firstEnabledSoundTrack();
	if (track)
		track->player()->update();
}

} // End of namespace QuickTimeLegacy
