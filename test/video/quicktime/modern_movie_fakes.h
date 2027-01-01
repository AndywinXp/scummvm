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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_MOVIE_FAKES_H
#define TEST_VIDEO_QUICKTIME_MODERN_MOVIE_FAKES_H

// What the tests of the modern movie and runtime share: a clock that the test turns, media handlers
// that write down the calls a movie makes of them and answer what the test says, and a runtime with
// movies that are built from bytes. A movie whose tracks are of the media type 'fake' is played by
// these handlers only.

#include "common/array.h"
#include "common/endian.h"
#include "common/hashmap.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/str.h"

#include "test/video/quicktime/atoms_builder.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTimeModernMovieTest {

using QuickTimeTestAtoms::Bytes;
using QuickTimeTestAtoms::TrackSpec;
using QuickTimeTestAtoms::Writer;
using QuickTimeTestAtoms::atom;
using QuickTimeTestAtoms::join;
using QuickTimeTestAtoms::trak;
using QuickTimeTestAtoms::videoTrack;

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(1000) {}
	uint32 millis() override { return _now; }
	void advance(uint32 ms) { _now += ms; }
	void set(uint32 ms) { _now = ms; }

private:
	uint32 _now;
};

/** The calls that handlers received, in order, as `name.call(arguments)`. */
class CallLog {
public:
	void add(const Common::String &line) { _lines.push_back(line); }
	void clear() { _lines.clear(); }
	uint size() const { return _lines.size(); }
	const Common::String &line(uint index) const { return _lines[index]; }

	/** The lines joined with a comma and a space. */
	Common::String text() const {
		Common::String result;
		for (uint i = 0; i < _lines.size(); i++)
			result += (i ? ", " : "") + _lines[i];
		return result;
	}

	/** How many lines are exactly the given call. */
	uint count(const Common::String &line) const {
		uint total = 0;
		for (uint i = 0; i < _lines.size(); i++) {
			if (_lines[i] == line)
				total++;
		}
		return total;
	}

	/** How many lines start with the text. */
	uint countPrefix(const Common::String &prefix) const {
		uint total = 0;
		for (uint i = 0; i < _lines.size(); i++) {
			if (_lines[i].hasPrefix(prefix))
				total++;
		}
		return total;
	}

	/** The lines that start with the text, joined. */
	Common::String only(const Common::String &prefix) const {
		Common::String result;
		for (uint i = 0; i < _lines.size(); i++) {
			if (_lines[i].hasPrefix(prefix))
				result += (result.empty() ? "" : ", ") + _lines[i];
		}
		return result;
	}

private:
	Common::Array<Common::String> _lines;
};

/**
 * What a handler answers: one set for each track, found by the id of the track.
 */
struct TrackKnobs {
	bool opaque;
	bool usesComposite;
	QuickTime::TimeValue nextTask;
	QuickTime::ComponentResult initResult;
	uint32 taskResult;   // The MediaTaskResult bits that every task answers
	uint duePasses;      // The number of tasks that answer "due" before the ones that answer taskResult
	bool hasVisual;
	QuickTime::TimeValue frameStep;   // The media units between two samples that the handler finds interesting; 0 for none
	int32 statusResult;               // What the handler answers when the status of the movie is asked

	TrackKnobs() : opaque(true), usesComposite(false), nextTask(-1), initResult(QuickTime::kNoErr), taskResult(0), duePasses(0), hasVisual(true),
		frameStep(0), statusResult(0) {}
};

/** Something the test does while a handler is in its task. */
class TaskHook {
public:
	virtual ~TaskHook() {}
	virtual void onTask(uint32 trackId, uint32 flags) = 0;
};

/**
 * The handlers that were destroyed since the test began: an environment goes
 * with its rig, this does not.
 */
inline uint &destroyedHandlers() {
	static uint count = 0;
	return count;
}

struct Environment {
	CallLog log;
	Common::HashMap<uint32, TrackKnobs> knobs;
	TaskHook *hook;
	QuickTime::ComponentID clockOffer;
	uint nextTaskCalls;
	uint created;
	uint destroyed;

	Environment() : hook(nullptr), clockOffer(0), nextTaskCalls(0), created(0), destroyed(0) {}
};

class FakeHandler : public QuickTimeModern::MediaHandler {
public:
	explicit FakeHandler(Environment &env) : _env(env), _id(0), _host(nullptr) { env.created++; }
	~FakeHandler() override {
		if (_id)
			record("destroyed()");

		_env.destroyed++;
		destroyedHandlers()++;
	}

