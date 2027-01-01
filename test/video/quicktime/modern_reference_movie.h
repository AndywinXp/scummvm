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

// Reference movies and shortcut movies: the header names the places where the movie is.

class QuickTimeModernReferenceMovieTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernReferenceTest::Bytes Bytes;
	typedef QuickTimeModernReferenceTest::Writer Writer;
	typedef QuickTimeModernReferenceTest::CountedStream CountedStream;
	typedef QuickTimeModernReferenceTest::RefRig RefRig;
	typedef QuickTimeModernReferenceTest::Rig Rig;

	static Bytes atom(const char *type, const Bytes &content) { return QuickTimeModernReferenceTest::atom(type, content); }
	static Bytes join(const Bytes &a, const Bytes &b) { return QuickTimeModernReferenceTest::join(a, b); }
	static Bytes movieFile(uint32 duration) { return QuickTimeModernReferenceTest::movieFile(duration); }
	static void releases(QuickTime::Version out[3]) { QuickTimeModernReferenceTest::releases(out); }
	static bool parsesAt(QuickTime::Version version, const Bytes &file, QuickTime::MovieInfo &info) {
		return QuickTimeModernReferenceTest::parsesAt(version, file, info);
	}

	// The atoms of a reference movie
	static Bytes url(const char *name) {
		Writer w;
		for (const char *c = name; *c; c++)
			w.u8(*c);

		return w.u8(0).data();
	}

	static Bytes rdrf(uint32 flags, const Bytes &reference) {
		Writer w;
		w.u32(flags).tag("url ").u32(reference.size());
		for (uint i = 0; i < reference.size(); i++)
			w.u8(reference[i]);

		return atom("rdrf", w.data());
	}

	static Bytes rmdr(uint32 rate) { return atom("rmdr", Writer().u32(0).u32(rate).data()); }
	static Bytes rmqu(uint32 quality) { return atom("rmqu", Writer().u32(quality).data()); }
	static Bytes rmla(uint32 language) { return atom("rmla", Writer().u32(0).u16(language).data()); }
	static Bytes rmvc(const char *selector, uint32 value, uint32 mask, uint32 checkType) {
		return atom("rmvc", Writer().u32(0).tag(selector).u32(value).u32(mask).u16(checkType).data());
	}

	static Bytes rmcd(const char *type, const char *subType) {
		return atom("rmcd", Writer().u32(0).tag(type).tag(subType).u32(0).u32(0).u32(0).u32(0).data());
	}

	static Bytes rmda(const Bytes &content) { return atom("rmda", content); }

	// A movie file whose header is only the list of the places
	static Bytes referenceFile(const Bytes &entries) { return atom("moov", atom("rmra", entries)); }

	static Bytes entry(const char *name, uint32 rate, uint32 quality = 0) {
		return rmda(join(join(rdrf(0, url(name)), rmdr(rate)), rmqu(quality)));
	}

	static Bytes group(const Bytes &a, const Bytes &b) { return join(a, b); }
	static Bytes group(const Bytes &a, const Bytes &b, const Bytes &c) { return join(join(a, b), c); }

	static QuickTime::ReferenceSettings speed(uint32 bytesPerSecond) {
		QuickTime::ReferenceSettings settings;
		settings.connectionSpeed = bytesPerSecond;
		return settings;
	}


