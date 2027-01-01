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

#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// What the handler says of a movie that cannot be opened: the strings of the component
const char *const kLoadFailedText = "Failed to load.";

class MovieHandlerComponent : public MediaHandlerComponent {
public:
	explicit MovieHandlerComponent(Version version) : _version(version) {}

	MediaHandler *createHandler() override {
		return new MovieMediaHandler(_version);
	}

private:
	Version _version;
};

} // End of anonymous namespace

// The sound of the movie on show

ChildMovieSound::ChildMovieSound() : SoundOutput(nullptr), _sourceLock(g_system ? new Common::Mutex() : nullptr), _source(nullptr) {
	// The sound of the release that has the handler
	setOutputRate(44100);
}

ChildMovieSound::~ChildMovieSound() {
	delete _sourceLock;
}

void ChildMovieSound::setSource(Audio::AudioStream *source) {
	if (_sourceLock)
		_sourceLock->lock();

	_source = source;

	if (_sourceLock)
		_sourceLock->unlock();
}

void ChildMovieSound::mixInto(int32 *accumulator, uint32 frames) {
	if (_sourceLock)
		_sourceLock->lock();

	if (_source) {
		_scratch.resize(frames * 2);
		const int read = _source->readBuffer(_scratch.data(), (int)(frames * 2));
		for (int i = 0; i < read; i++)
			accumulator[i] += _scratch[i];
	}

	if (_sourceLock)
		_sourceLock->unlock();
}

MediaHandlerComponent *createMovieHandlerComponent(const MediaServices &services) {
	return new MovieHandlerComponent(services.version);
}

MovieMediaHandler::MovieMediaHandler(Version version) : _version(version), _elementsLoaded(false), _hasElements(false),
		_instantiated(false), _sound(new ChildMovieSound()), _sink(nullptr), _runtime(nullptr), _statusSampleNumber(0), _rate(0), _hints(0),
		_volume(0x100), _balance(0), _bass(0), _treble(0), _meteringEnabled(false), _activeSegmentStart(0), _activeSegmentDuration(0),
		_childPlaysItself(false), _childActivated(false), _internalEdit(false), _inSelect(0), _hasGraphicsMode(false), _image(nullptr), _nextPrerollRead(false), _nextPrerollSeconds(15) {
}

MovieMediaHandler::~MovieMediaHandler() {
	dropChild(_child);
	dropChild(_nextChild);
	dropImage();
}

void MovieMediaHandler::dropImage() {
	if (_image && isInitialized())
		host().compositor().releaseLayer(_image);

	_image = nullptr;
}

ComponentResult MovieMediaHandler::initialize(MediaHost &host, const MediaInit &init) {
	// The track draws a picture and is served at every task, whatever the sample; 5.02 draws with the mode of the track itself
	const uint32 capabilities = kHandlerHasSpatial | kHandlerCanClip | kHandlerNoScheduler | kHandlerWantsTime | (_version >= kVersion5_02 ? kHandlerCanTransferMode : 0);
	setCapabilities(capabilities, capabilities);

	const ComponentResult error = GenericMediaHandler::initialize(host, init);
	if (error != kNoErr)
		return error;

	_runtime = &host.ownerMovie()->runtime();
	_volume = init.volume;
	_activeSegmentStart = 0;
	_activeSegmentDuration = init.trackDuration;

	loadInstantiatedFlag();
	loadMediaProperties();
	return kNoErr;
}

ComponentResult MovieMediaHandler::setActive(bool active) {
	const ComponentResult error = GenericMediaHandler::setActive(active);

	// A track that stops has no movie open
	if (!active) {
		dropChild(_child);
		dropChild(_nextChild);
	}

	return error;
}

ComponentResult MovieMediaHandler::setRate(Fixed rate) {
	const ComponentResult error = GenericMediaHandler::setRate(rate);
	_rate = rate;
	return error;
}

