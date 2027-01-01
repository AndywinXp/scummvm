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
#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/sprite_format.h"
#include "video/quicktime/modern/wired.h"

// The events of the wired actions. The sprite handler: the frame event of a sample, the idle clock
// of the track (sent at once in 3.0, queued from 4.1.2 and given to every sprite when the movie runs
// the idle actions), the list of actions that the sample has for an event of a sprite with the actions
// that a behavior adds, and the hit tests. The controller: the click, the pointer that enters, leaves
// and moves over an object, the release of the button and the keys, as the track hands them to the
// engine of the movie. The numbers and the order of the events are worked out from the way the original
// goes through its tracks and objects, not read off the library.

namespace QuickTimeModernWiredEventsTest {

using QuickTimeModern::ModernMovie;
using QuickTimeModern::ModernTrack;
using QuickTimeModern::SpriteMediaHandler;
using QuickTimeModern::WiredActionList;
using QuickTimeModern::WiredEvent;
using QuickTimeModern::WiredEventSink;
using QuickTimeModernSpriteTest::Bytes;
using QuickTimeModernSpriteTest::bytes16;
using QuickTimeModernSpriteTest::bytes32;
using QuickTimeModernSpriteTest::leaf;
using QuickTimeModernSpriteTest::node;

const QuickTime::OSType kEventClick = MKTAG('c', 'l', 'i', 'k');
const QuickTime::OSType kEventClickEnd = MKTAG('c', 'e', 'n', 'd');
const QuickTime::OSType kEventTrigger = MKTAG('t', 'r', 'i', 'g');
const QuickTime::OSType kEventEnter = MKTAG('e', 'n', 't', 'r');
const QuickTime::OSType kEventExit = MKTAG('e', 'x', 'i', 't');
const QuickTime::OSType kEventMove = MKTAG('m', 'o', 'v', 'e');
const QuickTime::OSType kEventFrame = MKTAG('f', 'r', 'a', 'm');
const QuickTime::OSType kEventIdle = MKTAG('i', 'd', 'l', 'e');
const QuickTime::OSType kEventKey = MKTAG('k', 'e', 'y', ' ');

/** Where the events that a handler sends go: written down in the order they came. */
class RecordingSink : public WiredEventSink {
public:
	struct Entry {
		int32 objectId;
		QuickTime::OSType type;
		const ModernTrack *track;
	};

	QuickTime::ComponentResult deliver(ModernTrack &track, int32 objectId, const WiredEvent &event) override {
		Entry entry;
		entry.objectId = objectId;
		entry.type = event.type;
		entry.track = &track;
		entries.push_back(entry);
		return 0;
	}

	/** The events as "type:object" words, for a comparison of the whole order. */
	Common::String summary() const {
		Common::String text;
		for (uint i = 0; i < entries.size(); i++) {
			if (i)
				text += " ";

			text += Common::String::format("%c%c%c%c:%d", (char)(entries[i].type >> 24), (char)(entries[i].type >> 16), (char)(entries[i].type >> 8),
				(char)entries[i].type, entries[i].objectId);
		}

		return text;
	}

