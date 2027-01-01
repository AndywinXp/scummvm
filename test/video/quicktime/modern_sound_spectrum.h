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
#include "test/video/quicktime/modern_sound_support.h"
#include "video/quicktime/modern/sound.h"

// The spectrum and the level meter of a sound channel in 4.1.2 and 5.02. The levels of the spectrum were made by running the analysis of
// the original on the same numbers (a linear congruential generator, one number for each sample, a seventh of the frames made quiet),
// blocks as the chain takes them, and keeping the levels that the analysis gives when the last block has gone to the rate conversion.

class QuickTimeModernSoundSpectrumTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::SoundOutput SoundOutput;
	typedef QuickTimeModern::SoundPiece SoundPiece;
	typedef QuickTimeModern::SoundMediaHandler SoundMediaHandler;

	struct Vector {
		int version;
		int bits;
		int channels;
		uint rate;
		int bass;
		int treble;
		uint frames;
		uint32 seed;
		int bandCount;
		uint32 bands[12];
		int levels[12];
	};

	static SoundPiece piece(const Common::Array<int16> &samples, uint channels, uint rate, uint8 bits = 16) {
		SoundPiece p;
		p.pcm = samples;
		p.channels = (uint16)channels;
		p.rate = rate;
		p.rate16 = rate << 16;
		p.sampleBits = bits;
		return p;
	}

	static Common::Array<int16> makeSound(uint frames, uint channels, uint bits, uint32 seed) {
		Common::Array<int16> samples;
		samples.resize(frames * channels);
		for (uint i = 0; i < samples.size(); i++) {
			seed = seed * 1664525u + 1013904223u;
			const uint32 value = seed >> 8;
			int16 sample = bits == 8 ? (int16)(value & 0xFF) : (int16)(value & 0xFFFF);
			if (bits != 8 && (i / channels) % 7 < 3)
				sample = (int16)(sample / 64);

			samples[i] = sample;
		}

		return samples;
	}

	static void setUpOutput(SoundOutput &output, QuickTime::Version version) {
		output.setOutputRate(44100);
		output.setFilteredConversion(true);
		output.setToneRelease(version);
	}

	// Take the frames of a sound up to the last block
	static void playUntilLastBlock(SoundOutput &output, uint channels) {
		Common::Array<int16> out;
		out.resize(100);
		while (output.queuedFrames() > 100)
			output.readBuffer(out.data(), 100);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_levels_are_what_the_original_gives() {
		static const Vector vectors[] = {
			{412, 16, 1, 22050, 0, 0, 1024, 1, 0, {0}, {60, 100, 120, 160, 200, 240, 255, 0}},
			{412, 16, 2, 44100, 0, 0, 2048, 2, 0, {0}, {40, 100, 100, 160, 180, 220, 255, 255}},
			{412, 8, 1, 11025, 0, 0, 1024, 3, 0, {0}, {100, 120, 160, 200, 220, 255, 0, 0}},
			{412, 16, 2, 44100, 100, -100, 4096, 4, 0, {0}, {60, 120, 140, 140, 180, 220, 240, 255}},
			{412, 8, 2, 22050, -50, 60, 4096, 5, 0, {0}, {100, 100, 140, 180, 220, 240, 255, 0}},
			{502, 16, 1, 22050, 0, 0, 1024, 6, 3, {500, 2000, 8000}, {115, 156, 196}},
			{502, 16, 2, 44100, 0, 0, 2048, 7, 0, {0}, {54, 70, 131, 164, 189, 231, 255, 255}},
			{502, 16, 1, 44100, 120, 0, 4096, 8, 12, {100, 200, 300, 400, 600, 800, 1200, 1600, 2400, 3200, 6400, 12800},
				{62, 41, 67, 79, 111, 159, 179, 225, 255, 255, 255, 255}},
			{412, 16, 1, 22050, 0, 0, 1024, 1, 3, {300, 1000, 5000}, {80, 120, 180}},
			{502, 8, 1, 11025, 0, 0, 1024, 9, 0, {0}, {112, 130, 171, 203, 236, 255, 0, 0}},
		};

		for (uint v = 0; v < sizeof(vectors) / sizeof(vectors[0]); v++) {
			const Vector &vector = vectors[v];
			SoundOutput output(nullptr);
			setUpOutput(output, (QuickTime::Version)vector.version);
			output.setSpectrumOn(true);
			if (vector.bandCount > 0) {
				uint32 frequencies[12];
				for (int i = 0; i < vector.bandCount; i++)
					frequencies[i] = vector.bands[i] << 16;

				TS_ASSERT_EQUALS(output.setSpectrumBands((int16)vector.bandCount, frequencies), 0);
			}

			output.setToneControls((int16)vector.bass, (int16)vector.treble);
			output.queue(piece(makeSound(vector.frames, vector.channels, vector.bits, vector.seed), vector.channels, vector.rate, (uint8)vector.bits));
			playUntilLastBlock(output, vector.channels);

			Common::Array<uint8> levels;
			TS_ASSERT_EQUALS(output.spectrumLevels(levels), 0);
			const uint expected = vector.bandCount > 0 ? vector.bandCount : 8;
			TS_ASSERT_EQUALS(levels.size(), expected);
			for (uint i = 0; i < levels.size() && i < expected; i++) {
				if (levels[i] != vector.levels[i])
					TS_FAIL(Common::String::format("vector %u band %u: %d, wanted %d", v, i, (int)levels[i], vector.levels[i]).c_str());
			}
		}
	}

	void test_the_analysis_starts_with_eight_bands_and_is_refused_while_it_is_off() {
		SoundOutput output(nullptr);
		setUpOutput(output, QuickTime::kVersion4_12);
		Common::Array<uint32> bands;
		Common::Array<uint8> levels;
		TS_ASSERT_EQUALS(output.spectrumBands(bands), -50);
		TS_ASSERT_EQUALS(output.spectrumLevels(levels), -50);
		const uint32 one[1] = {100u << 16};
		TS_ASSERT_EQUALS(output.setSpectrumBands(1, one), -50);

		output.setSpectrumOn(true);
		TS_ASSERT_EQUALS(output.spectrumBands(bands), 0);
		TS_ASSERT_EQUALS(bands.size(), 8u);
		TS_ASSERT_EQUALS(bands[0], 200u << 16);
		TS_ASSERT_EQUALS(bands[1], 400u << 16);
		TS_ASSERT_EQUALS(bands[7], 21000u << 16);

		// nothing has been analysed: the levels are zero
		TS_ASSERT_EQUALS(output.spectrumLevels(levels), 0);
		for (uint i = 0; i < levels.size(); i++)
			TS_ASSERT_EQUALS(levels[i], 0);

		output.setSpectrumOn(false);
		TS_ASSERT(!output.spectrumOn());
		TS_ASSERT_EQUALS(output.spectrumBands(bands), -50);
	}

	void test_a_release_takes_as_many_bands_as_it_has() {
		uint32 frequencies[65];
		for (int i = 0; i < 65; i++)
			frequencies[i] = (uint32)(100 + 50 * i) << 16;

		SoundOutput earlier(nullptr);
		setUpOutput(earlier, QuickTime::kVersion4_12);
		earlier.setSpectrumOn(true);
		TS_ASSERT_EQUALS(earlier.setSpectrumBands(8, frequencies), 0);
		TS_ASSERT_EQUALS(earlier.setSpectrumBands(9, frequencies), -50);

		SoundOutput later(nullptr);
		setUpOutput(later, QuickTime::kVersion5_02);
		later.setSpectrumOn(true);
		TS_ASSERT_EQUALS(later.setSpectrumBands(64, frequencies), 0);
		TS_ASSERT_EQUALS(later.setSpectrumBands(65, frequencies), -50);
		Common::Array<uint32> bands;
		TS_ASSERT_EQUALS(later.spectrumBands(bands), 0);
		TS_ASSERT_EQUALS(bands.size(), 64u);
		TS_ASSERT_EQUALS(bands[63], frequencies[63]);
	}

	void test_the_release_before_4_1_2_has_no_analysis_and_no_meter() {
		SoundOutput output(nullptr);
		setUpOutput(output, QuickTime::kVersion3_0);
		output.setSpectrumOn(true);
		output.setLevelMeter(true);
		TS_ASSERT(!output.spectrumOn());
		TS_ASSERT(!output.levelMeter());
	}

	void test_the_levels_go_when_the_sound_stops_or_ends() {
		SoundOutput output(nullptr);
		setUpOutput(output, QuickTime::kVersion4_12);
		output.setSpectrumOn(true);
		output.queue(piece(makeSound(2048, 1, 16, 21), 1, 44100));
		playUntilLastBlock(output, 1);

		Common::Array<uint8> levels;
		TS_ASSERT_EQUALS(output.spectrumLevels(levels), 0);
		uint sum = 0;
		for (uint i = 0; i < levels.size(); i++)
			sum += levels[i];

		TS_ASSERT(sum > 0);

		output.flush();
		TS_ASSERT_EQUALS(output.spectrumLevels(levels), 0);
		for (uint i = 0; i < levels.size(); i++)
			TS_ASSERT_EQUALS(levels[i], 0);

		output.queue(piece(makeSound(2048, 1, 16, 21), 1, 44100));
		Common::Array<int16> out;
		out.resize(8000);
		output.readBuffer(out.data(), 8000);
		TS_ASSERT_EQUALS(output.spectrumLevels(levels), 0);
		for (uint i = 0; i < levels.size(); i++)
			TS_ASSERT_EQUALS(levels[i], 0);
	}

	void test_the_meter_shows_the_largest_sample_of_the_last_frames() {
		Common::Array<int16> steady;
		for (uint i = 0; i < 20000; i++)
			steady.push_back(16384);

		SoundOutput output(nullptr);
		setUpOutput(output, QuickTime::kVersion4_12);
		output.setLevelMeter(true);
		output.queue(piece(steady, 1, 44100));

		SoundOutput::LevelMeter meter;
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), 0);

		Common::Array<int16> out;
		out.resize(400);
		output.readBuffer(out.data(), 400);
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), 0);
		TS_ASSERT_EQUALS(meter.channels, 1);
		TS_ASSERT_EQUALS(meter.left, 128);
		TS_ASSERT_EQUALS(meter.right, 128);

		// the volume of the channel scales the levels
		output.setVolume(128, 0);
		output.readBuffer(out.data(), 400);
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), 0);
		TS_ASSERT_EQUALS(meter.left, 64);
	}

	void test_the_meter_of_a_stereo_sound_has_a_level_for_each_side() {
		Common::Array<int16> stereo;
		for (uint i = 0; i < 20000; i++) {
			stereo.push_back(16384);
			stereo.push_back(8192);
		}

		SoundOutput output(nullptr);
		setUpOutput(output, QuickTime::kVersion5_02);
		output.setLevelMeter(true);
		output.queue(piece(stereo, 2, 44100));
		Common::Array<int16> out;
		out.resize(400);
		output.readBuffer(out.data(), 400);

		SoundOutput::LevelMeter meter;
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), 0);
		TS_ASSERT_EQUALS(meter.channels, 2);
		TS_ASSERT_EQUALS(meter.left, 128);
		TS_ASSERT_EQUALS(meter.right, 64);
	}

	void test_the_meter_of_an_8_bit_sound_reads_the_bytes() {
		Common::Array<int16> bytes;
		for (uint i = 0; i < 20000; i++)
			bytes.push_back(0xC0);

		SoundOutput output(nullptr);
		setUpOutput(output, QuickTime::kVersion4_12);
		output.setLevelMeter(true);
		output.queue(piece(bytes, 1, 44100, 8));
		Common::Array<int16> out;
		out.resize(400);
		output.readBuffer(out.data(), 400);

		SoundOutput::LevelMeter meter;
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), 0);
		TS_ASSERT_EQUALS(meter.left, 128);
	}

	void test_the_meter_is_silent_until_it_is_switched_on_and_answers_nothing_without_a_sound() {
		Common::Array<int16> steady;
		for (uint i = 0; i < 20000; i++)
			steady.push_back(16384);

		SoundOutput output(nullptr);
		setUpOutput(output, QuickTime::kVersion4_12);
		SoundOutput::LevelMeter meter;
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), -211);

		output.queue(piece(steady, 1, 44100));
		Common::Array<int16> out;
		out.resize(400);
		output.readBuffer(out.data(), 400);
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), 0);
		TS_ASSERT_EQUALS(meter.left, 0);

		output.setLevelMeter(true);
		TS_ASSERT(output.levelMeter());
		output.readBuffer(out.data(), 400);
		TS_ASSERT_EQUALS(output.levelMeterInfo(meter), 0);
		TS_ASSERT_EQUALS(meter.left, 128);
	}

	void test_the_handler_keeps_the_bands_and_reports_them() {
		const QuickTime::Version versions[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 2; v++) {
			QuickTimeModernSoundTest::SoundSpec spec = QuickTimeModernSoundTest::countingSound(88200, 2, 44100, 11025);
			QuickTimeModernSoundTest::Player player(versions[v]);
			TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
			SoundMediaHandler *handler = static_cast<SoundMediaHandler *>(player.movie->trackAt(0)->handler());

			// there are no bands to start with
			uint32 frequencies[4] = {300u << 16, 1000u << 16, 4000u << 16, 9000u << 16};
			int16 count = 4;
			TS_ASSERT_EQUALS(handler->getSoundEqualizerBands(count, frequencies), 0);
			TS_ASSERT_EQUALS(count, 0);

			TS_ASSERT_EQUALS(handler->setSoundEqualizerBands(frequencies, 4), 0);
			uint32 back[8];
			count = 3;
			TS_ASSERT_EQUALS(handler->getSoundEqualizerBands(count, back), -50);
			TS_ASSERT_EQUALS(count, 4);
			count = 8;
			TS_ASSERT_EQUALS(handler->getSoundEqualizerBands(count, back), 0);
			TS_ASSERT_EQUALS(count, 4);
			TS_ASSERT_EQUALS(back[2], frequencies[2]);

			// a second play fills the levels; the handler gives a level for each band
			player.start();
			player.run(200);
			Common::Array<uint8> levels;
			TS_ASSERT_EQUALS(handler->getSoundEqualizerBandLevels(levels), 0);
			TS_ASSERT_EQUALS(levels.size(), 4u);
			uint sum = 0;
			for (uint i = 0; i < levels.size(); i++)
				sum += levels[i];

			TS_ASSERT(sum > 0);

			// no bands switch the analysis off
			TS_ASSERT_EQUALS(handler->setSoundEqualizerBands(nullptr, 0), 0);
			count = 8;
			TS_ASSERT_EQUALS(handler->getSoundEqualizerBands(count, back), 0);
			TS_ASSERT_EQUALS(count, 0);
			TS_ASSERT_EQUALS(handler->getSoundEqualizerBandLevels(levels), -50);
		}
	}

	void test_the_handler_switches_the_meter_and_reads_it() {
		QuickTimeModernSoundTest::SoundSpec spec = QuickTimeModernSoundTest::countingSound(88200, 2, 44100, 11025);
		QuickTimeModernSoundTest::Player player(QuickTime::kVersion4_12);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		SoundMediaHandler *handler = static_cast<SoundMediaHandler *>(player.movie->trackAt(0)->handler());

		bool enabled = true;
		TS_ASSERT_EQUALS(handler->getSoundLevelMeteringEnabled(enabled), 0);
		TS_ASSERT(!enabled);
		TS_ASSERT_EQUALS(handler->setSoundLevelMeteringEnabled(true), 0);
		TS_ASSERT_EQUALS(handler->getSoundLevelMeteringEnabled(enabled), 0);
		TS_ASSERT(enabled);

		SoundOutput::LevelMeter meter;
		TS_ASSERT_EQUALS(handler->getSoundLevelMeterInfo(meter), -211);
		player.start();
		player.run(200);
		TS_ASSERT_EQUALS(handler->getSoundLevelMeterInfo(meter), 0);
		TS_ASSERT_EQUALS(meter.channels, 2);
		TS_ASSERT(meter.left > 0 && meter.right > 0);
	}

	void test_the_release_before_4_1_2_answers_a_bad_selector() {
		QuickTimeModernSoundTest::SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 2, 22050, 5512);
		QuickTimeModernSoundTest::Player player(QuickTime::kVersion3_0);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		SoundMediaHandler *handler = static_cast<SoundMediaHandler *>(player.movie->trackAt(0)->handler());

		uint32 frequencies[2] = {300u << 16, 1000u << 16};
		int16 count = 2;
		Common::Array<uint8> levels;
		bool enabled = false;
		SoundOutput::LevelMeter meter;
		TS_ASSERT_EQUALS(handler->setSoundEqualizerBands(frequencies, 2), QuickTime::kBadComponentSelector);
		TS_ASSERT_EQUALS(handler->getSoundEqualizerBands(count, frequencies), QuickTime::kBadComponentSelector);
		TS_ASSERT_EQUALS(handler->getSoundEqualizerBandLevels(levels), QuickTime::kBadComponentSelector);
		TS_ASSERT_EQUALS(handler->setSoundLevelMeteringEnabled(true), QuickTime::kBadComponentSelector);
		TS_ASSERT_EQUALS(handler->getSoundLevelMeteringEnabled(enabled), QuickTime::kBadComponentSelector);
		TS_ASSERT_EQUALS(handler->getSoundLevelMeterInfo(meter), QuickTime::kBadComponentSelector);
	}
};
