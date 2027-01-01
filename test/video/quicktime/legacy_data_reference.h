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

#include "common/archive.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/legacy_movie_fakes.h"
#include "test/video/quicktime/legacy_video_support.h"

#include "video/quicktime/legacy/data_reference.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"

// What the legacy runtime does with a movie whose tracks keep their data in another file: the
// original leaves such a track out, here it is played when the file can be opened, through the
// resolver of the host or through the files that ScummVM knows.

using namespace QuickTimeLegacyTest;
using namespace QuickTimeTestAtoms;

class QuickTimeLegacyDataReferenceTestSuite : public CxxTest::TestSuite {
	// Answers every reference with a copy of the same bytes, and counts the questions
	class CopyResolver : public QuickTime::DataRefResolver {
	public:
		explicit CopyResolver(const Bytes &bytes) : _bytes(bytes), _asked(0) {}

		Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
			_asked++;
			_last = ref.path;
			if (_bytes.empty())
				return nullptr;

			byte *copy = (byte *)malloc(_bytes.size());
			memcpy(copy, _bytes.data(), _bytes.size());
			return new Common::MemoryReadStream(copy, _bytes.size(), DisposeAfterUse::YES);
		}

		Bytes _bytes;
		int _asked;
		Common::String _last;
	};

	// A folder of ScummVM with one file
	class OneFileArchive : public Common::Archive {
	public:
		OneFileArchive(const Common::String &name, const Bytes &bytes) : _name(name), _bytes(bytes) {}

		bool hasFile(const Common::Path &path) const override { return path.toString().equalsIgnoreCase(_name); }
		int listMembers(Common::ArchiveMemberList &list) const override {
			list.push_back(getMember(Common::Path(_name)));
			return 1;
		}

		const Common::ArchiveMemberPtr getMember(const Common::Path &path) const override {
			return hasFile(path) ? Common::ArchiveMemberPtr(new Common::GenericArchiveMember(path, *this)) : Common::ArchiveMemberPtr();
		}

		Common::SeekableReadStream *createReadStreamForMember(const Common::Path &path) const override {
			if (!hasFile(path))
				return nullptr;

			byte *copy = (byte *)malloc(_bytes.size());
			memcpy(copy, _bytes.data(), _bytes.size());
			return new Common::MemoryReadStream(copy, _bytes.size(), DisposeAfterUse::YES);
		}

	private:
		Common::String _name;
		Bytes _bytes;
	};

	static TrackSpec video(uint32 id) {
		TrackSpec track = videoTrack(10, 40);
		track.id = id;
		track.duration = 400;
		return track;
	}

	static Bytes movie() {
		Common::Array<TrackSpec> tracks;
		tracks.push_back(video(1));
		return movieFile(600, 600, tracks, 20000);
	}

	static Bytes withExternalData(Bytes file) {
		for (uint i = 0; i + 8 <= file.size(); i++) {
			if (memcmp(&file[i], "alis", 4) == 0 && file[i + 4] == 0 && file[i + 5] == 0 && file[i + 6] == 0 && file[i + 7] == 1)
				file[i + 7] = 0;
		}

		return file;
	}

	static Common::MemoryReadStream *streamOf(const Bytes &bytes) {
		byte *copy = (byte *)malloc(bytes.size());
		memcpy(copy, bytes.data(), bytes.size());
		return new Common::MemoryReadStream(copy, bytes.size(), DisposeAfterUse::YES);
	}

	static QuickTime::Version release(int r) {
		static const QuickTime::Version all[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		return all[r];
	}

	static Common::String digest(const Graphics::Surface &surface) {
		Common::Array<byte> pixels;
		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				uint8 red, green, blue;
				surface.format.colorToRGB(*(const uint32 *)surface.getBasePtr(x, y), red, green, blue);
				pixels.push_back(red);
				pixels.push_back(green);
				pixels.push_back(blue);
			}
		}

		Common::MemoryReadStream stream(pixels.data(), pixels.size());
		return Common::computeStreamMD5AsString(stream);
	}

	// The picture that a movie shows at a time of its picture track
	static Common::String pictureAt(QuickTime::Version version, const Bytes &file, QuickTime::DataRefResolver *resolver, int *error) {
		ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		options.dataRefs = resolver;
		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
		QuickTime::Movie *opened = runtime->openMovie(streamOf(file), DisposeAfterUse::YES);
		if (!opened) {
			*error = runtime->getMoviesError();
			return Common::String();
		}

		opened->setActive(true);
		opened->setCurrentTime(200);
		runtime->task();
		const Graphics::Surface *surface = opened->render();
		Common::String result = surface ? digest(*surface) : Common::String();
		runtime->closeMovie(opened);
		return result;
	}

	QuickTimeLegacyVideoTest::World *_world;