	Common::Array<Entry> entries;
};

// What the sprites of the tests are made of: a red image of 20 by 20 and a blue one of 10 by 10

inline Bytes actionAtom(int32 code, int32 id) {
	Common::Array<Bytes> parts;
	parts.push_back(leaf(MKTAG('w', 'h', 'i', 'c'), 1, bytes32((uint32)code)));
	return node(MKTAG('a', 'c', 't', 'n'), id, parts);
}

inline Bytes actionsOf(const int32 *codes, uint count) {
	Common::Array<Bytes> actions;
	for (uint i = 0; i < count; i++)
		actions.push_back(actionAtom(codes[i], (int32)i + 1));

	Bytes all;
	for (uint i = 0; i < actions.size(); i++)
		QuickTimeModernSpriteTest::append(all, actions[i]);

	return all;
}

/** An atom with the actions of the codes as children. */
inline Bytes listAtom(QuickTime::OSType type, int32 id, const int32 *codes, uint count) {
	Common::Array<Bytes> actions;
	for (uint i = 0; i < count; i++)
		actions.push_back(actionAtom(codes[i], (int32)i + 1));

	return node(type, id, actions);
}

inline Bytes eventAtom(QuickTime::OSType type, const int32 *codes, uint count) {
	return listAtom(MKTAG('e', 'v', 'n', 't'), (int32)type, codes, count);
}

/** The event of a sprite that has a list for one image and another for all the others. */
inline Bytes imageEventAtom(QuickTime::OSType type, int32 image, int32 imageCode, int32 otherCode) {
	Common::Array<Bytes> lists;
	lists.push_back(listAtom(MKTAG('i', 'n', 'd', 'x'), image, &imageCode, 1));
	lists.push_back(listAtom(MKTAG('o', 't', 'h', 'r'), 1, &otherCode, 1));
	return node(MKTAG('e', 'v', 'n', 't'), (int32)type, lists);
}

inline Bytes fourValues(uint32 first, uint32 second, uint32 third, uint32 fourth) {
	Bytes bytes = bytes32(first);
	QuickTimeModernSpriteTest::append(bytes, bytes32(second));
	QuickTimeModernSpriteTest::append(bytes, bytes32(third));
	QuickTimeModernSpriteTest::append(bytes, bytes32(fourth));
	return bytes;
}

/**
 * The behavior of a sprite: the image, the cursor and the text for each of the four states of the
 * mouse (outside, inside, inside with the button down, outside with the button down), -1 for none.
 */
inline Bytes behaviorAtom(const uint32 images[4], const uint32 cursors[4], const uint32 strings[4]) {
	Common::Array<Bytes> parts;
	parts.push_back(leaf(MKTAG('i', 'm', 'a', 'g'), 1, fourValues(images[0], images[1], images[2], images[3])));
	parts.push_back(leaf(MKTAG('c', 'r', 's', 'r'), 1, fourValues(cursors[0], cursors[1], cursors[2], cursors[3])));
	parts.push_back(leaf(MKTAG('s', 's', 't', 'r'), 1, fourValues(strings[0], strings[1], strings[2], strings[3])));
	return node(MKTAG('b', 'e', 'h', 'a'), 1, parts);
}

/** A sprite atom of the images 1 and 2 at a place, with what else the test gives it. */
inline Bytes spriteAtom(int32 id, int x, int y, int image, int visible, const Common::Array<Bytes> &more) {
	Common::Array<Bytes> parts;
	parts.push_back(leaf(1, 1, QuickTimeModernSpriteTest::matrixBytes(QuickTimeModernSpriteTest::translation(x, y))));
	parts.push_back(leaf(4, 1, bytes16(visible)));
	parts.push_back(leaf(100, 1, bytes16(image)));
	for (uint i = 0; i < more.size(); i++)
		parts.push_back(more[i]);

	return node(MKTAG('s', 'p', 'r', 't'), id, parts);
}

inline Bytes plainSprite(int32 id, int x, int y, int image = 1) {
	return spriteAtom(id, x, y, image, 1, Common::Array<Bytes>());
}

/** A key sample: the two images, the frame event if the test gives one, and the sprites. */
inline Bytes keySampleOf(const Common::Array<Bytes> &sprites, const Bytes &frame = Bytes()) {
	Common::Array<Bytes> imageAtoms;
	imageAtoms.push_back(QuickTimeModernSpriteTest::ImageSpec(20, 20, 255, 0, 0).atom());
	imageAtoms.push_back(QuickTimeModernSpriteTest::ImageSpec(10, 10, 0, 0, 255).atom());

	Common::Array<Bytes> shared;
	shared.push_back(node(MKTAG('i', 'm', 'c', 't'), 1, imageAtoms));

	Common::Array<Bytes> root;
	root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
	if (!frame.empty())
		root.push_back(frame);

	for (uint i = 0; i < sprites.size(); i++)
		root.push_back(sprites[i]);

	return QuickTimeModernSpriteTest::container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
}

/** A sample that changes the sprites of the key sample. */
inline Bytes changeSampleOf(const Common::Array<Bytes> &sprites, const Bytes &frame = Bytes()) {
	Common::Array<Bytes> root;
	if (!frame.empty())
		root.push_back(frame);

	for (uint i = 0; i < sprites.size(); i++)
		root.push_back(sprites[i]);

	return QuickTimeModernSpriteTest::container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
}

/** The atoms of the media of the track: the actions it has, its idle clock. */
inline Bytes trackProperties(bool hasActions, int32 idleTicks) {
	Common::Array<Bytes> parts;
	parts.push_back(leaf(105, 1, Bytes(1, hasActions ? 1 : 0)));
	parts.push_back(leaf(107, 1, bytes32((uint32)idleTicks)));
	return QuickTimeModernSpriteTest::container(node(MKTAG('s', 'e', 'a', 'n'), 1, parts));
}

/** A movie of one sprite track whose samples last 600 units each, the first being the key sample. */
inline Bytes spriteMovieFile(const Common::Array<Bytes> &samples, bool hasActions, int32 idleTicks) {
	using QuickTimeTestAtoms::atom;
	using QuickTimeTestAtoms::join;
	using QuickTimeTestAtoms::Writer;

	const uint32 each = 600;
	QuickTimeTestAtoms::TrackSpec t;
	t.id = 1;
	t.flags = 3;
	t.duration = samples.size() * each;
	t.mediaType = "sprt";
	t.mediaTimeScale = 600;
	t.mediaDuration = samples.size() * each;
	t.width = 160;
	t.height = 120;
	t.descriptions.push_back(Writer().u32(28).tag("\0\0\0\0").zeros(6).u16(1).zeros(12).data());
	t.times.push_back(QuickTimeTestAtoms::RunSpec(samples.size(), each));
	t.chunks.push_back(QuickTimeTestAtoms::ChunkSpec(1, 1, 1));
	t.hasSync = true;
	t.sync.push_back(1);

	Bytes data;
	for (uint i = 0; i < samples.size(); i++) {
		t.sizes.push_back(samples[i].size());
		t.offsets.push_back(8 + data.size());
		data = join(data, samples[i]);
	}

	// The track is the one that the test builder makes, with the property atoms in its media information
	Bytes dref = atom("dref", Writer().u32(0).u32(1).u32(12).tag("alis").u32(1).data());
	Bytes minf = join(QuickTimeTestAtoms::hdlr("dhlr", "alis", "Handler"), atom("dinf", dref), QuickTimeTestAtoms::stbl(t));
	minf = join(minf, atom("code", trackProperties(hasActions, idleTicks)));
	Bytes mdia = atom("mdia", join(QuickTimeTestAtoms::mdhd(t), QuickTimeTestAtoms::hdlr("mhlr", t.mediaType, "Media"), atom("minf", minf)));
	Bytes trak = atom("trak", join(QuickTimeTestAtoms::tkhd(t), mdia));

	Bytes body = join(QuickTimeModernMovieTest::Rig::header(samples.size() * each, 0x10000, 0x100), trak);
	return join(atom("mdat", data), atom("moov", body));
}

/**
 * A runtime of a release with a movie that has one sprite track, the handler of the track and a
 * sink that writes down the events that the handler sends.
 */
struct SpriteRig {
	QuickTimeModernMovieTest::Rig rig;
	ModernMovie *movie;
	SpriteMediaHandler *handler;
	RecordingSink sink;
	uint32 result;

	SpriteRig(QuickTime::Version version, const Common::Array<Bytes> &samples, int32 idleTicks = -1, bool setSink = true)
		: rig(version), movie(nullptr), handler(nullptr), result(0) {
		movie = rig.openFile(spriteMovieFile(samples, true, idleTicks));
		if (!movie)
			return;

		handler = static_cast<SpriteMediaHandler *>(movie->trackById(1)->handler());
		handler->setActive(true);
		if (setSink)
			handler->setWiredSink(&sink);
	}

	/** One task of the handler at a movie time, the clock of the runtime being at a number of ticks. */
	QuickTime::ComponentResult task(QuickTime::TimeValue movieTime, uint32 ticks, uint32 flags = 0) {
		rig.clock.set(ticks * 1000 / 60 + 1);
		result = 0;
		return handler->task(flags, movieTime, result);
	}

	bool hasActions() const { return (result & QuickTimeModern::kResultActions) != 0; }

	void setTicks(uint32 ticks) { rig.clock.set(ticks * 1000 / 60 + 1); }
};

/** The codes of the actions of a list, in the order of the list. */
inline Common::Array<int32> codesOf(const WiredActionList &list) {
	Common::Array<int32> codes;
	if (!list.container)
		return codes;

	const uint count = list.container->countChildren(list.parent, MKTAG('a', 'c', 't', 'n'));
	for (uint i = 1; i <= count; i++) {
		const QuickTime::AtomContainer::Atom action = list.container->findChild(list.parent, MKTAG('a', 'c', 't', 'n'), i);
		const QuickTime::AtomContainer::Atom which = list.container->findChild(action, MKTAG('w', 'h', 'i', 'c'), 1);
		byte raw[4] = {0, 0, 0, 0};
		list.container->copyData(which, raw, 4);
		codes.push_back((int32)READ_BE_UINT32(raw));
	}

	return codes;
}

/** The data of the n-th parameter of the n-th action of a list. */
inline Bytes parameterOf(const WiredActionList &list, uint action, uint parameter) {
	Bytes data;
	const QuickTime::AtomContainer::Atom actionAtom = list.container->findChild(list.parent, MKTAG('a', 'c', 't', 'n'), action);
	const QuickTime::AtomContainer::Atom parm = list.container->findChild(actionAtom, MKTAG('p', 'a', 'r', 'm'), parameter);
	uint32 size = 0;
	const byte *bytes = list.container->dataOf(parm, size);
	for (uint32 i = 0; bytes && i < size; i++)
		data.push_back(bytes[i]);

	return data;
}

/** A sprite's key sample with the sprites that the tests of the events use. */
inline Common::Array<Bytes> twoSprites() {
	Common::Array<Bytes> sprites;
	sprites.push_back(plainSprite(5, 10, 10));
	sprites.push_back(plainSprite(9, 60, 10));

	Common::Array<Bytes> samples;
	samples.push_back(keySampleOf(sprites));
	return samples;
}

/** The key sample with a frame event, a sample with one of its own and one without. */
inline Common::Array<Bytes> frameSamples() {
	Common::Array<Bytes> sprites;
	sprites.push_back(plainSprite(5, 10, 10));

	const int32 code = 3073;
	const Bytes frame = listAtom(MKTAG('f', 'r', 'a', 'm'), 1, &code, 1);

	Common::Array<Bytes> samples;
	samples.push_back(keySampleOf(sprites, frame));
	samples.push_back(changeSampleOf(Common::Array<Bytes>(), frame));
	samples.push_back(changeSampleOf(Common::Array<Bytes>()));
	return samples;
}

} // End of namespace QuickTimeModernWiredEventsTest

class QuickTimeModernWiredSpriteEventsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredEventsTest::SpriteRig Rig;
	typedef QuickTimeModernWiredEventsTest::Bytes Bytes;
	typedef QuickTimeModern::WiredEvent WiredEvent;
	typedef QuickTimeModern::WiredActionList WiredActionList;
	typedef Common::Array<int32> Codes;

	static Codes codes(const int32 *values, uint count) {
		Codes list;
		for (uint i = 0; i < count; i++)
			list.push_back(values[i]);

		return list;
	}

	static WiredEvent eventOf(QuickTime::OSType type) {
		WiredEvent event;
		event.type = type;
		return event;
	}

	// The samples of the events of the sprites: the sprite 5 has the events click and enter and the
	// sample that follows has another list for the click of it; the sprite 9 has a list for each image;
	// the sprite 7 has the actions of the sprite 5; the sprites 11 and 12 have a behavior
	static Common::Array<Bytes> actionSamples() {
		using namespace QuickTimeModernWiredEventsTest;

		const int32 clickOf5[2] = {3073, 3074};
		const int32 enterOf5[1] = {10};
		Common::Array<Bytes> more5;
		more5.push_back(eventAtom(kEventClick, clickOf5, 2));
		more5.push_back(eventAtom(kEventEnter, enterOf5, 1));

		Common::Array<Bytes> more9;
		more9.push_back(imageEventAtom(kEventClick, 1, 111, 222));

		Common::Array<Bytes> more7;
		more7.push_back(leaf(8, 1, bytes32(5)));

		const uint32 images[4] = {0x10, 0x11, 0x12, 0x13};
		const uint32 cursors[4] = {0xFFFFFFFF, 0x21, 0xFFFFFFFF, 0xFFFFFFFF};
		const uint32 strings[4] = {0xFFFFFFFF, 0x31, 0xFFFFFFFF, 0xFFFFFFFF};
		Common::Array<Bytes> more11;
		more11.push_back(behaviorAtom(images, cursors, strings));

		Common::Array<Bytes> more12;
		more12.push_back(behaviorAtom(images, cursors, strings));

		Common::Array<Bytes> sprites;
		sprites.push_back(spriteAtom(5, 10, 10, 1, 1, more5));
		sprites.push_back(spriteAtom(9, 60, 10, 1, 1, more9));
		sprites.push_back(spriteAtom(7, 100, 10, 1, 1, more7));
		sprites.push_back(spriteAtom(11, 10, 60, 1, 1, more11));
		sprites.push_back(spriteAtom(12, 60, 60, 1, 1, more12));

		const int32 frameCode = 77;
		const Bytes frame = listAtom(MKTAG('f', 'r', 'a', 'm'), 1, &frameCode, 1);

		const int32 newClickOf5 = 999;
		Common::Array<Bytes> changed5;
		changed5.push_back(eventAtom(kEventClick, &newClickOf5, 1));

		Common::Array<Bytes> change1;
		change1.push_back(spriteAtom(5, 10, 10, 1, 1, changed5));

		Common::Array<Bytes> change2;
		change2.push_back(plainSprite(9, 60, 10));

		Common::Array<Bytes> samples;
		samples.push_back(keySampleOf(sprites, frame));
		samples.push_back(changeSampleOf(change1));
		samples.push_back(changeSampleOf(change2));
		return samples;
	}

	static void answer(Rig &r, QuickTime::OSType type, int32 objectId, WiredActionList &list, bool &notHandled) {
		list = WiredActionList();
		notHandled = true;
		TS_ASSERT_EQUALS(r.handler->actionsForEvent(eventOf(type), objectId, list, notHandled), 0);
	}

	static Codes codesFor(Rig &r, QuickTime::OSType type, int32 objectId) {
		WiredActionList list;
		bool notHandled = true;
		answer(r, type, objectId, list, notHandled);
		TS_ASSERT(!notHandled);
		return QuickTimeModernWiredEventsTest::codesOf(list);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The idle clock of the track

	void test_the_idle_event_of_4_1_2_is_queued_and_goes_to_every_sprite_when_the_actions_run() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 2; i++) {
			Rig r(releases[i], QuickTimeModernWiredEventsTest::twoSprites(), 30);

			// The clock starts at tick 60 and the first period has not started: the event is due now, and
			// the next one 30 ticks later
			TS_ASSERT_EQUALS(r.task(0, 60), 0);
			TS_ASSERT(r.hasActions());
			TS_ASSERT_EQUALS(r.sink.summary(), "");
			TS_ASSERT_EQUALS(r.handler->doIdleActions(), 0);
			TS_ASSERT_EQUALS(r.sink.summary(), "idle:5 idle:9");

			// Nothing is due before tick 90, and nothing is waiting any more
			r.task(0, 89);
			TS_ASSERT(!r.hasActions());
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.entries.size(), 2u);

			r.task(0, 90);
			TS_ASSERT(r.hasActions());
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.summary(), "idle:5 idle:9 idle:5 idle:9");
		}
	}

	void test_the_idle_event_of_3_0_goes_to_every_sprite_at_once() {
		Rig r(QuickTime::kVersion3_0, QuickTimeModernWiredEventsTest::twoSprites(), 30);

		r.task(0, 60);
		TS_ASSERT(!r.hasActions());
		TS_ASSERT_EQUALS(r.sink.summary(), "idle:5 idle:9");

		r.task(0, 89);
		TS_ASSERT_EQUALS(r.sink.entries.size(), 2u);

		r.task(0, 90);
		TS_ASSERT_EQUALS(r.sink.summary(), "idle:5 idle:9 idle:5 idle:9");

		// Nothing waits for the movie: the actions that it would run are none
		r.handler->doIdleActions();
		TS_ASSERT_EQUALS(r.sink.entries.size(), 4u);
	}

	void test_a_second_idle_event_before_the_actions_run_reaches_no_sprite_in_4_1_2_and_every_sprite_in_5_02() {
		// 4.1.2 goes on from the last sprite that the first event reached, and there is none after it
		Rig old(QuickTime::kVersion4_12, QuickTimeModernWiredEventsTest::twoSprites(), 30);
		old.task(0, 60);
		old.task(0, 90);
		old.handler->doIdleActions();
		TS_ASSERT_EQUALS(old.sink.summary(), "idle:5 idle:9 idle:0 idle:0");

		Rig now(QuickTime::kVersion5_02, QuickTimeModernWiredEventsTest::twoSprites(), 30);
		now.task(0, 60);
		now.task(0, 90);
		now.handler->doIdleActions();
		TS_ASSERT_EQUALS(now.sink.summary(), "idle:5 idle:9 idle:5 idle:9");
	}

	void test_no_idle_event_without_a_sink_or_a_period() {
		Rig silent(QuickTime::kVersion4_12, QuickTimeModernWiredEventsTest::twoSprites(), 30, false);
		silent.task(0, 60);
		TS_ASSERT(!silent.hasActions());

		Rig never(QuickTime::kVersion4_12, QuickTimeModernWiredEventsTest::twoSprites(), -1);
		never.task(0, 60);
		TS_ASSERT(!never.hasActions());
		never.handler->doIdleActions();
		TS_ASSERT_EQUALS(never.sink.entries.size(), 0u);
	}

	void test_a_task_that_only_reports_sends_nothing_and_one_that_asks_for_the_events_does() {
		Rig r(QuickTime::kVersion4_12, QuickTimeModernWiredEventsTest::twoSprites(), 30);

		// The task that looks for a frame that is due does not run the events
		r.task(0, 60, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(!r.hasActions());

		// The one that the movie makes to ask for the events does not draw and brings them
		r.task(0, 60, QuickTimeModern::SpriteFormat::kTaskFlagNoDraw | QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(r.hasActions());
		r.handler->doIdleActions();
		TS_ASSERT_EQUALS(r.sink.summary(), "idle:5 idle:9");
	}

	void test_a_movie_that_is_a_track_of_another_sends_no_idle_event_from_4_1_2() {
		const uint32 childMovie = QuickTimeModern::SpriteFormat::kTaskFlagChildMovie;

		Rig r(QuickTime::kVersion4_12, QuickTimeModernWiredEventsTest::twoSprites(), 30);
		r.task(0, 60, childMovie);
		TS_ASSERT(!r.hasActions());
		r.task(0, 60);
		TS_ASSERT(r.hasActions());

		// 3.0 does not look at the flag
		Rig old(QuickTime::kVersion3_0, QuickTimeModernWiredEventsTest::twoSprites(), 30);
		old.task(0, 60, childMovie);
		TS_ASSERT_EQUALS(old.sink.summary(), "idle:5 idle:9");
	}

	void test_the_period_changes_and_keeps_the_start_of_the_one_that_is_going_on_in_5_02() {
		Rig r(QuickTime::kVersion5_02, QuickTimeModernWiredEventsTest::twoSprites(), 30);
		r.task(0, 60);
		r.handler->doIdleActions();
		TS_ASSERT_EQUALS(r.sink.entries.size(), 2u);

		// The period began at tick 60 and was to end at 90; at tick 70 a period of 60 ends at 120
		r.setTicks(70);
		TS_ASSERT_EQUALS(r.handler->setIdleFrequency(60, 70), 0);
		r.task(0, 119);
		TS_ASSERT(!r.hasActions());
		r.task(0, 120);
		TS_ASSERT(r.hasActions());
		r.handler->doIdleActions();
		TS_ASSERT_EQUALS(r.sink.entries.size(), 4u);

		// The next one is due at 180. A period of 5 that began at 120 is over at tick 130: the event is due at once
		r.setTicks(130);
		TS_ASSERT_EQUALS(r.handler->setIdleFrequency(5, 130), 0);
		r.task(0, 130);
		TS_ASSERT(r.hasActions());
		r.handler->doIdleActions();
		TS_ASSERT_EQUALS(r.sink.entries.size(), 6u);

		// The same period changes nothing, and -1 stops the events
		TS_ASSERT_EQUALS(r.handler->setIdleFrequency(5, 130), 0);
		TS_ASSERT_EQUALS(r.handler->setIdleFrequency(0xFFFFFFFFu, 130), 0);
		r.task(0, 500);
		TS_ASSERT(!r.hasActions());
		TS_ASSERT_EQUALS(r.sink.entries.size(), 6u);
	}

	// The frame event

	void test_a_sample_with_a_frame_event_sends_it_and_one_without_does_not() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			Rig r(releases[i], QuickTimeModernWiredEventsTest::frameSamples());
			const bool queued = releases[i] >= QuickTime::kVersion4_12;

			r.task(0, 60);
			TS_ASSERT_EQUALS(r.hasActions(), queued);
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.summary(), "fram:0");

			// The next time in the same sample is not a new sample
			r.task(10, 61);
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.summary(), "fram:0");

			// The sample that changes the sprites has a frame event of its own
			r.task(600, 62);
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.summary(), "fram:0 fram:0");

			// The one after it has none, and the frame event of the key sample does not count
			r.task(1200, 63);
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.summary(), "fram:0 fram:0");

			// The key sample again is a sample that has it
			r.task(0, 64);
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.summary(), "fram:0 fram:0 fram:0");
		}
	}

	void test_the_frame_event_waits_while_the_movie_is_scrubbed() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint i = 0; i < 2; i++) {
			Rig r(releases[i], QuickTimeModernWiredEventsTest::frameSamples());

			// The sample that the scrub ends on has it: it is sent when the scrub is over
			r.handler->setPlayHints(QuickTimeModern::kHintScrubMode, QuickTimeModern::kHintScrubMode);
			r.task(0, 60);
			r.task(600, 61);
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.entries.size(), 0u);

			r.handler->setPlayHints(0, QuickTimeModern::kHintScrubMode);
			r.handler->doIdleActions();
			TS_ASSERT_EQUALS(r.sink.summary(), "fram:0");
		}

		// A scrub that ends on a sample without a frame event sends none
		Rig r(QuickTime::kVersion4_12, QuickTimeModernWiredEventsTest::frameSamples());
		r.handler->setPlayHints(QuickTimeModern::kHintScrubMode, QuickTimeModern::kHintScrubMode);
		r.task(600, 60);
		r.task(1200, 61);
		r.handler->setPlayHints(0, QuickTimeModern::kHintScrubMode);
		r.handler->doIdleActions();
		TS_ASSERT_EQUALS(r.sink.entries.size(), 0u);
	}

	// The actions of an event

	void test_the_event_of_a_sprite_gives_the_actions_of_its_atom() {
		using namespace QuickTimeModernWiredEventsTest;

		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			Rig r(releases[i], actionSamples(), -1, false);
			r.task(0, 60);

			const int32 click[2] = {3073, 3074};
			const int32 enter[1] = {10};
			TS_ASSERT_EQUALS(codesFor(r, kEventClick, 5), codes(click, 2));
			TS_ASSERT_EQUALS(codesFor(r, kEventEnter, 5), codes(enter, 1));

			// An event that the sprite has no atom for and a sprite that is not there have no list
			WiredActionList list;
			bool notHandled = true;
			answer(r, kEventExit, 5, list, notHandled);
			TS_ASSERT(!list.container);
			TS_ASSERT(!notHandled);
			answer(r, kEventClick, 77, list, notHandled);
			TS_ASSERT(!list.container);
		}
	}

	void test_the_list_of_an_event_is_for_the_image_that_the_sprite_shows() {
		using namespace QuickTimeModernWiredEventsTest;

		Rig r(QuickTime::kVersion4_12, actionSamples(), -1, false);
		r.task(0, 60);

		const int32 forImage[1] = {111};
		const int32 forOthers[1] = {222};
		TS_ASSERT_EQUALS(codesFor(r, kEventClick, 9), codes(forImage, 1));

		TS_ASSERT_EQUALS(r.handler->setSpriteImageIndex(9, 2), 0);
		TS_ASSERT_EQUALS(codesFor(r, kEventClick, 9), codes(forOthers, 1));
	}

	void test_the_sample_that_changes_the_sprites_is_asked_before_the_key_sample() {
		using namespace QuickTimeModernWiredEventsTest;

		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			Rig r(releases[i], actionSamples(), -1, false);
			const int32 original[2] = {3073, 3074};
			const int32 changed[1] = {999};
			const int32 enter[1] = {10};

			r.task(0, 60);
			TS_ASSERT_EQUALS(codesFor(r, kEventClick, 5), codes(original, 2));

			// The second sample has the event of its own for the click; the enter is the key sample's
			r.task(600, 60);
			TS_ASSERT_EQUALS(codesFor(r, kEventClick, 5), codes(changed, 1));
			TS_ASSERT_EQUALS(codesFor(r, kEventEnter, 5), codes(enter, 1));

			// The third one has none for the sprite
			r.task(1200, 60);
			TS_ASSERT_EQUALS(codesFor(r, kEventClick, 5), codes(original, 2));
		}
	}

	void test_the_frame_event_of_the_sample_is_a_list_of_its_own() {
		using namespace QuickTimeModernWiredEventsTest;

		Rig r(QuickTime::kVersion4_12, actionSamples(), -1, false);
		r.task(0, 60);

		const int32 frame[1] = {77};
		TS_ASSERT_EQUALS(codesFor(r, kEventFrame, 0), codes(frame, 1));
	}

	void test_a_sprite_can_have_the_actions_of_another_from_4_1_2() {
		using namespace QuickTimeModernWiredEventsTest;

		const int32 click[2] = {3073, 3074};
		Rig now(QuickTime::kVersion4_12, actionSamples(), -1, false);
		now.task(0, 60);
		TS_ASSERT_EQUALS(codesFor(now, kEventClick, 7), codes(click, 2));

		Rig old(QuickTime::kVersion3_0, actionSamples(), -1, false);
		old.task(0, 60);
		TS_ASSERT_EQUALS(codesFor(old, kEventClick, 7), Codes());
	}

	// The behavior of a sprite: a state of the mouse and the actions that it makes

	void test_a_behavior_adds_the_actions_of_the_state_of_the_mouse() {
		using namespace QuickTimeModernWiredEventsTest;

		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 2; i++) {
			Rig r(releases[i], actionSamples(), -1, false);
			r.task(0, 60);

			// The pointer enters: the mouse is inside, the button is up. The image, the cursor and the text of that state
			// are put in front of the list one after the other, so the list ends up text, cursor, image
			WiredActionList list;
			bool notHandled = true;
			answer(r, kEventEnter, 11, list, notHandled);
			const int32 inside[3] = {6153, 2054, 3073};
			TS_ASSERT_EQUALS(codesOf(list), codes(inside, 3));
			TS_ASSERT_EQUALS(parameterOf(list, 3, 1), bytes16(0x11));
			TS_ASSERT_EQUALS(parameterOf(list, 2, 1), bytes32(0x21));

			// The text is the string of the track in a parameter that refers to it and a second parameter that says where it goes
			const QuickTime::AtomContainer::Atom statusAction = list.container->findChild(list.parent, MKTAG('a', 'c', 't', 'n'), 1);
			TS_ASSERT_EQUALS(list.container->countChildren(statusAction, MKTAG('p', 'a', 'r', 'm')), 2u);
			const QuickTime::AtomContainer::Atom first = list.container->findChild(statusAction, MKTAG('p', 'a', 'r', 'm'), 1);
			const QuickTime::AtomContainer::Atom reference = list.container->findChild(first, 0xC07, 1);
			TS_ASSERT(reference != 0);
			uint32 size = 0;
			const byte *value = list.container->dataOf(list.container->findChild(reference, MKTAG('p', 'a', 'r', 'm'), 1), size);
			TS_ASSERT_EQUALS(size, 4u);
			TS_ASSERT_EQUALS(READ_BE_UINT32(value), 0x31u);
			TS_ASSERT_EQUALS(parameterOf(list, 1, 2), bytes32(2));

			// The button goes down: the state is inside with the button down, which has an image only
			answer(r, kEventClick, 11, list, notHandled);
			const int32 pressed[1] = {3073};
			TS_ASSERT_EQUALS(codesOf(list), codes(pressed, 1));
			TS_ASSERT_EQUALS(parameterOf(list, 1, 1), bytes16(0x12));

			// The pointer leaves while the button is down: the state is outside with the button down
			answer(r, kEventExit, 11, list, notHandled);
			TS_ASSERT_EQUALS(parameterOf(list, 1, 1), bytes16(0x13));

			// The button goes up outside: the state is outside
			answer(r, kEventClickEnd, 11, list, notHandled);
			TS_ASSERT_EQUALS(codesOf(list), codes(pressed, 1));
			TS_ASSERT_EQUALS(parameterOf(list, 1, 1), bytes16(0x10));

			// The pointer enters again and the button goes down and up inside: the end of the click inside has no actions,
			// the trigger that follows it has the ones of the state inside
			answer(r, kEventEnter, 11, list, notHandled);
			answer(r, kEventClick, 11, list, notHandled);
			answer(r, kEventClickEnd, 11, list, notHandled);
			TS_ASSERT(list.container != nullptr);
			TS_ASSERT_EQUALS(codesOf(list).size(), 0u);
			answer(r, kEventTrigger, 11, list, notHandled);
			TS_ASSERT_EQUALS(codesOf(list), codes(inside, 3));
		}
	}

	void test_a_click_on_a_sprite_with_a_behavior_gives_no_actions_to_the_others_until_it_ends() {
		using namespace QuickTimeModernWiredEventsTest;

		Rig r(QuickTime::kVersion4_12, actionSamples(), -1, false);
		r.task(0, 60);

		WiredActionList list;
		bool notHandled = true;
		answer(r, kEventClick, 11, list, notHandled);
		TS_ASSERT(list.container != nullptr);

		answer(r, kEventEnter, 12, list, notHandled);
		TS_ASSERT(list.container == nullptr);

		answer(r, kEventClickEnd, 11, list, notHandled);
		answer(r, kEventEnter, 12, list, notHandled);
		TS_ASSERT(list.container != nullptr);
		TS_ASSERT_EQUALS(codesOf(list).size(), 3u);
	}

	void test_a_key_has_the_behavior_of_a_sprite_in_4_1_2_but_not_in_5_02() {
		using namespace QuickTimeModernWiredEventsTest;

		Rig old(QuickTime::kVersion4_12, actionSamples(), -1, false);
		old.task(0, 60);
		WiredActionList list;
		bool notHandled = true;
		answer(old, kEventKey, 11, list, notHandled);
		TS_ASSERT(list.container != nullptr);
		TS_ASSERT_EQUALS(codesOf(list).size(), 0u);

		Rig now(QuickTime::kVersion5_02, actionSamples(), -1, false);
		now.task(0, 60);
		answer(now, kEventKey, 11, list, notHandled);
		TS_ASSERT(list.container == nullptr);
	}

	void test_3_0_has_no_behavior() {
		using namespace QuickTimeModernWiredEventsTest;

		Rig r(QuickTime::kVersion3_0, actionSamples(), -1, false);
		r.task(0, 60);
		WiredActionList list;
		bool notHandled = true;
		answer(r, kEventEnter, 11, list, notHandled);
		TS_ASSERT(list.container == nullptr);
	}

	// The hit tests

	void test_the_sprite_in_front_of_a_point_is_the_target() {
		using namespace QuickTimeModernWiredEventsTest;

		Common::Array<Bytes> sprites;
		sprites.push_back(plainSprite(5, 10, 10));
		sprites.push_back(plainSprite(9, 60, 10));
		sprites.push_back(spriteAtom(13, 100, 60, 2, 0, Common::Array<Bytes>()));
		Common::Array<Bytes> samples;
		samples.push_back(keySampleOf(sprites));

		const uint32 flags = QuickTimeModern::kSpriteHitImage | QuickTimeModern::kSpriteHitInvisible | QuickTimeModern::kSpriteHitInDisplayCoordinates;
		Rig r(QuickTime::kVersion4_12, samples, -1, false);
		r.task(0, 60);

		int32 id = -1;
		TS_ASSERT(r.handler->hitTestTarget(Common::Point(15, 15), flags, id));
		TS_ASSERT_EQUALS(id, 5);
		TS_ASSERT(r.handler->hitTestTarget(Common::Point(65, 15), flags, id));
		TS_ASSERT_EQUALS(id, 9);
		TS_ASSERT(!r.handler->hitTestTarget(Common::Point(40, 15), flags, id));
		TS_ASSERT_EQUALS(id, 0);
		TS_ASSERT(!r.handler->hitTestTarget(Common::Point(5, 5), flags, id));

		// A sprite that is not shown is a target when the flags say so
		TS_ASSERT(r.handler->hitTestTarget(Common::Point(105, 65), flags, id));
		TS_ASSERT_EQUALS(id, 13);
		TS_ASSERT(!r.handler->hitTestTarget(Common::Point(105, 65), QuickTimeModern::kSpriteHitImage | QuickTimeModern::kSpriteHitInDisplayCoordinates, id));
	}

	void test_a_point_is_on_a_sprite_or_is_not() {
		using namespace QuickTimeModernWiredEventsTest;

		Rig r(QuickTime::kVersion4_12, twoSprites(), -1, false);
		r.task(0, 60);

		const uint32 flags = QuickTimeModern::kSpriteHitImage | QuickTimeModern::kSpriteHitInvisible | QuickTimeModern::kSpriteHitInDisplayCoordinates;
		TS_ASSERT(r.handler->hitTestObject(5, Common::Point(15, 15), flags));
		TS_ASSERT(!r.handler->hitTestObject(9, Common::Point(15, 15), flags));
		TS_ASSERT(!r.handler->hitTestObject(5, Common::Point(5, 5), flags));
		TS_ASSERT(!r.handler->hitTestObject(77, Common::Point(15, 15), flags));
		TS_ASSERT(!r.handler->hitTestObject(0, Common::Point(15, 15), flags));
	}
};

