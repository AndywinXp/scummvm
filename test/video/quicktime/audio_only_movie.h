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

#include "audio/mixer_intern.h"
#include "backends/mixer/mixer.h"
#include "common/fs.h"

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/decoder.h"
#include "video/quicktime/modern/bank_locator.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/runtime.h"

// A movie that has no picture and one music track: it opens, shows its controller bar, can be
// moved to another time, ends, and plays its notes on the instrument bank of the release. The
// movie is QUENTIN_MIDI.MOV of the folder named by QUICKTIME_REAL_MOVIES, and the same music cut
// to twenty seconds in QUICKTIME_TEST_MOVIES; the banks are QUICKTIME_MUSIC_BANK_SSAI (the file of
// QuickTime 3.0 and 4.1.2, or its folder) and QUICKTIME_MUSIC_BANK (the file of QuickTime 5.0.2, or
// its folder), with the tables of the synthesizer in the resource pack QUICKTIME_RESOURCE_PACK.
// Without the data the tests pass at once.

namespace QuickTimeAudioOnlyMovieTest {

const QuickTime::OSType kMusicType = MKTAG('m', 'u', 's', 'i');

class MixerManagerOfTheTest : public MixerManager {
public:
	void init() override {
		_mixer = new Audio::MixerImpl(22050, true, 1024);
		_mixer->setReady(true);
	}
	void suspendAudio() override {}
	int resumeAudio() override { return 0; }
	bool isNullDevice() const override { return true; }
};

// The system of the movie tests, with a mixer for the decoder
class SystemWithMixer : public QuickTimeVrGlueTest::GlueSystem {
public:
	void setUpMixer() {
		_mixerManager = new MixerManagerOfTheTest();
		_mixerManager->init();
	}
};

class World {
public:
	World() {
		SystemWithMixer *system = new SystemWithMixer();
		g_system = system;
		system->setUpMixer();
	}

	~World() {
		g_system->destroy();
		g_system = nullptr;
	}
};

inline const QuickTime::Version *releases() {
	static const QuickTime::Version kReleases[] = {QuickTime::kVersion2_01, QuickTime::kVersion2_12, QuickTime::kVersion3_0,
			QuickTime::kVersion4_12, QuickTime::kVersion5_02};
	return kReleases;
}

inline Common::String environment(const char *name) {
	const char *value = getenv(name);
	return value ? Common::String(value) : Common::String();
}

inline bool hasPixels(const Graphics::Surface *surface) {
	return surface && surface->w > 0 && surface->h > 0 && surface->getPixels() != nullptr;
}

// The movies to try: the whole one and the cut one, whichever are there
inline Common::Array<Common::String> moviePaths() {
	Common::Array<Common::String> paths;
	const Common::String real = environment("QUICKTIME_REAL_MOVIES");
	const Common::String cut = environment("QUICKTIME_TEST_MOVIES");

	if (!real.empty())
		paths.push_back(real + "/QUENTIN_MIDI.MOV");

	if (!cut.empty())
		paths.push_back(cut + "/handlers/music_only_from_quentin.mov");

	return paths;
}

// A bank file or the folder that holds it
inline Common::String bankFolder(const char *variable) {
	const Common::String path = environment(variable);
	if (path.empty())
		return path;

	Common::FSNode node((Common::Path(path)));
	return node.isDirectory() ? path : node.getParent().getPath().toString();
}

// A runtime with a mixer and the instrument bank of a folder, a clock that the test turns and the
// movie opened from a file
class MusicRig {
public:
	MusicRig(QuickTime::Version version, const Common::String &bank, QuickTime::ResourcePack *resources) : _mixer(44100, true, 1024), _movie(nullptr) {
		_mixer.setReady(true);
		_options.timeSource = &clock;
		_options.mixer = &_mixer;
		_options.resources = resources;
		_options.moviePath = Common::Path(bank);
		_runtime.reset(QuickTime::Runtime::create(version, _options));
	}

	QuickTime::Movie *open(const Common::String &path) {
		Common::Array<byte> bytes;
		if (!_runtime || !QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return nullptr;

		_bytes = bytes;
		_movie = _runtime->openMovie(new Common::MemoryReadStream(_bytes.data(), _bytes.size()), DisposeAfterUse::YES);
		return _movie;
	}

	~MusicRig() {
		if (_runtime && _movie)
			_runtime->closeMovie(_movie);
	}

	QuickTime::Runtime *runtime() { return _runtime.get(); }
	Audio::MixerImpl &mixer() { return _mixer; }

	QuickTimeVrGlueTest::ManualClock clock;

private:
	Audio::MixerImpl _mixer;
	QuickTime::Options _options;
	Common::ScopedPtr<QuickTime::Runtime> _runtime;
	Common::Array<byte> _bytes;
	QuickTime::Movie *_movie;
};

} // End of namespace QuickTimeAudioOnlyMovieTest

class QuickTimeAudioOnlyMovieTestSuite : public CxxTest::TestSuite {
	QuickTimeAudioOnlyMovieTest::World *_world;

public:
	void setUp() { _world = new QuickTimeAudioOnlyMovieTest::World(); }
	void tearDown() { delete _world; }