// The movie at the time is opened ahead of the play, and the movie that follows the track is made ready for its time
ComponentResult MovieMediaHandler::preroll(TimeValue movieTime, Fixed rate) {
	_inSelect++;
	selectChildAtMovieTime(movieTime);

	if (_child && _child->followsParentTime && host().edits().mediaTimeAt(movieTime) != -1)
		_child->movie->preroll(parentToChildTime(*_child, movieTime), rate);

	_inSelect--;
	return kNoErr;
}

// The part of the track that plays changed: the movies take their part of it
void MovieMediaHandler::setActiveSegment(TimeValue start, TimeValue end) {
	GenericMediaHandler::setActiveSegment(start, end);

	_activeSegmentStart = start;
	_activeSegmentDuration = start < 0 ? 0 : end - start;

	if (_child)
		setupChildTimeBase(*_child);

	if (_nextChild)
		setupChildTimeBase(*_nextChild);
}

// The hints that a movie of the track takes are given to it when they change
void MovieMediaHandler::setPlayHints(uint32 hints, uint32 mask) {
	GenericMediaHandler::setPlayHints(hints, mask);

	const uint32 old = _hints;
	_hints = playHints();
	if (!_child || _hints == old)
		return;

	static const uint32 kHandedHints[4] = {0x80000, 0x100, 0x8000, 1};
	const uint32 changed = _hints ^ old;
	for (uint i = 0; i < ARRAYSIZE(kHandedHints); i++) {
		if (changed & kHandedHints[i])
			_child->movie->setPlayHints(_hints & kHandedHints[i], kHandedHints[i]);
	}
}

void MovieMediaHandler::setVolume(int16 volume) {
	_volume = volume;
	if (_child && _child->soundEnabled)
		_child->movie->setVolume(volume);
}

void MovieMediaHandler::setBalance(int16 balance) {
	_balance = balance;
	if (!_child || !_child->soundEnabled)
		return;

	for (uint i = 0; i < _child->movie->trackCount(); i++) {
		MediaHandler *handler = _child->movie->trackAt(i)->handler();
		if (handler)
			handler->setBalance(balance);
	}
}

// The size or the place of the track changed: the movie is as large as the track and stays in it
void MovieMediaHandler::displayStateChanged(bool matrix, bool clip) {
	GenericMediaHandler::displayStateChanged(matrix, clip);

	if (_child) {
		updateChildBox(*_child);
		if (clip)
			setChildDisplayClip(*_child);
	}
}

// 5.02 keeps the mode that the track was given; the movie is drawn with it
void MovieMediaHandler::graphicsModeChanged() {
	GenericMediaHandler::graphicsModeChanged();

	if (_version >= kVersion5_02)
		_hasGraphicsMode = true;

	invalidate();
}

// The edits of the track changed: the sample of each movie is looked at again at the next task
void MovieMediaHandler::trackEdited() {
	GenericMediaHandler::trackEdited();

	// The edits that the handler makes itself are not edits that the sample of a movie has to be looked at again for
	if (_internalEdit)
		return;

	if (_child)
		_child->segmentChanged = true;

	if (_nextChild)
		_nextChild->segmentChanged = true;
}

// The pictures of the track hide what is below them when the track copies and so do the pictures of the movie on show
void MovieMediaHandler::getTrackOpaque(bool &opaque, bool &usesComposite) const {
	opaque = currentlyOpaque();
	usesComposite = false;
}

bool MovieMediaHandler::hasCharacteristic(OSType characteristic) const {
	bool has = false;

	if (characteristic == kAudioCharacteristic) {
		if (_child && _child->soundEnabled)
			has = _child->movie->hasTracksWith(kAudioCharacteristic);
	} else {
		switch (characteristic) {
		case MKTAG('a', 'c', 't', 'n'):
			// The movie on show has actions, or the sample has some for the event of its load
			if (_child && _child->movie) {
				StandardController *controller = _child->movie->wiredController();
				has = (controller->info() & kInfoMovieIsInteractive) != 0;
				if (!has)
					has = _child->sample.findChild(0, MKTAG('l', 'o', 'a', 'd'), 1) != 0;
			}

			break;
		case MKTAG('n', 'o', 't', 'i'):
		case MKTAG('t', 'i', 'm', 'b'):
			if (!_elements.empty())
				has = _hasElements;

			break;
		case MKTAG('p', 'r', 'l', 'p'):
			has = true;
			break;
		default:
			break;
		}
	}

	return has || GenericMediaHandler::hasCharacteristic(characteristic);
}

