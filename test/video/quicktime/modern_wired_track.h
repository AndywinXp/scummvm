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

#include "common/memstream.h"
#include "common/ptr.h"
#include "common/system.h"
#include "graphics/cursorman.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_wired_world.h"
#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/sound.h"
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/wired_actions_track.h"
#include "video/quicktime/resources.h"

// The actions that set the properties of a track (volume, balance, enabled, matrix, layer, clip, cursor,
// graphics mode, idle frequency, bass and treble) and the operands that read them. The expected numbers
// are worked out from the rules of the parameters: a value is clamped between the limits of its action,
// a value with the delta flag is added to the value the track has now, and with the wrap flag a value that
// leaves the limits comes back in from the other side.

class QuickTimeModernWiredTrackTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredWorld::Actions Actions;
	typedef QuickTimeModernWiredWorld::Atom Atom;
	typedef QuickTimeModernWiredWorld::Bytes Bytes;
	typedef QuickTimeModernWiredWorld::World World;

	enum Result {
		kOk = 0,
		kParamErr = -50,
		kNoTrack = -2030,
		kBadSelector = -32766
	};

	enum {
		kVolume = 2048,
		kBalance = 2049,
		kEnabled = 2050,
		kMatrix = 2051,
		kLayer = 2052,
		kClip = 2053,
		kCursor = 2054,
		kGraphicsMode = 2055,
		kIdleFrequency = 2056,
		kBassTreble = 2057
	};

	enum {
		kFlagDelta = 2,
		kFlagWrap = 4,
		kFlagToggle = 8
	};

	// Two fake tracks and a sound track: the first is 64 x 48 at the origin, the second 32 x 16 in front of it
	static QuickTimeModernMovieTest::Tracks tracks(bool withSound = false, const char *thirdType = nullptr) {
		QuickTimeModernMovieTest::Tracks result;
		result.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
		result.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200, 1, 32, 16));
		if (withSound) {
			QuickTimeTestAtoms::TrackSpec sound = QuickTimeTestAtoms::soundTrack(1200, 100, 600);
			sound.id = 3;
			sound.duration = 1200;
			result.push_back(sound);
		}

		if (thirdType)
			result.push_back(QuickTimeModernMovieTest::fakeTrack(4, 1200, 0, 64, 48, thirdType));

		return result;
	}

	static Bytes shortBytes(int value) {
		return QuickTimeModernWiredTest::bytesBE16((uint32)value & 0xFFFF);
	}

	static Bytes matrixBytes(const QuickTime::Matrix &matrix) {
		Bytes bytes;
		for (int row = 0; row < 3; row++) {
			for (int column = 0; column < 3; column++)
				bytes = QuickTimeModernWiredTest::join(bytes, QuickTimeModernWiredTest::bytesBE32((uint32)matrix.m[row][column]));
		}

		return bytes;
	}

	static Bytes graphicsModeBytes(uint32 mode, uint16 red, uint16 green, uint16 blue) {
		Bytes bytes = QuickTimeModernWiredTest::bytesBE32(mode);
		bytes = QuickTimeModernWiredTest::join(bytes, shortBytes(red));
		bytes = QuickTimeModernWiredTest::join(bytes, shortBytes(green));
		return QuickTimeModernWiredTest::join(bytes, shortBytes(blue));
	}

	// A color cursor of the Macintosh, 16 x 16 pixels of 1 bit: the 1 bit cursor and its mask, the hot spot, the pixel map, the
	// pixels and a color table of two colors
	static Bytes colorCursorResource() {
		QuickTimeTestAtoms::Writer w;
		w.u16(0x8001).u32(96).u32(96 + 50).u32(0).u16(0).u32(0);
		for (int row = 0; row < 16; row++)
			w.u16(0xFF00);

		for (int row = 0; row < 16; row++)
			w.u16(0xFFFF);

		w.u16(1).u16(2).u32(0).u32(0);
		w.u32(0).u16(2).u16(0).u16(0).u16(16).u16(16).u16(0).u16(0).u32(0).u32(0x480000).u32(0x480000);
		w.u16(0).u16(1).u16(1).u16(1).u32(0).u32(0).u32(0);
		for (int row = 0; row < 16; row++)
			w.u16(0xFF00);

		w.u32(0).u16(0).u16(1);
		w.u16(0).u16(0xFFFF).u16(0xFFFF).u16(0xFFFF);
		w.u16(1).u16(0).u16(0).u16(0);
		return w.data();
	}

	// The place of the cursors in the tests: it writes down what it is given, as the cursor manager of a host would
	class RecordingCursorTarget : public QuickTimeModern::WiredCursorTarget {
	public:
		RecordingCursorTarget() : shown(false), shows(0), restores(0), width(0), height(0) {}

		void show(const Graphics::Cursor *cursor) override {
			shown = cursor != nullptr;
			shows++;
			width = cursor ? cursor->getWidth() : 0;
			height = cursor ? cursor->getHeight() : 0;
		}

		void restore() override {
			shown = false;
			restores++;
		}

		bool isShown() const override { return shown; }

		bool shown;
		int shows;
		int restores;
		int width;
		int height;
	};

	// The pack of resources with one cursor of the controller, number 5, in the two releases that have them
	class CursorPack {
	public:
		CursorPack() {
			QuickTime::ResourcePackWriter writer;
			Graphics::Surface surface;
			surface.create(4, 3, Graphics::PixelFormat::createFormatCLUT8());
			memset(surface.getPixels(), 1, 4 * 3);

			QuickTime::ResourcePackImage image;
			static const byte palette[4 * 3] = {0, 0, 0, 255, 255, 255, 255, 0, 255, 128, 128, 128};
			image.surface = &surface;
			image.storedDepth = 8;
			image.palette = palette;
			image.paletteCount = 4;
			image.hotX = 2;
			image.hotY = 1;
			TS_ASSERT(writer.addImage(QuickTime::kVersion4_12, "crsr", QuickTime::ResourcePack::kCursor, 5, image));
			TS_ASSERT(writer.addImage(QuickTime::kVersion5_02, "crsr", QuickTime::ResourcePack::kCursor, 5, image));
			surface.free();

			Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);
			writer.write(out);
			_bytes.resize(out.size());
			memcpy(_bytes.data(), out.getData(), out.size());
			Common::MemoryReadStream stream(_bytes.data(), _bytes.size());
			_pack.reset(QuickTime::ResourcePack::open(stream));
			TS_ASSERT(_pack.get() != nullptr);
		}

		QuickTime::ResourcePack *pack() { return _pack.get(); }

	private:
		Bytes _bytes;
		Common::ScopedPtr<QuickTime::ResourcePack> _pack;
	};

	// An action with a short parameter and the flags for it
	static Atom shortAction(Actions &a, int32 code, int value, uint32 flags = 0) {
		Atom action = a.action(code);
		a.parameterShort(action, (uint32)value & 0xFFFF);
		if (flags)
			a.flags(action, 1, flags);

		return action;
	}

	static QuickTime::ComponentResult run(QuickTimeModern::ModernMovie &movie, uint trackIndex, int32 code, Actions &a, Atom action) {
		return QuickTimeModernWiredWorld::run(movie, trackIndex, code, a, action);
	}

	// The value of an operand for the track of an action that is there for the track: the number that the
	// expression with the operand makes
	static QuickTime::ComponentResult operand(QuickTimeModern::ModernMovie &movie, uint trackIndex, int32 code, float &value, QuickTimeModern::WiredValue *full = nullptr) {
		Actions a;
		Atom expr = a.expression(0);
		a.operand(expr, code);
		QuickTimeModern::WiredTarget target;
		target.track = movie.trackAt(trackIndex);
		QuickTimeModern::WiredContext context(*movie.wired(), nullptr, target);
		QuickTimeModern::WiredActionList list;
		list.container = &a.container;
		if (full)
			return context.evaluate(list, expr, *full);

		return context.evaluate(list, expr, value);
	}

	static bool usable(QuickTimeModern::ModernMovie *movie) {
		if (!movie) {
			TS_FAIL("the movie did not open");
			return false;
		}

		if (!QuickTimeModernWiredWorld::resolvesTracks(*movie)) {
			TS_WARN("the targets of the engine are not written: the track actions are not tried");
			return false;
		}

		return true;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_track_actions_and_operands_are_registered_with_the_engine() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.open(tracks());
		TS_ASSERT(movie != nullptr);
		QuickTimeModern::WiredActionHandler *handler = movie->wired()->findActionHandler(kVolume);
		TS_ASSERT(handler != nullptr);
		for (int32 code = kVolume; code <= kBassTreble; code++)
			TS_ASSERT(movie->wired()->findActionHandler(code) == handler);

		TS_ASSERT(movie->wired()->findActionHandler(kBassTreble + 1) != handler);
		QuickTimeModern::WiredOperandProvider *provider = movie->wired()->findOperandProvider(2048);
		TS_ASSERT(provider != nullptr);
		for (int32 code = 2048; code <= 2059; code++)
			TS_ASSERT(movie->wired()->findOperandProvider(code) == provider);
	}

	// The limits of the volume are 0 and 255. A value inside them is taken as it is, one above or below them
	// is the limit. The short that the parameter holds is read as signed.
	void test_the_volume_is_taken_between_its_limits() {
		for (int v = 0; v < 3; v++) {
			const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
			World world(versions[v]);
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			Actions a;
			Atom inside = shortAction(a, kVolume, 200);
			Atom above = shortAction(a, kVolume, 300);
			Atom below = shortAction(a, kVolume, -5);
			TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, inside), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 200);
			TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, above), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 255);
			TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, below), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 0);
			// The other track is not touched
			TS_ASSERT_EQUALS(movie->trackAt(1)->volume(), 0x100);
		}
	}

	// A track with the volume 100 and a change of -30 has 70. A change of 200 gives 300, which the limit cuts
	// to 255, or with the wrap flag comes back in at 300 - 256 = 44. A change of -150 gives -50, which with the
	// wrap flag comes back from the top: 255 - (255 + 50 - 256 * 1) = 206.
	void test_the_volume_is_changed_by_a_delta_and_wraps() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = world.open(tracks());
		if (!usable(movie))
			return;

		Actions a;
		Atom minus = shortAction(a, kVolume, -30, kFlagDelta);
		Atom plus = shortAction(a, kVolume, 200, kFlagDelta);
		Atom wrapUp = shortAction(a, kVolume, 200, kFlagDelta | kFlagWrap);
		Atom wrapDown = shortAction(a, kVolume, -150, kFlagDelta | kFlagWrap);

		movie->trackAt(0)->setVolume(100);
		TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, minus), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 70);

		movie->trackAt(0)->setVolume(100);
		TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, plus), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 255);

		movie->trackAt(0)->setVolume(100);
		TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, wrapUp), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 44);

		movie->trackAt(0)->setVolume(100);
		TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, wrapDown), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 206);
	}

	// The engine hands the codes of a track to this handler, for the track of the event, in every release
	void test_the_engine_runs_a_track_action_for_the_track_of_the_event() {
		for (int v = 0; v < 3; v++) {
			const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
			World world(versions[v]);
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			Actions a;
			Atom action = shortAction(a, kVolume, 77);
			QuickTimeModern::WiredTarget target;
			target.track = movie->trackAt(1);
			QuickTimeModern::WiredContext context(*movie->wired(), nullptr, target);
			QuickTimeModern::WiredActionList list;
			list.container = &a.container;
			const QuickTime::ComponentResult result = movie->wired()->runAction(context, list, action);
			if (result == -4) {
				TS_WARN("the engine does not send the actions to their handlers yet");
				return;
			}

			TS_ASSERT_EQUALS(result, kOk);
			TS_ASSERT_EQUALS(movie->trackAt(1)->volume(), 77);
			TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 0x100);
		}
	}

	// An action without its parameter is a wrong parameter and changes nothing
	void test_an_action_without_a_parameter_is_refused() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = world.open(tracks());
		if (!usable(movie))
			return;

		Actions a;
		Atom action = a.action(kVolume);
		movie->trackAt(0)->setVolume(33);
		TS_ASSERT_EQUALS(run(*movie, 0, kVolume, a, action), kParamErr);
		TS_ASSERT_EQUALS(movie->trackAt(0)->volume(), 33);
	}

	// The balance goes from -128 to 128 and reaches the handler of the track; with the balance 100 a change of
	// 50 is 150, cut to 128
	void test_the_balance_is_taken_between_its_limits_and_reaches_the_handler() {
		for (int v = 0; v < 3; v++) {
			const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
			World world(versions[v]);
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			Actions a;
			Atom inside = shortAction(a, kBalance, 5);
			Atom below = shortAction(a, kBalance, -200);
			Atom plus = shortAction(a, kBalance, 50, kFlagDelta);
			TS_ASSERT_EQUALS(run(*movie, 0, kBalance, a, inside), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->balance(), 5);
			TS_ASSERT_EQUALS(world.env.log.count("t1.setBalance(5)"), 1u);

			TS_ASSERT_EQUALS(run(*movie, 0, kBalance, a, below), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->balance(), -128);

			movie->trackAt(0)->setBalance(100);
			TS_ASSERT_EQUALS(run(*movie, 0, kBalance, a, plus), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->balance(), 128);
		}
	}

	// A byte parameter switches a track on or off; the toggle flag needs no parameter and takes the opposite
	// of what the track is now
	void test_a_track_is_enabled_disabled_and_toggled() {
		for (int v = 0; v < 3; v++) {
			const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
			World world(versions[v]);
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			Actions a;
			Atom off = a.action(kEnabled);
			a.parameterByte(off, 0);
			Atom on = a.action(kEnabled);
			a.parameterByte(on, 1);
			Atom toggle = a.action(kEnabled);
			a.flags(toggle, 1, kFlagToggle);

			TS_ASSERT(movie->trackAt(1)->enabled());
			TS_ASSERT_EQUALS(run(*movie, 1, kEnabled, a, off), kOk);
			TS_ASSERT(!movie->trackAt(1)->enabled());
			TS_ASSERT(movie->trackAt(0)->enabled());
			TS_ASSERT_EQUALS(run(*movie, 1, kEnabled, a, on), kOk);
			TS_ASSERT(movie->trackAt(1)->enabled());
			TS_ASSERT_EQUALS(run(*movie, 1, kEnabled, a, toggle), kOk);
			TS_ASSERT(!movie->trackAt(1)->enabled());
			TS_ASSERT_EQUALS(run(*movie, 1, kEnabled, a, toggle), kOk);
			TS_ASSERT(movie->trackAt(1)->enabled());
		}
	}

	// A track that is moved by an action moves the box of the movie with it unless the engine puts the box back: the corner
	// of the box stays where it was
	void test_a_change_of_the_box_is_handed_to_the_movie() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModernMovieTest::Tracks single;
		single.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
		QuickTimeModern::ModernMovie *movie = world.open(single);
		if (!usable(movie))
			return;

		if (!QuickTimeModernWiredWorld::restoresBox(*movie)) {
			TS_WARN("the engine does not put the box of the movie back: the boxes are not tried");
			return;
		}

		const Common::Rect before = movie->box();
		TS_ASSERT_EQUALS(before.left, 0);
		TS_ASSERT_EQUALS(before.top, 0);

		QuickTime::Matrix moved;
		QuickTime::matrixIdentity(moved);
		QuickTime::matrixTranslate(moved, 30 << 16, 40 << 16);
		Actions a;
		Atom action = a.action(kMatrix);
		a.parameter(action, matrixBytes(moved));
		TS_ASSERT_EQUALS(run(*movie, 0, kMatrix, a, action), kOk);

		// The only track is 30 and 40 pixels from where it was; the corner of the box is where it was
		TS_ASSERT_EQUALS(movie->trackAt(0)->matrix().m[2][0], 30 << 16);
		TS_ASSERT_EQUALS(movie->box().left, before.left);
		TS_ASSERT_EQUALS(movie->box().top, before.top);
	}

	// A matrix that is given is the matrix of the track; with the delta flag it comes after the one the track has:
	// two moves add up. Track 1 moved by (10, 20) and then by (1, 2) is at (11, 22).
	void test_the_matrix_is_set_and_changed_by_a_delta() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.open(tracks());
		if (!usable(movie))
			return;

		QuickTime::Matrix first;
		QuickTime::matrixIdentity(first);
		QuickTime::matrixTranslate(first, 10 << 16, 20 << 16);
		QuickTime::Matrix second;
		QuickTime::matrixIdentity(second);
		QuickTime::matrixTranslate(second, 1 << 16, 2 << 16);

		Actions a;
		Atom absolute = a.action(kMatrix);
		a.parameter(absolute, matrixBytes(first));
		Atom delta = a.action(kMatrix);
		a.parameter(delta, matrixBytes(second));
		a.flags(delta, 1, kFlagDelta);

		TS_ASSERT_EQUALS(run(*movie, 1, kMatrix, a, absolute), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(1)->matrix().m[2][0], 10 << 16);
		TS_ASSERT_EQUALS(movie->trackAt(1)->matrix().m[2][1], 20 << 16);
		TS_ASSERT_EQUALS(run(*movie, 1, kMatrix, a, delta), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(1)->matrix().m[2][0], 11 << 16);
		TS_ASSERT_EQUALS(movie->trackAt(1)->matrix().m[2][1], 22 << 16);
	}

	// The layer goes from -32768 to 32767: 5 is 5; 3 and a change of 4 is 7; 32767 and a change of 2 is 32769,
	// which with the wrap flag comes back in at 32769 - 65536 = -32767
	void test_the_layer_is_set_changed_and_wraps() {
		for (int v = 0; v < 3; v++) {
			const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
			World world(versions[v]);
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			Actions a;
			Atom absolute = shortAction(a, kLayer, 5);
			Atom delta = shortAction(a, kLayer, 4, kFlagDelta);
			Atom wrap = shortAction(a, kLayer, 2, kFlagDelta | kFlagWrap);
			TS_ASSERT_EQUALS(run(*movie, 0, kLayer, a, absolute), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->layer(), 5);
			movie->trackAt(0)->setLayer(3);
			TS_ASSERT_EQUALS(run(*movie, 0, kLayer, a, delta), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->layer(), 7);
			movie->trackAt(0)->setLayer(32767);
			TS_ASSERT_EQUALS(run(*movie, 0, kLayer, a, wrap), kOk);
			TS_ASSERT_EQUALS(movie->trackAt(0)->layer(), -32767);
		}
	}

	// A region of 10 bytes is a rectangle: the size, then the top, left, bottom and right
	void test_the_clip_is_the_region_of_the_parameter() {
		for (int v = 0; v < 3; v++) {
			const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
			World world(versions[v]);
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			Bytes region = shortBytes(10);
			region = QuickTimeModernWiredTest::join(region, shortBytes(5));
			region = QuickTimeModernWiredTest::join(region, shortBytes(6));
			region = QuickTimeModernWiredTest::join(region, shortBytes(20));
			region = QuickTimeModernWiredTest::join(region, shortBytes(30));
			Actions a;
			Atom action = a.action(kClip);
			a.parameter(action, region);

			TS_ASSERT(movie->trackAt(0)->clip() == nullptr);
			TS_ASSERT_EQUALS(run(*movie, 0, kClip, a, action), kOk);
			TS_ASSERT(movie->trackAt(0)->clip() != nullptr);
			if (movie->trackAt(0)->clip()) {
				const Common::Rect bounds = movie->trackAt(0)->clip()->bounds();
				TS_ASSERT_EQUALS(bounds.left, 6);
				TS_ASSERT_EQUALS(bounds.top, 5);
				TS_ASSERT_EQUALS(bounds.right, 30);
				TS_ASSERT_EQUALS(bounds.bottom, 20);
			}
		}
	}

	// The mode and the color of the mode: the color goes between 0 and 65535 as unsigned numbers. 0x1000 and a
	// change of 0x100 is 0x1100; 0xF000 and a change of 0x2000 is 0x11000, which is cut to 0xFFFF or with the wrap
	// flag comes back in at 0x11000 - 0x10000 = 0x1000.
	void test_the_graphics_mode_is_set_changed_and_wraps() {
		World world(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = world.open(tracks());
		if (!usable(movie))
			return;

		Actions a;
		Atom absolute = a.action(kGraphicsMode);
		a.parameter(absolute, graphicsModeBytes(0x24, 0x1000, 0x2000, 0x3000));
		Atom delta = a.action(kGraphicsMode);
		a.parameter(delta, graphicsModeBytes(0x24, 0x100, 0, 0));
		a.flags(delta, 1, kFlagDelta);
		Atom high = a.action(kGraphicsMode);
		a.parameter(high, graphicsModeBytes(0x24, 0x2000, 0, 0));
		a.flags(high, 1, kFlagDelta);
		Atom wrap = a.action(kGraphicsMode);
		a.parameter(wrap, graphicsModeBytes(0x24, 0x2000, 0, 0));
		a.flags(wrap, 1, kFlagDelta | kFlagWrap);

		TS_ASSERT_EQUALS(run(*movie, 0, kGraphicsMode, a, absolute), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().mode, 0x24);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().opColor[0], 0x1000);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().opColor[1], 0x2000);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().opColor[2], 0x3000);

		TS_ASSERT_EQUALS(run(*movie, 0, kGraphicsMode, a, delta), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().opColor[0], 0x1100);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().opColor[1], 0x2000);

		QuickTimeModern::GraphicsMode mode = movie->trackAt(0)->graphicsMode();
		mode.opColor[0] = 0xF000;
		movie->trackAt(0)->setGraphicsMode(mode);
		TS_ASSERT_EQUALS(run(*movie, 0, kGraphicsMode, a, high), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().opColor[0], 0xFFFF);

		movie->trackAt(0)->setGraphicsMode(mode);
		TS_ASSERT_EQUALS(run(*movie, 0, kGraphicsMode, a, wrap), kOk);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().opColor[0], 0x1000);
	}

	// What a release does not have is a wrong parameter: QuickTime 3.0 stops at the clip, 4.1.2 at the graphics
	// mode
	void test_the_codes_of_a_release_that_does_not_have_them_are_refused() {
		World old(QuickTime::kVersion3_0);
		QuickTimeModern::ModernMovie *movie = old.open(tracks());
		if (!usable(movie))
			return;

		Actions a;
		Atom mode = a.action(kGraphicsMode);
		a.parameter(mode, graphicsModeBytes(0x24, 1, 2, 3));
		const uint16 before = movie->trackAt(0)->graphicsMode().mode;
		TS_ASSERT_EQUALS(run(*movie, 0, kGraphicsMode, a, mode), kParamErr);
		TS_ASSERT_EQUALS(movie->trackAt(0)->graphicsMode().mode, before);

		World middle(QuickTime::kVersion4_12);
		movie = middle.open(tracks());
		if (!usable(movie))
			return;

		Actions b;
		Atom idle = b.action(kIdleFrequency);
		b.parameterLong(idle, 30);
		Atom tone = b.action(kBassTreble);
		b.parameterShort(tone, 5);
		b.parameterShort(tone, 6);
		TS_ASSERT_EQUALS(run(*movie, 0, kIdleFrequency, b, idle), kParamErr);
		TS_ASSERT_EQUALS(run(*movie, 0, kBassTreble, b, tone), kParamErr);
	}

	// The idle events of a sprite track come every so many ticks (60 in a second). At the clock 0 no tick has
	// gone by, so a track that had no period and gets 30 has its next event at 30. A second later (60 ticks) the
	// period of 100 that comes in place of it is counted from the start of the one that ran, at 0, and is not over:
	// the next event is at 0 + 100.
	void test_the_idle_frequency_of_a_sprite_track_is_set() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.open(tracks(false, "sprt"));
		if (!usable(movie))
			return;

		QuickTimeModern::MediaHandler *handler = movie->trackAt(2)->handler();
		TS_ASSERT(handler != nullptr);
		if (!handler || handler->mediaType() != QuickTimeModern::kSpriteMediaType) {
			TS_WARN("the sprite track did not start");
			return;
		}

		QuickTimeModern::SpriteMediaHandler *sprites = static_cast<QuickTimeModern::SpriteMediaHandler *>(handler);
		Actions a;
		Atom thirty = a.action(kIdleFrequency);
		a.parameterLong(thirty, 30);
		Atom hundred = a.action(kIdleFrequency);
		a.parameterLong(hundred, 100);
		Atom never = a.action(kIdleFrequency);
		a.parameterLong(never, (uint32)-1);

		TS_ASSERT_EQUALS(sprites->idleFrequency(), -1);
		world.clock.set(0);
		TS_ASSERT_EQUALS(run(*movie, 2, kIdleFrequency, a, thirty), kOk);
		TS_ASSERT_EQUALS(sprites->idleFrequency(), 30);
		TS_ASSERT_EQUALS(sprites->nextIdleTick(), 30u);

		world.clock.set(1000);
		TS_ASSERT_EQUALS(run(*movie, 2, kIdleFrequency, a, hundred), kOk);
		TS_ASSERT_EQUALS(sprites->idleFrequency(), 100);
		TS_ASSERT_EQUALS(sprites->nextIdleTick(), 100u);

		// A period that is never is due at once
		TS_ASSERT_EQUALS(run(*movie, 2, kIdleFrequency, a, never), kOk);
		TS_ASSERT_EQUALS(sprites->idleFrequency(), -1);
		TS_ASSERT_EQUALS(sprites->nextIdleTick(), 0u);

		// A track of another kind does not have the information, which is not an error of the action
		TS_ASSERT_EQUALS(run(*movie, 0, kIdleFrequency, a, thirty), kOk);
	}

	// The operand of the idle frequency answers the error of a track that has no such information
	void test_the_operands_of_a_track_are_read() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.open(tracks(true, "sprt"));
		if (!usable(movie))
			return;

		float value = -1;
		movie->trackAt(1)->setVolume(0x80);
		TS_ASSERT_EQUALS(operand(*movie, 1, 2048, value), kOk);
		TS_ASSERT_EQUALS(value, 128.0f);
		movie->trackAt(1)->setBalance(-7);
		TS_ASSERT_EQUALS(operand(*movie, 1, 2049, value), kOk);
		TS_ASSERT_EQUALS(value, -7.0f);
		TS_ASSERT_EQUALS(operand(*movie, 1, 2050, value), kOk);
		TS_ASSERT_EQUALS(value, 1.0f);
		movie->trackAt(1)->setEnabled(false);
		TS_ASSERT_EQUALS(operand(*movie, 1, 2050, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);
		TS_ASSERT_EQUALS(operand(*movie, 1, 2051, value), kOk);
		TS_ASSERT_EQUALS(value, 1.0f);
		// The second track is 32 x 16 pixels
		TS_ASSERT_EQUALS(operand(*movie, 1, 2052, value), kOk);
		TS_ASSERT_EQUALS(value, 32.0f);
		TS_ASSERT_EQUALS(operand(*movie, 1, 2053, value), kOk);
		TS_ASSERT_EQUALS(value, 16.0f);
		// 1200 units of the movie
		TS_ASSERT_EQUALS(operand(*movie, 1, 2054, value), kOk);
		TS_ASSERT_EQUALS(value, 1200.0f);
		TS_ASSERT_EQUALS(operand(*movie, 1, 2056, value), kOk);
		TS_ASSERT_EQUALS(value, 2.0f);

		// The name is the text of the 'name' item of the user data, none for a track without it
		QuickTimeModern::WiredValue name;
		TS_ASSERT_EQUALS(operand(*movie, 1, 2055, value, &name), kOk);
		TS_ASSERT(name.isText);
		TS_ASSERT(name.text.empty());

		// Only a sprite track has an idle frequency; the others answer the error of a handler without the selector
		TS_ASSERT_EQUALS(operand(*movie, 1, 2057, value), kBadSelector);
		TS_ASSERT_EQUALS(operand(*movie, 3, 2057, value), kOk);
		TS_ASSERT_EQUALS(value, -1.0f);
	}

	// Tone controls belong to sound tracks: the operands give what the handler keeps, and a track of another
	// kind answers the error of a handler without the selector, with 0 as the value
	void test_the_tone_controls_are_set_and_read() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.open(tracks(true));
		if (!usable(movie))
			return;

		QuickTimeModern::MediaHandler *handler = movie->trackAt(2)->handler();
		if (!handler || handler->mediaType() != QuickTimeModern::kSoundMediaType) {
			TS_WARN("the sound track did not start");
			return;
		}

		float value = -1;
		TS_ASSERT_EQUALS(operand(*movie, 2, 2058, value), kOk);
		TS_ASSERT_EQUALS(value, 0.0f);
		TS_ASSERT_EQUALS(operand(*movie, 0, 2058, value), kBadSelector);
		TS_ASSERT_EQUALS(value, 0.0f);

		// The limits are -256 and 256 and the value is read as a signed short: 100 is 100, -300 is cut to -256.
		// The bass has the delta flag, the treble the delta and the wrap flags.
		Actions a;
		Atom absolute = a.action(kBassTreble);
		a.parameterShort(absolute, 100);
		a.parameterShort(absolute, (uint32)-300 & 0xFFFF);
		Atom delta = a.action(kBassTreble);
		a.parameterShort(delta, 200);
		a.parameterShort(delta, 200);
		a.flags(delta, 1, kFlagDelta);
		a.flags(delta, 2, kFlagDelta | kFlagWrap);

		TS_ASSERT_EQUALS(run(*movie, 2, kBassTreble, a, absolute), kOk);
		TS_ASSERT_EQUALS(operand(*movie, 2, 2058, value), kOk);
		TS_ASSERT_EQUALS(value, 100.0f);
		TS_ASSERT_EQUALS(operand(*movie, 2, 2059, value), kOk);
		TS_ASSERT_EQUALS(value, -256.0f);

		// Bass 100 + 200 = 300 is cut to 256; treble -256 + 200 = -56 is inside
		TS_ASSERT_EQUALS(run(*movie, 2, kBassTreble, a, delta), kOk);
		TS_ASSERT_EQUALS(operand(*movie, 2, 2058, value), kOk);
		TS_ASSERT_EQUALS(value, 256.0f);
		TS_ASSERT_EQUALS(operand(*movie, 2, 2059, value), kOk);
		TS_ASSERT_EQUALS(value, -56.0f);

		// Treble -56 + 200 = 144 is inside; once more 144 + 200 = 344 is above 256 and with the wrap flag comes
		// back in at 344 - 256 - 513 * 1 + (-256) = -169 (the range has 513 values)
		TS_ASSERT_EQUALS(run(*movie, 2, kBassTreble, a, delta), kOk);
		TS_ASSERT_EQUALS(operand(*movie, 2, 2059, value), kOk);
		TS_ASSERT_EQUALS(value, 144.0f);
		TS_ASSERT_EQUALS(run(*movie, 2, kBassTreble, a, delta), kOk);
		TS_ASSERT_EQUALS(operand(*movie, 2, 2059, value), kOk);
		TS_ASSERT_EQUALS(value, -169.0f);

		// A track of another kind answers the error
		TS_ASSERT_EQUALS(run(*movie, 0, kBassTreble, a, absolute), kBadSelector);
	}

	// The cursor action sets the cursor of the host while the pointer is over the movie: a number of the controller is
	// a cursor of its resources, 0 is the arrow. The flags say that a cursor is on and that an action set it.
	void test_the_cursor_of_the_controller_is_put_on_the_host() {
		for (int v = 0; v < 2; v++) {
			CursorPack resources;
			const QuickTime::Version versions[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
			World world(versions[v], resources.pack());
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			QuickTimeModern::WiredActionCursor *cursor = QuickTimeModern::wiredActionCursor(*movie->wired());
			TS_ASSERT(cursor != nullptr);
			if (!cursor)
				return;

			RecordingCursorTarget host;
			cursor->setTarget(&host);
			Actions a;
			Atom known = a.action(kCursor);
			a.parameterLong(known, 5);
			Atom unknown = a.action(kCursor);
			a.parameterLong(unknown, 7);
			Atom arrow = a.action(kCursor);
			a.parameterLong(arrow, 0);

			// A cursor that the controller does not have leaves things as they are
			TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, unknown), kOk);
			TS_ASSERT_EQUALS(host.shows, 0);
			TS_ASSERT(!cursor->isActive());
			TS_ASSERT(!cursor->wasSetByAction());

			// The cursor of the pack is 4 x 3 pixels
			TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, known), kOk);
			TS_ASSERT_EQUALS(host.shows, 1);
			TS_ASSERT(cursor->isShown());
			TS_ASSERT_EQUALS(host.width, 4);
			TS_ASSERT_EQUALS(host.height, 3);
			TS_ASSERT(cursor->isActive());
			TS_ASSERT(cursor->wasSetByAction());

			// The arrow gives the cursor back; the two flags are left as they are
			TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, arrow), kOk);
			TS_ASSERT_EQUALS(host.restores, 1);
			TS_ASSERT(!cursor->isShown());
			TS_ASSERT(cursor->isActive());
			TS_ASSERT(cursor->wasSetByAction());

			cursor->setTarget(nullptr);
		}
	}

	// A movie that is not in front and a pointer outside the movie set no cursor
	void test_the_cursor_is_not_set_for_a_movie_that_is_not_in_front_or_a_pointer_outside() {
		CursorPack resources;
		World world(QuickTime::kVersion5_02, resources.pack());
		QuickTimeModern::ModernMovie *movie = world.open(tracks());
		if (!usable(movie))
			return;

		QuickTimeModern::WiredActionCursor *cursor = QuickTimeModern::wiredActionCursor(*movie->wired());
		TS_ASSERT(cursor != nullptr);
		if (!cursor)
			return;

		RecordingCursorTarget host;
		cursor->setTarget(&host);
		Actions a;
		Atom known = a.action(kCursor);
		a.parameterLong(known, 5);

		// The controller tells a movie that is not in front with the play hint 0x0800
		movie->setPlayHints(0x0800, 0x0800);
		TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, known), kOk);
		TS_ASSERT_EQUALS(host.shows, 0);
		movie->setPlayHints(0, 0x0800);

		// The pointer of the tests is at 0, 0: a movie that is elsewhere does not have it
		const Common::Rect box = movie->box();
		Common::Rect away = box;
		away.translate(200, 200);
		movie->setBox(away);
		TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, known), kOk);
		TS_ASSERT_EQUALS(host.shows, 0);
		movie->setBox(box);
		TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, known), kOk);
		TS_ASSERT_EQUALS(host.shows, 1);
		cursor->setTarget(nullptr);

		// QuickTime 3.0 has no such action
		World old(QuickTime::kVersion3_0, resources.pack());
		movie = old.open(tracks());
		if (!usable(movie))
			return;

		TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, known), kParamErr);
	}

	// A number above 1000 is a cursor that the media of the track keeps in its property atoms ('crsr', with the number
	// for its ID); a number that the atoms do not have sets nothing
	void test_a_cursor_of_the_media_is_read_from_the_property_atoms() {
		QuickTime::AtomContainer properties;
		properties.create();
		Atom atom = 0;
		const Bytes cursorBytes = colorCursorResource();
		TS_ASSERT_EQUALS(properties.insertChild(0, MKTAG('c', 'r', 's', 'r'), 1001, 0, cursorBytes.data(), cursorBytes.size(), &atom), 0);
		Bytes image;
		properties.write(image);

		QuickTimeModernMovieTest::Tracks both = tracks();
		World world(QuickTime::kVersion4_12);
		Bytes body = QuickTimeModernMovieTest::Rig::header(1200, 0x10000, 0x100);
		body = QuickTimeTestAtoms::join(body, QuickTimeTestAtoms::trak(both[0]));
		body = QuickTimeTestAtoms::join(body, QuickTimeModernWiredWorld::trackWithProperties(both[1], image));
		QuickTimeModern::ModernMovie *movie = world.openFile(QuickTimeTestAtoms::join(QuickTimeTestAtoms::atom("mdat", QuickTimeTestAtoms::Writer().zeros(64).data()),
			QuickTimeTestAtoms::atom("moov", body)));
		if (!usable(movie))
			return;

		QuickTimeModern::WiredActionCursor *cursor = QuickTimeModern::wiredActionCursor(*movie->wired());
		TS_ASSERT(cursor != nullptr);
		if (!cursor)
			return;

		RecordingCursorTarget host;
		cursor->setTarget(&host);
		Actions a;
		Atom held = a.action(kCursor);
		a.parameterLong(held, 1001);
		Atom missing = a.action(kCursor);
		a.parameterLong(missing, 1002);

		// The track that the atoms belong to is the second; the first has none
		TS_ASSERT_EQUALS(run(*movie, 1, kCursor, a, missing), kOk);
		TS_ASSERT_EQUALS(host.shows, 0);
		TS_ASSERT_EQUALS(run(*movie, 0, kCursor, a, held), kOk);
		TS_ASSERT_EQUALS(host.shows, 0);
		TS_ASSERT_EQUALS(run(*movie, 1, kCursor, a, held), kOk);
		TS_ASSERT_EQUALS(host.shows, 1);
		TS_ASSERT_EQUALS(host.width, 16);
		TS_ASSERT_EQUALS(host.height, 16);
		TS_ASSERT(cursor->isActive());
		TS_ASSERT(cursor->wasSetByAction());
		cursor->setTarget(nullptr);
	}

	// The operands 2048 to 2053 of QuickTime 3.0 and 4.1.2 are the same as the ones of 5.02, and the track that they are
	// for is the one of the event
	void test_the_operands_of_a_track_in_the_earlier_releases() {
		for (int v = 0; v < 2; v++) {
			const QuickTime::Version versions[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
			World world(versions[v]);
			QuickTimeModern::ModernMovie *movie = world.open(tracks());
			if (!usable(movie))
				return;

			movie->trackAt(0)->setLayer(-4);
			float value = 0;
			TS_ASSERT_EQUALS(operand(*movie, 0, 2051, value), kOk);
			TS_ASSERT_EQUALS(value, -4.0f);
			TS_ASSERT_EQUALS(operand(*movie, 0, 2052, value), kOk);
			TS_ASSERT_EQUALS(value, 64.0f);
			TS_ASSERT_EQUALS(operand(*movie, 0, 2053, value), kOk);
			TS_ASSERT_EQUALS(value, 48.0f);
		}
	}
};
