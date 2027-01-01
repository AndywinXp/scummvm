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

#include "test/video/quicktime/modern_text_support.h"
#include "test/video/quicktime/modern_wired_world.h"
#include "video/quicktime/modern/controller.h"

// The chapters of a movie: the text track that another track refers to as its chapters, and the tracks that carry the name of a
// chapter in their user data. They are found by name, asked for by number, used by the actions that go to a chapter and select between
// two chapters, give the boundaries for the keys that skip to the next chapter and are what the time slider stands for when the movie
// says so. The expected values are worked out from the table of the chapters: three samples of 600 units, at 0, 600 and 1200.

class QuickTimeModernControllerChaptersTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredWorld::Actions Actions;
	typedef QuickTimeModernWiredWorld::Atom Atom;
	typedef QuickTimeModernWiredWorld::Bytes Bytes;
	typedef QuickTimeModernWiredWorld::World World;

	enum {
		kOk = 0
	};

	// The text track that holds the chapters, a track that refers to it, and the user data that asks for the slider of a chapter
	struct MovieSpec {
		bool chapterMode;     // The movie says that the slider stands for a chapter.
		bool bonusTrack;      // A track that starts at 900 and has a chapter name of its own in its user data.
		bool referToChapters; // A track refers to the text track as its chapters.

		MovieSpec() : chapterMode(false), bonusTrack(false), referToChapters(true) {}
	};

	static Bytes textOfName(const char *text) {
		using namespace QuickTimeTestAtoms;
		Writer w;
		w.u16(strlen(text));
		for (const char *c = text; *c; c++)
			w.u8((byte)*c);

		return w.data();
	}

	// The track with its atoms that the builder has no place for, after the header of the track
	static Bytes trackWith(const QuickTimeTestAtoms::TrackSpec &t, const Bytes &extra) {
		using namespace QuickTimeTestAtoms;
		Bytes body = join(tkhd(t), extra);
		if (t.hasEdits)
			body = join(body, atom("edts", elst(t.edits)));

		Bytes dref = atom("dref", Writer().u32(0).u32(1).u32(12).tag("alis").u32(1).data());
		Bytes minf = join(hdlr("dhlr", "alis", "Handler"), atom("dinf", dref), stbl(t));
		Bytes mdia = atom("mdia", join(mdhd(t), hdlr("mhlr", t.mediaType, "Media"), atom("minf", minf)));
		return atom("trak", join(body, mdia));
	}

	static Bytes chapterMovie(const MovieSpec &spec) {
		using namespace QuickTimeTestAtoms;

		const char *names[3] = {"Intro", "Middle", "End"};
		QuickTimeModernTextTest::DescSpec desc;
		const QuickTime::SampleDescription description = desc.make();

		// The text track: one sample for each chapter, 600 units each
		TrackSpec text;
		text.id = 1;
		text.mediaType = "text";
		text.width = 160;
		text.height = 48;
		text.mediaTimeScale = 600;
		text.descriptions.push_back(Writer().u32(16 + description.data.size()).tag("text").zeros(6).u16(1).bytes(description.data).data());
		text.chunks.push_back(ChunkSpec(1, 1, 1));

		Bytes mdat;
		for (uint i = 0; i < 3; i++) {
			const Bytes sample = textOfName(names[i]);
			text.times.push_back(RunSpec(1, 600));
			text.sizes.push_back(sample.size());
			text.offsets.push_back(8 + mdat.size());
			mdat = join(mdat, sample);
		}

		text.duration = 1800;
		text.mediaDuration = 1800;

		Bytes body = QuickTimeModernMovieTest::Rig::header(1800, 0x10000, 0x100);
		if (spec.chapterMode)
			body = join(body, atom("udta", atom("chmd", Writer().u8(1).data())));

		body = join(body, trackWith(text, Bytes()));

		// A track that says which track has its chapters
		Bytes reference;
		if (spec.referToChapters)
			reference = atom("tref", atom("chap", Writer().u32(1).data()));

		body = join(body, trackWith(QuickTimeModernMovieTest::fakeTrack(2, 1800, 1, 32, 16), reference));

		if (spec.bonusTrack) {
			// It starts after an empty edit of 900 units and names a chapter in its user data: the length, the language and the text
			TrackSpec bonus = QuickTimeModernMovieTest::fakeTrack(3, 1800, 2, 32, 16);
			bonus.hasEdits = true;
			bonus.edits.push_back(EditSpec(900, (uint32)-1, 0x10000));
			bonus.edits.push_back(EditSpec(900, 0, 0x10000));
			const Bytes bonusText = Writer().u16(5).u16(0).u8('B').u8('o').u8('n').u8('u').u8('s').data();
			body = join(body, trackWith(bonus, atom("udta", atom("\251chp", bonusText))));
		}

		return join(atom("mdat", mdat), atom("moov", body));
	}

	static QuickTimeModern::ModernMovie *open(World &world, const MovieSpec &spec = MovieSpec()) {
		QuickTimeModern::ModernMovie *movie = world.openFile(chapterMovie(spec));
		if (movie) {
			movie->setActive(true);
			movie->taskMovie(0);
		}

		return movie;
	}

	static Common::String nameOf(QuickTimeModern::StandardController &controller, int index) {
		byte name[256];
		if (controller.chapterName(index, name))
			return "(none)";

		return Common::String((const char *)(name + 1), name[0]);
	}

	static Bytes pascal(const char *text) {
		Bytes bytes;
		bytes.push_back((byte)strlen(text));
		for (const char *c = text; *c; c++)
			bytes.push_back((byte)*c);

		return bytes;
	}

	static bool key(QuickTimeModern::StandardController &controller, int key, uint16 modifiers = 0) {
		QuickTimeModern::ControllerEvent event;
		event.key = key;
		event.modifiers = modifiers;
		return controller.doAction(QuickTimeModern::kActionKey, &event) != 0;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_chapters_are_the_samples_of_the_text_track_that_a_track_refers_to() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			World world(releases[r]);
			QuickTimeModern::ModernMovie *movie = open(world);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeModern::StandardController &controller = *movie->wiredController();
			TS_ASSERT_EQUALS(controller.chapterCount(), 3);
			TS_ASSERT_EQUALS(controller.chapterStartTime(1).value, 0);
			TS_ASSERT_EQUALS(controller.chapterStartTime(2).value, 600);
			TS_ASSERT_EQUALS(controller.chapterStartTime(3).value, 1200);
			TS_ASSERT_EQUALS(controller.chapterStartTime(3).scale, 600);
			TS_ASSERT_EQUALS(nameOf(controller, 1), "Intro");
			TS_ASSERT_EQUALS(nameOf(controller, 2), "Middle");
			TS_ASSERT_EQUALS(nameOf(controller, 3), "End");
			TS_ASSERT_EQUALS(nameOf(controller, 4), "(none)");
			TS_ASSERT_EQUALS(nameOf(controller, 0), "(none)");
		}
	}

	void test_a_movie_that_no_track_refers_to_for_its_chapters_has_none() {
		MovieSpec spec;
		spec.referToChapters = false;

		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = open(world, spec);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		TS_ASSERT_EQUALS(movie->wiredController()->chapterCount(), 0);
		TS_ASSERT_EQUALS(movie->wiredController()->currentChapter(), 0);
	}

	void test_the_chapter_that_the_movie_is_in_is_the_last_one_that_started() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			World world(releases[r]);
			QuickTimeModern::ModernMovie *movie = open(world);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setCurrentTime(0);
			TS_ASSERT_EQUALS(movie->wiredController()->currentChapter(), 1);
			movie->setCurrentTime(599);
			TS_ASSERT_EQUALS(movie->wiredController()->currentChapter(), 1);
			movie->setCurrentTime(600);
			TS_ASSERT_EQUALS(movie->wiredController()->currentChapter(), 2);
			movie->setCurrentTime(1500);
			TS_ASSERT_EQUALS(movie->wiredController()->currentChapter(), 3);
		}
	}

	void test_a_name_is_found_as_the_release_compares_names() {
		World old(QuickTime::kVersion3_0);
		World middle(QuickTime::kVersion4_12);
		World last(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *first = open(old);
		QuickTimeModern::ModernMovie *second = open(middle);
		QuickTimeModern::ModernMovie *third = open(last);
		TS_ASSERT(first != nullptr && second != nullptr && third != nullptr);
		if (!first || !second || !third)
			return;

		const Bytes lower = pascal("middle");
		const Bytes exact = pascal("Middle");
		const Bytes shorter = pascal("Middl");
		const Bytes longer = pascal("Middle ");

		// 3.0 and 4.1.2 do not look at the case, 5.02 does
		TS_ASSERT_EQUALS(first->wiredController()->findChapter(lower.data()), 2);
		TS_ASSERT_EQUALS(second->wiredController()->findChapter(lower.data()), 2);
		TS_ASSERT_EQUALS(third->wiredController()->findChapter(lower.data()), 0);
		TS_ASSERT_EQUALS(third->wiredController()->findChapter(exact.data()), 2);

		// A name that is shorter or longer is another name
		QuickTimeModern::ModernMovie *movies[3] = {first, second, third};
		for (uint i = 0; i < 3; i++) {
			TS_ASSERT_EQUALS(movies[i]->wiredController()->findChapter(shorter.data()), 0);
			TS_ASSERT_EQUALS(movies[i]->wiredController()->findChapter(longer.data()), 0);
		}
	}

	void test_the_controller_gives_the_time_and_the_name_of_a_chapter_from_4_1_2_on() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			World world(releases[r]);
			QuickTimeModern::ModernMovie *movie = open(world);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeModern::StandardController &controller = *movie->wiredController();
			const Bytes end = pascal("End");
			QuickTimeModern::ControllerChapterTime request;
			request.chapterName = end.data();
			const QuickTime::ComponentResult handled = controller.doAction(QuickTimeModern::kActionGetChapterTime, &request);

			QuickTimeModern::ControllerChapter chapter;
			chapter.number = 2;
			controller.doAction(QuickTimeModern::kActionGetIndChapter, &chapter);

			if (releases[r] == QuickTime::kVersion3_0) {
				// the release leaves the two calls to the host
				TS_ASSERT_EQUALS(handled, 0);
				TS_ASSERT_EQUALS(request.start.scale, 0);
				TS_ASSERT_EQUALS(chapter.start, 0);
				continue;
			}

			TS_ASSERT(handled != 0);
			TS_ASSERT_EQUALS(request.start.value, 1200);
			TS_ASSERT_EQUALS(request.start.scale, 600);
			TS_ASSERT_EQUALS(chapter.start, 600);
			TS_ASSERT_EQUALS(chapter.name[0], 6);
			TS_ASSERT_EQUALS(Common::String((const char *)(chapter.name + 1), chapter.name[0]), "Middle");

			// a chapter that is not there: the time of -1, no scale and an empty name
			const Bytes nothing = pascal("Finale");
			request.chapterName = nothing.data();
			TS_ASSERT(controller.doAction(QuickTimeModern::kActionGetChapterTime, &request) != 0);
			TS_ASSERT_EQUALS(request.start.value, -1);
			TS_ASSERT_EQUALS(request.start.scale, 0);

			chapter.number = 9;
			controller.doAction(QuickTimeModern::kActionGetIndChapter, &chapter);
			TS_ASSERT_EQUALS(chapter.start, -1);
			TS_ASSERT_EQUALS(chapter.name[0], 0);
		}
	}

	void test_the_action_that_goes_to_a_chapter_finds_it_by_name_in_every_release() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			World world(releases[r]);
			QuickTimeModern::ModernMovie *movie = open(world);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			Actions go;
			Atom action = go.action(1028);
			go.parameter(action, pascal("End"));
			TS_ASSERT_EQUALS(QuickTimeModernWiredWorld::run(*movie, 0, 1028, go, action), kOk);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);

			// a name that no chapter has leaves the movie where it is
			Actions nowhere;
			action = nowhere.action(1028);
			nowhere.parameter(action, pascal("Finale"));
			TS_ASSERT_EQUALS(QuickTimeModernWiredWorld::run(*movie, 0, 1028, nowhere, action), kOk);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);
		}
	}

	void test_the_action_that_selects_between_two_chapters_sets_the_selection() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			World world(releases[r]);
			QuickTimeModern::ModernMovie *movie = open(world);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			Actions select;
			Atom action = select.action(1034);
			select.parameter(action, pascal("Middle"));
			select.parameter(action, pascal("End"));
			TS_ASSERT_EQUALS(QuickTimeModernWiredWorld::run(*movie, 0, 1034, select, action), kOk);

			QuickTimeModern::ControllerTime begin;
			QuickTimeModern::ControllerTime duration;
			movie->wiredController()->doAction(QuickTimeModern::kActionGetSelectionBegin, &begin);
			movie->wiredController()->doAction(QuickTimeModern::kActionGetSelectionDuration, &duration);
			TS_ASSERT_EQUALS(begin.value, 600);
			TS_ASSERT_EQUALS(duration.value, 600);
		}
	}

	void test_a_track_with_a_chapter_name_in_its_user_data_is_a_chapter_from_4_1_2_on() {
		MovieSpec spec;
		spec.bonusTrack = true;

		World old(QuickTime::kVersion3_0);
		QuickTimeModern::ModernMovie *first = open(old, spec);
		TS_ASSERT(first != nullptr);
		if (!first)
			return;

		TS_ASSERT_EQUALS(first->wiredController()->chapterCount(), 3);

		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = open(world, spec);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		// The chapter of the track comes in between the samples that are before and after it in time
		QuickTimeModern::StandardController &controller = *movie->wiredController();
		TS_ASSERT_EQUALS(controller.chapterCount(), 4);
		TS_ASSERT_EQUALS(nameOf(controller, 1), "Intro");
		TS_ASSERT_EQUALS(nameOf(controller, 2), "Middle");
		TS_ASSERT_EQUALS(nameOf(controller, 3), "Bonus");
		TS_ASSERT_EQUALS(nameOf(controller, 4), "End");
		TS_ASSERT_EQUALS(controller.chapterStartTime(3).value, 900);
	}

	void test_the_key_that_skips_goes_to_the_next_chapter_when_the_movie_says_so() {
		MovieSpec spec;
		spec.chapterMode = true;

		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = open(world, spec);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeModern::StandardController &controller = *movie->wiredController();
		controller.doAction(QuickTimeModern::kActionSetKeysEnabled, (intptr)1);

		movie->setCurrentTime(100);
		TS_ASSERT(key(controller, QuickTimeModern::kKeyRight, QuickTimeModern::kModifierOption));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 600);
		TS_ASSERT(key(controller, QuickTimeModern::kKeyRight, QuickTimeModern::kModifierOption));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);

		// in the last chapter it is the end of the movie
		TS_ASSERT(key(controller, QuickTimeModern::kKeyRight, QuickTimeModern::kModifierOption));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1800);

		// back: the start of the chapter that the movie is in, and the one before it when the movie is at the start
		movie->setCurrentTime(1500);
		TS_ASSERT(key(controller, QuickTimeModern::kKeyLeft, QuickTimeModern::kModifierOption));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);
		TS_ASSERT(key(controller, QuickTimeModern::kKeyLeft, QuickTimeModern::kModifierOption));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 600);
		TS_ASSERT(key(controller, QuickTimeModern::kKeyLeft, QuickTimeModern::kModifierOption));
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
	}

	void test_the_key_that_skips_goes_to_the_ends_of_the_movie_without_the_mode_of_the_chapters() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			World world(releases[r]);
			QuickTimeModern::ModernMovie *movie = open(world);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeModern::StandardController &controller = *movie->wiredController();
			controller.doAction(QuickTimeModern::kActionSetKeysEnabled, (intptr)1);

			movie->setCurrentTime(100);
			TS_ASSERT(key(controller, QuickTimeModern::kKeyRight, QuickTimeModern::kModifierOption));
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 1800);
			TS_ASSERT(key(controller, QuickTimeModern::kKeyLeft, QuickTimeModern::kModifierOption));
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
		}
	}

	void test_the_time_slider_stands_for_the_chapter_that_the_movie_is_in_when_the_movie_says_so() {
		MovieSpec spec;
		spec.chapterMode = true;

		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = open(world, spec);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeModern::StandardController &controller = *movie->wiredController();
		QuickTime::TimeValue start = -1;
		QuickTime::TimeValue duration = -1;

		movie->setCurrentTime(700);
		controller.sliderRange(start, duration);
		TS_ASSERT_EQUALS(start, 600);
		TS_ASSERT_EQUALS(duration, 600);

		// the last chapter lasts until the end of the movie
		movie->setCurrentTime(1300);
		controller.sliderRange(start, duration);
		TS_ASSERT_EQUALS(start, 1200);
		TS_ASSERT_EQUALS(duration, 600);

		// a movie that does not say so has the slider for the whole movie
		World plain(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *other = open(plain);
		TS_ASSERT(other != nullptr);
		if (!other)
			return;

		other->setCurrentTime(700);
		other->wiredController()->sliderRange(start, duration);
		TS_ASSERT_EQUALS(start, 0);
		TS_ASSERT_EQUALS(duration, 1800);
	}
};
