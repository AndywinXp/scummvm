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

#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/errors.h"

// The variables that a key sample starts the track with.

class QuickTimeModernSpriteVariablesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSpriteTest::Bytes Bytes;
	typedef QuickTimeModernSpriteTest::SpriteSpec Sprite;
	typedef QuickTimeModernSpriteTest::HandlerRig Rig;

	enum { kOk = 0, kParamErr = -50, kCannotFind = -2101 };

	static const uint kVersions = 3;

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[kVersions] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

	// The key sample: the atoms that the shared data holds and one sprite
	static Bytes keySampleWith(const Common::Array<Bytes> &shared, const Sprite &sprite) {
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> root;
		root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
		root.push_back(sprite.atom());
		return container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
	}

	static Common::Array<uint32> firstIsKey() {
		Common::Array<uint32> keys;
		keys.push_back(0);
		return keys;
	}

	static Bytes text(const char *value, bool terminated) {
		Bytes bytes;
		for (const char *c = value; *c; c++)
			bytes.push_back((byte)*c);

		if (terminated)
			bytes.push_back(0);

		return bytes;
	}

	static Bytes floatBytes(float value) {
		uint32 bits;
		memcpy(&bits, &value, sizeof(bits));
		return QuickTimeModernSpriteTest::bytes32(bits);
	}

	// The variables atom: a text, a number, an empty text and a text that the data does not end
	static Common::Array<Bytes> variables() {
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> atoms;
		atoms.push_back(leaf(MKTAG('s', 't', 'r', 'v'), 1, text("hello", true)));
		atoms.push_back(leaf(MKTAG('f', 'l', 'o', 'v'), 2, floatBytes(2.5f)));
		atoms.push_back(leaf(MKTAG('s', 't', 'r', 'v'), 3, Bytes()));
		atoms.push_back(leaf(MKTAG('s', 't', 'r', 'v'), 4, text("open", false)));
		atoms.push_back(leaf(MKTAG('f', 'l', 'o', 'v'), 5, Bytes(2, 0)));

		Common::Array<Bytes> shared;
		shared.push_back(node(MKTAG('v', 'a', 'r', 's'), 1, atoms));
		return shared;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_variables_of_the_key_sample_start_the_track_from_4_1_2_on() {
		Common::Array<Bytes> samples;
		samples.push_back(keySampleWith(variables(), Sprite(1)));

		for (uint i = 1; i < kVersions; i++) {
			Rig rig(version(i), samples, firstIsKey());
			rig.task(0);

			bool isText = false;
			Common::String value;
			TS_ASSERT_EQUALS(rig.handler->actionVariableText(1, isText, value), kOk);
			TS_ASSERT(isText);
			TS_ASSERT_EQUALS(value, "hello");

			float number = 0;
			TS_ASSERT_EQUALS(rig.handler->actionVariable(2, number), kOk);
			TS_ASSERT_EQUALS(number, 2.5f);
			TS_ASSERT_EQUALS(rig.handler->actionVariableText(2, isText, value), kOk);
			TS_ASSERT(!isText);

			TS_ASSERT_EQUALS(rig.handler->actionVariableText(3, isText, value), kOk);
			TS_ASSERT(isText);
			TS_ASSERT_EQUALS(value, "");

			TS_ASSERT_EQUALS(rig.handler->actionVariableText(4, isText, value), kOk);
			TS_ASSERT_EQUALS(value, "open");

			// a number that is not four bytes long is not a variable
			TS_ASSERT_EQUALS(rig.handler->actionVariable(5, number), kCannotFind);
			TS_ASSERT_EQUALS(rig.handler->actionVariable(6, number), kCannotFind);
		}
	}

	void test_the_variables_of_the_key_sample_are_not_read_by_3_0() {
		Common::Array<Bytes> samples;
		samples.push_back(keySampleWith(variables(), Sprite(1)));

		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.task(0);

		// no variable was ever set: any number asked is 0, and no error
		float number = 9;
		TS_ASSERT_EQUALS(rig.handler->actionVariable(2, number), kOk);
		TS_ASSERT_EQUALS(number, 0.0f);
	}

	void test_a_variable_that_the_actions_set_stays_over_the_next_key_sample() {
		Common::Array<Bytes> samples;
		samples.push_back(keySampleWith(variables(), Sprite(1)));
		samples.push_back(keySampleWith(variables(), Sprite(1)));
		Common::Array<uint32> keys;
		keys.push_back(0);
		keys.push_back(1);

		Rig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);
		rig.handler->setActionVariable(2, 7.0f);
		rig.task(10);

		// the key sample gives the numbers its values again
		float number = 0;
		TS_ASSERT_EQUALS(rig.handler->actionVariable(2, number), kOk);
		TS_ASSERT_EQUALS(number, 2.5f);
	}
};
