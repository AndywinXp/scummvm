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

#include "common/memstream.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/mpeg_media.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_sound_support.h"
#include "test/video/quicktime/mpeg_support.h"

namespace {

// A video stream of 32 by 32 pixels with four pictures, each of one colour: the luma 40, 100, 160
// and 220 and no colour. It was made with a 25 pictures a second; the colours that QuickTime 5.0.2
// shows for the pictures are 36, 110, 176 and 240 of 255 at the depth of 32 bits.
const char *const kMpegFlatVideoHex =
	"000001b302002013ffffe018000001b80008004000000100000ffff80000010113f93d29488b94a522200000010213f9"
	"3d29488b94a52220000001000057fff88000000101123e1d29488a394a522200000102123e1d29488a394a5222000001"
	"000097fff88000000101123f414a52228e5294888000000102123f414a52228e529488800000010000d7fff880000001"
	"01123fae529488a394a5222000000102123fae529488a394a52220";

const char *const kMpegSineAudioHex =
	"fffd28c4648d369a6e8ffffcc41ab766f28327f58f48b09709369f59757df7ddddddd6c7cb62d8f96c7cb62d8fbef3bb"
	"bbba36f96c5b1f2d8f96c5b1e77a5a74de5244b1f5b340ae4536cc89d1729910eb63e5b16c7cb1be5d56ca9f507875dc"
	"f97919a3881737ae8b17989e623bbb48c56cb56e7136796e8903d9193d8674a69d0c84c16d9eafd38c731c1c4eee64bf"
	"9ac2454fdd19e981e02f2d98149f5530c0df9c89789d41c360bd9752b9a2e9c856a0aba956f785cb480d38470c2c4448"
	"d11939c55310f61752e8784faa39f4789e711e855b400000fffd28c4748d369b6eaaaaa8c435cb2d74c30db5d4b557f8"
	"3d0868c3f8b1a87ab29a309592ab38a1c486822764c46790a78b05fe33f41b6bc98613daa2cf32a72548441d08228f37"
	"43a2996288eda8f5cc22e25f8b0ef10a56cc2c44d27250e20ff337432d9e46e26b23966b54ba263cf3891261ab260e2d"
	"f06bc2b650e2158eb9a65ba5b0c12ee10e5dd2c876b3e2c452473fdaf477a96aa982708a9c29f4ac7495b54c949cfd56"
	"7e1c3867ed5312cd5232880866bd15e8323cc060813e865a87bee5fad8c06d451cf40a2914b73f03afd233256e9f0000"
	"fffd28c4748d369b6eaaaaa8c435cb2d74c30db5d669de3c56cc2fe25764f7a66d071672dc17c8d66b6393669c42a814"
	"9191c9657ec4c1c17033c2155a18465fb766041ce55b25df4e55d1eb2339a259c921b8ed6002752ce9967044529f45e5"
	"0ff981619a555faa1e1438306bce817a55adac73de4ce2bd623b4048c56cb56e7136832dd1206da8a4f70a129a743213"
	"05b65857e9c63cd3a1c54cc64bf9ac2454fdbf53d303c42f9b661637d54c3037e7225714ea0e1b8985974b39a2e9c856"
	"a0aba88adef0b8b64834e15c30b111234464e41ea9884000fffd28c4748d369b6eaaaaa8c435cb2d74c30db5d7b84eb2"
	"e8966faa39f4789e7121f0ab685aabfc1e843461fc58d43d594d184ac9559c50e2434113b26233c853c582ff19fa0db5"
	"e4c309ed5167995392a4220e8411479ba1d14cb14476d47ae611712fc58778852b6616226939287107f99ba196cf2371"
	"3591cb35aa5d131e79c48930d5930716f835e15b28710ac75cd32dd2d8609770872ee9643b59f16229239fed7a3bd4b5"
	"54c138454e14fa563a4adaa64a4e7eab3f0e1c33f6a98966a9194404335e8af4191e6030409f432d43df72fd6c600000"
	"fffd28c4748d369b6eaaaaa8c435cb2d74c30db5d76a28e7a05148a5b9f81d7e91992b74f934ef1e2b6617f12bb27bd3"
	"36838b396e0be46b35b1c9b34e21540a48c8e4b2bf6260e0b819e10aad0c232fdbb3020e72ad92efa72ae8f5919cd12c"
	"e490dc76b0013a9674cb3822294fa2f287fcc0b0cd2aafd50f0a1c1835e740bd2ad6d639ef26715eb11da02462b65ab7"
	"389b4196e89036d4527b85094d3a190982db2c2bf4e31e69d0e2a66325fcd6122a7edfa9e981e217cdb30b1beaa6181b"
	"f3912b8a75070dc4c2cba59cd174e42b5055d4456f784000fffd28c4648d36926e800110c3f8a5acea6f3ca0daf7f5d2"
	"3c2f8b0977ce4d67db295cb482c48370be9cfa8c91d8dea99efb0ba9751e07b5450c134f5a7a15814ba9fb2c81043ac4"
	"facf3d7e8e12b254cc42b586a0df64c63f10d60d7f8cfc0f6794777591438e655352fa0e6f918e6c2c7775b222eca3d7"
	"4cfa5f740ee023a67775b292da8710d8ea355b3c1b16a3670aa3785020e72a2dd9aa1772ec1d77a46c637b2fbe18fab0"
	"6f4a81c1961065c24ad0a3c090f14a59df7df7776775b1f2d8b5be7cf96c5b1f7df7777775b1f2d8b63e7cf96c5b0000";

}  // End of anonymous namespace

