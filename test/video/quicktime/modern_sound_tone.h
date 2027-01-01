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

#include "test/system/null_osystem.h"

#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/sound_tone.h"

// The tone controls of a sound channel in 4.1.2 and 5.02: two shelving filters in 14 bit fixed point.
// The vectors were made by running the filters of the original on the same numbers (a linear
// congruential generator, one number for each sample, blocks of at most 2048 frames) and keep the first
// twelve outputs and a hash of all of them.

class QuickTimeModernSoundToneTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::SoundToneFilter SoundToneFilter;
	typedef QuickTimeModern::SoundOutput SoundOutput;
	typedef QuickTimeModern::SoundPiece SoundPiece;

	struct Vector {
		int version;
		int bits;
		int channels;
		uint32 rate16;
		int bass;
		int treble;
		int frames;
		uint32 seed;
		int first[12];
		uint32 hash;
	};

	static uint32 hashOf(uint32 hash, int value) {
		hash ^= (uint32)value & 0xFFFF;
		return hash * 16777619u;
	}

	static SoundPiece piece(const Common::Array<int16> &samples, uint channels, uint rate, uint8 bits = 16) {
		SoundPiece p;
		p.pcm = samples;
		p.channels = (uint16)channels;
		p.rate = rate;
		p.rate16 = rate << 16;
		p.sampleBits = bits;
		return p;
	}

	static Common::Array<int16> noise(uint count, uint32 seed) {
		Common::Array<int16> samples;
		samples.resize(count);
		for (uint i = 0; i < count; i++) {
			seed = seed * 1664525u + 1013904223u;
			samples[i] = (int16)((seed >> 8) & 0xFFFF);
		}

		return samples;
	}

	static Common::Array<int16> pullMono(SoundOutput &output, uint frames) {
		Common::Array<int16> out;
		out.resize(frames * 2);
		const int got = output.readBuffer(out.data(), (int)(frames * 2));
		Common::Array<int16> left;
		for (int i = 0; i < got; i += 2)
			left.push_back(out[i]);

		return left;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_filters_give_what_the_original_gives() {
		static const Vector vectors[] = {
		{412, 16, 1, 2890137600u, 100, -200, 3000, 1, {-24328, -23461, 3148, 19468, -6500, -20787, 18107, 17279, 10770, -17155, 8819, 6471}, 800142702u},
		{502, 16, 1, 1445068800u, -256, 256, 2500, 2, {-31210, -9535, 32767, -19271, -32768, 16824, -29055, 2312, 32767, 16348, 15167, 32767}, 3802540363u},
		{412, 16, 2, 2890137600u, 64, -64, 3000, 3, {-16309, -1610, -21683, 24314, 8624, 26974, 1362, 29737, -19175, 6427, 24663, -13249}, 80957379u},
		{502, 16, 2, 722534400u, -100, 30, 2100, 4, {-11214, 12786, -3217, -8710, -13840, -10356, 25859, -243, -6465, -15300, -27406, 5316}, 2840603677u},
		{412, 8, 1, 1445068800u, 200, 200, 2200, 5, {187, 193, 91, 179, 142, 158, 154, 121, 139, 124, 72, 112}, 3179231114u},
		{502, 8, 2, 524288000u, -50, -250, 2100, 6, {94, 92, 60, 174, 29, 170, 24, 109, 151, 88, 116, 56}, 1875384218u},
		{502, 8, 1, 2890137600u, 0, 128, 1500, 7, {159, 152, 96, 148, 143, 144, 130, 112, 170, 101, 160, 70}, 3095915486u},
		{412, 8, 2, 3145728000u, 256, 0, 2050, 8, {34, 13, 73, 141, 36, 154, 244, 95, 251, 59, 28, 228}, 1116290853u},
		{412, 16, 1, 3145728000u, -8, -8, 2048, 9, {21151, 15673, 22183, 15067, -8815, -1651, 8809, -22423, 8733, 17785, 18932, -26896}, 2325433594u},
		{502, 16, 1, 1458461274u, 33, -17, 700, 10, {27539, -30828, -23012, -17666, 30560, 21460, 29442, 13552, 19932, 1132, 32612, -3186}, 4237767957u},
		};

		for (uint v = 0; v < sizeof(vectors) / sizeof(vectors[0]); v++) {
			const Vector &vector = vectors[v];
			SoundToneFilter filter;
			filter.setVersion((QuickTime::Version)vector.version);
			filter.setControls((int16)vector.bass, (int16)vector.treble);
			filter.startSound(vector.rate16);

			uint32 seed = vector.seed;
			uint32 hash = 2166136261u;
			int done = 0;
			int firstSeen = 0;
			while (done < vector.frames) {
				const int count = MIN<int>(vector.frames - done, 2048);
				Common::Array<int16> in;
				Common::Array<int16> out;
				in.resize(count * vector.channels);
				out.resize(count * vector.channels);
				for (uint i = 0; i < in.size(); i++) {
					seed = seed * 1664525u + 1013904223u;
					in[i] = vector.bits == 8 ? (int16)((seed >> 8) & 0xFF) : (int16)((seed >> 8) & 0xFFFF);
				}

				filter.process(in.data(), out.data(), (uint32)count, (uint8)vector.bits, (uint16)vector.channels);
				for (uint i = 0; i < out.size(); i++) {
					hash = hashOf(hash, out[i]);
					if (firstSeen < 12) {
						TS_ASSERT_EQUALS(out[i], vector.first[firstSeen]);
						firstSeen++;
					}
				}

				done += count;
			}

			TS_ASSERT_EQUALS(hash, vector.hash);
		}
	}

	void test_both_controls_at_zero_switch_the_filter_off() {
		SoundToneFilter filter;
		TS_ASSERT(!filter.isOn());
		filter.setControls(0, 0);
		TS_ASSERT(!filter.isOn());
		filter.setControls(32, 0);
		TS_ASSERT(filter.isOn());
		TS_ASSERT_EQUALS(filter.bassGain(), 1.0f);
		TS_ASSERT_EQUALS(filter.trebleGain(), 0.0f);
		filter.setControls(0, 0);
		TS_ASSERT(!filter.isOn());
	}

	void test_the_gains_are_in_steps_of_one_thirty_second_of_a_decibel() {
		SoundToneFilter filter;
		filter.setControls(-256, 256);
		TS_ASSERT_EQUALS(filter.bassGain(), -8.0f);
		TS_ASSERT_EQUALS(filter.trebleGain(), 8.0f);
		filter.setControls(3, -5);
		TS_ASSERT_EQUALS(filter.bassGain(), 0.09375f);
		TS_ASSERT_EQUALS(filter.trebleGain(), -0.15625f);
	}

	void test_gains_out_of_range_change_only_what_the_original_changes() {
		SoundToneFilter filter;
		filter.setControls(64, 64);
		// a bass out of range leaves both gains
		filter.setControls(300, 32);
		TS_ASSERT_EQUALS(filter.bassGain(), 2.0f);
		TS_ASSERT_EQUALS(filter.trebleGain(), 2.0f);
		// a treble out of range leaves the treble, the bass is set
		filter.setControls(-32, -257);
		TS_ASSERT_EQUALS(filter.bassGain(), -1.0f);
		TS_ASSERT_EQUALS(filter.trebleGain(), 2.0f);
	}

	void test_a_filter_that_is_switched_on_again_starts_clear() {
		SoundToneFilter filter;
		filter.startSound(22050 << 16);
		filter.setControls(200, 200);
		const Common::Array<int16> in = noise(300, 5);
		Common::Array<int16> first;
		Common::Array<int16> again;
		first.resize(300);
		again.resize(300);
		filter.process(in.data(), first.data(), 300, 16, 1);
		filter.setControls(0, 0);
		filter.setControls(200, 200);
		filter.process(in.data(), again.data(), 300, 16, 1);
		for (uint i = 0; i < 300; i++)
			TS_ASSERT_EQUALS(first[i], again[i]);
	}

	void test_the_histories_stay_while_the_gains_change() {
		SoundToneFilter filter;
		filter.startSound(22050 << 16);
		filter.setControls(200, 200);
		const Common::Array<int16> in = noise(600, 9);
		Common::Array<int16> whole;
		whole.resize(600);
		filter.process(in.data(), whole.data(), 600, 16, 1);

		SoundToneFilter split;
		split.startSound(22050 << 16);
		split.setControls(200, 200);
		Common::Array<int16> parts;
		parts.resize(600);
		split.process(in.data(), parts.data(), 250, 16, 1);
		split.process(in.data() + 250, parts.data() + 250, 350, 16, 1);
		for (uint i = 0; i < 600; i++)
			TS_ASSERT_EQUALS(whole[i], parts[i]);
	}

	void test_the_block_is_2048_frames_when_the_filter_is_on_and_follows_the_rate_when_it_is_off() {
		SoundToneFilter filter;
		TS_ASSERT_EQUALS(filter.blockFrames(8000u << 16), 256u);
		TS_ASSERT_EQUALS(filter.blockFrames(11025u << 16), 512u);
		TS_ASSERT_EQUALS(filter.blockFrames(22050u << 16), 1024u);
		TS_ASSERT_EQUALS(filter.blockFrames(44100u << 16), 2048u);
		filter.setControls(10, 10);
		TS_ASSERT_EQUALS(filter.blockFrames(8000u << 16), 2048u);
	}

	void test_a_piece_in_blocks_plays_as_a_piece_given_whole() {
		// the releases before 4.1.2 have no tone filter and give the piece whole to the conversion
		const Common::Array<int16> samples = noise(9000, 3);
		for (int rateIndex = 0; rateIndex < 3; rateIndex++) {
			const uint rates[3] = {44100, 22050, 11025};
			SoundOutput whole(nullptr);
			whole.setOutputRate(44100);
			whole.setFilteredConversion(true);
			whole.setToneRelease(QuickTime::kVersion3_0);
			SoundOutput blocks(nullptr);
			blocks.setOutputRate(44100);
			blocks.setFilteredConversion(true);
			blocks.setToneRelease(QuickTime::kVersion4_12);

			whole.queue(piece(samples, 1, rates[rateIndex]));
			blocks.queue(piece(samples, 1, rates[rateIndex]));
			const Common::Array<int16> a = pullMono(whole, 14000);
			const Common::Array<int16> b = pullMono(blocks, 14000);
			TS_ASSERT_EQUALS(a.size(), b.size());
			for (uint i = 0; i < a.size() && i < b.size(); i++)
				TS_ASSERT_EQUALS(a[i], b[i]);

			TS_ASSERT_EQUALS(whole.endOfData(), blocks.endOfData());
		}
	}

	void test_the_controls_filter_the_sound_of_a_release_that_has_the_filter() {
		const Common::Array<int16> samples = noise(6000, 11);
		SoundOutput plain(nullptr);
		plain.setOutputRate(44100);
		plain.setFilteredConversion(true);
		plain.setToneRelease(QuickTime::kVersion4_12);
		plain.queue(piece(samples, 1, 44100));

		SoundOutput toned(nullptr);
		toned.setOutputRate(44100);
		toned.setFilteredConversion(true);
		toned.setToneRelease(QuickTime::kVersion4_12);
		toned.setToneControls(200, -200);
		toned.queue(piece(samples, 1, 44100));

		const Common::Array<int16> a = pullMono(plain, 6000);
		const Common::Array<int16> b = pullMono(toned, 6000);
		uint different = 0;
		for (uint i = 0; i < 6000; i++)
			different += a[i] != b[i] ? 1 : 0;

		TS_ASSERT(different > 3000);
	}

	void test_the_release_before_4_1_2_ignores_the_controls() {
		const Common::Array<int16> samples = noise(3000, 13);
		SoundOutput plain(nullptr);
		plain.setToneRelease(QuickTime::kVersion3_0);
		plain.queue(piece(samples, 1, 22050));
		SoundOutput toned(nullptr);
		toned.setToneRelease(QuickTime::kVersion3_0);
		toned.setToneControls(200, -200);
		toned.queue(piece(samples, 1, 22050));

		const Common::Array<int16> a = pullMono(plain, 3000);
		const Common::Array<int16> b = pullMono(toned, 3000);
		for (uint i = 0; i < 3000; i++)
			TS_ASSERT_EQUALS(a[i], b[i]);
	}

	void test_new_gains_reach_the_sound_at_the_next_block() {
		// the sound at the rate of the output plays unchanged until the controls come; the block
		// that was given to the conversion is not filtered again, the next ones are
		const Common::Array<int16> samples = noise(8192, 17);
		SoundOutput plain(nullptr);
		plain.setOutputRate(44100);
		plain.setFilteredConversion(true);
		plain.setToneRelease(QuickTime::kVersion5_02);
		plain.queue(piece(samples, 1, 44100));

		SoundOutput toned(nullptr);
		toned.setOutputRate(44100);
		toned.setFilteredConversion(true);
		toned.setToneRelease(QuickTime::kVersion5_02);
		toned.queue(piece(samples, 1, 44100));

		const Common::Array<int16> a = pullMono(plain, 1000);
		const Common::Array<int16> b = pullMono(toned, 1000);
		for (uint i = 0; i < 1000; i++)
			TS_ASSERT_EQUALS(a[i], b[i]);

		toned.setToneControls(256, 256);
		const Common::Array<int16> c = pullMono(plain, 7192);
		const Common::Array<int16> d = pullMono(toned, 7192);
		// the first block ends at frame 2048 of the sound, 1048 frames from here
		for (uint i = 0; i < 1048; i++)
			TS_ASSERT_EQUALS(c[i], d[i]);

		uint different = 0;
		for (uint i = 1048; i < 7192; i++)
			different += c[i] != d[i] ? 1 : 0;

		TS_ASSERT(different > 3000);
	}
};
