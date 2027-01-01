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

#include <cxxtest/TestSuite.h>

#include "audio/audiostream.h"
#include "audio/mixer_intern.h"
#include "backends/mixer/mixer.h"
#include "backends/modular-backend.h"
#include "backends/mutex/null/null-mutex.h"
#include "common/memstream.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/decoder.h"

// The decoder is tested against a movie and a runtime made here: the frames carry their index as a
// pattern, the system has a manual clock and a mixer that is only played when the test says so.

class QuickTimeDecoderTestMixerManager : public MixerManager {
public:
	void init() override {
		_mixer = new Audio::MixerImpl(22050, true, 1024);
		_mixer->setReady(true);
	}
	void suspendAudio() override {}
	int resumeAudio() override { return 0; }
	bool isNullDevice() const override { return true; }
};

class QuickTimeDecoderTestSystem : public ModularMixerBackend, public ModularGraphicsBackend {
public:
	// The mixer takes a clock that reads zero for a channel that has not played yet, so the clock
	// starts later
	QuickTimeDecoderTestSystem() : _millis(1000) {}

	// To be called once g_system is this object: the mixer takes its mutex from there
	void setUpMixer() {
		_mixerManager = new QuickTimeDecoderTestMixerManager();
		_mixerManager->init();
	}

	uint32 getMillis(bool skipRecord = false) override { return _millis; }
	void delayMillis(uint msecs) override { _millis += msecs; }
	void getTimeAndDate(TimeDate &td, bool skipRecord = false) const override { td = TimeDate(); }
	Common::MutexInternal *createMutex() override { return new NullMutexInternal(); }
	void quit() override {}
	void logMessage(LogMessageType::Type type, const char *message) override {}

	/**
	 * What the audio device does: asks the mixer for the sound of the given
	 * number of output frames.
	 */
	void playFrames(uint frames, Common::Array<int16> &output) {
		output.resize(frames * 2);
		static_cast<Audio::MixerImpl *>(getMixer())->mixCallback((byte *)&output[0], frames * 4);
	}

private:
	uint32 _millis;
};

class QuickTimeDecoderTestStream : public Common::MemoryReadStream {
public:
	QuickTimeDecoderTestStream(int *deleted) : Common::MemoryReadStream(_bytes, sizeof(_bytes)), _deleted(deleted) {
		memset(_bytes, 0, sizeof(_bytes));
	}
	~QuickTimeDecoderTestStream() override { ++*_deleted; }

private:
	byte _bytes[16];
	int *_deleted;
};

/**
 * A constant tone that ends after a number of frames, owned by the movie like
 * the real stream is.
 */
class QuickTimeDecoderTestSound : public Audio::AudioStream {
public:
	QuickTimeDecoderTestSound(int *deleted, int level, uint frames) : _deleted(deleted), _level(level), _remaining(frames), framesRead(0) {}
	~QuickTimeDecoderTestSound() override { ++*_deleted; }

	int readBuffer(int16 *buffer, const int numSamples) override {
		int count = MIN<int>(numSamples, _remaining);
		for (int i = 0; i < count; i++)
			buffer[i] = _level;
		_remaining -= count;
		framesRead += count;
		return count;
	}
	bool isStereo() const override { return false; }
	int getRate() const override { return 22050; }
	bool endOfData() const override { return _remaining == 0; }

	int framesRead;

private:
	int *_deleted;
	int _level;
	int _remaining;
};

struct QuickTimeDecoderTestSpec {
	QuickTime::TimeScale scale;
	Common::Array<QuickTime::TimeValue> frameTimes;
	QuickTime::TimeValue duration;
	int16 width;
	int16 height;
	bool sound;
	uint soundFrames;
	uint paletteEvery; // the palette changes every this many frames
	bool runaway;      // the movie never stops reporting frames
	bool refuseOpen;
	bool followsSound; // the movie that runs takes its time from the sound that was read, as a movie with sound does
	bool music;        // the movie has a music track, which makes no stream

	QuickTimeDecoderTestSpec() : scale(600), duration(400), width(32), height(16), sound(false), soundFrames(22050), paletteEvery(3),
			runaway(false), refuseOpen(false), followsSound(false), music(false) {
		// Frames of different length: the times come from the movie, not from a frame rate
		const QuickTime::TimeValue times[] = {0, 25, 50, 125, 150, 175, 300, 325, 350, 375};
		for (uint i = 0; i < ARRAYSIZE(times); i++)
			frameTimes.push_back(times[i]);
	}

	uint32 frameMilliseconds(uint frame) const { return (uint32)((int64)frameTimes[frame] * 1000 / scale); }
	uint32 durationMilliseconds() const { return (uint32)((int64)duration * 1000 / scale); }
};

class QuickTimeDecoderTestTrack : public QuickTime::Track {
public:
	QuickTimeDecoderTestTrack() : _layer(0), _volume(0x100) {}

	QuickTime::OSType mediaType() const override { return MKTAG('m', 'u', 's', 'i'); }
	bool enabled() const override { return true; }
	void setEnabled(bool enabled) override {}
	int16 layer() const override { return _layer; }
	void setLayer(int16 layer) override { _layer = layer; }
	const QuickTime::Matrix &matrix() const override { return _matrix; }
	void setMatrix(const QuickTime::Matrix &matrix) override { _matrix = matrix; }
	int16 volume() const override { return _volume; }
	void setVolume(int16 volume) override { _volume = volume; }

private:
	int16 _layer;
	int16 _volume;
	QuickTime::Matrix _matrix;
};

class QuickTimeDecoderTestMovie : public QuickTime::Movie {
public:
	QuickTimeDecoderTestMovie(const QuickTimeDecoderTestSpec &spec, const QuickTime::DisplayModel &display, int *soundsDeleted) :
			_spec(spec), _indexed(display.depth <= 8), _time(0), _rate(0), _clock(g_system->getMillis()), _active(false), _paletteChanged(false),
			_controller(false),
			rateCalls(0), renderCalls(0), sound(0) {
		_format = _indexed ? Graphics::PixelFormat::createFormatCLUT8() : display.format;
		memset(_palette, 0, sizeof(_palette));
		if (spec.sound)
			sound = new QuickTimeDecoderTestSound(soundsDeleted, 8000, spec.soundFrames);
	}
	~QuickTimeDecoderTestMovie() override {
		_surface.free();
		delete sound;
	}

