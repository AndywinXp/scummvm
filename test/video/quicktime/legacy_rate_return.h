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
#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "common/array.h"
#include "common/memstream.h"
#include "common/str.h"
#include "common/system.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/legacy_sound_host.h"
#include "video/quicktime/display.h"
#include "video/quicktime/runtime.h"

// Reaches the graphics manager of the null system of the tests: Cinepak asks the screen format of
// the system when it is created
class QuickTimeLegacyRateReturnGraphicsSlot : public ModularGraphicsBackend {
public:
	static GraphicsManager *&slot(ModularGraphicsBackend *backend) { return backend->*(&QuickTimeLegacyRateReturnGraphicsSlot::_graphicsManager); }
};

// Plays a sine tone with a manual clock and pulls the sound as a mixer does: after the rate goes to
// another value and back to 1 (or to another value and back), the pitch of what comes out of the
// movie must be the one of the rate at once.
class QuickTimeLegacyRateReturnTestSuite : public CxxTest::TestSuite {
	class Clock : public QuickTime::Clock {
	public:
		Clock() : _now(100000) {}
		uint32 millis() override { return _now; }
		void advance(uint32 ms) { _now += ms; }

	private:
		uint32 _now;
	};

	// Zero crossings per second of the mono sound pulled while the clock runs for the given time
	static int crossings(QuickTime::Runtime *runtime, QuickTime::Movie *movie, Clock &clock, uint32 milliseconds) {
		Audio::AudioStream *audio = movie->audioStream();
		const uint32 rate = audio->getRate();
		const uint32 block = rate / 200;
		int16 buffer[4096];
		int count = 0;
		uint32 frames = 0;
		int last = 0;
		for (uint32 t = 0; t < milliseconds; t += 5) {
			clock.advance(5);
			runtime->task();
			if (movie->needsRender())
				movie->render();

			const int got = audio->readBuffer(buffer, MIN<uint32>(block, 4096));
			for (int i = 0; i < got; i++) {
				if ((buffer[i] < 0) != (last < 0) && buffer[i] != 0)
					count++;
				if (buffer[i] != 0)
					last = buffer[i];
			}
			frames += got;
		}

		return frames ? (int)((int64)count * rate / frames) : 0;
	}

	void sequence(QuickTime::Version version, int first, int second, int third) {
		QuickTimeSoundTest::SoundMovieSpec spec;
		spec.rate = 22050;
		spec.frames = 22050 * 30;
		for (uint i = 0; i < spec.frames; i++) {
			const int16 value = (int16)(12000.0 * sin(2.0 * 3.14159265358979 * (double)(i % 50) / 50.0));
			spec.data.push_back((byte)(value >> 8));
			spec.data.push_back((byte)value);
		}

		const QuickTimeSoundTest::Bytes bytes = QuickTimeSoundTest::buildSoundMovie(spec);

		Clock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		options.display = QuickTime::DisplayModel::forDepth(32);
		QuickTime::Runtime *runtime = QuickTime::Runtime::create(version, options);
		TS_ASSERT(runtime != nullptr);
		if (!runtime)
			return;

		byte *copy = (byte *)malloc(bytes.size());
		memcpy(copy, bytes.data(), bytes.size());
		QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(copy, bytes.size(), DisposeAfterUse::YES), DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);
		if (!movie) {
			delete runtime;
			return;
		}

		// the sound that was prepared before a change is played first: only the end of every
		// stretch is measured
		movie->setActive(true);
		movie->setRate(first);
		crossings(runtime, movie, clock, 500);
		const int a = crossings(runtime, movie, clock, 300);
		movie->setRate(second);
		crossings(runtime, movie, clock, 500);
		const int b = crossings(runtime, movie, clock, 300);
		movie->setRate(third);
		crossings(runtime, movie, clock, 500);
		const int c = crossings(runtime, movie, clock, 300);
		// the tone has 882 crossings a second at rate 1
		TS_ASSERT_LESS_THAN(abs(a - (int)((int64)882 * first / 65536)) * 20, a);
		TS_ASSERT_LESS_THAN(abs(b - (int)((int64)882 * second / 65536)) * 20, b);
		TS_ASSERT_LESS_THAN(abs(c - (int)((int64)882 * third / 65536)) * 20, c);

		runtime->closeMovie(movie);
		delete runtime;
	}

public:
	void test_rate_returns_to_one() {
		Common::install_null_g_system();
		NullGraphicsManager *graphics = new NullGraphicsManager();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		graphics->initSize(16, 16, &format);
		QuickTimeLegacyRateReturnGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = graphics;

		const QuickTime::Version releases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			sequence(releases[r], 0x10000, 0x8000, 0x10000);
			sequence(releases[r], 0x20000, 0x10000, 0x20000);
			sequence(releases[r], 0x8000, 0x20000, 0x8000);
			sequence(releases[r], 0x10000, 0x20000, 0x10000);
		}

		QuickTimeLegacyRateReturnGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = nullptr;
		delete graphics;
		Common::uninstall_null_g_system();
	}
};
