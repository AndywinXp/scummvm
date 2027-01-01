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

// The two kinds of input that a text track of QuickTime 5 takes besides the ones of every track:
// sixteen bytes and a 16 bit number. The text keeps them and is shown again; the older releases
// do not know them.

class QuickTimeModernTextInputsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::HandlerRig Rig;

	bool _systemInstalled;

	static void put32(Common::Array<byte> &out, uint32 value) {
		out.push_back((byte)(value >> 24));
		out.push_back((byte)(value >> 16));
		out.push_back((byte)(value >> 8));
		out.push_back((byte)value);
	}

	// An atom of a container as the input maps of a movie have it: size, type, id, two shorts of
	// flags and child count, a long of zero, the data, the children.
	static Common::Array<byte> atom(uint32 type, uint32 id, const Common::Array<byte> &data, const Common::Array<byte> &children, uint childCount) {
		Common::Array<byte> out;
		put32(out, 20 + data.size() + children.size());
		put32(out, type);
		put32(out, id);
		out.push_back(0);
		out.push_back(0);
		out.push_back(0);
		out.push_back((byte)childCount);
		put32(out, 0);
		for (uint i = 0; i < data.size(); i++)
			out.push_back(data[i]);

		for (uint i = 0; i < children.size(); i++)
			out.push_back(children[i]);

		return out;
	}

	// The input map with one input (number 1) of a type
	static Common::Array<byte> inputMapOf(uint32 inputType) {
		Common::Array<byte> typeData;
		put32(typeData, inputType);

		const Common::Array<byte> none;
		const Common::Array<byte> type = atom(MKTAG('\0', '\0', 't', 'y'), 1, typeData, none, 0);
		const Common::Array<byte> input = atom(MKTAG('\0', '\0', 'i', 'n'), 1, none, type, 1);
		const Common::Array<byte> root = atom(MKTAG('s', 'e', 'a', 'n'), 1, none, input, 1);

		Common::Array<byte> map;
		for (uint i = 0; i < 12; i++)
			map.push_back(0);

		for (uint i = 0; i < root.size(); i++)
			map.push_back(root[i]);

		return map;
	}

	static Common::Array<QuickTimeModernTextTest::SampleSpec> oneText() {
		using namespace QuickTimeModernTextTest;
		return samplesOf(SampleSpec(sampleOf("HELLO"), 2400));
	}

public:
	QuickTimeModernTextInputsTestSuite() : _systemInstalled(false) {}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		_systemInstalled = true;
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
	}

	void test_the_sixteen_bytes_of_a_modifier_are_kept_and_the_text_is_drawn_again() {
		Rig rig(QuickTime::kVersion5_02, QuickTimeModernTextTest::oneDescription(), oneText());
		rig.host._track.media.inputMap = inputMapOf(32);
		rig.seekTo(0);
		rig.play();
		rig.task(100);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));

		byte bytes[16];
		for (uint i = 0; i < sizeof(bytes); i++)
			bytes[i] = (byte)(i + 1);

		TS_ASSERT(rig.handler->extraSource() == nullptr);
		TS_ASSERT_EQUALS(rig.handler->setInputData(1, bytes, sizeof(bytes)), QuickTime::kNoErr);
		TS_ASSERT(rig.handler->extraSource() != nullptr);
		TS_ASSERT_EQUALS(memcmp(rig.handler->extraSource(), bytes, sizeof(bytes)), 0);

		rig.task(100);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
	}

	void test_the_number_of_a_modifier_is_kept_and_the_text_is_drawn_again() {
		Rig rig(QuickTime::kVersion5_02, QuickTimeModernTextTest::oneDescription(), oneText());
		rig.host._track.media.inputMap = inputMapOf(33);
		rig.seekTo(0);
		rig.play();
		rig.task(100);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));

		const byte value[2] = {0x01, 0x02};
		int16 expected;
		memcpy(&expected, value, sizeof(expected));
		TS_ASSERT_EQUALS(rig.handler->setInputData(1, value, sizeof(value)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.handler->extraValue(), expected);

		rig.task(100);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
	}

	void test_an_input_of_another_size_is_not_kept() {
		Rig rig(QuickTime::kVersion5_02, QuickTimeModernTextTest::oneDescription(), oneText());
		rig.host._track.media.inputMap = inputMapOf(32);
		rig.seekTo(0);

		const byte bytes[8] = {1, 2, 3, 4, 5, 6, 7, 8};
		TS_ASSERT_EQUALS(rig.handler->setInputData(1, bytes, sizeof(bytes)), QuickTime::kNoErr);
		TS_ASSERT(rig.handler->extraSource() == nullptr);
	}

	void test_the_older_releases_do_not_keep_them() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			Rig rig(versions[i], QuickTimeModernTextTest::oneDescription(), oneText());
			rig.host._track.media.inputMap = inputMapOf(32);
			rig.seekTo(0);
			rig.play();
			rig.task(100);

			byte bytes[16] = {0};
			TS_ASSERT_EQUALS(rig.handler->setInputData(1, bytes, sizeof(bytes)), QuickTime::kNoErr);
			TS_ASSERT(rig.handler->extraSource() == nullptr);

			rig.task(100);
			TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		}
	}
};
