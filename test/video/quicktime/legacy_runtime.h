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

#include "audio/audiostream.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/legacy_movie_fakes.h"
#include "test/video/quicktime/legacy_video_support.h"

#include "video/quicktime/component.h"
#include "video/quicktime/legacy/errors.h"

// The runtime that opens, runs and closes movies: the registration of the built-in decompressors,
// what openMovie makes of a file (track choice, boxes, errors, who disposes of the stream), and the
// movies of the corpus against what the original engines make of them. The corpus tests read
// QUICKTIME_TEST_MOVIES and QUICKTIME_CORE_REFS and pass when they are not set.

using namespace QuickTimeLegacyTest;
using namespace QuickTimeTestAtoms;

class QuickTimeLegacyRuntimeTestSuite : public CxxTest::TestSuite {
	// A stream over bytes that counts its own deletion
	class CountedStream : public Common::MemoryReadStream {
	public:
		CountedStream(const Bytes &bytes, int *deleted) : Common::MemoryReadStream(copyOf(bytes), bytes.size(), DisposeAfterUse::YES), _deleted(deleted) {}
		~CountedStream() override { ++*_deleted; }

	private:
		static const byte *copyOf(const Bytes &bytes) {
			byte *copy = (byte *)malloc(bytes.size() ? bytes.size() : 1);
			if (bytes.size())
				memcpy(copy, bytes.data(), bytes.size());
			return copy;
		}

		int *_deleted;
	};

	static QuickTimeLegacy::LegacyRuntime *makeRuntime(QuickTime::Version version, ManualClock &clock) {
		QuickTime::Options options;
		options.timeSource = &clock;
		return static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(version, options));
	}

	static TrackSpec video(uint32 id, int layer = 0, uint32 frames = 10, uint32 frameDuration = 40) {
		TrackSpec track = videoTrack(frames, frameDuration);
		track.id = id;
		track.layer = layer;
		track.duration = frames * frameDuration;
		return track;
	}

	static TrackSpec sound(uint32 id) {
		TrackSpec track = soundTrack(22050, 2205, 22050);
		track.id = id;
		track.duration = 600;
		return track;
	}

	static Bytes movie(const Common::Array<TrackSpec> &tracks, uint32 duration = 600) {
		return movieFile(600, duration, tracks, 20000);
	}

	static const QuickTime::Version *releases() {
		static const QuickTime::Version all[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		return all;
	}

	static Common::Array<QuickTimeLegacy::LegacyTrack *> tracksOf(QuickTime::Movie *movie) {
		Common::Array<QuickTimeLegacy::LegacyTrack *> result;
		for (uint i = 0; i < movie->trackCount(); i++)
			result.push_back(static_cast<QuickTimeLegacy::LegacyTrack *>(movie->track(i)));
		return result;
	}


	// The md5 of the PPM that the original writes for a 32 bit surface: P6, the size, 255, then
	// red, green and blue of each pixel
	static Common::String ppmDigest(const Graphics::Surface &surface) {
		Common::Array<byte> ppm;
		Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		for (uint i = 0; i < header.size(); i++)
			ppm.push_back((byte)header[i]);

		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				uint8 red, green, blue;
				surface.format.colorToRGB(*(const uint32 *)surface.getBasePtr(x, y), red, green, blue);
				ppm.push_back(red);
				ppm.push_back(green);
				ppm.push_back(blue);
			}
		}

		Common::MemoryReadStream stream(ppm.data(), ppm.size());
		return Common::computeStreamMD5AsString(stream);
	}

	// Cinepak asks the system for the screen format when its decoder is made, which the AVI file of
	// the corpus makes necessary
	QuickTimeLegacyVideoTest::World *_world;