// The step time of a movie that takes the whole screen: the interesting times of the movie on show, as the track sees them. A
// track with no such movie is stepped through the samples of its media.
TimeValue MovieMediaHandler::nextInterestingTime(uint32 flags, TimeValue mediaTime, Fixed rate, TimeValue *duration) const {
	if (!(flags & kNextTimeStep))
		return GenericMediaHandler::nextInterestingTime(flags, mediaTime, rate, duration);

	MovieMediaHandler *self = const_cast<MovieMediaHandler *>(this);
	self->selectChildAtMovieTime(parentMovieTime());
	const MovieChild *child = _child.get();

	if (!child || !child->enableFullScreen || !child->followsParentTime || child->mediaStart > mediaTime || mediaTime > child->mediaEnd)
		return GenericMediaHandler::nextInterestingTime(flags, mediaTime, rate, duration);

	if (duration)
		*duration = 0;

	const TimeScale childScale = child->movie->timeScale();
	const TimeValue childTime = (TimeValue)convertTimeScale(mediaTime, host().samples().timeScale(), childScale);
	TimeValue nextTime = child->movie->nextInterestingTime(flags | kNextTimeIgnoreActiveSegment, childTime, rate, nullptr);

	// A movie that has no time to step to goes on by a quarter of a second
	if (nextTime == -1) {
		TimeValue step = childScale / 4;
		if (!step)
			step = 1;

		if (rate >= 0) {
			nextTime = childTime + step;
			if ((uint32)childTime > (uint32)child->durationLimit)
				return -1;
		} else {
			nextTime = childTime - step;
			if (nextTime < 0)
				nextTime = 0;
		}
	}

	return (TimeValue)convertTimeScale(nextTime, childScale, host().samples().timeScale());
}

SoundOutput *MovieMediaHandler::soundOutput() {
	return _sound.get();
}

// The sound of the movie that is on show is the sound of the track
void MovieMediaHandler::setSoundSource() {
	if (!_sound)
		return;

	if (_child && _child->soundEnabled && _child->movie)
		_sound->setSource(_child->movie->audioStream());
	else
		_sound->setSource(nullptr);
}

// One task of a movie that plays in the track: the movie that is loaded for the next sample is tasked as a movie of a track
void MovieMediaHandler::taskChild(MovieChild &child, uint32 flags, uint32 &result) {
	result = child.movie ? child.movie->runTask(flags) : 0;
}

// Put the picture of the movie on show into the track: the movie draws into a picture of its own and the picture goes
// through the matrix, the clip and the mode of the track
// The matrix that a picture of the size of the track goes through. The track may have been moved by this task, which
// the matrix of the handler does not know until the next one: the matrix of a track that is drawn into the movie is
// worked out again.
Matrix MovieMediaHandler::placeMatrix(Layer *target) {
	if (target && target != host().compositor().composite())
		return drawMatrix();

	host().ownerTrack()->updateDisplayMatrix();
	return host().displayMatrix();
}

