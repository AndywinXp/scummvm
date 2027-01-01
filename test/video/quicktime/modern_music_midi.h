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

#include "audio/mididrv.h"
#include "common/memstream.h"

#include "test/video/quicktime/modern_music_support.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/music.h"
#include "video/quicktime/modern/runtime.h"

// The music of a movie on the MIDI device that the host gives in the options of the runtime: the
// messages that a movie of the corpus sends to it, at the time they are due, and the same movie
// with no device.

namespace QuickTimeModernMusicMidiTest {

// A device that writes down the messages that it gets, with the time of the clock of the test
class RecordingDriver : public MidiDriver_BASE {
public:
	RecordingDriver() : _clock(nullptr) {}

	void setClock(const int32 *clock) { _clock = clock; }

	void send(uint32 message) override {
		Entry entry;
		entry.time = _clock ? *_clock : 0;
		entry.sysEx = false;
		entry.status = (uint8)message;
		entry.first = (uint8)(message >> 8);
		entry.second = (uint8)(message >> 16);
		log.push_back(entry);
	}

	void sysEx(const byte *data, uint16 length) override {
		Entry entry;
		entry.time = _clock ? *_clock : 0;
		entry.sysEx = true;
		entry.status = 0xF0;
		entry.first = length ? data[0] : 0;
		entry.second = 0;
		log.push_back(entry);
		sysExLengths.push_back(length);
	}

	struct Entry {
		int32 time;
		bool sysEx;
		uint8 status;
		uint8 first;
		uint8 second;
	};

	Common::Array<Entry> log;
	Common::Array<uint16> sysExLengths;

	uint count(uint8 command) const {
		uint total = 0;
		for (uint i = 0; i < log.size(); i++) {
			if (!log[i].sysEx && (log[i].status & 0xF0) == command)
				total++;
		}

		return total;
	}

private:
	const int32 *_clock;
};

} // End of namespace QuickTimeModernMusicMidiTest

class QuickTimeModernMusicMidiTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMusicMidiTest::RecordingDriver RecordingDriver;

	QuickTimeModernTweenTest::System *_system;

public:
	void setUp() { _system = new QuickTimeModernTweenTest::System(); }
	void tearDown() { delete _system; }

private:
	// Play a movie of the corpus to its end by the manual clock, on a device or on none; answer the
	// duration of the movie, or -1 when it did not open
	static int32 play(const Common::String &path, QuickTime::Version version, RecordingDriver *driver) {
		Common::Array<byte> file;
		TS_ASSERT(QuickTimeModernTweenTest::readFile(path, file));

		QuickTimeModernMediaTest::ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		options.midi = driver;
		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
		QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return -1;

		const int32 duration = movie->duration();
		int32 time = 0;
		if (driver)
			driver->setClock(&time);

		movie->setActive(true);
		movie->setRate(0x10000);
		for (clock._now = 0; clock._now <= (uint32)duration * 10 / 6 + 1000; clock._now += 10) {
			time = (int32)(clock._now * 6 / 10);
			runtime->task();
		}

		runtime->closeMovie(movie);
		return duration;
	}

