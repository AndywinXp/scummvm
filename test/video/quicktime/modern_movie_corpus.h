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

#include "common/stream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The movies of the corpus against the output of the original QuickTime engine for the same movie: the time scale,
// the duration, the box and, for every track that has a media, the size of its tables. QUICKTIME_TEST_MOVIES names
// the corpus and QUICKTIME_MMOVIE_REFS the folder with the output of the original (index_300.tsv, index_412.tsv and
// index_502.tsv: movie, status, time scale, duration, top, left, bottom, right, the number of tracks and one
// samples:descriptions:media scale:media duration for each track, tracks separated by a semicolon). Without both
// variables the tests pass at once. Every media type has a fake handler here, because what is compared is the
// structure of the movie and not its pictures.

class QuickTimeModernMovieCorpusTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernMovieTest::FakeComponent FakeComponent;

	struct TrackRow {
		int samples, descriptions, mediaScale, mediaDuration;
	};

	struct Row {
		Common::String name;
		bool opens;
		int timeScale, duration;
		int top, left, bottom, right;
		int tracks;
		Common::Array<TrackRow> trackRows;
		Row() : opens(false), timeScale(0), duration(0), top(0), left(0), bottom(0), right(0), tracks(0) {}
	};

	static void split(const Common::String &text, char separator, Common::Array<Common::String> &parts) {
		Common::String current;
		for (uint i = 0; i < text.size(); i++) {
			if (text[i] == separator) {
				parts.push_back(current);
				current.clear();
			} else {
				current += text[i];
			}
		}

		parts.push_back(current);
	}

	static bool readRows(const Common::String &path, Common::Array<Row> &rows) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::String text((const char *)bytes.data(), bytes.size());
		Common::Array<Common::String> lines;
		split(text, '\n', lines);

		for (uint i = 0; i < lines.size(); i++) {
			if (lines[i].empty() || lines[i][0] == '#')
				continue;

			Common::Array<Common::String> fields;
			split(lines[i], '\t', fields);
			if (fields.size() < 10)
				continue;

			Row row;
			row.name = fields[0];
			row.opens = fields[1] == "ok";
			row.timeScale = atoi(fields[2].c_str());
			row.duration = atoi(fields[3].c_str());
			row.top = atoi(fields[4].c_str());
			row.left = atoi(fields[5].c_str());
			row.bottom = atoi(fields[6].c_str());
			row.right = atoi(fields[7].c_str());
			row.tracks = atoi(fields[8].c_str());

			Common::Array<Common::String> tracks;
			split(fields[9], ';', tracks);
			for (uint t = 0; t < tracks.size(); t++) {
				Common::Array<Common::String> numbers;
				split(tracks[t], ':', numbers);
				if (numbers.size() != 4)
					continue;

				TrackRow track;
				track.samples = atoi(numbers[0].c_str());
				track.descriptions = atoi(numbers[1].c_str());
				track.mediaScale = atoi(numbers[2].c_str());
				track.mediaDuration = atoi(numbers[3].c_str());
				row.trackRows.push_back(track);
			}

			rows.push_back(row);
		}

		return true;
	}

	// The references of the type 'url ' name a file of the folder of the structure movies, as the original finds it; the aliases of
	// the corpus name a file of another disk, which the original does not find either
	class FolderResolver : public QuickTime::DataRefResolver {
	public:
		explicit FolderResolver(const Common::String &folder) : _folder(folder) {}

		Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
			if (ref.type != MKTAG('u', 'r', 'l', ' '))
				return nullptr;

			uint start = 0;
			for (uint i = 0; i < ref.path.size(); i++) {
				if (ref.path[i] == '/' || ref.path[i] == ':')
					start = i + 1;
			}

			Common::FSNode node(Common::Path(_folder + "/structure/" + Common::String(ref.path.c_str() + start)));
			return node.createReadStream();
		}

	private:
		Common::String _folder;
	};

	// What this library does and the original does not, or the other way round, and why: bits 0 to 2 of the releases are 3.0, 4.1.2 and 5.02
	struct Known {
		const char *name;
		uint releases;
		const char *why;
	};

	static const Known *knownPortOnly(uint &count) {
		static const Known list[] = {
			{"handlers/hint_track_rtp.mov", 7, "no handler for the type 'hint': the original refuses the movie, this library disables the track"},
			{"robustness/unknown_media_type_xxxx.mov", 7, "no handler for the type: the original refuses the movie, this library disables the track"},
			{"structure/ext_dataref_missing_file.mov", 7, "a data reference that cannot be resolved: the original refuses the movie, this library "
				"disables the track"},
			{"structure/ext_dataref_alias.mov", 6, "an alias that cannot be resolved: 4.1.2 and later refuse the movie, this library disables the track "
				"(3.0 opens the movie without the track as well)"},
			{"robustness/child_larger_than_parent.mov", 7, "the atom reader keeps what it could read of a damaged movie, the original refuses it"},
			{"robustness/moov_size_overflow.mov", 7, "the atom reader keeps what it could read of a damaged movie, the original refuses it"},
			{"robustness/stsz_count_too_large.mov", 7, "the atom reader keeps what it could read of a damaged movie, the original refuses it"},
			{"robustness/truncated_inside_moov.mov", 7, "the atom reader keeps what it could read of a damaged movie, the original refuses it"},
			{"structure/co64_offsets.mov", 1, "64 bit offsets: 3.0 refuses them, this library reads them"},
			{"structure/layout_mdat64.mov", 1, "64 bit offsets: 3.0 refuses them, this library reads them"}
		};
		count = ARRAYSIZE(list);
		return list;
	}

	static const Known *knownToolOnly(uint &count) {
		static const Known list[] = {
			{"robustness/mvhd_timescale_zero.mov", 7, "the atom reader refuses a movie time scale of 0, the original keeps it"}
		};
		count = ARRAYSIZE(list);
		return list;
	}

	static const char *explained(const Known *(*table)(uint &), const Common::String &name, uint release) {
		uint count = 0;
		const Known *list = table(count);
		for (uint i = 0; i < count; i++) {
			if (name == list[i].name && (list[i].releases & (1u << release)))
				return list[i].why;
		}

		return nullptr;
	}

	// A rig whose media types are all played by the fake handler: the ones that the original has a handler for
	static void registerFakes(Rig &rig) {
		static const char *const types[] = {"vide", "soun", "text", "sprt", "twen", "tmcd", "musi", "MPEG", "qtvr", "pano"};
		for (uint i = 0; i < ARRAYSIZE(types); i++) {
			QuickTime::ComponentInfo info;
			info.name = "Fake";
			const QuickTime::OSType type = MKTAG(types[i][0], types[i][1], types[i][2], types[i][3]);

			// the fake goes first: every built-in handler of the type is taken out
			QuickTime::ComponentDescription wanted(QuickTimeModern::kMediaHandlerComponentType, type, 0);
			for (QuickTime::ComponentID id = rig.runtime().components().findNext(0, wanted); id; id = rig.runtime().components().findNext(0, wanted))
				rig.runtime().components().unregisterComponent(id);

			const QuickTime::ComponentDescription description = QuickTimeModern::describeMediaHandler(type);
			rig.runtime().components().registerComponent(description, info, new FakeComponent(rig.env), QuickTime::kRegisterOwned);
		}
	}

	// Cinepak asks the system for the screen format when its decoder is made
	QuickTimeModernIcmTest::IcmWorld *_world;

