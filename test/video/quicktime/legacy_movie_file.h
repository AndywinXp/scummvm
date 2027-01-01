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
#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/legacy_movie_fakes.h"

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/movie_file.h"
#include "video/quicktime/legacy/runtime.h"

// The structure that the loader of each release takes: the sizes of the atoms of the file, of
// 'moov' and of a track have to add up. QuickTime 1.1 walks every atom of the file, the later
// releases stop at the first 'moov'.

using namespace QuickTimeLegacyTest;
using namespace QuickTimeTestAtoms;

class QuickTimeLegacyMovieFileTestSuite : public CxxTest::TestSuite {
	static const QuickTime::Version *releases() {
		static const QuickTime::Version all[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		return all;
	}

	static bool accepted(const Bytes &file, QuickTime::Version version) {
		Common::MemoryReadStream stream(file.data(), file.size());
		return QuickTimeLegacy::movieFileIsAccepted(&stream, version);
	}

	static Common::Array<TrackSpec> oneTrack() {
		Common::Array<TrackSpec> tracks;
		tracks.push_back(videoTrack(10, 40));
		return tracks;
	}

	// The 'mdat' of 64 bytes, then 'moov': its atom starts at 72, 'mvhd' at 80 (108 bytes), 'trak'
	// at 188 and its 'tkhd' at 196
	static Bytes movie() { return movieFile(600, 400, oneTrack(), 64); }

	static const uint32 kMoov = 72;
	static const uint32 kMvhd = 80;
	static const uint32 kTkhd = 196;

	static Bytes withSizeAt(const Bytes &file, uint32 position, uint32 size) {
		Bytes result = file;
		for (uint i = 0; i < 4; i++)
			result[position + i] = (byte)(size >> (24 - 8 * i));

		return result;
	}

	static Bytes withBytes(const Bytes &file, uint32 count) {
		Writer extra;
		extra.zeros(count);
		return join(file, extra.data());
	}

	static Bytes withMovieAtoms(const Bytes &movieAtoms) {
		Writer mdat;
		mdat.zeros(64);
		return join(atom("mdat", mdat.data()), atom("moov", movieAtoms));
	}

	static void expectAccepted(const Bytes &file, bool first, bool second, bool third) {
		TS_ASSERT_EQUALS(accepted(file, QuickTime::kVersion1_1), first);
		TS_ASSERT_EQUALS(accepted(file, QuickTime::kVersion2_01), second);
		TS_ASSERT_EQUALS(accepted(file, QuickTime::kVersion2_12), third);
	}

public:
	void test_a_movie_whose_atoms_add_up_is_accepted() {
		expectAccepted(movie(), true, true, true);

		// the movie atom first, the data after it
		Writer mdat;
		mdat.zeros(64);
		expectAccepted(join(moov(600, 400, oneTrack()), atom("mdat", mdat.data())), true, true, true);

		// an atom of another kind after the movie atom
		Writer free;
		free.zeros(8);
		expectAccepted(join(movie(), atom("free", free.data())), true, true, true);
	}

	void test_a_stream_of_less_than_an_atom_header_is_refused() {
		Bytes tiny;
		tiny.push_back(0);
		expectAccepted(tiny, false, false, false);
		expectAccepted(Bytes(), false, false, false);
	}

	void test_the_first_release_refuses_the_bytes_after_its_last_atom() {
		expectAccepted(withBytes(movie(), 3), false, true, true);
		expectAccepted(withBytes(movie(), 8), false, true, true);
	}

	void test_the_first_release_refuses_an_atom_after_the_movie_that_the_file_does_not_hold() {
		// the 'mdat' that follows says 1000 bytes and has 20
		Writer more;
		more.u32(1000).tag("mdat").zeros(12);
		expectAccepted(join(movie(), more.data()), false, true, true);

		// the movie first and its data cut short
		Writer data;
		data.zeros(64);
		Bytes cut = join(moov(600, 400, oneTrack()), atom("mdat", data.data()));
		expectAccepted(withSizeAt(cut, cut.size() - 72, 8 + 64 + 1000), false, true, true);
	}

	void test_the_first_release_refuses_an_atom_after_the_movie_of_less_than_eight_bytes() {
		Writer small;
		small.u32(4).tag("free");
		expectAccepted(join(movie(), small.data()), false, true, true);
	}

	void test_an_atom_before_the_movie_that_is_not_a_whole_atom_refuses_every_release() {
		// the data is declared to run to the end of the file
		Writer data;
		data.zeros(64);
		expectAccepted(join(atomToEnd("mdat", data.data()), moov(600, 400, oneTrack())), false, false, false);

		// its size says more than the file holds
		expectAccepted(withSizeAt(movie(), 0, 5000), false, false, false);
	}

	void test_a_movie_atom_that_says_more_than_the_file_holds_is_refused() {
		expectAccepted(withSizeAt(movie(), kMoov, movie().size() - kMoov + 100), false, false, false);
	}

	void test_a_file_cut_inside_the_movie_atom_is_refused() {
		Bytes file = movie();
		Bytes cut;
		for (uint i = 0; i < file.size() - 60; i++)
			cut.push_back(file[i]);

		expectAccepted(cut, false, false, false);
	}

	void test_an_atom_of_the_movie_that_is_longer_than_the_movie_atom_is_refused() {
		expectAccepted(withSizeAt(movie(), kMvhd, 0x10000), false, false, false);
	}

	void test_an_atom_of_a_track_that_is_longer_than_the_track_is_refused() {
		expectAccepted(withSizeAt(movie(), kTkhd, 0x1000), false, false, false);
	}

	void test_an_atom_below_eight_bytes_inside_a_track_is_refused() {
		expectAccepted(withSizeAt(movie(), kTkhd, 4), false, false, false);
	}

	void test_a_track_header_of_less_than_84_bytes_is_refused() {
		Writer header;
		header.zeros(60);
		Bytes track = atom("trak", atom("tkhd", header.data()));
		expectAccepted(withMovieAtoms(join(mvhd(600, 400), track)), false, false, false);
	}

	void test_a_movie_header_without_a_time_scale_is_refused_and_a_second_one_is_not_read() {
		expectAccepted(withMovieAtoms(join(mvhd(0, 400), trak(videoTrack(10, 40)))), false, false, false);
		expectAccepted(withMovieAtoms(join(mvhd(600, 400), mvhd(0, 400), trak(videoTrack(10, 40)))), true, true, true);
	}

	void test_the_atoms_of_an_image_are_walked_in_2_12_only() {
		// the atom inside 'imag' says 256 bytes and has 8
		Writer inner;
		inner.u32(256).tag("free").zeros(8);
		TrackSpec spec = videoTrack(10, 40);
		Bytes header = tkhd(spec);
		Bytes track = atom("trak", join(header, atom("imag", inner.data())));
		expectAccepted(withMovieAtoms(join(mvhd(600, 400), track)), true, true, false);
	}

	void test_the_color_table_has_to_be_in_the_file_from_2_01_on() {
		Writer table;
		table.zeros(40);
		Bytes whole = atom("ctab", table.data());
		expectAccepted(withMovieAtoms(join(mvhd(600, 400), whole, trak(videoTrack(10, 40)))), true, true, true);

		// the movie atom itself is whole, the table is not: it is the last atom, so that nothing
		// follows it
		Writer inside;
		inside.u32(1000).tag("ctab").zeros(32);
		expectAccepted(withMovieAtoms(join(mvhd(600, 400), trak(videoTrack(10, 40)), inside.data())), false, false, false);
	}

	static int32 errorOfOpening(QuickTime::Version version, const Bytes &file) {
		ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		QuickTimeLegacy::LegacyRuntime *runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(version, options));
		Common::MemoryReadStream stream(file.data(), file.size());
		QuickTime::Movie *opened = runtime->openMovie(&stream, DisposeAfterUse::NO);
		int32 error = opened ? 0 : runtime->getMoviesError();
		if (opened)
			runtime->closeMovie(opened);

		delete runtime;
		return error;
	}

