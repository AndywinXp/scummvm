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

// The matte that a track keeps in its 'clip' atom.

class QuickTimeModernClipMatteTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernReferenceTest::Bytes Bytes;
	typedef QuickTimeModernReferenceTest::Writer Writer;

	static Bytes atom(const char *type, const Bytes &content) { return QuickTimeModernReferenceTest::atom(type, content); }
	static Bytes join(const Bytes &a, const Bytes &b) { return QuickTimeModernReferenceTest::join(a, b); }
	static Bytes movieOf(const Bytes &tracks) { return QuickTimeModernReferenceTest::movieOf(tracks); }
	static void releases(QuickTime::Version out[3]) { QuickTimeModernReferenceTest::releases(out); }
	static bool parsesAt(QuickTime::Version version, const Bytes &file, QuickTime::MovieInfo &info) {
		return QuickTimeModernReferenceTest::parsesAt(version, file, info);
	}

	// A track with the given atoms in front of its others
	static Bytes trackWith(const Bytes &atoms) {
		const Bytes plain = QuickTimeTestAtoms::trak(QuickTimeModernMovieTest::fakeTrack(1, 1200));
		Bytes body;
		for (uint i = 8; i < plain.size(); i++)
			body.push_back(plain[i]);

		return atom("trak", join(atoms, body));
	}

	static Bytes clipWith(const Bytes &children) { return atom("clip", children); }

	// The matte of the version and flags form: no description that means anything
	static Bytes matteBody() {
		Writer w;
		w.u32(0).u32(86).tag("rle ").zeros(78);
		return w.data();
	}
public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_cmat_atom_of_a_clip_is_the_matte_of_the_track() {
		const Bytes body = matteBody();
		const Bytes file = movieOf(trackWith(clipWith(join(atom("crgn", Bytes(10, 1)), atom("cmat", body)))));
		QuickTime::Version versions[3];
		releases(versions);

		for (int r = 0; r < 3; r++) {
			QuickTime::MovieInfo info;
			TS_ASSERT(parsesAt(versions[r], file, info));
			TS_ASSERT_EQUALS(info.tracks.size(), 1u);
			if (info.tracks.empty())
				continue;

			const QuickTime::TrackInfo &track = info.tracks[0];
			TS_ASSERT_EQUALS(track.clip.size(), 10u);

			// a 'kmat' atom around what the 'cmat' holds
			TS_ASSERT_EQUALS(track.matte.size(), 8 + body.size());
			if (track.matte.size() == 8 + body.size()) {
				TS_ASSERT_EQUALS(READ_BE_UINT32(track.matte.data()), 8 + body.size());
				TS_ASSERT_EQUALS(READ_BE_UINT32(track.matte.data() + 4), MKTAG('k', 'm', 'a', 't'));
				TS_ASSERT_EQUALS(READ_BE_UINT32(track.matte.data() + 12), 86u);
			}
		}
	}

	void test_a_matte_with_a_version_is_refused_and_a_clip_without_matte_takes_the_matte_away() {
		Writer bad;
		bad.u32(0x01000000).zeros(90);
		QuickTime::MovieInfo info;
		TS_ASSERT(parsesAt(QuickTime::kVersion4_12, movieOf(trackWith(clipWith(atom("cmat", bad.data())))), info));
		TS_ASSERT(info.tracks[0].matte.empty());

		const Bytes matt = atom("matt", atom("kmat", matteBody()));
		const Bytes plainClip = clipWith(atom("crgn", Bytes(10, 1)));

		// the clip comes first: the matte of the 'matt' atom is the one of the track
		TS_ASSERT(parsesAt(QuickTime::kVersion4_12, movieOf(trackWith(join(plainClip, matt))), info));
		TS_ASSERT(!info.tracks[0].matte.empty());

		// the clip comes last and has none: the track has none
		TS_ASSERT(parsesAt(QuickTime::kVersion4_12, movieOf(trackWith(join(matt, plainClip))), info));
		TS_ASSERT(info.tracks[0].matte.empty());

		// the matte that is there first is kept
		const Bytes clipMatte = clipWith(atom("cmat", matteBody()));
		TS_ASSERT(parsesAt(QuickTime::kVersion4_12, movieOf(trackWith(join(clipMatte, matt))), info));
		TS_ASSERT_EQUALS(info.tracks[0].matte.size(), 8 + matteBody().size());
	}

	void test_the_matte_of_a_movie_of_the_old_writer_is_an_image_description_and_a_picture() {
		// the description as the host of the original held it: the fields least significant byte first
		Writer description;
		description.u8(86).u8(0).u8(0).u8(0);
		description.u8(' ').u8('e').u8('l').u8('r');
		description.zeros(24);
		description.u8(40).u8(0).u8(30).u8(0);
		description.zeros(8);
		description.u8(10).u8(0).u8(0).u8(0);
		description.u8(1).u8(0);
		description.zeros(32);
		description.u8(8).u8(0).u8(0xFF).u8(0xFF);
		TS_ASSERT_EQUALS(description.data().size(), 86u);

		const Bytes picture(10, 0x5A);
		const Bytes inside = join(atom("mtid", description.data()), atom("mtda", picture));
		Bytes header = QuickTimeTestAtoms::mvhd(600, 1200);
		header[8] = 0xFF;

		const Bytes fromClip = atom("moov", join(header, trackWith(clipWith(atom("cmat", inside)))));
		const Bytes fromMatt = atom("moov", join(header, trackWith(atom("matt", atom("kmat", inside)))));
		const Bytes files[] = {fromClip, fromMatt};

		for (uint i = 0; i < 2; i++) {
			QuickTime::MovieInfo info;
			TS_ASSERT(parsesAt(QuickTime::kVersion4_12, files[i], info));
			TS_ASSERT_EQUALS(info.tracks.size(), 1u);
			if (info.tracks.empty())
				continue;

			const Common::Array<byte> &matte = info.tracks[0].matte;
			TS_ASSERT_EQUALS(matte.size(), 8u + 4 + 86 + 10);
			if (matte.size() != 8u + 4 + 86 + 10)
				continue;

			TS_ASSERT_EQUALS(READ_BE_UINT32(matte.data() + 4), MKTAG('k', 'm', 'a', 't'));
			const byte *at = matte.data() + 12;
			TS_ASSERT_EQUALS(READ_BE_UINT32(at), 86u);
			TS_ASSERT_EQUALS(READ_BE_UINT32(at + 4), MKTAG('r', 'l', 'e', ' '));
			TS_ASSERT_EQUALS(READ_BE_UINT16(at + 32), 40u);
			TS_ASSERT_EQUALS(READ_BE_UINT16(at + 34), 30u);
			TS_ASSERT_EQUALS(READ_BE_UINT32(at + 44), 10u);
			TS_ASSERT_EQUALS(READ_BE_UINT16(at + 82), 8u);
			TS_ASSERT_EQUALS(READ_BE_UINT16(at + 84), 0xFFFFu);
			TS_ASSERT_EQUALS(at[86], 0x5A);
		}
	}
};
