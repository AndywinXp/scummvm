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

#include "test/video/quicktime/modern_tween_support.h"
#include "test/video/quicktime/modern_tween_vectors.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/tween_core.h"

// The tweens, against the output of QuickTime: a few scenarios are written out in
// modern_tween_vectors.h, and all of them (the kinds of value, lists, rotations, products of
// matrices, sequences of entries, time bent by another tween, damaged atoms, in the three releases)
// are in the files of the folder that QUICKTIME_MTWEEN_REFS names.

class QuickTimeModernTweenTestSuite : public CxxTest::TestSuite {
	typedef QuickTime::AtomContainer Container;
	typedef QuickTimeModern::Tween Tween;
	typedef QuickTimeModern::TweenOutput TweenOutput;
	typedef QuickTimeModernTweenTest::AtomBuilder AtomBuilder;
	typedef QuickTimeModernTweenTest::Bytes Bytes;

	QuickTimeModernTweenTest::System *_system;

public:
	void setUp() { _system = new QuickTimeModernTweenTest::System(); }
	void tearDown() { delete _system; }

private:
	static Common::String hexOf(const byte *data, uint size) {
		Common::String text;
		for (uint i = 0; i < size; i++)
			text += Common::String::format("%02x", data[i]);

		return text;
	}

	// QuickTime answers from bytes that are not in the atom when the data is shorter than the kind
	// of value needs, and QuickTime 3.0 puts into a product of matrices the bytes of a tween that
	// made no matrix: nothing to compare with
	static bool readsPastTheData(const Common::String &name, QuickTime::Version version) {
		return name == "short_data" || name == "short_matrix" || (name == "mulm_with_short" && version == QuickTime::kVersion3_0);
	}

	// Ask a tween at a time and say what is wrong with the answer, when something is
	static Common::String compareAnswer(Tween &tween, int time, int error, int size, const Common::String &bytes) {
		TweenOutput output;
		const QuickTime::ComponentResult made = tween.doTween(time, output);
		const bool same = made == error && (size < 0 ? output.isEmpty() : (int)output.size() == size && hexOf(output.data(), output.size()) == bytes);
		if (same)
			return Common::String();

		return Common::String::format("at %d: error %d, %u bytes %s; expected error %d, %d bytes %s", time, (int)made, output.size(),
			hexOf(output.data(), output.size()).c_str(), error, size, bytes.c_str());
	}

	// One file of QuickTime: every scenario's tween is set up and asked in the order of the file
	void compareFile(const Common::String &path, QuickTime::Version version) {
		const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(path);
		TS_ASSERT(lines.size() > 100);

		Common::String name;
		Container container;
		Common::ScopedPtr<Tween> tween;
		int index = 1;
		int32 maxTime = 0;
		uint failures = 0;

		for (uint i = 0; i < lines.size(); i++) {
			const Common::Array<Common::String> fields = QuickTimeModernTweenTest::splitFields(lines[i]);
			if (fields[0] == "S") {
				name = fields[1];
				tween.reset();
			} else if (fields[0] == "C") {
				const Common::Array<byte> bytes = QuickTimeModernTweenTest::hexBytes(fields[1]);
				TS_ASSERT(container.load(bytes.data(), bytes.size()));
			} else if (fields[0] == "T") {
				index = atoi(fields[1].c_str());
				maxTime = atoi(fields[2].c_str());
			} else if (fields[0] == "N") {
				// The tween was made (0) or refused with an error; it is the same here
				tween.reset(new Tween(container, version));
				const bool made = tween->init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), index), maxTime) == QuickTime::kNoErr;
				if (made != (atoi(fields[1].c_str()) == 0) && failures++ < 6)
					TS_FAIL(Common::String::format("%s, release %d: the tween was %s", name.c_str(), (int)version, made ? "made" : "refused").c_str());

				if (!made)
					tween.reset();
			} else if (fields[0] == "R" && tween && !readsPastTheData(name, version)) {
				const Common::String difference = compareAnswer(*tween, atoi(fields[1].c_str()), atoi(fields[2].c_str()), atoi(fields[3].c_str()),
					fields.size() > 4 ? fields[4] : Common::String());
				if (!difference.empty() && failures++ < 6)
					TS_FAIL(Common::String::format("%s, release %d, %s", name.c_str(), (int)version, difference.c_str()).c_str());
			}
		}

		TS_ASSERT_EQUALS(failures, 0u);
	}