void MovieMediaHandler::drawChild(Layer *target, uint32 &result) {
	ModernMovie &movie = *_child->movie;
	Compositor &compositor = host().compositor();
	const Graphics::ManagedSurface &source = movie.compositor().surface();
	const int width = source.w;
	const int height = source.h;

	if (width <= 0 || height <= 0)
		return;

	if (_image && (_image->bounds().width() != width || _image->bounds().height() != height || _image->surface().format != source.format))
		dropImage();

	if (!_image)
		_image = compositor.newLayer(Common::Rect(width, height), source.format);

	if (!_image)
		return;

	// The pixels of the picture of the movie and its colours
	Graphics::ManagedSurface &image = _image->surface();
	const uint bytes = (uint)width * source.format.bytesPerPixel;
	for (int y = 0; y < height; y++)
		memcpy(image.getBasePtr(0, y), source.getBasePtr(0, y), bytes);

	if (source.format.bytesPerPixel == 1 && memcmp(_image->palette(), movie.compositor().palette(), 256 * 3) != 0)
		_image->setPalette(movie.compositor().palette(), 256, _image->paletteSeed() + 1);

	// A picture of the size of the track goes where the track is
	Matrix matrix;
	matrixFromRects(matrix, Common::Rect(width, height), trackRectangle());
	matrixConcat(placeMatrix(target), matrix);

	const bool ownLayer = target && target != compositor.composite();
	const Matte *matte = !ownLayer && host().matte() && !host().matte()->isEmpty() ? host().matte() : nullptr;
	compositor.drawImage(*_image, Common::Rect(width, height), matrix, ownLayer ? nullptr : host().displayClip(), matte,
		ownLayer ? GraphicsMode() : host().graphicsMode(), target);
	result |= kResultDrew;
}

// The track at a task: the movie on show is tasked, and what it drew goes into the track. This is the order of the
// original: the movie is selected for the time, the next movie is tasked, a movie that cannot be shown is a message, and
// the movie follows the rate of the track.
ComponentResult MovieMediaHandler::idle(TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) {
	result = 0;
	_childActivated = false;

	const TimeValue movieTime = taskTime();
	selectChildAtMediaTime(mediaTime, movieTime, true);

	// The movie that was loaded may have come to be the one that shows: the track has idle actions for it
	if (flags & kTaskNoDraw) {
		if (_childActivated)
			result |= kResultActions;

		return kNoErr;
	}

	if (_nextChild) {
		uint32 ignored = 0;
		taskChild(*_nextChild, kMovieTaskChildMovie, ignored);
	}

	if (!_child) {
		// Nothing is on show: the sample is a message, the text that it has or that the movie could not be opened
		if (mediaTime != -1 && (flags & kTaskForce)) {
			drawStatusMessage(target, _statusText.empty() ? Common::String(kLoadFailedText) : _statusText, nullptr, 8);
			result |= kResultDrew;
		}

		return kNoErr;
	}

	MovieChild &child = *_child;

	// A movie that is loaded is shown; one that is not yet shows its message
	if (child.showStatusMessage && mediaTime != -1) {
		updateLoadingState(child, movieTime);
		if (child.showStatusMessage) {
			drawStatusMessage(target, _statusText.empty() ? Common::String("Loading...") : _statusText, child.backColor, 0);
			result |= kResultDrew;
			return kNoErr;
		}
	}

	// The movie follows the rate of the track unless its own controller set a rate
	if (child.followsParentTime) {
		TimeBase &timeBase = child.movie->timeBase();
		if (timeBase.rate() == child.rate)
			_childPlaysItself = false;
		else if (!_childPlaysItself)
			timeBase.setRate(child.rate);
	}

	// Only ask whether a frame is due
	if (flags & kTaskReportOnly) {
		if (child.movie->runTask(kTaskReportOnly) & kResultDue)
			result |= kResultDue;

		return kNoErr;
	}

	bool tasked = false;
	bool drew = false;

	if ((flags & kTaskForce) && mediaTime != -1) {
		// The picture is made again; from 5.02 the controller of the movie does it with its idle
		if (_version >= kVersion5_02) {
			drew = (child.movie->runTask(0) & kResultDrew) != 0;
			tasked = true;
		} else {
			child.movie->updateMovie();
		}

		result |= kResultDrew;
	}

	updateLoadingState(child, movieTime);

	// A movie that plays alone starts when it is ready
	if (!child.followsParentTime && child.playWhenReady) {
		const Fixed preferredRate = child.movie->preferredRate();
		child.playWhenReady = false;
		uint32 ignored = 0;
		taskChild(child, flags, ignored);
		child.movie->wiredController()->doAction(kActionPrerollAndPlay, (intptr)preferredRate);
	}

	if (!tasked)
		drew = (child.movie->runTask(0) & kResultDrew) != 0;

	if (drew || (flags & kTaskForce))
		drawChild(target, result);

	if (_nextChild) {
		uint32 ignored = 0;
		taskChild(*_nextChild, kMovieTaskChildMovie, ignored);
	}

	return kNoErr;
}