	// geometry
	Common::Rect box() const override { return Common::Rect(0, 0, _spec.width, _spec.height); }
	void setBox(const Common::Rect &newBox) override {}
	void setMatrix(const QuickTime::Matrix &matrix) override {}

	// time
	QuickTime::TimeScale timeScale() const override { return _spec.scale; }
	QuickTime::TimeValue duration() const override { return _spec.duration; }
	QuickTime::TimeValue getCurrentTime() const override {
		moveClock();
		return _time;
	}
	void setCurrentTime(QuickTime::TimeValue time) override {
		moveClock();
		_time = time;
		timesSet.push_back(time);
	}
	QuickTime::Fixed rate() const override { return _rate; }
	void setRate(QuickTime::Fixed newRate) override {
		moveClock();
		_rate = newRate;
		ratesSet.push_back(newRate);
		rateCalls++;
	}
	void start() override {
		_active = true;
		setRate(0x10000);
	}
	void stop() override {
		_active = false;
		setRate(0);
	}
	void setActive(bool active) override { _active = active; }
	bool isActive() const override { return _active; }
	bool isDone() const override { return false; }
	void setLoop(QuickTime::LoopMode mode) override {}
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue length) override {}
	void preroll(QuickTime::TimeValue time, QuickTime::Fixed newRate) override {}
	void step(int32 frames) override {}
	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed searchRate,
			QuickTime::TimeValue *length) const override {
		searches.push_back(Search(flags, from));
		*length = 0;

		if (_spec.runaway)
			return from + 1;

		if (!(flags & QuickTime::kNextTimeMediaSample))
			return -1;

		bool edgeOk = (flags & QuickTime::kNextTimeEdgeOK) != 0;
		for (uint i = 0; i < _spec.frameTimes.size(); i++) {
			QuickTime::TimeValue time = _spec.frameTimes[i];
			if (time > from || (edgeOk && time == from)) {
				*length = (i + 1 < _spec.frameTimes.size() ? _spec.frameTimes[i + 1] : _spec.duration) - time;
				return time;
			}
		}

		return -1;
	}
	void setPlayHints(uint32 flags, uint32 mask) override {}

	// sound
	int16 volume() const override { return 0x100; }
	void setVolume(int16 newVolume) override {}
	Audio::AudioStream *audioStream() override { return sound; }

	// tracks
	uint trackCount() const override { return _spec.music ? 1 : 0; }
	QuickTime::Track *track(uint index) override { return _spec.music && index == 0 ? &_musicTrack : 0; }

	// output
	bool needsRender() const override { return true; }
	const Graphics::Surface *render() override {
		renderCalls++;

		if (!_surface.getPixels())
			_surface.create(_spec.width, _spec.height, _format);

		// The pattern is the index of the frame on screen at the current time
		uint frame = 0;
		QuickTime::TimeValue now = getCurrentTime();
		for (uint i = 0; i < _spec.frameTimes.size(); i++) {
			if (_spec.frameTimes[i] <= now)
				frame = i;
		}
		_surface.setPixel(0, 0, frame);
		_surface.setPixel(_spec.width - 1, _spec.height - 1, frame);

		// The palette of a generation is a ramp that starts at the generation
		byte palette[256 * 3];
		for (uint i = 0; i < sizeof(palette); i++)
			palette[i] = (byte)(frame / _spec.paletteEvery * 10 + i);
		_paletteChanged = memcmp(palette, _palette, sizeof(palette)) != 0;
		memcpy(_palette, palette, sizeof(palette));

		return &_surface;
	}
	bool paletteChanged() const override { return _paletteChanged; }
	const byte *palette() const override { return _palette; }

	// controller
	void setControllerVisible(bool visible) override { _controller = visible; }
	bool controllerVisible() const override { return _controller; }
	Common::Rect controllerRect() const override { return Common::Rect(); }
	bool handleEvent(const Common::Event &event) override { return false; }

	struct Search {
		uint32 flags;
		QuickTime::TimeValue from;
		Search(uint32 f, QuickTime::TimeValue t) : flags(f), from(t) {}
	};

	QuickTimeDecoderTestSpec _spec;
	mutable Common::Array<Search> searches;
	Common::Array<QuickTime::TimeValue> timesSet;
	Common::Array<QuickTime::Fixed> ratesSet;
	int rateCalls;
	int renderCalls;
	QuickTimeDecoderTestSound *sound;

private:
	// The time of a movie that runs is the time at the reading of the clock of the call
	void moveClock() const {
		uint32 now = g_system->getMillis();
		if (_rate != 0 && _spec.followsSound && sound)
			_time = CLIP<QuickTime::TimeValue>((int64)sound->framesRead * _spec.scale / sound->getRate(), 0, _spec.duration);
		else if (_rate != 0)
			_time = CLIP<QuickTime::TimeValue>(_time + (int64)(now - _clock) * _rate / 0x10000 * _spec.scale / 1000, 0, _spec.duration);
		_clock = now;
	}

	QuickTimeDecoderTestTrack _musicTrack;
	Graphics::PixelFormat _format;
	bool _indexed;
	Graphics::Surface _surface;
	mutable QuickTime::TimeValue _time;
	QuickTime::Fixed _rate;
	mutable uint32 _clock;
	bool _active;
	byte _palette[256 * 3];
	bool _paletteChanged;
	bool _controller;
};

class QuickTimeDecoderTestRuntime : public QuickTime::Runtime {
public:
	QuickTimeDecoderTestRuntime(const QuickTime::Options &options) : Runtime(QuickTime::kVersion2_12, options), _components(_version),
			lastMovie(0), opened(0),
			closed(0), moviesDeleted(0), soundsDeleted(0), streamsDeletedAtClose(-1), soundsDeletedAtClose(-1), lastStream(0),
			lastDispose(DisposeAfterUse::YES), streamsDeleted(0), tasks(0) {}
	~QuickTimeDecoderTestRuntime() override { delete lastMovie; }

