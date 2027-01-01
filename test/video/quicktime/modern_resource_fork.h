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

#include "video/quicktime/common/resource_fork.h"

// Movies whose header is a resource of a Macintosh resource fork and whose samples are in the
// data fork.

class QuickTimeModernResourceForkTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernReferenceTest::Bytes Bytes;
	typedef QuickTimeModernReferenceTest::Writer Writer;
	typedef QuickTimeModernReferenceTest::CountedStream CountedStream;
	typedef QuickTimeModernReferenceTest::RefRig RefRig;

	static Bytes movieFile(uint32 duration) { return QuickTimeModernReferenceTest::movieFile(duration); }
	static Bytes movieAtom(uint32 duration) { return QuickTimeModernReferenceTest::movieAtom(duration); }
	static void releases(QuickTime::Version out[3]) { QuickTimeModernReferenceTest::releases(out); }

	struct ForkResource {
		const char *type;
		int id;
		Bytes data;
	};

	// A resource fork: the header, the data of the resources, and the map with one type list
	static Bytes resourceFork(const Common::Array<ForkResource> &resources) {
		Writer data;
		Common::Array<uint32> offsets;
		for (uint i = 0; i < resources.size(); i++) {
			offsets.push_back(data.data().size());
			data.u32(resources[i].data.size());
			for (uint j = 0; j < resources[i].data.size(); j++)
				data.u8(resources[i].data[j]);
		}

		// the types in the order of their first resource
		Common::Array<Common::String> types;
		for (uint i = 0; i < resources.size(); i++) {
			bool seen = false;
			for (uint j = 0; j < types.size(); j++)
				seen = seen || types[j] == resources[i].type;

			if (!seen)
				types.push_back(resources[i].type);
		}

		Writer typeList;
		Writer references;
		typeList.u16(types.size() - 1);
		const uint referencesStart = 2 + 8 * types.size();
		uint referenceCount = 0;
		for (uint t = 0; t < types.size(); t++) {
			uint count = 0;
			for (uint i = 0; i < resources.size(); i++) {
				if (types[t] != resources[i].type)
					continue;

				references.u16((uint32)resources[i].id).u16(0xFFFF).u32(offsets[i]).u32(0);
				count++;
			}

			typeList.tag(types[t].c_str()).u16(count - 1).u16(referencesStart + referenceCount * 12);
			referenceCount += count;
		}

		Writer map;
		map.zeros(16).u32(0).u16(0).u16(0).u16(28).u16(0);
		for (uint i = 0; i < typeList.data().size(); i++)
			map.u8(typeList.data()[i]);

		for (uint i = 0; i < references.data().size(); i++)
			map.u8(references.data()[i]);

		Writer fork;
		fork.u32(256).u32(256 + data.data().size()).u32(data.data().size()).u32(map.data().size());
		fork.zeros(240);
		for (uint i = 0; i < data.data().size(); i++)
			fork.u8(data.data()[i]);

		for (uint i = 0; i < map.data().size(); i++)
			fork.u8(map.data()[i]);

		return fork.data();
	}

	static Bytes forkOf(const char *type, int id, const Bytes &data) {
		Common::Array<ForkResource> resources;
		ForkResource resource;
		resource.type = type;
		resource.id = id;
		resource.data = data;
		resources.push_back(resource);
		return resourceFork(resources);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_map_of_a_fork_lists_the_resources_in_its_order() {
		Common::Array<ForkResource> resources;
		ForkResource one = {"STR ", 5, Bytes(3, 0x11)};
		ForkResource two = {"moov", 128, Bytes(5, 0x22)};
		ForkResource three = {"STR ", -7, Bytes(1, 0x33)};
		resources.push_back(one);
		resources.push_back(two);
		resources.push_back(three);
		const Bytes bytes = resourceFork(resources);
		Common::MemoryReadStream stream(bytes.data(), bytes.size());

		QuickTime::ResourceFork fork;
		TS_ASSERT(fork.load(stream));
		TS_ASSERT_EQUALS(fork.count(MKTAG('S', 'T', 'R', ' ')), 2u);
		TS_ASSERT_EQUALS(fork.count(MKTAG('m', 'o', 'o', 'v')), 1u);
		TS_ASSERT_EQUALS(fork.count(MKTAG('s', 'n', 'd', ' ')), 0u);

		int16 id = 0;
		TS_ASSERT(fork.idAt(MKTAG('S', 'T', 'R', ' '), 1, id));
		TS_ASSERT_EQUALS(id, -7);
		TS_ASSERT(!fork.idAt(MKTAG('S', 'T', 'R', ' '), 2, id));

		Common::Array<byte> data;
		TS_ASSERT(fork.read(MKTAG('m', 'o', 'o', 'v'), 128, data));
		TS_ASSERT_EQUALS(data.size(), 5u);
		TS_ASSERT_EQUALS(data[4], 0x22);
		TS_ASSERT(!fork.read(MKTAG('m', 'o', 'o', 'v'), 129, data));
	}

	void test_a_stream_that_is_not_a_fork_is_refused() {
		QuickTime::ResourceFork fork;
		Bytes shortBytes(20, 0);
		Common::MemoryReadStream shortStream(shortBytes.data(), shortBytes.size());
		TS_ASSERT(!fork.load(shortStream));

		// the offsets of the map lie beyond the fork
		Bytes bytes = forkOf("moov", 1, Bytes(4, 1));
		bytes[7] = 0xFF;
		Common::MemoryReadStream beyond(bytes.data(), bytes.size());
		TS_ASSERT(!fork.load(beyond));

		// the length of a resource reaches past the fork
		bytes = forkOf("moov", 1, Bytes(4, 1));
		bytes[256 + 3] = 0x7F;
		Common::MemoryReadStream longer(bytes.data(), bytes.size());
		TS_ASSERT(fork.load(longer));
		Common::Array<byte> data;
		TS_ASSERT(!fork.read(MKTAG('m', 'o', 'o', 'v'), 1, data));
	}

	// The two forks

	void test_a_movie_whose_header_is_a_resource_plays_from_the_data_fork() {
		QuickTime::Version versions[3];
		releases(versions);
		for (int r = 0; r < 3; r++) {
			RefRig rig(versions[r]);
			const Bytes fork = forkOf("moov", 128, movieAtom(1200));
			const Bytes data(64, 0);
			int deletedFork = 0;
			int deletedData = 0;

			QuickTime::Movie *movie = rig.runtime->openMovieFromForks(new CountedStream(data, &deletedData), new CountedStream(fork, &deletedFork),
				DisposeAfterUse::YES);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			TS_ASSERT_EQUALS(movie->duration(), 1200);
			TS_ASSERT_EQUALS(movie->trackCount(), 1u);

			// the resource fork is not needed any more, the data fork goes with the movie
			TS_ASSERT_EQUALS(deletedFork, 1);
			TS_ASSERT_EQUALS(deletedData, 0);
			rig.runtime->closeMovie(movie);
			TS_ASSERT_EQUALS(deletedData, 1);
		}
	}

	void test_a_fork_without_a_movie_resource_leaves_the_movie_to_the_data_fork() {
		RefRig rig(QuickTime::kVersion4_12);
		const Bytes fork = forkOf("STR ", 1, Bytes(4, 7));
		const Bytes file = movieFile(2400);
		int deletedFork = 0;

		QuickTime::Movie *movie = rig.runtime->openMovieFromForks(new Common::MemoryReadStream(file.data(), file.size()),
			new CountedStream(fork, &deletedFork), DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);
		TS_ASSERT_EQUALS(deletedFork, 1);
		if (movie)
			TS_ASSERT_EQUALS(movie->duration(), 2400);

		// a resource fork that is not one says the same
		const Bytes notAFork(10, 3);
		movie = rig.runtime->openMovieFromForks(new Common::MemoryReadStream(file.data(), file.size()),
			new Common::MemoryReadStream(notAFork.data(), notAFork.size()), DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);

		// and no resource fork at all
		movie = rig.runtime->openMovieFromForks(new Common::MemoryReadStream(file.data(), file.size()), nullptr, DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);
	}

	void test_a_movie_resource_that_is_not_a_header_is_an_error_and_the_data_fork_goes() {
		RefRig rig(QuickTime::kVersion3_0);
		const Bytes fork = forkOf("moov", 128, Bytes(40, 9));
		const Bytes data(64, 0);
		int deletedData = 0;

		TS_ASSERT(rig.runtime->openMovieFromForks(new CountedStream(data, &deletedData), new Common::MemoryReadStream(fork.data(), fork.size()),
			DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(rig.runtime->getMoviesError(), QuickTimeModern::kBadPublicMovieAtom);
		TS_ASSERT_EQUALS(deletedData, 1);

		TS_ASSERT(rig.runtime->openMovieFromForks(nullptr, nullptr, DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(rig.runtime->getMoviesError(), QuickTimeModern::kInvalidMovie);
	}
};
