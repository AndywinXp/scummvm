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
#include "video/quicktime/modern/mpeg_import.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/mpeg_support.h"

// The importer of MPEG-1 streams of QuickTime 5.02: the movie that it makes of a system stream, a
// video stream or an audio stream. The expected values of the streams that the test puts together
// are worked out from the rules of the format. The files of the corpus and the files of the
// references are compared with the answers of the original QuickTime engine for the same files,
// which QUICKTIME_MPEG_REFS names: the folder holds structure_502.tsv (the name, whether the movie
// opens, its time scale, duration, box and track, and the time atom of the description) and the
// files of its "files" folder. QUICKTIME_TEST_MOVIES names the corpus. A movie that differs has a
// reason that this test lists, so that it fails when a movie that should differ is equal (the list
// is out of date) as well as when one that should be equal is not.
class QuickTimeModernMpegImportTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeMpegTest::Bytes Bytes;

	struct Imported {
		QuickTime::ComponentResult result;
		QuickTime::MovieInfo info;
		Imported() : result(-1) {}
	};

	static void importFile(const Bytes &file, Imported &out) {
		QuickTime::Version version = QuickTime::kVersion5_02;
		Common::ScopedPtr<QuickTime::MovieImporter> importer(QuickTimeModern::createMpegImporter(version));
		Common::MemoryReadStream stream(file.data(), file.size());
		out.result = importer->import(&stream, out.info);
	}

	// 25 pictures a second, five pictures, the last one starting 14400 ticks after the first
	static Bytes videoStream() {
		using namespace QuickTimeMpegTest;
		Bytes out = sequenceHeader(160, 120, 1, 3);
		append(out, groupHeader());
		append(out, picture(0, QuickTime::kMpegIntraPicture, 40));
		append(out, picture(3, QuickTime::kMpegPredictedPicture, 40));
		append(out, picture(1, QuickTime::kMpegBidirectionalPicture, 40));
		append(out, picture(2, QuickTime::kMpegBidirectionalPicture, 40));
		append(out, groupHeader());
		append(out, picture(0, QuickTime::kMpegIntraPicture, 40));
		return out;
	}

	static Bytes audioStream(uint frames) {
		Bytes out;
		for (uint i = 0; i < frames; i++)
			QuickTimeMpegTest::append(out, QuickTimeMpegTest::audioFrame(8, 0, true, false, 417));

		return out;
	}

	// The record of the time atom of a description: the numbers of a Windows machine
	static uint32 recordNumber(const Common::Array<byte> &data, uint index) {
		// the header of the container, then the root atom and the time atom, each with a header of
		// 20 bytes
		const uint offset = 12 + 20 + 20 + 4 * index;
		return (uint32)data[offset] | ((uint32)data[offset + 1] << 8) | ((uint32)data[offset + 2] << 16) | ((uint32)data[offset + 3] << 24);
	}

	struct Row {
		Common::String name;
		Common::String status;
		int timeScale, duration, top, left, bottom, right, tracks, mediaScale, mediaDuration, samples, width, height;
		Common::String mediaType;
		Common::String timeAtom;
		Row() : timeScale(0), duration(0), top(0), left(0), bottom(0), right(0), tracks(0), mediaScale(0), mediaDuration(0), samples(0), width(0), height(0) {}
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

	static bool readRows(const Common::String &path, Common::Array<Row> &rows) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::Array<Common::String> lines;
		split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> f;
			split(lines[i], '\t', f);
			if (lines[i].empty() || lines[i][0] == '#' || f.size() < 16)
				continue;

			Row row;
			row.name = f[0];
			row.status = f[1];
			row.timeScale = atoi(f[2].c_str());
			row.duration = atoi(f[3].c_str());
			row.top = atoi(f[4].c_str());
			row.left = atoi(f[5].c_str());
			row.bottom = atoi(f[6].c_str());
			row.right = atoi(f[7].c_str());
			row.tracks = atoi(f[8].c_str());
			row.mediaType = f[9];
			row.mediaScale = atoi(f[10].c_str());
			row.mediaDuration = atoi(f[11].c_str());
			row.samples = atoi(f[12].c_str());
			row.width = atoi(f[13].c_str());
			row.height = atoi(f[14].c_str());
			row.timeAtom = f[15];
			rows.push_back(row);
		}

		return true;
	}

	static Common::String hexOf(const byte *data, uint size) {
		Common::String out;
		for (uint i = 0; i < size; i++)
			out += Common::String::format("%02x", data[i]);

		return out;
	}

	// What this library does not make as the original does, and why
	struct Known {
		const char *name;
		const char *why;
	};

	static const char *shortStream() {
		return "the original counts the time of the last picture of a stream whose last picture starts in its first 33000 bytes or so, the library never does";
	}

	static const char *damaged() { return "the original stops in the middle of the file: it gives no answer"; }

	static const char *tailScan() {
		return "the original finds the last picture of a longer stream from the tail of the file and sometimes counts its time too";
	}

	static const Known *known(uint &count) {
		static const Known list[] = {
			{"files/dmg__trunc_20000.mpg", shortStream()},
			{"files/dmg__trunc_3000.mpg", shortStream()},
			{"files/dmg__trunc_m1v_300.m1v", shortStream()},
			{"files/dmg__trunc_m1v_5000.m1v", shortStream()},
			{"files/dmg__trunc_100.mpg", damaged()},
			{"files/dmg__pack_syshdr.mpg", damaged()},
			{"files/tiny__f4_128x96.m1v", shortStream()},
			{"files/tiny__f4_32x32.m1v", shortStream()},
			{"files/var2__vs_bf0_r25_n10.mpg", shortStream()},
			{"files/var2__vs_bf0_r25_n13.mpg", shortStream()},
			{"files/var2__vs_bf0_r25_n2.mpg", shortStream()},
			{"files/var2__vs_bf0_r25_n5.mpg", shortStream()},
			{"files/var2__vs_bf2_r25_n10.mpg", shortStream()},
			{"files/var2__vs_bf2_r25_n13.mpg", shortStream()},
			{"files/var2__vs_bf2_r25_n2.mpg", shortStream()},
			{"files/var2__vs_bf2_r25_n20.mpg", shortStream()},
			{"files/var2__vs_bf2_r25_n30.mpg", shortStream()},
			{"files/var2__vs_bf2_r25_n34.mpg", shortStream()},
			{"files/var2__vs_bf2_r25_n5.mpg", shortStream()},
			{"files/var3__ve_bf0_r25_n10.m1v", shortStream()},
			{"files/var3__ve_bf0_r25_n20.m1v", shortStream()},
			{"files/var3__ve_bf0_r25_n30.m1v", shortStream()},
			{"files/var3__ve_bf0_r25_n36.m1v", shortStream()},
			{"files/var6__ve_n36.m1v", shortStream()},
			{"files/var7__ve_q1_n36.m1v", shortStream()},
			{"files/var8__pad_40960.m1v", shortStream()},
			{"files/var2__vs_bf2_r25_n46.mpg", tailScan()},
			{"files/var2__vs_bf2_r25_n60.mpg", tailScan()},
			{"files/var__vs_odd322.mpg", tailScan()},
			{"files/var__ve_odd322.m1v", tailScan()},
			{"files/var__vs_p30.mpg", tailScan()},
			{"files/var__vs_p23976.mpg", tailScan()}
		};
		count = ARRAYSIZE(list);
		return list;
	}

	static const char *explained(const Common::String &name) {
		uint count = 0;
		const Known *list = known(count);
		for (uint i = 0; i < count; i++) {
			if (name == list[i].name)
				return list[i].why;
		}

		return nullptr;
	}

	// What of the movie is not what the original made, as the names of the fields; empty when the
	// movie is the same
	static Common::String differences(const Row &row, const Imported &imported) {
		if (row.status != "1")
			return imported.result != QuickTime::kNoErr ? Common::String() : "the file opens";

		if (imported.result != QuickTime::kNoErr || imported.info.tracks.empty())
			return "the file does not open";

		const QuickTime::MovieInfo &info = imported.info;
		const QuickTime::TrackInfo &track = info.tracks[0];
		const QuickTime::MediaInfo &media = track.media;
		Common::String out;
		if ((int)info.timeScale != row.timeScale)
			out += " timeScale";

		if ((int)info.duration != row.duration)
			out += Common::String::format(" duration(%d, not %d)", (int)info.duration, row.duration);

		if ((int)(track.width >> 16) != row.width || (int)(track.height >> 16) != row.height)
			out += Common::String::format(" size(%dx%d, not %dx%d)", (int)(track.width >> 16), (int)(track.height >> 16), row.width, row.height);

		if ((int)media.timeScale != row.mediaScale)
			out += " mediaScale";

		if ((int)media.duration != row.mediaDuration)
			out += " mediaDuration";

		if ((int)media.samples.sampleCount() != row.samples)
			out += " samples";

		const Common::Array<byte> &data = media.samples.descriptions[0].data;
		if (row.timeAtom != hexOf(&data[data.size() - 24], 24))
			out += " timeAtom(" + hexOf(&data[data.size() - 24], 24) + ", not " + row.timeAtom + ")";

		return out;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_video_stream_makes_a_movie_with_one_track_on_the_clock_of_the_stream() {
		Imported imported;
		const Bytes file = videoStream();
		importFile(file, imported);
		TS_ASSERT_EQUALS(imported.result, QuickTime::kNoErr);

		const QuickTime::MovieInfo &info = imported.info;
		TS_ASSERT_EQUALS(info.timeScale, 600u);
		TS_ASSERT_EQUALS(info.duration, 96u);
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);

		const QuickTime::TrackInfo &track = info.tracks[0];
		TS_ASSERT_EQUALS(track.id, 1u);
		TS_ASSERT_EQUALS(track.width, 160 << 16);
		TS_ASSERT_EQUALS(track.height, 120 << 16);
		TS_ASSERT_EQUALS(track.duration, 96u);
		TS_ASSERT_EQUALS(track.edits.size(), 1u);
		TS_ASSERT_EQUALS(track.edits[0].duration, 96u);
		TS_ASSERT_EQUALS(track.edits[0].mediaTime, 0);
		TS_ASSERT_EQUALS(track.edits[0].rate, 0x10000);

		const QuickTime::MediaInfo &media = track.media;
		TS_ASSERT_EQUALS(media.timeScale, 90000u);
		TS_ASSERT_EQUALS(media.duration, 14400u);
		TS_ASSERT_EQUALS(media.type, MKTAG('m', '1', 'v', ' '));
		TS_ASSERT_EQUALS(media.graphicsMode, 0x40);
		TS_ASSERT_EQUALS(media.opColor[0], 0x8000);
	}

	void test_the_media_is_the_whole_stream_as_one_sample() {
		Imported imported;
		const Bytes file = videoStream();
		importFile(file, imported);
		TS_ASSERT_EQUALS(imported.result, QuickTime::kNoErr);

		const QuickTime::SampleTable &table = imported.info.tracks[0].media.samples;
		TS_ASSERT_EQUALS(table.sampleCount(), 1u);
		TS_ASSERT_EQUALS(table.sizes.size(), 1u);
		TS_ASSERT_EQUALS(table.sizes[0], (uint32)file.size());
		TS_ASSERT_EQUALS(table.chunkOffsets.size(), 1u);
		TS_ASSERT_EQUALS(table.chunkOffsets[0], 0u);
		TS_ASSERT_EQUALS(table.descriptions.size(), 1u);
		TS_ASSERT_EQUALS(table.descriptions[0].format, MKTAG('m', '1', 'v', ' '));
		TS_ASSERT_EQUALS(table.timeToSample[0].count, 1u);
		TS_ASSERT_EQUALS(table.timeToSample[0].duration, 14400u);
	}

	void test_the_stream_that_follows_zeros_is_read_from_where_it_starts() {
		Bytes file;
		QuickTimeMpegTest::fill(file, 64, 0);
		QuickTimeMpegTest::append(file, videoStream());
		QuickTimeMpegTest::fill(file, 10000, 0xAA);

		Imported imported;
		importFile(file, imported);
		TS_ASSERT_EQUALS(imported.result, QuickTime::kNoErr);

		const QuickTime::SampleTable &table = imported.info.tracks[0].media.samples;
		TS_ASSERT_EQUALS(table.chunkOffsets[0], 64u);
		TS_ASSERT_EQUALS(table.sizes[0], (uint32)(file.size() - 64));
	}

	void test_the_time_atom_of_the_description_holds_the_times_of_the_stream() {
		Imported imported;
		importFile(videoStream(), imported);
		TS_ASSERT_EQUALS(imported.result, QuickTime::kNoErr);

		const Common::Array<byte> &data = imported.info.tracks[0].media.samples.descriptions[0].data;
		TS_ASSERT_EQUALS(data.size(), 76u);
		TS_ASSERT_EQUALS(recordNumber(data, 0), 0u);
		TS_ASSERT_EQUALS(recordNumber(data, 1), 0u);
		TS_ASSERT_EQUALS(recordNumber(data, 2), 14400u);
		TS_ASSERT_EQUALS(recordNumber(data, 3), 0u);
		TS_ASSERT_EQUALS(recordNumber(data, 4), 0u);
	}

	void test_a_system_stream_makes_a_track_of_the_type_mpeg() {
		using namespace QuickTimeMpegTest;
		SystemBuilder system;
		system.pack();
		Bytes video = sequenceHeader(176, 144, 1, 3);
		append(video, groupHeader());
		append(video, picture(0, QuickTime::kMpegIntraPicture, 200));
		system.packet(0xE0, video, 90000);
		system.packet(0xE0, picture(1, QuickTime::kMpegPredictedPicture, 200));
		system.packet(0xC0, audioStream(4), 90000);
		system.end();

		Imported imported;
		importFile(system.bytes(), imported);
		TS_ASSERT_EQUALS(imported.result, QuickTime::kNoErr);
		TS_ASSERT_EQUALS(imported.info.tracks.size(), 1u);

		const QuickTime::TrackInfo &track = imported.info.tracks[0];
		TS_ASSERT_EQUALS(track.media.type, MKTAG('M', 'P', 'E', 'G'));
		TS_ASSERT_EQUALS(track.media.samples.descriptions[0].format, MKTAG('m', '1', 's', ' '));
		TS_ASSERT_EQUALS(track.width, 176 << 16);
		TS_ASSERT_EQUALS(track.height, 144 << 16);

		// from the first time of the stream, 90000, to the start of the last frame of sound: 90000 +
		// 3 * 2351
		TS_ASSERT_EQUALS(track.media.duration, 7053u);
		const Common::Array<byte> &data = track.media.samples.descriptions[0].data;
		TS_ASSERT_EQUALS(recordNumber(data, 0), 90000u);
		TS_ASSERT_EQUALS(recordNumber(data, 2), 97053u);
	}

	void test_an_audio_stream_makes_a_track_without_a_picture() {
		Imported imported;
		importFile(audioStream(10), imported);
		TS_ASSERT_EQUALS(imported.result, QuickTime::kNoErr);

		const QuickTime::TrackInfo &track = imported.info.tracks[0];
		TS_ASSERT_EQUALS(track.width, 0);
		TS_ASSERT_EQUALS(track.height, 0);
		TS_ASSERT_EQUALS(track.media.type, MKTAG('m', '1', 'a', ' '));
		TS_ASSERT_EQUALS(track.media.duration, 9u * 2351u);

		// the data rate that the frames say: 128000 bits a second
		const Common::Array<byte> &data = track.media.samples.descriptions[0].data;
		TS_ASSERT_EQUALS(recordNumber(data, 5), 16000u);
	}

	void test_the_picture_gets_the_size_that_the_shape_of_its_pixels_asks_for() {
		static const struct {
			uint width, height, aspect;
			int32 trackWidth, trackHeight;
		} sizes[] = {
			{320, 240, 1, 320, 240},
			{352, 240, 12, 320, 240},
			{48, 48, 8, 48, 44},
			{240, 180, 1, 240, 180}
		};

		for (uint i = 0; i < ARRAYSIZE(sizes); i++) {
			QuickTime::MpegSequenceHeader header;
			header.width = (uint16)sizes[i].width;
			header.height = (uint16)sizes[i].height;
			header.aspectCode = (byte)sizes[i].aspect;
			int32 width = 0;
			int32 height = 0;
			QuickTimeModern::mpegPictureSize(header, width, height);
			TS_ASSERT_EQUALS(width, sizes[i].trackWidth);
			TS_ASSERT_EQUALS(height, sizes[i].trackHeight);
		}
	}

	void test_the_streams_of_mpeg_two_are_refused() {
		using namespace QuickTimeMpegTest;
		Bytes video = sequenceHeader(720, 576, 2, 3);
		put(video, 0x1B5, 4);
		put(video, 0x14820001, 4);
		put(video, 0x1B8, 4);
		put(video, 0x00080040, 4);
		append(video, picture(0, QuickTime::kMpegIntraPicture, 200));

		Imported imported;
		importFile(video, imported);
		TS_ASSERT_EQUALS(imported.result, QuickTimeModern::kCantFindHandler);
		TS_ASSERT(imported.info.tracks.empty());
	}

	void test_a_file_that_holds_no_stream_is_refused() {
		Bytes noise;
		uint32 seed = 99;
		for (int i = 0; i < 3000; i++) {
			seed = seed * 1103515245 + 12345;
			noise.push_back((byte)(seed >> 16));
		}

		Imported imported;
		importFile(noise, imported);
		TS_ASSERT_EQUALS(imported.result, QuickTimeModern::kCantFindHandler);
	}

	void test_a_stream_with_a_sequence_header_and_no_picture_is_refused() {
		Bytes header = QuickTimeMpegTest::sequenceHeader(160, 120, 1, 3);
		QuickTimeMpegTest::append(header, QuickTimeMpegTest::groupHeader());
		QuickTimeMpegTest::fill(header, 200, 0x55);

		Imported imported;
		importFile(header, imported);
		TS_ASSERT_EQUALS(imported.result, QuickTimeModern::kCantFindHandler);
	}

	void test_the_importer_recognises_the_streams_that_it_reads() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		Common::ScopedPtr<QuickTime::MovieImporter> importer(QuickTimeModern::createMpegImporter(version));

		const Bytes video = videoStream();
		Common::MemoryReadStream videoStreamBytes(video.data(), video.size());
		TS_ASSERT(importer->recognizes(&videoStreamBytes));

		const Bytes noise = QuickTimeMpegTest::fromHex("0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20");
		Common::MemoryReadStream noiseBytes(noise.data(), noise.size());
		TS_ASSERT(!importer->recognizes(&noiseBytes));
	}

	void test_the_movies_of_the_files_are_the_ones_of_the_original_or_have_a_reason_not_to_be() {
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MPEG_REFS");
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (refs.empty())
			return;

		Common::Array<Row> rows;
		if (!readRows(refs + "/structure_502.tsv", rows))
			return;

		Common::String report;
		uint compared = 0, equal = 0, wronglyEqual = 0, wronglyDifferent = 0;
		for (uint i = 0; i < rows.size(); i++) {
			const Row &row = rows[i];
			Common::String path;
			if (row.name.hasPrefix("corpus/")) {
				if (corpus.empty())
					continue;

				path = corpus + "/mpeg/" + Common::String(row.name.c_str() + 7);
			} else {
				path = refs + "/files/" + Common::String(row.name.c_str() + 6);
			}

			Bytes file;
			if (!QuickTimeAtomsFiles::readWholeFile(path, file) || row.status == "crash")
				continue;

			Imported imported;
			importFile(file, imported);
			compared++;

			const Common::String difference = differences(row, imported);
			const bool same = difference.empty();
			const char *why = explained(row.name);
			if (same)
				equal++;

			if (same && why) {
				wronglyEqual++;
				report += Common::String::format("  %s: equal to the original, so the reason is out of date\n", row.name.c_str());
			} else if (!same && !why) {
				wronglyDifferent++;
				report += Common::String::format("  %s: not what the original made:%s\n", row.name.c_str(), difference.c_str());
			}
		}

		TS_WARN(Common::String::format("%u files compared: %u equal\n%s", compared, equal, report.c_str()).c_str());
		TS_ASSERT(compared > 0u);
		TS_ASSERT_EQUALS(wronglyEqual, 0u);
		TS_ASSERT_EQUALS(wronglyDifferent, 0u);
	}
};
