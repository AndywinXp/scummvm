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

#include "audio/mixer.h"
#include "audio/mixer_intern.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_sound_support.h"

// The sound of a movie as a host with its own loop plays it: the stream of the movie is given to a
// real mixer once, the movie is tasked every 5 ms and the device takes blocks of frames from the
// mixer when it has played the ones before. The movies are a ramp (the sample of frame n is 1000 +
// n / 16), so what is heard says where in the media it comes from.

class QuickTimeModernSoundHostTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSoundTest::SoundSpec SoundSpec;
	typedef QuickTimeTestAtoms::EditSpec EditSpec;

	static const QuickTime::Version k30 = QuickTime::kVersion3_0;
	static const QuickTime::Version k412 = QuickTime::kVersion4_12;
	static const QuickTime::Version k502 = QuickTime::kVersion5_02;

	// The rate of the sound hardware of a release: the movies are at it, so that nothing is
	// converted
	static uint32 deviceRate(QuickTime::Version version) {
		return version == k30 ? 22050 : 44100;
	}

	static QuickTimeModernSoundTest::Bytes rampMovie(uint32 rate, uint32 seconds) {
		SoundSpec spec;
		spec.format = "twos";
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = rate;
		spec.frames = rate * seconds;
		spec.framesPerChunk = rate / 4;
		spec.chunkBytes = spec.framesPerChunk * 2;
		for (uint32 i = 0; i < spec.frames; i++) {
			const int16 value = (int16)(1000 + i / 16);
			spec.data.push_back((byte)((value >> 8) & 0xFF));
			spec.data.push_back((byte)(value & 0xFF));
		}

		return QuickTimeModernSoundTest::soundMovie(spec);
	}

	class Host {
	public:
		Host(QuickTime::Version version, uint32 blockFrames) : rig(version), movie(nullptr), _rate(deviceRate(version)), _block(blockFrames),
				_mixer(deviceRate(version), true, 1024), _nextBlockAt(0), _deviceFrames(0), _carry(0) {
			_mixer.setReady(true);
		}

		~Host() {
			_mixer.stopHandle(_handle);
		}

		bool open(const QuickTimeModernSoundTest::Bytes &file) {
			movie = rig.openFile(file);
			if (!movie)
				return false;

			Audio::AudioStream *stream = movie->audioStream();
			if (!stream)
				return false;

			_mixer.playStream(Audio::Mixer::kPlainSoundType, &_handle, stream, -1, Audio::Mixer::kMaxChannelVolume, 0, DisposeAfterUse::NO, false, false);
			return true;
		}

		void start(QuickTime::Fixed rate) {
			movie->setActive(true);
			movie->setRate(rate);
		}

		void run(uint ms) {
			for (uint done = 0; done < ms; done += 5) {
				rig.runtime().taskMovie(movie);

				_carry += _rate * 5.0 / 1000.0;
				const uint frames = (uint)_carry;
				_carry -= frames;
				_deviceFrames += frames;
				while (_nextBlockAt <= _deviceFrames) {
					Common::Array<int16> block;
					block.resize(_block * 2);
					_mixer.mixCallback((byte *)block.data(), _block * 4);
					for (uint i = 0; i < _block; i++)
						heard.push_back(block[2 * i]);

					_nextBlockAt += _block;
				}

				rig.clock.advance(5);
			}
		}

		QuickTimeModernMovieTest::Rig rig;
		QuickTimeModern::ModernMovie *movie;
		Common::Array<int16> heard;   // the left side of what the device took

	private:
		uint32 _rate;
		uint32 _block;
		Audio::MixerImpl _mixer;
		Audio::SoundHandle _handle;
		uint64 _nextBlockAt;
		uint64 _deviceFrames;
		double _carry;
	};

	// The position of the media in frames that a value of the ramp says, -1 for silence
	static int64 positionOf(int16 value) {
		return value >= 600 && value < 30000 ? (int64)(value - 1000) * 16 : -1;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_sound_goes_forward_back_to_the_start_and_forward_again_through_the_mixer() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		for (int v = 0; v < 3; v++) {
			const uint32 rate = deviceRate(versions[v]);
			Host host(versions[v], 1024);
			TS_ASSERT(host.open(rampMovie(rate, 6)));
			host.start(0x10000);
			host.run(600);
			host.movie->setRate(-0x10000);
			host.run(1200);
			host.movie->setRate(0x10000);
			host.run(600);

			const uint step = rate / 20;
			int64 first = -1;
			int64 turn = -1;
			int64 last = -1;
			uint rises = 0;
			uint falls = 0;
			for (uint i = 0; i + step < host.heard.size(); i += step) {
				const int64 a = positionOf(host.heard[i]);
				const int64 b = positionOf(host.heard[i + step]);
				if (a < 0 || b < 0)
					continue;

				if (first < 0)
					first = a;

				if (b > a + (int64)rate / 100)
					rises++;
				else if (b < a - (int64)rate / 100)
					falls++;

				if (turn < 0 || a > turn)
					turn = a;

				last = b;
			}

			TS_ASSERT(first >= 0 && first < (int64)rate / 10);
			TS_ASSERT(turn > (int64)rate / 2);
			TS_ASSERT(falls > 5);
			TS_ASSERT(rises > 10);
			TS_ASSERT(last > (int64)rate / 4);
		}
	}

	void test_a_seek_while_playing_is_heard_as_the_same_point_played_from_a_stop() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		const uint blocks[2] = {1024, 4096};
		for (int v = 0; v < 3; v++) {
			for (int b = 0; b < 2; b++) {
				const uint32 rate = deviceRate(versions[v]);

				Host seeking(versions[v], blocks[b]);
				TS_ASSERT(seeking.open(rampMovie(rate, 8)));
				seeking.start(0x10000);
				seeking.run(300);
				const uint seekAt = seeking.heard.size();
				seeking.movie->setCurrentTime(3000);
				seeking.run(600);

				Host fresh(versions[v], blocks[b]);
				TS_ASSERT(fresh.open(rampMovie(rate, 8)));
				fresh.movie->setCurrentTime(3000);
				fresh.start(0x10000);
				fresh.run(600);

				// after the seek the sound is the one that a movie started at that time plays, up
				// to the cut of the block that the seek came in
				uint a = seekAt;
				while (a < seeking.heard.size() && positionOf(seeking.heard[a]) < (int64)rate * 4 / 5)
					a++;

				uint f = 0;
				while (f < fresh.heard.size() && positionOf(fresh.heard[f]) < (int64)rate * 4 / 5)
					f++;

				TS_ASSERT(a < seeking.heard.size() && f < fresh.heard.size());
				uint compared = 0;
				for (; a + compared < seeking.heard.size() && f + compared < fresh.heard.size() && compared < rate / 4; compared++) {
					if (seeking.heard[a + compared] != fresh.heard[f + compared]) {
						TS_FAIL(Common::String::format("release %d, block %u, frame %u differs", v, blocks[b], compared).c_str());
						break;
					}
				}

				TS_ASSERT(compared >= rate / 4);
			}
		}
	}

	void test_the_same_point_played_twice_is_heard_twice_alike() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		for (int v = 0; v < 3; v++) {
			const uint32 rate = deviceRate(versions[v]);
			Host host(versions[v], 2048);
			TS_ASSERT(host.open(rampMovie(rate, 8)));
			host.movie->setCurrentTime(2400);
			host.start(0x10000);
			host.run(400);
			host.movie->setRate(0);
			host.run(200);
			const uint second = host.heard.size();
			host.movie->setCurrentTime(2400);
			host.movie->setRate(0x10000);
			host.run(400);

			uint a = 0;
			while (a < second && positionOf(host.heard[a]) < (int64)rate * 4 + (int64)rate / 10)
				a++;

			uint b = second;
			while (b < host.heard.size() && positionOf(host.heard[b]) < (int64)rate * 4 + (int64)rate / 10)
				b++;

			TS_ASSERT(a < second && b < host.heard.size());
			uint compared = 0;
			for (; a + compared < second && b + compared < host.heard.size() && compared < rate / 10; compared++) {
				if (host.heard[a + compared] != host.heard[b + compared]) {
					TS_FAIL(Common::String::format("release %d, frame %u differs", v, compared).c_str());
					break;
				}
			}

			TS_ASSERT(compared >= rate / 10);
		}
	}

	// What the host hears of a movie that goes through some rates, 500 ms at each: from the first
	// sound to the last it is a ramp that goes on, a gap is a zero and a repeat or a skip is a step
	// of more than a few units (a unit is 16 frames of the media). The steps that the sound takes
	// from one frame to the next are checked against `largestStep`; the length of the media that
	// was played is in frames of the media.
	static void playThrough(QuickTime::Version version, uint block, const QuickTime::Fixed *rates, uint count, int largestStep, int64 playedFrom,
			int64 playedTo) {
		const uint32 rate = deviceRate(version);
		Host host(version, block);
		TS_ASSERT(host.open(rampMovie(rate, 6)));
		for (uint i = 0; i < count; i++) {
			if (i == 0)
				host.start(rates[i]);
			else
				host.movie->setRate(rates[i]);

			host.run(500);
		}

		uint first = 0;
		while (first < host.heard.size() && host.heard[first] == 0)
			first++;

		TS_ASSERT(first < host.heard.size() / 2);
		int largest = 0;
		uint zeros = 0;
		for (uint i = first + 1; i < host.heard.size(); i++) {
			largest = MAX<int>(largest, ABS((int)host.heard[i] - (int)host.heard[i - 1]));
			if (host.heard[i] == 0)
				zeros++;
		}

		TS_ASSERT_EQUALS(zeros, 0u);
		TS_ASSERT(largest <= largestStep);

		const int64 played = (int64)(host.heard[host.heard.size() - 1] - 1000) * 16;
		TS_ASSERT(played > (int64)rate * playedFrom / 100 && played < (int64)rate * playedTo / 100);
	}

	void test_a_rate_that_goes_up_in_the_same_direction_goes_on_without_a_gap_a_repeat_or_a_skip() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		const QuickTime::Fixed rates[3] = {0x10000, 0x18000, 0x20000};
		for (int v = 0; v < 3; v++) {
			playThrough(versions[v], 1024, rates, 3, 3, 215, 245);
			playThrough(versions[v], 4096, rates, 3, 3, 215, 255);
		}
	}

	void test_a_rate_that_goes_down_in_the_same_direction_goes_on_without_a_gap() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		const QuickTime::Fixed rates[3] = {0x20000, 0x10000, 0x8000};

		// At 3.0 the interpolation keeps the frame and the fraction of the last time it ran: one
		// frame at the change to the slow rate is off
		for (int v = 0; v < 3; v++) {
			playThrough(versions[v], 1024, rates, 3, v == 0 ? 64 : 24, 170, 200);
			playThrough(versions[v], 4096, rates, 3, v == 0 ? 64 : 24, 170, 210);
		}
	}

	void test_a_loop_goes_on_across_its_end_without_a_gap_in_what_the_mixer_hands_out() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		const uint blocks[3] = {512, 1024, 4096};
		for (int v = 0; v < 3; v++) {
			for (int b = 0; b < 3; b++) {
				const uint32 rate = deviceRate(versions[v]);
				Host host(versions[v], blocks[b]);
				TS_ASSERT(host.open(rampMovie(rate, 3)));
				host.movie->setLoop(QuickTime::kLoopNormal);
				host.movie->setCurrentTime(1500);
				host.start(0x10000);
				host.run(2200);

				// the media position drops back near the start once, and nothing is silent from the
				// first sound to the last
				uint turns = 0;
				uint silent = 0;
				bool sounding = false;
				for (uint i = 1; i < host.heard.size(); i++) {
					const int64 a = positionOf(host.heard[i - 1]);
					const int64 c = positionOf(host.heard[i]);
					if (c < 0 && sounding && i + 4096 < host.heard.size())
						silent++;

					if (c >= 0)
						sounding = true;

					if (a > (int64)rate * 2 && c >= 0 && c < (int64)rate / 4)
						turns++;
				}

				TS_ASSERT_EQUALS(turns, 1u);
				TS_ASSERT_EQUALS(silent, 0u);
			}
		}
	}

	void test_a_seek_in_a_loop_does_not_play_what_was_prepared_across_its_end() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		for (int v = 0; v < 3; v++) {
			const uint32 rate = deviceRate(versions[v]);
			Host host(versions[v], 1024);
			TS_ASSERT(host.open(rampMovie(rate, 3)));
			host.movie->setLoop(QuickTime::kLoopNormal);
			host.movie->setCurrentTime(1500);
			host.start(0x10000);
			host.run(200);

			// the movie is 0.7 s from its end, so the next turn is queued; a seek to one second
			// leaves that behind
			const uint seekAt = host.heard.size();
			host.movie->setCurrentTime(600);
			host.run(400);

			uint heard = 0;
			for (uint i = seekAt + 4096; i < host.heard.size(); i++) {
				const int64 position = positionOf(host.heard[i]);
				if (position < 0)
					continue;

				heard++;
				TS_ASSERT(position >= (int64)rate * 19 / 20 && position < (int64)rate * 17 / 10);
			}

			TS_ASSERT(heard > rate / 10);
		}
	}

	void test_the_movie_keeps_the_time_of_the_host_while_the_mixer_takes_blocks() {
		const QuickTime::Version versions[3] = {k30, k412, k502};
		const uint blocks[4] = {256, 1024, 4096, 8192};
		for (int v = 0; v < 3; v++) {
			for (int b = 0; b < 4; b++) {
				const uint32 rate = deviceRate(versions[v]);
				Host host(versions[v], blocks[b]);
				TS_ASSERT(host.open(rampMovie(rate, 12)));
				host.start(0x10000);
				host.run(10000);

				// 10 seconds are 6000 ticks of the movie
				const QuickTime::TimeValue time = host.movie->getCurrentTime();
				TS_ASSERT(time > 6000 - 12 && time < 6000 + 12);
			}
		}
	}
};
