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

#include "video/quicktime/decoder.h"

#include "audio/audiostream.h"
#include "common/textconsole.h"

namespace QuickTime {

static const Fixed kRateForward = 0x00010000;
static const uint kMaxFrames = 1 << 22; // a movie that never stops reporting frames is damaged
static const uint32 kTaskInterval = 20; // milliseconds between the tasks of a movie that runs

/**
 * The picture of the movie as a list of frames: the times at which it changes.
 */
class Decoder::VideoTrackHandler : public Video::VideoDecoder::VideoTrack {
public:
	VideoTrackHandler(Decoder *decoder, Movie *movie, const DisplayModel &display);

	// The next frame to decode is the one on screen at the time.
	void seekToTime(TimeValue time);

	// While the movie runs, the frame is the one that it shows at its own time instead of the one
	// that is next.
	void setFollowing(bool following) { _following = following; }

	uint16 getWidth() const override { return _movie->box().width(); }
	uint16 getHeight() const override { return _movie->box().height(); }
	Graphics::PixelFormat getPixelFormat() const override { return _format; }
	int getCurFrame() const override { return _shownFrame; }
	int getFrameCount() const override { return _frameTimes.size(); }
	bool endOfTrack() const override;
	uint32 getNextFrameStartTime() const override;
	const Graphics::Surface *decodeNextFrame() override;
	const byte *getPalette() const override;
	bool hasDirtyPalette() const override { return _dirtyPalette; }
	Audio::Timestamp getFrameTime(uint frame) const override;
	Audio::Timestamp getDuration() const override { return Audio::Timestamp(0, _movie->duration(), _timeScale); }
	bool isSeekable() const override { return true; }
	bool seek(const Audio::Timestamp &time) override { return true; } // the decoder moves the movie
	bool rewind() override;
	bool setReverse(bool reverse) override;
	bool isReversed() const override { return _reversed; }

private:
	void collectFrameTimes();
	int frameIndexAt(TimeValue time) const;
	TimeValue frameEnd(int frame) const;
	uint32 toMilliseconds(TimeValue time) const { return (uint32)((int64)time * 1000 / _timeScale); }
	bool runs() const { return _following && !_reversed; }
	const Graphics::Surface *show(int frame);
	void updatePalette();

