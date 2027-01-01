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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_MOVIE_FAKES_H
#define TEST_VIDEO_QUICKTIME_LEGACY_MOVIE_FAKES_H

// What the tests of the movie model and the scheduler share: a clock that the test turns, players
// that write down the calls a movie makes of them, and a movie built by hand around those players.

#include "common/array.h"
#include "common/endian.h"
#include "common/str.h"

#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeLegacyTest {

using QuickTimeLegacy::MediaPlayer;
using QuickTimeLegacy::PlayerKind;

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(1000) {}
	uint32 millis() override { return _now; }
	void advance(uint32 ms) { _now += ms; }
	void set(uint32 ms) { _now = ms; }

private:
	uint32 _now;
};

/**
 * The calls that players received, in order, as `name.call(arguments)`.
 */
class CallLog {
public:
	void add(const Common::String &line) { _lines.push_back(line); }
	void clear() { _lines.clear(); }
	uint size() const { return _lines.size(); }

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

private:
	Common::Array<Common::String> _lines;
};

class FakePlayer : public MediaPlayer {
public:
	FakePlayer(CallLog &log, PlayerKind kind, const char *name, bool enabled = true)
			: _log(log), _kind(kind), _name(name), _enabled(enabled), prerollResult(QuickTime::kNoErr), statusValue(QuickTime::kNoErr),
			dataSizeValue(0), hasBoundary(false), boundary(0), visual(false), atStartCalls(0) {}

	PlayerKind kind() const override { return _kind; }
	QuickTime::OSType mediaType() const override {
		switch (_kind) {
		case QuickTimeLegacy::kPlayerVideo:
			return MKTAG('v', 'i', 'd', 'e');
		case QuickTimeLegacy::kPlayerText:
			return MKTAG('t', 'e', 'x', 't');
		case QuickTimeLegacy::kPlayerMpeg:
			return MKTAG('M', 'P', 'E', 'G');
		case QuickTimeLegacy::kPlayerMusic:
			return MKTAG('m', 'u', 's', 'i');
		case QuickTimeLegacy::kPlayerSprite:
			return MKTAG('s', 'p', 'r', 't');
		default:
			return MKTAG('s', 'o', 'u', 'n');
		}
	}

	bool enabled() const override { return _enabled; }
	void setEnabled(bool enabled) override {
		_enabled = enabled;
		record("setEnabled(%d)", enabled ? 1 : 0);
	}
	void setActive(bool active) override { record("setActive(%d)", active ? 1 : 0); }
	void restart(QuickTime::TimeValue time) override { record("restart(%d)", time); }
	void setRate(QuickTime::Fixed rate) override { record("setRate(%d)", rate); }
	QuickTime::ComponentResult preroll(QuickTime::TimeValue time, QuickTime::Fixed rate) override {
		record("preroll(%d, %d)", time, rate);
		return prerollResult;
	}
	void update() override { record("update()"); }
	void flush() override { record("flush()"); }
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override { record("setActiveSegment(%d, %d)", start, end); }
	void setPlayHints(uint32 flags, uint32 mask) override { record("setPlayHints(%u, %u)", flags, mask); }
	void setVolume(int16 volume) override { record("setVolume(%d)", volume); }
	void invalidate() override { record("invalidate()"); }
	void movieTimeAtStart() override { atStartCalls++; }
	int32 status() const override { return statusValue; }
	int32 dataSize(QuickTime::TimeValue start, QuickTime::TimeValue end) const override { return dataSizeValue; }
	bool nextBoundary(QuickTime::TimeValue &time, bool forward) const override {
		time = boundary;
		return hasBoundary;
	}
	bool isVisual() const override { return visual; }
	Common::Rect box() const override { return _box; }
	void setBox(const Common::Rect &box) override {
		_box = box;
		record("setBox(%d, %d, %d, %d)", box.left, box.top, box.right, box.bottom);
	}

	int32 prerollResult;
	int32 statusValue;
	int32 dataSizeValue;
	bool hasBoundary;
	QuickTime::TimeValue boundary;
	bool visual;
	int atStartCalls;

private:
	void record(const char *format, ...) GCC_PRINTF(2, 3) {
		va_list args;
		va_start(args, format);
		_log.add(_name + "." + Common::String::vformat(format, args));
		va_end(args);
	}

	CallLog &_log;
	PlayerKind _kind;
	Common::String _name;
	bool _enabled;
	Common::Rect _box;
};

/**
 * A runtime of one release with a manual clock and a movie that is built by hand: 600 units a
 * second, 4 seconds long, the preferred rate 1.0, volume 1.0 and the identity matrix. Tracks are
 * added with the players of the test and assembled as openMovie does.
 */
class Rig {
public:
	explicit Rig(QuickTime::Version version, bool dropLateFrames = false, uint displayDepth = 32) : _movie(nullptr), _nextId(1) {
		_options.timeSource = &clock;
		_options.dropLateFrames = dropLateFrames;
		_options.display = QuickTime::DisplayModel::forDepth(displayDepth);
		_runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(version, _options));

		_info.reset(new QuickTime::MovieInfo());
		_info->timeScale = 600;
		_info->duration = 2400;
		_info->preferredRate = 0x10000;
		_info->preferredVolume = 0x100;
		memset(&_info->matrix, 0, sizeof(_info->matrix));
		_info->matrix.m[0][0] = 0x10000;
		_info->matrix.m[1][1] = 0x10000;
		_info->matrix.m[2][2] = 0x40000000;

		_movie = new QuickTimeLegacy::LegacyMovie(*_runtime, nullptr, DisposeAfterUse::NO, _info);
	}

	~Rig() {
		delete _movie;
		delete _runtime;
	}

	/**
	 * A player of a kind. A visual one has the box of the given size in pixels: its matrix is the
	 * identity unless the test moves it. The header flag of a sound track is true: the loader
	 * enables every sound track.
	 */
	FakePlayer *add(PlayerKind kind, const char *name, bool enabled = true, uint width = 0, uint height = 0, int x = 0, int y = 0) {
		FakePlayer *player = new FakePlayer(log, kind, name, enabled);
		QuickTime::Matrix matrix = _info->matrix;
		matrix.m[2][0] = x * 0x10000;
		matrix.m[2][1] = y * 0x10000;

		QuickTimeLegacy::LegacyTrack *track = new QuickTimeLegacy::LegacyTrack(*_movie, player, _nextId++, enabled, 0, matrix);
		if (width || height) {
			player->visual = true;
			track->setSize(width << 16, height << 16);
		}

		_movie->addTrack(track);
		return player;
	}

	/**
	 * The end of the loader. The calls it makes stay in the log until the test
	 * clears it.
	 */
	void assemble(QuickTime::TimeValue startTime = 0) { _movie->finishAssembly(startTime); }

	QuickTimeLegacy::LegacyMovie &movie() { return *_movie; }
	QuickTimeLegacy::LegacyRuntime &runtime() { return *_runtime; }
	QuickTime::Options &options() { return _options; }

	ManualClock clock;
	CallLog log;

private:
	QuickTime::Options _options;
	QuickTimeLegacy::LegacyRuntime *_runtime;
	Common::SharedPtr<QuickTime::MovieInfo> _info;
	QuickTimeLegacy::LegacyMovie *_movie;
	uint32 _nextId;
};

} // End of namespace QuickTimeLegacyTest

#endif