	QuickTime::ComponentManager &components() override { return _components; }

	QuickTime::Movie *openMovie(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose) override {
		opened++;
		lastStream = stream;
		lastDispose = dispose;

		if (spec.refuseOpen)
			return 0;

		lastMovie = new QuickTimeDecoderTestMovie(spec, _options.display, &soundsDeleted);
		return lastMovie;
	}

	void closeMovie(QuickTime::Movie *movie) override {
		closed++;
		streamsDeletedAtClose = streamsDeleted;
		soundsDeletedAtClose = soundsDeleted;
		TS_ASSERT(movie == lastMovie);
		delete lastMovie;
		lastMovie = 0;
		moviesDeleted++;
	}

	void task() override { tasks++; }

	QuickTimeDecoderTestSpec spec;
	QuickTimeDecoderTestMovie *lastMovie;
	int opened;
	int closed;
	int moviesDeleted;
	int soundsDeleted;
	int streamsDeletedAtClose;
	int soundsDeletedAtClose;
	Common::SeekableReadStream *lastStream;
	DisposeAfterUse::Flag lastDispose;
	int streamsDeleted;
	int tasks;

private:
	QuickTimeLegacy::ComponentManager _components;
};

/**
 * Installs the system for the length of a test; objects made after it are gone
 * before it.
 */
class QuickTimeDecoderTestWorld {
public:
	QuickTimeDecoderTestWorld() : os(new QuickTimeDecoderTestSystem()) {
		g_system = os;
		os->setUpMixer();
	}
	~QuickTimeDecoderTestWorld() {
		g_system->destroy();
		g_system = nullptr;
	}

	QuickTimeDecoderTestSystem *os;
};

/**
 * A runtime with the decoder that uses it; the movie is the one described by
 * the spec of the runtime.
 */
class QuickTimeDecoderTestScenario {
public:
	explicit QuickTimeDecoderTestScenario(const QuickTime::Options &options) : runtime(options), decoder(&runtime) {}

	static QuickTime::Options truecolor() {
		QuickTime::Options options;
		options.display = QuickTime::DisplayModel::truecolor32();
		return options;
	}

	static QuickTime::Options indexed() {
		QuickTime::Options options;
		byte palette[256 * 3];
		memset(palette, 0, sizeof(palette));
		options.display = QuickTime::DisplayModel::indexed8(palette);
		return options;
	}

	bool load() { return decoder.loadStream(new QuickTimeDecoderTestStream(&runtime.streamsDeleted)); }

	/**
	 * The index of the frame in a decoded surface: the pattern of the movie, -1
	 * when there is no surface.
	 */
	static int indexOf(const Graphics::Surface *surface) { return surface ? (int)surface->getPixel(0, 0) : -1; }

	int decodeIndex() { return indexOf(decoder.decodeNextFrame()); }

	QuickTimeDecoderTestRuntime runtime;
	QuickTime::Decoder decoder;
};

