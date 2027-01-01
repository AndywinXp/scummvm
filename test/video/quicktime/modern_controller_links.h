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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_LINKS_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_LINKS_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_text_support.h"
#include "test/video/quicktime/modern_wired_support.h"
#include "test/video/quicktime/modern_wired_world.h"
#include "video/quicktime/modern/controller.h"

// The links of the controller: the text of a link goes to the host, a name after a '#' is a chapter of the movie, a press on the
// picture follows the 'href' of the movie or of the track under the pointer, and a movie that reached its end follows its 'next'
// link. Where the text parser of the original is not known the tests only use the forms that the text of a track holds:
// an address between angle brackets and a target after a T in angle brackets.

namespace QuickTimeModernControllerLinksTest {

typedef QuickTimeModernWiredWorld::World World;
typedef QuickTimeModernWiredWorld::Bytes Bytes;
typedef QuickTimeModern::StandardController StandardController;

static const QuickTime::Version kReleases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

class LinkHost : public QuickTimeModern::WiredHost {
public:
	void openUrl(const Common::String &url) override { urls.push_back(url); }
	void openMovieUrl(const Common::String &url) override { movieUrls.push_back(url); }

	Common::Array<Common::String> urls;
	Common::Array<Common::String> movieUrls;
};

struct Seen {
	int movieClicks;
	int nextUrls;
	int endNotices;
	int extended;
	bool takeMovieClick;
	bool hasClick;
	Common::Point click;
	Common::String extendedText;
	Common::String replaceNext;
	bool replace;

	Seen() : movieClicks(0), nextUrls(0), endNotices(0), extended(0), takeMovieClick(false), hasClick(false), replace(false) {}
};

static bool watch(StandardController &controller, int16 &action, void *parameter, void *refCon) {
	Seen *seen = static_cast<Seen *>(refCon);
	switch (action) {
	case QuickTimeModern::kActionMovieClick:
		seen->movieClicks++;
		return seen->takeMovieClick;
	case QuickTimeModern::kActionGetNextURL:
		seen->nextUrls++;
		if (seen->replace)
			*static_cast<Common::String *>(parameter) = seen->replaceNext;

		break;
	case QuickTimeModern::kActionEndOfMovie:
		seen->endNotices++;
		break;
	case QuickTimeModern::kActionLinkToURLExtended: {
		const QuickTimeModern::ControllerLinkExtended *link = static_cast<const QuickTimeModern::ControllerLinkExtended *>(parameter);
		seen->extended++;
		seen->extendedText = link->text;
		seen->hasClick = link->hasClick;
		seen->click = link->click;
		break;
	}
	default:
		break;
	}

	return false;
}

// A track with its user data after the header of the track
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

static Bytes textOf(const char *text) {
	Bytes bytes;
	for (const char *c = text; *c; c++)
		bytes.push_back((byte)*c);

	bytes.push_back(0);
	return bytes;
}

struct MovieSpec {
	const char *movieHref;      // The 'href' of the movie, or 0.
	const char *trackHref;      // The 'href' of a track of 32 by 16 pixels over the picture, or 0.
	const char *next;           // The 'next' of the movie, or 0.
	bool chapters;              // A text track with three chapters, and a track that refers to it.

