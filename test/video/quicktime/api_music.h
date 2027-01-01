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
#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/api.h"
#include "video/quicktime/modern/music_tune.h"

namespace QuickTimeApiMusicTest {

/** A device that keeps the last request that it was asked for a channel. */
class RequestSink : public QuickTimeModernMusicTest::RecordingSink {
public:
	uint32 openChannel(const QuickTimeModern::TuneNoteRequest &request) override {
		last = request;
		return RecordingSink::openChannel(request);
	}

	QuickTimeModern::TuneNoteRequest last;
};

} // End of namespace QuickTimeApiMusicTest

// The calls of the Note Allocator and of the tune player of the SDK that Runtime::api() gives: each
// reaches the device or the player of the library with its arguments, in every release that has them.
class QuickTimeApiMusicTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMusicTest::RecordingSink RecordingSink;
	typedef QuickTimeModernMusicTest::TuneBuilder TuneBuilder;
	typedef QuickTimeModern::TunePlayer TunePlayer;
	typedef QuickTime::Api Api;

	QuickTimeVrGlueTest::GlueWorld *_world;

	static QuickTime::Runtime *makeRuntime(QuickTime::Version version) {
		QuickTime::Options options;
		options.display = QuickTime::DisplayModel::forDepth(32);
		return QuickTime::Runtime::create(version, options);
	}

	// What a device was asked, a call to a line
	static Common::String calls(const RecordingSink &sink) {
		Common::String text;
		for (uint i = 0; i < sink.calls.size(); i++) {
			const RecordingSink::Call &call = sink.calls[i];
			text += Common::String::format("%c %u %d %d\n", call.kind, call.channel, call.a, call.b);
		}

		return text;
	}

	static Common::String notes(const RecordingSink &sink) {
		Common::String text;
		for (uint i = 0; i < sink.calls.size(); i++) {
			const RecordingSink::Call &call = sink.calls[i];
			if (call.kind == 'N')
				text += Common::String::format("%d %u %d %d\n", call.time, call.channel, call.a, call.b);
		}

		return text;
	}

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void test_a_note_channel_is_asked_of_the_device_with_the_request() {
		for (uint r = 0; r < 3; r++) {
			QuickTime::Runtime *runtime = makeRuntime(QuickTimeVrGlueTest::modernReleases()[r]);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			QuickTimeApiMusicTest::RequestSink sink;
			Api::NoteRequest request;
			request.info.polyphony = 5;
			request.tone.synthesizerType = MKTAG('s', 's', ' ', ' ');
			request.tone.instrumentNumber = 20;
			request.tone.gmNumber = 7;
			request.tone.instrumentName = "Organ";

			Api::NoteChannel channel = 99;
			TS_ASSERT_EQUALS(runtime->api().naNewNoteChannel(&sink, &request, &channel), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(channel, 1u);
			TS_ASSERT_EQUALS(sink.last.polyphony, 5);
			TS_ASSERT_EQUALS(sink.last.synthesizerType, MKTAG('s', 's', ' ', ' '));
			TS_ASSERT_EQUALS(sink.last.instrumentNumber, 20u);
			TS_ASSERT_EQUALS(sink.last.gmNumber, 7u);
			TS_ASSERT(sink.last.hasInstrumentName);

			Api::NoteRequest plain;
			plain.tone.gmNumber = 3;
			TS_ASSERT_EQUALS(runtime->api().naNewNoteChannel(&sink, &plain, &channel), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(channel, 2u);
			TS_ASSERT(!sink.last.hasInstrumentName);
			delete runtime;
		}
	}

	void test_the_calls_on_a_note_channel_reach_the_device() {
		for (uint r = 0; r < 3; r++) {
			QuickTime::Runtime *runtime = makeRuntime(QuickTimeVrGlueTest::modernReleases()[r]);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			Api &api = runtime->api();
			RecordingSink sink;
			Api::NoteRequest request;
			request.tone.gmNumber = 1;
			Api::NoteChannel channel = 0;
			TS_ASSERT_EQUALS(api.naNewNoteChannel(&sink, &request, &channel), QuickTime::kNoErr);

			TS_ASSERT_EQUALS(api.naSetNoteChannelVolume(&sink, channel, 0x8000), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naSetNoteChannelBalance(&sink, channel, -64), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naSetController(&sink, channel, 7, 0x4000), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naSetKnob(&sink, channel, 3, 9), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naSetInstrumentNumber(&sink, channel, 12), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naPlayNote(&sink, channel, 60, 100), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naPlayNote(&sink, channel, 60, 0), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naResetNoteChannel(&sink, channel), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.naDisposeNoteChannel(&sink, channel), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(calls(sink), "O 1 0 1\nV 1 32768 0\nB 1 -64 0\nC 1 7 16384\nK 1 3 9\nI 1 12 0\n"
				"N 1 60 100\nN 1 60 0\nR 1 0 0\nX 1 0 0\n");
			delete runtime;
		}
	}

	void test_the_channel_0_takes_every_call_and_does_nothing() {
		QuickTime::Runtime *runtime = makeRuntime(QuickTime::kVersion4_12);
		TS_ASSERT(runtime != nullptr);
		if (!runtime)
			return;

		Api &api = runtime->api();
		RecordingSink sink;
		TS_ASSERT_EQUALS(api.naPlayNote(&sink, 0, 60, 100), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(api.naSetController(&sink, 0, 7, 100), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(api.naSetNoteChannelVolume(&sink, 0, 0x10000), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(api.naResetNoteChannel(&sink, 0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(api.naSetInstrumentNumber(&sink, 0, 5), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(calls(sink), "");
		delete runtime;
	}

	void test_a_header_makes_the_channels_of_its_parts_and_one_without_parts_is_a_parse_error() {
		for (uint r = 0; r < 3; r++) {
			QuickTime::Runtime *runtime = makeRuntime(QuickTimeVrGlueTest::modernReleases()[r]);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			Api &api = runtime->api();
			RecordingSink sink;
			TunePlayer player(&sink);

			TuneBuilder header;
			header.noteRequest(1, 20).noteRequest(2, 30).endMarker().word(0x12345678);
			TS_ASSERT_EQUALS(api.tuneSetHeader(&player, header.bytes().data()), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sink.opened(), 2u);
			TS_ASSERT_EQUALS(player.partCount(), 2u);

			TS_ASSERT_EQUALS(api.tuneSetHeaderWithSize(&player, header.bytes().data(), header.bytes().size()), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sink.opened(), 4u);

			TuneBuilder empty;
			empty.endMarker();
			TS_ASSERT_EQUALS(api.tuneSetHeader(&player, empty.bytes().data()), (QuickTime::ComponentResult)Api::kTuneParseErr);
			TS_ASSERT_EQUALS(api.tuneSetHeaderWithSize(&player, empty.bytes().data(), empty.bytes().size()), (QuickTime::ComponentResult)Api::kTuneParseErr);
			TS_ASSERT_EQUALS(player.partCount(), 0u);
			delete runtime;
		}
	}

	void test_the_note_channels_of_the_parts_are_given_by_their_number() {
		QuickTime::Runtime *runtime = makeRuntime(QuickTime::kVersion4_12);
		TS_ASSERT(runtime != nullptr);
		if (!runtime)
			return;

		Api &api = runtime->api();
		RecordingSink sink;
		TunePlayer player(&sink);
		Api::NoteChannel channel = 77;
		TS_ASSERT_EQUALS(api.tuneGetIndexedNoteChannel(&player, 1, &channel), 0);
		TS_ASSERT_EQUALS(channel, 77u);

		TuneBuilder header;
		header.noteRequest(1, 20).noteRequest(2, 30).endMarker();
		api.tuneSetHeader(&player, header.bytes().data());

		TS_ASSERT_EQUALS(api.tuneGetIndexedNoteChannel(&player, 1, &channel), 2);
		TS_ASSERT_EQUALS(channel, 1u);
		TS_ASSERT_EQUALS(api.tuneGetIndexedNoteChannel(&player, 2, &channel), 2);
		TS_ASSERT_EQUALS(channel, 2u);

		// A number that is not a part leaves the channel as it was, and no place to put it is fine
		channel = 77;
		TS_ASSERT_EQUALS(api.tuneGetIndexedNoteChannel(&player, 3, &channel), 2);
		TS_ASSERT_EQUALS(api.tuneGetIndexedNoteChannel(&player, 0, &channel), 2);
		TS_ASSERT_EQUALS(channel, 77u);
		TS_ASSERT_EQUALS(api.tuneGetIndexedNoteChannel(&player, 1, nullptr), 2);
		delete runtime;
	}

	void test_the_size_of_a_tune_is_up_to_its_end_marker() {
		TuneBuilder tune;
		tune.note(1, 60, 100, 100).rest(50).endMarker();
		const uint32 size = tune.bytes().size();
		tune.word(0x11111111).word(0x22222222);
		TS_ASSERT_EQUALS(QuickTimeModern::tuneSize(tune.bytes().data(), 9000000), size);
		TS_ASSERT_EQUALS(QuickTimeModern::tuneSize(tune.bytes().data(), size), size);

		// No end marker within the limit: the last whole event
		TS_ASSERT_EQUALS(QuickTimeModern::tuneSize(tune.bytes().data(), 10), 8u);
	}

	void test_a_queued_tune_plays_as_the_host_advances_the_player() {
		for (uint r = 0; r < 3; r++) {
			QuickTime::Runtime *runtime = makeRuntime(QuickTimeVrGlueTest::modernReleases()[r]);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			Api &api = runtime->api();
			RecordingSink sink;
			TunePlayer player(&sink);
			sink.setPlayer(&player);

			TuneBuilder header;
			header.noteRequest(1, 1).endMarker();
			TS_ASSERT_EQUALS(api.tuneSetHeader(&player, header.bytes().data()), QuickTime::kNoErr);

			// The bytes that follow the end marker are not the tune's
			TuneBuilder tune;
			tune.note(1, 60, 100, 100).rest(100).note(1, 62, 90, 100).rest(100).endMarker().word(0xFFFFFFFF);
			TS_ASSERT_EQUALS(api.tuneQueue(&player, tune.bytes().data(), 0x10000, 0, 0x7FFFFFFF, QuickTimeModern::kTuneStartNow), QuickTime::kNoErr);

			Api::TuneStatus status;
			TS_ASSERT_EQUALS(api.tuneGetStatus(&player, &status), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(status.queueCount, 1);
			TS_ASSERT_EQUALS(status.queueSpots, 7);
			TS_ASSERT_EQUALS(status.time, player.currentTime());

			player.advance((int64)400 << 16);
			TS_ASSERT_EQUALS(notes(sink), "0 1 60 100\n100 1 60 0\n100 1 62 90\n200 1 62 0\n");
			TS_ASSERT_EQUALS(api.tuneGetStatus(&player, &status), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(status.queueCount, 0);
			TS_ASSERT_EQUALS(status.queueSpots, 8);
			delete runtime;
		}
	}

	void test_the_queue_of_the_player_holds_eight_pieces() {
		QuickTime::Runtime *runtime = makeRuntime(QuickTime::kVersion5_02);
		TS_ASSERT(runtime != nullptr);
		if (!runtime)
			return;

		Api &api = runtime->api();
		RecordingSink sink;
		TunePlayer player(&sink);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		api.tuneSetHeader(&player, header.bytes().data());

		TuneBuilder tune;
		tune.rest(1000).endMarker();
		TS_ASSERT_EQUALS(api.tuneQueue(&player, tune.bytes().data(), 0x10000, 0, 1000, QuickTimeModern::kTuneStartNow), QuickTime::kNoErr);
		for (uint i = 1; i < 8; i++)
			TS_ASSERT_EQUALS(api.tuneQueue(&player, tune.bytes().data(), 0x10000, 0, 1000, 0), QuickTime::kNoErr);

		TS_ASSERT_EQUALS(api.tuneQueue(&player, tune.bytes().data(), 0x10000, 0, 1000, 0), (QuickTime::ComponentResult)Api::kTunePlayerFullErr);

		Api::TuneStatus status;
		api.tuneGetStatus(&player, &status);
		TS_ASSERT_EQUALS(status.queueCount, 8);
		TS_ASSERT_EQUALS(status.queueSpots, 0);
		TS_ASSERT_EQUALS(status.queueTime, 8000);
		delete runtime;
	}

	void test_a_silent_piece_is_queued_without_a_tune() {
		QuickTime::Runtime *runtime = makeRuntime(QuickTime::kVersion3_0);
		TS_ASSERT(runtime != nullptr);
		if (!runtime)
			return;

		Api &api = runtime->api();
		RecordingSink sink;
		TunePlayer player(&sink);
		TS_ASSERT_EQUALS(api.tuneQueue(&player, nullptr, 0x10000, 0, 500, QuickTimeModern::kTuneStartNow), QuickTime::kNoErr);

		Api::TuneStatus status;
		api.tuneGetStatus(&player, &status);
		TS_ASSERT_EQUALS(status.queueCount, 1);
		TS_ASSERT_EQUALS(status.queueTime, 500);
		delete runtime;
	}

	void test_the_stop_flags_say_whether_the_channels_are_reset() {
		for (uint r = 0; r < 3; r++) {
			QuickTime::Runtime *runtime = makeRuntime(QuickTimeVrGlueTest::modernReleases()[r]);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			Api &api = runtime->api();
			RecordingSink sink;
			TunePlayer player(&sink);

			TuneBuilder header;
			header.noteRequest(1, 1).noteRequest(2, 2).endMarker();
			api.tuneSetHeader(&player, header.bytes().data());

			TuneBuilder tune;
			tune.rest(1000).endMarker();
			api.tuneQueue(&player, tune.bytes().data(), 0x10000, 0, 1000, QuickTimeModern::kTuneStartNow);
			sink.calls.clear();

			TS_ASSERT_EQUALS(api.tuneStop(&player, 1), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(player.queueCount(), 0u);
			TS_ASSERT(!calls(sink).contains('R'));

			api.tuneQueue(&player, tune.bytes().data(), 0x10000, 0, 1000, QuickTimeModern::kTuneStartNow);
			sink.calls.clear();
			TS_ASSERT_EQUALS(api.tuneStop(&player, 0), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(player.queueCount(), 0u);
			TS_ASSERT(calls(sink).contains("R 1 0 0\n"));
			TS_ASSERT(calls(sink).contains("R 2 0 0\n"));
			delete runtime;
		}
	}

	void test_the_volume_and_the_balance_of_the_player_go_to_its_channels() {
		for (uint r = 0; r < 3; r++) {
			QuickTime::Runtime *runtime = makeRuntime(QuickTimeVrGlueTest::modernReleases()[r]);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			Api &api = runtime->api();
			RecordingSink sink;
			TunePlayer player(&sink);
			TS_ASSERT_EQUALS(api.tuneGetVolume(&player), 0x10000);

			TuneBuilder header;
			header.noteRequest(1, 1).noteRequest(2, 2).endMarker();
			api.tuneSetHeader(&player, header.bytes().data());
			sink.calls.clear();

			TS_ASSERT_EQUALS(api.tuneSetVolume(&player, 0x8000), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.tuneGetVolume(&player), 0x8000);
			TS_ASSERT_EQUALS(sink.volumes(), "1 32768\n2 32768\n");

			TS_ASSERT_EQUALS(api.tuneSetBalance(&player, -40), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(sink.balances(), "1 -40\n2 -40\n");
			delete runtime;
		}
	}
};