class QuickTimeDecoderFramesTestSuite : public CxxTest::TestSuite {
public:
	void test_load_reports_what_the_movie_says() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());

		TS_ASSERT(scenario.decoder.isVideoLoaded());
		TS_ASSERT(scenario.decoder.movie() == scenario.runtime.lastMovie);
		TS_ASSERT_EQUALS(scenario.decoder.getFrameCount(), 10u);
		TS_ASSERT_EQUALS(scenario.decoder.getWidth(), 32);
		TS_ASSERT_EQUALS(scenario.decoder.getHeight(), 16);
		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), -1);
		TS_ASSERT_EQUALS(scenario.decoder.getDuration().msecs(), (int)scenario.runtime.spec.durationMilliseconds());
		TS_ASSERT(scenario.decoder.getPixelFormat() == scenario.runtime.options().display.format);
		TS_ASSERT(scenario.decoder.isSeekable());
		TS_ASSERT(scenario.decoder.isRewindable());
		TS_ASSERT(!scenario.decoder.isPlaying());
		TS_ASSERT(!scenario.decoder.endOfVideo());

		// The decoder opened the movie from the stream it keeps itself
		TS_ASSERT_EQUALS(scenario.runtime.opened, 1);
		TS_ASSERT(scenario.runtime.lastDispose == DisposeAfterUse::NO);
	}

	void test_frames_come_from_the_times_of_the_movie() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		// One search per frame and one that finds the end; only the first one may start on the edge
		TS_ASSERT_EQUALS(movie->searches.size(), 11u);
		for (uint i = 0; i < movie->searches.size(); i++) {
			TS_ASSERT(movie->searches[i].flags & QuickTime::kNextTimeMediaSample);
			TS_ASSERT_EQUALS((movie->searches[i].flags & QuickTime::kNextTimeEdgeOK) != 0, i == 0);
			TS_ASSERT_EQUALS(movie->searches[i].from, i == 0 ? 0 : scenario.runtime.spec.frameTimes[i - 1]);
		}

		for (int frame = 0; frame < 10; frame++)
			TS_ASSERT_EQUALS(scenario.decodeIndex(), frame);

		// Every frame was rendered at the time of its sample, and the movie was never started
		TS_ASSERT_EQUALS(movie->timesSet.size(), 10u);
		for (uint i = 0; i < movie->timesSet.size() && i < 10; i++)
			TS_ASSERT_EQUALS(movie->timesSet[i], scenario.runtime.spec.frameTimes[i]);
		TS_ASSERT_EQUALS(movie->renderCalls, 10);
		TS_ASSERT_EQUALS(movie->rateCalls, 0);

		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), 9);
		TS_ASSERT(scenario.decoder.endOfVideo());
		TS_ASSERT(!scenario.decoder.decodeNextFrame());
		TS_ASSERT_EQUALS(movie->renderCalls, 10);
	}

	void test_the_frame_is_the_surface_of_the_movie() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());

		const Graphics::Surface *frame = scenario.decoder.decodeNextFrame();
		TS_ASSERT(frame);
		if (!frame)
			return;
		TS_ASSERT_EQUALS(frame->w, 32);
		TS_ASSERT_EQUALS(frame->h, 16);
		TS_ASSERT_EQUALS(frame->getPixel(31, 15), 0u);
		frame = scenario.decoder.decodeNextFrame();
		TS_ASSERT_EQUALS(frame->getPixel(31, 15), 1u);
	}

	void test_time_to_next_frame_is_the_distance_to_its_time() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		const QuickTimeDecoderTestSpec &spec = scenario.runtime.spec;

		// The first frame is due at once; the clock of a decoder that does not play stays where it
		// is
		TS_ASSERT(scenario.decoder.needsUpdate());
		TS_ASSERT_EQUALS(scenario.decoder.getTimeToNextFrame(), 0u);

		for (uint frame = 0; frame + 1 < 10; frame++) {
			TS_ASSERT_EQUALS(scenario.decodeIndex(), (int)frame);
			TS_ASSERT_EQUALS(scenario.decoder.getTimeToNextFrame(), spec.frameMilliseconds(frame + 1));
			TS_ASSERT(!scenario.decoder.needsUpdate());
		}
	}

	void test_playback_follows_the_clock_of_the_system() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		const QuickTimeDecoderTestSpec &spec = scenario.runtime.spec;

		scenario.decoder.start();
		TS_ASSERT(scenario.decoder.isPlaying());

		Common::Array<int> shown;
		Common::Array<uint32> shownAt;
		for (uint32 millis = 0; millis <= 700; millis++) {
			if (scenario.decoder.needsUpdate()) {
				shown.push_back(scenario.decodeIndex());
				shownAt.push_back(millis);
			}
			world.os->delayMillis(1);
		}

		TS_ASSERT_EQUALS(shown.size(), 10u);
		for (uint i = 0; i < shown.size() && i < 10; i++) {
			TS_ASSERT_EQUALS(shown[i], (int)i);
			TS_ASSERT_EQUALS(shownAt[i], spec.frameMilliseconds(i));
		}
		TS_ASSERT(scenario.decoder.endOfVideo());
		TS_ASSERT(scenario.decoder.isPlaying()); // a video keeps playing after its end until it is stopped
		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->rateCalls, 0);

		scenario.decoder.stop();
		TS_ASSERT(!scenario.decoder.isPlaying());
	}

	void test_rate_changes_the_pace() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		const QuickTimeDecoderTestSpec &spec = scenario.runtime.spec;

		scenario.decoder.setRate(Common::Rational(2));
		Common::Array<uint32> shownAt;
		for (uint32 millis = 0; millis <= 400; millis++) {
			if (scenario.decoder.needsUpdate()) {
				scenario.decodeIndex();
				shownAt.push_back(millis);
			}
			world.os->delayMillis(1);
		}

		// Twice as fast: every frame is due when half of its time has passed
		TS_ASSERT_EQUALS(shownAt.size(), 10u);
		for (uint i = 0; i < shownAt.size() && i < 10; i++)
			TS_ASSERT_EQUALS(shownAt[i], (spec.frameMilliseconds(i) + 1) / 2);
	}

	void test_seek_forth_and_back() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		// 300 ms is 180 units of the movie: the frame on screen then started at 175
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(300, 1000)));
		TS_ASSERT(scenario.decoder.needsUpdate());
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 180);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 5);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 175);
		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), 5);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 6);

		// Back to the start, and to the exact time of a frame
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(0, 1000)));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(0, 300, 600)));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 6);

		// Beyond the end the last frame is on screen
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(60000, 1000)));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 400);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 9);
		TS_ASSERT(scenario.decoder.endOfVideo());

		// and from the end back to the middle the video plays on
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(0, 100, 600)));
		TS_ASSERT(!scenario.decoder.endOfVideo());
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 2);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 3);
	}

	void test_seek_to_a_frame() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());

		TS_ASSERT(scenario.decoder.seekToFrame(7));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 7);
		TS_ASSERT(scenario.decoder.seekToFrame(0));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
		TS_ASSERT(!scenario.decoder.seekToFrame(10));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 1);
	}

	void test_seek_while_playing() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		const QuickTimeDecoderTestSpec &spec = scenario.runtime.spec;

		scenario.decoder.start();
		world.os->delayMillis(200);
		while (scenario.decoder.needsUpdate())
			scenario.decodeIndex();
		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), 2);

		// 500 ms is the time of frame 6; the clock goes on from there
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(500, 1000)));
		TS_ASSERT_EQUALS(scenario.decoder.getTime(), 500u);
		TS_ASSERT(scenario.decoder.isPlaying());
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 6);
		TS_ASSERT(!scenario.decoder.needsUpdate());

		world.os->delayMillis(spec.frameMilliseconds(7) - 500);
		TS_ASSERT(scenario.decoder.needsUpdate());
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 7);
	}

	void test_rewind() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		for (int frame = 0; frame < 4; frame++)
			scenario.decodeIndex();
		TS_ASSERT(scenario.decoder.rewind());
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), -1);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 1);

		// Also from the end, and while the video plays
		scenario.decoder.seek(Audio::Timestamp(60000, 1000));
		scenario.decodeIndex();
		TS_ASSERT(scenario.decoder.endOfVideo());
		scenario.decoder.start();
		world.os->delayMillis(1000);
		TS_ASSERT(scenario.decoder.rewind());
		TS_ASSERT(!scenario.decoder.endOfVideo());
		TS_ASSERT_EQUALS(scenario.decoder.getTime(), 0u);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
		TS_ASSERT(scenario.decoder.isPlaying());
	}

	void test_reverse_playback_follows_the_clock() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		const QuickTimeDecoderTestSpec &spec = scenario.runtime.spec;

		TS_ASSERT(scenario.decoder.seek(scenario.decoder.getDuration()));
		scenario.decoder.setRate(Common::Rational(-1));
		TS_ASSERT_EQUALS(scenario.decoder.getRate(), Common::Rational(-1));

		Common::Array<int> shown;
		Common::Array<uint32> shownAt;
		for (uint32 millis = 0; millis <= 700; millis++) {
			if (scenario.decoder.needsUpdate()) {
				shown.push_back(scenario.decodeIndex());
				shownAt.push_back(millis);
			}
			world.os->delayMillis(1);
		}

		TS_ASSERT_EQUALS(shown.size(), 10u);
		for (uint i = 0; i < shown.size() && i < 10; i++) {
			int frame = 9 - (int)i;
			TS_ASSERT_EQUALS(shown[i], frame);

			// A frame goes when the time drops below the start of the one that follows it
			uint32 end = frame == 9 ? spec.durationMilliseconds() : spec.frameMilliseconds(frame + 1);
			TS_ASSERT_EQUALS(shownAt[i], spec.durationMilliseconds() - end);
		}
		TS_ASSERT(scenario.decoder.endOfVideo());
		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->rateCalls, 0);
	}

	void test_direction_change_goes_on_from_the_frame_on_screen() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());

		scenario.decoder.seek(scenario.decoder.getDuration());
		scenario.decoder.setRate(Common::Rational(-1));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 9);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 8);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 7);

		scenario.decoder.setRate(Common::Rational(1));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 8);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 9);
		TS_ASSERT(scenario.decoder.endOfVideo());
	}

	void test_end_time_ends_the_video_earlier() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		const QuickTimeDecoderTestSpec &spec = scenario.runtime.spec;

		scenario.decoder.start();
		scenario.decoder.setEndFrame(4);
		int last = -1;
		for (uint32 millis = 0; millis <= 700; millis++) {
			if (scenario.decoder.needsUpdate())
				last = scenario.decodeIndex();
			world.os->delayMillis(1);
		}
		TS_ASSERT_EQUALS(last, 4);
		TS_ASSERT(scenario.decoder.endOfVideo());
		TS_ASSERT_EQUALS(scenario.decoder.getEndTime().msecs(), (int)spec.frameMilliseconds(5));
	}

	void test_palette_comes_with_the_frames_that_change_it() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::indexed());
		TS_ASSERT(scenario.load());
		TS_ASSERT_EQUALS(scenario.decoder.getPixelFormat().bytesPerPixel, 1);

		// The movie changes its palette every third frame, and the first one counts
		for (int frame = 0; frame < 10; frame++) {
			TS_ASSERT_EQUALS(scenario.decodeIndex(), frame);
			TS_ASSERT_EQUALS(scenario.decoder.hasDirtyPalette(), frame % 3 == 0);

			if (scenario.decoder.hasDirtyPalette()) {
				const byte *palette = scenario.decoder.getPalette();
				TS_ASSERT(palette);
				TS_ASSERT_EQUALS(palette[0], frame / 3 * 10);
				TS_ASSERT_EQUALS(palette[255 * 3 + 2], (byte)(frame / 3 * 10 + 255 * 3 + 2));
				TS_ASSERT(!scenario.decoder.hasDirtyPalette());
			}
		}
	}

	void test_palette_comes_again_after_a_seek() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::indexed());
		TS_ASSERT(scenario.load());

		for (int frame = 0; frame < 5; frame++)
			scenario.decodeIndex();
		scenario.decoder.getPalette();
		TS_ASSERT(!scenario.decoder.hasDirtyPalette());

		// Frame 5 has the palette of frame 4, but the movie jumped: the host gets it again
		scenario.decoder.seekToFrame(5);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 5);
		TS_ASSERT(scenario.decoder.hasDirtyPalette());
		TS_ASSERT_EQUALS(scenario.decoder.getPalette()[0], 10);
	}

	void test_palette_is_never_asked_of_a_truecolor_display() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());

		for (int frame = 0; frame < 10; frame++) {
			scenario.decodeIndex();
			TS_ASSERT(!scenario.decoder.hasDirtyPalette());
		}
	}

	void test_pixel_format_follows_the_display_model() {
		QuickTimeDecoderTestWorld world;
		QuickTime::Options options = QuickTimeDecoderTestScenario::truecolor();
		options.display.depth = 16;
		options.display.format = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		QuickTimeDecoderTestScenario scenario(options);
		TS_ASSERT(scenario.load());
		TS_ASSERT(scenario.decoder.getPixelFormat() == Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 1);
		scenario.decoder.close();

		// The depths below 8 bits are indexed too
		options.display.depth = 4;
		QuickTimeDecoderTestScenario small(options);
		TS_ASSERT(small.load());
		TS_ASSERT_EQUALS(small.decoder.getPixelFormat().bytesPerPixel, 1);
	}

	void test_frame_search_stops_at_a_movie_that_goes_backwards_or_never_ends() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());

		// A frame that does not come after the previous one ends the search
		scenario.runtime.spec.frameTimes.clear();
		scenario.runtime.spec.frameTimes.push_back(10);
		scenario.runtime.spec.frameTimes.push_back(5);
		TS_ASSERT(scenario.load());
		TS_ASSERT_EQUALS(scenario.decoder.getFrameCount(), 1u);
		scenario.decoder.close();

		scenario.runtime.spec.runaway = true;
		TS_ASSERT(scenario.load());
		TS_ASSERT(scenario.decoder.getFrameCount() > 1000000u);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
	}
};

