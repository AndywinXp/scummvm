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


#ifndef TEST_VIDEO_QUICKTIME_LEGACY_MUSIC_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_LEGACY_MUSIC_SUPPORT_H

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

// What a music player needs around it for a test: a host with a manual clock and a real time base,
// a music track made of event words, an output that records the messages with the clock reading at
// which they were sent, and a small model of the calls the movie makes in the order of the
// original.

#include "common/array.h"
#include "common/memstream.h"
#include "common/str.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/music_output.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/music.h"

namespace QuickTimeMusicTest {

typedef Common::Array<byte> Bytes;
typedef Common::Array<uint32> Words;

class ManualClock : public QuickTime::Clock {
public:
	explicit ManualClock(uint32 origin = 1000) : _now(origin) {}
	uint32 millis() override { return _now; }
	uint32 _now;
};

struct SentMessage {
	uint32 clock;
	uint32 message;
	bool sysEx;
	byte data[8];  // The bytes of a system exclusive message.
};

class RecordingOutput : public QuickTime::MusicOutput {
public:
	explicit RecordingOutput(const ManualClock &clock) : _clock(clock) {}

	void send(uint32 message) override {
		SentMessage sent;
		sent.clock = _clock._now;
		sent.message = message;
		sent.sysEx = false;
		memset(sent.data, 0, sizeof(sent.data));
		_log.push_back(sent);
	}

	void sysEx(const byte *data, uint16 length) override {
		SentMessage sent;
		sent.clock = _clock._now;
		sent.message = length;
		sent.sysEx = true;
		memset(sent.data, 0, sizeof(sent.data));
		memcpy(sent.data, data, MIN<uint>(length, sizeof(sent.data)));
		_log.push_back(sent);
	}

	/**
	 * The messages of the notes, controllers and programs, without the resets
	 * and the volume.
	 */
	Common::Array<SentMessage> music() const {
		Common::Array<SentMessage> result;
		for (uint i = 0; i < _log.size(); i++) {
			const uint32 status = _log[i].message & 0xF0;
			if (_log[i].sysEx)
				continue;
			if (status == 0xB0 && ((_log[i].message >> 8) & 0xFF) >= 0x78)
				continue;
			result.push_back(_log[i]);
		}
		return result;
	}

	Common::Array<SentMessage> _log;

private:
	const ManualClock &_clock;
};

// The words of the sample: rests, notes and the end of the tune
inline uint32 rest(uint32 duration) { return duration & 0xFFFFFFu; }
inline uint32 note(uint32 part, uint32 pitch, uint32 velocity, uint32 duration) {
	return 0x20000000u | (part << 24) | ((pitch - 32) << 18) | (velocity << 11) | duration;
}
inline uint32 control(uint32 part, uint32 controller, uint32 high, uint32 low) {
	return 0x40000000u | (part << 24) | (controller << 16) | (high << 8) | low;
}
inline uint32 endOfTune() { return 0x60000000u; }

struct TuneSpec {
	Words header;                // The events at the start of the description, after its version.
	Common::Array<Words> samples;
	uint32 movieTimeScale;
	uint32 mediaTimeScale;
	int32 preferredVolume;
	bool hasEdits;
	Common::Array<QuickTime::EditEntry> edits;
	TuneSpec() : movieTimeScale(600), mediaTimeScale(600), preferredVolume(0x100), hasEdits(false) {}
};

// The note request that gives a part an instrument (the number counts from 1)
inline void addInstrument(Words &header, uint32 part, uint32 instrument) {
	header.push_back(0xF0000000u | (part << 16) | 23);
	for (uint i = 0; i < 20; i++)
		header.push_back(0);
	header.push_back(instrument);
	header.push_back(0xC0000000u | 0x10000u | 23);
}

inline void putWords(Bytes &bytes, const Words &words) {
	for (uint i = 0; i < words.size(); i++) {
		bytes.push_back((byte)(words[i] >> 24));
		bytes.push_back((byte)(words[i] >> 16));
		bytes.push_back((byte)(words[i] >> 8));
		bytes.push_back((byte)words[i]);
	}
}

/**
 * A music track and the file that holds its samples: the data, one chunk with all the samples.
 */
struct TuneMovie {
	Bytes file;
	QuickTime::MovieInfo info;
	QuickTime::TrackInfo track;

