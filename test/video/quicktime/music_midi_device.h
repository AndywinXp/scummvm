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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "audio/mididrv.h"
#include "common/memstream.h"

#include "test/video/quicktime/legacy_music_support.h"
#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/common/music_output.h"
#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/music.h"
#include "video/quicktime/runtime.h"

// The music of a movie on the MIDI device that the host gives in the options of the runtime, as a
// host that plays a movie of its own makes it: the releases that play music on a device (QuickTime
// 2.01 and 2.12, and the later ones when they have no instrument bank) send their program changes
// and notes to it, and a movie with no device plays on in silence. The movie of the files is the
// music only movie QUENTIN_MIDI.MOV of the folder that QUICKTIME_REAL_MOVIES names; the tests that
// read it pass at once without it.

namespace QuickTimeMusicMidiDeviceTest {

class RecordingDriver : public MidiDriver_BASE {
public:
	RecordingDriver() : programs(0), notes(0), firstNote(0), _clock(nullptr), _origin(0) {}

	void setClock(QuickTimeVrGlueTest::ManualClock *clock, uint32 origin) {
		_clock = clock;
		_origin = origin;
	}

	void send(uint32 message) override {
		const uint32 command = message & 0xF0;

		if (command == 0xC0)
			programs++;

		if (command == 0x90 && ((message >> 16) & 0x7F) != 0) {
			if (notes == 0)
				firstNote = now();

			notes++;
		}

		messages++;
	}

	void sysEx(const byte *data, uint16 length) override { sysExes++; }

	uint messages = 0;
	uint sysExes = 0;
	uint programs;
	uint notes;
	uint32 firstNote; // milliseconds after the origin

private:
	uint32 now() const { return _clock ? _clock->millis() - _origin : 0; }

	QuickTimeVrGlueTest::ManualClock *_clock;
	uint32 _origin;
};

// The runtime of a release with a device and the clock of the test
class Rig {
public:
	Rig(QuickTime::Version version, MidiDriver_BASE *driver) {
		_options.timeSource = &clock;
		_options.midi = driver;
		_options.midiName = "recording device";
		_options.display = QuickTime::DisplayModel::forDepth(32);
		_runtime.reset(QuickTime::Runtime::create(version, _options));
	}

	QuickTime::Runtime *runtime() { return _runtime.get(); }

	QuickTime::Movie *open(const Common::Array<byte> &bytes) {
		_bytes = bytes;
		return _runtime ? _runtime->openMovie(new Common::MemoryReadStream(_bytes.data(), _bytes.size()), DisposeAfterUse::YES) : nullptr;
	}

	QuickTimeVrGlueTest::ManualClock clock;

private:
	QuickTime::Options _options;
	Common::ScopedPtr<QuickTime::Runtime> _runtime;
	Common::Array<byte> _bytes;
};

inline Common::String moviePath() {
	const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REAL_MOVIES");
	return folder.empty() ? folder : folder + "/QUENTIN_MIDI.MOV";
}

} // End of namespace QuickTimeMusicMidiDeviceTest