	// The movie opens at every release that has the music, with an empty box and the one track
	void testTheMovieOpensWithNoPicture() {
		using namespace QuickTimeAudioOnlyMovieTest;

		const Common::Array<Common::String> paths = moviePaths();
		for (uint p = 0; p < paths.size(); p++) {
			for (uint r = 0; r < 5; r++) {
				QuickTimeVrGlueTest::Rig rig(releases()[r]);
				QuickTime::Movie *movie = rig.open(readFile(paths[p]));
				TSM_ASSERT(paths[p].c_str(), movie != nullptr);
				if (!movie)
					continue;

				TS_ASSERT(movie->box().isEmpty());
				TS_ASSERT_EQUALS(movie->trackCount(), 1u);
				TS_ASSERT_EQUALS(movie->track(0)->mediaType(), kMusicType);
				TS_ASSERT(movie->duration() > 0);
			}
		}
	}

	// The decoder takes it as a video with no picture that lasts as long as the music
	void testTheDecoderLoadsIt() {
		using namespace QuickTimeAudioOnlyMovieTest;

		const Common::Array<Common::String> paths = moviePaths();
		for (uint p = 0; p < paths.size(); p++) {
			for (uint r = 0; r < 5; r++) {
				QuickTime::Options options;
				options.display = QuickTime::DisplayModel::forDepth(32);
				Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(releases()[r], options));
				const Common::Array<byte> bytes = readFile(paths[p]);
				QuickTime::Decoder decoder(runtime.get());

				TSM_ASSERT(paths[p].c_str(), decoder.loadStream(new Common::MemoryReadStream(bytes.data(), bytes.size())));
				TS_ASSERT(decoder.isVideoLoaded());
				TS_ASSERT_EQUALS(decoder.getWidth(), 0);
				TS_ASSERT_EQUALS(decoder.getFrameCount(), 0u);
				TS_ASSERT(decoder.movie() != nullptr);

				if (decoder.movie()) {
					TS_ASSERT_EQUALS(decoder.getDuration().msecs(), (int)((int64)decoder.movie()->duration() * 1000 / decoder.movie()->timeScale()));
					TS_ASSERT(decoder.seek(Audio::Timestamp(5000, 1000)));
					TS_ASSERT_EQUALS(decoder.movie()->getCurrentTime(), 5 * decoder.movie()->timeScale());
				}
			}
		}
	}

	// QuickTime 1.1 does not open it, as the original
	void testQuickTime11DoesNotOpenIt() {
		using namespace QuickTimeAudioOnlyMovieTest;

		const Common::Array<Common::String> paths = moviePaths();
		for (uint p = 0; p < paths.size(); p++) {
			QuickTimeVrGlueTest::Rig rig(QuickTime::kVersion1_1);
			TS_ASSERT(rig.open(readFile(paths[p])) == nullptr);
		}
	}

	// The controller is the only thing that draws: a bar when it is shown, no pixels when it is not
	void testOnlyTheControllerDraws() {
		using namespace QuickTimeAudioOnlyMovieTest;

		const Common::Array<Common::String> paths = moviePaths();
		for (uint p = 0; p < paths.size(); p++) {
			for (uint r = 0; r < 5; r++) {
				QuickTimeVrGlueTest::Rig rig(releases()[r]);
				QuickTime::Movie *movie = rig.open(readFile(paths[p]));
				if (!movie)
					continue;

				movie->setControllerVisible(false);
				TS_ASSERT(!hasPixels(movie->render()));

				movie->setControllerVisible(true);
				const Graphics::Surface *bar = movie->render();
				TS_ASSERT(hasPixels(bar));
				TS_ASSERT_EQUALS(bar ? bar->w : 0, movie->controllerRect().width());
				TS_ASSERT_EQUALS(bar ? bar->h : 0, movie->controllerRect().height());
				TS_ASSERT(movie->controllerRect().width() >= 100);

				// It goes on drawing the bar while the movie plays
				movie->setActive(true);
				movie->start();
				for (uint step = 0; step < 20; step++) {
					rig.clock.advance(100);
					rig.runtime()->task();
					if (movie->needsRender())
						TS_ASSERT(hasPixels(movie->render()));
				}
			}
		}
	}