public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_reference_movie_opens_the_movie_that_it_names() {
		QuickTime::Version versions[3];
		releases(versions);
		for (int r = 0; r < 3; r++) {
			RefRig rig(versions[r]);
			rig.resolver.files["a.mov"] = movieFile(1200);
			const Bytes reference = referenceFile(entry("a.mov", 2800));
			int deleted = 0;

			QuickTime::Movie *movie = rig.runtime->openMovie(new CountedStream(reference, &deleted), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			TS_ASSERT_EQUALS(movie->duration(), 1200);
			TS_ASSERT_EQUALS(rig.resolver.asked.size(), 1u);
			TS_ASSERT(rig.resolver.asked[0] == "a.mov");

			// the file that only says where the movie is is not kept
			TS_ASSERT_EQUALS(deleted, 1);
			TS_ASSERT_EQUALS(rig.runtime->movieCount(), 1u);
		}
	}

	void test_the_place_with_the_highest_rate_that_the_connection_carries_is_chosen() {
		QuickTime::Version versions[3];
		releases(versions);
		const Bytes reference = referenceFile(group(entry("x.mov", 1400), entry("y.mov", 2800), entry("z.mov", 5600)));

		for (int r = 0; r < 3; r++) {
			// without a setting the connection is the default of the release: 2800 bytes a second, 5600 in 5.02
			RefRig rig(versions[r]);
			rig.resolver.files["x.mov"] = movieFile(1200);
			rig.resolver.files["y.mov"] = movieFile(2400);
			rig.resolver.files["z.mov"] = movieFile(3600);
			QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (movie)
				TS_ASSERT_EQUALS(movie->duration(), versions[r] == QuickTime::kVersion5_02 ? 3600 : 2400);
		}

		for (int r = 0; r < 3; r++) {
			// slower than all of them: the one with the lowest rate
			RefRig rig(versions[r], speed(100));
			rig.resolver.files["x.mov"] = movieFile(1200);
			rig.resolver.files["y.mov"] = movieFile(2400);
			rig.resolver.files["z.mov"] = movieFile(3600);
			QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (movie)
				TS_ASSERT_EQUALS(movie->duration(), 1200);
		}
	}

	void test_a_place_that_does_not_open_is_followed_by_the_next_best() {
		QuickTime::Version versions[3];
		releases(versions);
		const Bytes reference = referenceFile(group(entry("x.mov", 1400), entry("y.mov", 2800), entry("z.mov", 5600)));

		for (int r = 0; r < 3; r++) {
			RefRig rig(versions[r], speed(2800));
			rig.resolver.files["x.mov"] = movieFile(1200);
			rig.resolver.files["z.mov"] = movieFile(3600);
			QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			TS_ASSERT_EQUALS(rig.resolver.asked.size(), 2u);
			if (rig.resolver.asked.size() == 2) {
				TS_ASSERT(rig.resolver.asked[0] == "y.mov");
				TS_ASSERT(rig.resolver.asked[1] == "x.mov");
			}

			if (movie)
				TS_ASSERT_EQUALS(movie->duration(), 1200);

			// the failed place leaves no error behind
			TS_ASSERT_EQUALS(rig.runtime->getMoviesError(), 0);
		}
	}

	void test_the_places_that_the_machine_does_not_suit_are_left_out() {
		QuickTime::Version versions[3];
		releases(versions);

		for (int r = 0; r < 3; r++) {
			const Bytes asksTooMuch = rmda(join(join(rdrf(0, url("a.mov")), rmdr(2800)), rmvc("sysv", 99999, 0, 0)));
			const Bytes asksLittle = rmda(join(join(rdrf(0, url("a.mov")), rmdr(2800)), rmvc("sysv", 1872, 0, 0)));
			const Bytes masked = rmda(join(join(rdrf(0, url("a.mov")), rmdr(2800)), rmvc("sysv", 1872 & 0xFF, 0xFF, 1)));
			const Bytes unknown = rmda(join(join(rdrf(0, url("a.mov")), rmdr(2800)), rmvc("zzzz", 0, 0, 0)));
			const Bytes noComponent = rmda(join(join(rdrf(0, url("a.mov")), rmdr(2800)), rmcd("mhlr", "nope")));
			const Bytes withComponent = rmda(join(join(rdrf(0, url("a.mov")), rmdr(2800)), rmcd("mhlr", "fake")));
			const Bytes other = entry("b.mov", 1400);

			const Bytes refused[] = {asksTooMuch, unknown, noComponent};
			for (uint i = 0; i < ARRAYSIZE(refused); i++) {
				RefRig rig(versions[r], speed(2800));
				rig.resolver.files["a.mov"] = movieFile(1200);
				rig.resolver.files["b.mov"] = movieFile(2400);
				const Bytes reference = referenceFile(join(refused[i], other));
				QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
				TS_ASSERT(movie != nullptr);
				TS_ASSERT_EQUALS(rig.resolver.asked.size(), 1u);
				if (movie)
					TS_ASSERT_EQUALS(movie->duration(), 2400);
			}

			const Bytes accepted[] = {asksLittle, masked, withComponent};
			for (uint i = 0; i < ARRAYSIZE(accepted); i++) {
				RefRig rig(versions[r], speed(2800));
				rig.resolver.files["a.mov"] = movieFile(1200);
				rig.resolver.files["b.mov"] = movieFile(2400);
				const Bytes reference = referenceFile(join(accepted[i], other));
				QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
				TS_ASSERT(movie != nullptr);
				if (movie)
					TS_ASSERT_EQUALS(movie->duration(), 1200);
			}
		}
	}

	void test_the_quality_is_two_bytes_in_3_0_and_four_from_4_1_2() {
		// the same rate; in 3.0 both qualities are 0 and the place that comes last in the file is kept
		const Bytes reference = referenceFile(join(entry("a.mov", 1400, 0x300), entry("b.mov", 1400, 0x100)));
		QuickTime::Version versions[3];
		releases(versions);

		for (int r = 0; r < 3; r++) {
			RefRig rig(versions[r], speed(2800));
			rig.resolver.files["a.mov"] = movieFile(1200);
			rig.resolver.files["b.mov"] = movieFile(2400);
			QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (movie)
				TS_ASSERT_EQUALS(movie->duration(), versions[r] == QuickTime::kVersion3_0 ? 2400 : 1200);
		}
	}

	void test_the_language_of_the_user_decides_from_4_1_2() {
		const Bytes reference = referenceFile(join(rmda(join(join(rdrf(0, url("a.mov")), rmdr(1400)), rmla(0))),
			rmda(join(join(rdrf(0, url("b.mov")), rmdr(1400)), rmla(3)))));
		QuickTime::Version versions[3];
		releases(versions);

		for (int r = 0; r < 3; r++) {
			QuickTime::ReferenceSettings settings = speed(2800);
			settings.preferredLanguage = 0;
			RefRig rig(versions[r], settings);
			rig.resolver.files["a.mov"] = movieFile(1200);
			rig.resolver.files["b.mov"] = movieFile(2400);
			QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (movie)
				TS_ASSERT_EQUALS(movie->duration(), versions[r] == QuickTime::kVersion3_0 ? 2400 : 1200);
		}
	}

	void test_a_reference_that_cannot_be_followed_is_an_error() {
		QuickTime::Version versions[3];
		releases(versions);

		for (int r = 0; r < 3; r++) {
			// the place is the file itself
			{
				RefRig rig(versions[r]);
				const Bytes reference = referenceFile(rmda(rdrf(1, Bytes())));
				TS_ASSERT(rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES) == nullptr);
				TS_ASSERT_EQUALS(rig.runtime->getMoviesError(), QuickTimeModern::kBadPublicMovieAtom);
			}

			// the place is not there
			{
				RefRig rig(versions[r]);
				const Bytes reference = referenceFile(entry("none.mov", 2800));
				TS_ASSERT(rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES) == nullptr);
				TS_ASSERT_EQUALS(rig.runtime->getMoviesError(), QuickTimeModern::kCouldNotResolveDataRef);
			}

			// no place suits the machine: 5.02 finds no header, the others no place
			{
				RefRig rig(versions[r]);
				rig.resolver.files["a.mov"] = movieFile(1200);
				const Bytes reference = referenceFile(rmda(join(rdrf(0, url("a.mov")), rmvc("zzzz", 0, 0, 0))));
				TS_ASSERT(rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES) == nullptr);
				TS_ASSERT_EQUALS(rig.runtime->getMoviesError(),
					versions[r] == QuickTime::kVersion5_02 ? QuickTimeModern::kBadPublicMovieAtom : QuickTimeModern::kCouldNotResolveDataRef);
				TS_ASSERT_EQUALS(rig.resolver.asked.size(), 0u);
			}

			// a place without its data reference
			{
				RefRig rig(versions[r]);
				const Bytes reference = referenceFile(rmda(rmdr(1400)));
				TS_ASSERT(rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES) == nullptr);
			}

			// a reference that leads back to itself ends
			{
				RefRig rig(versions[r]);
				const Bytes reference = referenceFile(entry("self.mov", 2800));
				rig.resolver.files["self.mov"] = reference;
				TS_ASSERT(rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES) == nullptr);
				TS_ASSERT_EQUALS(rig.runtime->getMoviesError(), QuickTimeModern::kCouldNotResolveDataRef);
			}
		}
	}

	void test_a_reference_movie_without_a_resolver_cannot_open_its_place() {
		Rig rig(QuickTime::kVersion4_12);
		const Bytes reference = referenceFile(entry("a.mov", 2800));
		TS_ASSERT(rig.runtime().openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kCouldNotResolveDataRef);
	}

	void test_a_shortcut_movie_opens_the_movie_that_it_names() {
		QuickTime::Version versions[3];
		releases(versions);
		const Bytes reference = atom("moov", atom("mdra", atom("dref", join(Writer().tag("url ").data(), url("t.mov")))));

		for (int r = 0; r < 3; r++) {
			RefRig rig(versions[r]);
			rig.resolver.files["t.mov"] = movieFile(1800);
			QuickTime::Movie *movie = rig.runtime->openMovie(new Common::MemoryReadStream(reference.data(), reference.size()), DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (movie)
				TS_ASSERT_EQUALS(movie->duration(), 1800);
		}
	}

	void test_the_plain_parser_keeps_refusing_a_header_that_only_names_places() {
		QuickTime::MovieInfo info;
		const Bytes reference = referenceFile(entry("a.mov", 2800));
		TS_ASSERT(!parsesAt(QuickTime::kVersion4_12, reference, info));

		Common::MemoryReadStream stream(reference.data(), reference.size());
		TS_ASSERT(QuickTime::parseMovieOrReference(&stream, QuickTime::kVersion4_12, info));
		TS_ASSERT(info.isReference());
		TS_ASSERT_EQUALS(info.references.size(), 1u);
		TS_ASSERT_EQUALS(info.references[0].dataRate, 2800u);
		TS_ASSERT_EQUALS(info.references[0].target.type, MKTAG('u', 'r', 'l', ' '));

		// no place in the atom that holds them makes a header that is not one, from 4.1.2
		const Bytes empty = atom("moov", atom("rmra", atom("free", Bytes(4, 0))));
		Common::MemoryReadStream emptyStream(empty.data(), empty.size());
		TS_ASSERT(!QuickTime::parseMovieOrReference(&emptyStream, QuickTime::kVersion4_12, info));
	}
};
