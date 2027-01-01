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

#include "common/fs.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/tokenizer.h"
#include "image/png.h"

#include "test/video/quicktime/legacy_video_support.h"

/**
 * The frames that the video media leaves in the output surface, against the
 * images that the original writes for the same movie, release, display depth
 * and instant of the movie (single frames, also with a box of another size),
 * and against the images of a scan of times in which every frame is decoded
 * after the ones before it. QUICKTIME_VIDEO_REFS names the folder with the
 * cases_*.txt lists and the images; the movies are the ones of the lists.
 * Without the variable the test does nothing.
 *
 * The file known.txt of the folder, when there is one, lists the differences that are understood
 * ("movie pattern|releases|depths|box|cause", each a list of values or *): the test fails for the
 * others only.
 *
 * A case is "single|name|release|depth|movie|time|boxWidth|boxHeight|image" or
 * "scan|name|release|depth|movie|first|step|count|prefix" (the images of a scan
 * are prefix-0000.ppm and on). The release is 1, 2 or 212, the depth the one of
 * the original: 16 is a display of 5-5-5 words. A box of 0 by 0 is the size of
 * the image. Cases that the original could not make ("originalfail") are counted
 * and left out.
 */
class QuickTimeLegacyVideoCorpusTestSuite : public CxxTest::TestSuite {
public:
	QuickTimeLegacyVideoCorpusTestSuite() : _world(nullptr) {}

	void setUp() {
		_world = new QuickTimeLegacyVideoTest::World();
	}

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_frames_against_the_original() {
		const char *folder = getenv("QUICKTIME_VIDEO_REFS");
		if (!folder)
			return;

		Common::FSNode directory(Common::Path(folder, '/'));
		Common::FSList files;
		if (!directory.getChildren(files, Common::FSNode::kListFilesOnly))
			return;

		Common::StringArray lists;
		for (uint i = 0; i < files.size(); i++) {
			const Common::String name = files[i].getName();
			if (name.hasPrefix("cases_") && name.hasSuffix(".txt"))
				lists.push_back(name);
		}

		Common::sort(lists.begin(), lists.end());
		readKnown(Common::String(folder) + "/known.txt");
		Results results;
		for (uint i = 0; i < lists.size(); i++)
			runList(Common::String(folder) + "/" + lists[i], results);

		TS_WARN(results.summary().c_str());
		TS_ASSERT_EQUALS(results.different - results.known, 0u);
	}

	// the 24 and 32 bit movies of the corpus hold the lossless source frames: at a display of 32
	// bits the picture is the source
	void test_the_lossless_movies_show_their_source_frames() {
		const char *folder = getenv("QUICKTIME_TEST_MOVIES");
		if (!folder)
			return;

		static const char *const names[] = {"raw_24bit", "raw_32bit", "rle_24bit", "rle_32bit"};
		for (uint r = 0; r < 3; r++) {
			const QuickTime::Version version = r == 0 ? QuickTime::kVersion1_1 : (r == 1 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12);
			for (uint n = 0; n < ARRAYSIZE(names); n++) {
				Picture source;
				if (!readSourceFrame(Common::String::format("%s/_reference/video_depth/%s.mov.frame012.png", folder, names[n]), source))
					continue;

				QuickTimeLegacyVideoTest::LoadedMovie *movie = movieFor(Common::String::format("%s/video_depth/%s.mov", folder, names[n]), version);
				TS_ASSERT(movie && movie->ok());
				if (!movie || !movie->ok())
					continue;

				Run run(*movie, version, 32, 0, 0);
				TS_ASSERT(run.ok());
				if (!run.ok())
					continue;

				// the twelfth frame starts after 12 samples of 40 ticks
				Picture ours;
				run.frameAt(12 * 40, ours);
				int x, y;
				TS_ASSERT_EQUALS(ours.width, source.width);
				TS_ASSERT_EQUALS(ours.height, source.height);
				if (ours.width == source.width && ours.height == source.height) {
					const uint differing = countDifferences(ours, source, x, y);
					if (differing)
						TS_WARN(Common::String::format("%s at release %d: %u pixels differ from the source, the first at %d,%d", names[n],
							(int)version, differing, x, y).c_str());

					TS_ASSERT_EQUALS(differing, 0u);
				}
			}
		}
	}

private:
	/**
	 * The frames of one movie at one release and depth that were compared, and
	 * the ones that differ.
	 */
	struct Group {
		Common::String label;
		Common::String cause; // why the frames differ, empty when it is not known
		uint compared;
		uint different;
		uint worst;
		Common::String first;