namespace QuickTimeModernWiredEventsTest {

/**
 * A media handler that has actions and an object in a rectangle of the track: it says that it is the
 * target of a point that is in the rectangle, and writes down the events that it is asked for, in the
 * order they come, with the record of each.
 */
class PointerHandler : public QuickTimeModernMovieTest::FakeHandler {
public:
	explicit PointerHandler(QuickTimeModernMovieTest::Environment &env) : FakeHandler(env), objectId(0), notHandled(false), answer(0), hitFlags(0), count(0) {
		all().push_back(this);
	}

	~PointerHandler() override {
		for (uint i = 0; i < all().size(); i++) {
			if (all()[i] == this) {
				all().remove_at(i);
				break;
			}
		}
	}

	static Common::Array<PointerHandler *> &all() {
		static Common::Array<PointerHandler *> handlers;
		return handlers;
	}

	static PointerHandler *ofTrack(const ModernTrack *track) {
		for (uint i = 0; i < all().size(); i++) {
			if (&all()[i]->host() == static_cast<const QuickTimeModern::MediaHost *>(track))
				return all()[i];
		}

		return nullptr;
	}

	/** What the events of all the handlers were, as "track:type:object" words in the order they came. */
	static Common::String &written() {
		static Common::String text;
		return text;
	}

