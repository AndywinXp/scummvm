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

#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/modern/wired.h"

// What the engine of wired actions and the movie share: the engine that a movie makes on request, the
// registry of the handlers and the providers of the codes, and the defaults of the structures.

class QuickTimeModernWiredInterfaceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModern::WiredEngine WiredEngine;
	typedef QuickTimeModernMovieTest::Rig Rig;

	// A handler and a provider that count how many of them are alive
	class CountedHandler : public QuickTimeModern::WiredActionHandler {
	public:
		explicit CountedHandler(int *alive) : _alive(alive) { ++*_alive; }
		~CountedHandler() override { --*_alive; }

		QuickTime::ComponentResult execute(QuickTimeModern::WiredContext &context, int32 command, const QuickTimeModern::WiredActionList &actions, QuickTimeModern::WiredAtom action) override {
			return command;
		}

	private:
		int *_alive;
	};

	class CountedProvider : public QuickTimeModern::WiredOperandProvider {
	public:
		explicit CountedProvider(int *alive) : _alive(alive) { ++*_alive; }
		~CountedProvider() override { --*_alive; }

		QuickTime::ComponentResult evaluate(QuickTimeModern::WiredContext &context, int32 operand, const QuickTimeModern::WiredActionList &actions, QuickTimeModern::WiredAtom valueAtom, QuickTimeModern::WiredValue &value) override {
			return operand;
		}

	private:
		int *_alive;
	};

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_movie_has_no_engine_of_wired_actions_until_the_host_asks_for_one() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		TS_ASSERT(movie != nullptr);
		TS_ASSERT(movie->wired() == nullptr);

		movie->enableWiredActions(true);
		WiredEngine *engine = movie->wired();
		TS_ASSERT(engine != nullptr);
		TS_ASSERT(engine != nullptr && &engine->movie() == movie);
		TS_ASSERT(engine != nullptr && engine->host() == nullptr);

		// asking again keeps the engine
		movie->enableWiredActions(true);
		TS_ASSERT(movie->wired() == engine);

		movie->enableWiredActions(false);
		TS_ASSERT(movie->wired() == nullptr);
		movie->enableWiredActions(false);
		TS_ASSERT(movie->wired() == nullptr);

		// and it can be made again
		movie->enableWiredActions(true);
		TS_ASSERT(movie->wired() != nullptr);
	}

	void test_the_engine_goes_with_its_movie() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		TS_ASSERT(movie != nullptr);
		movie->enableWiredActions(true);
		TS_ASSERT(movie->wired() != nullptr);

		// the runtime owns the movie and deletes it at the end of the test with the engine inside
	}

	void test_a_code_goes_to_the_last_handler_that_registered_it() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->enableWiredActions(true);
		WiredEngine &engine = *movie->wired();

		int alive = 0;
		CountedHandler *first = new CountedHandler(&alive);
		CountedHandler *second = new CountedHandler(&alive);
		engine.adoptActionHandler(first);
		engine.adoptActionHandler(second);
		TS_ASSERT_EQUALS(alive, 2);

		// no handler of the packages is written yet: a code that nobody took is answered by 0
		const int32 free = 60000;
		TS_ASSERT(engine.findActionHandler(free) == nullptr);

		engine.registerActions(free, free + 10, first);
		TS_ASSERT(engine.findActionHandler(free - 1) == nullptr);
		TS_ASSERT(engine.findActionHandler(free) == first);
		TS_ASSERT(engine.findActionHandler(free + 10) == first);
		TS_ASSERT(engine.findActionHandler(free + 11) == nullptr);

		engine.registerActions(free + 5, free + 20, second);
		TS_ASSERT(engine.findActionHandler(free + 4) == first);
		TS_ASSERT(engine.findActionHandler(free + 5) == second);
		TS_ASSERT(engine.findActionHandler(free + 10) == second);
		TS_ASSERT(engine.findActionHandler(free + 20) == second);
		TS_ASSERT(engine.findActionHandler(free + 21) == nullptr);
	}

	void test_the_operands_are_registered_apart_from_the_actions() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->enableWiredActions(true);
		WiredEngine &engine = *movie->wired();

		int alive = 0;
		CountedProvider *provider = new CountedProvider(&alive);
		engine.adoptOperandProvider(provider);

		const int32 free = 60000;
		engine.registerOperands(free, free, provider);
		TS_ASSERT(engine.findOperandProvider(free) == provider);
		TS_ASSERT(engine.findOperandProvider(free + 1) == nullptr);
		TS_ASSERT(engine.findActionHandler(free) == nullptr);
	}

	void test_what_the_engine_adopted_goes_with_it() {
		Rig rig;
		ModernMovie *movie = rig.openOne();

		int alive = 0;
		movie->enableWiredActions(true);
		movie->wired()->adoptActionHandler(new CountedHandler(&alive));
		movie->wired()->adoptActionHandler(new CountedHandler(&alive));
		movie->wired()->adoptOperandProvider(new CountedProvider(&alive));
		TS_ASSERT_EQUALS(alive, 3);

		movie->enableWiredActions(false);
		TS_ASSERT_EQUALS(alive, 0);
	}

	void test_the_structures_start_empty() {
		QuickTimeModern::WiredEvent event;
		TS_ASSERT_EQUALS(event.version, 0);
		TS_ASSERT_EQUALS(event.type, 0u);
		TS_ASSERT(event.where.x == 0 && event.where.y == 0);
		TS_ASSERT_EQUALS(event.flags, 0u);
		TS_ASSERT_EQUALS(event.payload, 0u);
		TS_ASSERT_EQUALS(event.param[0] | event.param[1] | event.param[2], 0u);

		QuickTimeModern::WiredNumberRules rules;
		TS_ASSERT_EQUALS(rules.flagsMask, 0);
		TS_ASSERT(!rules.hasCurrent && !rules.hasMinimum && !rules.hasMaximum && !rules.isSigned);

		QuickTimeModern::WiredTarget target;
		TS_ASSERT(target.track == nullptr);
		TS_ASSERT_EQUALS(target.objectId, 0);

		QuickTimeModern::WiredActionList list;
		TS_ASSERT(list.container == nullptr);
		TS_ASSERT_EQUALS(list.parent, 0u);

		QuickTimeModern::WiredValue value;
		TS_ASSERT_EQUALS(value.number, 0.0f);
		TS_ASSERT(!value.isText && value.text.empty());

		QuickTimeModern::WiredQueuedEvent queued;
		TS_ASSERT_EQUALS(queued.objectId, 0);
		TS_ASSERT_EQUALS(queued.event.type, 0u);
	}

	void test_the_event_types_are_the_four_character_codes_of_the_events() {
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventClick, (uint32)MKTAG('c', 'l', 'i', 'k'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventClickEnd, (uint32)MKTAG('c', 'e', 'n', 'd'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventClickEndTrigger, (uint32)MKTAG('t', 'r', 'i', 'g'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventEnter, (uint32)MKTAG('e', 'n', 't', 'r'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventExit, (uint32)MKTAG('e', 'x', 'i', 't'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventMove, (uint32)MKTAG('m', 'o', 'v', 'e'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventFrame, (uint32)MKTAG('f', 'r', 'a', 'm'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventIdle, (uint32)MKTAG('i', 'd', 'l', 'e'));
		TS_ASSERT_EQUALS((uint32)QuickTimeModern::kWiredEventKey, (uint32)MKTAG('k', 'e', 'y', ' '));
	}
};