	explicit TuneMovie(const TuneSpec &spec) {
		Bytes description;
		Words version;
		version.push_back(0);
		putWords(description, version);
		putWords(description, spec.header);

		file.resize(8);
		uint32 duration = 0;
		QuickTime::SampleTable &table = track.media.samples;
		table.hasStco = table.hasStsc = table.hasStsd = table.hasStsz = table.hasStts = true;

		for (uint i = 0; i < spec.samples.size(); i++) {
			// The duration of a sample is the sum of its rests
			uint32 length = 0;
			for (uint w = 0; w < spec.samples[i].size(); w++) {
				if (!(spec.samples[i][w] & 0xE0000000u))
					length += spec.samples[i][w];
			}

			QuickTime::TimeToSampleEntry run;
			run.count = 1;
			run.duration = length;
			table.timeToSample.push_back(run);
			table.sizes.push_back(spec.samples[i].size() * 4);
			putWords(file, spec.samples[i]);
			duration += length;
		}

		QuickTime::SampleToChunkEntry chunk;
		chunk.firstChunk = 0;
		chunk.samplesPerChunk = spec.samples.size();
		chunk.descriptionId = 1;
		table.sampleToChunk.push_back(chunk);
		table.chunkOffsets.push_back(8);
		table.declaredSamples = spec.samples.size();
		table.constantSize = 0;

		QuickTime::SampleDescription entry;
		entry.kind = QuickTime::kMediaMusic;
		entry.format = MKTAG('m', 'u', 's', 'i');
		entry.dataRefIndex = 1;
		entry.data = description;
		table.descriptions.push_back(entry);

		track.hasTkhd = true;
		track.media.hasMdhd = true;
		track.media.timeScale = spec.mediaTimeScale;
		track.media.duration = duration;
		track.duration = duration * spec.movieTimeScale / spec.mediaTimeScale;
		track.hasEditList = spec.hasEdits;
		track.edits = spec.edits;

		info.timeScale = spec.movieTimeScale;
		info.duration = track.duration;
		info.preferredVolume = spec.preferredVolume;
	}
};

class Host : public QuickTimeLegacy::MediaHost {
public:
	Host(QuickTime::Version version, const Bytes &file, uint32 origin = 1000) : _clock(origin), _version(version), _math(_version), _components(_version),
			_output(QuickTime::DisplayModel::forDepth(32)), _timeBase(_math), _stream(file.data(), file.size()), _active(false),
			_hints(0) {
	}

	QuickTime::Version version() const override { return _version; }
	const QuickTime::Options &options() const override { return _options; }
	const QuickTimeLegacy::FixMath &math() const override { return _math; }
	QuickTime::ComponentManager &components() override { return _components; }
	Common::SeekableReadStream *dataStream() override { return &_stream; }
	QuickTimeLegacy::MovieOutput &output() override { return _output; }
	QuickTime::Clock &timeSource() override { return _clock; }
	const QuickTimeLegacy::MovieTimeBase &timeBase() const override { return _timeBase; }
	void setError(int32 error) override {}

	QuickTimeLegacy::PlayState playState() const override {
		QuickTimeLegacy::PlayState state;
		state.now = _clock._now;
		state.movieTime = _timeBase.timeAt(_clock._now);
		state.rate = _timeBase.rate();
		state.timeScale = _timeBase.timeScale();
		state.duration = _timeBase.duration();
		state.activeStart = _timeBase.activeStart();
		state.activeEnd = _timeBase.activeEnd();
		state.playHints = _hints;
		state.active = _active;
		return state;
	}

	QuickTime::Options _options;
	ManualClock _clock;
	QuickTimeLegacy::MovieTimeBase &timeBase() { return _timeBase; }

	bool _active;
	uint32 _hints;

private:
	QuickTime::Version _version;
	QuickTimeLegacy::FixMath _math;
	QuickTimeLegacy::ComponentManager _components;
	QuickTimeLegacy::MovieOutput _output;
	QuickTimeLegacy::MovieTimeBase _timeBase;
	Common::MemoryReadStream _stream;
};

/**
 * The calls that the movie makes to its music player, in the order of the original: the time base
 * is restarted before the player sees the new rate, the player is told the active segment when the
 * movie is opened.
 */
class MiniMovie {
public:
	MiniMovie(Host &host, QuickTimeLegacy::MusicMedia &player, const QuickTime::MovieInfo &info) : _host(host), _player(player) {
		_host.timeBase().init(info.timeScale, info.duration, 0x10000);
		_player.setActiveSegment(0, info.duration);
		_player.setVolume(info.preferredVolume);
		restart(0);
	}

	QuickTime::TimeValue currentTime() const { return _host.timeBase().timeAt(_host._clock._now); }