	QuickTime::OSType mediaType() const override { return MKTAG('f', 'a', 'k', 'e'); }

	QuickTime::ComponentResult initialize(QuickTimeModern::MediaHost &host, const QuickTimeModern::MediaInit &init) override {
		_host = &host;
		_id = host.trackInfo().id;
		record("init(%d/%d %d/%d/%d rate=%d volume=%d %dx%d at %d,%d)", init.movieTimeScale, init.mediaTimeScale, init.movieDuration, init.trackDuration,
			init.mediaDuration, init.effectiveRate, init.volume, init.width >> 16, init.height >> 16, init.displayMatrix.m[2][0] >> 16,
			init.displayMatrix.m[2][1] >> 16);
		return knobs().initResult;
	}

	QuickTime::ComponentResult setActive(bool active) override {
		record("setActive(%d)", active ? 1 : 0);
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override {
		record("setRate(%d)", rate);
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) override {
		record("preroll(%d, %d)", movieTime, rate);
		return QuickTime::kNoErr;
	}

	void timeJumped() override { record("timeJumped()"); }
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override { record("setActiveSegment(%d, %d)", start, end); }
	void setPlayHints(uint32 hints, uint32 mask) override { record("setPlayHints(%u, %u)", hints, mask); }
	void setVolume(int16 volume) override { record("setVolume(%d)", volume); }
	void setBalance(int16 balance) override { record("setBalance(%d)", balance); }
	void displayStateChanged(bool matrix, bool clip) override { record("display(%d, %d)", matrix ? 1 : 0, clip ? 1 : 0); }
	void graphicsModeChanged() override { record("graphicsMode()"); }
	void trackEdited() override { record("edited()"); }
	void trackReferencesChanged() override { record("references()"); }

	QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) override {
		record("task(%u, %d)", flags, movieTime);
		TrackKnobs &k = knobs();

		if (k.duePasses) {
			k.duePasses--;
			result = QuickTimeModern::kResultDue;
		} else {
			result = k.taskResult;
		}

		if (_env.hook)
			_env.hook->onTask(_id, flags);

		return QuickTime::kNoErr;
	}

	void getTrackOpaque(bool &opaque, bool &usesComposite) const override {
		opaque = knobsConst().opaque;
		usesComposite = knobsConst().usesComposite;
	}

	QuickTime::TimeValue nextTaskTime() const override {
		_env.nextTaskCalls++;
		return knobsConst().nextTask;
	}

	bool hasCharacteristic(QuickTime::OSType characteristic) const override {
		return characteristic == QuickTimeModern::kVisualCharacteristic && knobsConst().hasVisual;
	}

	QuickTime::ComponentID offeredClock() const override { return _env.clockOffer; }

	int32 status() const override { return knobsConst().statusResult; }

	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue *duration) const override {
		const QuickTime::TimeValue step = knobsConst().frameStep;
		if (!step)
			return -1;

		// The samples start at the multiples of the step; a sample that starts at the time counts
		// when the edge is allowed. Going backward the sample that the time is in is on show:
		// without the edge it is the start of the one before that is found
		const bool atEdge = mediaTime % step == 0;
		QuickTime::TimeValue next;
		if (rate >= 0)
			next = (mediaTime / step + 1) * step;
		else
			next = (mediaTime / step) * step - ((flags & QuickTime::kNextTimeEdgeOK) ? 0 : step);

		if ((flags & QuickTime::kNextTimeEdgeOK) && atEdge)
			next = mediaTime;

		return next >= 0 && next < (QuickTime::TimeValue)_host->trackInfo().media.duration ? next : -1;
	}

	// The samples are the stretches between the times that the handler finds interesting: all of
	// the media is one sample when there are none
	bool sampleAtMediaTime(QuickTime::TimeValue mediaTime, uint32 &sample, QuickTime::TimeValue *start, QuickTime::TimeValue *duration) const override {
		const QuickTime::TimeValue length = (QuickTime::TimeValue)_host->trackInfo().media.duration;
		if (mediaTime < 0 || mediaTime >= length)
			return false;

		const QuickTime::TimeValue step = knobsConst().frameStep ? knobsConst().frameStep : length;
		sample = (uint32)(mediaTime / step);
		if (start)
			*start = (QuickTime::TimeValue)sample * step;

		if (duration)
			*duration = step;

		return true;
	}

	QuickTimeModern::MediaHost &host() { return *_host; }
	uint32 id() const { return _id; }

