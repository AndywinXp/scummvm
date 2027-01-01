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

#include "test/video/quicktime/modern_movie_media_support.h"
#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/edits.h"
#include "video/quicktime/modern/wired_internal.h"

// The media of movies in a track (4.1.2 and 5.02): the track of movies opens the movie that its sample names through the
// resolver of the data references, puts itself where the sample says, slaves the time of the movie to its own, gives the
// movies the names and the IDs that wired actions find them by, and moves the other tracks of its movie where its list of
// elements says.

class QuickTimeModernMovieMediaTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieMediaTest::World World;
	typedef QuickTimeModernMovieMediaTest::ChildSample ChildSample;
	typedef QuickTimeModernMovieMediaTest::ElementSpec ElementSpec;
	typedef QuickTime::AtomContainer::Atom Atom;

	static void forEachRelease(QuickTime::Version out[2]) {
		out[0] = QuickTime::kVersion4_12;
		out[1] = QuickTime::kVersion5_02;
	}

	// One movie of a track of movies that opens child.mov, 600 units long, in a track of the size asked for
	static QuickTimeModern::ModernMovie *openParent(World &world, const ChildSample &sample, uint32 width = 100, uint32 height = 80) {
		world.resolver.files["child.mov"] = QuickTimeModernMovieMediaTest::childFile(600, "Child One", "5");
		return world.open(QuickTimeModernMovieMediaTest::parentFile(sample, 600, width, height));
	}

	static ChildSample sampleOfChild() {
		ChildSample sample;
		sample.url = "child.mov";
		return sample;
	}

