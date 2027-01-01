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

#include "common/array.h"
#include "common/memstream.h"
#include "common/ptr.h"

#include "test/video/quicktime/legacy_sound_host.h"
#include "test/video/quicktime/legacy_video_support.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"

namespace QuickTimeLegacySoundCatchUpTest {

class TurnHost : public QuickTimeLegacyVideoTest::Host {
public:
	explicit TurnHost(QuickTime::Version version) : Host(version, 32), codec(nullptr) {}

	void updateSound() override { turns.push_back(codec->calls.size()); }

	const QuickTimeLegacyVideoTest::FakeCodec *codec;
	Common::Array<uint> turns;
};

/**
 * The video player of a movie of twelve samples (key frames 1, 6 and 11) of 40
 * ticks each, and its host.
 */
class Rig {
public:
	explicit Rig(QuickTime::Version version) : movie(build().build(), version), host(version), video(nullptr) {
		host.codec = &codec;
		host.components().registerComponent(QuickTime::ComponentDescription(QuickTime::kDecompressorComponentType, MKTAG('t', 's', 't', '1'), 0),
				QuickTime::ComponentInfo(), &codec);
		host.setStream(movie.stream());
		host.setBox(Common::Rect(16, 12));
		if (movie.ok())
			video = new QuickTimeLegacy::VideoMedia(host, movie.info(), movie.track());

		if (video)
			video->setBox(Common::Rect(16, 12));
	}

	~Rig() {
		delete video;
	}

	void at(QuickTime::TimeValue time) {
		host.setTime(time);
		video->update();
	}

	static QuickTimeLegacyVideoTest::MovieBuilder build() {
		QuickTimeLegacyVideoTest::MovieBuilder builder;
		builder.addDescription("tst1", 8);
		for (uint i = 0; i < 12; i++)
			builder.addSample(i % 5 == 0 ? 'K' : 'D', 1, 1, i % 5 == 0);

		return builder;
	}

	QuickTimeLegacyVideoTest::LoadedMovie movie;
	TurnHost host;
	QuickTimeLegacyVideoTest::FakeCodec codec;
	QuickTimeLegacy::VideoMedia *video;
};

} // End of namespace QuickTimeLegacySoundCatchUpTest

class QuickTimeLegacySoundCatchUpTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeSoundTest::Bytes Bytes;

	static Bytes soundMovie(uint seconds) {
		QuickTimeSoundTest::SoundMovieSpec spec;
		spec.format = "twos";
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = 22050;
		spec.frames = 22050 * seconds;
		spec.framesPerChunk = 2205;
		spec.data.resize(spec.frames * 2);
		return QuickTimeSoundTest::buildSoundMovie(spec);
	}

public:
	void test_the_sound_gets_a_turn_after_every_sample_the_picture_decodes_to_catch_up() {
		QuickTimeLegacyVideoTest::World world;
		static const QuickTime::Version releases[3] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};

		for (uint v = 0; v < 3; v++) {
			QuickTimeLegacySoundCatchUpTest::Rig rig(releases[v]);
			TS_ASSERT(rig.video != nullptr);
			if (!rig.video)
				continue;

			// sample 5 is wanted from the start: 1 to 4 are decoded on the way, the sample that is
			// wanted is not followed by a turn; 1.1 gives none
			const uint turns = v == 0 ? 0 : 4;
			rig.at(160);
			TS_ASSERT_EQUALS(QuickTimeLegacyVideoTest::describeCalls(rig.codec.calls), "1 2 3 4 5*");
			TS_ASSERT_EQUALS(rig.host.turns.size(), turns);
			for (uint i = 0; i < rig.host.turns.size() && i < 4; i++)
				TS_ASSERT_EQUALS(rig.host.turns[i], i + 1);

			// the next sample is decoded alone: no turn
			rig.at(200);
			TS_ASSERT_EQUALS(rig.host.turns.size(), turns);
		}
	}

	void test_the_turn_comes_before_the_picture_gives_up_when_the_next_key_frame_is_due() {
		QuickTimeLegacySoundCatchUpTest::Rig rig(QuickTime::kVersion2_12);
		rig.host.mutableOptions().dropLateFrames = true;
		rig.host.mutableTimeBase().init(600, 480, 0x10000);
		rig.host.mutableTimeBase().setRate(0x10000);
		rig.host.mutableTimeBase().restart(0, 0);
		rig.host.setRate(0x10000);

		rig.at(40);
		TS_ASSERT_EQUALS(rig.host.turns.size(), 1u);

		// frame 5 is wanted while the key frame 6 is due at 333 ms: the clock is past it, so sample
		// 3 is the last one of the call
		rig.host.manualClock().set(400);
		rig.at(160);
		TS_ASSERT_EQUALS(QuickTimeLegacyVideoTest::describeCalls(rig.codec.calls), "1 2* 3");
		TS_ASSERT_EQUALS(rig.host.turns.size(), 2u);
		if (rig.host.turns.size() == 2)
			TS_ASSERT_EQUALS(rig.host.turns[1], 3u);
	}

	void test_a_movie_feeds_its_sound_between_the_samples_of_a_catch_up_from_2_01_on() {
		QuickTimeLegacyVideoTest::World world;
		static const QuickTime::Version releases[3] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		const Bytes file = soundMovie(4);

		for (uint v = 0; v < 3; v++) {
			QuickTimeSoundTest::ManualClock clock;
			QuickTime::Options options;
			options.timeSource = &clock;
			options.display = QuickTime::DisplayModel::forDepth(32);
			Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(releases[v], options));
			Common::MemoryReadStream stream(file.data(), file.size());
			QuickTime::Movie *movie = runtime->openMovie(&stream, DisposeAfterUse::NO);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			QuickTimeLegacy::LegacyMovie *legacy = static_cast<QuickTimeLegacy::LegacyMovie *>(movie);
			QuickTimeLegacy::SoundMedia *sound = nullptr;
			for (uint i = 0; i < legacy->trackCount() && !sound; i++)
				sound = static_cast<QuickTimeLegacy::LegacyTrack *>(legacy->track(i))->sound();

			TS_ASSERT(sound != nullptr);
			if (!sound) {
				runtime->closeMovie(movie);
				continue;
			}

			Common::MemoryWriteStreamDynamic capture(DisposeAfterUse::YES);
			sound->setCapture(&capture);
			movie->setActive(true);
			movie->preroll(0, 0x10000);
			movie->setRate(0x10000);
			runtime->task();

			// no task runs while the clock moves: only the turn that the picture gives can fetch
			// the sound for that time
			clock.advance(300);
			const uint32 before = capture.size();
			legacy->updateSound();
			const uint32 after = capture.size();
			if (releases[v] < QuickTime::kVersion2_01) {
				TS_ASSERT_EQUALS(after, before);
			} else {
				TS_ASSERT(after > before);
			}

			runtime->closeMovie(movie);
		}
	}
};