	void test_the_error_of_a_file_that_is_refused_is_the_one_of_the_loader_of_the_release() {
		const int32 noMovie = QuickTimeLegacy::kNoMovieInDataFork;
		const int32 invalid = QuickTimeLegacy::kInvalidMovie;

		// the data first and the movie atom longer than the file: the error of the atom loader at
		// every release
		const Bytes dataFirst = withSizeAt(movie(), kMoov, movie().size() - kMoov + 100);
		for (int r = 0; r < 3; r++)
			TS_ASSERT_EQUALS(errorOfOpening(releases()[r], dataFirst), noMovie);

		// the movie atom first and the same damage: from 2.01 on only a file that starts with the
		// data hands that error over
		Writer data;
		data.zeros(64);
		Bytes movieFirst = join(moov(600, 400, oneTrack()), atom("mdat", data.data()));
		movieFirst = withSizeAt(movieFirst, 0, (movieFirst[0] << 24 | movieFirst[1] << 16 | movieFirst[2] << 8 | movieFirst[3]) + 100);
		TS_ASSERT_EQUALS(errorOfOpening(QuickTime::kVersion1_1, movieFirst), noMovie);
		TS_ASSERT_EQUALS(errorOfOpening(QuickTime::kVersion2_01, movieFirst), invalid);
		TS_ASSERT_EQUALS(errorOfOpening(QuickTime::kVersion2_12, movieFirst), invalid);

		// bytes that are no atoms: the first release has the error of the atom loader, the others
		// do not know the file
		Writer garbage;
		garbage.zeros(200);
		TS_ASSERT_EQUALS(errorOfOpening(QuickTime::kVersion1_1, garbage.data()), noMovie);
		TS_ASSERT_EQUALS(errorOfOpening(QuickTime::kVersion2_01, garbage.data()), invalid);
		TS_ASSERT_EQUALS(errorOfOpening(QuickTime::kVersion2_12, garbage.data()), invalid);

		// atoms that add up and hold no movie
		Writer ftyp;
		ftyp.tag("qt  ").zeros(4);
		for (int r = 0; r < 3; r++) {
			TS_ASSERT_EQUALS(errorOfOpening(releases()[r], atom("ftyp", ftyp.data())), invalid);
			TS_ASSERT_EQUALS(errorOfOpening(releases()[r], atom("mdat", data.data())), invalid);
		}
	}

	void test_the_runtime_refuses_what_the_loader_refuses_with_the_error_of_the_loader() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTime::Options options;
			options.timeSource = &clock;
			QuickTimeLegacy::LegacyRuntime *runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(releases()[r], options));

			Bytes damaged = withSizeAt(movie(), kMoov, movie().size() - kMoov + 100);
			Common::MemoryReadStream stream(damaged.data(), damaged.size());
			TS_ASSERT(runtime->openMovie(&stream, DisposeAfterUse::NO) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kNoMovieInDataFork);

			// the bytes after the last atom: only the first release refuses them
			Bytes extra = withBytes(movie(), 3);
			Common::MemoryReadStream longer(extra.data(), extra.size());
			QuickTime::Movie *opened = runtime->openMovie(&longer, DisposeAfterUse::NO);
			TS_ASSERT_EQUALS(opened != nullptr, r != 0);
			if (opened)
				runtime->closeMovie(opened);
			else
				TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kNoMovieInDataFork);

			delete runtime;
		}
	}
};