public:
	// The percent of the way of a tween: the quotient of the time that has passed by the duration,
	// a 16.16 number whose last four bits are clear
	void testPercent() {
		using QuickTimeModern::tweenPercent;
		TS_ASSERT_EQUALS(tweenPercent(-1, 100), 0);
		TS_ASSERT_EQUALS(tweenPercent(0, 100), 0);
		TS_ASSERT_EQUALS(tweenPercent(1, 3), 0x5550);
		TS_ASSERT_EQUALS(tweenPercent(2, 3), 0xAAA0);
		TS_ASSERT_EQUALS(tweenPercent(5, 7), 0xB6D0);
		TS_ASSERT_EQUALS(tweenPercent(7, 7), 0x10000);
		TS_ASSERT_EQUALS(tweenPercent(8, 7), 0x10000);
		TS_ASSERT_EQUALS(tweenPercent(0, 0), 0x10000);
		TS_ASSERT_EQUALS(tweenPercent(-5, 0), 0);
	}

	// The scenarios that are written out, in the three releases (QuickTime gives the same answers
	// for them)
	void testScenariosOfQuickTime() {
		using namespace QuickTimeModernTweenVectors;
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			const QuickTime::Version version = versions[v];
			for (uint s = 0; s < ARRAYSIZE(kScenarios); s++) {
				const Scenario &scenario = kScenarios[s];
				const Common::Array<byte> bytes = QuickTimeModernTweenTest::hexBytes(scenario.container);
				Container container;
				TS_ASSERT(container.load(bytes.data(), bytes.size()));
				Tween tween(container, version);
				TS_ASSERT_EQUALS(tween.init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), scenario.index), scenario.maxTime), QuickTime::kNoErr);

				for (int a = 0; a < scenario.answerCount; a++) {
					const Common::String difference = compareAnswer(tween, scenario.answers[a].time, 0, scenario.answers[a].size, scenario.answers[a].bytes);
					TSM_ASSERT(Common::String::format("%s: %s", scenario.name, difference.c_str()).c_str(), difference.empty());
				}
			}
		}
	}

	void testAllScenariosOfQuickTime() {
		const Common::String folder = QuickTimeModernTweenTest::refsFolder();
		if (folder.empty())
			return;

		compareFile(folder + "/tweens_3.txt", QuickTime::kVersion3_0);
		compareFile(folder + "/tweens_4.txt", QuickTime::kVersion4_12);
		compareFile(folder + "/tweens_5.txt", QuickTime::kVersion5_02);
	}

	// A floating point value: the releases before 4.1.2 turn the numbers into whole numbers before
	// they interpolate; the later ones interpolate the numbers
	void testFloatValues() {
		Bytes data;
		data.u32(0x3F800000).u32(0x42C80000);   // 1.0 and 100.0
		Common::Array<AtomBuilder> atoms;
		AtomBuilder twen("twen", 1);
		twen.child(AtomBuilder("twnt", 1).data(Bytes().u32(10))).child(AtomBuilder("twdu", 1).data(Bytes().u32(100))).child(AtomBuilder("data", 1).data(data));
		atoms.push_back(twen);
		const Common::Array<byte> bytes = QuickTimeModernTweenTest::makeContainer(atoms);
		Container container;
		TS_ASSERT(container.load(bytes.data(), bytes.size()));

		const QuickTime::Version old = QuickTime::kVersion3_0;
		const QuickTime::Version now = QuickTime::kVersion4_12;
		Tween first(container, old);
		Tween second(container, now);
		TS_ASSERT_EQUALS(first.init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), 1), 0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(second.init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), 1), 0), QuickTime::kNoErr);

		TweenOutput output;
		TS_ASSERT_EQUALS(first.doTween(50, output), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(output.size(), 4u);
		float number = 1.0f;
		memcpy(&number, output.data(), 4);
		TS_ASSERT_EQUALS(number, 0.0f);

		TS_ASSERT_EQUALS(second.doTween(50, output), QuickTime::kNoErr);
		memcpy(&number, output.data(), 4);
		TS_ASSERT_DELTA(number, 50.5f, 0.001f);
	}

	// A tween with no kind of value, no data or a kind that is not made
	void testDamagedAndUnsupportedTweens() {
		const QuickTime::Version version = QuickTime::kVersion3_0;

		Common::Array<AtomBuilder> atoms;
		AtomBuilder noType("twen", 1);
		noType.child(AtomBuilder("twdu", 1).data(Bytes().u32(10))).child(AtomBuilder("data", 1).data(Bytes().u32(1).u32(2)));
		atoms.push_back(noType);

		// A short tween whose data atom is missing: the tween is made, and the value cannot be
		AtomBuilder noData("twen", 2);
		noData.child(AtomBuilder("twnt", 1).data(Bytes().u32(2))).child(AtomBuilder("twdu", 1).data(Bytes().u32(10)));
		atoms.push_back(noData);

		// A path: no value is made
		AtomBuilder path("twen", 3);
		path.child(AtomBuilder("twnt", 1).data(Bytes().tag("gxmt")))
			.child(AtomBuilder("twdu", 1).data(Bytes().u32(10)))
			.child(AtomBuilder("data", 1).data(Bytes().u32(1).u32(2)));
		atoms.push_back(path);

		const Common::Array<byte> bytes = QuickTimeModernTweenTest::makeContainer(atoms);
		Container container;
		TS_ASSERT(container.load(bytes.data(), bytes.size()));

		TweenOutput output;
		Tween first(container, version);
		TS_ASSERT_EQUALS(first.init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), 1), 0), QuickTimeModern::kParamErr);

		Tween second(container, version);
		TS_ASSERT_EQUALS(second.init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), 2), 0), QuickTime::kNoErr);
		TS_ASSERT(second.doTween(5, output) != QuickTime::kNoErr);

		Tween third(container, version);
		TS_ASSERT_EQUALS(third.init(container.findChild(0, MKTAG('t', 'w', 'e', 'n'), 3), 0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(third.doTween(5, output), QuickTime::kNoErr);
		TS_ASSERT(output.isEmpty());
	}
};