public:
	void setUp() {
		_world = new QuickTimeModernIcmTest::IcmWorld();
	}

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_corpus_movies_open_with_the_time_scale_duration_box_and_tracks_of_the_reference_tool() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MMOVIE_REFS");
		if (corpus.empty() || refs.empty())
			return;

		static const struct {
			const char *file;
			QuickTime::Version version;
		} releases[] = {{"index_300.tsv", QuickTime::kVersion3_0}, {"index_412.tsv", QuickTime::kVersion4_12}, {"index_502.tsv", QuickTime::kVersion5_02}};

		Common::String report;
		Common::String known;
		uint compared = 0, differences = 0, onlyReference = 0, onlyPort = 0, avi = 0, opened = 0, explainedCount = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<Row> rows;
			if (!readRows(refs + "/" + releases[r].file, rows))
				continue;

			FolderResolver resolver(corpus);
			const int release = (int)releases[r].version;
			Rig rig(releases[r].version, false, 32, 0, &resolver);
			registerFakes(rig);

			for (uint i = 0; i < rows.size(); i++) {
				const Row &row = rows[i];
				if (row.name.hasSuffix(".avi")) {
					avi++;
					continue;
				}

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + row.name, file))
					continue;

				ModernMovie *movie = rig.openFile(file);
				rig.runtime().getMoviesError();

				if (!movie) {
					if (row.opens) {
						const char *why = explained(knownToolOnly, row.name, r);
						if (why) {
							explainedCount++;
							known += Common::String::format("  %s release %d: %s\n", row.name.c_str(), release, why);
						} else {
							onlyReference++;
							report += Common::String::format("  %s release %d: the original opens it, this library does not\n", row.name.c_str(), release);
						}
					}

					continue;
				}

				opened++;
				if (!row.opens) {
					const char *why = explained(knownPortOnly, row.name, r);
					if (why) {
						explainedCount++;
						known += Common::String::format("  %s release %d: %s\n", row.name.c_str(), release, why);
					} else {
						onlyPort++;
						report += Common::String::format("  %s release %d: this library opens it, the original does not\n", row.name.c_str(), release);
					}

					rig.runtime().closeMovie(movie);
					continue;
				}

				compared++;
				const Common::Rect box = movie->box();
				const bool emptyReference = row.right <= row.left || row.bottom <= row.top;
				const Common::Rect expectedBox(row.left, row.top, row.right, row.bottom);
				const bool sameBox = emptyReference ? box.isEmpty() : box == expectedBox;
				Common::String what;
				if (movie->timeScale() != row.timeScale)
					what += Common::String::format(" time scale %d (%d)", movie->timeScale(), row.timeScale);

				if (movie->duration() != row.duration)
					what += Common::String::format(" duration %d (%d)", (int)movie->duration(), row.duration);

				if (!sameBox)
					what += Common::String::format(" box %d,%d,%d,%d (%d,%d,%d,%d)", box.top, box.left, box.bottom, box.right, row.top, row.left,
						row.bottom, row.right);

				if ((int)movie->trackCount() != row.tracks)
					what += Common::String::format(" tracks %u (%d)", movie->trackCount(), row.tracks);

				for (uint t = 0; t < row.trackRows.size() && t < movie->trackCount(); t++) {
					const QuickTime::MediaInfo &media = movie->trackAt(t)->media().info();
					const TrackRow &expected = row.trackRows[t];
					if ((int)media.samples.sampleCount() != expected.samples || (int)media.samples.descriptions.size() != expected.descriptions ||
							media.timeScale != expected.mediaScale || (int)media.duration != expected.mediaDuration)
						what += Common::String::format(" track %u: %u:%u:%d:%u (%d:%d:%d:%d)", t + 1, media.samples.sampleCount(),
							media.samples.descriptions.size(), media.timeScale, media.duration, expected.samples, expected.descriptions,
							expected.mediaScale, expected.mediaDuration);
				}

				if (!what.empty()) {
					differences++;
					report += Common::String::format("  %s release %d:%s\n", row.name.c_str(), release, what.c_str());
				}

				// the tracks are evaluated at five times of the movie without a change of its box
				const int duration = (int)movie->duration();
				const int times[] = {0, duration / 4, duration / 2, duration * 3 / 4, duration > 0 ? duration - 1 : 0};
				for (uint t = 0; t < ARRAYSIZE(times); t++) {
					movie->setCurrentTime(times[t]);
					movie->evaluateTracks(times[t]);
				}

				rig.runtime().closeMovie(movie);
			}
		}

		const Common::String summary = Common::String::format("%u movies opened, %u compared with the original, %u differences, %u only the original opens, "
			"%u only this library opens, %u avi skipped, %u differences explained\n", opened, compared, differences, onlyReference, onlyPort, avi,
			explainedCount);
		TS_WARN((summary + report + known).c_str());
		TS_ASSERT_EQUALS(differences, 0u);
		TS_ASSERT_EQUALS(onlyReference, 0u);
		TS_ASSERT_EQUALS(onlyPort, 0u);
	}
	// The movies of the corpus played a little by the handlers of the engine (the real ones, as far as they are written): nothing is compared, the
	// run must not crash. Useful under ASan.
	void test_the_corpus_movies_play_a_little_with_the_handlers_of_the_engine_without_a_crash() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MMOVIE_REFS");
		if (corpus.empty() || refs.empty())
			return;

		static const struct {
			const char *file;
			QuickTime::Version version;
		} releases[] = {{"index_300.tsv", QuickTime::kVersion3_0}, {"index_412.tsv", QuickTime::kVersion4_12}, {"index_502.tsv", QuickTime::kVersion5_02}};

		uint opened = 0, played = 0, withPicture = 0, errors = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<Row> rows;
			if (!readRows(refs + "/" + releases[r].file, rows))
				continue;

			FolderResolver resolver(corpus);
			Rig rig(releases[r].version, false, 32, 0, &resolver);

			for (uint i = 0; i < rows.size(); i++) {
				// the movies that the original refuses are played too, as far as this library opens them
				if (rows[i].name.hasSuffix(".avi"))
					continue;

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + rows[i].name, file))
					continue;

				ModernMovie *movie = rig.openFile(file);
				if (rig.runtime().getMoviesError() != 0)
					errors++;

				if (!movie)
					continue;

				opened++;
				movie->start();
				for (int step = 0; step < 3; step++) {
					rig.clock.advance(100);
					rig.runtime().task();
				}

				if (movie->render() && !movie->box().isEmpty())
					withPicture++;

				movie->stop();
				movie->setCurrentTime(movie->duration() / 2);
				movie->render();
				movie->setCurrentTime(movie->duration() > 0 ? movie->duration() - 1 : 0);
				movie->render();
				played++;
				rig.runtime().closeMovie(movie);
			}
		}

		const Common::String summary = Common::String::format("%u movies opened, %u played, %u with a picture, %u errors on opening\n", opened, played,
			withPicture, errors);
		TS_WARN(summary.c_str());
	}
};
