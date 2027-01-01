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
#include "test/video/quicktime/modern_music_vectors.h"
#include "video/quicktime/modern/music.h"
#include "video/quicktime/modern/music_gm.h"
#include "video/quicktime/modern/music_tune.h"

// The player of the tunes and the General MIDI device that it plays on: the order and the time of
// what a tune plays (a tune with a header of parts, notes with a length, controllers, rests), the
// pieces that start inside a tune, and the bytes that the device sends for each call.

class QuickTimeModernMusicTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMusicTest::RecordingSink RecordingSink;
	typedef QuickTimeModernMusicTest::RecordingOutput RecordingOutput;
	typedef QuickTimeModernMusicTest::TuneBuilder TuneBuilder;
	typedef QuickTimeModern::TunePlayer TunePlayer;
	typedef QuickTimeModernMusicTest::RecordingSink::Call Call;

	QuickTimeModernTweenTest::System *_system;

public:
	void setUp() { _system = new QuickTimeModernTweenTest::System(); }
	void tearDown() { delete _system; }

private:
	// The notes (and the controllers) that were played, as "time kind channel a b" lines
	static Common::String played(const RecordingSink &sink) {
		Common::String text;
		for (uint i = 0; i < sink.calls.size(); i++) {
			const Call &call = sink.calls[i];
			if (call.kind == 'N' || call.kind == 'C' || call.kind == 'I')
				text += Common::String::format("%d %c %u %d %d\n", call.time, call.kind, call.channel, call.a, call.b);
		}

		return text;
	}

	static void playAll(TunePlayer &player, uint32 start, uint32 stop, const TuneBuilder &tune, uint32 ticks, QuickTime::Fixed rate = 0x10000) {
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), rate, start, stop, QuickTimeModern::kTuneStartNow));
		player.advance((int64)ticks << 16);
	}

