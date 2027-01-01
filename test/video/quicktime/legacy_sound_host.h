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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_SOUND_HOST_H
#define TEST_VIDEO_QUICKTIME_LEGACY_SOUND_HOST_H

// What a sound player needs around it for a test: a host with a manual clock, an in-memory movie
// with a sound track, and a small model of the calls the movie makes (start, stop, set time, task)
// in the order of the original.

#include "common/memstream.h"
#include "common/str.h"

#include "test/video/quicktime/atoms_builder.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/sound.h"

namespace QuickTimeSoundTest {

typedef Common::Array<byte> Bytes;

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(0) {}
	uint32 millis() override { return _now; }
	void advance(uint32 ms) { _now += ms; }
	uint32 _now;
};

struct SoundMovieSpec {
	const char *format;
	uint channels;
	uint bits;
	uint rate;              // whole Hz of the description
	uint32 rate16;          // 16.16 rate of the description; 0: rate << 16
	uint frames;
	uint framesPerChunk;
	uint movieTimeScale;
	uint mediaTimeScale;    // 0: the rate
	int preferredVolume;    // 8.8
	bool hasEdits;
	Common::Array<QuickTimeTestAtoms::EditSpec> edits;
	Bytes data;             // the bytes of the media as the file holds them

	SoundMovieSpec() : format("twos"), channels(1), bits(16), rate(22050), rate16(0), frames(0), framesPerChunk(0), movieTimeScale(600),
		mediaTimeScale(0), preferredVolume(0x100), hasEdits(false) {}

	uint frameBytes() const { return channels * bits / 8; }
};

inline Bytes soundDescription16(const char *format, uint channels, uint bits, uint32 rate16) {
	QuickTimeTestAtoms::Writer w;
	w.u32(36).tag(format).zeros(6).u16(1);
	w.u16(0).u16(0).tag("test");
	w.u16(channels).u16(bits).u16(0).u16(0).u32(rate16);
	return w.data();
}

/**
 * The file of a movie with one sound track: an 'mdat' with the data, then the
 * 'moov'.
 */
inline Bytes buildSoundMovie(const SoundMovieSpec &spec) {
	using namespace QuickTimeTestAtoms;

	TrackSpec track;
	track.id = 1;
	track.mediaType = "soun";
	track.mediaTimeScale = spec.mediaTimeScale ? spec.mediaTimeScale : spec.rate;
	track.mediaDuration = spec.frames;
	const uint32 rate16 = spec.rate16 ? spec.rate16 : spec.rate << 16;
	track.duration = (uint32)((uint64)spec.frames * spec.movieTimeScale / spec.rate);
	if (spec.hasEdits) {
		track.duration = 0;
		for (uint i = 0; i < spec.edits.size(); i++)
			track.duration += spec.edits[i].duration;
	}
	track.descriptions.push_back(soundDescription16(spec.format, spec.channels, spec.bits, rate16));
	track.times.push_back(RunSpec(spec.frames, 1));

	const uint perChunk = spec.framesPerChunk ? spec.framesPerChunk : spec.frames;
	const bool packets = Common::String(spec.format) == "ima4";
	const uint chunkBytes = packets ? perChunk / 64 * 34 * spec.channels : perChunk * spec.frameBytes();
	const uint fullChunks = spec.frames / perChunk;
	const uint rest = spec.frames % perChunk;
	track.chunks.push_back(ChunkSpec(1, perChunk, 1));
	if (rest)
		track.chunks.push_back(ChunkSpec(fullChunks + 1, rest, 1));

	track.constantSize = 1;
	uint offset = 8;
	for (uint i = 0; i < fullChunks; i++, offset += chunkBytes)
		track.offsets.push_back(offset);
	if (rest)
		track.offsets.push_back(offset);

	track.hasEdits = spec.hasEdits;
	track.edits = spec.edits;

	Common::Array<TrackSpec> tracks;
	tracks.push_back(track);
	Bytes moovAtom = moov(spec.movieTimeScale, track.duration, tracks);

	// the preferred volume of the movie header is a field of the 'mvhd'; the helper writes 0x100
	Writer file;
	file.u32(spec.data.size() + 8).tag("mdat").bytes(spec.data);
	file.bytes(moovAtom);
	Bytes bytes = file.data();
	if (spec.preferredVolume != 0x100) {
		// 'mvhd' content: version/flags, creation, modification, time scale, duration, rate, then
		// the volume
		for (uint i = 0; i + 4 < bytes.size(); i++) {
			if (bytes[i] == 'm' && bytes[i + 1] == 'v' && bytes[i + 2] == 'h' && bytes[i + 3] == 'd') {
				const uint volume = i + 4 + 4 + 4 + 4 + 4 + 4 + 4;
				bytes[volume] = (byte)(spec.preferredVolume >> 8);
				bytes[volume + 1] = (byte)spec.preferredVolume;
				break;
			}
		}
	}
	return bytes;
}