// What the movie of a sample is asked for the parent movie: the movie cannot be shown until it is loaded. The movies are
// read whole, so the answer is that it is loaded.
void MovieMediaHandler::updateLoadingState(MovieChild &child, TimeValue movieTime) {
	bool loading = false;
	const TimeValue childTime = parentToChildTime(child, movieTime);
	if (maxLoadedTime(child) < childTime && maxLoadedTime(child) < child.movie->duration())
		loading = true;

	if (loading != child.showStatusMessage) {
		child.showStatusMessage = loading;
		setChildDisplayClip(child);
		if (loading)
			child.movie->invalidateRegion(nullptr);
	}
}

// The sound and the display of the movie on show

ComponentResult MovieMediaHandler::setBassAndTreble(int16 bass, int16 treble) {
	_bass = bass;
	_treble = treble;

	if (_child && _child->soundEnabled) {
		for (uint i = 0; i < _child->movie->trackCount(); i++) {
			MediaHandler *handler = _child->movie->trackAt(i)->handler();
			if (handler && handler->mediaType() == kSoundMediaType)
				static_cast<SoundMediaHandler *>(handler)->setBassAndTreble(bass, treble);
		}
	}

	return kNoErr;
}

ComponentResult MovieMediaHandler::getBassAndTreble(int16 &bass, int16 &treble) const {
	bass = _bass;
	treble = _treble;
	return kNoErr;
}

ComponentResult MovieMediaHandler::setLevelMetering(bool enabled) {
	_meteringEnabled = enabled;

	if (_child && _child->soundEnabled) {
		for (uint i = 0; i < _child->movie->trackCount(); i++) {
			MediaHandler *handler = _child->movie->trackAt(i)->handler();
			if (handler && handler->mediaType() == kSoundMediaType)
				static_cast<SoundMediaHandler *>(handler)->setSoundLevelMeteringEnabled(enabled);
		}
	}

	return kNoErr;
}

ComponentResult MovieMediaHandler::getLevelMetering(bool &enabled) const {
	enabled = _meteringEnabled;
	return kNoErr;
}

// The levels of the sound of the movie: the mean of what its sound tracks answer. The count of the channels is one, as the
// original keeps it, so that the right channel is the left one.
ComponentResult MovieMediaHandler::levelMeterInfo(SoundOutput::LevelMeter &info) {
	int32 leftTotal = 0;
	int32 rightTotal = 0;
	int32 answered = 0;

	info.channels = 1;
	info.left = 0;
	info.right = 0;

	if (_child && _child->soundEnabled && _meteringEnabled) {
		for (uint i = 0; i < _child->movie->trackCount(); i++) {
			MediaHandler *handler = _child->movie->trackAt(i)->handler();
			if (!handler || handler->mediaType() != kSoundMediaType)
				continue;

			SoundOutput::LevelMeter track;
			if (static_cast<SoundMediaHandler *>(handler)->getSoundLevelMeterInfo(track) != kNoErr)
				continue;

			answered++;
			leftTotal += track.left;
			rightTotal += track.left;
		}

		if (answered) {
			info.left = (uint8)(leftTotal / answered);
			info.right = (uint8)(rightTotal / answered);
		}
	}

	return kNoErr;
}

ComponentResult MovieMediaHandler::setEqualizerBands(const Common::Array<uint32> &frequencies) {
	_bands = frequencies;

	if (_child) {
		for (uint i = 0; i < _child->movie->trackCount(); i++) {
			MediaHandler *handler = _child->movie->trackAt(i)->handler();
			if (handler && handler->mediaType() == kSoundMediaType)
				static_cast<SoundMediaHandler *>(handler)->setSoundEqualizerBands(frequencies.empty() ? nullptr : frequencies.data(), (int16)frequencies.size());
		}
	}

	return kNoErr;
}