class QuickTimeDecoderSoundTestSuite : public CxxTest::TestSuite {
public:
	static int peak(const Common::Array<int16> &output, uint channel) {
		int result = 0;
		for (uint i = channel; i < output.size(); i += 2)
			result = MAX<int>(result, ABS<int>(output[i]));
		return result;
	}

	void test_sound_of_the_movie_plays_with_the_video() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		TS_ASSERT(scenario.load());
		TS_ASSERT_EQUALS(scenario.decoder.getAudioTrackCount(), 1u);
		QuickTimeDecoderTestSound *sound = scenario.runtime.lastMovie->sound;
		Audio::Mixer *mixer = g_system->getMixer();

		TS_ASSERT(!mixer->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
		scenario.decoder.start();
		TS_ASSERT(mixer->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));

		Common::Array<int16> output;
		world.os->playFrames(100, output);
		TS_ASSERT(sound->framesRead >= 100);
		TS_ASSERT(peak(output, 0) > 0);
		TS_ASSERT_EQUALS(peak(output, 0), peak(output, 1));

		scenario.decoder.stop();
		TS_ASSERT(!mixer->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
		int framesRead = sound->framesRead;
		world.os->playFrames(100, output);
		TS_ASSERT_EQUALS(sound->framesRead, framesRead);

		// The video is still the movie's: the picture never needed the sound
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);