public:
	void setUp() {
		_world = new QuickTimeLegacyVideoTest::World();
	}

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_every_release_registers_each_built_in_decompressor_once() {
		const char *formats[] = {"cvid", "rpza", "rle ", "smc ", "raw ", "jpeg", "IV31", "IV32", "iv31", "iv32"};

		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			const QuickTime::OSType decompressor = MKTAG('d', 'c', 'm', 'p');

			// the raw Indeo module exists in the first two releases only
			const uint yvu9 = r == 2 ? 0u : 1u;
			TS_ASSERT_EQUALS(runtime->components().count(QuickTime::ComponentDescription(decompressor, 0, 0)), ARRAYSIZE(formats) + yvu9);
			TS_ASSERT_EQUALS(runtime->components().count(QuickTime::ComponentDescription(decompressor, MKTAG('Y', 'V', 'U', '9'), 0)), yvu9);
			for (uint i = 0; i < ARRAYSIZE(formats); i++) {
				QuickTime::OSType format = MKTAG(formats[i][0], formats[i][1], formats[i][2], formats[i][3]);
				TS_ASSERT_EQUALS(runtime->components().count(QuickTime::ComponentDescription(decompressor, format, 0)), 1u);
			}

			delete runtime;
		}
	}

	void test_a_registered_decompressor_can_be_opened_and_closed() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);

		QuickTime::ComponentInstance *instance = runtime->components().openDefault(MKTAG('d', 'c', 'm', 'p'), MKTAG('r', 'l', 'e', ' '));
		TS_ASSERT(instance != nullptr);
		if (instance)
			TS_ASSERT_EQUALS(runtime->components().close(instance), QuickTime::kNoErr);

		delete runtime;
	}

	void test_a_stream_that_does_not_exist_or_holds_no_movie_is_refused() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);

			TS_ASSERT(runtime->openMovie(nullptr, DisposeAfterUse::YES) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kInvalidMovie);

			int deleted = 0;
			Bytes tiny;
			tiny.push_back(1);
			TS_ASSERT(runtime->openMovie(new CountedStream(tiny, &deleted), DisposeAfterUse::YES) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kInvalidMovie);
			TS_ASSERT_EQUALS(deleted, 1);

			Writer garbage;
			garbage.zeros(200);
			TS_ASSERT(runtime->openMovie(new CountedStream(garbage.data(), &deleted), DisposeAfterUse::YES) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), r == 0 ? QuickTimeLegacy::kNoMovieInDataFork : QuickTimeLegacy::kInvalidMovie);
			TS_ASSERT_EQUALS(deleted, 2);
			TS_ASSERT_EQUALS(runtime->getMoviesStickyError(), QuickTimeLegacy::kInvalidMovie);

			delete runtime;
		}
	}

	void test_a_stream_the_caller_keeps_is_not_deleted_by_a_refusal() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);
		int deleted = 0;
		Writer garbage;
		garbage.zeros(200);
		CountedStream *stream = new CountedStream(garbage.data(), &deleted);

		TS_ASSERT(runtime->openMovie(stream, DisposeAfterUse::NO) == nullptr);
		TS_ASSERT_EQUALS(deleted, 0);

		delete stream;
		TS_ASSERT_EQUALS(deleted, 1);
		delete runtime;
	}

	void test_a_movie_with_a_track_of_a_kind_nobody_plays_is_invalid() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);
		int deleted = 0;
		Common::Array<TrackSpec> tracks;
		TrackSpec odd = video(1);
		odd.mediaType = "xxxx";
		tracks.push_back(odd);

		TS_ASSERT(runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kInvalidMovie);
		TS_ASSERT_EQUALS(deleted, 1);
		delete runtime;
	}

	static Bytes withExternalData(Bytes file) {
		for (uint i = 0; i + 8 <= file.size(); i++) {
			// the entry of the data reference: 'alis', the version and the flags, whose lowest bit
			// says that the data is in this file
			if (memcmp(&file[i], "alis", 4) == 0 && file[i + 4] == 0 && file[i + 5] == 0 && file[i + 6] == 0 && file[i + 7] == 1)
				file[i + 7] = 0;
		}

		return file;
	}

	void test_a_movie_whose_tracks_keep_their_data_in_other_files_is_told_apart_from_one_that_cannot_be_played() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;

			Common::Array<TrackSpec> videoOnly;
			videoOnly.push_back(video(1));
			TS_ASSERT(runtime->openMovie(new CountedStream(withExternalData(movie(videoOnly)), &deleted), DisposeAfterUse::YES) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kInvalidDataRef);
			TS_ASSERT_EQUALS(deleted, 1);

			// a video track whose description cannot be shown (a depth that no display has) leaves
			// a movie with nothing to play
			Common::Array<TrackSpec> badDescription;
			TrackSpec strange = video(1);
			strange.descriptions.clear();
			strange.descriptions.push_back(videoDescription("rle ", 64, 48, 7));
			badDescription.push_back(strange);
			TS_ASSERT(runtime->openMovie(new CountedStream(movie(badDescription), &deleted), DisposeAfterUse::YES) == nullptr);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), QuickTimeLegacy::kInvalidMovie);
			TS_ASSERT_EQUALS(deleted, 2);

			delete runtime;
		}
	}

	void test_a_movie_opens_with_its_tracks_in_the_order_of_the_toolbox() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;
			Common::Array<TrackSpec> tracks;
			tracks.push_back(sound(2));
			tracks.push_back(video(1));

			QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);

			TS_ASSERT(opened != nullptr);
			if (opened) {
				TS_ASSERT_EQUALS(opened->trackCount(), 2u);
				TS_ASSERT_EQUALS(opened->track(0)->mediaType(), MKTAG('v', 'i', 'd', 'e'));
				TS_ASSERT_EQUALS(opened->track(1)->mediaType(), MKTAG('s', 'o', 'u', 'n'));
				TS_ASSERT_EQUALS(opened->timeScale(), 600);
				TS_ASSERT_EQUALS(opened->duration(), 600);
				TS_ASSERT_EQUALS(opened->box(), Common::Rect(0, 0, 64, 48));
				TS_ASSERT_EQUALS(opened->volume(), 256);
				TS_ASSERT_EQUALS(opened->getCurrentTime(), 66); // the current time of the header
				TS_ASSERT_EQUALS(opened->rate(), 0);
				TS_ASSERT(!opened->isActive());
				TS_ASSERT(opened->track(0)->enabled());
				TS_ASSERT_EQUALS(runtime->movieCount(), 1u);
				TS_ASSERT_EQUALS(runtime->scheduler().nextAlarm(), 0u);
			}

			runtime->closeMovie(opened);
			TS_ASSERT_EQUALS(deleted, 1);
			TS_ASSERT_EQUALS(runtime->movieCount(), 0u);
			delete runtime;
		}
	}

	void test_the_runtime_has_no_error_after_a_good_open() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);
		int deleted = 0;
		Common::Array<TrackSpec> tracks;
		tracks.push_back(video(1));

		QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);

		TS_ASSERT(opened != nullptr);
		TS_ASSERT_EQUALS(runtime->getMoviesError(), 0);
		TS_ASSERT_EQUALS(runtime->getMoviesStickyError(), 0);
		runtime->closeMovie(opened);
		delete runtime;
	}

	void test_of_the_tracks_of_one_kind_the_lowest_layer_wins_then_the_highest_id() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;

			Common::Array<TrackSpec> byLayer;
			byLayer.push_back(video(1, 5));
			byLayer.push_back(video(2, 0));
			byLayer.push_back(video(3, 5));
			QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(byLayer), &deleted), DisposeAfterUse::YES);
			TS_ASSERT(opened != nullptr);
			if (opened) {
				Common::Array<QuickTimeLegacy::LegacyTrack *> kept = tracksOf(opened);
				TS_ASSERT_EQUALS(kept.size(), 1u);
				if (kept.size() == 1)
					TS_ASSERT_EQUALS(kept[0]->id(), 2u);
				runtime->closeMovie(opened);
			}

			Common::Array<TrackSpec> byId;
			byId.push_back(video(1));
			byId.push_back(video(4));
			byId.push_back(video(3));
			opened = runtime->openMovie(new CountedStream(movie(byId), &deleted), DisposeAfterUse::YES);
			TS_ASSERT(opened != nullptr);
			if (opened) {
				Common::Array<QuickTimeLegacy::LegacyTrack *> kept = tracksOf(opened);
				TS_ASSERT_EQUALS(kept.size(), 1u);
				if (kept.size() == 1)
					TS_ASSERT_EQUALS(kept[0]->id(), 4u);
				runtime->closeMovie(opened);
			}

			delete runtime;
		}
	}

	void test_the_alternate_group_prefers_the_language_of_the_user() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);
		int deleted = 0;
		Common::Array<TrackSpec> tracks;
		TrackSpec english = video(1);
		english.alternateGroup = 1;
		english.language = 0;
		TrackSpec french = video(2);
		french.alternateGroup = 1;
		french.language = 1;
		tracks.push_back(english);
		tracks.push_back(french);

		QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);

		TS_ASSERT(opened != nullptr);
		if (opened) {
			Common::Array<QuickTimeLegacy::LegacyTrack *> kept = tracksOf(opened);
			TS_ASSERT_EQUALS(kept.size(), 1u);
			if (kept.size() == 1)
				TS_ASSERT_EQUALS(kept[0]->id(), 1u);
			runtime->closeMovie(opened);
		}

		delete runtime;
	}

	void test_the_releases_keep_one_sound_track_or_every_sound_track() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;
			Common::Array<TrackSpec> tracks;
			tracks.push_back(video(1));
			tracks.push_back(sound(2));
			tracks.push_back(sound(3));

			QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);

			TS_ASSERT(opened != nullptr);
			if (opened) {
				Common::Array<QuickTimeLegacy::LegacyTrack *> kept = tracksOf(opened);
				if (releases()[r] == QuickTime::kVersion1_1) {
					TS_ASSERT_EQUALS(kept.size(), 2u);
				} else {
					// every sound track, in the order of the file, the first enabled one owns the
					// output
					TS_ASSERT_EQUALS(kept.size(), 3u);
					if (kept.size() == 3) {
						TS_ASSERT_EQUALS(kept[1]->id(), 2u);
						TS_ASSERT_EQUALS(kept[2]->id(), 3u);
					}
				}
				runtime->closeMovie(opened);
			}

			delete runtime;
		}
	}

	void test_a_sound_track_starts_enabled_and_a_video_track_follows_its_header() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);
		int deleted = 0;
		Common::Array<TrackSpec> tracks;
		TrackSpec hidden = video(1);
		hidden.flags = 2; // in the movie, not enabled
		tracks.push_back(hidden);
		TrackSpec quiet = sound(2);
		quiet.flags = 2;
		tracks.push_back(quiet);

		QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);

		TS_ASSERT(opened != nullptr);
		if (opened) {
			TS_ASSERT_EQUALS(opened->trackCount(), 2u);
			TS_ASSERT(!opened->track(0)->enabled());
			TS_ASSERT(opened->track(1)->enabled());
			runtime->closeMovie(opened);
		}

		delete runtime;
	}

	void test_a_track_that_is_not_in_the_movie_is_left_out_by_the_2_releases() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;
			Common::Array<TrackSpec> tracks;
			tracks.push_back(video(1));
			TrackSpec preview = video(2);
			preview.flags = 1; // enabled, but not in the movie
			tracks.push_back(preview);

			QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);

			TS_ASSERT(opened != nullptr);
			if (opened) {
				// 1.1 does not look at the flag and takes the track with the higher id
				QuickTimeLegacy::LegacyTrack *kept = static_cast<QuickTimeLegacy::LegacyTrack *>(opened->track(0));
				TS_ASSERT_EQUALS(opened->trackCount(), 1u);
				TS_ASSERT_EQUALS(kept->id(), releases()[r] == QuickTime::kVersion1_1 ? 2u : 1u);
				runtime->closeMovie(opened);
			}

			delete runtime;
		}
	}

	void test_closing_a_movie_that_plays_takes_it_out_of_the_scheduler() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;
			Common::Array<TrackSpec> tracks;
			tracks.push_back(video(1));
			tracks.push_back(sound(2));
			QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);
			TS_ASSERT(opened != nullptr);
			if (!opened) {
				delete runtime;
				continue;
			}

			opened->start();
			clock.advance(100);
			runtime->task();
			TS_ASSERT(runtime->scheduler().nextAlarm() != 0);

			runtime->closeMovie(opened);

			TS_ASSERT_EQUALS(deleted, 1);
			TS_ASSERT_EQUALS(runtime->scheduler().nextAlarm(), 0u);
			clock.advance(100);
			runtime->task();
			delete runtime;
		}
	}

	void test_the_runtime_closes_the_movies_that_are_left_and_disposes_of_their_streams() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);
		int deleted = 0;
		Common::Array<TrackSpec> tracks;
		tracks.push_back(video(1));

		QuickTime::Movie *first = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);
		QuickTime::Movie *second = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);
		TS_ASSERT(first != nullptr && second != nullptr);
		TS_ASSERT_EQUALS(runtime->movieCount(), 2u);
		if (second)
			second->start();

		delete runtime;

		TS_ASSERT_EQUALS(deleted, 2);
	}

	void test_a_stream_that_stays_with_the_caller_outlives_the_movie() {
		ManualClock clock;
		QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(QuickTime::kVersion2_12, clock);
		int deleted = 0;
		Common::Array<TrackSpec> tracks;
		tracks.push_back(video(1));
		CountedStream *stream = new CountedStream(movie(tracks), &deleted);

		QuickTime::Movie *opened = runtime->openMovie(stream, DisposeAfterUse::NO);
		TS_ASSERT(opened != nullptr);
		runtime->closeMovie(opened);

		TS_ASSERT_EQUALS(deleted, 0);
		delete stream;
		delete runtime;
	}

	void test_the_alarm_of_a_playing_movie_follows_the_next_sample_of_its_video_track() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;
			Common::Array<TrackSpec> tracks;
			tracks.push_back(video(1, 0, 10, 20)); // a frame lasts 20 units, 33 ms
			QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks, 200), &deleted), DisposeAfterUse::YES);
			TS_ASSERT(opened != nullptr);
			if (!opened) {
				delete runtime;
				continue;
			}

			// min(next sample + 1 ms, now + the deadline of the release, now + 500): the second
			// frame starts 33 ms after the start
			opened->setCurrentTime(0);
			opened->start();
			runtime->task();
			TS_ASSERT_EQUALS(runtime->scheduler().alarm(static_cast<QuickTimeLegacy::LegacyMovie *>(opened)), 1034u);

			// the third frame starts at 40 units, 66 ms
			clock.set(1034);
			runtime->task();
			TS_ASSERT_EQUALS(runtime->scheduler().alarm(static_cast<QuickTimeLegacy::LegacyMovie *>(opened)), 1067u);

			runtime->closeMovie(opened);
			delete runtime;
		}
	}

	void test_a_movie_that_runs_and_is_rendered_in_memory_does_not_misbehave() {
		for (int r = 0; r < 3; r++) {
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			int deleted = 0;
			Common::Array<TrackSpec> tracks;
			tracks.push_back(video(1));
			tracks.push_back(sound(2));
			QuickTime::Movie *opened = runtime->openMovie(new CountedStream(movie(tracks), &deleted), DisposeAfterUse::YES);
			TS_ASSERT(opened != nullptr);
			if (!opened) {
				delete runtime;
				continue;
			}

			opened->start();
			for (int i = 0; i < 40; i++) {
				clock.advance(25);
				runtime->task();
			}

			TS_ASSERT(opened->getCurrentTime() > 400);
			opened->stop();
			opened->setCurrentTime(120);
			const Graphics::Surface *surface = opened->render();
			TS_ASSERT(surface != nullptr);
			if (surface) {
				TS_ASSERT_EQUALS(surface->w, 64);
				TS_ASSERT_EQUALS(surface->h, 48);
			}

			runtime->closeMovie(opened);
			delete runtime;
		}
	}

	// The movies of the corpus against the original engines: time scale, duration and movie box of
	// every movie that both open, and the movies that only one of them opens (they are listed, not
	// failed).
	void test_the_corpus_movies_open_with_the_time_scale_duration_and_box_of_the_reference() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_CORE_REFS");
		if (corpus.empty() || refs.empty())
			return;

		const char *files[] = {"index_11.tsv", "index_201.tsv", "index_212.tsv"};
		Common::String report;
		uint opened = 0, compared = 0, differences = 0, onlyReference = 0, onlyPort = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(refs + "/" + files[r], bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);

			while (!text.empty()) {
				uint end = 0;
				while (end < text.size() && text[end] != '\n')
					end++;
				Common::String line = text.substr(0, end);
				text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
				if (line.empty() || line[0] == '#')
					continue;

				char name[512];
				char status[16];
				int timeScale, duration, top, left, bottom, right, records;
				if (sscanf(line.c_str(), "%511[^\t]\t%15s\t%d\t%d\t%d\t%d\t%d\t%d\t%d", name, status, &timeScale, &duration, &top, &left, &bottom, &right,
						&records) != 9)
					continue;

				Common::String movieName(name);
				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + movieName, file))
					continue;

				Common::MemoryReadStream *stream = new Common::MemoryReadStream(file.data(), file.size());
				QuickTime::Movie *movie = runtime->openMovie(stream, DisposeAfterUse::YES);
				runtime->getMoviesError();
				const bool referenceOpens = Common::String(status) == "ok";

				if (!movie) {
					if (referenceOpens) {
						onlyReference++;
						report += Common::String::format("  %s: the reference opens it, the port does not\n", name);
					}
					continue;
				}

				opened++;
				if (!referenceOpens) {
					onlyPort++;
					report += Common::String::format("  %s: the port opens it, the reference does not\n", name);
				} else {
					compared++;
					Common::Rect box = movie->box();

					// A box that is inverted or has no area shows nothing, whatever 16-bit numbers
					// the original makes of it
					const bool referenceEmpty = right <= left || bottom <= top;
					const bool sameBox = referenceEmpty ? box.isEmpty() : (box.top == top && box.left == left && box.bottom == bottom && box.right == right);
					if (movie->timeScale() != timeScale || (int)movie->duration() != duration || !sameBox) {
						differences++;
						report += Common::String::format("  %s release %d: time scale %d duration %d box %d,%d,%d,%d, the reference has %d, %d, %d,%d,%d,%d\n",
							name, (int)releases()[r], movie->timeScale(), (int)movie->duration(), box.top, box.left, box.bottom, box.right, timeScale,
							duration, top, left, bottom, right);
					}
				}

				runtime->closeMovie(movie);
			}

			delete runtime;
		}

		TS_WARN(Common::String::format("%u movies opened, %u compared with the reference, %u differences, %u only the reference opens, "
			"%u only the port opens\n%s", opened, compared, differences, onlyReference, onlyPort, report.c_str()).c_str());
		TS_ASSERT_EQUALS(differences, 0u);
	}

	// A movie at a time against the picture that the original engines make of it at that time on a
	// display of 32 bits: the md5 of the recorded PPM. Every recorded picture was made by a movie
	// that had just been opened, and a frame decodes onto what the frames before it left: the movie
	// is opened again for each time, so that both start from the same buffer. The picture is made
	// the way a host composes its own timeline (setCurrentTime and render, which runs one task of a
	// movie that is not active) or the way the original runs it (active, prerolled, several passes
	// of the task, then drawn again).
	void comparePictures(bool activeMovie) {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		if (corpus.empty() || references.empty())
			return;

		const char *files[] = {"frames_11.tsv", "frames_201.tsv", "frames_212.tsv"};
		Common::String report;
		uint compared = 0, equal = 0, differ = 0, notOpened = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + files[r], bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);

			while (!text.empty()) {
				uint end = 0;
				while (end < text.size() && text[end] != '\n')
					end++;
				Common::String line = text.substr(0, end);
				text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
				if (line.empty() || line[0] == '#')
					continue;

				char name[512];
				char release[8];
				char status[32];
				char md5[64];
				int depth, time, width, height;
				if (sscanf(line.c_str(), "%511[^\t]\t%7s\t%d\t%d\t%31s\t%d\t%d\t%63s", name, release, &depth, &time, status, &width, &height, md5) != 8)
					continue;
				if (depth != 32 || Common::String(status) != "ok")
					continue;

				Common::Array<byte> file;
				QuickTime::Movie *movie = nullptr;
				if (QuickTimeAtomsFiles::readWholeFile(corpus + "/" + name, file))
					movie = runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
				runtime->getMoviesError();
				if (!movie) {
					notOpened++;
					continue;
				}

				// the tool puts a box that does not start at the origin there
				if (movie->box().left != 0 || movie->box().top != 0) {
					Common::Rect moved;
					moved.right = movie->box().width();
					moved.bottom = movie->box().height();
					movie->setBox(moved);
				}

				if (activeMovie) {
					movie->setActive(true);
					movie->setCurrentTime(time);
					movie->preroll(time, 0x10000);
					for (int pass = 0; pass < 8; pass++)
						runtime->task();

					static_cast<QuickTimeLegacy::LegacyMovie *>(movie)->invalidate();
					runtime->task();
				} else {
					movie->setCurrentTime(time);
				}

				const Graphics::Surface *surface = movie->render();
				compared++;
				if (!surface || surface->w != width || surface->h != height) {
					differ++;
					report += Common::String::format("  %s release %d time %d: a surface of %dx%d, the reference has %dx%d\n", name, (int)releases()[r], time,
						surface ? surface->w : 0, surface ? surface->h : 0, width, height);
				} else if (ppmDigest(*surface) == md5) {
					equal++;
				} else {
					differ++;
					if (differ < 40)
						report += Common::String::format("  %s release %d time %d: another picture\n", name, (int)releases()[r], time);
				}

				runtime->closeMovie(movie);
			}

			delete runtime;
		}

		TS_WARN(Common::String::format("%u pictures compared: %u equal, %u different, %u movies not opened\n%s", compared, equal, differ, notOpened,
			report.c_str()).c_str());
		TS_ASSERT_EQUALS(differ, 0u);
	}

	void test_the_pictures_a_host_composes_of_a_stopped_movie_are_those_of_the_original() {
		comparePictures(false);
	}

	void test_the_pictures_of_an_active_movie_after_several_tasks_are_those_of_the_original() {
		comparePictures(true);
	}

	// A movie with sound that plays by the clock of the test: the time advances with the clock and
	// the stream of the movie gives the sound that the tasks prepared
	void test_a_corpus_movie_with_sound_plays_through_the_runtime() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (corpus.empty())
			return;

		for (int r = 0; r < 3; r++) {
			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/audio/snd_twos_stereo_22k.mov", file))
				return;

			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			QuickTime::Movie *opened = runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
			TS_ASSERT(opened != nullptr);
			if (!opened) {
				delete runtime;
				continue;
			}

			Audio::AudioStream *stream = opened->audioStream();
			TS_ASSERT(stream != nullptr);
			if (stream) {
				TS_ASSERT_EQUALS(stream->getRate(), 22050);
				TS_ASSERT(stream->isStereo());
			}

			opened->start();
			uint32 heard = 0;
			for (int i = 0; i < 10; i++) {
				clock.advance(50);
				runtime->task();

				int16 samples[2048];
				int got = stream ? stream->readBuffer(samples, 2048) : 0;
				for (int k = 0; k < got; k++)
					heard += samples[k] < 0 ? -samples[k] : samples[k];
			}

			TS_ASSERT(heard > 0);
			// 500 ms at 600 units a second
			TS_ASSERT(opened->getCurrentTime() >= 299 && opened->getCurrentTime() <= 301);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), 0);

			opened->stop();
			runtime->closeMovie(opened);
			delete runtime;
		}
	}

	// The sound that a movie plays, as the recorded runs of the original describe it: a movie has a
	// stream of sound exactly when the original played something, and the stream has the format of
	// the wave device that the original opened.
	void test_the_sound_of_the_corpus_movies_has_the_format_of_the_original() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		if (corpus.empty() || references.empty())
			return;

		const char *files[] = {"pcm_11.tsv", "pcm_201.tsv", "pcm_212.tsv"};
		Common::String report;
		uint compared = 0, differences = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + files[r], bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);
			Common::String last;

			while (!text.empty()) {
				uint end = 0;
				while (end < text.size() && text[end] != '\n')
					end++;
				Common::String line = text.substr(0, end);
				text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
				if (line.empty() || line[0] == '#')
					continue;

				char name[512];
				char release[8];
				int start, durationMs, rate, channels, bits, frames;
				char md5[64];
				char status[32];
				if (sscanf(line.c_str(), "%511[^\t]\t%7s\t%d\t%d\t%d\t%d\t%d\t%d\t%63s\t%31s", name, release, &start, &durationMs, &rate, &channels, &bits,
						&frames, md5, status) != 10)
					continue;

				Common::String state(status);
				if (state == "open-failed" || state == "crash" || last == name)
					continue;
				last = name;

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + name, file))
					continue;

				QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
				runtime->getMoviesError();
				if (!movie)
					continue;

				compared++;
				Audio::AudioStream *stream = movie->audioStream();
				const bool plays = state != "no-sound" && rate > 0;
				if (plays != (stream != nullptr)) {
					differences++;
					report += Common::String::format("  %s release %d: the reference %s, the port has %s\n", name, (int)releases()[r],
						plays ? "plays sound" : "makes no sound", stream ? "a stream" : "no stream");
				} else if (stream && ((int)stream->getRate() != rate || stream->isStereo() != (channels == 2))) {
					differences++;
					report += Common::String::format("  %s release %d: a stream of %d Hz and %d channels, the reference has %d Hz and %d\n", name,
						(int)releases()[r], (int)stream->getRate(), stream->isStereo() ? 2 : 1, rate, channels);
				}

				runtime->closeMovie(movie);
			}

			delete runtime;
		}

		TS_WARN(Common::String::format("%u movies with sound compared, %u differences\n%s", compared, differences, report.c_str()).c_str());
		TS_ASSERT_EQUALS(differences, 0u);
	}

	// The frames that a movie shows, as the original engine lists them (the records of its video
	// table that are not hidden), against the times that nextInterestingTime() walks through, and
	// the frame step from each of them.
	void test_the_frames_of_the_corpus_are_the_ones_of_the_reference() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_CORE_REFS");
		if (corpus.empty() || refs.empty())
			return;

		const char *files[] = {"frames_11.tsv", "frames_201.tsv", "frames_212.tsv"};
		Common::String report;
		uint compared = 0, wrongFrames = 0, wrongSteps = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(refs + "/" + files[r], bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			ManualClock clock;
			QuickTimeLegacy::LegacyRuntime *runtime = makeRuntime(releases()[r], clock);

			while (!text.empty()) {
				uint end = 0;
				while (end < text.size() && text[end] != '\n')
					end++;
				Common::String line = text.substr(0, end);
				text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
				if (line.empty() || line[0] == '#')
					continue;

				uint tab = 0;
				while (tab < line.size() && line[tab] != '\t')
					tab++;
				if (tab >= line.size())
					continue;

				Common::String name = line.substr(0, tab);
				// the movie answers each time once: frames that start together are one
				Common::Array<int32> expected;
				bool together = false;
				for (const char *p = line.c_str() + tab + 1; *p;) {
					char *next = nullptr;
					int32 start = (int32)strtol(p, &next, 10);
					if (next == p)
						break;
					if (expected.empty() || expected.back() != start)
						expected.push_back(start);
					else
						together = true;
					p = next;
				}

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + name, file))
					continue;

				QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
				runtime->getMoviesError();
				if (!movie)
					continue;

				compared++;
				Common::Array<int32> found;
				uint32 flags = QuickTime::kNextTimeMediaSample | QuickTime::kNextTimeIgnoreActiveSegment | QuickTime::kNextTimeEdgeOK;
				QuickTime::TimeValue time = 0;
				while (found.size() < expected.size() + 4) {
					QuickTime::TimeValue length = 0;
					QuickTime::TimeValue next = movie->nextInterestingTime(flags, time, 0x10000, &length);
					if (next < 0 || (!found.empty() && next <= time))
						break;

					found.push_back(next);
					time = next;
					flags &= ~QuickTime::kNextTimeEdgeOK;
				}

				if (found != expected) {
					wrongFrames++;
					report += Common::String::format("  %s release %d: %u frames, the reference has %u\n", name.c_str(), (int)releases()[r], found.size(),
						expected.size());
				} else {
					// a step goes to the next frame, which is not the next time where frames start
					// together; a frame that starts past the end of the movie cannot be reached,
					// the time is clipped to the movie
					bool steps = true;
					for (uint i = 0; !together && i + 1 < expected.size() && i < 60 && steps && expected[i + 1] < (int32)movie->duration(); i++) {
						movie->setCurrentTime(expected[i]);
						movie->step(1);
						steps = movie->getCurrentTime() == expected[i + 1];
						if (i > 0 && steps) {
							movie->setCurrentTime(expected[i]);
							movie->step(-1);
							steps = movie->getCurrentTime() == expected[i - 1];
						}
					}

					if (!steps) {
						wrongSteps++;
						report += Common::String::format("  %s release %d: a frame step does not land on the neighbouring frame\n", name.c_str(),
							(int)releases()[r]);
					}
				}

				runtime->closeMovie(movie);
			}

			delete runtime;
		}

		TS_WARN(Common::String::format("%u movies compared, %u with other frames, %u with other frame steps\n%s", compared, wrongFrames, wrongSteps,
			report.c_str()).c_str());
		TS_ASSERT_EQUALS(wrongFrames, 0u);
		TS_ASSERT_EQUALS(wrongSteps, 0u);
	}
};