public:
	// Notes, a controller and rests: each event of the tune comes at its time, and the end of a
	// note is queued when it starts
	void testNotesControllersAndRests() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).noteRequest(2, 20).endMarker();
		TS_ASSERT_EQUALS(player.setHeader(header.bytes().data(), header.bytes().size()), 2u);

		TuneBuilder tune;
		tune.note(1, 60, 100, 100).note(2, 64, 90, 50).rest(100).control(1, 7, 0x4000).rest(50).endMarker();
		playAll(player, 0, 0x7FFFFFFF, tune, 400);

		// The notes of the two parts come at once, each ends at its time (the one that was queued
		// first ends first when they end together)
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n0 N 2 64 90\n50 N 2 64 0\n100 N 1 60 0\n100 C 1 7 16384\n");
		TS_ASSERT_EQUALS(player.queueCount(), 0u);
	}

	// A piece that starts inside a note plays the rest of the note from the start, and what the
	// tune set before the start is in place
	void testStartInsideATune() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		tune.control(1, 7, 0x2000).note(1, 60, 100, 100).rest(200).note(1, 62, 100, 100).rest(100).endMarker();

		// 30 ticks into the first note, which goes on for 70
		playAll(player, 30, 0x7FFFFFFF, tune, 400);
		TS_ASSERT_EQUALS(played(sink), "0 C 1 7 8192\n0 N 1 60 100\n70 N 1 60 0\n170 N 1 62 100\n270 N 1 62 0\n");
	}

	// The piece stops at its stop position: the notes that go further are cut
	void testStopPosition() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		tune.note(1, 60, 100, 200).rest(300).endMarker();
		playAll(player, 0, 150, tune, 400);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n150 N 1 60 0\n");
	}

	// The rate of the piece: at double speed the same tune takes half the time
	void testRate() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		tune.note(1, 60, 100, 100).rest(100).note(1, 62, 100, 100).rest(100).endMarker();
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x20000, 0, 0x7FFFFFFF, QuickTimeModern::kTuneStartNow));

		// 50 ticks of the clock make 100 of the tune
		player.advance((int64)40 << 16);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n");
		player.advance((int64)15 << 16);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n100 N 1 60 0\n100 N 1 62 100\n");
		player.advance((int64)100 << 16);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n100 N 1 60 0\n100 N 1 62 100\n200 N 1 62 0\n");
	}

	// Two pieces play one after the other, and a piece with the start flag takes over at once
	void testQueuedPieces() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		tune.note(1, 60, 100, 50).rest(100).endMarker();
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 100, QuickTimeModern::kTuneStartNow));
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 100, 0));
		TS_ASSERT_EQUALS(player.queueCount(), 2u);
		TS_ASSERT_EQUALS(player.queueSpots(), 6u);
		TS_ASSERT_EQUALS(player.queueTime(), 200);

		player.advance((int64)250 << 16);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n50 N 1 60 0\n100 N 1 60 100\n150 N 1 60 0\n");
		TS_ASSERT_EQUALS(player.queueCount(), 0u);

		// Eight pieces fill the queue
		for (int i = 0; i < 8; i++)
			TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 100, i == 0 ? QuickTimeModern::kTuneStartNow : 0));

		TS_ASSERT(!player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 100, 0));
	}

	// A piece of silence (no tune) lasts as long as it is asked to
	void testSilence() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		tune.note(1, 60, 100, 20).rest(20).endMarker();
		TS_ASSERT(player.queue(nullptr, 0, 0x10000, 0, 100, QuickTimeModern::kTuneStartNow));
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 40, 0));
		player.advance((int64)150 << 16);
		TS_ASSERT_EQUALS(played(sink), "100 N 1 60 100\n120 N 1 60 0\n");
	}

	// The parts that play on one channel set their instrument when they take it over, and a part
	// change event sets it too
	void testSharedChannelAndPartChange() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.midiChannel(1, 3).noteRequest(1, 5).midiChannel(2, 3).noteRequest(2, 9).endMarker();
		TS_ASSERT_EQUALS(player.setHeader(header.bytes().data(), header.bytes().size()), 2u);

		// One channel is open for the two parts
		TS_ASSERT_EQUALS(sink.opened(), 1u);

		TuneBuilder tune;
		tune.note(1, 60, 100, 10).rest(20).note(2, 62, 100, 10).rest(20).partChange(2, 1).note(2, 64, 100, 10).rest(20).endMarker();
		playAll(player, 0, 0x7FFFFFFF, tune, 200);
		TS_ASSERT_EQUALS(played(sink),
			"0 N 1 60 100\n10 N 1 60 0\n20 I 1 9 0\n20 N 1 62 100\n30 N 1 62 0\n40 N 1 64 100\n40 I 1 5 0\n50 N 1 64 0\n");
	}

	// A note with no end plays until the piece stops it, and a note of a part that has no request
	// is dropped
	void testInfiniteNoteAndUnknownPart() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		TuneBuilder tune;
		tune.extendedNote(1, 60, 100, 0x3FFFFF).note(7, 61, 100, 10).rest(100).endMarker();
		playAll(player, 0, 0x7FFFFFFF, tune, 300);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n");
	}

	// Transposing a part and the pitch of an extended note
	void testPartKeyAndExtendedPitch() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).partKey(1, 0x0200).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		// The note of the part is shifted by two semitones, and a pitch with a fraction goes as it
		// is
		TuneBuilder tune;
		tune.note(1, 60, 100, 10).rest(20).extendedNote(1, 0x3C80, 100, 10).rest(20).endMarker();
		playAll(player, 0, 0x7FFFFFFF, tune, 100);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 15872 100\n10 N 1 15872 0\n20 N 1 16000 100\n30 N 1 16000 0\n");
	}

	// The volume of the parts: the mix of the header, and a part that is muted
	void testVolumeAndMute() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).partMix(1, 0x8000, 0, 0).noteRequest(2, 2).partMix(2, 0x10000, 0, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());
		sink.calls.clear();

		player.setVolume(0x10000);
		TS_ASSERT_EQUALS(sink.volumes(), "1 32768\n2 0\n");
		player.setVolume(0x20000);
		TS_ASSERT_EQUALS(sink.volumes(), "1 32768\n2 0\n1 65536\n2 0\n");
		player.setBalance(-20);
		TS_ASSERT_EQUALS(sink.balances(), "1 -20\n2 -20\n");
	}

	// A damaged tune ends the piece instead of looping or reading past its data
	void testDamagedTunes() {
		RecordingSink sink;
		TunePlayer player(&sink);
		sink.setPlayer(&player);

		TuneBuilder header;
		header.noteRequest(1, 1).endMarker();
		player.setHeader(header.bytes().data(), header.bytes().size());

		// An event that says it has more words than the tune has
		TuneBuilder tune;
		tune.note(1, 60, 100, 10).word(0xF0000040).word(1);
		playAll(player, 0, 0x7FFFFFFF, tune, 100);
		TS_ASSERT_EQUALS(played(sink), "0 N 1 60 100\n10 N 1 60 0\n");

		// General events of a header that are too short for what they hold are left alone
		TuneBuilder shortHeader;
		shortHeader.noteRequest(1, 1).general(1, 4, nullptr, 0).general(1, 8, nullptr, 0).general(1, 12, nullptr, 0).endMarker();
		TS_ASSERT_EQUALS(player.setHeader(shortHeader.bytes().data(), shortHeader.bytes().size()), 1u);

		// A header with nothing in it
		TuneBuilder none;
		none.endMarker();
		TS_ASSERT_EQUALS(player.setHeader(none.bytes().data(), none.bytes().size()), 0u);
	}

	// The notes and the controllers that QuickTime played for pieces of the tunes of a track, from
	// many positions to many positions: the same events in the same order at the same times, with
	// the part numbers that the header makes
	void testTunesAgainstQuickTime() {
		const Common::String folder = QuickTimeModernTweenTest::refsFolder();
		if (folder.empty())
			return;

		Common::String headerText;
		for (uint i = 0; i < ARRAYSIZE(QuickTimeModernMusicVectors::kHeader); i++)
			headerText += QuickTimeModernMusicVectors::kHeader[i];

		Common::String firstText;
		for (uint i = 0; i < ARRAYSIZE(QuickTimeModernMusicVectors::kFirstTune); i++)
			firstText += QuickTimeModernMusicVectors::kFirstTune[i];

		Common::String secondText;
		for (uint i = 0; i < ARRAYSIZE(QuickTimeModernMusicVectors::kSecondTune); i++)
			secondText += QuickTimeModernMusicVectors::kSecondTune[i];

		const Common::Array<byte> header = QuickTimeModernTweenTest::hexBytes(headerText);
		const Common::Array<byte> tunes[2] = {QuickTimeModernTweenTest::hexBytes(firstText), QuickTimeModernTweenTest::hexBytes(secondText)};

		static const char *const files[] = {"tunes_3.txt", "tunes_4.txt", "tunes_5.txt"};
		for (uint f = 0; f < ARRAYSIZE(files); f++) {
			const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(folder + "/" + files[f]);
			TS_ASSERT(lines.size() > 1000);

			RecordingSink sink;
			TunePlayer player(&sink);
			sink.setPlayer(&player);
			TS_ASSERT_EQUALS(player.setHeader(header.data(), header.size()), 9u);

			uint queries = 0;
			uint failures = 0;
			uint compared = 0;
			Common::String expected;
			Common::String query;
			uint tune = 0;
			uint32 start = 0;
			uint32 stop = 0;
			for (uint i = 0; i < lines.size(); i++) {
				const Common::Array<Common::String> fields = QuickTimeModernTweenTest::splitFields(lines[i]);
				if (fields.empty())
					continue;

				if (fields[0] == "Q") {
					query = lines[i];
					tune = atoi(fields[1].c_str());
					start = (uint32)strtoul(fields[2].c_str(), nullptr, 10);
					stop = (uint32)strtoul(fields[3].c_str(), nullptr, 10);
					expected.clear();
				} else if (fields[0] == "N" || fields[0] == "C") {
					expected += lines[i] + "\n";
				} else if (fields[0] == "E") {
					// What the player plays of the piece, up to its end
					sink.calls.clear();
					TS_ASSERT(player.queue(tunes[tune].data(), tunes[tune].size(), 0x10000, start, stop,
						QuickTimeModern::kTuneStartNow | QuickTimeModern::kTunePlayDifference));
					player.advance((int64)30000 << 16);
					player.stop(false);

					Common::String got;
					for (uint c = 0; c < sink.calls.size(); c++) {
						const Call &call = sink.calls[c];
						if (call.kind == 'N' || call.kind == 'C')
							got += Common::String::format("%c %d %u %d %d\n", call.kind, call.time, call.channel, call.a, call.b);
					}

					queries++;
					compared += expected.size();
					if (got != expected && failures++ < 3)
						TS_FAIL(Common::String::format("%s: %s plays %u lines and QuickTime %u", files[f], query.c_str(), (uint)got.size(),
							(uint)expected.size()).c_str());
				}
			}

			TS_ASSERT_EQUALS(failures, 0u);
			TS_ASSERT(queries > 30);
			TS_ASSERT(compared > 100000);
		}
	}

	// The messages of the device: the channels that the parts take, the program changes, and the
	// reset of a channel that is opened
	void testGeneralMidiChannels() {
		RecordingOutput output;
		QuickTimeModern::GeneralMidiSynth synth(&output);

		QuickTimeModern::TuneNoteRequest melodic;
		melodic.polyphony = 1;
		melodic.gmNumber = melodic.instrumentNumber = 20;
		const uint32 first = synth.openChannel(melodic);
		TS_ASSERT(first != 0);
		TS_ASSERT_EQUALS(synth.midiChannelOf(first), 1u);

		// The device is told to start from a clean state, the channel is reset, it gets its
		// instrument and its volume
		TS_ASSERT_EQUALS(output.text(),
			"sysex 7e 7f 09 01\n"
			"b0 78 00\nb0 79 00\nb0 7b 00\nb0 08 40\nb0 0a 40\nb0 07 7f\nb0 41 7f\nb0 05 00\nb0 64 00\nb0 65 00\nb0 06 18\nb0 26 00\nb0 64 7f\nb0 65 7f\n"
			"c0 13\nb0 07 7f\nb0 27 7f\n");

		// The drums are on channel 10, and there is only one part for them
		QuickTimeModern::TuneNoteRequest drums;
		drums.polyphony = 1;
		drums.gmNumber = drums.instrumentNumber = 0x4001;
		output.clear();
		const uint32 kit = synth.openChannel(drums);
		TS_ASSERT_EQUALS(synth.midiChannelOf(kit), 10u);
		TS_ASSERT(output.text().contains("c9 00\n"));
		TS_ASSERT_EQUALS(synth.openChannel(drums), 0u);

		// The melodic parts take the channels in order and skip the tenth; fifteen of them are all
		// there are
		uint32 channels[16];
		channels[0] = first;
		uint count = 1;
		for (; count < 16; count++) {
			channels[count] = synth.openChannel(melodic);
			if (!channels[count])
				break;
		}

		TS_ASSERT_EQUALS(count, 15u);
		TS_ASSERT_EQUALS(synth.midiChannelOf(channels[8]), 9u);
		TS_ASSERT_EQUALS(synth.midiChannelOf(channels[9]), 11u);
		TS_ASSERT_EQUALS(synth.midiChannelOf(channels[14]), 16u);

		// A channel that is given back is free again, and a request that asks for nothing gets none
		synth.closeChannel(channels[3]);
		const uint32 again = synth.openChannel(melodic);
		TS_ASSERT_EQUALS(synth.midiChannelOf(again), 4u);
		TS_ASSERT_EQUALS(synth.openChannel(QuickTimeModern::TuneNoteRequest()), 0u);
	}

	// Notes, controllers and the pan: the high byte of a controller goes out, with the low byte of
	// the controllers under 32 after it
	void testGeneralMidiMessages() {
		RecordingOutput output;
		QuickTimeModern::GeneralMidiSynth synth(&output);

		QuickTimeModern::TuneNoteRequest request;
		request.polyphony = 1;
		request.gmNumber = request.instrumentNumber = 1;
		const uint32 channel = synth.openChannel(request);
		output.clear();

		synth.playNote(channel, 60, 100);
		synth.playNote(channel, 60, 0);
		synth.setController(channel, 7, 0x4000);
		synth.setController(channel, 1, 0x7F00);
		synth.setController(channel, 64, 0x7F00);
		synth.setController(channel, 10, 0);
		synth.setBalance(channel, 64);
		TS_ASSERT_EQUALS(output.text(),
			"90 3c 64\n90 3c 00\n"
			"b0 07 40\nb0 27 00\n"
			"b0 01 7f\nb0 21 00\n"
			"b0 40 7f\n"
			"b0 0a 40\nb0 2a 00\n"
			"b0 0a 60\nb0 2a 00\n");

		// A volume above the most of the controller makes the notes louder instead
		synth.setController(channel, 7, 0x7FFF);
		output.clear();
		synth.setVolume(channel, 0x20000);
		synth.playNote(channel, 62, 100);
		TS_ASSERT_EQUALS(output.text(), "b0 07 7f\nb0 27 7f\n90 3e 7f\n");

		// An instrument that is not one of the device is ignored, and one that is makes a program
		// change
		output.clear();
		synth.setInstrument(channel, 0);
		synth.setInstrument(channel, 30);
		TS_ASSERT_EQUALS(output.text(), "c0 1d\n");
	}

	// The device against what the General MIDI synthesizer of QuickTime sends for the same calls:
	// the reset of a part, the program changes, the controllers (the volume that makes the notes
	// louder, the pan, the pitch bend), the notes with and without a fraction, and the part that is
	// let go
	void testGeneralMidiAgainstQuickTime() {
		const Common::String folder = QuickTimeModernTweenTest::refsFolder();
		if (folder.empty())
			return;

		static const struct {
			const char *file;
			bool endsNotes;
		} releases[] = {{"gm_3.txt", false}, {"gm_4.txt", true}, {"gm_5.txt", true}};

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			RecordingOutput output;
			QuickTimeModern::GeneralMidiSynth synth(&output);
			synth.setResetEndsNotes(releases[r].endsNotes);

			// A part with an instrument and the volume that it starts with, and then what a tune
			// does to it
			QuickTimeModern::TuneNoteRequest request;
			request.polyphony = 1;
			request.gmNumber = request.instrumentNumber = 20;
			const uint32 channel = synth.openChannel(request);

			static const int32 controllers[][2] = {{7, 0x4000}, {1, 0x7F00}, {64, 0x7F00}, {10, 384}, {10, 448}, {10, 0}, {11, 0x7FFF}, {91, 0x5000},
				{33, 0x7F00}, {7, 0x7FFF}, {-1, 0}};
			for (uint i = 0; controllers[i][0] >= 0; i++)
				synth.setController(channel, controllers[i][0], controllers[i][1]);

			// A volume above the most of the controller makes the notes louder
			synth.setVolume(channel, 0x20000);
			synth.playNote(channel, 62, 100);
			synth.setVolume(channel, 0x10000);
			synth.playNote(channel, 60, 100);
			synth.playNote(channel, 60, 0);
			synth.playNote(channel, 0x3C80, 100);
			synth.playNote(channel, 0x3C80, 0);
			synth.playNote(channel, 61, 90);
			synth.setController(channel, 32, 0x0100);
			synth.playNote(channel, 0x3D40, 80);
			synth.setController(channel, 32, 0x0200);
			synth.playNote(channel, 0x3D40, 0);
			synth.playNote(channel, 0x3E00, 70);
			synth.playNote(channel, 0x3E00, 0);
			synth.setInstrument(channel, 30);
			synth.setInstrument(channel, 0x4001);
			synth.setInstrument(channel, 200);
			synth.playNote(channel, 63, 50);
			synth.resetChannel(channel);
			synth.playNote(channel, 64, 50);
			synth.closeChannel(channel);

			const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(folder + "/" + releases[r].file);
			Common::String expected;
			for (uint i = 0; i < lines.size(); i++)
				expected += lines[i] + "\n";

			TS_ASSERT(lines.size() > 80);
			TS_ASSERT_EQUALS(output.text(), expected);
		}
	}

	// A note with a fraction of a semitone is played on the note below and the pitch is bent
	void testGeneralMidiFractionalPitch() {
		RecordingOutput output;
		QuickTimeModern::GeneralMidiSynth synth(&output);

		QuickTimeModern::TuneNoteRequest request;
		request.polyphony = 1;
		request.gmNumber = request.instrumentNumber = 1;
		const uint32 channel = synth.openChannel(request);
		output.clear();

		synth.playNote(channel, 0x3C80, 100);
		synth.playNote(channel, 0x3C80, 0);
		TS_ASSERT_EQUALS(output.text(), "b0 78 00\ne0 2a 41\n90 3c 64\n90 3c 00\n");

		// The notes without a fraction are shifted up as well from then on
		output.clear();
		synth.playNote(channel, 61, 90);
		TS_ASSERT_EQUALS(output.text(), "e0 00 40\n90 3d 5a\n");
	}
};