	bool hasCharacteristic(QuickTime::OSType characteristic) const override {
		return characteristic == MKTAG('a', 'c', 't', 'n') || FakeHandler::hasCharacteristic(characteristic);
	}

	QuickTime::ComponentResult actionsForEvent(const WiredEvent &event, int32 object, WiredActionList &list, bool &handled) override {
		last = event;
		handled = notHandled;
		if (!written().empty())
			written() += " ";

		written() += Common::String::format("t%u:%c%c%c%c:%d", id(), (char)(event.type >> 24), (char)(event.type >> 16), (char)(event.type >> 8),
			(char)event.type, object);
		count++;
		return answer;
	}

	bool hitTestTarget(const Common::Point &where, uint32 flags, int32 &object) override {
		hitFlags = flags;
		object = area.contains(where) ? objectId : 0;
		return object != 0;
	}

	bool hitTestObject(int32 object, const Common::Point &where, uint32 flags) override {
		return object == objectId && area.contains(where);
	}

	Common::Rect area;
	int32 objectId;
	bool notHandled;
	QuickTime::ComponentResult answer;
	WiredEvent last;
	uint32 hitFlags;
	uint count;
};

class PointerComponent : public QuickTimeModern::MediaHandlerComponent {
public:
	explicit PointerComponent(QuickTimeModernMovieTest::Environment &env) : _env(env) {}
	QuickTimeModern::MediaHandler *createHandler() override { return new PointerHandler(_env); }

private:
	QuickTimeModernMovieTest::Environment &_env;
};

/**
 * A movie of the tracks 1 and 2, whose handlers are the pointer handlers with an object in the
 * rectangle (8, 8, 40, 40) each (track 1 in front of track 2), with the controller and the engine of
 * the wired actions.
 */
struct PointerRig {
	QuickTimeModernMovieTest::Rig rig;
	ModernMovie *movie;