	void restart(QuickTime::TimeValue start) {
		_host.timeBase().restart(start, _host._clock._now);
		_player.restart(_host.timeBase().baseTime());
		_host.timeBase().setBaseClock(QuickTimeLegacy::MovieTimeBase::correctedBaseClock(_host.timeBase().baseClock(), _host._clock._now));
	}

	void setRate(QuickTime::Fixed rate) {
		if (_host.timeBase().rate() == rate)
			return;

		const QuickTime::TimeValue at = currentTime();
		if (rate != 0)
			restart(at);
		else
			_host.timeBase().freezeAt(at);

		_host.timeBase().setRate(rate);
		_player.setRate(rate);
	}

	void setActive(bool active) {
		_host._active = active;
		_player.setActive(active);
	}

	void start() {
		setRate(_host.timeBase().preferredRate() ? _host.timeBase().preferredRate() : 0x10000);
		setActive(true);
	}

	void setTime(QuickTime::TimeValue at) {
		restart(at);
	}

	void setVolume(int16 volume) {
		_player.setVolume(CLIP<int16>(volume, -256, 256));
	}

	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue duration) {
		_host.timeBase().setActiveSegment(start, start + duration, false);
		_player.setActiveSegment(start, start + duration);
	}

	void task() { _player.update(); }

	// A task, then the clock runs for step ms: for ms in total
	void run(uint32 ms, uint32 step = 10) {
		for (uint32 done = 0; done < ms; done += step) {
			_player.update();
			_host._clock._now += step;
			_player.pump();
		}
	}

	// The clock runs and the host only asks the player to send what is due
	void idle(uint32 ms, uint32 step = 5) {
		for (uint32 done = 0; done < ms; done += step) {
			_host._clock._now += step;
			_player.pump();
		}
	}

private:
	Host &_host;
	QuickTimeLegacy::MusicMedia &_player;
};

/**
 * Runs a script of calls on a movie: operations separated by ';'.
 *   a:<0|1> active, r:<hex> rate, t:<n> time, k start, K stop, w:<ms> a task every 5 ms,
 *   s:<ms> the clock runs and no task, g:<n> time then a task, T a task,
 *   S:<start>:<duration> active segment, v:<n> volume.
 * Returns a line for each message: the time from the start of the script, then the message.
 */
inline Common::String runScript(Host &host, MiniMovie &movie, RecordingOutput &output, const char *script) {
	Common::String result;
	const uint32 base = host._clock._now;
	uint logged = 0;
	Common::String text(script);
	uint start = 0;

	while (start <= text.size()) {
		uint end = start;
		while (end < text.size() && text[end] != ';')
			end++;

		Common::String op(text.c_str() + start, end - start);
		start = end + 1;
		if (op.empty())
			continue;

		const char *argument = op.c_str() + 2;
		switch (op[0]) {
		case 'a':
			movie.setActive(atoi(argument) != 0);
			break;
		case 'r':
			movie.setRate((QuickTime::Fixed)strtoul(argument, nullptr, 16));
			break;
		case 't':
			movie.setTime((QuickTime::TimeValue)strtoul(argument, nullptr, 10));
			break;
		case 'k':
			movie.start();
			break;
		case 'K':
			movie.setActive(false);
			movie.setRate(0);
			break;
		case 'g':
			movie.setTime((QuickTime::TimeValue)strtoul(argument, nullptr, 10));
			movie.task();
			break;
		case 'w':
			movie.run((uint32)strtoul(argument, nullptr, 10), 5);
			break;
		case 's':
			movie.idle((uint32)strtoul(argument, nullptr, 10));
			break;
		case 'T':
			movie.task();
			break;
		case 'S': {
			char *rest = nullptr;
			const long first = strtol(argument, &rest, 10);
			const long length = strtol(rest + 1, nullptr, 10);
			movie.setActiveSegment((QuickTime::TimeValue)first, (QuickTime::TimeValue)length);
			break;
		}
		case 'v':
			movie.setVolume((int16)atoi(argument));
			break;
		default:
			break;
		}

		for (; logged < output._log.size(); logged++) {
			const SentMessage &sent = output._log[logged];
			// The resets of the device are not messages of the music
			const bool reset = (sent.message & 0xF0) == 0xB0 && ((sent.message >> 8) & 0xFF) >= 0x78;
			if (!sent.sysEx && (!reset || getenv("QUICKTIME_MUSIC_RAW")))
				result += Common::String::format("%u MIDI %08x\n", sent.clock - base, sent.message);
		}
	}

	result += Common::String::format("%u END\n", host._clock._now - base);
	return result;
}

} // End of namespace QuickTimeMusicTest

#endif