	Decoder *_decoder;
	Movie *_movie;
	TimeScale _timeScale;
	Graphics::PixelFormat _format;
	bool _indexed;
	Common::Array<TimeValue> _frameTimes;
	int _shownFrame; // the frame decoded last, -1 when none since the start or a seek
	int _nextFrame;  // the frame decoded next, in the direction of play
	bool _reversed;
	bool _following;
	bool _paletteStale;
	mutable bool _dirtyPalette;
	byte _palette[256 * 3];
};

Decoder::VideoTrackHandler::VideoTrackHandler(Decoder *decoder, Movie *movie, const DisplayModel &display) : _decoder(decoder), _movie(movie),
		_timeScale(movie->timeScale()), _indexed(display.depth <= 8), _shownFrame(-1), _nextFrame(0), _reversed(false), _following(false), _paletteStale(true),
		_dirtyPalette(false) {
	_format = _indexed ? Graphics::PixelFormat::createFormatCLUT8() : display.format;
	memset(_palette, 0, sizeof(_palette));
	collectFrameTimes();
}

void Decoder::VideoTrackHandler::collectFrameTimes() {
	// The edge flag lets the search return a frame at time 0, the rest of the frames come strictly
	// after the last one. The search stays inside the active segment, which is the whole movie as
	// it is loaded: a frame that starts after the end of a trimmed movie is never on screen
	uint32 flags = kNextTimeMediaSample | kNextTimeEdgeOK;
	TimeValue time = 0;

	while (_frameTimes.size() < kMaxFrames) {
		TimeValue length = 0;
		TimeValue next = _movie->nextInterestingTime(flags, time, kRateForward, &length);
		if (next < 0)
			break;

		// The start of a sample is rounded to the time scale of the movie, so a search can answer
		// with the time that it was given when the next sample starts between two units: it goes on
		// from the next unit
		if (!_frameTimes.empty() && next <= time) {
			if (++time >= _movie->duration())
				break;

			continue;
		}

		_frameTimes.push_back(next);
		time = next;
		flags &= ~kNextTimeEdgeOK;
	}
}

int Decoder::VideoTrackHandler::frameIndexAt(TimeValue time) const {
	int found = 0;
	int low = 0;
	int high = (int)_frameTimes.size() - 1;

	while (low <= high) {
		int middle = (low + high) / 2;
		if (_frameTimes[middle] <= time) {
			found = middle;
			low = middle + 1;
		} else {
			high = middle - 1;
		}
	}

	return found;
}

TimeValue Decoder::VideoTrackHandler::frameEnd(int frame) const {
	if (frame + 1 < (int)_frameTimes.size())
		return _frameTimes[frame + 1];

	return MAX(_movie->duration(), _frameTimes[frame]);
}

void Decoder::VideoTrackHandler::seekToTime(TimeValue time) {
	_shownFrame = -1;
	_nextFrame = frameIndexAt(time);
	_paletteStale = true;
}

bool Decoder::VideoTrackHandler::rewind() {
	seekToTime(0);
	return true;
}

bool Decoder::VideoTrackHandler::setReverse(bool reverse) {
	if (reverse != _reversed) {
		_reversed = reverse;

		// The frame on screen stays; the one decoded next is its neighbour in the new direction
		if (_shownFrame >= 0)
			_nextFrame = _shownFrame + (reverse ? -1 : 1);
	}

	return true;
}

bool Decoder::VideoTrackHandler::endOfTrack() const {
	if (_reversed)
		return _nextFrame < 0;

	if (_nextFrame < (int)_frameTimes.size())
		return false;

	// A movie that runs goes on asking for tasks until it is over, for its sound
	return !(_following && !_movie->isDone());
}

uint32 Decoder::VideoTrackHandler::getNextFrameStartTime() const {
	if (endOfTrack())
		return 0;

	if (runs()) {
		// The movie wants a task every so often, and its next frame is due when its own time gets
		// there, which can be a little before or after the time of the decoder
		uint32 due = _decoder->_taskDue;

		if (_nextFrame < (int)_frameTimes.size()) {
			const int64 ahead = (int64)_frameTimes[_nextFrame] - _movie->getCurrentTime();
			if (ahead <= 0)
				return 0;

			const Common::Rational rate = _decoder->getRate();
			const uint32 wait = rate == 0 ? 0 : (uint32)(Common::Rational((int)(ahead * 1000 / _timeScale)) / rate).toInt();
			due = MIN<uint32>(due, _decoder->getTime() + wait);
		}

		return due;
	}

	// Going backwards a frame is due when the time drops below the start of the one on screen,
	// which is its own end
	if (_reversed)
		return toMilliseconds(frameEnd(_nextFrame));

	// A movie with sound starts to run with the first frame that the host asks for, whenever that
	// frame is
	if (_shownFrame < 0 && _decoder->_hasSound)
		return 0;

	// After a seek the frame on screen at the new time has started already, and a movie whose first
	// picture comes later has nothing to show before it
	return toMilliseconds(_frameTimes[_nextFrame]);
}

const Graphics::Surface *Decoder::VideoTrackHandler::decodeNextFrame() {
	if (_nextFrame < 0 || _nextFrame >= (int)_frameTimes.size())
		return 0;

	if (!runs()) {
		_movie->setCurrentTime(_frameTimes[_nextFrame]);
		return show(_nextFrame);
	}

	// The picture is the one that the movie shows at its own time; a movie that has not reached the
	// frame that is next has no new picture, and the last one stays
	const TimeValue now = _movie->pictureTime();
	return _frameTimes[_nextFrame] > now ? 0 : show(frameIndexAt(now));
}

const Graphics::Surface *Decoder::VideoTrackHandler::show(int frame) {
	const Graphics::Surface *surface = _movie->render();
	updatePalette();

	_shownFrame = frame;
	_nextFrame = frame + (_reversed ? -1 : 1);
	return surface;
}

void Decoder::VideoTrackHandler::updatePalette() {
	if (!_indexed || !(_paletteStale || _movie->paletteChanged()))
		return;

	const byte *palette = _movie->palette();
	if (palette) {
		memcpy(_palette, palette, sizeof(_palette));
		_dirtyPalette = true;
	}

	_paletteStale = false;
}

const byte *Decoder::VideoTrackHandler::getPalette() const {
	_dirtyPalette = false;
	return _palette;
}

Audio::Timestamp Decoder::VideoTrackHandler::getFrameTime(uint frame) const {
	if (frame >= _frameTimes.size())
		return VideoTrack::getFrameTime(frame);

	return Audio::Timestamp(0, _frameTimes[frame], _timeScale);
}

/**
 * What the decoder plays for a movie whose only sound is music: the notes go to the music device of
 * the runtime, and this stream of silence keeps the movie running and gives it a clock.
 */
class Decoder::SilentStream : public Audio::AudioStream {
public:
	int readBuffer(int16 *buffer, const int numSamples) override {
		memset(buffer, 0, numSamples * sizeof(int16));
		return numSamples;
	}

	bool isStereo() const override { return false; }
	int getRate() const override { return 22050; }
	bool endOfData() const override { return false; }
};

/**
 * The sound of the movie: the stream stays owned by the movie, which has to outlive the track.
 */
class Decoder::AudioTrackHandler : public Video::VideoDecoder::AudioTrack {
public:
	AudioTrackHandler(Decoder *decoder, Movie *movie, Audio::AudioStream *stream, Audio::Mixer::SoundType soundType) :
			AudioTrack(soundType), _decoder(decoder), _movie(movie), _stream(stream) {}

	bool isSeekable() const override { return true; }
	bool seek(const Audio::Timestamp &time) override { return true; } // the decoder moves the movie
	bool rewind() override { return true; }
	Audio::Timestamp getDuration() const override { return Audio::Timestamp(0, _movie->duration(), _movie->timeScale()); }