ComponentResult MovieMediaHandler::equalizerBands(Common::Array<uint32> &frequencies) const {
	frequencies = _bands;
	return kNoErr;
}

// The level of each band: the mean of what the sound tracks of the movie answer
ComponentResult MovieMediaHandler::equalizerBandLevels(Common::Array<uint8> &levels) {
	levels.clear();
	levels.resize(_bands.size());

	if (_bands.empty() || !_child)
		return kNoErr;

	Common::Array<uint32> sums;
	sums.resize(_bands.size());
	int32 answered = 0;

	for (uint i = 0; i < _child->movie->trackCount(); i++) {
		MediaHandler *handler = _child->movie->trackAt(i)->handler();
		if (!handler || handler->mediaType() != kSoundMediaType)
			continue;

		Common::Array<uint8> trackLevels;
		if (static_cast<SoundMediaHandler *>(handler)->getSoundEqualizerBandLevels(trackLevels) != kNoErr)
			continue;

		for (uint band = 0; band < _bands.size() && band < trackLevels.size(); band++)
			sums[band] += trackLevels[band];

		answered++;
	}

	if (answered) {
		for (uint band = 0; band < _bands.size(); band++)
			levels[band] = (uint8)(sums[band] / (uint32)answered);
	}

	return kNoErr;
}

// What the controller and the programs ask of the movie on show

ComponentResult MovieMediaHandler::childTimeScale(TimeScale &scale) {
	selectChildAtMovieTime(parentMovieTime());
	if (!_child)
		return kInvalidMovie;

	scale = _child->movie->timeScale();
	return kNoErr;
}

ComponentResult MovieMediaHandler::childDuration(TimeValue &duration) {
	selectChildAtMovieTime(parentMovieTime());
	if (!_child)
		return kInvalidMovie;

	duration = _child->movie->duration();
	return kNoErr;
}

ComponentResult MovieMediaHandler::childTime(TimeValue &time) {
	selectChildAtMovieTime(parentMovieTime());
	if (!_child)
		return kInvalidMovie;

	time = _child->movie->getCurrentTime();
	return kNoErr;
}

ComponentResult MovieMediaHandler::childMatrix(Matrix &matrix) {
	selectChildAtMovieTime(parentMovieTime());
	if (!_child)
		return kInvalidMovie;

	matrix = _child->movie->matrix();
	return kNoErr;
}

ComponentResult MovieMediaHandler::childNaturalBounds(Common::Rect &bounds) {
	selectChildAtMovieTime(parentMovieTime());
	if (!_child)
		return kInvalidMovie;

	bounds = _child->movie->naturalBounds();
	return kNoErr;
}

ComponentResult MovieMediaHandler::childTrackIds(Common::Array<int32> &ids) {
	selectChildAtMovieTime(parentMovieTime());
	ids.clear();
	if (!_child)
		return kInvalidMovie;

	for (uint i = 0; i < _child->movie->trackCount(); i++)
		ids.push_back((int32)_child->movie->trackAt(i)->id());

	return kNoErr;
}

ComponentResult MovieMediaHandler::childTrackMediaType(int32 trackId, OSType &type) {
	selectChildAtMovieTime(parentMovieTime());
	if (!_child)
		return kInvalidMovie;

	ModernTrack *track = _child->movie->trackById((uint32)trackId);
	if (!track)
		return kTrackNotInMovie;

	type = track->mediaType();
	return kNoErr;
}

// Load the movie that a reference of the handler names, and show it at the time of the movie
ComponentResult MovieMediaHandler::loadFromDataReference(int32 id) {
	MovieDataReference reference;
	int16 foundIndex = 0;
	const ComponentResult error = dataReference(id, 0, reference, foundIndex);
	if (error != kNoErr)
		return error;

	const TimeValue time = parentMovieTime();
	DataRefEntry entry;
	entry.type = reference.type;
	entry.data = reference.data;
	loadChildAtMediaTime(host().edits().mediaTimeAt(time), time, false, &entry);
	if (_child)
		activateChild(*_child);

	return kNoErr;
}