		Group() : compared(0), different(0), worst(0) {}
	};

	/**
	 * A difference that is understood: the movies, releases, depths and boxes
	 * it applies to.
	 */
	struct Known {
		Common::String movie;
		Common::String releases;
		Common::String depths;
		Common::String boxes;
		Common::String cause;
	};

	struct Results {
		uint compared;
		uint identical;
		uint different;
		uint known;
		uint originalFailed;
		uint exercised;
		uint notRun;
		Common::Array<Group> groups;
		Common::Array<Common::String> played; // movies played here that the original could not play

		Results() : compared(0), identical(0), different(0), known(0), originalFailed(0), exercised(0), notRun(0) {}

		Common::String summary() const {
			Common::String text = Common::String::format("%u frames compared with the original: %u identical, %u different (%u of them "
				"known); %u cases the original cannot make (%u of them played here, nothing to compare); %u cases not run\n", compared,
				identical, different, known, originalFailed, exercised, notRun);
			for (uint i = 0; i < groups.size(); i++) {
				if (groups[i].different && groups[i].cause.empty())
					text += Common::String::format("NEW %s: %u of %u frames differ (most pixels in one: %u); the first: %s\n",
						groups[i].label.c_str(), groups[i].different, groups[i].compared, groups[i].worst, groups[i].first.c_str());
			}

			// the known differences, one line for each cause
			Common::Array<Common::String> causes;
			for (uint i = 0; i < groups.size(); i++) {
				if (groups[i].different && !groups[i].cause.empty() && !contains(causes, groups[i].cause))
					causes.push_back(groups[i].cause);
			}

			for (uint c = 0; c < causes.size(); c++) {
				uint frames = 0, sets = 0;
				for (uint i = 0; i < groups.size(); i++) {
					if (groups[i].different && groups[i].cause == causes[c]) {
						frames += groups[i].different;
						sets++;
					}
				}

				text += Common::String::format("known: %u frames of %u series: %s\n", frames, sets, causes[c].c_str());
			}

			if (!played.empty()) {
				text += "played here, not by the original:";
				for (uint i = 0; i < played.size(); i++)
					text += " " + played[i];

				text += "\n";
			}

			return text;
		}

		static bool contains(const Common::Array<Common::String> &list, const Common::String &value) {
			for (uint i = 0; i < list.size(); i++) {
				if (list[i] == value)
					return true;
			}

			return false;
		}
	};

	struct Picture {
		int width;
		int height;
		Common::Array<byte> rgb;
		Picture() : width(0), height(0) {}
	};

