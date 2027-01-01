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

#include "test/video/quicktime/modern_music_support.h"
#include "video/quicktime/modern/music_tune.h"
#include "video/quicktime/modern/soft_synth_device.h"
#include "video/quicktime/modern/soft_synth_stream.h"

// The knobs of a part that a tune sets: the knob event and the general event that holds pairs of a
// knob and a value, and the device that the calls reach.

class QuickTimeModernMusicKnobTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMusicTest::RecordingSink RecordingSink;
	typedef QuickTimeModernMusicTest::TuneBuilder TuneBuilder;
	typedef QuickTimeModern::TunePlayer TunePlayer;
	typedef QuickTimeModernMusicTest::RecordingSink::Call Call;

	// The knobs and the notes that were played, as "time kind channel a b" lines
	static Common::String played(const RecordingSink &sink) {
		Common::String text;
		for (uint i = 0; i < sink.calls.size(); i++) {
			const Call &call = sink.calls[i];
			if (call.kind == 'N' || call.kind == 'K')
				text += Common::String::format("%d %c %u %d %d\n", call.time, call.kind, call.channel, call.a, call.b);
		}

		return text;
	}

	// The knob event: two words, the part and the high half of the value in the first, the number of
	// the knob and the low half of the value in the last
	static void knob(TuneBuilder &tune, uint part, uint number, uint32 value) {
		tune.word((11u << 28) | (part << 16) | (value >> 16));
		tune.word(((number >> 8) << 24) | ((number & 0xFF) << 16) | (value & 0xFFFF));
	}

	static void playAll(TunePlayer &player, const TuneBuilder &tune, uint32 ticks) {
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 0x7FFFFFFF, QuickTimeModern::kTuneStartNow));
		player.advance((int64)ticks << 16);
	}

public:
	void setUp() {
		_system = new QuickTimeModernTweenTest::System();
	}

	void tearDown() {
		delete _system;
	}

	void testAKnobEventSetsTheKnobOfThePartAtItsTime() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).noteRequest(2, 20).endMarker();
		TS_ASSERT_EQUALS(player.setHeader(header.bytes().data(), header.bytes().size()), 2u);

		TuneBuilder tune;
		knob(tune, 1, 5, 0x00030004);
		tune.rest(10);
		knob(tune, 2, 0x0123, 0xFFFFFFFF);
		tune.rest(10).endMarker();
		playAll(player, tune, 100);

		TS_ASSERT_EQUALS(played(sink), "0 K 1 5 196612\n10 K 2 291 -1\n");
	}

	void testAKnobEventOfAPartThatTheTuneDoesNotHaveIsDropped() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		knob(tune, 7, 5, 9);
		tune.rest(10).endMarker();
		playAll(player, tune, 100);

		TS_ASSERT_EQUALS(played(sink), "");
	}

	void testTheGeneralKnobEventHoldsPairsOfAKnobAndAValue() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		const uint32 pairs[6] = {7, 100, 8, 200, 0x02000003, 0x7FFFFFFF};
		tune.rest(5).general(1, 7, pairs, 6).rest(10).endMarker();
		playAll(player, tune, 100);

		TS_ASSERT_EQUALS(played(sink), "5 K 1 7 100\n5 K 1 8 200\n5 K 1 33554435 2147483647\n");
	}

	void testTheGeneralKnobEventNeedsAPairAndAPart() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		// one word of data is not a pair; a part that is not there is nobody's
		TuneBuilder tune;
		const uint32 one[1] = {7};
		const uint32 pair[2] = {7, 100};
		tune.general(1, 7, one, 1).general(5, 7, pair, 2).rest(10).endMarker();
		playAll(player, tune, 100);

		TS_ASSERT_EQUALS(played(sink), "");
	}

	void testAKnobWaitsForTheQueueWhileANoteIsPlayedAtOnce() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		knob(tune, 1, 3, 50);
		tune.note(1, 60, 100, 10).rest(20).endMarker();
		playAll(player, tune, 100);

		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n0 K 1 3 50\n10 N 1 60 0\n");
	}

	void testTheSoftwareDeviceGivesTheKnobToTheSynthesis() {
		QuickTimeModern::SilentSynthDevice device(nullptr);
		device.stream().setLatency(0);
		QuickTimeModern::TunePlayer player(&device);

		TuneBuilder header;
		header.noteRequest(1, 20).endMarker();
		TS_ASSERT_EQUALS(player.setHeader(header.bytes().data(), header.bytes().size()), 1u);

		TuneBuilder tune;
		knob(tune, 1, 5, 0x00000042);
		tune.rest(10).endMarker();
		playAll(player, tune, 50);
		player.releaseParts();

		Common::Array<int16> buffer;
		buffer.resize(256);
		TS_ASSERT_EQUALS(device.stream().readBuffer(buffer.data(), 256), 256);
		const Common::Array<QuickTimeModern::SilentSynthRenderer::Logged> &log = device.log();
		Common::String text;
		for (uint i = 0; i < log.size(); i++) {
			const QuickTimeModern::SynthCommand &command = log[i].command;
			if (command.op == QuickTimeModern::SynthCommand::kSetKnob)
				text += Common::String::format("knob%u:%d:%d ", command.channel, command.a, command.b);
		}

		TS_ASSERT_EQUALS(text, "knob1:5:66 ");
	}

private:
	QuickTimeModernTweenTest::System *_system;
};