private:
	TrackKnobs &knobs() { return _env.knobs[_id]; }
	const TrackKnobs &knobsConst() const { return _env.knobs[_id]; }

	void record(const char *format, ...) GCC_PRINTF(2, 3) {
		va_list args;
		va_start(args, format);
		_env.log.add(Common::String::format("t%u.", _id) + Common::String::vformat(format, args));
		va_end(args);
	}

	Environment &_env;
	uint32 _id;
	QuickTimeModern::MediaHost *_host;
};

class FakeComponent : public QuickTimeModern::MediaHandlerComponent {
public:
	explicit FakeComponent(Environment &env) : _env(env) {}
	QuickTimeModern::MediaHandler *createHandler() override { return new FakeHandler(_env); }

private:
	Environment &_env;
};

/**
 * A track that a fake handler plays: one sample that lasts as long as the
 * track, movie and media at 600 units a second.
 */
inline TrackSpec fakeTrack(uint32 id, uint32 duration, int layer = 0, uint32 width = 64, uint32 height = 48, const char *type = "fake") {
	TrackSpec t = videoTrack(1, duration);
	t.id = id;
	t.duration = duration;
	t.mediaType = type;
	t.layer = layer;
	t.volume = 0x100;
	t.width = width;
	t.height = height;
	return t;
}

typedef Common::Array<TrackSpec> Tracks;

/**
 * A runtime of one release with a manual clock, the fake handlers registered, and the movies that
 * it opened. The movies are built from track specifications at 600 units a second.
 */
class Rig {
public:
	explicit Rig(QuickTime::Version version = QuickTime::kVersion3_0, bool dropLateFrames = false, uint depth = 32, uint16 taskBudgetMs = 0,
			QuickTime::DataRefResolver *resolver = nullptr) : _runtime(nullptr) {
		_options.timeSource = &clock;
		_options.dataRefs = resolver;
		_options.dropLateFrames = dropLateFrames;
		_options.taskBudgetMs = taskBudgetMs;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, _options));

		QuickTime::ComponentInfo info;
		info.name = "Fake media handler";
		_runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'e')), info, new FakeComponent(env),
			QuickTime::kRegisterOwned);
	}

	~Rig() { delete _runtime; }

	QuickTimeModern::ModernRuntime &runtime() { return *_runtime; }

	/**
	 * The header of a movie at the time 0: no preview, poster, selection or
	 * current time.
	 */
	static Bytes header(uint32 duration, uint32 rate, uint32 volume) {
		Writer w;
		w.u32(0).u32(0xD0000000).u32(0xD0000001).u32(600).u32(duration).u32(rate).u16(volume).zeros(10);
		const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
		for (int i = 0; i < 9; i++)
			w.u32(matrix[i]);
		w.u32(0).u32(0).u32(0).u32(0).u32(0).u32(0).u32(100);
		return atom("mvhd", w.data());
	}

	/**
	 * The file of a movie: an 'mdat' and then a 'moov' with the header and the
	 * tracks.
	 */
	static Bytes file(const Tracks &tracks, uint32 duration, uint32 rate = 0x10000, uint32 volume = 0x100) {
		Bytes body = header(duration, rate, volume);
		for (uint i = 0; i < tracks.size(); i++)
			body = join(body, trak(tracks[i]));

		return join(atom("mdat", Writer().zeros(64).data()), atom("moov", body));
	}

	/** Open a movie of the tracks; 0 when the runtime refuses it. */
	QuickTimeModern::ModernMovie *open(const Tracks &tracks, uint32 duration, uint32 rate = 0x10000, uint32 volume = 0x100) {
		return openFile(file(tracks, duration, rate, volume));
	}

	QuickTimeModern::ModernMovie *openFile(const Bytes &bytes) {
		_files.push_back(Common::SharedPtr<Bytes>(new Bytes(bytes)));
		Common::SeekableReadStream *stream = new Common::MemoryReadStream(_files.back()->data(), _files.back()->size());
		return static_cast<QuickTimeModern::ModernMovie *>(_runtime->openMovie(stream, DisposeAfterUse::YES));
	}

	QuickTimeModern::ModernMovie *openOne(uint32 duration = 1200) {
		Tracks tracks;
		tracks.push_back(fakeTrack(1, duration));
		return open(tracks, duration);
	}

	ManualClock clock;
	Environment env;

private:
	QuickTime::Options _options;
	QuickTimeModern::ModernRuntime *_runtime;
	Common::Array<Common::SharedPtr<Bytes> > _files;
};

} // End of namespace QuickTimeModernMovieTest

#endif