public:
	void test_the_handler_of_movies_in_a_track_is_registered_from_4_1_2() {
		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			World world(versions[i]);
			const QuickTime::ComponentID id = world.runtime->components().findNext(0, QuickTimeModern::describeMediaHandler(MKTAG('m', 'o', 'o', 'v')));
			TS_ASSERT_EQUALS(id != 0, i > 0);
		}
	}

	void test_the_track_opens_the_movie_that_its_sample_names() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeModern::MovieMediaHandler *handler = World::handlerOf(*movie);
			TS_ASSERT(handler != nullptr);
			if (!handler)
				return;

			// Nothing is open before the movie is tasked
			TS_ASSERT(handler->childMovie() == nullptr);
			World::task(*movie);

			QuickTimeModern::ModernMovie *child = handler->childMovie();
			TS_ASSERT(child != nullptr);
			if (!child)
				return;

			TS_ASSERT_EQUALS(child->duration(), 600);
			TS_ASSERT_EQUALS(world.resolver.asked.size(), 1u);
			TS_ASSERT_EQUALS(world.resolver.asked[0], "child.mov");
			TS_ASSERT(child->parentTrack() == movie->trackAt(0));
			TS_ASSERT(child->isActive());
		}
	}

	void test_a_movie_that_cannot_be_opened_leaves_the_track_without_one() {
		World world(QuickTime::kVersion4_12);
		ChildSample sample = sampleOfChild();
		sample.url = "missing.mov";
		QuickTimeModern::ModernMovie *movie = world.open(QuickTimeModernMovieMediaTest::parentFile(sample, 600, 100, 80));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		World::task(*movie);
		TS_ASSERT(World::handlerOf(*movie)->childMovie() == nullptr);
		TS_ASSERT_EQUALS(world.resolver.asked[0], "missing.mov");
	}

	void test_the_track_takes_the_place_and_the_size_that_the_sample_gives() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			ChildSample sample = sampleOfChild();
			sample.top = 10;
			sample.left = 20;
			sample.width = 50;
			sample.height = 30;
			QuickTimeModern::ModernMovie *movie = openParent(world, sample);
			if (!movie)
				return TS_FAIL("no movie");

			World::task(*movie);
			QuickTimeModern::ModernTrack *track = movie->trackAt(0);
			TS_ASSERT_EQUALS(track->width(), 50 << 16);
			TS_ASSERT_EQUALS(track->height(), 30 << 16);
			TS_ASSERT_EQUALS(track->matrix().m[2][0], 20 << 16);
			TS_ASSERT_EQUALS(track->matrix().m[2][1], 10 << 16);
			TS_ASSERT(track->clip() == nullptr);

			// The movie is as large as the track
			QuickTimeModern::ModernMovie *child = World::handlerOf(*movie)->childMovie();
			TS_ASSERT(child != nullptr);
			if (child)
				TS_ASSERT_EQUALS(child->box(), Common::Rect(0, 0, 50, 30));
		}
	}

	void test_the_picture_of_the_movie_is_drawn_into_the_place_of_the_track() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			world.resolver.files["child.mov"] = QuickTimeModernMovieMediaTest::childFile(600, nullptr, nullptr, "fill");
			ChildSample sample = sampleOfChild();
			sample.top = 10;
			sample.left = 20;
			sample.width = 50;
			sample.height = 30;
			QuickTimeModern::ModernMovie *movie = world.open(QuickTimeModernMovieMediaTest::parentFile(sample, 600, 100, 80));
			if (!movie)
				return TS_FAIL("no movie");

			// The first task opens the movie and puts the track in its place; the next ones draw it there
			World::task(*movie);
			movie->taskMovie(0);
			movie->taskMovie(0);

			// The picture of the movie has the box of the track
			TS_ASSERT_EQUALS(movie->box(), Common::Rect(20, 10, 70, 40));
			const Graphics::ManagedSurface &surface = movie->compositor().surface();
			TS_ASSERT_EQUALS(surface.w, 50);
			TS_ASSERT_EQUALS(surface.h, 30);
			if (surface.w != 50 || surface.h != 30)
				return;

			const uint32 red = QuickTimeModernMovieMediaTest::FillHandler::color(surface.format);
			TS_ASSERT_EQUALS(surface.getPixel(0, 0), red);
			TS_ASSERT_EQUALS(surface.getPixel(25, 15), red);
			TS_ASSERT_EQUALS(surface.getPixel(49, 29), red);
		}
	}

	void test_a_track_without_a_size_in_the_sample_keeps_the_size_of_the_track() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild(), 90, 70);
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::ModernTrack *track = movie->trackAt(0);
		TS_ASSERT_EQUALS(track->width(), 90 << 16);
		TS_ASSERT_EQUALS(track->height(), 70 << 16);
		TS_ASSERT_EQUALS(track->matrix().m[2][0], 0);
	}

	void test_a_movie_that_meets_the_rectangle_is_as_large_as_the_rectangle_allows_and_keeps_its_shape() {
		World world(QuickTime::kVersion4_12);
		ChildSample sample = sampleOfChild();
		sample.top = 0;
		sample.left = 0;
		sample.width = 100;
		sample.height = 100;
		sample.fit = "meet";
		QuickTimeModern::ModernMovie *movie = openParent(world, sample);
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);

		// 64 by 48 in a square of 100: the movie is 100 wide and 75 high
		QuickTimeModern::ModernTrack *track = movie->trackAt(0);
		TS_ASSERT_EQUALS(track->width(), 100 << 16);
		TS_ASSERT_EQUALS(track->height(), 75 << 16);
		TS_ASSERT(track->clip() == nullptr);
	}

	void test_a_movie_that_slices_the_rectangle_fills_it_and_is_cut_to_it() {
		World world(QuickTime::kVersion4_12);
		ChildSample sample = sampleOfChild();
		sample.top = 0;
		sample.left = 0;
		sample.width = 100;
		sample.height = 100;
		sample.fit = "slic";
		QuickTimeModern::ModernMovie *movie = openParent(world, sample);
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);

		// 64 by 48 is wider than high: it is 133 wide and 100 high, and only the square of the rectangle shows
		QuickTimeModern::ModernTrack *track = movie->trackAt(0);
		TS_ASSERT_EQUALS(track->width(), 133 << 16);
		TS_ASSERT_EQUALS(track->height(), 100 << 16);
		TS_ASSERT(track->clip() != nullptr);
		if (track->clip())
			TS_ASSERT_EQUALS(track->clip()->bounds(), Common::Rect(0, 0, 100, 100));
	}

	void test_a_movie_that_follows_the_time_of_the_track_has_its_time_base_as_master() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			ChildSample sample = sampleOfChild();
			sample.slaveTime = true;
			QuickTimeModern::ModernMovie *movie = openParent(world, sample);
			if (!movie)
				return TS_FAIL("no movie");

			World::task(*movie);
			QuickTimeModern::ModernMovie *child = World::handlerOf(*movie)->childMovie();
			TS_ASSERT(child != nullptr);
			if (!child)
				return;

			TS_ASSERT(child->timeBase().masterTimeBase() == &movie->timeBase());

			// The movie is as long as the sample: it plays at the rate of the track
			TS_ASSERT_EQUALS(child->timeBase().rate(), 0x10000);

			movie->setCurrentTime(250);
			TS_ASSERT_EQUALS(child->getCurrentTime(), 250);
		}
	}

	void test_a_movie_that_is_shorter_than_its_sample_plays_slower_to_last_as_long() {
		World world(QuickTime::kVersion4_12);
		world.resolver.files["child.mov"] = QuickTimeModernMovieMediaTest::childFile(300);
		ChildSample sample = sampleOfChild();
		sample.slaveTime = true;
		QuickTimeModern::ModernMovie *movie = world.open(QuickTimeModernMovieMediaTest::parentFile(sample, 600, 100, 80));
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::ModernMovie *child = World::handlerOf(*movie)->childMovie();
		TS_ASSERT(child != nullptr);
		if (child)
			TS_ASSERT_EQUALS(child->timeBase().rate(), 0x8000);
	}

	void test_a_movie_that_plays_alone_stands_at_its_start_until_it_is_told_to_play() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::ModernMovie *child = World::handlerOf(*movie)->childMovie();
		TS_ASSERT(child != nullptr);
		if (!child)
			return;

		TS_ASSERT(child->timeBase().masterTimeBase() == nullptr);
		TS_ASSERT_EQUALS(child->rate(), 0);
		TS_ASSERT_EQUALS(child->getCurrentTime(), 0);
	}

	void test_the_volume_the_balance_and_the_tone_of_the_track_reach_the_movie_when_its_sound_plays() {
		World world(QuickTime::kVersion4_12);
		ChildSample sample = sampleOfChild();
		sample.slaveAudio = true;
		QuickTimeModern::ModernMovie *movie = openParent(world, sample);
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::MovieMediaHandler *handler = World::handlerOf(*movie);
		QuickTimeModern::ModernMovie *child = handler->childMovie();
		TS_ASSERT(child != nullptr);
		if (!child)
			return;

		handler->setVolume(0x80);
		TS_ASSERT_EQUALS(child->volume(), 0x80);

		int16 bass = 1;
		int16 treble = 1;
		handler->setBassAndTreble(10, -20);
		TS_ASSERT_EQUALS(handler->getBassAndTreble(bass, treble), 0);
		TS_ASSERT_EQUALS(bass, 10);
		TS_ASSERT_EQUALS(treble, -20);
	}

	void test_the_volume_of_a_movie_whose_sound_does_not_play_is_left_alone() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::MovieMediaHandler *handler = World::handlerOf(*movie);
		QuickTimeModern::ModernMovie *child = handler->childMovie();
		if (!child)
			return TS_FAIL("no child");

		const int16 before = child->volume();
		handler->setVolume(0x10);
		TS_ASSERT_EQUALS(child->volume(), before);
	}

	void test_the_list_of_elements_puts_the_tracks_of_the_movie_where_it_says() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			world.resolver.files["child.mov"] = QuickTimeModernMovieMediaTest::childFile(600);

			Common::Array<ElementSpec> elements;
			ElementSpec element;
			element.trackId = 3;
			element.startOffset = 300;
			elements.push_back(element);

			QuickTimeModernMovieTest::Tracks others;
			others.push_back(QuickTimeModernMovieTest::fakeTrack(3, 600));

			ChildSample sample = sampleOfChild();
			sample.slaveTime = true;
			QuickTimeModern::ModernMovie *movie = world.open(QuickTimeModernMovieMediaTest::parentFile(sample, 600, 100, 80, others,
				QuickTimeModernMovieMediaTest::properties(elements)));
			if (!movie)
				return TS_FAIL("no movie");

			QuickTimeModern::ModernTrack *moved = movie->trackById(3);
			TS_ASSERT(moved != nullptr);
			if (!moved)
				return;

			TS_ASSERT_EQUALS(moved->editList().offset(), 0);
			World::task(*movie);

			// The track starts at 300 and lasts as long as it did; the movie lasts until its end
			TS_ASSERT_EQUALS(moved->editList().offset(), 300);
			TS_ASSERT_EQUALS(moved->duration(), 900);
			TS_ASSERT_EQUALS(movie->duration(), 900);
		}
	}

	void test_the_end_of_an_element_cuts_the_track_of_the_movie() {
		World world(QuickTime::kVersion4_12);
		world.resolver.files["child.mov"] = QuickTimeModernMovieMediaTest::childFile(600);

		Common::Array<ElementSpec> elements;
		ElementSpec element;
		element.trackId = 3;
		element.hasEnd = true;
		element.endOffset = 400;
		elements.push_back(element);

		QuickTimeModernMovieTest::Tracks others;
		others.push_back(QuickTimeModernMovieTest::fakeTrack(3, 600));

		QuickTimeModern::ModernMovie *movie = world.open(QuickTimeModernMovieMediaTest::parentFile(sampleOfChild(), 600, 100, 80, others,
			QuickTimeModernMovieMediaTest::properties(elements)));
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::ModernTrack *cut = movie->trackById(3);
		TS_ASSERT_EQUALS(cut->duration(), 400);
	}

	void test_a_reference_that_a_program_gives_is_loaded_by_its_number() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			ChildSample sample = sampleOfChild();
			sample.url = "";
			QuickTimeModern::ModernMovie *movie = openParent(world, sample);
			if (!movie)
				return TS_FAIL("no movie");

			World::task(*movie);
			QuickTimeModern::MovieMediaHandler *handler = World::handlerOf(*movie);
			TS_ASSERT(handler->childMovie() == nullptr);

			Common::Array<byte> url;
			const char *text = "child.mov";
			for (const char *p = text; *p; p++)
				url.push_back((byte)*p);

			url.push_back(0);
			TS_ASSERT_EQUALS(handler->setDataReference(7, MKTAG('u', 'r', 'l', ' '), url), 0);

			QuickTimeModern::MovieDataReference reference;
			int16 index = 0;
			TS_ASSERT_EQUALS(handler->dataReference(7, 0, reference, index), 0);
			TS_ASSERT_EQUALS(reference.type, MKTAG('u', 'r', 'l', ' '));
			TS_ASSERT_EQUALS(index, 1);
			TS_ASSERT(handler->dataReference(8, 0, reference, index) != 0);

			TS_ASSERT_EQUALS(handler->loadFromDataReference(7), 0);
			TS_ASSERT(handler->childMovie() != nullptr);
		}
	}

	void test_the_actions_that_add_and_load_a_movie_do_what_the_handler_does() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			ChildSample sample = sampleOfChild();
			sample.url = "";
			QuickTimeModern::ModernMovie *movie = openParent(world, sample);
			if (!movie)
				return TS_FAIL("no movie");

			movie->enableWiredActions(true);
			World::task(*movie);
			QuickTimeModern::MovieMediaHandler *handler = World::handlerOf(*movie);

			typedef QuickTimeModernWiredTest::Actions Actions;
			Actions add;
			Atom action = add.action(11264);
			add.parameterLong(action, 7);
			add.parameter(action, QuickTimeModernWiredTest::bytesOf("child.mov"));
			TS_ASSERT_EQUALS(QuickTimeModernWiredWorld::run(*movie, 0, 11264, add, action), 0);

			Actions load;
			Atom loadAction = load.action(11265);
			load.parameterLong(loadAction, 7);
			TS_ASSERT_EQUALS(QuickTimeModernWiredWorld::run(*movie, 0, 11265, load, loadAction), 0);
			TS_ASSERT(handler->childMovie() != nullptr);
		}
	}

	void test_an_action_for_a_track_that_plays_no_movies_answers_that_the_media_does_not_match() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModernMovieTest::Tracks others;
		others.push_back(QuickTimeModernMovieTest::fakeTrack(3, 600));
		world.resolver.files["child.mov"] = QuickTimeModernMovieMediaTest::childFile(600);
		QuickTimeModern::ModernMovie *movie = world.open(QuickTimeModernMovieMediaTest::parentFile(sampleOfChild(), 600, 100, 80, others));
		if (!movie)
			return TS_FAIL("no movie");

		movie->enableWiredActions(true);
		QuickTimeModernWiredTest::Actions actions;
		Atom action = actions.action(11265);
		actions.parameterLong(action, 1);
		TS_ASSERT_EQUALS(QuickTimeModernWiredWorld::run(*movie, 1, 11265, actions, action), -2018);
	}

	void test_a_target_names_the_movie_of_a_track_by_the_name_or_the_id_that_the_movie_gives_itself() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			World world(versions[i]);
			QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
			if (!movie)
				return TS_FAIL("no movie");

			movie->enableWiredActions(true);
			World::task(*movie);
			QuickTimeModern::ModernMovie *child = World::handlerOf(*movie)->childMovie();
			TS_ASSERT(child != nullptr);

			typedef QuickTimeModernWiredTest::Actions Actions;
			QuickTimeModern::WiredTarget where;
			where.track = movie->trackAt(0);
			QuickTimeModern::WiredContext context(*movie->wired(), nullptr, where);

			// By its name: a Pascal string
			Actions byName;
			Atom action = byName.action(1025);
			Atom target = byName.add(action, "targ", 0);
			QuickTimeModernWiredTest::Bytes name;
			name.push_back(9);
			name = QuickTimeModernWiredTest::join(name, QuickTimeModernWiredTest::bytesOf("child one"));
			byName.add(target, "momn", 1, name);
			QuickTimeModern::WiredActionList list;
			list.container = &byName.container;
			QuickTimeModern::ModernMovie *found = nullptr;
			TS_ASSERT_EQUALS(context.resolveMovie(list, action, found), 0);
			TS_ASSERT(found == child);

			// By its ID
			Actions byId;
			Atom idAction = byId.action(1025);
			Atom idTarget = byId.add(idAction, "targ", 0);
			byId.add(idTarget, "momi", 1, QuickTimeModernWiredTest::bytesBE32(5));
			list.container = &byId.container;
			found = nullptr;
			TS_ASSERT_EQUALS(context.resolveMovie(list, idAction, found), 0);
			TS_ASSERT(found == child);

			// A name that no movie has
			Actions none;
			Atom noneAction = none.action(1025);
			Atom noneTarget = none.add(noneAction, "targ", 0);
			QuickTimeModernWiredTest::Bytes other;
			other.push_back(5);
			other = QuickTimeModernWiredTest::join(other, QuickTimeModernWiredTest::bytesOf("other"));
			none.add(noneTarget, "momn", 1, other);
			list.container = &none.container;
			found = child;
			TS_ASSERT(context.resolveMovie(list, noneAction, found) != 0);
			TS_ASSERT(found == nullptr);
		}
	}

	void test_the_movie_that_plays_a_movie_is_its_parent_and_the_one_above_all_is_its_root() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::ModernMovie *child = World::handlerOf(*movie)->childMovie();
		if (!child)
			return TS_FAIL("no child");

		TS_ASSERT(child->parentTrack() != nullptr);
		TS_ASSERT(child->parentTrack()->ownerMovie() == movie);
		TS_ASSERT(movie->parentTrack() == nullptr);
	}

	void test_the_movie_is_closed_with_the_track_that_plays_it() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		TS_ASSERT(World::handlerOf(*movie)->childMovie() != nullptr);
		TS_ASSERT_EQUALS(world.env.created, 1u);
		TS_ASSERT_EQUALS(world.env.destroyed, 0u);
		world.runtime->closeMovie(movie);
		TS_ASSERT_EQUALS(world.env.destroyed, 1u);
	}

	void test_a_track_that_stops_drops_its_movies() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		TS_ASSERT(World::handlerOf(*movie)->childMovie() != nullptr);
		movie->setActive(false);
		TS_ASSERT(World::handlerOf(*movie)->childMovie() == nullptr);
		TS_ASSERT_EQUALS(world.env.destroyed, 1u);
	}

	void test_the_sample_can_ask_for_the_part_of_the_movie_that_plays() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = openParent(world, sampleOfChild());
		if (!movie)
			return TS_FAIL("no movie");

		World::task(*movie);
		QuickTimeModern::MovieMediaHandler *handler = World::handlerOf(*movie);
		QuickTime::TimeScale scale = 0;
		TS_ASSERT_EQUALS(handler->childTimeScale(scale), 0);
		TS_ASSERT_EQUALS(scale, 600);
		QuickTime::TimeValue duration = 0;
		TS_ASSERT_EQUALS(handler->childDuration(duration), 0);
		TS_ASSERT_EQUALS(duration, 600);

		Common::Array<int32> ids;
		TS_ASSERT_EQUALS(handler->childTrackIds(ids), 0);
		TS_ASSERT_EQUALS(ids.size(), 1u);
		QuickTime::OSType type = 0;
		TS_ASSERT_EQUALS(handler->childTrackMediaType(1, type), 0);
		TS_ASSERT_EQUALS(type, MKTAG('f', 'a', 'k', 'e'));
		TS_ASSERT(handler->childTrackMediaType(9, type) != 0);
	}

	void test_a_track_that_takes_the_duration_of_its_movie_is_as_long_as_the_movie() {
		QuickTime::Version versions[2];
		forEachRelease(versions);
		for (uint i = 0; i < 2; i++) {
			const uint32 durations[2] = {900, 300};
			for (uint k = 0; k < 2; k++) {
				World world(versions[i]);
				world.resolver.files["child.mov"] = QuickTimeModernMovieMediaTest::childFile(durations[k]);
				ChildSample sample = sampleOfChild();
				sample.slaveTrack = true;
				sample.slaveTime = true;
				QuickTimeModern::ModernMovie *movie = world.open(QuickTimeModernMovieMediaTest::parentFile(sample, 600, 100, 80));
				if (!movie)
					return TS_FAIL("no movie");

				World::task(*movie);
				QuickTimeModern::ModernTrack *track = movie->trackAt(0);
				TS_ASSERT_EQUALS(track->duration(), (QuickTime::TimeValue)durations[k]);
				TS_ASSERT_EQUALS(movie->duration(), (QuickTime::TimeValue)durations[k]);

				// The movie plays at the rate of the track
				QuickTimeModern::ModernMovie *child = World::handlerOf(*movie)->childMovie();
				TS_ASSERT(child != nullptr);
				if (child)
					TS_ASSERT_EQUALS(child->timeBase().rate(), 0x10000);
			}
		}
	}
};