class FakeHost : public QuickTimeLegacy::MediaHost {
public:
	FakeHost(QuickTime::Version version, const Bytes &file) : _version(version), _math(_version),
			_components(_version), _output(QuickTime::DisplayModel::forDepth(32)), _timeBase(_math), _file(file),
			_stream(_file.data(), _file.size()), _baseClock(0), _baseTime(0), _rate(0), _active(false), _timeScale(600), _errors(0), _lastError(0) {
	}

	QuickTime::Version version() const override { return _version; }
	const QuickTime::Options &options() const override { return _options; }
	const QuickTimeLegacy::FixMath &math() const override { return _math; }
	QuickTime::ComponentManager &components() override { return _components; }
	Common::SeekableReadStream *dataStream() override { return &_stream; }
	QuickTimeLegacy::MovieOutput &output() override { return _output; }
	QuickTime::Clock &timeSource() override { return _clock; }
	const QuickTimeLegacy::MovieTimeBase &timeBase() const override { return _timeBase; }
	void setError(int32 error) override { _errors++; _lastError = error; }

	QuickTimeLegacy::PlayState playState() const override {
		QuickTimeLegacy::PlayState state;
		state.now = _clock._now;
		state.movieTime = movieTimeAt(_clock._now);
		state.rate = _rate;
		state.timeScale = _timeScale;
		state.active = _active;
		return state;
	}

	QuickTime::TimeValue movieTimeAt(uint32 clock) const {
		const int64 elapsed = (int64)(int32)(clock - _baseClock) * _timeScale * _rate / 1000 / 0x10000;
		return (QuickTime::TimeValue)(_baseTime + elapsed);
	}

	void restartClocks(QuickTime::TimeValue baseTime) {
		_baseTime = baseTime;
		_baseClock = _clock._now;
	}

	void advance(uint32 ms) { _clock.advance(ms); }
	uint32 now() const { return _clock._now; }

	QuickTime::Options _options;
	ManualClock _clock;
	QuickTime::Fixed _rate;
	bool _active;
	QuickTime::TimeScale _timeScale;
	int _errors;
	int32 _lastError;

private:
	QuickTime::Version _version;
	QuickTimeLegacy::FixMath _math;
	QuickTimeLegacy::ComponentManager _components;
	QuickTimeLegacy::MovieOutput _output;
	QuickTimeLegacy::MovieTimeBase _timeBase;
	Bytes _file;
	Common::MemoryReadStream _stream;
	uint32 _baseClock;
	QuickTime::TimeValue _baseTime;
};

/**
 * The calls the movie makes to its players, in the order of the original. The
 * player under test is the only one. The 2.x movie is prerolled when it is
 * opened and again after it is set to another time or stopped.
 */