	static bool readPpm(const Common::String &path, Picture &picture) {
		Common::FSNode node(Common::Path(path, '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
		if (!stream)
			return false;

		const Common::String magic = stream->readLine();
		const Common::String size = stream->readLine();
		const Common::String maximum = stream->readLine();
		if (magic != "P6" || sscanf(size.c_str(), "%d %d", &picture.width, &picture.height) != 2 || maximum != "255")
			return false;

		picture.rgb.resize(picture.width * picture.height * 3);
		return stream->read(picture.rgb.data(), picture.rgb.size()) == picture.rgb.size();
	}

	static bool readSourceFrame(const Common::String &path, Picture &picture) {
		Common::FSNode node(Common::Path(path, '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
		Image::PNGDecoder decoder;
		if (!stream || !decoder.loadStream(*stream))
			return false;

		const Graphics::Surface *surface = decoder.getSurface();
		picture.width = surface->w;
		picture.height = surface->h;
		picture.rgb.resize(picture.width * picture.height * 3);
		for (int y = 0; y < picture.height; y++) {
			for (int x = 0; x < picture.width; x++) {
				byte *out = &picture.rgb[(y * picture.width + x) * 3];
				surface->format.colorToRGB(surface->getPixel(x, y), out[0], out[1], out[2]);
			}
		}

		return true;
	}

	static Common::Array<Common::String> split(const Common::String &line) {
		Common::Array<Common::String> fields;
		for (uint start = 0, i = 0; i <= line.size(); i++) {
			if (i == line.size() || line[i] == '|') {
				fields.push_back(line.substr(start, i - start));
				start = i + 1;
			}
		}

		return fields;
	}

	static QuickTime::Version versionOf(int release) {
		return release == 1 ? QuickTime::kVersion1_1 : (release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12);
	}

	/**
	 * A movie and the release it was read for, kept for the cases that follow.
	 */
	struct Loaded {
		Common::String key;
		Common::SharedPtr<QuickTimeLegacyVideoTest::LoadedMovie> movie;
	};

	/**
	 * One run: the player of a movie in a host, as the original opens it, and
	 * the frame it leaves.
	 */
	class Run {
	public:
		Run(QuickTimeLegacyVideoTest::LoadedMovie &movie, QuickTime::Version version, uint depth, int boxWidth, int boxHeight) : _host(version, depth),
				_video(nullptr), _duration(movie.info().duration) {
			QuickTime::TrackSelection selection;
			QuickTime::selectTracks(movie.info(), _host.version(), QuickTime::SelectionHints(), selection);
			if (selection.video < 0)
				return;

			const QuickTime::TrackInfo &track = movie.info().tracks[selection.video];
			// the box of the movie that has a track: the size of the header of the track
			int width = (int)(track.width >> 16);
			int height = (int)(track.height >> 16);
			if (boxWidth) {
				width = boxWidth;
				height = boxHeight;
			}

			_box = Common::Rect(width, height);
			QuickTime::registerBuiltinCodecs(_host.components(), version, _host.version());
			_host.setStream(movie.stream());
			_host.setBox(_box);
			_host.setSegment(0, _duration, _duration);
			_video = new QuickTimeLegacy::VideoMedia(_host, movie.info(), track);
			_video->setBox(_box);
		}

		~Run() {
			delete _video;
		}

		bool ok() const { return _video != nullptr && _video->isValid(); }

		/**
		 * The frame at a movie time, as the original writes it: three bytes per
		 * pixel.
		 */
		void frameAt(int32 time, Picture &picture) {
			// the time as the toolbox clips it to the whole movie
			if (time < 0)
				time = 0;
			else if (time >= _duration)
				time = _duration;

			_host.setTime(time);
			_video->update();
			picture.width = _box.width();
			picture.height = _box.height();
			picture.rgb.resize(picture.width * picture.height * 3);
			for (int y = 0; y < picture.height; y++) {
				for (int x = 0; x < picture.width; x++) {
					const uint32 color = QuickTimeLegacyVideoTest::colorAt(_host.output().surface().rawSurface(), _host.display(), x, y);
					byte *out = &picture.rgb[(y * picture.width + x) * 3];
					out[0] = (byte)(color >> 16);
					out[1] = (byte)(color >> 8);
					out[2] = (byte)color;
				}
			}
		}

		const Common::Array<int32> &reported() const { return _host.reported; }

	private:
		QuickTimeLegacyVideoTest::Host _host;
		QuickTimeLegacy::VideoMedia *_video;
		Common::Rect _box;
		int32 _duration;
	};

	Loaded _cache;
	Common::Array<Known> _known;
	QuickTimeLegacyVideoTest::World *_world;

	QuickTimeLegacyVideoTest::LoadedMovie *movieFor(const Common::String &path, QuickTime::Version version) {
		const Common::String key = Common::String::format("%s/%d", path.c_str(), (int)version);
		if (_cache.key != key) {
			Common::FSNode node(Common::Path(path, '/'));
			Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
			QuickTimeTestAtoms::Bytes bytes;
			if (stream) {
				bytes.resize(stream->size());
				stream->read(bytes.data(), bytes.size());
			}

			_cache.key = key;
			_cache.movie.reset(new QuickTimeLegacyVideoTest::LoadedMovie(bytes, version));
		}

		return _cache.movie.get();
	}

	static uint countDifferences(const Picture &ours, const Picture &reference, int &firstX, int &firstY) {
		uint differing = 0;
		firstX = firstY = -1;
		for (int y = 0; y < reference.height; y++) {
			for (int x = 0; x < reference.width; x++) {
				const bool inside = x < ours.width && y < ours.height;
				if (!inside || memcmp(&ours.rgb[(y * ours.width + x) * 3], &reference.rgb[(y * reference.width + x) * 3], 3) != 0) {
					if (!differing) {
						firstX = x;
						firstY = y;
					}

					differing++;
				}
			}
		}

		return differing;
	}

	/**
	 * With QUICKTIME_VIDEO_DUMP the frames that differ are written there as
	 * images, to be looked at.
	 */
	static void dump(const Common::String &name, const Picture &picture) {
		const char *folder = getenv("QUICKTIME_VIDEO_DUMP");
		if (!folder)
			return;

		Common::String file = name;
		for (uint i = 0; i < file.size(); i++) {
			if (file[i] == ' ' || file[i] == '(' || file[i] == ')')
				file.setChar('_', i);
		}

		Common::FSNode node(Common::Path(Common::String(folder) + "/" + file + ".ppm", '/'));
		Common::ScopedPtr<Common::WriteStream> stream(node.createWriteStream());
		if (!stream)
			return;

		stream->writeString(Common::String::format("P6\n%d %d\n255\n", picture.width, picture.height));
		stream->write(picture.rgb.data(), picture.rgb.size());
	}

	/**
	 * The series of a movie at a release, a depth and a box (and the images of a scan, named by their
	 * prefix) that a frame belongs to.
	 */
	Group &groupOf(Results &results, const Common::String &movie, int release, int depth, const Common::String &box, const Common::String &scan) {
		Common::String label = Common::String::format("%s r%d d%d", movie.c_str(), release, depth);
		if (!box.empty())
			label += " " + box;

		if (!scan.empty())
			label += " scan " + scan;

		for (uint i = 0; i < results.groups.size(); i++) {
			if (results.groups[i].label == label)
				return results.groups[i];
		}

		results.groups.push_back(Group());
		Group &group = results.groups.back();
		group.label = label;
		group.cause = causeOf(movie, release, depth, box);
		return group;
	}

	void note(Results &results, Group &entry, const Common::String &frame, const Picture &ours, const Picture &reference) {
		results.compared++;
		entry.compared++;
		int x = -1, y = -1;
		const bool sameSize = ours.width == reference.width && ours.height == reference.height;
		const uint differing = sameSize ? countDifferences(ours, reference, x, y) : 1;
		if (!differing) {
			results.identical++;
			return;
		}

		results.different++;
		if (!entry.cause.empty())
			results.known++;

		entry.different++;
		entry.worst = MAX(entry.worst, differing);
		dump(entry.label + "_" + frame, ours);
		if (entry.different == 1) {
			if (sameSize)
				entry.first = Common::String::format("%s %u of %d pixels, the first at %d,%d", frame.c_str(), differing,
					reference.width * reference.height, x, y);
			else
				entry.first = Common::String::format("%s size %dx%d, the original %dx%d", frame.c_str(), ours.width, ours.height,
					reference.width, reference.height);
		}
	}

	void readKnown(const Common::String &path) {
		_known.clear();
		Common::FSNode node(Common::Path(path, '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
		if (!stream)
			return;

		while (!stream->eos()) {
			const Common::String line = stream->readLine();
			if (line.empty() || line[0] == '#')
				continue;

			const Common::Array<Common::String> f = split(line);
			if (f.size() < 5)
				continue;

			Known known;
			known.movie = f[0];
			known.releases = f[1];
			known.depths = f[2];
			known.boxes = f[3];
			known.cause = f[4];
			_known.push_back(known);
		}
	}

	static bool inList(const Common::String &list, const Common::String &value) {
		if (list == "*")
			return true;

		Common::StringTokenizer parts(list, ",");
		while (!parts.empty()) {
			if (parts.nextToken() == value)
				return true;
		}

		return false;
	}

	/**
	 * Return why the frames of such a series differ from the original, as the
	 * known file says; empty for a difference that is new.
	 */
	Common::String causeOf(const Common::String &movie, int release, int depth, const Common::String &box) const {
		for (uint i = 0; i < _known.size(); i++) {
			const Known &known = _known[i];
			if (movie.matchString(known.movie) && inList(known.releases, Common::String::format("%d", release)) &&
					inList(known.depths, Common::String::format("%d", depth)) && (known.boxes == "*" || inList(known.boxes, box)))
				return known.cause;
		}

		return Common::String();
	}

	// The original made no image of the case (it cannot open the movie, or it stops): the case is played
	// all the same, to see that the player gets through it
	void exercise(const Common::Array<Common::String> &f, Results &results) {
		if (f.size() < 9)
			return;

		const int release = atoi(f[2].c_str());
		const int depth = atoi(f[3].c_str());
		QuickTimeLegacyVideoTest::LoadedMovie *movie = movieFor(f[4], versionOf(release));
		if (!movie || !movie->ok())
			return;

		const bool scan = f[8].size() < 4 || f[8].substr(f[8].size() - 4) != ".ppm";
		Run run(*movie, versionOf(release), depth == 16 ? 15 : depth, scan ? 0 : atoi(f[6].c_str()), scan ? 0 : atoi(f[7].c_str()));
		if (!run.ok())
			return;

		Picture ours;
		if (!scan) {
			run.frameAt(atoi(f[5].c_str()), ours);
		} else {
			const int32 first = (int32)strtoul(f[5].c_str(), nullptr, 10);
			const int32 step = (int32)strtoul(f[6].c_str(), nullptr, 10);
			for (int i = 0; i < MIN(atoi(f[7].c_str()), 8); i++)
				run.frameAt((int32)((uint32)first + (uint32)i * (uint32)step), ours);
		}

		results.exercised++;
		for (uint i = 0; i < results.played.size(); i++) {
			if (results.played[i] == f[1])
				return;
		}

		results.played.push_back(f[1]);
	}

	void runList(const Common::String &path, Results &results) {
		Common::FSNode node(Common::Path(path, '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
		if (!stream)
			return;

		while (!stream->eos()) {
			const Common::String line = stream->readLine();
			if (line.empty())
				continue;

			const Common::Array<Common::String> f = split(line);
			if (f[0] == "originalfail") {
				results.originalFailed++;
				exercise(f, results);
				continue;
			}

			if (f.size() < 9 || (f[0] != "single" && f[0] != "scan")) {
				results.notRun++;
				continue;
			}

			const int release = atoi(f[2].c_str());
			const int depth = atoi(f[3].c_str());
			QuickTimeLegacyVideoTest::LoadedMovie *movie = movieFor(f[4], versionOf(release));
			if (!movie || !movie->ok()) {
				results.notRun++;
				continue;
			}

			if (f[0] == "single") {
				const int32 time = atoi(f[5].c_str());
				const int boxWidth = atoi(f[6].c_str());
				const int boxHeight = atoi(f[7].c_str());
				Picture reference;
				if (!readPpm(f[8], reference)) {
					results.notRun++;
					continue;
				}

				Run run(*movie, versionOf(release), depth == 16 ? 15 : depth, boxWidth, boxHeight);
				if (!run.ok()) {
					results.notRun++;
					continue;
				}

				Picture ours;
				run.frameAt(time, ours);
				const Common::String box = boxWidth ? Common::String::format("%dx%d", boxWidth, boxHeight) : Common::String();
				Common::String frame = Common::String::format("t%d", time);
				if (!run.reported().empty())
					frame += Common::String::format(" (error %d)", run.reported()[0]);

				note(results, groupOf(results, f[1], release, depth, box, Common::String()), frame, ours, reference);
			} else {
				const int32 first = (int32)strtoul(f[5].c_str(), nullptr, 10);
				const int32 step = (int32)strtoul(f[6].c_str(), nullptr, 10);
				const int count = atoi(f[7].c_str());
				Run run(*movie, versionOf(release), depth == 16 ? 15 : depth, 0, 0);
				if (!run.ok()) {
					results.notRun++;
					continue;
				}

				for (int i = 0; i < count; i++) {
					Picture reference;
					if (!readPpm(Common::String::format("%s-%04d.ppm", f[8].c_str(), i), reference)) {
						results.notRun++;
						continue;
					}

					Picture ours;
					const int32 time = (int32)((uint32)first + (uint32)i * (uint32)step);
					run.frameAt(time, ours);
					note(results, groupOf(results, f[1], release, depth, Common::String(), f[8].c_str() + f[8].findLastOf('/') + 1),
						Common::String::format("step %d t%d", i, time), ours, reference);
				}
			}
		}
	}
};