	// A stream that has nothing to give for a moment is not over (a movie fills it as it runs), and
	// the stream of some movies never says that it is: the sound is over when the stream says so or
	// the movie is
	bool endOfTrack() const override { return !_decoder->isPlaying() || _stream->endOfStream() || _movie->isDone(); }

protected:
	// VideoDecoder asks for the stream when it hands it to the mixer: that is when the movie that
	// plays is started, so that its sound is made from that moment on and not from the first update
	Audio::AudioStream *getAudioStream() const override {
		_decoder->syncMovie();
		return _stream;
	}

	// VideoDecoder pauses its tracks to pause and to resume and, with the pause level reset, when
	// it stops
	void pauseIntern(bool shouldPause) override {
		AudioTrack::pauseIntern(shouldPause);
		_decoder->syncMovie();
	}

private:
	Decoder *_decoder;
	Movie *_movie;
	Audio::AudioStream *_stream;
};

static bool hasMusicTrack(Movie *movie) {
	for (uint i = 0; i < movie->trackCount(); i++) {
		if (movie->track(i)->mediaType() == MKTAG('m', 'u', 's', 'i'))
			return true;
	}

	return false;
}

Decoder::Decoder(Runtime *runtime) : _runtime(runtime), _movie(0), _stream(0), _video(0), _silence(0), _hasSound(false), _running(false), _stopped(false),
		_runningRate(0), _taskDue(0) {
}

Decoder::~Decoder() {
	close();
}

bool Decoder::loadStream(Common::SeekableReadStream *stream) {
	close();
	_stream = stream;

	if (!_runtime || !stream) {
		warning("QuickTime: no runtime or no stream to load a movie");
		close();
		return false;
	}

	// The decoder keeps the stream so that it is released after the movie, whatever the runtime
	// does with a refusal
	_movie = _runtime->openMovie(stream, DisposeAfterUse::NO);
	if (!_movie) {
		warning("QuickTime: the movie could not be opened");
		close();
		return false;
	}

	if (_movie->timeScale() > 0) {
		VideoTrackHandler *video = new VideoTrackHandler(this, _movie, _runtime->options().display);

		if (video->getFrameCount() != 0 && !_movie->box().isEmpty()) {
			_video = video;
			addTrack(video);
		} else {
			delete video;
		}

		Audio::AudioStream *sound = _movie->audioStream();
		if (!sound && hasMusicTrack(_movie)) {
			_silence = new SilentStream();
			sound = _silence;
		}

		if (sound) {
			_hasSound = true;
			addTrack(new AudioTrackHandler(this, _movie, sound, getSoundType()));
		}
	}

	if (!isVideoLoaded()) {
		warning("QuickTime: the movie has neither a picture nor a sound that can be played");
		close();
		return false;
	}

	return true;
}

void Decoder::close() {
	// The tracks and the sound that the mixer plays go first, the movie owns what they use
	VideoDecoder::close();
	delete _silence;
	_silence = 0;
	_video = 0;
	_hasSound = false;
	_running = false;
	_stopped = false;
	_taskDue = 0;

	if (_movie) {
		_runtime->closeMovie(_movie);
		_movie = 0;
	}

	delete _stream;
	_stream = 0;
}

bool Decoder::rewind() {
	if (_movie)
		_movie->setCurrentTime(0);

	_taskDue = 0;
	return VideoDecoder::rewind();
}

void Decoder::readNextPacket() {
	syncMovie();

	if (_running) {
		_runtime->taskMovie(_movie);
		_taskDue = getTime() + kTaskInterval;
	}
}

void Decoder::syncMovie() {
	if (!_movie || !_hasSound)
		return;

	bool run = isPlaying() && !isPaused();
	Fixed rate = (getRate() * kRateForward).toInt();

	if (run && (!_running || rate != _runningRate)) {
		// A movie that was stopped goes on from where it is, which is where the decoder was left;
		// one that never ran starts where the decoder is
		if (!_running && !_stopped) {
			TimeValue time = (TimeValue)((int64)getTime() * _movie->timeScale() / 1000);
			_movie->setCurrentTime(CLIP<TimeValue>(time, 0, _movie->duration()));
		}

		// Only an active movie is updated by Runtime::task(); Movie::start() would take the
		// preferred rate of the movie
		if (!_running)
			_movie->setActive(true);

		_movie->setRate(rate);
		_running = true;
		_stopped = false;
		_runningRate = rate;
	} else if (!run && _running) {
		_movie->stop();
		_running = false;
		_stopped = true;
	}

	if (_video)
		_video->setFollowing(_running);
}

bool Decoder::seekIntern(const Audio::Timestamp &time) {
	if (!_movie)
		return false;

	TimeValue movieTime = time.convertToFramerate(_movie->timeScale()).totalNumberOfFrames();
	movieTime = CLIP<TimeValue>(movieTime, 0, _movie->duration());

	_movie->setCurrentTime(movieTime);
	if (_video)
		_video->seekToTime(movieTime);

	_taskDue = 0;
	return true;
}

} // End of namespace QuickTime