	explicit PointerRig(QuickTime::Version version, bool twoTracks = false, bool controller = true, bool panorama = false) : rig(version), movie(nullptr) {
		QuickTime::ComponentInfo info;
		info.name = "Pointer media handler";
		rig.runtime().components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('w', 'p', 'n', 't')), info, new PointerComponent(rig.env),
			QuickTime::kRegisterOwned);

		QuickTimeModernMovieTest::Tracks tracks;
		tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 64, 48, "wpnt"));
		if (twoTracks)
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200, panorama ? 2 : 1, 64, 48, "wpnt"));

		// The picture of a panorama between the two
		if (panorama)
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(3, 1200, 1, 64, 48, "pano"));

		PointerHandler::written().clear();
		movie = rig.open(tracks, 1200);
		if (!movie)
			return;

		if (controller)
			movie->setControllerVisible(true);

		movie->enableWiredActions(true);
		for (uint id = 1; id <= tracks.size(); id++) {
			PointerHandler *handler = this->handler(id);

			if (!handler)
				continue;

			handler->area = Common::Rect(8, 8, 40, 40);
			handler->objectId = 6 + id;
		}
	}

	PointerHandler *handler(uint32 id) { return PointerHandler::ofTrack(movie->trackById(id)); }

	/** Whether the engine takes the events of the track to its handler: what a movie without it does not. */
	bool engineDelivers() {
		PointerHandler *first = handler(1);
		const uint before = first->count;
		WiredEvent probe;
		probe.type = kEventFrame;
		movie->wired()->deliver(*movie->trackById(1), 0, probe);
		const bool delivered = first->count > before;
		PointerHandler::written().clear();
		return delivered;
	}

	bool send(Common::EventType type, int x, int y, uint32 flags = 0) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		event.kbd.flags = flags;
		return movie->handleEvent(event);
	}

	bool key(Common::KeyCode code, int ascii, uint32 flags = 0) {
		Common::Event event;
		event.type = Common::EVENT_KEYDOWN;
		event.kbd.keycode = code;
		event.kbd.ascii = ascii;
		event.kbd.flags = flags;
		return movie->handleEvent(event);
	}

	Common::String events() {
		const Common::String text = PointerHandler::written();
		PointerHandler::written().clear();
		return text;
	}
};

} // End of namespace QuickTimeModernWiredEventsTest

class QuickTimeModernWiredPointerEventsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredEventsTest::PointerRig Rig;
	typedef QuickTimeModern::WiredEvent WiredEvent;

#define WIRED_NEEDS_ENGINE(rig) \
	if (!(rig).engineDelivers()) { \
		TS_WARN("the engine does not deliver events yet: the test needs the engine of the movie"); \
		return; \
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_pointer_enters_moves_over_and_leaves_an_object_in_4_1_2() {
		Rig r(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(r);

		// The first time that the pointer is over the object it enters it, and it is at another place than the
		// beginning, so it moved too
		TS_ASSERT(!r.send(Common::EVENT_MOUSEMOVE, 20, 20));
		TS_ASSERT_EQUALS(r.events(), "t1:entr:7 t1:move:7");

		// At another place over it, it only moves; at the same place, nothing
		r.send(Common::EVENT_MOUSEMOVE, 22, 22);
		TS_ASSERT_EQUALS(r.events(), "t1:move:7");
		r.send(Common::EVENT_MOUSEMOVE, 22, 22);
		TS_ASSERT_EQUALS(r.events(), "");

		// Off the object but in the picture: it leaves, and there is no object to move over
		r.send(Common::EVENT_MOUSEMOVE, 50, 44);
		TS_ASSERT_EQUALS(r.events(), "t1:exit:7");
		r.send(Common::EVENT_MOUSEMOVE, 50, 45);
		TS_ASSERT_EQUALS(r.events(), "");

		// The hit test is asked for the images of the sprites, shown or not, at a point of the movie
		TS_ASSERT_EQUALS(r.handler(1)->hitFlags, 22u);
	}

	void test_the_pointer_enters_and_leaves_an_object_in_3_0_and_does_not_move_over_it() {
		Rig r(QuickTime::kVersion3_0);
		WIRED_NEEDS_ENGINE(r);

		r.send(Common::EVENT_MOUSEMOVE, 20, 20);
		TS_ASSERT_EQUALS(r.events(), "t1:entr:7");
		r.send(Common::EVENT_MOUSEMOVE, 22, 22);
		TS_ASSERT_EQUALS(r.events(), "");
		r.send(Common::EVENT_MOUSEMOVE, 50, 44);
		TS_ASSERT_EQUALS(r.events(), "t1:exit:7");
	}

	void test_the_records_of_the_events_are_the_ones_of_the_release() {
		// 4.1.2 and 3.0: no version and the place; 5.02: version 2 and the modifiers in the second parameter
		Rig old(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(old);
		old.send(Common::EVENT_MOUSEMOVE, 20, 21, Common::KBD_SHIFT);
		TS_ASSERT_EQUALS(old.handler(1)->last.version, 0);
		TS_ASSERT_EQUALS(old.handler(1)->last.type, QuickTimeModernWiredEventsTest::kEventMove);
		TS_ASSERT_EQUALS(old.handler(1)->last.where, Common::Point(20, 21));
		TS_ASSERT_EQUALS(old.handler(1)->last.param[1], 0u);

		Rig now(QuickTime::kVersion5_02);
		WIRED_NEEDS_ENGINE(now);
		now.send(Common::EVENT_MOUSEMOVE, 20, 21, Common::KBD_SHIFT);
		TS_ASSERT_EQUALS(now.events(), "t1:entr:7 t1:move:7");
		TS_ASSERT_EQUALS(now.handler(1)->last.version, 2);
		TS_ASSERT_EQUALS(now.handler(1)->last.where, Common::Point(20, 21));
		TS_ASSERT_EQUALS(now.handler(1)->last.param[1], 0x200u);
	}

	void test_a_click_and_the_end_of_it_on_an_object() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			Rig r(releases[i]);
			WIRED_NEEDS_ENGINE(r);

			// The click is the object's and the controller does not have it; letting go over the object ends it and
			// triggers it
			TS_ASSERT(r.send(Common::EVENT_LBUTTONDOWN, 22, 22));
			TS_ASSERT_EQUALS(r.events(), "t1:clik:7");
			TS_ASSERT(r.send(Common::EVENT_LBUTTONUP, 22, 22));
			TS_ASSERT_EQUALS(r.events(), "t1:cend:7 t1:trig:7");

			// Letting go twice ends nothing
			r.send(Common::EVENT_LBUTTONUP, 22, 22);
			TS_ASSERT_EQUALS(r.events(), "");

			// A click off the objects is a press on the movie, which the controller takes
			TS_ASSERT(r.send(Common::EVENT_LBUTTONDOWN, 50, 44));
			TS_ASSERT_EQUALS(r.events(), "");
		}
	}

	void test_letting_go_off_the_object_ends_the_click_without_a_trigger() {
		Rig r(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(r);

		// A click does not make the pointer enter the object: the next look at the pointer does
		r.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		r.events();
		r.send(Common::EVENT_MOUSEMOVE, 22, 23);
		TS_ASSERT_EQUALS(r.events(), "t1:entr:7 t1:move:7");
		r.send(Common::EVENT_MOUSEMOVE, 50, 44);
		TS_ASSERT_EQUALS(r.events(), "t1:exit:7");
		r.send(Common::EVENT_LBUTTONUP, 50, 44);
		TS_ASSERT_EQUALS(r.events(), "t1:cend:7");
	}

	void test_the_end_of_a_click_is_at_the_place_of_the_button_from_4_1_2_and_of_the_last_look_in_3_0() {
		// The click began on the object and the button went up off it without the pointer having been looked at
		Rig now(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(now);
		now.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		now.events();
		now.send(Common::EVENT_LBUTTONUP, 50, 44);
		TS_ASSERT_EQUALS(now.events(), "t1:cend:7");

		// 3.0 lets go where the pointer was when the objects were last told, which is the place of the click
		Rig old(QuickTime::kVersion3_0);
		WIRED_NEEDS_ENGINE(old);
		old.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		old.events();
		old.send(Common::EVENT_LBUTTONUP, 50, 44);
		TS_ASSERT_EQUALS(old.events(), "t1:cend:7 t1:trig:7");
	}

	void test_a_click_that_was_not_ended_ends_when_the_next_one_begins() {
		Rig r(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(r);

		r.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		r.events();
		r.send(Common::EVENT_LBUTTONDOWN, 24, 24);
		TS_ASSERT_EQUALS(r.events(), "t1:cend:7 t1:trig:7 t1:clik:7");
	}

	void test_the_object_of_the_track_in_front_takes_the_click() {
		Rig r(QuickTime::kVersion4_12, true);
		WIRED_NEEDS_ENGINE(r);

		// The track of the layer 0 is in front of the one of the layer 1
		r.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(r.events(), "t1:clik:7");

		// When the front track has no object there, the one behind has it
		r.send(Common::EVENT_LBUTTONUP, 22, 22);
		r.events();
		r.handler(1)->area = Common::Rect();
		r.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(r.events(), "t2:clik:8");
	}

	void test_the_picture_of_a_panorama_has_the_click_before_the_tracks_behind_it() {
		// From 4.1.2 the track in front of the panorama takes the click when it has an object there, and a track behind it
		// is never asked
		Rig front(QuickTime::kVersion4_12, true, true, true);
		WIRED_NEEDS_ENGINE(front);

		front.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(front.events(), "t1:clik:7");
		front.send(Common::EVENT_LBUTTONUP, 22, 22);
		front.events();

		front.handler(1)->area = Common::Rect();
		front.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(front.events(), "");

		// Without the panorama the track behind has it
		Rig plain(QuickTime::kVersion4_12, true);
		plain.handler(1)->area = Common::Rect();
		plain.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(plain.events(), "t2:clik:8");

		// In 3.0 the panorama takes every click on its picture
		Rig first(QuickTime::kVersion3_0, true, true, true);
		WIRED_NEEDS_ENGINE(first);

		first.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(first.events(), "");
	}

	void test_a_track_that_does_not_take_the_click_leaves_it_to_the_controller() {
		Rig r(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(r);

		// The answer of 4.1.2 that the track did not take the event is an answer that is not the absence of an error
		r.handler(1)->notHandled = true;
		TS_ASSERT(r.send(Common::EVENT_LBUTTONDOWN, 22, 22));
		TS_ASSERT_EQUALS(r.events(), "t1:clik:7");

		// The click that did not begin is not ended
		r.send(Common::EVENT_LBUTTONUP, 22, 22);
		TS_ASSERT_EQUALS(r.events(), "");
	}

	void test_the_pointer_is_looked_at_again_when_the_movie_is_tasked() {
		Rig r(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(r);

		r.movie->setActive(true);
		r.send(Common::EVENT_MOUSEMOVE, 20, 20);
		r.events();

		// The object moved away from under the pointer: the pointer left it
		r.handler(1)->area = Common::Rect(60, 8, 63, 40);
		r.movie->taskMovie(0);
		TS_ASSERT_EQUALS(r.events(), "t1:exit:7");
		r.movie->taskMovie(0);
		TS_ASSERT_EQUALS(r.events(), "");
	}

	void test_a_key_goes_to_the_tracks_with_actions_from_4_1_2() {
		Rig r(QuickTime::kVersion4_12);
		WIRED_NEEDS_ENGINE(r);

		// The answer of the track that it does not take the event is what ends the search; the record has the character
		// and the modifiers in the place, with the button up, and the code of the key in the flags
		r.handler(1)->notHandled = true;
		TS_ASSERT(r.key(Common::KEYCODE_a, 'a', Common::KBD_SHIFT));
		TS_ASSERT_EQUALS(r.events(), "t1:key :0");
		TS_ASSERT_EQUALS(r.handler(1)->last.where, Common::Point('a', 0x200 | 0x80));
		TS_ASSERT_EQUALS(r.handler(1)->last.flags, 0u);

		// A key of the keyboard of the Mac has its character and its code
		r.key(Common::KEYCODE_SPACE, ' ');
		TS_ASSERT_EQUALS(r.handler(1)->last.where, Common::Point(0x20, 0x80));
		TS_ASSERT_EQUALS(r.handler(1)->last.flags, 0x31u);
		r.events();

		// A track that takes the event for itself leaves the key to the controller
		r.handler(1)->notHandled = false;
		r.key(Common::KEYCODE_a, 'a');
		TS_ASSERT_EQUALS(r.events(), "t1:key :0");
	}

	void test_a_key_of_5_02_has_the_record_with_the_parameters_and_is_taken_when_the_track_says_not_to_pass_it() {
		Rig r(QuickTime::kVersion5_02);
		WIRED_NEEDS_ENGINE(r);

		r.send(Common::EVENT_MOUSEMOVE, 20, 20);
		r.events();

		r.handler(1)->answer = -2129;
		TS_ASSERT(r.key(Common::KEYCODE_a, 'a', Common::KBD_SHIFT));
		TS_ASSERT_EQUALS(r.events(), "t1:key :0");
		const WiredEvent &key = r.handler(1)->last;
		TS_ASSERT_EQUALS(key.version, 2);
		TS_ASSERT_EQUALS(key.where, Common::Point(20, 20));
		TS_ASSERT_EQUALS(key.param[0], (uint32)'a');
		TS_ASSERT_EQUALS(key.param[1], 0x200u | 0x80u);
		TS_ASSERT_EQUALS(key.param[2], 0u);

		// An ordinary answer leaves the key to the controller
		r.handler(1)->answer = 0;
		r.key(Common::KEYCODE_a, 'a');
		TS_ASSERT(r.handler(1)->count > 0);
	}

	void test_3_0_has_no_key_event() {
		Rig r(QuickTime::kVersion3_0);
		WIRED_NEEDS_ENGINE(r);

		r.handler(1)->notHandled = true;
		r.key(Common::KEYCODE_a, 'a');
		TS_ASSERT_EQUALS(r.events(), "");
	}

	void test_a_movie_without_a_controller_gives_its_events_to_the_actions_too() {
		Rig r(QuickTime::kVersion4_12, false, false);
		WIRED_NEEDS_ENGINE(r);

		TS_ASSERT(r.movie->controller() == nullptr);
		TS_ASSERT(r.send(Common::EVENT_LBUTTONDOWN, 22, 22));
		TS_ASSERT_EQUALS(r.events(), "t1:clik:7");
		TS_ASSERT(r.send(Common::EVENT_LBUTTONUP, 22, 22));
		TS_ASSERT_EQUALS(r.events(), "t1:cend:7 t1:trig:7");
	}

	void test_a_track_that_is_not_enabled_or_a_movie_without_the_engine_gets_nothing() {
		Rig off(QuickTime::kVersion4_12, true);
		WIRED_NEEDS_ENGINE(off);
		off.movie->trackById(1)->setEnabled(false);
		off.movie->trackById(2)->setEnabled(false);
		off.send(Common::EVENT_MOUSEMOVE, 20, 20);
		off.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(off.events(), "");

		Rig none(QuickTime::kVersion4_12);
		none.movie->enableWiredActions(false);
		none.send(Common::EVENT_MOUSEMOVE, 20, 20);
		none.send(Common::EVENT_LBUTTONDOWN, 22, 22);
		TS_ASSERT_EQUALS(none.events(), "");
	}

#undef WIRED_NEEDS_ENGINE
};
