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

#include "common/memstream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_sound_host.h"

class QuickTimeLegacySoundMediaTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeSoundTest::Bytes Bytes;

	struct Rig {
		QuickTimeSoundTest::SoundMovieSpec spec;
		Bytes file;
		QuickTime::MovieInfo info;
		QuickTimeSoundTest::FakeHost *host;
		QuickTimeLegacy::SoundMedia *player;
		QuickTimeSoundTest::MiniMovie *movie;
		Common::MemoryWriteStreamDynamic capture;
		uint32 credit;

		Rig(QuickTime::Version version, const QuickTimeSoundTest::SoundMovieSpec &movieSpec, QuickTime::Fixed rate = 0x10000) :
				spec(movieSpec), host(nullptr), player(nullptr), movie(nullptr), capture(DisposeAfterUse::YES), credit(0) {
			file = QuickTimeSoundTest::buildSoundMovie(spec);
			host = new QuickTimeSoundTest::FakeHost(version, file);
			host->_timeScale = spec.movieTimeScale;
			Common::MemoryReadStream stream(file.data(), file.size());
			QuickTime::parse(&stream, host->version(), info);
			if (!info.tracks.empty()) {
				player = new QuickTimeLegacy::SoundMedia(*host, info, info.tracks[0]);
				if (player->usable()) {
					player->setCapture(&capture);
					movie = new QuickTimeSoundTest::MiniMovie(*host, *player, (QuickTime::TimeValue)info.tracks[0].duration, rate);
				}
			}
		}

		~Rig() {
			delete movie;
			delete player;
			delete host;
		}

		/**
		 * Runs the movie for a number of steps; after each task the mixer takes
		 * what the device plays in that time.
		 */
		void run(uint steps, Bytes &output, uint stepMs = 20) {
			const QuickTimeLegacy::SoundOutputFormat &format = player->outputFormat();
			const uint frameBytes = format.channels * (format.bits / 8);
			for (uint i = 0; i < steps; i++) {
				host->advance(stepMs);
				movie->task();

				credit += stepMs * format.rate;
				uint32 wanted = (credit / 1000) * frameBytes;
				credit %= 1000;
				byte buffer[4096];
				while (wanted > 0) {
					uint32 count = player->readOutput(buffer, MIN<uint32>(wanted, sizeof(buffer)));
					if (count == 0)
						break;
					for (uint32 b = 0; b < count; b++)
						output.push_back(buffer[b]);
					wanted -= count;
				}
			}
		}

		void take(Bytes &output) {
			byte buffer[4096];
			for (;;) {
				uint32 count = player->readOutput(buffer, sizeof(buffer));
				for (uint32 i = 0; i < count; i++)
					output.push_back(buffer[i]);
				if (count < sizeof(buffer))
					break;
			}
		}
	};

	static void fillRamp16(QuickTimeSoundTest::SoundMovieSpec &spec, bool bigEndian, int step = 3) {
		spec.data.clear();
		for (uint i = 0; i < spec.frames * spec.channels; i++) {
			const int16 value = (int16)(i * step + 1);
			if (bigEndian) {
				spec.data.push_back((byte)(value >> 8));
				spec.data.push_back((byte)value);
			} else {
				spec.data.push_back((byte)value);
				spec.data.push_back((byte)(value >> 8));
			}
		}
	}

	static Bytes littleEndian16(const QuickTimeSoundTest::SoundMovieSpec &spec) {
		Bytes out;
		for (uint i = 0; i < spec.frames * spec.channels; i++) {
			const int16 value = (int16)(i * 3 + 1);
			out.push_back((byte)value);
			out.push_back((byte)(value >> 8));
		}
		return out;
	}

	static QuickTimeSoundTest::SoundMovieSpec mono16(uint frames, uint rate = 22050) {
		QuickTimeSoundTest::SoundMovieSpec spec;
		spec.format = "twos";
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = rate;
		spec.frames = frames;
		spec.framesPerChunk = frames;
		fillRamp16(spec, true);
		return spec;
	}

	static bool sameBytes(const Bytes &a, const Bytes &b) {
		if (a.size() != b.size())
			return false;
		for (uint i = 0; i < a.size(); i++) {
			if (a[i] != b[i])
				return false;
		}
		return true;
	}

	static const QuickTime::Version *releases(uint &count) {
		static const QuickTime::Version kReleases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		count = ARRAYSIZE(kReleases);
		return kReleases;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_16_bit_track_plays_to_its_end_in_every_release() {
		uint count = 0;
		const QuickTime::Version *versions = releases(count);
		for (uint r = 0; r < count; r++) {
			Rig rig(versions[r], mono16(44100));
			TS_ASSERT(rig.player != nullptr && rig.player->usable());
			if (!rig.movie)
				continue;

			rig.movie->start();
			Bytes output;
			rig.run(200, output);

			TSM_ASSERT_EQUALS(Common::String::format("release %d: bytes", (int)versions[r]).c_str(), output.size(), 88200u);
			const Common::String message = Common::String::format("release %d: the PCM is the data, little endian", (int)versions[r]);
			TSM_ASSERT(message.c_str(), sameBytes(output, littleEndian16(rig.spec)));

			// the device of the original stays open when the sound is over: the stream is empty,
			// and it goes on being the sound of the movie
			TS_ASSERT(!rig.player->finished());
			TS_ASSERT(!rig.player->stream()->endOfStream());
			TS_ASSERT(rig.player->stream()->endOfData());
		}
	}

	void test_a_stream_that_was_given_to_the_mixer_once_plays_again_after_the_sound_ran_out_in_both_directions() {
		Rig rig(QuickTime::kVersion2_12, mono16(44100 * 3));
		Audio::AudioStream *stream = rig.player->stream();

		rig.movie->start();
		Bytes output;
		rig.run(400, output);
		TS_ASSERT(!stream->endOfStream());

		rig.movie->setRate(-0x10000);
		output.clear();
		rig.run(400, output);
		TS_ASSERT(output.size() > 0);
		TS_ASSERT(!stream->endOfStream());

		rig.movie->setRate(0x10000);
		output.clear();
		rig.run(200, output);
		TS_ASSERT(output.size() > 0);
		TS_ASSERT(!stream->endOfStream());
	}

	void test_the_gain_of_the_device_follows_the_table_of_the_original() {
		// 2.01 and 2.12 set the device from a table of 256 steps, 1.1 in proportion; the sign is
		// not used and the steps stop at 255
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(0, true), 0u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(1, true), 8191u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(15, true), 32767u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(255, true), 65535u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(256, true), 65535u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(-15, true), 32767u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(128, false), 128u * 0x101u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::deviceGain(256, false), 65535u);
	}

	void test_the_stream_gives_the_mixer_the_sound_at_the_volume_of_the_movie() {
		uint count = 0;
		const QuickTime::Version *versions = releases(count);
		for (uint r = 0; r < count; r++) {
			Rig rig(versions[r], mono16(22050));
			rig.movie->setVolume(0x80);
			rig.movie->start();
			rig.host->advance(20);
			rig.movie->task();

			const bool stepped = versions[r] != QuickTime::kVersion1_1;
			const int32 gain = (int32)QuickTimeLegacy::deviceGain(0x80, stepped);
			TSM_ASSERT_EQUALS(Common::String::format("release %d: gain", (int)versions[r]).c_str(), gain, stepped ? 57435 : 128 * 0x101);

			int16 samples[2000];
			const int got = rig.player->stream()->readBuffer(samples, ARRAYSIZE(samples));
			TSM_ASSERT_EQUALS(Common::String::format("release %d: samples", (int)versions[r]).c_str(), got, (int)ARRAYSIZE(samples));

			bool scaled = true;
			for (int i = 0; scaled && i < got; i++)
				scaled = samples[i] == (int16)((int32)(int16)(i * 3 + 1) * gain / 0xFFFF);
			TSM_ASSERT(Common::String::format("release %d: the samples are scaled by the gain", (int)versions[r]).c_str(), scaled);
		}

		// at the full volume the stream gives the data as it is
		Rig rig(QuickTime::kVersion2_12, mono16(22050));
		rig.movie->setVolume(0x100);
		rig.movie->start();
		rig.host->advance(20);
		rig.movie->task();
		int16 samples[100];
		TS_ASSERT_EQUALS(rig.player->stream()->readBuffer(samples, ARRAYSIZE(samples)), (int)ARRAYSIZE(samples));
		TS_ASSERT_EQUALS(samples[0], 1);
		TS_ASSERT_EQUALS(samples[99], 298);
	}

	void test_the_pieces_are_cut_where_the_release_cuts_them() {
		// 1.1 cuts at 0xB3B0 bytes, 2.x at 0x1F00 bytes
		Rig old(QuickTime::kVersion1_1, mono16(44100));
		Rig current(QuickTime::kVersion2_12, mono16(44100));
		TS_ASSERT_EQUALS(old.player->pieceCount(), 2u);       // 88200 bytes
		TS_ASSERT_EQUALS(current.player->pieceCount(), 12u);  // 88200 / 7936 rounded up
	}

	void test_an_unsigned_8_bit_track_is_not_changed_and_a_signed_one_is() {
		QuickTimeSoundTest::SoundMovieSpec raw;
		raw.format = "raw ";
		raw.channels = 1;
		raw.bits = 8;
		raw.rate = 11025;
		raw.frames = 11025;
		raw.framesPerChunk = 11025;
		for (uint i = 0; i < raw.frames; i++)
			raw.data.push_back((byte)(i * 7));

		QuickTimeSoundTest::SoundMovieSpec twos = raw;
		twos.format = "twos";

		uint count = 0;
		const QuickTime::Version *versions = releases(count);
		for (uint r = 0; r < count; r++) {
			Rig plain(versions[r], raw);
			plain.movie->start();
			Bytes plainOutput;
			plain.run(120, plainOutput);
			TS_ASSERT(sameBytes(plainOutput, raw.data));

			Rig signedRig(versions[r], twos);
			signedRig.movie->start();
			Bytes signedOutput;
			signedRig.run(120, signedOutput);
			TS_ASSERT_EQUALS(signedOutput.size(), raw.data.size());
			bool flipped = signedOutput.size() == raw.data.size();
			for (uint i = 0; flipped && i < raw.data.size(); i++)
				flipped = signedOutput[i] == (byte)(raw.data[i] ^ 0x80);
			TS_ASSERT(flipped);
		}
	}

	void test_a_rate_the_device_does_not_play_loses_a_frame_in_109() {
		// 11127.27 Hz is played at 11025 Hz: one frame of 109 is dropped
		QuickTimeSoundTest::SoundMovieSpec spec;
		spec.format = "twos";
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = 11127;
		spec.rate16 = 729236943u;
		spec.frames = 11127;
		spec.framesPerChunk = 11127;
		fillRamp16(spec, true);

		Rig rig(QuickTime::kVersion2_12, spec);
		TS_ASSERT_EQUALS(rig.player->outputFormat().rate, 11025u);
		rig.movie->start();
		Bytes output;
		rig.run(200, output);

		TS_ASSERT_EQUALS(output.size(), 11025u * 2);
		// frame 108 of the data is the first one that is dropped
		const Bytes data = littleEndian16(spec);
		bool before = true;
		for (uint i = 0; i < 108 * 2; i++)
			before = before && output[i] == data[i];
		TS_ASSERT(before);
		TS_ASSERT_EQUALS(output[108 * 2], data[109 * 2]);
		TS_ASSERT_EQUALS(output[108 * 2 + 1], data[109 * 2 + 1]);
	}

	void test_an_empty_edit_plays_as_silence() {
		QuickTimeSoundTest::SoundMovieSpec spec = mono16(22050);
		spec.hasEdits = true;
		spec.edits.push_back(QuickTimeTestAtoms::EditSpec(300, -1, 0x10000));
		spec.edits.push_back(QuickTimeTestAtoms::EditSpec(600, 0, 0x10000));

		Rig rig(QuickTime::kVersion2_12, spec);
		rig.movie->start();
		Bytes output;
		rig.run(200, output);

		// half a second of silence, then the data; the last piece starts less than an eighth of a
		// second before the end of the track and is never prepared, as in the original: 2210 of the
		// 22050 frames are missing
		TS_ASSERT_EQUALS(output.size(), (11025u + 22050u - 2210u) * 2);
		bool silent = true;
		for (uint i = 0; i < 11025 * 2 && i < output.size(); i++)
			silent = silent && output[i] == 0;
		TS_ASSERT(silent);

		const Bytes data = littleEndian16(spec);
		bool same = output.size() > 11025u * 2;
		for (uint i = 0; same && 11025 * 2 + i < output.size(); i++)
			same = output[11025 * 2 + i] == data[i];
		TS_ASSERT(same);
	}

	void test_the_silence_of_an_8_bit_track_is_the_middle_of_the_range() {
		QuickTimeSoundTest::SoundMovieSpec spec;
		spec.format = "twos";
		spec.channels = 1;
		spec.bits = 8;
		spec.rate = 11025;
		spec.frames = 11025;
		spec.framesPerChunk = 11025;
		for (uint i = 0; i < spec.frames; i++)
			spec.data.push_back((byte)i);
		spec.hasEdits = true;
		spec.edits.push_back(QuickTimeTestAtoms::EditSpec(60, -1, 0x10000));
		spec.edits.push_back(QuickTimeTestAtoms::EditSpec(600, 0, 0x10000));

		Rig rig(QuickTime::kVersion2_01, spec);
		rig.movie->start();
		Bytes output;
		rig.run(150, output);

		TS_ASSERT_EQUALS(output.size(), 1103u + 11025u);
		for (uint i = 0; i < 1103 && i < output.size(); i++) {
			if (output[i] != 0x80) {
				TS_FAIL("the silence is not 0x80");
				break;
			}
		}
	}

	void test_a_track_that_plays_backwards_gives_the_frames_in_reverse() {
		QuickTimeSoundTest::SoundMovieSpec spec = mono16(22050);
		Rig rig(QuickTime::kVersion2_12, spec, -0x10000);
		rig.movie->setTime(600);
		rig.movie->start();
		Bytes output;
		rig.run(100, output);

		// the movie time of the start is rounded to ticks: the first frames of the reversed data
		// may be missing
		const Bytes forward = littleEndian16(spec);
		TS_ASSERT(output.size() <= forward.size() && output.size() + 64 >= forward.size());
		const uint frames = output.size() / 2;
		bool reversed = frames > 0;
		for (uint frame = 0; reversed && frame < frames; frame++) {
			const uint source = frames - 1 - frame;
			reversed = output[frame * 2] == forward[source * 2] && output[frame * 2 + 1] == forward[source * 2 + 1];
		}
		TS_ASSERT(reversed);
	}

	void test_an_empty_queue_while_the_movie_plays_is_an_underrun_not_the_end() {
		Rig rig(QuickTime::kVersion2_12, mono16(88200));
		Audio::AudioStream *stream = rig.player->stream();

		// before the movie starts there is nothing to read, and nothing to say that there will not
		// be
		TS_ASSERT(stream->endOfData());
		TS_ASSERT(!stream->endOfStream());

		rig.movie->start();
		Bytes output;
		rig.run(5, output);
		TS_ASSERT(output.size() > 0);
		TS_ASSERT(!stream->endOfStream());

		// the mixer takes everything: the queue is empty, the track has more to give
		rig.take(output);
		TS_ASSERT(stream->endOfData());
		TS_ASSERT(!stream->endOfStream());

		rig.host->advance(500);
		rig.movie->task();
		TS_ASSERT(!stream->endOfData());
		TS_ASSERT(!stream->endOfStream());
	}

	void test_a_stopped_movie_has_no_data_but_its_stream_does_not_end() {
		Rig rig(QuickTime::kVersion2_12, mono16(44100));
		rig.movie->start();
		Bytes output;
		rig.run(3, output);
		rig.movie->stop();

		Audio::AudioStream *stream = rig.player->stream();
		TS_ASSERT(stream->endOfData());
		TS_ASSERT(!stream->endOfStream());
		TS_ASSERT_EQUALS(rig.player->queuedBytes(), 0u);
		TS_ASSERT(!rig.player->outputOpen());
	}

	void test_the_stream_ends_when_the_track_is_closed() {
		Rig rig(QuickTime::kVersion2_12, mono16(44100));
		rig.movie->start();
		Bytes output;
		rig.run(3, output);
		rig.player->flush();
		TS_ASSERT(rig.player->stream()->endOfStream());
		TS_ASSERT(rig.player->stream()->endOfData());
	}

	void test_the_stream_gives_16_bit_samples_for_8_and_16_bit_tracks() {
		QuickTimeSoundTest::SoundMovieSpec spec;
		spec.format = "raw ";
		spec.channels = 1;
		spec.bits = 8;
		spec.rate = 11025;
		spec.frames = 11025;
		spec.framesPerChunk = 11025;
		for (uint i = 0; i < spec.frames; i++)
			spec.data.push_back((byte)(i % 256));

		Rig rig(QuickTime::kVersion2_12, spec);
		Audio::AudioStream *stream = rig.player->stream();
		TS_ASSERT_EQUALS(stream->getRate(), 11025);
		TS_ASSERT(!stream->isStereo());

		rig.movie->start();
		rig.host->advance(20);
		rig.movie->task();
		int16 samples[16];
		TS_ASSERT_EQUALS(stream->readBuffer(samples, 16), 16);
		for (int i = 0; i < 16; i++)
			TS_ASSERT_EQUALS(samples[i], (int16)(((i % 256) - 128) * 256));

		Rig wide(QuickTime::kVersion2_12, mono16(11025));
		wide.movie->start();
		wide.host->advance(20);
		wide.movie->task();
		TS_ASSERT_EQUALS(wide.player->stream()->readBuffer(samples, 16), 16);
		for (int i = 0; i < 16; i++)
			TS_ASSERT_EQUALS(samples[i], (int16)(i * 3 + 1));
	}

	void test_a_volume_of_zero_closes_the_output_and_a_volume_opens_it_again() {
		Rig rig(QuickTime::kVersion2_12, mono16(88200));
		rig.movie->start();
		Bytes output;
		rig.run(5, output);
		TS_ASSERT(rig.player->outputOpen());

		rig.movie->setVolume(0);
		TS_ASSERT(!rig.player->outputOpen());
		TS_ASSERT_EQUALS(rig.player->queuedBytes(), 0u);
		rig.run(5, output);
		TS_ASSERT_EQUALS(rig.player->queuedBytes(), 0u);

		rig.movie->setVolume(0x100);
		TS_ASSERT(rig.player->outputOpen());
		TS_ASSERT(rig.player->queuedBytes() > 0);
	}

	void test_the_loop_hint_is_kept_in_2_12_only_and_changes_no_sample() {
		Rig old(QuickTime::kVersion2_01, mono16(22050));
		Rig current(QuickTime::kVersion2_12, mono16(22050));
		old.player->setPlayHints(2, 2);
		current.player->setPlayHints(2, 2);
		TS_ASSERT(!old.player->wantsLoop());
		TS_ASSERT(current.player->wantsLoop());
		current.player->setPlayHints(0, 2);
		TS_ASSERT(!current.player->wantsLoop());

		Rig plain(QuickTime::kVersion2_12, mono16(22050));
		current.player->setPlayHints(2, 2);
		current.movie->start();
		plain.movie->start();
		Bytes looped, unlooped;
		current.run(60, looped);
		plain.run(60, unlooped);
		TS_ASSERT(sameBytes(looped, unlooped));
		TS_ASSERT(looped.size() > 0);
	}

	void test_the_formats_a_release_plays() {
		QuickTimeSoundTest::SoundMovieSpec spec = mono16(2205);
		spec.format = "ulaw";
		const char *playing[] = {"ulaw", "alaw", "sowt", "in24"};
		for (uint i = 0; i < ARRAYSIZE(playing); i++) {
			spec.format = playing[i];
			Rig old(QuickTime::kVersion1_1, spec);
			Rig current(QuickTime::kVersion2_12, spec);
			Rig middle(QuickTime::kVersion2_01, spec);
			TS_ASSERT(old.player != nullptr && old.player->usable());       // 1.1 takes any format for PCM
			TS_ASSERT(!current.player->usable());                           // the others only 'raw ', 'twos' and 'ima4'
			TS_ASSERT(!middle.player->usable());
		}

		spec.format = "raw ";
		Rig raw(QuickTime::kVersion2_12, spec);
		TS_ASSERT(raw.player->usable());
	}

	void test_an_ima4_track_is_decoded_in_2_x_and_played_as_it_is_in_1_1() {
		QuickTimeSoundTest::SoundMovieSpec spec;
		spec.format = "ima4";
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = 22050;
		spec.frames = 8192;
		spec.framesPerChunk = 8192;
		for (int packet = 0; packet < 128; packet++) {
			spec.data.push_back(0x10);
			spec.data.push_back((byte)(0x80 | 20));
			for (int i = 0; i < 32; i++)
				spec.data.push_back((byte)(0x30 + (packet + i) % 7));
		}
		// 1.1 reads the data as 16 bit PCM, which is more bytes than the packets
		while (spec.data.size() < 8192u * 2)
			spec.data.push_back(0);

		Rig current(QuickTime::kVersion2_12, spec);
		current.movie->start();
		Bytes output;
		current.run(100, output);

		// 8192 frames of 16 bits, decoded by the decoder of the original: the header of a packet
		// counts only at the start of a piece
		TS_ASSERT_EQUALS(output.size(), 8192u * 2);
		QuickTimeLegacy::Ima4Decoder decoder(true);
		Bytes expected(8192 * 2);
		uint pieceFrames = 3968;
		uint done = 0;
		while (done < 8192) {
			uint frames = MIN<uint>(pieceFrames, 8192 - done);
			decoder.decode(spec.data.data() + done / 64 * 34, expected.data() + done * 2, (frames + 63) / 64, false, true);
			done += frames;
		}
		TS_ASSERT(sameBytes(output, expected));

		Rig old(QuickTime::kVersion1_1, spec);
		TS_ASSERT(old.player->usable());
		old.movie->start();
		Bytes raw;
		old.run(100, raw);
		// the duration of 222 ticks is 8158 frames when 1.1 cuts it
		TS_ASSERT_EQUALS(raw.size(), 8158u * 2);
	}

	void test_only_the_first_enabled_track_owns_the_output() {
		QuickTimeSoundTest::SoundMovieSpec spec = mono16(44100);
		Rig first(QuickTime::kVersion2_12, spec);
		Rig second(QuickTime::kVersion2_12, spec);
		first.player->setNext(second.player);

		first.movie->start();
		Bytes output;
		first.run(3, output);
		TS_ASSERT(first.player->outputOpen());

		// the second track plays only when the output is free
		second.player->setActive(true);
		second.player->setRate(0x10000);
		TS_ASSERT(!second.player->outputOpen());

		first.player->setEnabled(false);
		TS_ASSERT(!first.player->outputOpen());
		TS_ASSERT(second.player->outputOpen() || !second.player->enabled());

		first.player->setEnabled(true);
		TS_ASSERT(first.player->enabled());
		TS_ASSERT(first.player->outputOpen() || second.player->outputOpen());
	}

	void test_the_data_size_of_a_range_is_the_frames_of_its_duration() {
		Rig rig(QuickTime::kVersion2_12, mono16(44100));
		// 600 ticks of 600 a second: one second, 22050 frames of 2 bytes
		TS_ASSERT_EQUALS(rig.player->dataSize(0, 600), 44100);
		TS_ASSERT_EQUALS(rig.player->dataSize(600, 900), 22050);
		TS_ASSERT_EQUALS(rig.player->status(), 0);
	}

	void test_a_synthetic_consumer_that_is_slow_moves_the_rate_of_the_output() {
		QuickTimeSoundTest::SoundMovieSpec spec = mono16(22050 * 80);
		Rig rig(QuickTime::kVersion2_12, spec);
		TS_ASSERT(rig.player->deviceRate16() == (QuickTime::Fixed)(22050u << 16));
		rig.movie->start();

		// the device plays 21900 frames a second while the clock says 22050
		uint32 carry = 0;
		for (uint step = 0; step < 4000; step++) {
			rig.host->advance(20);
			rig.movie->task();
			carry += 20 * 21900;
			uint32 frames = carry / 1000;
			carry %= 1000;
			byte buffer[4096];
			uint32 wanted = frames * 2;
			while (wanted > 0) {
				uint32 count = rig.player->readOutput(buffer, wanted < sizeof(buffer) ? wanted : sizeof(buffer));
				if (count == 0)
					break;
				wanted -= count;
			}

			// a device that knows its position reports what it played
			rig.player->noteConsumed(frames, rig.host->now());
		}

		TS_ASSERT(rig.player->deviceRate16() != (QuickTime::Fixed)(22050u << 16));
		const uint32 rate = (uint32)rig.player->deviceRate16() >> 16;
		TS_ASSERT(rate < 22050 && rate > 21700);

		// a mixer that only pulls is not a device that knows its position: it does not move the
		// rate
		Rig pulled(QuickTime::kVersion2_12, spec);
		pulled.movie->start();
		for (uint step = 0; step < 4000; step++) {
			pulled.host->advance(20);
			pulled.movie->task();
			byte buffer[4096];
			pulled.player->readOutput(buffer, sizeof(buffer));
		}
		TS_ASSERT(pulled.player->deviceRate16() == (QuickTime::Fixed)(22050u << 16));

		// and the release that has no adjustment does not move it
		Rig old(QuickTime::kVersion2_01, spec);
		old.movie->start();
		for (uint step = 0; step < 4000; step++) {
			old.host->advance(20);
			old.movie->task();
			byte buffer[4096];
			old.player->readOutput(buffer, sizeof(buffer));
		}
		TS_ASSERT_EQUALS(old.player->deviceRate16(), 0);
	}
};