class MiniMovie {
public:
	MiniMovie(FakeHost &host, QuickTimeLegacy::SoundMedia &player, QuickTime::TimeValue duration, QuickTime::Fixed preferredRate = 0x10000) :
			_host(host), _player(player), _preferredRate(preferredRate), _prerollDone(true), _qt1(host.version() < QuickTime::kVersion2_01) {
		_player.setActiveSegment(0, duration);
	}

	QuickTime::TimeValue currentTime() const { return _host.movieTimeAt(_host.now()); }

	void setRate(QuickTime::Fixed rate) {
		if (_host._rate == rate)
			return;

		if (!_qt1) {
			if (rate != 0) {
				if (!_prerollDone)
					preroll(currentTime(), rate);
			} else {
				_prerollDone = false;
			}
		}

		_player.setRate(rate);
		const QuickTime::TimeValue time = currentTime();
		if (_qt1) {
			restartSystem(time);
		} else if (rate != 0) {
			restartSystem(time);
			_prerollDone = true;
		} else {
			_host.restartClocks(time);
		}

		if (!_qt1)
			_player.update();

		_host._rate = rate;
	}

	void setActive(bool active) {
		if (_host._active == active)
			return;

		bool wasInactive = false;
		if (!active)
			_prerollDone = false;
		else
			wasInactive = !_host._active;

		_host._active = active;
		_player.setActive(active);
		if (!_qt1 && wasInactive && !_prerollDone && _host._rate != 0)
			preroll(currentTime(), _host._rate);
	}

	void setTime(QuickTime::TimeValue time) {
		if (!_qt1)
			_prerollDone = false;
		restartSystem(time);
	}

	/**
	 * PrerollMovie of the toolbox: the sound is made ready for a time and a
	 * rate.
	 */
	void prerollMovie(QuickTime::TimeValue time, QuickTime::Fixed rate) { preroll(time, rate); }

	/** A start that takes time lets the movie run before the sound opens. */
	void start(uint32 openMs = 0) {
		setRate(_preferredRate);
		_host.advance(openMs);
		setActive(true);
	}

	void stop() {
		setActive(false);
		setRate(0);
	}

	void task() { _player.update(); }

	void setVolume(int16 volume) { _player.setVolume(volume); }

private:
	void preroll(QuickTime::TimeValue time, QuickTime::Fixed rate) {
		if (_player.preroll(time, rate) == QuickTime::kNoErr)
			_prerollDone = true;
	}

	void restartSystem(QuickTime::TimeValue time) {
		_host.restartClocks(time);
		_player.restart(_host.movieTimeAt(_host.now()));
		if (!_qt1 && _host._active && _host._rate != 0 && !_prerollDone)
			preroll(time, _preferredRate);
	}

	FakeHost &_host;
	QuickTimeLegacy::SoundMedia &_player;
	QuickTime::Fixed _preferredRate;
	bool _prerollDone;
	bool _qt1;
};

/**
 * Runs a movie at the speed of the device: every 20 ms of the clock the movie
 * takes a task and the device takes what it plays in that time, until the
 * capture tap holds the bytes wanted or the limit is reached.
 */
inline void runAtDeviceSpeed(FakeHost &host, MiniMovie &movie, QuickTimeLegacy::SoundMedia &player, const Common::MemoryWriteStreamDynamic &captured,
		uint32 bytes, uint32 limitMs) {
	const QuickTimeLegacy::SoundOutputFormat format = player.outputFormat();
	const uint frameBytes = format.channels * (format.bits / 8);
	uint32 credit = 0;

	for (uint32 elapsed = 0; elapsed < limitMs && captured.size() < bytes; elapsed += 20) {
		host.advance(20);
		movie.task();

		credit += 20 * format.rate;
		uint32 wanted = (credit / 1000) * frameBytes;
		credit %= 1000;

		byte buffer[4096];
		while (wanted > 0) {
			const uint32 count = player.readOutput(buffer, MIN<uint32>(wanted, sizeof(buffer)));
			if (count == 0)
				break;
			wanted -= count;
		}
	}
}

} // End of namespace QuickTimeSoundTest

#endif