	MovieSpec() : movieHref(nullptr), trackHref(nullptr), next(nullptr), chapters(false) {}
};

// A movie of 160 by 120 pixels that lasts 1200 units; the chapters are the samples of a text track of 600 units each
static Bytes linkMovie(const MovieSpec &spec) {
	using namespace QuickTimeTestAtoms;
	Bytes body = QuickTimeModernMovieTest::Rig::header(1800, 0x10000, 0x100);

	Bytes userData;
	if (spec.movieHref)
		userData = join(userData, atom("href", textOf(spec.movieHref)));

	if (spec.next)
		userData = join(userData, atom("next", textOf(spec.next)));

	if (!userData.empty())
		body = join(body, atom("udta", userData));

	Bytes mdat;
	if (spec.chapters) {
		static const char *const names[3] = {"Intro", "Middle", "End"};
		QuickTimeModernTextTest::DescSpec desc;
		const QuickTime::SampleDescription description = desc.make();

		TrackSpec text;
		text.id = 5;
		text.mediaType = "text";
		text.width = 160;
		text.height = 48;
		text.mediaTimeScale = 600;
		text.descriptions.push_back(Writer().u32(16 + description.data.size()).tag("text").zeros(6).u16(1).bytes(description.data).data());
		text.chunks.push_back(ChunkSpec(1, 1, 1));
		for (uint i = 0; i < 3; i++) {
			Writer sample;
			sample.u16(strlen(names[i]));
			for (const char *c = names[i]; *c; c++)
				sample.u8((byte)*c);

			text.times.push_back(RunSpec(1, 600));
			text.sizes.push_back(sample.data().size());
			text.offsets.push_back(8 + mdat.size());
			mdat = join(mdat, sample.data());
		}

		text.duration = 1800;
		text.mediaDuration = 1800;
		body = join(body, trackWith(text, Bytes()));
	}

	body = join(body, trackWith(QuickTimeModernMovieTest::fakeTrack(1, 1800, 0, 160, 120), spec.chapters ? atom("tref", atom("chap", Writer().u32(5).data())) : Bytes()));

	if (spec.trackHref)
		body = join(body, trackWith(QuickTimeModernMovieTest::fakeTrack(2, 1800, 1, 32, 16), atom("udta", atom("href", textOf(spec.trackHref)))));

	return join(atom("mdat", mdat.empty() ? Writer().zeros(16).data() : mdat), atom("moov", body));
}

static void press(QuickTimeModern::ModernMovie &movie, int x, int y) {
	Common::Event event;
	event.type = Common::EVENT_LBUTTONDOWN;
	event.mouse = Common::Point(x, y);
	movie.handleEvent(event);
	event.type = Common::EVENT_LBUTTONUP;
	movie.handleEvent(event);
}

} // End of namespace QuickTimeModernControllerLinksTest

class QuickTimeModernControllerLinksTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernControllerLinksTest::World World;
	typedef QuickTimeModernControllerLinksTest::LinkHost LinkHost;
	typedef QuickTimeModernControllerLinksTest::MovieSpec MovieSpec;
	typedef QuickTimeModernControllerLinksTest::Seen Seen;
	typedef QuickTimeModern::StandardController StandardController;

	static QuickTimeModern::ModernMovie *open(World &world, const MovieSpec &spec) {
		QuickTimeModern::ModernMovie *movie = world.openFile(QuickTimeModernControllerLinksTest::linkMovie(spec));
		if (movie) {
			// A press soon after the start of the clock would be a second press of a double click
			world.clock.advance(2000);
			movie->setActive(true);
			movie->taskMovie(0);
		}

		return movie;
	}

	static void follow(QuickTimeModern::ModernMovie &movie, const char *text) {
		Common::String link(text);
		movie.wiredController()->doAction(QuickTimeModern::kActionLinkToURL, &link);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_text_of_a_link_goes_to_the_host_and_a_target_that_is_the_player_opens_a_movie() {
		for (uint r = 0; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			QuickTimeModern::ModernMovie *movie = open(world, MovieSpec());
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			follow(*movie, "<http://a.example/x> T<_blank>");
			follow(*movie, "http://b.example/y");
			TS_ASSERT_EQUALS(host.urls.size(), 2u);
			TS_ASSERT_EQUALS(QuickTimeModernWiredTest::RecordingHost::at(host.urls, 0), Common::String("http://a.example/x"));
			TS_ASSERT_EQUALS(QuickTimeModernWiredTest::RecordingHost::at(host.urls, 1), Common::String("http://b.example/y"));

			// A text with an address that is not closed has no address
			follow(*movie, "<http://d.example");
			TS_ASSERT_EQUALS(host.urls.size(), 2u);

			// The target of the player is a movie that the host opens, from 4.1.2 on
			follow(*movie, "<http://c.example/m.mov> T<QuickTimePlayer>");
			TS_ASSERT_EQUALS(host.urls.size(), r == 0 ? 3u : 2u);
			TS_ASSERT_EQUALS(host.movieUrls.size(), r == 0 ? 0u : 1u);
			if (r > 0)
				TS_ASSERT_EQUALS(QuickTimeModernWiredTest::RecordingHost::at(host.movieUrls, 0), Common::String("http://c.example/m.mov"));
		}
	}

	void test_a_name_after_a_hash_is_a_chapter_from_4_1_2_on_and_the_movie_starts_again_at_it() {
		for (uint r = 0; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			MovieSpec spec;
			spec.chapters = true;
			QuickTimeModern::ModernMovie *movie = open(world, spec);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			follow(*movie, "#Middle");
			if (r == 0) {
				// The first release has no chapters: the text is an address
				TS_ASSERT_EQUALS(QuickTimeModernWiredTest::RecordingHost::at(host.urls, 0), Common::String("#Middle"));
				TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
				continue;
			}

			TS_ASSERT_EQUALS(host.urls.size(), 0u);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 600);
			TS_ASSERT_EQUALS(movie->rate(), 0);

			// A chapter that the movie has not goes nowhere and opens nothing
			follow(*movie, "#Nowhere");
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 600);
			TS_ASSERT_EQUALS(host.urls.size(), 0u);

			// The target of the player takes the address before the name of a chapter does
			follow(*movie, "<#End> T<quicktimeplayer>");
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 600);
			TS_ASSERT_EQUALS(host.movieUrls.size(), r == 1 ? 1u : 0u);
		}
	}

	void test_the_address_of_the_wired_action_goes_through_the_controller() {
		for (uint r = 1; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			MovieSpec spec;
			spec.chapters = true;
			QuickTimeModern::ModernMovie *movie = open(world, spec);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeModernWiredTest::Actions actions;
			const QuickTimeModernWiredTest::Atom action = actions.action(6146);
			actions.parameter(action, QuickTimeModernWiredTest::cstring("#End"));
			QuickTimeModernWiredWorld::run(*movie, 0, 6146, actions, action);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);
			TS_ASSERT_EQUALS(host.urls.size(), 0u);

			QuickTimeModernWiredTest::Actions address;
			const QuickTimeModernWiredTest::Atom other = address.action(6146);
			address.parameter(other, QuickTimeModernWiredTest::cstring("http://w.example/"));
			QuickTimeModernWiredWorld::run(*movie, 0, 6146, address, other);
			TS_ASSERT_EQUALS(host.urls.size(), 1u);
		}
	}

	void test_a_press_on_the_picture_follows_the_link_of_the_movie_from_4_1_2_on() {
		for (uint r = 0; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			MovieSpec spec;
			spec.movieHref = "<http://m.example/page> T<_self>";
			QuickTimeModern::ModernMovie *movie = open(world, spec);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			Seen seen;
			movie->wiredController()->setActionFilter(QuickTimeModernControllerLinksTest::watch, &seen);
			movie->wiredController()->doAction(QuickTimeModern::kActionPlay, (intptr)0x10000);

			QuickTimeModernControllerLinksTest::press(*movie, 50, 40);
			TS_ASSERT_EQUALS(seen.movieClicks, 1);
			if (r == 0) {
				// The first release has no links in the user data: the press stops the movie
				TS_ASSERT_EQUALS(host.urls.size(), 0u);
				TS_ASSERT_EQUALS(movie->rate(), 0);
				continue;
			}

			TS_ASSERT_EQUALS(QuickTimeModernWiredTest::RecordingHost::at(host.urls, 0), Common::String("http://m.example/page"));
			TS_ASSERT_EQUALS(seen.extended, 1);
			TS_ASSERT_EQUALS(seen.extendedText, Common::String("<http://m.example/page> T<_self>"));
			TS_ASSERT(seen.hasClick);
			TS_ASSERT_EQUALS(seen.click, Common::Point(50, 40));
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);

			// A filter that takes the press keeps the link from being followed
			seen.takeMovieClick = true;
			QuickTimeModernControllerLinksTest::press(*movie, 50, 40);
			TS_ASSERT_EQUALS(seen.movieClicks, 2);
			TS_ASSERT_EQUALS(host.urls.size(), 1u);

			// Beyond the picture there is no press on the movie
			seen.takeMovieClick = false;
			QuickTimeModernControllerLinksTest::press(*movie, 300, 40);
			TS_ASSERT_EQUALS(seen.movieClicks, 2);
			TS_ASSERT_EQUALS(host.urls.size(), 1u);
		}
	}

	void test_the_link_of_a_track_is_followed_only_where_the_track_is() {
		for (uint r = 1; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			MovieSpec spec;
			spec.trackHref = "<http://t.example/>";
			QuickTimeModern::ModernMovie *movie = open(world, spec);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			Seen seen;
			movie->wiredController()->setActionFilter(QuickTimeModernControllerLinksTest::watch, &seen);

			QuickTimeModernControllerLinksTest::press(*movie, 10, 5);
			TS_ASSERT_EQUALS(host.urls.size(), 1u);
			TS_ASSERT_EQUALS(seen.click, Common::Point(10, 5));

			// Elsewhere the press is a press on the movie that starts the one that stands after a second press
			QuickTimeModernControllerLinksTest::press(*movie, 100, 100);
			TS_ASSERT_EQUALS(host.urls.size(), 1u);
			TS_ASSERT_EQUALS(seen.movieClicks, 2);
		}
	}

	void test_a_movie_at_its_end_follows_its_next_link_once_and_the_filter_may_change_it() {
		for (uint r = 0; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			MovieSpec spec;
			spec.next = "<http://n.example/next.mov> T<quicktimeplayer>";
			QuickTimeModern::ModernMovie *movie = open(world, spec);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			Seen seen;
			StandardController &controller = *movie->wiredController();
			controller.setActionFilter(QuickTimeModernControllerLinksTest::watch, &seen);

			// In the middle of the movie nothing is followed
			controller.idle();
			TS_ASSERT_EQUALS(seen.nextUrls, 0);

			QuickTimeModern::ControllerTime end(1800, movie->timeScale());
			controller.doAction(QuickTimeModern::kActionGoToTime, &end);
			controller.idle();
			controller.idle();
			if (r == 0) {
				TS_ASSERT_EQUALS(seen.nextUrls, 0);
				TS_ASSERT_EQUALS(host.movieUrls.size(), 0u);
				continue;
			}

			TS_ASSERT_EQUALS(seen.nextUrls, 1);
			TS_ASSERT_EQUALS(host.movieUrls.size(), 1u);
			TS_ASSERT_EQUALS(QuickTimeModernWiredTest::RecordingHost::at(host.movieUrls, 0), Common::String("http://n.example/next.mov"));
			TS_ASSERT_EQUALS(seen.endNotices, r == 2 ? 1 : 0);
		}
	}

	void test_the_filter_that_clears_the_next_link_keeps_it_from_being_followed_and_another_text_takes_its_place() {
		for (uint r = 1; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			MovieSpec spec;
			spec.next = "<http://n.example/next.mov>";
			QuickTimeModern::ModernMovie *movie = open(world, spec);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			Seen seen;
			seen.replace = true;
			StandardController &controller = *movie->wiredController();
			controller.setActionFilter(QuickTimeModernControllerLinksTest::watch, &seen);
			QuickTimeModern::ControllerTime end(1800, movie->timeScale());
			controller.doAction(QuickTimeModern::kActionGoToTime, &end);
			controller.idle();
			TS_ASSERT_EQUALS(seen.nextUrls, 1);
			TS_ASSERT_EQUALS(host.urls.size(), 0u);

			// The link was spent: the movie does not ask again
			seen.replaceNext = "<http://r.example/>";
			controller.idle();
			TS_ASSERT_EQUALS(seen.nextUrls, 1);
		}

		LinkHost host;
		World world(QuickTime::kVersion4_12);
		world.runtime->setWiredHost(&host);
		MovieSpec spec;
		spec.next = "<http://n.example/next.mov>";
		QuickTimeModern::ModernMovie *movie = open(world, spec);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		Seen seen;
		seen.replace = true;
		seen.replaceNext = "<http://r.example/>";
		StandardController &controller = *movie->wiredController();
		controller.setActionFilter(QuickTimeModernControllerLinksTest::watch, &seen);
		QuickTimeModern::ControllerTime end(1800, movie->timeScale());
		controller.doAction(QuickTimeModern::kActionGoToTime, &end);
		controller.idle();
		TS_ASSERT_EQUALS(QuickTimeModernWiredTest::RecordingHost::at(host.urls, 0), Common::String("http://r.example/"));
	}

	void test_playing_a_movie_again_from_its_end_follows_the_next_link_first() {
		for (uint r = 1; r < 3; r++) {
			LinkHost host;
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			world.runtime->setWiredHost(&host);
			MovieSpec spec;
			spec.next = "<http://p.example/>";
			QuickTimeModern::ModernMovie *movie = open(world, spec);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			StandardController &controller = *movie->wiredController();
			QuickTimeModern::ControllerTime end(1800, movie->timeScale());
			controller.doAction(QuickTimeModern::kActionGoToTime, &end);

			// The link of a movie that stands at its end is followed when it starts again, and then the movie is at the beginning
			controller.doAction(QuickTimeModern::kActionPlay, (intptr)0x10000);
			TS_ASSERT_EQUALS(host.urls.size(), 1u);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
		}
	}

	void test_a_movie_without_a_next_link_tells_the_filter_of_its_end_in_5_02_only() {
		for (uint r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerLinksTest::kReleases[r]);
			QuickTimeModern::ModernMovie *movie = open(world, MovieSpec());
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			Seen seen;
			StandardController &controller = *movie->wiredController();
			controller.setActionFilter(QuickTimeModernControllerLinksTest::watch, &seen);
			QuickTimeModern::ControllerTime end(1800, movie->timeScale());
			controller.doAction(QuickTimeModern::kActionGoToTime, &end);
			controller.idle();
			controller.idle();
			TS_ASSERT_EQUALS(seen.endNotices, r == 2 ? 1 : 0);
			TS_ASSERT_EQUALS(seen.nextUrls, 0);
		}
	}
};

#endif
