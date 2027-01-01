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

#include "video/quicktime/legacy/vr_movie.h"

#include "common/keyboard.h"
#include "common/util.h"

#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/legacy/vr_tiles.h"
#include "video/quicktime/vr/legacy.h"

namespace QuickTimeLegacy {

namespace {

// The modifier keys that the player asks the host about
const int kModifierKeys = Common::KBD_SHIFT | Common::KBD_CTRL | Common::KBD_ALT | Common::KBD_META;

const QuickTime::OSType kPanoramaTrack = MKTAG('S', 'T', 'p', 'n');
const QuickTime::OSType kVideoTrack = MKTAG('v', 'i', 'd', 'e');

} // End of anonymous namespace

/**
 * What the player asks of its host: the time, the keys that are held and the
 * news that the view changed.
 */
class VrLegacyMovie::Host : public QuickTimeVr::PlayerHost {
public:
	explicit Host(VrLegacyMovie &movie) : _movie(movie) {}

	uint32 ticks() const override { return (uint32)((uint64)_movie._runtime.timeSource().millis() * 60 / 1000); }
	uint64 microseconds() const override { return (uint64)_movie._runtime.timeSource().millis() * 1000; }
	int modifiers() const override { return _movie._modifiers; }
	void viewChanged() override { _movie.viewChanged(); }
	void cursorChanged(const QuickTimeVr::CursorRef &cursor) override { _movie.cursorChanged(cursor); }
	void showObjectFrame(const QuickTimeVr::ObjectFrame &frame) override { _movie.showFrame(frame); }

private:
	VrLegacyMovie &_movie;
};

VrLegacyMovie::VrLegacyMovie(LegacyRuntime &runtime, LegacyMovie *frames, const Common::SharedPtr<QuickTime::MovieInfo> &info) : _runtime(runtime),
		_frames(frames), _info(info), _stream(nullptr, DisposeAfterUse::NO), _time(0), _stale(true), _active(false), _paletteReported(false),
		_keysSwitchedOn(false), _modifiers(0) {
}

VrLegacyMovie::~VrLegacyMovie() {
}

VrLegacyMovie *VrLegacyMovie::openPanorama(LegacyRuntime &runtime, Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose,
		const Common::SharedPtr<QuickTime::MovieInfo> &info) {
	Common::ScopedPtr<VrLegacyMovie> movie(new VrLegacyMovie(runtime, nullptr, info));
	if (!movie->startPlayer(stream, QuickTimeVr::kPlayerLegacyPanorama))
		return nullptr;

	// The stream is the movie's from here
	movie->_stream.reset(stream, dispose);
	return movie.release();
}

VrLegacyMovie *VrLegacyMovie::openObject(LegacyRuntime &runtime, LegacyMovie &movie, const Common::SharedPtr<QuickTime::MovieInfo> &info,
		QuickTimeVr::PlayerKind kind) {
	Common::ScopedPtr<VrLegacyMovie> made(new VrLegacyMovie(runtime, &movie, info));
	if (!made->startPlayer(movie.dataStream(), kind))
		return nullptr;

	return made.release();
}

// The view is as big as the track that holds the panorama, or as the frames of an object
void VrLegacyMovie::findView() {
	static const QuickTime::OSType kTypes[] = {kPanoramaTrack, kVideoTrack};

	for (uint t = 0; t < ARRAYSIZE(kTypes) && _view.isEmpty(); t++) {
		for (uint i = 0; i < _info->tracks.size(); i++) {
			const QuickTime::TrackInfo &track = _info->tracks[i];
			const int width = track.width >> 16;
			const int height = track.height >> 16;

			if (track.media.type == kTypes[t] && width > 0 && height > 0) {
				_view = Common::Rect(width, height);
				break;
			}
		}
	}
}

bool VrLegacyMovie::startPlayer(Common::SeekableReadStream *stream, QuickTimeVr::PlayerKind kind) {
	findView();
	if (_view.isEmpty() || !stream)
		return false;

	const QuickTime::DisplayModel &display = _runtime.options().display;

	_source.reset(new QuickTimeVr::StreamMovieSource(*_info, stream));
	_tiles.reset(new VrTileDecoder(_runtime, *_info, stream));
	_host.reset(new Host(*this));

	QuickTimeVr::PlayerOptions options;
	options.version = _runtime.version();
	options.source = _source.get();
	options.tiles = _tiles.get();
	options.host = _host.get();
	options.display = &display;
	options.resources = _runtime.options().resources;
	options.ini = _runtime.options().ini;
	options.viewRect = _view;

	_player.reset(QuickTimeVr::createLegacyPlayer(options, kind));
	if (!_player)
		return false;

	if (!_frames)
		_picture.create(_view.width(), _view.height(), display.frameFormat());

	// An object player moves the movie to the frame of its view when the view is asked to be shown
	_player->update(QuickTimeVr::kImagingStatic);
	return true;
}

// The picture of a panorama is made again by the next render
void VrLegacyMovie::viewChanged() {
	if (_player && !_frames)
		_stale = true;
}

// An object shows the frame that its view is at: the movie that plays the frames goes to its time
void VrLegacyMovie::showFrame(const QuickTimeVr::ObjectFrame &frame) {
	if (_frames && _frames->getCurrentTime() != frame.movieTime)
		_frames->setCurrentTime(frame.movieTime);
}

void VrLegacyMovie::cursorChanged(const QuickTimeVr::CursorRef &cursor) {
	if (_player)
		_hostCursor.show(_player->cursorImage(cursor));
}

void VrLegacyMovie::task() {
	if (_player && isActive())
		_player->idle();
}

Common::Rect VrLegacyMovie::box() const {
	return _frames ? _frames->box() : _view;
}

void VrLegacyMovie::setBox(const Common::Rect &box) {
	if (_frames)
		_frames->setBox(box);
}

void VrLegacyMovie::setMatrix(const QuickTime::Matrix &matrix) {
	if (_frames)
		_frames->setMatrix(matrix);
}

QuickTime::TimeScale VrLegacyMovie::timeScale() const {
	return _frames ? _frames->timeScale() : (QuickTime::TimeScale)_info->timeScale;
}

QuickTime::TimeValue VrLegacyMovie::duration() const {
	return _frames ? _frames->duration() : (QuickTime::TimeValue)_info->duration;
}

QuickTime::TimeValue VrLegacyMovie::getCurrentTime() const {
	return _frames ? _frames->getCurrentTime() : _time;
}

void VrLegacyMovie::setCurrentTime(QuickTime::TimeValue time) {
	if (_frames)
		_frames->setCurrentTime(time);
	else
		_time = CLIP<QuickTime::TimeValue>(time, 0, duration());
}

QuickTime::Fixed VrLegacyMovie::rate() const {
	return _frames ? _frames->rate() : 0;
}

void VrLegacyMovie::setRate(QuickTime::Fixed rate) {
	if (_frames)
		_frames->setRate(rate);
}

void VrLegacyMovie::start() {
	if (_frames)
		_frames->start();
	else
		_active = true;
}

void VrLegacyMovie::stop() {
	if (_frames)
		_frames->stop();
}

bool VrLegacyMovie::isDone() const {
	return _frames ? _frames->isDone() : false;
}

void VrLegacyMovie::setLoop(QuickTime::LoopMode mode) {
	if (_frames)
		_frames->setLoop(mode);
}

void VrLegacyMovie::setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue duration) {
	if (_frames)
		_frames->setActiveSegment(start, duration);
}