// The media handler of the MPEG tracks of QuickTime 5.02: the movie that the importer makes of a
// stream, played. The expected values of the streams that the test holds are the ones that the
// original QuickTime engine gives for the same streams. The pictures and the sound of the files of
// the references are compared with what the original made of them, which QUICKTIME_MPEG_REFS names:
// the pictures of frames.tsv and the PCM of the folder "pcm". The decoder of the library does not
// make the same pictures as the one of the original: their transforms round differently, so that
// some pixels are one level or a few levels away, and the sound has half a level of difference
// after the same rounding; a stream that is made of blocks of one colour comes out the same.
class QuickTimeModernMpegMediaTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeMpegTest::Bytes Bytes;

	static Bytes flatVideo() { return QuickTimeMpegTest::fromHex(kMpegFlatVideoHex); }
	static Bytes sineAudio() { return QuickTimeMpegTest::fromHex(kMpegSineAudioHex); }

	static void rgbAt(const Graphics::Surface &surface, int x, int y, uint8 &red, uint8 &green, uint8 &blue) {
		const uint32 pixel = surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : *(const uint16 *)surface.getBasePtr(x, y);
		surface.format.colorToRGB(pixel, red, green, blue);
	}

	static bool readPpm(const Common::String &path, int &width, int &height, Bytes &pixels) {
		Bytes file;
		if (!QuickTimeAtomsFiles::readWholeFile(path, file) || file.size() < 12)
			return false;

		uint position = 0;
		int numbers[3];
		int found = 0;
		if (file[0] != 'P' || file[1] != '6')
			return false;

		position = 2;
		while (found < 3 && position < file.size()) {
			while (position < file.size() && (file[position] == ' ' || file[position] == '\n'))
				position++;

			int value = 0;
			while (position < file.size() && file[position] >= '0' && file[position] <= '9')
				value = value * 10 + (file[position++] - '0');

			numbers[found++] = value;
		}

		position++;
		width = numbers[0];
		height = numbers[1];
		if (found < 3 || position + (uint)width * height * 3 > file.size())
			return false;

		pixels.resize((uint)width * height * 3);
		memcpy(pixels.data(), &file[position], pixels.size());
		return true;
	}

	struct FrameRow {
		Common::String name;
		int movieTime, depth, width, height;
		Common::String file;
		FrameRow() : movieTime(0), depth(0), width(0), height(0) {}
	};

	static void split(const Common::String &text, char separator, Common::Array<Common::String> &parts) {
		Common::String current;
		for (uint i = 0; i < text.size(); i++) {
			if (text[i] == separator) {
				parts.push_back(current);
				current.clear();
			} else {
				current += text[i];
			}
		}

		parts.push_back(current);
	}

	static bool readFrameRows(const Common::String &path, Common::Array<FrameRow> &rows) {
		Bytes bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::Array<Common::String> lines;
		split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> f;
			split(lines[i], '\t', f);
			if (lines[i].empty() || lines[i][0] == '#' || f.size() < 6)
				continue;

			FrameRow row;
			row.name = f[0];
			row.movieTime = atoi(f[1].c_str());
			row.depth = atoi(f[2].c_str());
			row.width = atoi(f[3].c_str());
			row.height = atoi(f[4].c_str());
			row.file = f[5];
			rows.push_back(row);
		}

		return true;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_video_stream_opens_as_a_movie_with_one_picture_track() {
		Rig rig(QuickTime::kVersion5_02, false, 32);
		ModernMovie *movie = rig.openFile(flatVideo());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		TS_ASSERT_EQUALS(movie->trackCount(), 1u);
		TS_ASSERT_EQUALS(movie->box().width(), 32);
		TS_ASSERT_EQUALS(movie->box().height(), 32);
		TS_ASSERT_EQUALS(movie->duration(), 72);
		rig.runtime().closeMovie(movie);
	}

	void test_the_picture_that_is_shown_is_the_latest_one_whose_time_has_come() {
		Rig rig(QuickTime::kVersion5_02, false, 32);
		ModernMovie *movie = rig.openFile(flatVideo());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		// the pictures start every 24 units of the movie, 25 a second at the scale of 600; the
		// movie ends where the last one starts
		static const struct {
			int time;
			uint8 level;
		} shown[] = {{0, 36}, {23, 36}, {24, 110}, {47, 110}, {48, 176}, {71, 176}};

		for (uint i = 0; i < ARRAYSIZE(shown); i++) {
			movie->setCurrentTime(shown[i].time);
			const Graphics::Surface *surface = movie->render();
			TS_ASSERT(surface != nullptr);
			if (!surface)
				continue;

			uint8 red, green, blue;
			rgbAt(*surface, 16, 16, red, green, blue);
			TSM_ASSERT_EQUALS(Common::String::format("time %d", shown[i].time).c_str(), (int)red, (int)shown[i].level);
			TS_ASSERT_EQUALS((int)green, (int)red);
			TS_ASSERT_EQUALS((int)blue, (int)red);
		}

		rig.runtime().closeMovie(movie);
	}

	void test_the_picture_of_a_display_of_15_bits_is_within_a_level_of_5_bits_of_the_original() {
		Rig rig(QuickTime::kVersion5_02, false, 15);
		ModernMovie *movie = rig.openFile(flatVideo());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		// 4 and 21 of 31, which the original shows as 33 and 173 (it adds noise to the luma of each
		// pixel at this depth, so that a pixel is also the level next to these); the library shows
		// 4 and 22 of 31, the levels without noise, as 33 and 181
		static const struct {
			int time;
			uint8 level;
		} shown[] = {{0, 33}, {48, 177}};

		for (uint i = 0; i < ARRAYSIZE(shown); i++) {
			movie->setCurrentTime(shown[i].time);
			const Graphics::Surface *surface = movie->render();
			TS_ASSERT(surface != nullptr);
			if (!surface)
				continue;

			uint8 red, green, blue;
			rgbAt(*surface, 5, 5, red, green, blue);
			TS_ASSERT(ABS<int>((int)red - (int)shown[i].level) <= 8);
			TS_ASSERT_EQUALS((int)green, (int)red);
			TS_ASSERT_EQUALS((int)blue, (int)red);
		}

		rig.runtime().closeMovie(movie);
	}

	void test_the_pictures_are_the_steps_of_the_track() {
		Rig rig(QuickTime::kVersion5_02, false, 32);
		ModernMovie *movie = rig.openFile(flatVideo());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTime::TimeValue duration = 0;
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeStep, 0, 0x10000, &duration), 24);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeStep, 24, 0x10000, &duration), 48);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeStep, 72, 0x10000, &duration), -1);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeStep, 48, -0x10000, &duration), 24);
		rig.runtime().closeMovie(movie);
	}

	void test_an_audio_stream_opens_as_a_movie_that_has_sound_and_no_picture() {
		QuickTimeModernSoundTest::Player player(QuickTime::kVersion5_02);
		TS_ASSERT(player.open(sineAudio()));
		TS_ASSERT(player.stream != nullptr);
		if (!player.stream)
			return;

		TS_ASSERT_EQUALS(player.movie->box().width(), 0);
		TS_ASSERT_EQUALS(player.deviceRate(), 44100);

		player.start(0x10000, 1);
		const Common::Array<int16> pcm = player.run(160);
		TS_ASSERT(pcm.size() > 2u * 44100 * 150 / 1000);

		// the tone of 440 Hz at the level of the original, twice the level that the decoder of the
		// library gives a tone of this strength
		int peak = 0;
		uint different = 0;
		for (uint i = 0; i + 1 < pcm.size(); i += 2) {
			peak = MAX<int>(peak, ABS<int>(pcm[i]));
			different += pcm[i] != pcm[i + 1];
		}

		TS_ASSERT(peak > 6500);
		TS_ASSERT(peak < 9500);
		TS_ASSERT_EQUALS(different, 0u);
	}

	void test_a_system_stream_with_sound_shows_its_picture_and_plays_its_sound() {
		using namespace QuickTimeMpegTest;
		SystemBuilder system;
		system.pack();
		system.packet(0xE0, flatVideo(), 90000);
		system.packet(0xC0, sineAudio(), 90000);
		system.end();

		QuickTimeModernSoundTest::Player player(QuickTime::kVersion5_02);
		TS_ASSERT(player.open(system.bytes()));
		if (!player.stream)
			return;

		TS_ASSERT_EQUALS(player.movie->box().width(), 32);
		player.movie->setCurrentTime(48);
		const Graphics::Surface *surface = player.movie->render();
		TS_ASSERT(surface != nullptr);
		if (surface) {
			uint8 red, green, blue;
			rgbAt(*surface, 8, 8, red, green, blue);
			TS_ASSERT_EQUALS((int)red, 176);
		}

		player.movie->setCurrentTime(0);
		player.start(0x10000, 1);
		const Common::Array<int16> pcm = player.run(100);
		int peak = 0;
		for (uint i = 0; i < pcm.size(); i++)
			peak = MAX<int>(peak, ABS<int>(pcm[i]));

		TS_ASSERT(peak > 6500);
	}

	void test_the_pictures_of_the_original_are_the_same_or_a_few_levels_away() {
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MPEG_REFS");
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (refs.empty())
			return;

		Common::Array<FrameRow> rows;
		if (!readFrameRows(refs + "/frames.tsv", rows))
			return;

		Common::String report;
		uint compared = 0;
		for (uint i = 0; i < rows.size(); i++) {
			const FrameRow &row = rows[i];
			Common::String path;
			if (row.name.hasPrefix("corpus/")) {
				if (corpus.empty())
					continue;

				path = corpus + "/mpeg/" + Common::String(row.name.c_str() + 7);
			} else {
				path = refs + "/files/" + Common::String(row.name.c_str() + 6);
			}

			Bytes file;
			Bytes expected;
			int width = 0;
			int height = 0;
			if (!QuickTimeAtomsFiles::readWholeFile(path, file) || !readPpm(refs + "/frames/" + row.file, width, height, expected))
				continue;

			Rig rig(QuickTime::kVersion5_02, false, row.depth == 16 ? 15 : (uint)row.depth);
			ModernMovie *movie = rig.openFile(file);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			movie->setCurrentTime(row.movieTime);
			const Graphics::Surface *surface = movie->render();
			TS_ASSERT(surface != nullptr);
			if (!surface || surface->w != width || surface->h != height) {
				report += Common::String::format("  %s at %d: the picture is not %dx%d\n", row.name.c_str(), row.movieTime, width, height);
				rig.runtime().closeMovie(movie);
				continue;
			}

			uint equal = 0;
			uint64 sum = 0;
			int worst = 0;
			for (int y = 0; y < height; y++) {
				for (int x = 0; x < width; x++) {
					uint8 rgb[3];
					rgbAt(*surface, x, y, rgb[0], rgb[1], rgb[2]);
					for (int c = 0; c < 3; c++) {
						const int difference = ABS<int>((int)rgb[c] - (int)expected[(y * width + x) * 3 + c]);
						equal += difference == 0;
						sum += difference;
						worst = MAX(worst, difference);
					}
				}
			}

			compared++;
			const double count = (double)width * height * 3;
			const bool exact = row.name.contains("flat__grid") || (row.name.contains("tiny__") && row.depth == 32);

			// at the depth of 16 bits the original adds noise to the luma, so that the pixels are a
			// level of 5 bits apart now and then
			const bool near = row.depth == 16 ? ((double)sum / count <= 4.0 && worst <= 24) :
				(equal >= count * 0.75 && (double)sum / count <= 0.6 && worst <= 24);
			if (exact ? equal != (uint)count : !near) {
				report += Common::String::format("  %s at %d, depth %d: %.1f%% equal, mean %.3f, worst %d\n", row.name.c_str(), row.movieTime, row.depth,
					100.0 * equal / count, (double)sum / count, worst);
			}

			rig.runtime().closeMovie(movie);
		}

		TS_WARN(Common::String::format("%u pictures compared\n%s", compared, report.c_str()).c_str());
		TS_ASSERT(compared > 0u);
		TS_ASSERT_EQUALS(report, "");
	}

	// The PCM that a movie gives from its start for a number of milliseconds is compared with what
	// the original gave its sound device. The original leaves out the first frame of the stream, so
	// its sound is a frame ahead, and the two are put side by side at the shift that fits best.
	void test_the_sound_of_the_original_is_the_same_but_for_rounding() {
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MPEG_REFS");
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (refs.empty() || corpus.empty())
			return;

		static const struct {
			const char *movie;
			const char *reference;
			uint ms;
		} files[] = {{"mp2_audio_only.mp2", "mp2_audio_only_0.raw", 2000}, {"mpeg1_system_av.mpg", "mpeg1_system_av_0.raw", 2700}};

		for (uint f = 0; f < ARRAYSIZE(files); f++) {
			Bytes file;
			Bytes reference;
			if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/mpeg/" + files[f].movie, file) ||
					!QuickTimeAtomsFiles::readWholeFile(refs + "/pcm/" + files[f].reference, reference))
				continue;

			QuickTimeModernSoundTest::Player player(QuickTime::kVersion5_02);
			TS_ASSERT(player.open(file));
			if (!player.stream)
				continue;

			player.start(0x10000, 1);
			const Common::Array<int16> ours = player.run(files[f].ms);
			const uint theirsFrames = reference.size() / 4;
			const uint oursFrames = ours.size() / 2;
			if (theirsFrames < 20000 || oursFrames < 20000)
				continue;

			// the left channels
			Common::Array<int16> theirs(theirsFrames);
			for (uint i = 0; i < theirsFrames; i++)
				theirs[i] = (int16)(reference[4 * i] | (reference[4 * i + 1] << 8));

			const uint first = 5000;
			const uint length = 20000;
			int bestShift = 0;
			uint64 bestSum = ~(uint64)0;
			for (int shift = -2000; shift <= 2000; shift++) {
				if ((int)first + shift < 0 || first + shift + length > oursFrames)
					continue;

				uint64 sum = 0;
				for (uint i = 0; i < 2000 && sum < bestSum; i++)
					sum += (uint64)ABS<int>((int)theirs[first + i] - (int)ours[2 * (first + shift + i)]);

				if (sum < bestSum) {
					bestSum = sum;
					bestShift = shift;
				}
			}

			int worst = 0;
			uint64 sum = 0;
			for (uint i = 0; i < length; i++) {
				const int difference = ABS<int>((int)theirs[first + i] - (int)ours[2 * (first + bestShift + i)]);
				worst = MAX(worst, difference);
				sum += difference;
			}

			TSM_ASSERT(files[f].movie, worst <= 2);
			TSM_ASSERT(files[f].movie, (double)sum / length < 0.7);

			// one frame of the stream, which the original leaves out at the start of its sound: the
			// library plays from the sample of the time
			TSM_ASSERT_EQUALS(files[f].movie, bestShift, 1152);
		}
	}
	// The streams of a system stream (5.02): the list with the streams and the one that plays

	static QuickTimeModern::MpegMediaHandler *mpegHandlerOf(ModernMovie *movie) {
		return movie && movie->trackAt(0) ? static_cast<QuickTimeModern::MpegMediaHandler *>(movie->trackAt(0)->handler()) : nullptr;
	}

	// Two streams of sound that start at different times, and one of pictures
	static Bytes twoAudioStreams() {
		using namespace QuickTimeMpegTest;
		SystemBuilder system;
		system.pack();
		system.packet(0xE0, flatVideo(), 90000);
		system.packet(0xC0, sineAudio(), 90000);
		system.packet(0xC1, sineAudio(), 270000);
		system.end();
		return system.bytes();
	}

	void test_the_list_of_the_streams_of_a_system_stream_names_the_streams_and_the_one_that_plays() {
		QuickTimeModernSoundTest::Player player(QuickTime::kVersion5_02);
		TS_ASSERT(player.open(twoAudioStreams()));
		QuickTimeModern::MpegMediaHandler *handler = mpegHandlerOf(player.movie);
		TS_ASSERT(handler != nullptr);
		if (!handler)
			return;

		Common::Array<QuickTimeModern::MpegStreamEntry> list;
		QuickTimeModern::MpegStreamChoice selected;
		TS_ASSERT_EQUALS(handler->audioStreamList(list, selected), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(list.size(), 2u);
		TS_ASSERT_EQUALS(list[0].atomId, 1024);
		TS_ASSERT_EQUALS(list[0].name, "1024");
		TS_ASSERT_EQUALS(list[1].atomId, 1025);
		TS_ASSERT_EQUALS(list[1].name, "1025");
		TS_ASSERT_EQUALS(selected.streamId, 0);
		TS_ASSERT_EQUALS(selected.subType, (uint32)MKTAG('m', '1', 'a', ' '));

		TS_ASSERT_EQUALS(handler->videoStreamList(list, selected), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(list.size(), 1u);
		TS_ASSERT_EQUALS(list[0].atomId, 1024);
		TS_ASSERT_EQUALS(selected.streamId, 0);
		TS_ASSERT_EQUALS(selected.subType, (uint32)MKTAG('m', '1', 'v', ' '));
	}

	void test_the_sound_of_the_stream_that_is_chosen_plays_in_place_of_the_first() {
		QuickTimeModernSoundTest::Player player(QuickTime::kVersion5_02);
		TS_ASSERT(player.open(twoAudioStreams()));
		QuickTimeModern::MpegMediaHandler *handler = mpegHandlerOf(player.movie);
		TS_ASSERT(handler != nullptr);
		if (!handler)
			return;

		TS_ASSERT_EQUALS(handler->streamInfo().frames[0].time, 90000);

		QuickTimeModern::MpegStreamChoice choice;
		choice.subType = MKTAG('m', '1', 'a', ' ');
		choice.streamId = 1;
		TS_ASSERT_EQUALS(handler->selectStream(true, choice), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(handler->streamInfo().frames[0].time, 270000);

		Common::Array<QuickTimeModern::MpegStreamEntry> list;
		QuickTimeModern::MpegStreamChoice selected;
		TS_ASSERT_EQUALS(handler->audioStreamList(list, selected), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(selected.streamId, 1);

		// The picture is the one of the video stream still, and the sound plays
		player.movie->setCurrentTime(48);
		const Graphics::Surface *surface = player.movie->render();
		TS_ASSERT(surface != nullptr);
		if (surface) {
			uint8 red, green, blue;
			rgbAt(*surface, 8, 8, red, green, blue);
			TS_ASSERT_EQUALS((int)red, 176);
		}

		// A stream that the stream does not have is refused, and the one that plays stays
		choice.streamId = 5;
		TS_ASSERT_EQUALS(handler->selectStream(true, choice), (QuickTime::ComponentResult)QuickTimeModern::kParamErr);
		TS_ASSERT_EQUALS(handler->audioStreamList(list, selected), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(selected.streamId, 1);
	}

	void test_the_releases_before_5_02_have_no_list_of_the_streams() {
		QuickTimeModernSoundTest::Player player(QuickTime::kVersion4_12);
		if (!player.open(twoAudioStreams()))
			return;

		QuickTimeModern::MpegMediaHandler *handler = mpegHandlerOf(player.movie);
		if (!handler)
			return;

		Common::Array<QuickTimeModern::MpegStreamEntry> list;
		QuickTimeModern::MpegStreamChoice selected;
		TS_ASSERT_EQUALS(handler->audioStreamList(list, selected), QuickTime::kBadComponentSelector);
		TS_ASSERT_EQUALS(handler->selectStream(true, selected), QuickTime::kBadComponentSelector);
	}
};