public:
	// The device gets the General MIDI start, a program change for each instrument, and the notes,
	// each on and each off, in the order of time
	void testMovieOnDevice() {
		const Common::String movies = QuickTimeModernTweenTest::moviesFolder();
		if (movies.empty())
			return;

		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			RecordingDriver driver;
			const int32 duration = play(movies + "/handlers/music_only_from_quentin.mov", versions[v], &driver);
			TS_ASSERT_EQUALS(duration, 13807);

			TS_ASSERT(driver.sysExLengths.size() >= 1u);
			TS_ASSERT(driver.count(0xC0) > 0u);
			TS_ASSERT(driver.count(0x90) > 100u);

			// Every note that starts also ends
			uint on = 0;
			uint off = 0;
			int32 last = 0;
			int32 lastOn = 0;
			int32 firstNote = -1;
			uint disorder = 0;
			for (uint i = 0; i < driver.log.size(); i++) {
				const RecordingDriver::Entry &entry = driver.log[i];
				if (entry.time < last)
					disorder++;

				last = entry.time;
				if (entry.sysEx)
					continue;

				const uint8 command = entry.status & 0xF0;
				if (command == 0x90 && entry.second != 0) {
					on++;
					lastOn = entry.time;
					if (firstNote < 0)
						firstNote = entry.time;
				} else if (command == 0x80 || command == 0x90) {
					off++;
				}
			}

			TS_ASSERT_EQUALS(on, off);
			TS_ASSERT_EQUALS(disorder, 0u);
			TS_ASSERT(firstNote >= 0 && firstNote < 600);
			TS_ASSERT(lastOn <= duration);

			// The program changes come before the first note on their channel
			bool sounded[16] = {false};
			uint late = 0;
			for (uint i = 0; i < driver.log.size(); i++) {
				const RecordingDriver::Entry &entry = driver.log[i];
				if (entry.sysEx)
					continue;

				const uint8 channel = entry.status & 0x0F;
				if ((entry.status & 0xF0) == 0x90 && !sounded[channel]) {
					sounded[channel] = true;
					bool programmed = channel == 9;
					for (uint j = 0; j < i && !programmed; j++)
						programmed = !driver.log[j].sysEx && (driver.log[j].status & 0xF0) == 0xC0 && (driver.log[j].status & 0x0F) == channel;

					if (!programmed)
						late++;
				}
			}

			TS_ASSERT_EQUALS(late, 0u);
		}
	}

	// The messages of the movie with a picture too stop with the movie
	void testMovieWithVideoOnDevice() {
		const Common::String movies = QuickTimeModernTweenTest::moviesFolder();
		if (movies.empty())
			return;

		RecordingDriver driver;
		const int32 duration = play(movies + "/handlers/music_with_video.mov", QuickTime::kVersion3_0, &driver);
		TS_ASSERT_EQUALS(duration, 7600);
		TS_ASSERT(driver.count(0xC0) > 0u);
		TS_ASSERT(driver.count(0x90) > 100u);

		int32 lastOn = 0;
		for (uint i = 0; i < driver.log.size(); i++) {
			if (!driver.log[i].sysEx && (driver.log[i].status & 0xF0) == 0x90 && driver.log[i].second != 0)
				lastOn = driver.log[i].time;
		}

		TS_ASSERT(lastOn > 0 && lastOn <= duration);
	}

	// The movie plays to its end when the host gives no device
	void testMovieWithoutDevice() {
		const Common::String movies = QuickTimeModernTweenTest::moviesFolder();
		if (movies.empty())
			return;

		TS_ASSERT_EQUALS(play(movies + "/handlers/music_only_from_quentin.mov", QuickTime::kVersion3_0, nullptr), 13807);
	}

	// The choice of the output: the device of the host, or none
	void testChoiceOfOutput() {
		QuickTimeModern::MediaServices services;
		TS_ASSERT(QuickTimeModern::createMusicOutput(services) == nullptr);

		RecordingDriver driver;
		services.midi = &driver;
		Common::ScopedPtr<QuickTimeModern::MusicOutput> output(QuickTimeModern::createMusicOutput(services));
		TS_ASSERT(output.get() != nullptr);
		if (!output)
			return;

		output->send(0x007F3C90);
		static const byte kData[] = {0x7E, 0x7F};
		output->sysEx(kData, sizeof(kData));
		TS_ASSERT_EQUALS(driver.log.size(), 2u);
		TS_ASSERT_EQUALS(driver.log[0].status, 0x90);
		TS_ASSERT_EQUALS(driver.log[0].first, 0x3C);
		TS_ASSERT_EQUALS(driver.log[0].second, 0x7F);
		TS_ASSERT(driver.log[1].sysEx);
		TS_ASSERT_EQUALS(driver.sysExLengths[0], 2);
	}
};