	// The movie moves to another time, plays to its end and says so
	void testSeekAndEnd() {
		using namespace QuickTimeAudioOnlyMovieTest;

		const Common::Array<Common::String> paths = moviePaths();
		for (uint p = 0; p < paths.size(); p++) {
			for (uint r = 0; r < 5; r++) {
				QuickTimeVrGlueTest::Rig rig(releases()[r]);
				QuickTime::Movie *movie = rig.open(readFile(paths[p]));
				if (!movie)
					continue;

				const QuickTime::TimeValue duration = movie->duration();
				movie->setActive(true);
				TS_ASSERT(!movie->isDone());

				movie->setCurrentTime(duration / 2);
				TS_ASSERT_EQUALS(movie->getCurrentTime(), duration / 2);

				movie->start();
				uint steps = 0;
				while (!movie->isDone() && steps < 3000) {
					rig.clock.advance(100);
					rig.runtime()->task();
					steps++;
				}

				TS_ASSERT(movie->isDone());
				TS_ASSERT_EQUALS(movie->getCurrentTime(), duration);

				// The half that was left is what the clock went through
				const int64 left = (duration - duration / 2) * 1000 / movie->timeScale();
				TS_ASSERT(ABS((int64)steps * 100 - left) <= 200);

				movie->setCurrentTime(0);
				TS_ASSERT(!movie->isDone());
			}
		}
	}

	// The notes of the first seconds are heard on the bank of the release
	void testTheNotesAreHeard() {
		using namespace QuickTimeAudioOnlyMovieTest;

		const Common::Array<Common::String> paths = moviePaths();
		const Common::String pack = environment("QUICKTIME_RESOURCE_PACK");
		if (paths.empty() || pack.empty())
			return;

		Common::Array<byte> packBytes;
		TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(pack, packBytes));
		Common::MemoryReadStream packStream(packBytes.data(), packBytes.size());
		Common::ScopedPtr<QuickTime::ResourcePack> resources(QuickTime::ResourcePack::open(packStream));
		TS_ASSERT(resources.get() != nullptr);
		if (!resources)
			return;

		const struct {
			QuickTime::Version version;
			const char *variable;
		} banks[] = {{QuickTime::kVersion3_0, "QUICKTIME_MUSIC_BANK_SSAI"}, {QuickTime::kVersion4_12, "QUICKTIME_MUSIC_BANK_SSAI"},
				{QuickTime::kVersion5_02, "QUICKTIME_MUSIC_BANK"}};

		for (uint b = 0; b < ARRAYSIZE(banks); b++) {
			const Common::String folder = bankFolder(banks[b].variable);
			if (folder.empty())
				continue;

			// The file of the folder is the kind of bank that the release plays
			Common::FSNode file = Common::FSNode(Common::Path(folder)).getChild("QuickTimeMusicalInstruments.qtx");
			Common::ScopedPtr<Common::SeekableReadStream> bankStream(file.createReadStream());
			TS_ASSERT(bankStream.get() != nullptr);
			if (!bankStream)
				continue;

			TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(*bankStream), QuickTimeModern::bankKindForRelease(banks[b].version));

			MusicRig rig(banks[b].version, folder, resources.get());
			QuickTime::Movie *movie = rig.open(paths[0]);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			movie->setActive(true);
			movie->start();

			// Five seconds in steps of a tenth, the mixer read for the same time after every step
			const uint frames = 4410;
			Common::Array<byte> block(frames * 4);
			uint nonZero = 0;
			int peak = 0;

			for (uint step = 0; step < 50; step++) {
				rig.clock.advance(100);
				rig.runtime()->task();
				rig.mixer().mixCallback(block.data(), block.size());

				const int16 *samples = reinterpret_cast<const int16 *>(block.data());
				for (uint i = 0; i < frames * 2; i++) {
					if (samples[i] != 0)
						nonZero++;

					peak = MAX<int>(peak, ABS((int)samples[i]));
				}
			}

			Common::String message = Common::String::format("release %d: %u samples that are not zero, peak %d", (int)banks[b].version, nonZero, peak);
			TSM_ASSERT(message.c_str(), nonZero > 1000 && peak > 100);
		}
	}

private:
	static Common::Array<byte> readFile(const Common::String &path) {
		Common::Array<byte> bytes;
		QuickTimeAtomsFiles::readWholeFile(path, bytes);
		return bytes;
	}
};
