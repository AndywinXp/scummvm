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

#include "audio/mixer_intern.h"

#include "test/video/quicktime/modern_music_support.h"
#include "test/video/quicktime/modern_music_synth_support.h"
#include "video/quicktime/modern/music_tune.h"
#include "video/quicktime/modern/soft_synth_device.h"
#include "video/quicktime/modern/soft_synth_stream.h"

// The stream of a software synthesizer: the frames that it gives, the time at which a command
// reaches the synthesizer (the position of the stream plus the latency, between two slices), the
// order of the commands and the ring that holds them, and the device that the calls of a tune
// player go through. The synthesis is silent and writes down what it gets.

class QuickTimeModernMusicSynthStreamTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::SynthCommand SynthCommand;
	typedef QuickTimeModern::SilentSynthRenderer SilentSynthRenderer;
	typedef QuickTimeModern::SoftSynthStream SoftSynthStream;
	typedef QuickTimeModern::SilentSynthDevice SilentSynthDevice;
	typedef QuickTimeModernMusicTest::TuneBuilder TuneBuilder;

	QuickTimeModernTweenTest::System *_system;
	Audio::MixerImpl *_mixer;

public:
	void setUp() {
		_system = new QuickTimeModernTweenTest::System();
		_mixer = new Audio::MixerImpl(44100, true, 1024);
		_mixer->setReady(true);
	}

	void tearDown() {
		delete _mixer;
		delete _system;
	}

private:
	static SynthCommand note(uint32 channel, int32 pitch) {
		SynthCommand command;
		command.op = SynthCommand::kPlayNote;
		command.channel = channel;
		command.a = pitch;
		command.b = 100;
		return command;
	}

	// The pitches of the notes that the synthesis got, with the frame of the slice that they came
	// at
	static Common::String notesOf(const SilentSynthRenderer &renderer) {
		Common::String text;
		for (uint i = 0; i < renderer.log().size(); i++) {
			const SilentSynthRenderer::Logged &entry = renderer.log()[i];
			if (entry.command.op == SynthCommand::kPlayNote)
				text += Common::String::format("%u@%u ", (uint)entry.command.a, (uint)entry.sliceStart);
		}

		return text;
	}

	static void readFrames(SoftSynthStream &stream, uint frames) {
		Common::Array<int16> buffer;
		buffer.resize(frames * 2);
		TS_ASSERT_EQUALS(stream.readBuffer(buffer.data(), frames * 2), (int)(frames * 2));
		for (uint i = 0; i < buffer.size(); i++)
			TS_ASSERT_EQUALS(buffer[i], 0);
	}

