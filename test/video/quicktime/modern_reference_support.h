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


#ifndef TEST_VIDEO_QUICKTIME_MODERN_REFERENCE_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_REFERENCE_SUPPORT_H

// What the tests of the movies that are not a file with a header of their own share: streams that
// count their deletion, a made up file system for the references, a runtime with the settings of
// the machine and small movies.

#include "common/hashmap.h"
#include "common/memstream.h"

#include "test/video/quicktime/modern_movie_fakes.h"

#include "video/quicktime/common/atoms.h"

namespace QuickTimeModernReferenceTest {

typedef QuickTimeTestAtoms::Bytes Bytes;
typedef QuickTimeTestAtoms::Writer Writer;
typedef QuickTimeModernMovieTest::Rig Rig;
typedef QuickTimeModernMovieTest::Tracks Tracks;

inline Bytes atom(const char *type, const Bytes &content) {
	return QuickTimeTestAtoms::atom(type, content);
}

inline Bytes join(const Bytes &a, const Bytes &b) {
	return QuickTimeTestAtoms::join(a, b);
}

// The streams that the runtime asked a resolver for are counted when they go
class CountedStream : public Common::MemoryReadStream {
public:
	CountedStream(const Bytes &bytes, int *deleted) : Common::MemoryReadStream(bytes.data(), bytes.size()), _deleted(deleted) {}
	~CountedStream() override { ++*_deleted; }

private:
	int *_deleted;
};

// The files of a made up file system, found by the path of the data reference
class MapResolver : public QuickTime::DataRefResolver {
public:
	Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
		asked.push_back(ref.path);
		if (!files.contains(ref.path))
			return nullptr;

		const Bytes &bytes = files[ref.path];
		return new Common::MemoryReadStream(bytes.data(), bytes.size());
	}

	Common::HashMap<Common::String, Bytes> files;
	Common::Array<Common::String> asked;
};

// A runtime of a release with a resolver and the settings of the machine
class RefRig {
public:
	explicit RefRig(QuickTime::Version version, const QuickTime::ReferenceSettings &settings = QuickTime::ReferenceSettings()) {
		options.timeSource = &clock;
		options.dataRefs = &resolver;
		options.display = QuickTime::DisplayModel::forDepth(32);
		options.reference = settings;
		runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, options));

		QuickTime::ComponentInfo info;
		info.name = "Fake media handler";
		runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'e')), info,
			new QuickTimeModernMovieTest::FakeComponent(env), QuickTime::kRegisterOwned);
	}

	~RefRig() { delete runtime; }

	QuickTimeModernMovieTest::ManualClock clock;
	QuickTimeModernMovieTest::Environment env;
	MapResolver resolver;
	QuickTime::Options options;
	QuickTimeModern::ModernRuntime *runtime;
};

// A whole movie file of one track that lasts the given time
inline Bytes movieFile(uint32 duration) {
	Tracks tracks;
	tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, duration));
	return Rig::file(tracks, duration);
}

// The 'moov' atom alone, as a resource holds it
inline Bytes movieAtom(uint32 duration) {
	return atom("moov", join(Rig::header(duration, 0x10000, 0x100), QuickTimeTestAtoms::trak(QuickTimeModernMovieTest::fakeTrack(1, duration))));
}

// The release of each of the three modern ones, to run a test for all of them
inline void releases(QuickTime::Version out[3]) {
	out[0] = QuickTime::kVersion3_0;
	out[1] = QuickTime::kVersion4_12;
	out[2] = QuickTime::kVersion5_02;
}

inline bool parsesAt(QuickTime::Version version, const Bytes &file, QuickTime::MovieInfo &info) {
	Common::MemoryReadStream stream(file.data(), file.size());
	return QuickTime::parse(&stream, version, info);
}

// A movie of the given tracks
inline Bytes movieOf(const Bytes &tracks) {
	return atom("moov", join(QuickTimeTestAtoms::mvhd(600, 1200), tracks));
}

} // End of namespace QuickTimeModernReferenceTest

#endif