		// The movie ran from the moment that the sound was handed to the mixer to the moment that
		// it was taken away
		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->rateCalls, 2);
	}

	void test_volume_and_balance_reach_the_channel() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		TS_ASSERT(scenario.load());

		scenario.decoder.start();
		Common::Array<int16> output;
		world.os->playFrames(200, output);
		int full = peak(output, 0);
		TS_ASSERT(full > 0);

		scenario.decoder.setVolume(127);
		TS_ASSERT_EQUALS(scenario.decoder.getVolume(), 127);
		world.os->playFrames(200, output);
		TS_ASSERT_DELTA(peak(output, 0), full / 2, full / 20);

		scenario.decoder.setVolume(0);
		world.os->playFrames(200, output);
		TS_ASSERT_EQUALS(peak(output, 0), 0);

		scenario.decoder.setVolume(255);
		scenario.decoder.setBalance(-127);
		TS_ASSERT_EQUALS(scenario.decoder.getBalance(), -127);
		world.os->playFrames(200, output);
		TS_ASSERT(peak(output, 0) > full / 2);
		TS_ASSERT(peak(output, 1) < full / 8);

		scenario.decoder.setBalance(127);
		world.os->playFrames(200, output);
		TS_ASSERT(peak(output, 0) < full / 8);
		TS_ASSERT(peak(output, 1) > full / 2);
	}

	void test_volume_set_before_loading_is_the_volume_of_the_track() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		TS_ASSERT(scenario.load());
		scenario.decoder.setVolume(64);
		scenario.decoder.start();

		Common::Array<int16> output;
		world.os->playFrames(200, output);
		int quarter = peak(output, 0);

		scenario.decoder.setVolume(255);
		world.os->playFrames(200, output);
		TS_ASSERT_DELTA(peak(output, 0), quarter * 4, quarter / 2);
	}

	void test_sound_type_is_the_one_of_the_decoder() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.decoder.setSoundType(Audio::Mixer::kSFXSoundType);
		TS_ASSERT(scenario.load());
		scenario.decoder.start();

		TS_ASSERT(g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kSFXSoundType));
		TS_ASSERT(!g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
	}

	void test_the_stream_belongs_to_the_movie() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		TS_ASSERT(scenario.load());
		scenario.decoder.start();

		// The mixer plays the stream without deleting it, and the decoder closes the movie that
		// owns it
		Common::Array<int16> output;
		world.os->playFrames(100, output);
		scenario.decoder.close();
		TS_ASSERT(!g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
		TS_ASSERT_EQUALS(scenario.runtime.soundsDeletedAtClose, 0);
		TS_ASSERT_EQUALS(scenario.runtime.soundsDeleted, 1);

		// What the mixer pulls after the close is silence, not a freed stream
		world.os->playFrames(100, output);
		TS_ASSERT_EQUALS(peak(output, 0), 0);
	}

	void test_picture_follows_the_clock_of_the_sound() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		scenario.runtime.spec.followsSound = true;
		TS_ASSERT(scenario.load());
		const QuickTimeDecoderTestSpec &spec = scenario.runtime.spec;

		// The system clock stands still: only what the mixer has played moves the video on, the
		// movie that started with the sound as well as the decoder
		scenario.decoder.start();
		Common::Array<int16> output;
		world.os->playFrames(11025, output);
		world.os->playFrames(1, output); // the mixer counts what it played before the call that is running

		uint32 time = scenario.decoder.getTime();
		TS_ASSERT(time > 400 && time < 600);

		int due = -1;
		for (uint frame = 0; frame < 10; frame++) {
			if (spec.frameMilliseconds(frame) <= time)
				due = frame;
		}
		while (scenario.decoder.needsUpdate())
			scenario.decodeIndex();
		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), due);
	}

	void test_pause_holds_back_the_sound() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestSound *sound = scenario.runtime.lastMovie->sound;
		scenario.decoder.start();

		Common::Array<int16> output;
		world.os->playFrames(100, output);
		int framesRead = sound->framesRead;
		scenario.decoder.pauseVideo(true);
		TS_ASSERT(scenario.decoder.isPaused());
		world.os->playFrames(100, output);
		TS_ASSERT_EQUALS(sound->framesRead, framesRead);
		TS_ASSERT_EQUALS(peak(output, 0), 0);

		scenario.decoder.pauseVideo(false);
		world.os->playFrames(100, output);
		TS_ASSERT(peak(output, 0) > 0);
	}

	void test_seek_moves_the_movie_before_the_sound_restarts() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;
		scenario.decoder.start();

		// The movie was set to the start with the sound, and now to the place of the seek
		TS_ASSERT_EQUALS(movie->timesSet.size(), 1u);
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(300, 1000)));
		TS_ASSERT_EQUALS(movie->timesSet.size(), 2u);
		TS_ASSERT_EQUALS(movie->timesSet[1], 180);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 180);
		TS_ASSERT(g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 5);
	}

	void test_movie_with_sound_only() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.frameTimes.clear();
		scenario.runtime.spec.sound = true;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		TS_ASSERT(scenario.decoder.isVideoLoaded());
		TS_ASSERT_EQUALS(scenario.decoder.getFrameCount(), 0u);
		TS_ASSERT_EQUALS(scenario.decoder.getWidth(), 0);
		TS_ASSERT(!scenario.decoder.decodeNextFrame());
		TS_ASSERT_EQUALS(scenario.decoder.getDuration().msecs(), (int)scenario.runtime.spec.durationMilliseconds());

		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(500, 1000)));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);
		TS_ASSERT(scenario.decoder.rewind());
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);

		// The sound is the whole video: it is over when the mixer has played it
		scenario.decoder.start();
		TS_ASSERT(!scenario.decoder.endOfVideo());
		Common::Array<int16> output;
		world.os->playFrames(30000, output);
		TS_ASSERT(scenario.decoder.endOfVideo());
	}

	void test_a_movie_with_sound_runs_while_the_decoder_plays() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		// Nothing runs until the decoder plays; the movie starts when the sound is handed to the
		// mixer, not when the host asks for a frame
		TS_ASSERT_EQUALS(movie->rateCalls, 0);
		scenario.decoder.start();
		TS_ASSERT_EQUALS(movie->rateCalls, 1);
		TS_ASSERT_EQUALS(movie->timesSet.size(), 1u);
		TS_ASSERT(movie->isActive());
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
		TS_ASSERT_EQUALS(movie->rateCalls, 1);
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT(movie->isActive());
		TS_ASSERT(scenario.runtime.tasks > 0);
		TS_ASSERT_EQUALS(movie->timesSet.size(), 1u);
		TS_ASSERT_EQUALS(movie->timesSet[0], 0);

		// The frame is the one that the movie shows at its time: 100 ms are 60 units, the frame at
		// 25 was missed
		world.os->delayMillis(100);
		TS_ASSERT(scenario.decoder.needsUpdate());
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 2);
		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), 2);
		TS_ASSERT_EQUALS(movie->timesSet.size(), 1u);
		TS_ASSERT_EQUALS(movie->rateCalls, 1);

		scenario.decoder.stop();
		TS_ASSERT_EQUALS(movie->rate(), 0);
		TS_ASSERT(!movie->isActive());
		TS_ASSERT_EQUALS(movie->rateCalls, 2);
	}

	void test_the_movie_goes_on_from_where_the_decoder_stopped() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		scenario.decoder.start();
		scenario.decodeIndex();
		world.os->delayMillis(500);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 6);
		scenario.decoder.stop();

		// The time that passes while it is stopped does not count
		world.os->delayMillis(5000);
		scenario.decoder.start();
		scenario.decodeIndex();
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);
		TS_ASSERT_EQUALS(movie->timesSet.size(), 1u);

		// A pause is the same
		scenario.decoder.pauseVideo(true);
		TS_ASSERT_EQUALS(movie->rate(), 0);
		world.os->delayMillis(1000);
		scenario.decoder.pauseVideo(false);
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);
		TS_ASSERT_EQUALS(movie->timesSet.size(), 1u);

		// and a seek while it is stopped says where it goes on
		scenario.decoder.stop();
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(100, 1000)));
		scenario.decoder.start();
		scenario.decodeIndex();
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 60);
	}

	void test_rate_of_the_decoder_is_the_rate_of_the_movie() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		scenario.decoder.start();
		scenario.decodeIndex();
		scenario.decoder.setRate(Common::Rational(2));
		scenario.decodeIndex();
		TS_ASSERT_EQUALS(movie->rate(), 0x20000);
		TS_ASSERT_EQUALS(movie->timesSet.size(), 1u);

		scenario.decoder.setRate(Common::Rational(1, 2));
		scenario.decodeIndex();
		TS_ASSERT_EQUALS(movie->rate(), 0x8000);
	}

	void test_seek_moves_a_movie_that_runs() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		scenario.runtime.spec.soundFrames = 100000;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		scenario.decoder.start();
		scenario.decodeIndex();
		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(500, 1000)));

		// It keeps running from the new time, and the frame there is the next one
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT_EQUALS(movie->rateCalls, 1);
		TS_ASSERT_EQUALS(movie->timesSet.size(), 2u);
		TS_ASSERT_EQUALS(movie->timesSet[1], 300);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 6);
	}

	void test_movie_with_sound_only_runs_too() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.frameTimes.clear();
		scenario.runtime.spec.sound = true;
		TS_ASSERT(scenario.load());

		scenario.decoder.start();
		TS_ASSERT(!scenario.decoder.decodeNextFrame());
		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->rate(), 0x10000);
		TS_ASSERT(scenario.runtime.tasks > 0);
	}

	// The notes of the music go to the music device, so the decoder has no stream to give the mixer
	// and plays silence in its place to keep the movie running
	void test_movie_with_music_only_runs() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.frameTimes.clear();
		scenario.runtime.spec.width = 0;
		scenario.runtime.spec.height = 0;
		scenario.runtime.spec.music = true;
		TS_ASSERT(scenario.load());
		QuickTimeDecoderTestMovie *movie = scenario.runtime.lastMovie;

		TS_ASSERT(scenario.decoder.isVideoLoaded());
		TS_ASSERT_EQUALS(scenario.decoder.getWidth(), 0);
		TS_ASSERT_EQUALS(scenario.decoder.getFrameCount(), 0u);
		TS_ASSERT_EQUALS(scenario.decoder.getDuration().msecs(), (int)scenario.runtime.spec.durationMilliseconds());

		TS_ASSERT(scenario.decoder.seek(Audio::Timestamp(500, 1000)));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);
		TS_ASSERT(scenario.decoder.rewind());
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);

		TS_ASSERT_EQUALS(movie->rateCalls, 0);
		scenario.decoder.start();
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT(movie->isActive());
		TS_ASSERT(g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
		TS_ASSERT(!scenario.decoder.decodeNextFrame());
		TS_ASSERT(scenario.runtime.tasks > 0);

		// The stream is silent
		Common::Array<int16> output;
		world.os->playFrames(1000, output);
		for (uint i = 0; i < output.size(); i++)
			TS_ASSERT_EQUALS(output[i], 0);

		scenario.decoder.stop();
		TS_ASSERT_EQUALS(movie->rate(), 0);
		scenario.decoder.close();
		TS_ASSERT(!g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
		TS_ASSERT_EQUALS(scenario.runtime.closed, 1);
	}

	// A movie with neither picture, sound nor music has nothing to play
	void test_movie_with_a_track_that_makes_no_sound_is_refused() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.frameTimes.clear();
		scenario.runtime.spec.width = 0;
		scenario.runtime.spec.height = 0;

		TS_ASSERT(!scenario.load());
		TS_ASSERT(!scenario.decoder.isVideoLoaded());
	}

	void test_reverse_is_not_possible_with_sound() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.sound = true;
		TS_ASSERT(scenario.load());

		// VideoDecoder answers that a video with sound plays forward only, and the movie is not
		// asked to play backward: it plays
		scenario.decoder.setRate(Common::Rational(-1));
		TS_ASSERT_EQUALS(scenario.decoder.getRate(), Common::Rational(1));
		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->rateCalls, 1);
		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->rate(), 0x10000);
	}
};

