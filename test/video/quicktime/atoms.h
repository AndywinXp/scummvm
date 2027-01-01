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

#include "test/video/quicktime/atoms_builder.h"
#include "video/quicktime/common/atoms.h"

class QuickTimeAtomsParseTestSuite : public CxxTest::TestSuite {
public:

	static bool parseBytes(const QuickTimeTestAtoms::Bytes &bytes, QuickTime::MovieInfo &info,
			QuickTime::Version version = QuickTime::kVersion2_12) {
		using namespace QuickTimeTestAtoms;
		MovieStream movie(bytes);
		return QuickTime::parse(movie.stream(), version, info);
	}

	static Common::Array<QuickTimeTestAtoms::TrackSpec> oneVideoTrack() {
		using namespace QuickTimeTestAtoms;
		Common::Array<TrackSpec> tracks;
		tracks.push_back(videoTrack(10, 40));
		tracks[0].duration = 400;
		return tracks;
	}

	void test_movie_header() {
		using namespace QuickTimeTestAtoms;

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 4000, Common::Array<TrackSpec>()), info));
		TS_ASSERT_EQUALS(info.timeScale, 600);
		TS_ASSERT_EQUALS(info.duration, 4000u);
		TS_ASSERT_EQUALS(info.creationTime, 0xD0000000u);
		TS_ASSERT_EQUALS(info.modificationTime, 0xD0000001u);
		TS_ASSERT_EQUALS(info.preferredRate, 0x10000);
		TS_ASSERT_EQUALS(info.preferredVolume, 0x100);
		TS_ASSERT_EQUALS(info.matrix.m[1][1], 0x10000);
		TS_ASSERT_EQUALS(info.matrix.m[2][2], 0x40000000);
		TS_ASSERT_EQUALS(info.previewTime, 11);
		TS_ASSERT_EQUALS(info.previewDuration, 22);
		TS_ASSERT_EQUALS(info.posterTime, 33);
		TS_ASSERT_EQUALS(info.selectionTime, 44);
		TS_ASSERT_EQUALS(info.selectionDuration, 55);
		TS_ASSERT_EQUALS(info.currentTime, 66);
		TS_ASSERT_EQUALS(info.nextTrackId, 77u);
		TS_ASSERT_EQUALS(info.tracks.size(), 0u);
		TS_ASSERT(!info.headerWasCompressed);
	}

	void test_movie_without_header_or_scale_is_refused() {
		using namespace QuickTimeTestAtoms;

		QuickTime::MovieInfo info;
		TS_ASSERT(!parseBytes(atom("moov", Bytes()), info));
		TS_ASSERT(!parseBytes(atom("moov", mvhd(0, 100)), info));
		TS_ASSERT(!parseBytes(Bytes(), info));
		TS_ASSERT(!parseBytes(atom("mdat", Bytes()), info));

		// a movie header that stops before its matrix
		Bytes shortHeader = atom("mvhd", Writer().u32(0).u32(0).u32(0).u32(600).u32(100).data());
		TS_ASSERT(!parseBytes(atom("moov", shortHeader), info));
	}

	void test_top_level_walk() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks = oneVideoTrack();
		Bytes moovAtom = moov(600, 400, tracks);
		Bytes junk = Writer().zeros(100).data();

		// the movie header first, last, after small and large atoms, after atoms of every ignored
		// kind
		Bytes front = join(moovAtom, atom("mdat", junk));
		Bytes ignored = join(atom("ftyp", junk), atom("wide", Bytes()), atom("free", junk), atom("skip", junk));
		ignored = join(ignored, atom("pnot", junk), atom("mdat", junk), atom("zzzz", junk), moovAtom);

		const Bytes files[] = {front, ignored, join(atomWide("mdat", junk), moovAtom), join(atom("free", Bytes()), atomWide("wide", Bytes()), moovAtom)};
		for (int i = 0; i < 4; i++) {
			QuickTime::MovieInfo info;
			TS_ASSERT(parseBytes(files[i], info));
			TS_ASSERT_EQUALS(info.tracks.size(), 1u);
			TS_ASSERT_EQUALS(info.duration, 400u);
		}
	}

	void test_atom_with_size_zero_runs_to_the_end() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks = oneVideoTrack();
		Bytes moovAtom = moov(600, 400, tracks);

		// an 'mdat' that runs to the end hides what follows; a final 'moov' with size 0 is read
		QuickTime::MovieInfo info;
		TS_ASSERT(!parseBytes(join(atomToEnd("mdat", Bytes()), moovAtom), info));

		Bytes content = Bytes(moovAtom);
		Bytes last = Writer().u32(0).tag("moov").bytes(Bytes(content.data() + 8, content.size() - 8)).data();
		TS_ASSERT(parseBytes(join(atom("mdat", Writer().zeros(10).data()), last), info));
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);
	}

	void test_atom_sizes_that_overflow_end_the_walk() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks = oneVideoTrack();
		Bytes moovAtom = moov(600, 400, tracks);
		const uint64 sizes[] = {0xFFFFFFFFFFFFFFFFULL, 0x8000000000000000ULL, 0xFFFFFFFFFFFFFFF0ULL, 0x100000000ULL, 15, 16};

		for (int i = 0; i < 6; i++) {
			Bytes bad = Writer().u32(1).tag("mdat").u64(sizes[i]).data();
			QuickTime::MovieInfo info;
			bool found = parseBytes(join(bad, moovAtom), info);
			// a size of 16 is an atom without content, the next one is found
			TS_ASSERT_EQUALS(found, i == 5);

			// the same inside the movie header
			Bytes inner = Writer().u32(1).tag("junk").u64(sizes[i]).zeros(20).data();
			Bytes content(moovAtom.data() + 8, moovAtom.size() - 8);
			parseBytes(atom("moov", join(inner, content)), info);
		}
	}

	void test_wide_movie_atom() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks = oneVideoTrack();
		Bytes moovAtom = moov(600, 400, tracks);
		Bytes content(moovAtom.data() + 8, moovAtom.size() - 8);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(atomWide("moov", content), info));
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);
	}

	void test_second_movie_header_is_used_when_the_first_is_unusable() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks = oneVideoTrack();
		Bytes broken = atom("moov", mvhd(0, 0));

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(join(broken, moov(600, 400, tracks)), info));
		TS_ASSERT_EQUALS(info.timeScale, 600);

		// the first usable one wins
		Common::Array<TrackSpec> none;
		TS_ASSERT(parseBytes(join(moov(600, 400, tracks), moov(1000, 5, none)), info));
		TS_ASSERT_EQUALS(info.timeScale, 600);
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);
	}

	void test_track_header() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks;
		TrackSpec t = videoTrack(4, 100);
		t.id = 7;
		t.flags = 0x000005;
		t.duration = 400;
		t.layer = -3;
		t.alternateGroup = 2;
		t.volume = 0x80;
		t.width = 320;
		t.height = 240;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 400, tracks), info));
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);

		const QuickTime::TrackInfo &track = info.tracks[0];
		TS_ASSERT(track.hasTkhd);
		TS_ASSERT_EQUALS(track.id, 7u);
		TS_ASSERT_EQUALS(track.flags, 5u);
		TS_ASSERT(track.enabled());
		TS_ASSERT(!track.inMovie());
		TS_ASSERT_EQUALS(track.duration, 400u);
		TS_ASSERT_EQUALS(track.layer, -3);
		TS_ASSERT_EQUALS(track.alternateGroup, 2);
		TS_ASSERT_EQUALS(track.volume, 0x80);
		TS_ASSERT_EQUALS(track.width, 320 << 16);
		TS_ASSERT_EQUALS(track.height, 240 << 16);
		TS_ASSERT_EQUALS(track.matrix.m[0][0], 0x10000);
		TS_ASSERT(info.trackById(7) == &track);
		TS_ASSERT(info.trackById(8) == nullptr);
	}

	void test_media_header_and_handlers() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(4, 100, 1000);
		t.language = 5;
		t.quality = 0x400;

		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);
		TrackSpec s = soundTrack(100, 50, 8000);
		tracks.push_back(s);
		TrackSpec x = videoTrack(1, 1);
		x.mediaType = "xxxx";
		tracks.push_back(x);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 400, tracks), info));
		TS_ASSERT_EQUALS(info.tracks.size(), 3u);

		const QuickTime::MediaInfo &video = info.tracks[0].media;
		TS_ASSERT(video.hasMdhd);
		TS_ASSERT(video.hasHdlr);
		TS_ASSERT_EQUALS(video.timeScale, 1000);
		TS_ASSERT_EQUALS(video.duration, 400u);
		TS_ASSERT_EQUALS(video.language, 5);
		TS_ASSERT_EQUALS(video.quality, 0x400);
		TS_ASSERT_EQUALS(video.type, MKTAG('v', 'i', 'd', 'e'));
		TS_ASSERT_EQUALS(video.kind, QuickTime::kMediaVideo);
		TS_ASSERT_EQUALS(video.handler.type, MKTAG('m', 'h', 'l', 'r'));
		TS_ASSERT(video.handler.name == "Media");
		TS_ASSERT_EQUALS(video.dataHandler.type, MKTAG('d', 'h', 'l', 'r'));
		TS_ASSERT_EQUALS(video.dataHandler.subType, MKTAG('a', 'l', 'i', 's'));
		TS_ASSERT(video.dataHandler.name == "Handler");

		TS_ASSERT_EQUALS(info.tracks[1].media.kind, QuickTime::kMediaSound);
		TS_ASSERT_EQUALS(info.tracks[2].media.kind, QuickTime::kMediaOther);
		TS_ASSERT_EQUALS(info.tracks[2].media.type, MKTAG('x', 'x', 'x', 'x'));

		TS_ASSERT_EQUALS(QuickTime::mediaKindOf(MKTAG('t', 'e', 'x', 't')), QuickTime::kMediaText);
		TS_ASSERT_EQUALS(QuickTime::mediaKindOf(MKTAG('s', 'p', 'r', 't')), QuickTime::kMediaSprite);
		TS_ASSERT_EQUALS(QuickTime::mediaKindOf(MKTAG('m', 'u', 's', 'i')), QuickTime::kMediaMusic);
		TS_ASSERT_EQUALS(QuickTime::mediaKindOf(MKTAG('M', 'P', 'E', 'G')), QuickTime::kMediaMpeg);
		TS_ASSERT_EQUALS(QuickTime::mediaKindOf(MKTAG('t', 'm', 'c', 'd')), QuickTime::kMediaTimecode);
	}

	void test_video_description() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(4, 100);
		t.descriptions.clear();
		t.descriptions.push_back(videoDescription("cvid", 160, 120, 24, -1));
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 400, tracks), info));
		const QuickTime::SampleTable &table = info.tracks[0].media.samples;
		TS_ASSERT(table.hasStsd);
		TS_ASSERT_EQUALS(table.descriptions.size(), 1u);

		const QuickTime::SampleDescription &d = table.descriptions[0];
		TS_ASSERT_EQUALS(d.kind, QuickTime::kMediaVideo);
		TS_ASSERT_EQUALS(d.format, MKTAG('c', 'v', 'i', 'd'));
		TS_ASSERT_EQUALS(d.dataRefIndex, 1);
		TS_ASSERT_EQUALS(d.video.version, 0);
		TS_ASSERT_EQUALS(d.video.vendor, MKTAG('t', 'e', 's', 't'));
		TS_ASSERT_EQUALS(d.video.spatialQuality, 512u);
		TS_ASSERT_EQUALS(d.video.width, 160);
		TS_ASSERT_EQUALS(d.video.height, 120);
		TS_ASSERT_EQUALS(d.video.hRes, 0x480000);
		TS_ASSERT_EQUALS(d.video.vRes, 0x480000);
		TS_ASSERT_EQUALS(d.video.frameCount, 1);
		TS_ASSERT(d.video.compressorName == "Test codec");
		TS_ASSERT_EQUALS(d.video.depth, 24);
		TS_ASSERT_EQUALS(d.video.clutId, -1);
		TS_ASSERT(!d.video.hasColorTable);
		TS_ASSERT_EQUALS(d.data.size(), 70u);
		TS_ASSERT_EQUALS(table.description(1), &d);
		TS_ASSERT(table.description(0) == nullptr);
		TS_ASSERT(table.description(2) == nullptr);
	}

	void test_video_description_with_color_table_and_extensions() {
		using namespace QuickTimeTestAtoms;

		Writer w;
		Bytes base = videoDescription("rle ", 8, 8, 4, 0);
		w.bytes(base);
		w.u32(0x1234).u16(0x8000).u16(1);  // seed, flags, size = entries - 1
		w.u16(0).u16(0x1111).u16(0x2222).u16(0x3333);
		w.u16(1).u16(0xAAAA).u16(0xBBBB).u16(0xCCCC);
		w.u32(12).tag("gama").u32(0x00023333);
		w.u32(10).tag("fiel").u16(0x0201);
		Bytes entry = w.data();
		entry[3] = (byte)entry.size();

		TrackSpec t = videoTrack(2, 100);
		t.descriptions.clear();
		t.descriptions.push_back(entry);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 200, tracks), info));
		const QuickTime::SampleDescription &d = info.tracks[0].media.samples.descriptions[0];
		TS_ASSERT(d.video.hasColorTable);
		TS_ASSERT_EQUALS(d.video.colorTable.seed, 0x1234u);
		TS_ASSERT_EQUALS(d.video.colorTable.flags, 0x8000);
		TS_ASSERT_EQUALS(d.video.colorTable.entries.size(), 2u);
		TS_ASSERT_EQUALS(d.video.colorTable.entries[1].value, 1);
		TS_ASSERT_EQUALS(d.video.colorTable.entries[1].green, 0xBBBB);
		TS_ASSERT_EQUALS(d.extensions.size(), 2u);
		TS_ASSERT_EQUALS(d.extensions[0].type, MKTAG('g', 'a', 'm', 'a'));
		TS_ASSERT_EQUALS(d.extensions[0].data.size(), 4u);
		TS_ASSERT_EQUALS(d.extensions[1].type, MKTAG('f', 'i', 'e', 'l'));
		TS_ASSERT_EQUALS(d.extensions[1].data.size(), 2u);
		TS_ASSERT_EQUALS(d.data.size(), entry.size() - 16);
	}

	void test_eight_bit_description_without_table_keeps_its_extensions() {
		using namespace QuickTimeTestAtoms;

		Writer w;
		w.bytes(videoDescription("rle ", 8, 8, 8, 0));
		w.u32(12).tag("gama").u32(0x00023333);
		Bytes entry = w.data();
		entry[3] = (byte)entry.size();

		TrackSpec t = videoTrack(2, 100);
		t.descriptions.clear();
		t.descriptions.push_back(entry);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 200, tracks), info));
		const QuickTime::SampleDescription &d = info.tracks[0].media.samples.descriptions[0];
		TS_ASSERT(!d.video.hasColorTable);
		TS_ASSERT_EQUALS(d.extensions.size(), 1u);
		TS_ASSERT_EQUALS(d.extensions[0].type, MKTAG('g', 'a', 'm', 'a'));
	}

	void test_short_video_description_is_zero_filled() {
		using namespace QuickTimeTestAtoms;

		Bytes entry = Writer().u32(40).tag("raw ").zeros(6).u16(1).u16(0).u16(0).tag("abcd").zeros(16).data();
		TrackSpec t = videoTrack(2, 100);
		t.descriptions.clear();
		t.descriptions.push_back(entry);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 200, tracks), info));
		const QuickTime::SampleDescription &d = info.tracks[0].media.samples.descriptions[0];
		TS_ASSERT_EQUALS(d.format, MKTAG('r', 'a', 'w', ' '));
		TS_ASSERT_EQUALS(d.video.vendor, MKTAG('a', 'b', 'c', 'd'));
		TS_ASSERT_EQUALS(d.video.depth, 0);
		TS_ASSERT_EQUALS(d.video.width, 0);
	}

	void test_sound_descriptions() {
		using namespace QuickTimeTestAtoms;

		TrackSpec v0 = soundTrack(100, 50, 22050);
		v0.descriptions.clear();
		v0.descriptions.push_back(soundDescription("sowt", 2, 16, 44100, 0));
		TrackSpec v1 = soundTrack(100, 50, 22050);
		v1.descriptions.clear();
		v1.descriptions.push_back(soundDescription("ima4", 2, 16, 22050, 1));

		// version 2 with a rate given as a double
		Writer w2;
		w2.u32(72).tag("lpcm").zeros(6).u16(1);
		w2.u16(2).u16(0).tag("test");
		w2.u16(3).u16(16).u16(0xFFFE).u16(0).u32(0x10000).u32(72);
		w2.u64(0x40E5888000000000ULL);  // 44100.0
		w2.u32(2).u32(0x7F000000).u32(16).u32(0x0C).u32(4).u32(1);
		TrackSpec v2 = soundTrack(100, 50, 44100);
		v2.descriptions.clear();
		v2.descriptions.push_back(w2.data());

		Common::Array<TrackSpec> tracks;
		tracks.push_back(v0);
		tracks.push_back(v1);
		tracks.push_back(v2);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 400, tracks), info));
		TS_ASSERT_EQUALS(info.tracks.size(), 3u);

		const QuickTime::SoundFields &s0 = info.tracks[0].media.samples.descriptions[0].sound;
		TS_ASSERT_EQUALS(s0.version, 0);
		TS_ASSERT_EQUALS(s0.channels, 2);
		TS_ASSERT_EQUALS(s0.sampleSize, 16);
		TS_ASSERT_EQUALS(s0.compressionId, 0);
		TS_ASSERT_EQUALS(s0.sampleRate, 44100u << 16);
		TS_ASSERT_EQUALS(info.tracks[0].media.samples.descriptions[0].format, MKTAG('s', 'o', 'w', 't'));

		const QuickTime::SoundFields &s1 = info.tracks[1].media.samples.descriptions[0].sound;
		TS_ASSERT_EQUALS(s1.version, 1);
		TS_ASSERT_EQUALS(s1.samplesPerPacket, 64u);
		TS_ASSERT_EQUALS(s1.bytesPerPacket, 34u);
		TS_ASSERT_EQUALS(s1.bytesPerFrame, 68u);
		TS_ASSERT_EQUALS(s1.bytesPerSample, 2u);

		const QuickTime::SoundFields &s2 = info.tracks[2].media.samples.descriptions[0].sound;
		TS_ASSERT_EQUALS(s2.version, 2);
		TS_ASSERT_EQUALS(s2.channels, 2);
		TS_ASSERT_EQUALS(s2.sampleSize, 16);
		TS_ASSERT_EQUALS(s2.sampleRate, 44100u << 16);
		TS_ASSERT(s2.sampleRateFloat == 44100.0);
		TS_ASSERT_EQUALS(s2.formatFlags, 0x0Cu);
		TS_ASSERT_EQUALS(s2.bytesPerPacket, 4u);
		TS_ASSERT_EQUALS(s2.samplesPerPacket, 1u);
	}

	void test_sound_description_extension_atoms() {
		using namespace QuickTimeTestAtoms;

		Writer w;
		w.bytes(soundDescription("mp4a", 2, 16, 44100, 1));
		w.u32(20).tag("wave").u32(12).tag("frma").tag("mp4a");
		Bytes entry = w.data();
		entry[3] = (byte)entry.size();

		TrackSpec t = soundTrack(100, 50, 44100);
		t.descriptions.clear();
		t.descriptions.push_back(entry);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 400, tracks), info));
		const QuickTime::SampleDescription &d = info.tracks[0].media.samples.descriptions[0];
		TS_ASSERT_EQUALS(d.extensions.size(), 1u);
		TS_ASSERT_EQUALS(d.extensions[0].type, MKTAG('w', 'a', 'v', 'e'));
		TS_ASSERT_EQUALS(d.extensions[0].data.size(), 12u);
	}

	void test_other_media_keeps_the_bytes() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(1, 10);
		t.mediaType = "text";
		t.descriptions.clear();
		t.descriptions.push_back(otherDescription("text", 40));
		t.descriptions.push_back(otherDescription("text", 0));
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 10, tracks), info));
		const QuickTime::SampleTable &table = info.tracks[0].media.samples;
		TS_ASSERT_EQUALS(info.tracks[0].media.kind, QuickTime::kMediaText);
		TS_ASSERT_EQUALS(table.descriptions.size(), 2u);
		TS_ASSERT_EQUALS(table.descriptions[0].data.size(), 40u);
		TS_ASSERT_EQUALS(table.descriptions[0].data[7], 7);
		TS_ASSERT_EQUALS(table.descriptions[1].data.size(), 0u);
		TS_ASSERT_EQUALS(table.descriptions[0].format, MKTAG('t', 'e', 'x', 't'));
	}

	void test_edit_list() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(10, 40);
		t.hasEdits = true;
		t.edits.push_back(EditSpec(100, -1, 0x10000));
		t.edits.push_back(EditSpec(200, 40, 0x20000));
		t.edits.push_back(EditSpec(50, 0, 0));
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);
		tracks.push_back(videoTrack(2, 40));

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 400, tracks), info));
		const QuickTime::TrackInfo &track = info.tracks[0];
		TS_ASSERT(track.hasEditList);
		TS_ASSERT_EQUALS(track.edits.size(), 3u);
		TS_ASSERT_EQUALS(track.edits[0].duration, 100u);
		TS_ASSERT_EQUALS(track.edits[0].mediaTime, -1);
		TS_ASSERT_EQUALS(track.edits[1].mediaTime, 40);
		TS_ASSERT_EQUALS(track.edits[1].rate, 0x20000);
		TS_ASSERT_EQUALS(track.edits[2].rate, 0);
		TS_ASSERT(!info.tracks[1].hasEditList);
		TS_ASSERT_EQUALS(info.tracks[1].edits.size(), 0u);
	}

	void test_data_references() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(1, 10);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		Bytes moovAtom = moov(600, 10, tracks);
		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(join(atom("mdat", Bytes()), moovAtom), info));
		TS_ASSERT_EQUALS(info.tracks[0].media.dataRefs.size(), 1u);
		TS_ASSERT_EQUALS(info.tracks[0].media.dataRefs[0].type, MKTAG('a', 'l', 'i', 's'));
		TS_ASSERT(info.tracks[0].media.dataRefs[0].selfContained());

		// an 'url ' reference and the path in it
		QuickTime::DataRefEntry url;
		url.type = MKTAG('u', 'r', 'l', ' ');
		const char *address = "http://example.org/a.mov";
		for (const char *p = address; *p; p++)
			url.data.push_back((byte)*p);
		url.data.push_back(0);
		TS_ASSERT(QuickTime::dataRefPath(url) == address);

		// an alias record with the file name and a path
		Writer w;
		w.zeros(10);
		w.pascal("Disk", 28).zeros(12);
		w.pascal("clip.mov", 64).zeros(16);
		w.u16(0xFFFF).u16(0xFFFF).zeros(16);
		const char *path = "Disk:Movies:clip.mov";
		w.u16(2).u16(Common::String(path).size());
		for (const char *p = path; *p; p++)
			w.u8((byte)*p);
		w.u16(0xFFFF).u16(0);

		QuickTime::DataRefEntry alias;
		alias.type = MKTAG('a', 'l', 'i', 's');
		alias.data = w.data();
		TS_ASSERT(QuickTime::dataRefPath(alias) == ":Movies:clip.mov");

		// without a path tag the file name is the answer
		Writer n;
		n.zeros(10);
		n.pascal("Disk", 28).zeros(12);
		n.pascal("clip.mov", 64).zeros(16);
		n.u16(0xFFFF).u16(0xFFFF).zeros(16);
		n.u16(0xFFFF).u16(0).zeros(8);
		alias.data = n.data();
		TS_ASSERT(QuickTime::dataRefPath(alias) == "clip.mov");

		QuickTime::DataRefEntry other;
		other.type = MKTAG('r', 's', 'r', 'c');
		TS_ASSERT(QuickTime::dataRefPath(other).empty());
	}

	void test_sample_tables_are_read() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(6, 40, 600, 3);
		t.chunks.clear();
		t.chunks.push_back(ChunkSpec(1, 2, 1));
		t.offsets.clear();
		t.offsets.push_back(100);
		t.offsets.push_back(300);
		t.offsets.push_back(500);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 240, tracks), info));
		const QuickTime::SampleTable &table = info.tracks[0].media.samples;
		TS_ASSERT(table.hasStts && table.hasStsc && table.hasStsz && table.hasStco && table.hasStss);
		TS_ASSERT_EQUALS(table.timeToSample.size(), 1u);
		TS_ASSERT_EQUALS(table.timeToSample[0].count, 6u);
		TS_ASSERT_EQUALS(table.sampleToChunk.size(), 1u);
		TS_ASSERT_EQUALS(table.sampleToChunk[0].firstChunk, 0u);
		TS_ASSERT_EQUALS(table.sampleToChunk[0].samplesPerChunk, 2u);
		TS_ASSERT_EQUALS(table.sampleToChunk[0].descriptionId, 1u);
		TS_ASSERT_EQUALS(table.sampleCount(), 6u);
		TS_ASSERT_EQUALS(table.chunkCount(), 3u);
		TS_ASSERT_EQUALS(table.syncSamples.size(), 2u);
		TS_ASSERT_EQUALS(table.syncSamples[0], 0u);
		TS_ASSERT_EQUALS(table.syncSamples[1], 3u);
		TS_ASSERT_EQUALS(table.sizes[5], 105u);
	}

	void test_chunk_offsets_in_64_bits() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(2, 40);
		t.wideOffsets = true;
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(movieFile(600, 80, tracks), info));
		const QuickTime::SampleTable &table = info.tracks[0].media.samples;
		TS_ASSERT(table.hasStco);
		TS_ASSERT_EQUALS(table.chunkOffsets.size(), 2u);
		TS_ASSERT_EQUALS(table.chunkOffsets[1], 1200u);
	}

	void test_compressed_movie_header() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks = oneVideoTrack();
		Bytes moovAtom = moov(600, 400, tracks);
		Bytes cmvd = Writer().u32(moovAtom.size()).bytes(zlibStored(moovAtom)).data();
		Bytes cmov = atom("cmov", join(atom("dcom", Writer().tag("zlib").data()), atom("cmvd", cmvd)));
		Bytes file = join(atom("mdat", Bytes()), atom("moov", cmov));

		const QuickTime::Version modern = QuickTime::kVersion3_0;
		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(file, info, modern));
		TS_ASSERT(info.headerWasCompressed);
		TS_ASSERT_EQUALS(info.timeScale, 600);
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);
		TS_ASSERT_EQUALS(info.tracks[0].media.samples.sampleCount(), 10u);

		// other compressions and a size that is too small are refused
		Bytes other = atom("cmov", join(atom("dcom", Writer().tag("bzip").data()), atom("cmvd", cmvd)));
		TS_ASSERT(!parseBytes(atom("moov", other), info, modern));

		// a size that is too small cannot hold the data, one that is too large is harmless
		Bytes tooSmall = Writer().u32(moovAtom.size() - 10).bytes(zlibStored(moovAtom)).data();
		TS_ASSERT(!parseBytes(atom("moov", atom("cmov", join(atom("dcom", Writer().tag("zlib").data()), atom("cmvd", tooSmall)))), info, modern));
		Bytes tooLarge = Writer().u32(moovAtom.size() + 100).bytes(zlibStored(moovAtom)).data();
		TS_ASSERT(parseBytes(atom("moov", atom("cmov", join(atom("dcom", Writer().tag("zlib").data()), atom("cmvd", tooLarge)))), info, modern));
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);

		// the room that the header names is not made before the data are expanded: a large one is
		// read, one that no memory has room for is refused
		Bytes large = Writer().u32(0x10000000).bytes(zlibStored(moovAtom)).data();
		TS_ASSERT(parseBytes(atom("moov", atom("cmov", join(atom("dcom", Writer().tag("zlib").data()), atom("cmvd", large)))), info, modern));
		Bytes bomb = Writer().u32(0x60000000).bytes(zlibStored(moovAtom)).data();
		TS_ASSERT(!parseBytes(atom("moov", atom("cmov", join(atom("dcom", Writer().tag("zlib").data()), atom("cmvd", bomb)))), info, modern));

		// a compressed header inside a compressed header is read, as deep as the data go
		Bytes level1 = atom("moov", cmov);
		Bytes dcom = atom("dcom", Writer().tag("zlib").data());
		Bytes wrap1 = atom("moov", atom("cmov", join(dcom, atom("cmvd", Writer().u32(level1.size()).bytes(zlibStored(level1)).data()))));
		TS_ASSERT(parseBytes(wrap1, info, modern));
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);

		Bytes wrap2 = atom("moov", atom("cmov", join(dcom, atom("cmvd", Writer().u32(wrap1.size()).bytes(zlibStored(wrap1)).data()))));
		TS_ASSERT(parseBytes(wrap2, info, modern));
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);
	}

	void test_movie_level_atoms() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks = oneVideoTrack();
		Bytes extra;
		Writer user;
		user.u32(12).tag("LOOP").u32(1).u32(16).tag("WLOC").u32(0x00640032).u32(0).u32(0);
		extra = atom("udta", user.data());

		Writer ctab;
		ctab.u32(0).u16(0x8000).u16(1);
		ctab.u16(0).u16(1).u16(2).u16(3).u16(1).u16(4).u16(5).u16(6);
		extra = join(extra, atom("ctab", ctab.data()));

		Bytes moovAtom = moov(600, 400, tracks);
		Bytes content(moovAtom.data() + 8, moovAtom.size() - 8);
		Bytes file = atom("moov", join(content, extra));

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(file, info));
		TS_ASSERT_EQUALS(info.userData.size(), 2u);
		TS_ASSERT_EQUALS(info.userData[0].type, MKTAG('L', 'O', 'O', 'P'));
		TS_ASSERT_EQUALS(info.userData[0].data.size(), 4u);
		TS_ASSERT_EQUALS(info.userData[1].type, MKTAG('W', 'L', 'O', 'C'));
		TS_ASSERT(info.hasColorTable);
		TS_ASSERT_EQUALS(info.colorTable.entries.size(), 2u);
		TS_ASSERT_EQUALS(info.colorTable.entries[1].blue, 6);
	}

	void test_headers_with_64_bit_times() {
		using namespace QuickTimeTestAtoms;

		// the version 1 layouts of 'mvhd', 'tkhd', 'mdhd' and 'elst'
		Writer mv;
		mv.u32(0x01000000).u64(0xD0000000ULL).u64(0xD0000001ULL).u32(1000).u64(5000).u32(0x10000).u16(0x100).zeros(10);
		const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
		for (int i = 0; i < 9; i++)
			mv.u32(matrix[i]);
		mv.zeros(28);

		Writer tk;
		tk.u32(0x01000003).u64(1).u64(2).u32(9).u32(0).u64(5000).zeros(8).u16(0).u16(0).u16(0).u16(0);
		for (int i = 0; i < 9; i++)
			tk.u32(matrix[i]);
		tk.u32(64 << 16).u32(48 << 16);

		Writer md;
		md.u32(0x01000000).u64(1).u64(2).u32(30).u64(150).u16(0).u16(0);

		Writer el;
		el.u32(0x01000000).u32(2);
		el.u64(2500).u64(0).u32(0x10000);
		el.u64(2500).u64(0xFFFFFFFFFFFFFFFFULL).u32(0x10000);

		TrackSpec t = videoTrack(5, 6, 30);
		Bytes dref = atom("dref", Writer().u32(0).u32(0).data());
		Bytes mdia = atom("mdia", join(atom("mdhd", md.data()), hdlr("mhlr", "vide"), atom("minf", join(atom("dinf", dref), stbl(t)))));
		Bytes trakAtom = atom("trak", join(atom("tkhd", tk.data()), atom("edts", atom("elst", el.data())), mdia));

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(atom("moov", join(atom("mvhd", mv.data()), trakAtom)), info));
		TS_ASSERT_EQUALS(info.timeScale, 1000);
		TS_ASSERT_EQUALS(info.duration, 5000u);
		TS_ASSERT_EQUALS(info.creationTime, 0xD0000000u);
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);
		TS_ASSERT_EQUALS(info.tracks[0].id, 9u);
		TS_ASSERT_EQUALS(info.tracks[0].duration, 5000u);
		TS_ASSERT_EQUALS(info.tracks[0].width, 64 << 16);
		TS_ASSERT_EQUALS(info.tracks[0].media.timeScale, 30);
		TS_ASSERT_EQUALS(info.tracks[0].media.duration, 150u);
		TS_ASSERT_EQUALS(info.tracks[0].edits.size(), 2u);
		TS_ASSERT_EQUALS(info.tracks[0].edits[0].duration, 2500u);
		TS_ASSERT_EQUALS(info.tracks[0].edits[1].mediaTime, -1);

		// a duration that needs more than 32 bits is cut to the largest one
		Writer wide;
		wide.u32(0x01000000).u64(0).u64(0).u32(600).u64(0x123456789ULL).u32(0x10000).u16(0x100).zeros(10);
		for (int i = 0; i < 9; i++)
			wide.u32(matrix[i]);
		wide.zeros(28);
		TS_ASSERT(parseBytes(atom("moov", atom("mvhd", wide.data())), info));
		TS_ASSERT_EQUALS(info.duration, 0xFFFFFFFFu);
	}

	void test_user_data_ends_at_its_terminator() {
		using namespace QuickTimeTestAtoms;

		Writer user;
		user.u32(12).tag("LOOP").u32(1).u32(12).tag("PLAY").u32(0).u32(0);
		Bytes extra = atom("udta", user.data());

		Common::Array<TrackSpec> tracks;
		Bytes moovAtom = moov(600, 10, tracks);
		Bytes content(moovAtom.data() + 8, moovAtom.size() - 8);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(atom("moov", join(content, extra)), info));
		TS_ASSERT_EQUALS(info.userData.size(), 2u);
		TS_ASSERT_EQUALS(info.userData[1].type, MKTAG('P', 'L', 'A', 'Y'));

		// a bare 32 bit terminator
		Writer bare;
		bare.u32(12).tag("LOOP").u32(1).u32(0);
		TS_ASSERT(parseBytes(atom("moov", join(content, atom("udta", bare.data()))), info));
		TS_ASSERT_EQUALS(info.userData.size(), 1u);
	}

	void test_track_clip_matte_load_and_user_data() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(2, 40);
		Bytes trakAtom = trak(t);
		Bytes content(trakAtom.data() + 8, trakAtom.size() - 8);

		Bytes clip = atom("clip", atom("crgn", Writer().u16(10).u16(0).u16(0).u16(5).u16(5).data()));
		Bytes matt = atom("matt", atom("kmat", Writer().zeros(20).data()));
		Bytes load = atom("load", Writer().u32(10).u32(20).u32(3).u32(4).data());
		Bytes udta = atom("udta", atom("name", Writer().tag("abcd").data()));
		Bytes withExtras = atom("trak", join(content, clip, matt, join(load, udta)));

		Bytes file = atom("moov", join(mvhd(600, 80), withExtras));
		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(file, info));
		const QuickTime::TrackInfo &track = info.tracks[0];
		TS_ASSERT_EQUALS(track.clip.size(), 10u);
		TS_ASSERT_EQUALS(track.matte.size(), 28u);
		TS_ASSERT(track.hasLoad);
		TS_ASSERT_EQUALS(track.load.startTime, 10);
		TS_ASSERT_EQUALS(track.load.duration, 20);
		TS_ASSERT_EQUALS(track.load.flags, 3u);
		TS_ASSERT_EQUALS(track.load.defaultHints, 4u);
		TS_ASSERT_EQUALS(track.userData.size(), 1u);
		TS_ASSERT_EQUALS(track.userData[0].type, MKTAG('n', 'a', 'm', 'e'));
	}

	void test_gmhd_and_vmhd_and_smhd() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(1, 10);
		Bytes trakAtom = trak(t);
		Bytes vmhdAtom = atom("vmhd", Writer().u32(1).u16(0x40).u16(1).u16(2).u16(3).data());
		Bytes smhdAtom = atom("smhd", Writer().u32(0).u16(0xFF80).u16(0).data());
		Bytes gmhdAtom = atom("gmhd", atom("gmin", Writer().u32(0).u16(0x20).u16(7).u16(8).u16(9).u16(0x0100).u16(0).data()));

		Bytes hdlrAtom = hdlr("mhlr", "text");
		Bytes mdiaA = atom("mdia", join(mdhd(t), hdlr("mhlr", "vide"), atom("minf", vmhdAtom)));
		Bytes mdiaB = atom("mdia", join(mdhd(t), hdlr("mhlr", "soun"), atom("minf", smhdAtom)));
		Bytes mdiaC = atom("mdia", join(mdhd(t), hdlrAtom, atom("minf", gmhdAtom)));
		Bytes tracksBytes = join(atom("trak", join(tkhd(t), mdiaA)), atom("trak", join(tkhd(t), mdiaB)), atom("trak", join(tkhd(t), mdiaC)));

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(atom("moov", join(mvhd(600, 10), tracksBytes)), info));
		TS_ASSERT_EQUALS(info.tracks.size(), 3u);
		TS_ASSERT_EQUALS(info.tracks[0].media.graphicsMode, 0x40);
		TS_ASSERT_EQUALS(info.tracks[0].media.opColor[2], 3);
		TS_ASSERT_EQUALS(info.tracks[1].media.balance, -128);
		TS_ASSERT_EQUALS(info.tracks[2].media.graphicsMode, 0x20);
		TS_ASSERT_EQUALS(info.tracks[2].media.opColor[0], 7);
		TS_ASSERT_EQUALS(info.tracks[2].media.balance, 0x100);
	}

	void test_hdlr_after_minf_still_types_the_descriptions() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(1, 10);
		Bytes trakAtom = trak(t);
		Bytes dref = atom("dref", Writer().u32(0).u32(0).data());
		Bytes minf = atom("minf", join(atom("dinf", dref), stbl(t)));
		Bytes mdia = atom("mdia", join(mdhd(t), minf, hdlr("mhlr", "vide")));

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(atom("moov", join(mvhd(600, 10), atom("trak", join(tkhd(t), mdia)))), info));
		const QuickTime::SampleDescription &d = info.tracks[0].media.samples.descriptions[0];
		TS_ASSERT_EQUALS(d.kind, QuickTime::kMediaVideo);
		TS_ASSERT_EQUALS(d.video.width, 64);
	}

	void test_description_count_limits() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(2, 10);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);
		Bytes file = movieFile(600, 20, tracks);

		// patch the count of 'stsd' to the limit and to a negative number
		uint32 position = 0;
		for (uint32 i = 0; i + 4 < file.size(); i++) {
			if (file[i] == 's' && file[i + 1] == 't' && file[i + 2] == 's' && file[i + 3] == 'd')
				position = i + 4 + 4;
		}
		TS_ASSERT(position != 0);

		const uint32 counts[] = {0x7FFF, 0x8000, 0x80000000u};
		const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		const bool refused[3][3] = {
			{false, true, true},   // 1.1
			{false, true, true},   // 2.01
			{false, true, false}   // 2.12: a negative count is not refused by the limit, but only the descriptions that exist are read
		};

		for (int v = 0; v < 3; v++) {
			for (int c = 0; c < 3; c++) {
				Bytes patched = file;
				patched[position] = (byte)(counts[c] >> 24);
				patched[position + 1] = (byte)(counts[c] >> 16);
				patched[position + 2] = (byte)(counts[c] >> 8);
				patched[position + 3] = (byte)counts[c];

				QuickTime::MovieInfo info;
				TS_ASSERT(parseBytes(patched, info, versions[v]));
				const QuickTime::SampleTable &table = info.tracks[0].media.samples;
				TS_ASSERT_EQUALS(table.descriptionLimitExceeded, refused[v][c]);
				TS_ASSERT_EQUALS(table.descriptions.size(), refused[v][c] ? 0u : 1u);
			}
		}
	}

	void test_duplicate_tables_replace_each_other() {
		using namespace QuickTimeTestAtoms;

		// a second 'stbl' replaces the first, a second 'tkhd' the first
		TrackSpec t = videoTrack(2, 10);
		TrackSpec u = videoTrack(5, 10);
		Bytes trakAtom = trak(t);
		Bytes secondMdia = trak(u);
		Bytes contentA(trakAtom.data() + 8, trakAtom.size() - 8);
		Bytes contentB(secondMdia.data() + 8, secondMdia.size() - 8);

		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(atom("moov", join(mvhd(600, 50), atom("trak", join(contentA, contentB)))), info));
		TS_ASSERT_EQUALS(info.tracks.size(), 1u);
		TS_ASSERT_EQUALS(info.tracks[0].media.samples.sampleCount(), 5u);
	}

	void test_truncation_at_every_length_never_crashes() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks;
		TrackSpec v = videoTrack(8, 40, 600, 4);
		v.hasEdits = true;
		v.edits.push_back(EditSpec(160, 0, 0x10000));
		v.edits.push_back(EditSpec(160, 160, 0x10000));
		tracks.push_back(v);
		tracks.push_back(soundTrack(200, 50, 8000));
		Bytes file = movieFile(600, 320, tracks, 64);

		uint32 parsed = 0;
		for (uint32 length = 0; length <= file.size(); length++) {
			MovieStream movie(Bytes(file.data(), length));
			QuickTime::MovieInfo info;
			if (QuickTime::parse(movie.stream(), QuickTime::kVersion2_12, info)) {
				parsed++;
				for (uint i = 0; i < info.tracks.size(); i++) {
					const QuickTime::SampleTable &table = info.tracks[i].media.samples;
					for (uint32 s = 0; s < table.sampleCount() && s < 300; s++) {
						QuickTime::SampleLocation location;
						table.sampleLocation(s, location);
						table.sampleAtTime(s * 10);
					}
				}
			}
		}

		// the movie header is complete from the length where its last byte is there
		TS_ASSERT(parsed > 0);
		TS_ASSERT(parsed < file.size());
	}

	void test_every_byte_flipped_never_crashes() {
		using namespace QuickTimeTestAtoms;

		Common::Array<TrackSpec> tracks;
		TrackSpec v = videoTrack(6, 40, 600, 3);
		v.hasEdits = true;
		v.edits.push_back(EditSpec(120, 80, 0x10000));
		v.edits.push_back(EditSpec(120, 0, 0x8000));
		tracks.push_back(v);
		tracks.push_back(soundTrack(120, 40, 8000));
		Bytes file = movieFile(600, 240, tracks);

		const byte patterns[] = {0x00, 0xFF, 0x80, 0x7F, 0x01};
		for (uint32 position = 0; position < file.size(); position++) {
			for (int p = 0; p < 5; p++) {
				Bytes mutated = file;
				mutated[position] = patterns[p];

				MovieStream movie(mutated);
				QuickTime::MovieInfo info;
				if (!QuickTime::parse(movie.stream(), QuickTime::kVersion2_12, info))
					continue;

				for (uint i = 0; i < info.tracks.size(); i++) {
					const QuickTime::SampleTable &table = info.tracks[i].media.samples;
					QuickTime::SampleLocation location;
					QuickTime::ChunkInfo chunk;
					uint64 start;
					uint32 duration;
					uint32 sync;
					for (uint32 s = 0; s < table.sampleCount() && s < 200; s++) {
						table.sampleLocation(s, location);
						table.chunkOfSample(s, chunk);
						table.sampleTiming(s, start, duration);
						table.isSyncSample(s);
						table.syncSampleAtOrBefore(s, sync);
						table.syncSampleAfter(s, sync);
					}
					table.sampleAtTime(-5);
					table.sampleAtTime(1000000);
				}
			}
		}
	}

	void test_huge_counts_allocate_nothing() {
		using namespace QuickTimeTestAtoms;

		TrackSpec t = videoTrack(3, 40);
		Common::Array<TrackSpec> tracks;
		tracks.push_back(t);
		Bytes file = movieFile(600, 120, tracks);

		// every table claims 0xFFFFFFFF entries
		const char *tables[] = {"stsd", "stts", "stsc", "stco", "elst"};
		for (int i = 0; i < 5; i++) {
			Bytes patched = file;
			for (uint32 k = 0; k + 12 < patched.size(); k++) {
				if (patched[k] == tables[i][0] && patched[k + 1] == tables[i][1] && patched[k + 2] == tables[i][2] && patched[k + 3] == tables[i][3]) {
					for (int b = 0; b < 4; b++)
						patched[k + 8 + b] = 0xFF;
				}
			}
			QuickTime::MovieInfo info;
			parseBytes(patched, info);
		}

		// 'stsz' with a constant size and a count of 4 billion needs no table
		TrackSpec c = videoTrack(3, 40);
		c.constantSize = 7;
		c.sizes.clear();
		Common::Array<TrackSpec> constantTracks;
		constantTracks.push_back(c);
		Bytes constantFile = movieFile(600, 120, constantTracks);
		for (uint32 k = 0; k + 16 < constantFile.size(); k++) {
			if (constantFile[k] == 's' && constantFile[k + 1] == 't' && constantFile[k + 2] == 's' && constantFile[k + 3] == 'z') {
				for (int b = 0; b < 4; b++)
					constantFile[k + 12 + b] = 0xFF;
			}
		}
		QuickTime::MovieInfo info;
		TS_ASSERT(parseBytes(constantFile, info));
		TS_ASSERT_EQUALS(info.tracks[0].media.samples.sampleCount(), 0xFFFFFFFFu);

		// 'stsz' with a table and a count of 4 billion keeps the entries that are there
		Bytes tableFile = file;
		for (uint32 k = 0; k + 16 < tableFile.size(); k++) {
			if (tableFile[k] == 's' && tableFile[k + 1] == 't' && tableFile[k + 2] == 's' && tableFile[k + 3] == 'z') {
				for (int b = 0; b < 4; b++)
					tableFile[k + 12 + b] = 0xFF;
			}
		}
		TS_ASSERT(parseBytes(tableFile, info));
		TS_ASSERT_EQUALS(info.tracks[0].media.samples.sampleCount(), 3u);
	}
};