class QuickTimeMusicMidiDeviceTestSuite : public CxxTest::TestSuite {
	QuickTimeVrGlueTest::GlueWorld *_world;

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	// The music of a track that is made in the test reaches the device through the player that the
	// release builds, which takes the device from the options
	void testPlayerBuiltFromTheOptionsSendsToTheDevice() {
		using namespace QuickTimeMusicTest;

		const QuickTime::Version releases[] = {QuickTime::kVersion2_01, QuickTime::kVersion2_12};

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			TuneSpec spec;
			addInstrument(spec.header, 0, 1);
			Words sample;
			sample.push_back(note(0, 60, 100, 300));
			sample.push_back(rest(300));
			sample.push_back(note(0, 64, 90, 300));
			sample.push_back(rest(300));
			sample.push_back(endOfTune());
			spec.samples.push_back(sample);

			TuneMovie movie(spec);
			QuickTimeMusicTest::Host host(releases[r], movie.file);
			QuickTimeMusicMidiDeviceTest::RecordingDriver driver;
			host._options.midi = &driver;

			{
				Common::ScopedPtr<QuickTimeLegacy::MediaPlayer> player(QuickTimeLegacy::createMediaPlayer(QuickTimeLegacy::kPlayerMusic, host,
						movie.info, movie.track));
				TS_ASSERT(player.get() != nullptr);
				if (!player)
					continue;

				MiniMovie model(host, *static_cast<QuickTimeLegacy::MusicMedia *>(player.get()), movie.info);
				model.start();
				model.run(1500, 5);
			}

			TSM_ASSERT_EQUALS(releases[r], driver.programs, 1u);
			TSM_ASSERT_EQUALS(releases[r], driver.notes, 2u);
		}
	}

	// Without a device the player plays and sends nothing
	void testPlayerWithoutDeviceIsSilent() {
		using namespace QuickTimeMusicTest;

		TuneSpec spec;
		addInstrument(spec.header, 0, 1);
		Words sample;
		sample.push_back(note(0, 60, 100, 300));
		sample.push_back(rest(300));
		sample.push_back(endOfTune());
		spec.samples.push_back(sample);

		TuneMovie movie(spec);
		QuickTimeMusicTest::Host host(QuickTime::kVersion2_12, movie.file);
		Common::ScopedPtr<QuickTimeLegacy::MediaPlayer> player(QuickTimeLegacy::createMediaPlayer(QuickTimeLegacy::kPlayerMusic, host, movie.info,
				movie.track));
		TS_ASSERT(player.get() != nullptr);
		if (!player)
			return;

		MiniMovie model(host, *static_cast<QuickTimeLegacy::MusicMedia *>(player.get()), movie.info);
		model.start();
		model.run(1000, 5);
		TS_ASSERT(static_cast<QuickTimeLegacy::MusicMedia *>(player.get())->deviceOpen());
	}

	// The movie of the file, started as the test of a host starts it: the program changes and the
	// notes come out of every release that sends the music to the device, within the first seconds
	void testMovieFileSendsToTheDevice() {
		using namespace QuickTimeMusicMidiDeviceTest;

		const Common::String path = moviePath();
		Common::Array<byte> bytes;
		if (path.empty() || !QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return;

		const QuickTime::Version releases[] = {QuickTime::kVersion2_01, QuickTime::kVersion2_12, QuickTime::kVersion3_0,
				QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			QuickTimeMusicMidiDeviceTest::RecordingDriver driver;
			QuickTimeMusicMidiDeviceTest::Rig rig(releases[r], &driver);
			QuickTime::Movie *movie = rig.open(bytes);
			TSM_ASSERT_EQUALS(releases[r], movie != nullptr, true);
			if (!movie)
				continue;

			driver.setClock(&rig.clock, rig.clock.millis());
			movie->start();

			for (uint step = 0; step < 400; step++) {
				rig.clock.advance(10);
				rig.runtime()->task();
			}

			Common::String message = Common::String::format("release %d: %u program changes, %u notes, first note at %u ms", (int)releases[r],
					driver.programs, driver.notes, driver.firstNote);
			TSM_ASSERT(message.c_str(), driver.programs > 0 && driver.notes > 0);
			TSM_ASSERT(message.c_str(), driver.firstNote < 2000);
		}
	}

	// The same with the movie started and its controller pressed as a host does: a stopped movie
	// that is started again sends its notes again
	void testMovieFileSendsAgainAfterAStop() {
		using namespace QuickTimeMusicMidiDeviceTest;

		const Common::String path = moviePath();
		Common::Array<byte> bytes;
		if (path.empty() || !QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return;

		const QuickTime::Version releases[] = {QuickTime::kVersion2_01, QuickTime::kVersion2_12};

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			QuickTimeMusicMidiDeviceTest::RecordingDriver driver;
			QuickTimeMusicMidiDeviceTest::Rig rig(releases[r], &driver);
			QuickTime::Movie *movie = rig.open(bytes);
			if (!movie)
				continue;

			driver.setClock(&rig.clock, rig.clock.millis());
			movie->start();

			for (uint step = 0; step < 100; step++) {
				rig.clock.advance(10);
				rig.runtime()->task();
			}

			movie->stop();
			const uint before = driver.notes;
			movie->setCurrentTime(0);
			movie->start();

			for (uint step = 0; step < 100; step++) {
				rig.clock.advance(10);
				rig.runtime()->task();
			}

			TSM_ASSERT(releases[r], driver.notes > before);
		}
	}

	// Without a device the movie plays to its end and nothing breaks
	void testMovieFileWithoutDevice() {
		using namespace QuickTimeMusicMidiDeviceTest;

		const Common::String path = moviePath();
		Common::Array<byte> bytes;
		if (path.empty() || !QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return;

		QuickTimeMusicMidiDeviceTest::Rig rig(QuickTime::kVersion2_12, nullptr);
		QuickTime::Movie *movie = rig.open(bytes);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setCurrentTime(movie->duration() - movie->timeScale());
		movie->start();

		for (uint step = 0; step < 300 && !movie->isDone(); step++) {
			rig.clock.advance(10);
			rig.runtime()->task();
		}

		TS_ASSERT(movie->isDone());
	}

	// The output that wraps a device passes the messages on
	void testOutputPassesMessages() {
		QuickTimeMusicMidiDeviceTest::RecordingDriver driver;
		QuickTime::MidiDriverOutput output(&driver);
		static const byte kData[] = {0x7E, 0x7F};

		output.send(0x007F3C90);
		output.send(0x0000C0);
		output.sysEx(kData, sizeof(kData));
		TS_ASSERT_EQUALS(driver.messages, 2u);
		TS_ASSERT_EQUALS(driver.notes, 1u);
		TS_ASSERT_EQUALS(driver.programs, 1u);
		TS_ASSERT_EQUALS(driver.sysExes, 1u);
	}
};