class QuickTimeDecoderLifetimeTestSuite : public CxxTest::TestSuite {
public:
	void test_refused_movie() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.refuseOpen = true;

		TS_ASSERT(!scenario.load());
		TS_ASSERT(!scenario.decoder.isVideoLoaded());
		TS_ASSERT(!scenario.decoder.movie());
		TS_ASSERT_EQUALS(scenario.runtime.opened, 1);
		TS_ASSERT_EQUALS(scenario.runtime.closed, 0);
		TS_ASSERT_EQUALS(scenario.runtime.streamsDeleted, 1);
	}

	void test_stream_lives_until_the_movie_is_closed() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		TS_ASSERT_EQUALS(scenario.runtime.streamsDeleted, 0);

		scenario.decoder.close();
		TS_ASSERT_EQUALS(scenario.runtime.closed, 1);
		TS_ASSERT_EQUALS(scenario.runtime.streamsDeletedAtClose, 0);
		TS_ASSERT_EQUALS(scenario.runtime.streamsDeleted, 1);
		TS_ASSERT(!scenario.decoder.movie());

		scenario.decoder.close();
		TS_ASSERT_EQUALS(scenario.runtime.closed, 1);
		TS_ASSERT_EQUALS(scenario.runtime.streamsDeleted, 1);
	}

	void test_close_and_load_again() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		scenario.decoder.setVolume(10);
		scenario.decoder.start();
		for (int frame = 0; frame < 3; frame++)
			scenario.decodeIndex();

		scenario.decoder.close();
		TS_ASSERT(!scenario.decoder.isVideoLoaded());
		TS_ASSERT(!scenario.decoder.isPlaying());
		TS_ASSERT_EQUALS(scenario.decoder.getFrameCount(), 0u);
		TS_ASSERT_EQUALS(scenario.decoder.getVolume(), 255);
		TS_ASSERT(scenario.decoder.endOfVideo());
		TS_ASSERT(!scenario.decoder.decodeNextFrame());

		TS_ASSERT(scenario.load());
		TS_ASSERT_EQUALS(scenario.runtime.opened, 2);
		TS_ASSERT_EQUALS(scenario.runtime.closed, 1);
		TS_ASSERT_EQUALS(scenario.decoder.getFrameCount(), 10u);
		TS_ASSERT_EQUALS(scenario.decoder.getCurFrame(), -1);
		TS_ASSERT(!scenario.decoder.endOfVideo());
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->timesSet.size(), 1u);
	}

	void test_loading_again_closes_the_first_movie() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());
		TS_ASSERT(scenario.load());

		TS_ASSERT_EQUALS(scenario.runtime.opened, 2);
		TS_ASSERT_EQUALS(scenario.runtime.closed, 1);
		TS_ASSERT_EQUALS(scenario.runtime.streamsDeleted, 1);
		TS_ASSERT_EQUALS(scenario.decodeIndex(), 0);
	}

	void test_nothing_to_load_from() {
		QuickTimeDecoderTestWorld world;
		int deleted = 0;
		QuickTime::Decoder withoutRuntime(0);
		TS_ASSERT(!withoutRuntime.loadStream(new QuickTimeDecoderTestStream(&deleted)));
		TS_ASSERT_EQUALS(deleted, 1);
		TS_ASSERT(!withoutRuntime.isVideoLoaded());

		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(!scenario.decoder.loadStream(0));
		TS_ASSERT_EQUALS(scenario.runtime.opened, 0);
	}

	void test_destructor_releases_the_movie_and_the_sound() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestRuntime runtime(QuickTimeDecoderTestScenario::truecolor());
		runtime.spec.sound = true;

		{
			QuickTime::Decoder decoder(&runtime);
			TS_ASSERT(decoder.loadStream(new QuickTimeDecoderTestStream(&runtime.streamsDeleted)));
			decoder.start();
			TS_ASSERT(g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
		}

		TS_ASSERT_EQUALS(runtime.closed, 1);
		TS_ASSERT_EQUALS(runtime.soundsDeleted, 1);
		TS_ASSERT_EQUALS(runtime.streamsDeleted, 1);
		TS_ASSERT(!g_system->getMixer()->hasActiveChannelOfType(Audio::Mixer::kPlainSoundType));
	}

	void test_movie_with_nothing_to_play_is_refused() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.frameTimes.clear();

		TS_ASSERT(!scenario.load());
		TS_ASSERT(!scenario.decoder.isVideoLoaded());
		TS_ASSERT_EQUALS(scenario.runtime.closed, 1);
		TS_ASSERT_EQUALS(scenario.runtime.streamsDeleted, 1);
	}

	void test_frames_of_a_movie_without_a_box_are_not_a_picture() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.width = 0;
		TS_ASSERT(!scenario.load());

		scenario.runtime.spec.sound = true;
		TS_ASSERT(scenario.load());
		TS_ASSERT_EQUALS(scenario.decoder.getFrameCount(), 0u);
	}

	void test_a_movie_without_time_scale_is_not_played() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		scenario.runtime.spec.scale = 0;
		scenario.runtime.spec.sound = true;

		TS_ASSERT(!scenario.load());
		TS_ASSERT_EQUALS(scenario.runtime.closed, 1);
	}

	void test_the_movie_is_never_started() {
		QuickTimeDecoderTestWorld world;
		QuickTimeDecoderTestScenario scenario(QuickTimeDecoderTestScenario::truecolor());
		TS_ASSERT(scenario.load());

		scenario.decoder.start();
		scenario.decodeIndex();
		world.os->delayMillis(100);
		scenario.decoder.seek(Audio::Timestamp(250, 1000));
		scenario.decoder.setRate(Common::Rational(2));
		scenario.decoder.pauseVideo(true);
		scenario.decoder.pauseVideo(false);
		scenario.decoder.rewind();
		scenario.decoder.stop();

		TS_ASSERT_EQUALS(scenario.runtime.lastMovie->rateCalls, 0);
	}
};