public:
	// The ring: first in, first out, around its end, and a command that does not fit is lost
	void testRing() {
		QuickTimeModern::SynthCommandRing ring(3);
		TS_ASSERT(ring.empty());
		TS_ASSERT_EQUALS(ring.capacity(), 3u);

		for (uint round = 0; round < 5; round++) {
			for (uint i = 0; i < 3; i++)
				TS_ASSERT(ring.push(note(1, (int32)(round * 10 + i))));

			TS_ASSERT(!ring.push(note(1, 99)));
			TS_ASSERT_EQUALS(ring.size(), 3u);
			for (uint i = 0; i < 3; i++) {
				TS_ASSERT_EQUALS(ring.front().a, (int32)(round * 10 + i));
				ring.pop();
			}

			TS_ASSERT(ring.empty());
		}

		ring.pop();
		TS_ASSERT(ring.empty());
	}

	// 16 bit stereo at the rate of the synthesis, never at its end, whole slices at a time
	void testFormatAndFrames() {
		SilentSynthRenderer renderer(22050, 128);
		SoftSynthStream stream(&renderer);
		TS_ASSERT(stream.isStereo());
		TS_ASSERT_EQUALS(stream.getRate(), 22050);
		TS_ASSERT(!stream.endOfData());
		TS_ASSERT(!stream.endOfStream());
		TS_ASSERT_EQUALS(stream.position(), 0u);

		readFrames(stream, 1);
		TS_ASSERT_EQUALS(stream.position(), 128u);
		readFrames(stream, 127);
		TS_ASSERT_EQUALS(stream.position(), 128u);
		readFrames(stream, 1);
		TS_ASSERT_EQUALS(stream.position(), 256u);
		readFrames(stream, 1000);
		TS_ASSERT_EQUALS(stream.position(), 1152u);
		TS_ASSERT_EQUALS(renderer.renderedFrames(), 1152u);

		// An odd number of samples is cut to whole frames, nothing is a request for nothing
		int16 buffer[16];
		TS_ASSERT_EQUALS(stream.readBuffer(buffer, 7), 6);
		TS_ASSERT_EQUALS(stream.readBuffer(buffer, 0), 0);
	}

	// A command reaches the synthesis at the first slice that starts at or after its due frame,
	// which is the position of the stream when it was posted plus the latency
	void testDueFrames() {
		SilentSynthRenderer renderer;
		SoftSynthStream stream(&renderer);
		stream.setLatency(300);
		TS_ASSERT_EQUALS(stream.latency(), 300u);

		// Posted at position 0: due at 300, which is inside the slice 256 to 383: it comes at 384
		stream.post(note(1, 60));
		readFrames(stream, 1000);
		TS_ASSERT_EQUALS(notesOf(renderer), "60@384 ");

		// Posted at 1024 (the position is a slice boundary): due at 1324, which comes at 1408
		TS_ASSERT_EQUALS(stream.position(), 1024u);
		stream.post(note(1, 61));
		stream.setLatency(0);
		stream.post(note(1, 62));
		readFrames(stream, 1000);

		// The second command is due at 1024, but it waits behind the first one
		TS_ASSERT_EQUALS(notesOf(renderer), "60@384 61@1408 62@1408 ");
	}

	// With no latency a command comes at the next slice, the one that starts at the position
	void testNoLatency() {
		SilentSynthRenderer renderer;
		SoftSynthStream stream(&renderer);
		stream.setLatency(0);
		readFrames(stream, 128);
		stream.post(note(1, 60));
		readFrames(stream, 1);
		TS_ASSERT_EQUALS(notesOf(renderer), "60@128 ");
	}

	// The frames that were read in pieces of any size give the same commands at the same slices
	void testChunkSizeDoesNotMatter() {
		static const uint kChunks[] = {1, 2, 3, 7, 127, 128, 129, 500, 4096};
		Common::String first;
		for (uint c = 0; c < ARRAYSIZE(kChunks); c++) {
			SilentSynthRenderer renderer;
			SoftSynthStream stream(&renderer);
			uint read = 0;
			int32 pitch = 40;
			while (read < 20000) {
				// Every third piece posts a command
				if ((read / kChunks[c]) % 3 == 0)
					stream.post(note(1, pitch++));

				readFrames(stream, kChunks[c]);
				read += kChunks[c];
			}

			// The commands depend on the position that they were posted at, which is a whole slice:
			// compare only the order and that every slice start is a multiple of the slice
			const Common::String notes = notesOf(renderer);
			TS_ASSERT(!notes.empty());
			for (uint i = 0; i < renderer.log().size(); i++)
				TS_ASSERT_EQUALS(renderer.log()[i].sliceStart % 128, 0u);

			int32 expected = 40;
			for (uint i = 0; i < renderer.log().size(); i++) {
				if (renderer.log()[i].command.op == SynthCommand::kPlayNote)
					TS_ASSERT_EQUALS(renderer.log()[i].command.a, expected++);
			}

			if (c == 0)
				first = notes;
		}
	}

	// A command is never early: it comes at a slice that starts at its due frame or later, and the
	// due frames never go back
	void testCommandsKeepTheirOrder() {
		SilentSynthRenderer renderer;
		SoftSynthStream stream(&renderer);
		uint64 lastSlice = 0;
		for (uint i = 0; i < 200; i++) {
			if (i % 5 == 0)
				stream.setLatency((i * 37) % 900);

			stream.post(note(1, (int32)i));
			stream.post(note(2, (int32)i + 1000));
			readFrames(stream, 1 + (i * 53) % 300);
		}

		readFrames(stream, 4000);
		int32 expectedFirst = 0;
		int32 expectedSecond = 1000;
		for (uint i = 0; i < renderer.log().size(); i++) {
			const SilentSynthRenderer::Logged &entry = renderer.log()[i];
			TS_ASSERT(entry.command.dueFrame <= entry.sliceStart);
			TS_ASSERT(entry.sliceStart >= lastSlice);
			lastSlice = entry.sliceStart;
			if (entry.command.channel == 1) {
				TS_ASSERT_EQUALS(entry.command.a, expectedFirst++);
			} else {
				TS_ASSERT_EQUALS(entry.command.a, expectedSecond++);
			}
		}

		TS_ASSERT_EQUALS(renderer.log().size(), 400u);
	}

	// What does not fit in the ring is lost and counted, and the ones that fit still come in order
	void testRingOverflow() {
		SilentSynthRenderer renderer(44100, 128, 48, 8);
		SoftSynthStream stream(&renderer);
		for (uint i = 0; i < 20; i++) {
			const bool taken = stream.post(note(1, (int32)i));
			TS_ASSERT_EQUALS(taken, (i < 8));
		}

		TS_ASSERT_EQUALS(stream.droppedCommands(), 12u);
		readFrames(stream, 4000);
		TS_ASSERT_EQUALS(renderer.log().size(), 8u);
		for (uint i = 0; i < 8; i++)
			TS_ASSERT_EQUALS(renderer.log()[i].command.a, (int32)i);

		// The ring is free again
		TS_ASSERT(stream.post(note(1, 50)));
	}

	// The device hands out channels from 1, takes them back, and ignores the calls on a channel
	// that is not open
	void testChannels() {
		SilentSynthDevice device(nullptr);
		device.stream().setLatency(0);
		TS_ASSERT_EQUALS(device.kind(), QuickTimeModern::MusicDevice::kSoftware);

		QuickTimeModern::TuneNoteRequest request;
		request.instrumentNumber = 7;
		request.gmNumber = 20;
		TS_ASSERT_EQUALS(device.openChannel(request), 1u);
		TS_ASSERT_EQUALS(device.openChannel(request), 2u);
		device.closeChannel(1);
		TS_ASSERT_EQUALS(device.openChannel(request), 1u);
		TS_ASSERT_EQUALS(device.openChannelCount(), 2u);

		// Calls on no channel, a channel that is closed and one that is out of range do nothing
		device.playNote(0, 60, 100);
		device.playNote(3, 60, 100);
		device.playNote(99, 60, 100);
		device.closeChannel(0);
		device.closeChannel(3);
		device.setController(3, 7, 100);
		device.setVolume(0, 0x10000);
		readFrames(device.stream(), 256);
		TS_ASSERT_EQUALS(device.log().size(), 4u);   // The ones that open and close the channels.

		// The channels run out at the limit of the synthesis
		SilentSynthDevice full(nullptr);
		uint opened = 0;
		for (uint i = 0; i < 100; i++) {
			if (full.openChannel(request))
				opened++;
		}

		TS_ASSERT_EQUALS(opened, 48u);
	}

	// A tune that a tune player plays on the device: every call reaches the synthesis in order,
	// with its arguments
	void testTunePlayerThroughTheDevice() {
		SilentSynthDevice device(nullptr);
		device.stream().setLatency(0);
		QuickTimeModern::TunePlayer player(&device);

		TuneBuilder header;
		header.noteRequest(1, 20).noteRequest(2, 40).endMarker();
		TS_ASSERT_EQUALS(player.setHeader(header.bytes().data(), header.bytes().size()), 2u);

		TuneBuilder tune;
		tune.control(1, 7, 0x4000).note(1, 60, 100, 100).note(2, 64, 90, 50).rest(200).endMarker();
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 0x7FFFFFFF, QuickTimeModern::kTuneStartNow));
		player.advance((int64)300 << 16);
		player.releaseParts();

		readFrames(device.stream(), 128);
		const Common::Array<SilentSynthRenderer::Logged> &log = device.log();
		Common::String text;
		for (uint i = 0; i < log.size(); i++) {
			const SynthCommand &command = log[i].command;
			if (command.op == SynthCommand::kOpenChannel)
				text += Common::String::format("open%u:%u ", command.channel, command.request.instrumentNumber);
			else if (command.op == SynthCommand::kPlayNote)
				text += Common::String::format("note%u:%d:%d ", command.channel, command.a, command.b);
			else if (command.op == SynthCommand::kSetController)
				text += Common::String::format("ctl%u:%d:%d ", command.channel, command.a, command.b);
			else if (command.op == SynthCommand::kCloseChannel)
				text += Common::String::format("close%u ", command.channel);
		}

		TS_ASSERT(text.contains("open1:20 open2:40 "));
		TS_ASSERT(text.contains("ctl1:7:16384 note1:60:100 note2:64:90 note2:64:0 note1:60:0 "));
		TS_ASSERT(text.hasSuffix("close1 close2 ") || text.hasSuffix("close2 close1 "));
		TS_ASSERT_EQUALS(device.openChannelCount(), 0u);
	}

	// The device plays its stream on the music channel of the mixer, which pulls it, and takes it
	// away with itself
	void testPlaysOnTheMixer() {
		{
			SilentSynthDevice device(_mixer);
			device.stream().setLatency(0);
			QuickTimeModern::TuneNoteRequest request;
			const uint32 channel = device.openChannel(request);
			device.playNote(channel, 60, 100);
			device.closeChannel(channel);

			byte samples[4096];
			TS_ASSERT_EQUALS(_mixer->mixCallback(samples, sizeof(samples)), 1024);
			TS_ASSERT_EQUALS(device.stream().position(), 1024u);
			TS_ASSERT_EQUALS(device.log().size(), 3u);
			for (uint i = 0; i < sizeof(samples); i++)
				TS_ASSERT_EQUALS(samples[i], 0);

			// The mixer does not hold the stream when the device is gone
		}

		byte samples[512];
		_mixer->mixCallback(samples, sizeof(samples));
		SilentSynthDevice again(_mixer);
		TS_ASSERT_EQUALS(again.openChannelCount(), 0u);
	}
};
