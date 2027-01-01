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

#include "test/video/quicktime/modern_reference_support.h"

// The cloned media of 5.02: a track whose media shares the tables of another one.

class QuickTimeModernCloneMediaTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernReferenceTest::Bytes Bytes;
	typedef QuickTimeModernReferenceTest::Writer Writer;
	typedef QuickTimeModernReferenceTest::Rig Rig;

	static Bytes atom(const char *type, const Bytes &content) { return QuickTimeModernReferenceTest::atom(type, content); }
	static Bytes join(const Bytes &a, const Bytes &b) { return QuickTimeModernReferenceTest::join(a, b); }
	static Bytes movieOf(const Bytes &tracks) { return QuickTimeModernReferenceTest::movieOf(tracks); }
	static bool parsesAt(QuickTime::Version version, const Bytes &file, QuickTime::MovieInfo &info) {
		return QuickTimeModernReferenceTest::parsesAt(version, file, info);
	}

	// A track whose media clones the tables of another track
	static Bytes cloneTrack(uint32 id, uint32 sourceId, uint32 mediaDuration = 77) {
		QuickTimeTestAtoms::TrackSpec t = QuickTimeModernMovieTest::fakeTrack(id, 1200);
		t.mediaDuration = mediaDuration;
		Bytes minf = atom("minf", QuickTimeTestAtoms::hdlr("dhlr", "alis", "Handler"));
		Bytes mdia = atom("mdia", join(join(QuickTimeTestAtoms::mdhd(t), QuickTimeTestAtoms::hdlr("mhlr", t.mediaType, "Media")),
			join(atom("clon", Writer().u32(0).u32(sourceId).data()), minf)));
		return atom("trak", join(QuickTimeTestAtoms::tkhd(t), mdia));
	}

	static Bytes sourceTrack(uint32 id) { return QuickTimeTestAtoms::trak(QuickTimeModernMovieTest::fakeTrack(id, 1200)); }


public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_cloned_media_uses_the_tables_of_the_track_that_it_names() {
		const Bytes file = movieOf(join(sourceTrack(1), cloneTrack(2, 1)));

		QuickTime::MovieInfo info;
		TS_ASSERT(parsesAt(QuickTime::kVersion5_02, file, info));
		TS_ASSERT_EQUALS(info.tracks.size(), 2u);
		if (info.tracks.size() != 2)
			return;

		const QuickTime::MediaInfo &source = info.tracks[0].media;
		const QuickTime::MediaInfo &clone = info.tracks[1].media;
		TS_ASSERT_EQUALS(clone.cloneSourceTrackId, 1u);
		TS_ASSERT(clone.samples.sampleCount() > 0);
		TS_ASSERT_EQUALS(clone.samples.sampleCount(), source.samples.sampleCount());
		TS_ASSERT_EQUALS(clone.dataRefs.size(), source.dataRefs.size());
		TS_ASSERT_EQUALS(clone.duration, source.duration);

		// the releases before have no such atom: the media has no table
		QuickTime::MovieInfo before;
		TS_ASSERT(parsesAt(QuickTime::kVersion4_12, file, before));
		TS_ASSERT_EQUALS(before.tracks[1].media.cloneSourceTrackId, 0u);
		TS_ASSERT_EQUALS(before.tracks[1].media.samples.sampleCount(), 0u);
		TS_ASSERT_EQUALS(before.tracks[1].media.duration, 77u);
	}

	void test_a_clone_of_a_track_further_on_waits_for_it_and_a_missing_track_refuses_the_header() {
		const Bytes later = movieOf(join(cloneTrack(2, 1), sourceTrack(1)));
		QuickTime::MovieInfo info;
		TS_ASSERT(parsesAt(QuickTime::kVersion5_02, later, info));
		TS_ASSERT_EQUALS(info.tracks.size(), 2u);
		if (info.tracks.size() == 2)
			TS_ASSERT_EQUALS(info.tracks[0].media.samples.sampleCount(), info.tracks[1].media.samples.sampleCount());

		const Bytes missing = movieOf(join(sourceTrack(1), cloneTrack(2, 9)));
		TS_ASSERT(!parsesAt(QuickTime::kVersion5_02, missing, info));
	}

	void test_a_clone_plays_through_the_runtime() {
		Rig rig(QuickTime::kVersion5_02);
		const Bytes file = join(atom("mdat", Bytes(64, 0)), movieOf(join(sourceTrack(1), cloneTrack(2, 1))));
		QuickTime::Movie *movie = rig.runtime().openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);
		if (movie)
			TS_ASSERT_EQUALS(movie->trackCount(), 2u);
	}
};