public:
	void setUp() {
		_world = new QuickTimeLegacyVideoTest::World();
	}

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_names_of_a_reference_are_its_path_and_the_tails_of_it() {
		const char *const paths[] = {"Macintosh HD:Movies:clip.bin", "C:\\movies\\clip.bin", "file:///movies/clip.bin", "clip.bin", ""};
		const char *const first[] = {"Macintosh HD/Movies/clip.bin", "C/movies/clip.bin", "movies/clip.bin", "clip.bin", nullptr};
		const uint counts[] = {3, 3, 2, 1, 0};

		for (uint i = 0; i < ARRAYSIZE(paths); i++) {
			QuickTime::DataRef reference;
			reference.path = paths[i];
			Common::Array<Common::String> names;
			QuickTimeLegacy::dataReferenceNames(reference, names);

			TS_ASSERT_EQUALS(names.size(), counts[i]);
			if (names.size() == counts[i] && counts[i] != 0) {
				TS_ASSERT_EQUALS(names[0], first[i]);
				TS_ASSERT_EQUALS(names[names.size() - 1], "clip.bin");
			}
		}
	}

	void test_a_file_that_the_search_manager_knows_is_found_by_the_last_part_of_the_path() {
		Bytes bytes;
		bytes.push_back(1);
		bytes.push_back(2);
		SearchMan.add("data reference test", new OneFileArchive("Clip.BIN", bytes), 100, true);

		QuickTimeLegacy::FileDataRefResolver resolver;
		QuickTime::DataRef reference;
		reference.path = "Macintosh HD:Movies:clip.bin";
		Common::SeekableReadStream *stream = resolver.open(reference);
		TS_ASSERT(stream != nullptr);
		if (stream) {
			TS_ASSERT_EQUALS(stream->size(), 2);
			delete stream;
		}

		reference.path = "Macintosh HD:Movies:other.bin";
		TS_ASSERT(resolver.open(reference) == nullptr);
		SearchMan.remove("data reference test");
	}

	void test_a_track_whose_data_is_in_another_file_plays_when_the_file_is_found() {
		const Bytes file = movie();
		const Bytes external = withExternalData(file);

		for (int r = 0; r < 3; r++) {
			int error = 0;
			const Common::String reference = pictureAt(release(r), file, nullptr, &error);
			TS_ASSERT_EQUALS(error, 0);
			TS_ASSERT(!reference.empty());

			// the host finds the file
			CopyResolver found(file);
			const Common::String played = pictureAt(release(r), external, &found, &error);
			TS_ASSERT_EQUALS(error, 0);
			TS_ASSERT_EQUALS(played, reference);
			TS_ASSERT_EQUALS(found._asked, 1);

			// nobody finds it: the original does not play the track, and the movie does not open
			CopyResolver missing((Bytes()));
			error = 0;
			TS_ASSERT(pictureAt(release(r), external, &missing, &error).empty());
			TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidDataRef);

			error = 0;
			TS_ASSERT(pictureAt(release(r), external, nullptr, &error).empty());
			TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidDataRef);
		}
	}

	// The movies of the corpus whose video is in a file beside them (an alias and an address),
	// played from the folder of the movie, and the one whose file is not there
	void test_the_corpus_movies_with_their_data_in_another_file_play_from_the_folder_of_the_movie() {
		const char *folder = getenv("QUICKTIME_TEST_MOVIES");
		if (!folder)
			return;

		const char *const names[] = {"ext_dataref_alias.mov", "ext_dataref_url.mov"};
		for (int r = 0; r < 3; r++) {
			for (uint i = 0; i < ARRAYSIZE(names); i++) {
				Common::FSNode directory = Common::FSNode(Common::Path(folder, '/')).getChild("structure");
				ManualClock clock;
				QuickTime::Options options;
				options.timeSource = &clock;

				// the address is looked for in the folder of the movie that the host names, the
				// alias among the files that ScummVM knows
				QuickTimeLegacy::FileDataRefResolver inFolder(directory);
				if (i == 1)
					options.dataRefs = &inFolder;

				Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(release(r), options));
				Common::SeekableReadStream *stream = directory.getChild(names[i]).createReadStream();
				if (!stream)
					return;

				SearchMan.addDirectory("data reference corpus", directory);
				QuickTime::Movie *opened = runtime->openMovie(stream, DisposeAfterUse::YES);
				TS_ASSERT(opened != nullptr);
				if (opened) {
					TS_ASSERT_EQUALS(opened->box().width(), 128);
					TS_ASSERT_EQUALS(opened->box().height(), 96);
					opened->setActive(true);
					opened->setCurrentTime(opened->duration() / 2);
					runtime->task();
					const Graphics::Surface *surface = opened->render();
					TS_ASSERT(surface != nullptr);
					if (surface) {
						// a picture of the movie is not a plain one
						const uint32 first = *(const uint32 *)surface->getBasePtr(0, 0);
						bool varied = false;
						for (int y = 0; y < surface->h && !varied; y++) {
							for (int x = 0; x < surface->w && !varied; x++)
								varied = *(const uint32 *)surface->getBasePtr(x, y) != first;
						}

						TS_ASSERT(varied);
					}

					runtime->closeMovie(opened);
				}

				SearchMan.remove("data reference corpus");
			}

			// the file is not there, and the movie does not open
			ManualClock clock;
			QuickTime::Options options;
			options.timeSource = &clock;
			Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(release(r), options));
			Common::FSNode directory = Common::FSNode(Common::Path(folder, '/')).getChild("structure");
			Common::SeekableReadStream *stream = directory.getChild("ext_dataref_missing_file.mov").createReadStream();
			if (stream) {
				TS_ASSERT(runtime->openMovie(stream, DisposeAfterUse::YES) == nullptr);
				TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kInvalidDataRef);
			}
		}
	}
};