void VrLegacyMovie::preroll(QuickTime::TimeValue time, QuickTime::Fixed rate) {
	if (_frames)
		_frames->preroll(time, rate);
}

void VrLegacyMovie::step(int32 frames) {
	if (_frames)
		_frames->step(frames);
}

QuickTime::TimeValue VrLegacyMovie::nextInterestingTime(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate, QuickTime::TimeValue *duration) const {
	if (_frames)
		return _frames->nextInterestingTime(flags, from, rate, duration);

	if (duration)
		*duration = 0;

	return -1;
}

void VrLegacyMovie::setPlayHints(uint32 flags, uint32 mask) {
	if (_frames)
		_frames->setPlayHints(flags, mask);
}

void VrLegacyMovie::setActive(bool active) {
	if (_frames)
		_frames->setActive(active);
	else
		_active = active;
}

bool VrLegacyMovie::isActive() const {
	return _frames ? _frames->isActive() : _active;
}

int32 VrLegacyMovie::getSelection(QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const {
	return _frames ? _frames->getSelection(start, duration) : QuickTime::kBadComponentSelector;
}

int32 VrLegacyMovie::setSelection(QuickTime::TimeValue start, QuickTime::TimeValue duration) {
	return _frames ? _frames->setSelection(start, duration) : QuickTime::kBadComponentSelector;
}

int32 VrLegacyMovie::status() const {
	return _frames ? _frames->status() : QuickTime::kNoErr;
}

int16 VrLegacyMovie::volume() const {
	return _frames ? _frames->volume() : 0;
}

void VrLegacyMovie::setVolume(int16 volume) {
	if (_frames)
		_frames->setVolume(volume);
}

Audio::AudioStream *VrLegacyMovie::audioStream() {
	return _frames ? _frames->audioStream() : nullptr;
}

uint VrLegacyMovie::trackCount() const {
	return _frames ? _frames->trackCount() : 0;
}

QuickTime::Track *VrLegacyMovie::track(uint index) {
	return _frames ? _frames->track(index) : nullptr;
}

bool VrLegacyMovie::needsRender() const {
	if (_frames)
		return _frames->needsRender();

	return _stale || _player->needsDraw();
}

const Graphics::Surface *VrLegacyMovie::render() {
	if (_frames)
		return _frames->render();

	// A picture that the player has to make again is drawn, with the palette that the display has;
	// the host is told of it once
	if (_stale || _player->needsDraw()) {
		_paletteReported = _stale && _runtime.options().display.isIndexed();
		_player->draw(_picture);
		_stale = false;
	} else {
		_paletteReported = false;
	}

	return &_picture.rawSurface();
}

bool VrLegacyMovie::paletteChanged() const {
	return _frames ? _frames->paletteChanged() : _paletteReported;
}

const byte *VrLegacyMovie::palette() const {
	if (_frames)
		return _frames->palette();

	return _runtime.options().display.isIndexed() ? _runtime.options().display.palette : nullptr;
}

// The first time that the controller is shown the keys are switched on, as a host that shows the
// controller of its movie wants them to work; a panorama has no bar
void VrLegacyMovie::setControllerVisible(bool visible) {
	if (visible && !_keysSwitchedOn) {
		_keysSwitchedOn = true;
		_player->setKeysEnabled(true);
	}

	if (_frames)
		_frames->setControllerVisible(visible);
}

bool VrLegacyMovie::controllerVisible() const {
	return _frames && _frames->controllerVisible();
}

Common::Rect VrLegacyMovie::controllerRect() const {
	return _frames ? _frames->controllerRect() : Common::Rect();
}

bool VrLegacyMovie::handleEvent(const Common::Event &event) {
	if (event.type == Common::EVENT_KEYDOWN || event.type == Common::EVENT_KEYUP)
		_modifiers = event.kbd.flags & kModifierKeys;

	bool used = _player->handleEvent(event);

	_hostCursor.trackPointer(*_player, event, _view.contains(event.mouse));

	// The controller of the movie of an object follows the pointer while it is held on its bar, and
	// takes what the player did not
	if (_frames && (event.type == Common::EVENT_MOUSEMOVE || !used) && _frames->handleEvent(event))
		used = true;

	return used;
}

} // End of namespace QuickTimeLegacy
