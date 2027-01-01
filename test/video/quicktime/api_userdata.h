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

#ifndef TEST_VIDEO_QUICKTIME_API_USERDATA_H
#define TEST_VIDEO_QUICKTIME_API_USERDATA_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_toolbox_api.h"
#include "test/video/quicktime/modern_toolbox_api.h"
#include "video/quicktime/api.h"
#include "video/quicktime/modern/errors.h"

// The generic user data calls of Movies.h on the user data of a movie, in the six releases: the item 'LOOP' that the movie player reads
// when it opens a movie, the order of the types (the file order from 3.0, sorted before), the items by index and the text items.

class QuickTimeApiUserDataTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeTestAtoms::Bytes Bytes;

	static const QuickTime::OSType kLoop = MKTAG('L', 'O', 'O', 'P');

	static Bytes item(const char *type, const Bytes &content) {
		return QuickTimeTestAtoms::atom(type, content);
	}

	// A movie of a release with the user data, and the runtime that owns it
	struct Opened {
		QuickTime::Runtime *runtime;
		QuickTime::Movie *movie;
		Bytes bytes;
		Opened() : runtime(nullptr), movie(nullptr) {}
		~Opened() {
			if (runtime && movie)
				runtime->closeMovie(movie);

			delete runtime;
		}
	};

	static void open(Opened &opened, QuickTime::Version version, const Bytes &udta) {
		QuickTime::Options options;
		options.display = QuickTime::DisplayModel::forDepth(32);
		opened.runtime = QuickTime::Runtime::create(version, options);
		TS_ASSERT(opened.runtime != nullptr);
		if (!opened.runtime)
			return;

		if (QuickTime::isLegacy(version))
			opened.bytes = QuickTimeLegacyToolboxApiTest::fileWithUserData(udta);
		else
			opened.bytes = QuickTimeModernToolboxApiTest::file(QuickTimeModernToolboxApiTest::oneTrack(), QuickTimeModernToolboxApiTest::Header(), udta);

		opened.movie = opened.runtime->openMovie(new Common::MemoryReadStream(opened.bytes.data(), opened.bytes.size()), DisposeAfterUse::NO);
		TS_ASSERT(opened.movie != nullptr);

		// The tracks have no handler in this runtime: the error of opening them is not the one of the calls
		opened.runtime->getMoviesError();
		opened.runtime->clearMoviesStickyError();
	}

	static const QuickTime::Version *releases() {
		static const QuickTime::Version kReleases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12,
				QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return kReleases;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_loop_item_of_one_byte_and_of_four_bytes_is_read_in_every_release() {
		using namespace QuickTimeTestAtoms;
		for (uint r = 0; r < 6; r++) {
			for (uint form = 0; form < 2; form++) {
				Opened opened;
				open(opened, releases()[r], form == 0 ? item("LOOP", Writer().zeros(1).data()) : item("LOOP", Writer().u32(1).data()));
				if (!opened.movie)
					return;

				QuickTime::Api &api = opened.runtime->api();
				const QuickTime::UserDataView userData = api.getMovieUserData(opened.movie);
				TS_ASSERT_EQUALS(api.countUserDataType(userData, kLoop), 1);

				Common::Array<byte> data;
				TS_ASSERT_EQUALS(api.getUserData(userData, &data, kLoop, 1), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(data.size(), form == 0 ? 1u : 4u);
				TS_ASSERT_EQUALS(data.empty() ? 0 : (int)data[data.size() - 1], form == 0 ? 0 : 1);

				// The item that is not there, and the error that the call records
				TS_ASSERT_EQUALS(api.getUserData(userData, &data, kLoop, 2), QuickTime::kUserDataItemNotFound);
				TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kUserDataItemNotFound);
				TS_ASSERT_EQUALS(api.getUserData(userData, nullptr, kLoop, 1), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(api.countUserDataType(userData, MKTAG('N', 'O', 'N', 'E')), 0);
			}
		}
	}

	void test_the_item_is_copied_to_a_buffer_of_its_size_from_the_release_3_0() {
		using namespace QuickTimeTestAtoms;
		for (uint r = 0; r < 6; r++) {
			Opened opened;
			open(opened, releases()[r], item("LOOP", Writer().u32(0x01020304).data()));
			if (!opened.movie)
				return;

			QuickTime::Api &api = opened.runtime->api();
			const QuickTime::UserDataView userData = api.getMovieUserData(opened.movie);
			byte buffer[4] = {0, 0, 0, 0};
			if (QuickTime::isLegacy(releases()[r])) {
				TS_ASSERT_EQUALS(api.getUserDataItem(userData, buffer, 4, kLoop, 1), QuickTime::kUserDataParamErr);
				continue;
			}

			TS_ASSERT_EQUALS(api.getUserDataItem(userData, buffer, 4, kLoop, 1), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(buffer[0], 1);
			TS_ASSERT_EQUALS(buffer[3], 4);
			TS_ASSERT_EQUALS(api.getUserDataItem(userData, buffer, 2, kLoop, 1), QuickTime::kUserDataParamErr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kUserDataParamErr);
			TS_ASSERT_EQUALS(api.getUserDataItem(userData, nullptr, 0, kLoop, 0), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.getUserDataItem(userData, buffer, 4, MKTAG('N', 'O', 'N', 'E'), 1), QuickTime::kUserDataItemNotFound);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kUserDataItemNotFound);
		}
	}

	void test_the_types_come_in_the_file_order_from_3_0_and_sorted_before() {
		using namespace QuickTimeTestAtoms;
		for (uint r = 0; r < 6; r++) {
			Opened opened;
			open(opened, releases()[r], join(item("ZZZZ", Writer().u8(1).data()), item("AAAA", Writer().u8(2).data()), item("ZZZZ", Writer().u8(3).data())));
			if (!opened.movie)
				return;

			QuickTime::Api &api = opened.runtime->api();
			const QuickTime::UserDataView userData = api.getMovieUserData(opened.movie);
			const QuickTime::OSType zzzz = MKTAG('Z', 'Z', 'Z', 'Z');
			const QuickTime::OSType aaaa = MKTAG('A', 'A', 'A', 'A');
			const bool modern = !QuickTime::isLegacy(releases()[r]);

			TS_ASSERT_EQUALS(api.countUserDataType(userData, zzzz), 2);
			TS_ASSERT_EQUALS(api.getNextUserDataType(userData, 0), modern ? zzzz : aaaa);
			TS_ASSERT_EQUALS(api.getNextUserDataType(userData, modern ? zzzz : aaaa), modern ? aaaa : zzzz);
			TS_ASSERT_EQUALS(api.getNextUserDataType(userData, modern ? aaaa : zzzz), 0u);

			Common::Array<byte> data;
			TS_ASSERT_EQUALS(api.getUserData(userData, &data, zzzz, 2), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(data.size(), 1u);
			TS_ASSERT_EQUALS((int)data[0], 3);
		}
	}

	void test_a_text_item_is_read_by_region_tag() {
		using namespace QuickTimeTestAtoms;
		for (uint r = 0; r < 6; r++) {
			Opened opened;
			Writer text;
			text.u16(5).u16(0).u8('h').u8('e').u8('l').u8('l').u8('o').u16(2).u16(7).u8('h').u8('i');
			open(opened, releases()[r], item("\xA9" "cpy", text.data()));
			if (!opened.movie)
				return;

			QuickTime::Api &api = opened.runtime->api();
			const QuickTime::UserDataView userData = api.getMovieUserData(opened.movie);
			const QuickTime::OSType copyright = MKTAG(0xA9, 'c', 'p', 'y');
			Common::Array<byte> data;
			TS_ASSERT_EQUALS(api.getUserDataText(userData, &data, copyright, 1, 0), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(data.size(), 5u);
			TS_ASSERT_EQUALS(data.empty() ? 0 : (int)data[0], (int)'h');
			TS_ASSERT_EQUALS(api.getUserDataText(userData, &data, copyright, 1, 7), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(data.size(), 2u);
			TS_ASSERT_EQUALS(api.getUserDataText(userData, &data, copyright, 1, 9), QuickTime::kUserDataItemNotFound);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kUserDataItemNotFound);
		}
	}

	void test_a_user_data_that_is_not_there_is_an_error_of_the_release() {
		using namespace QuickTimeTestAtoms;
		for (uint r = 0; r < 6; r++) {
			Opened opened;
			open(opened, releases()[r], item("LOOP", Writer().u32(1).data()));
			if (!opened.movie)
				return;

			QuickTime::Api &api = opened.runtime->api();
			const QuickTime::UserDataView none = api.getMovieUserData(nullptr);
			const QuickTime::Version version = releases()[r];
			const bool modern = version >= QuickTime::kVersion3_0;
			api.getMoviesError();

			// From 3.0 a parameter error, in 2.12 the invalid handle error, nothing before
			TS_ASSERT_EQUALS(api.countUserDataType(none, kLoop), 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), modern ? QuickTime::kUserDataParamErr : (version == QuickTime::kVersion2_12 ? -2154 : 0));
			TS_ASSERT_EQUALS(api.getNextUserDataType(none, 0), 0u);
			TS_ASSERT_EQUALS(api.getMoviesError(), modern ? QuickTime::kUserDataParamErr : (version == QuickTime::kVersion2_12 ? -2154 : 0));

			Common::Array<byte> data;
			const QuickTime::OSErr error = api.getUserData(none, &data, kLoop, 1);
			TS_ASSERT_EQUALS(error, modern ? QuickTime::kUserDataItemNotFound : (version == QuickTime::kVersion1_1 ? -2060 : -2154));
		}
	}
};

#endif