// An address gets a query added to it: "?qtlist=" and the query with the characters that an address cannot hold
// written as % and their code (5.02)
ComponentResult MovieMediaHandler::loadFromDataReferenceWithQuery(int32 id, const Common::String &query) {
	MovieDataReference reference;
	int16 foundIndex = 0;
	ComponentResult error = dataReference(id, 0, reference, foundIndex);
	if (error != kNoErr)
		return error;

	if (reference.type != MKTAG('u', 'r', 'l', ' '))
		return kParamErr;

	Common::String encoded;
	for (uint i = 0; i < query.size(); i++) {
		const byte c = (byte)query[i];
		const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' ||
			c == '*' || c == '~';

		if (plain) {
			encoded += (char)c;
		} else {
			static const char kHex[] = "0123456789ABCDEF";
			encoded += '%';
			encoded += kHex[c >> 4];
			encoded += kHex[c & 15];
		}
	}

	// The address ends at its zero byte: the query goes there
	Common::String address;
	for (uint i = 0; i < reference.data.size() && reference.data[i]; i++)
		address += (char)reference.data[i];

	address += "?qtlist=" + encoded;

	DataRefEntry entry;
	entry.type = reference.type;
	entry.data.resize(address.size() + 1);
	memcpy(entry.data.data(), address.c_str(), address.size() + 1);

	const TimeValue time = parentMovieTime();
	loadChildAtMediaTime(host().edits().mediaTimeAt(time), time, false, &entry);
	if (_child)
		activateChild(*_child);

	return kNoErr;
}

// The events of the host go to the movie that shows: its controller gets the press and the pointer as its own
bool MovieMediaHandler::handleHostEvent(const Common::Event &event, const Common::Point &where) {
	if (!_child || !_child->movie)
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

	// The place in the picture of the movie: the matrix of the track puts the picture in the movie
	Matrix inverse;
	if (!matrixInverse(host().displayMatrix(), inverse))
		return false;

	Fixed point[2] = {(Fixed)((where.x << 16) + 0x8000), (Fixed)((where.y << 16) + 0x8000)};
	if (transformPoints(inverse, point, 1) != 0)
		return false;

	Common::Event forwarded = event;
	forwarded.mouse = Common::Point((int16)(point[0] >> 16), (int16)(point[1] >> 16));
	return _child->movie->handleEvent(forwarded);
}

ComponentResult MovieMediaHandler::actionsForEvent(const WiredEvent &event, int32 objectId, WiredActionList &list, bool &notHandled) {
	notHandled = false;
	list = WiredActionList();

	// Only the load of the movie has actions
	if (event.type != MKTAG('l', 'o', 'a', 'd') || !_child || _child->sample.isEmpty() || !_child->movie)
		return kNoErr;

	const AtomContainer::Atom atom = _child->sample.findChild(0, MKTAG('l', 'o', 'a', 'd'), 1);
	if (!atom)
		return kNoErr;

	ComponentResult error = _child->sample.copyAtom(atom, _loadActions);
	if (error != kNoErr)
		return error;

	list.container = &_loadActions;
	list.parent = _loadActions.findChild(0, MKTAG('l', 'o', 'a', 'd'), 1);
	return kNoErr;
}

// The track tells the movie that the movie on show loaded, when the movie runs the actions that the tracks queued
ComponentResult MovieMediaHandler::doIdleActions() {
	if (!_sink || !host().ownerTrack())
		return kNoErr;

	WiredEvent event;
	event.version = 1;
	event.type = MKTAG('l', 'o', 'a', 'd');
	event.flags = 0;
	_sink->deliver(*host().ownerTrack(), 0, event);
	return kNoErr;
}

} // End of namespace QuickTimeModern
