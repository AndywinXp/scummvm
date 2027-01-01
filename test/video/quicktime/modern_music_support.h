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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_MUSIC_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_MUSIC_SUPPORT_H

#include "common/array.h"
#include "common/str.h"

#include "test/video/quicktime/modern_tween_support.h"
#include "video/quicktime/modern/music_output.h"
#include "video/quicktime/modern/music_tune.h"

// What the tests of the music handler need: tunes made of events, an instrument that records what
// is played on it, and an output that records the messages of the device.

namespace QuickTimeModernMusicTest {

/**
 * The events of a tune, as the bytes of 32 bit big endian words.
 */
class TuneBuilder {
public:
	TuneBuilder &word(uint32 value) {
		_bytes.u32(value);
		return *this;
	}

	TuneBuilder &note(uint part, uint pitch, uint velocity, uint duration) {
		return word((1u << 29) | (part << 24) | ((pitch - 32) << 18) | (velocity << 11) | duration);
	}

	TuneBuilder &extendedNote(uint part, uint pitch, uint velocity, uint duration) {
		word((9u << 28) | (part << 16) | (pitch & 0xFFFF));
		return word((velocity << 22) | (duration & 0x3FFFFF));
	}

	TuneBuilder &rest(uint duration) { return word(duration & 0xFFFFFF); }

	TuneBuilder &control(uint part, uint controller, uint value) {
		return word((2u << 29) | (part << 24) | (controller << 16) | (value & 0xFFFF));
	}

	TuneBuilder &endMarker() { return word(0x60000000); }

	// A general event: its first word, the data and its last word, which have the length and the
	// kind of the event
	TuneBuilder &general(uint part, uint subtype, const uint32 *data, uint count) {
		const uint length = count + 2;
		word((15u << 28) | (part << 16) | length);
		for (uint i = 0; i < count; i++)
			word(data[i]);

		return word((3u << 30) | (subtype << 16) | length);
	}

	// The request of a part for an instrument: the instrument of the device and its General MIDI
	// number are the same
	TuneBuilder &noteRequest(uint part, uint instrument, uint synthesizerType = 0) {
		uint32 data[21];
		memset(data, 0, sizeof(data));
		data[0] = 1;
		data[1] = 0x10000;
		data[2] = synthesizerType;
		data[19] = instrument;
		data[20] = instrument;
		return general(part, 1, data, 21);
	}

	TuneBuilder &midiChannel(uint part, uint channel) {
		const uint32 data[1] = {channel};
		return general(part, 8, data, 1);
	}

	TuneBuilder &partKey(uint part, uint transpose) {
		const uint32 data[2] = {0, transpose};
		return general(part, 4, data, 2);
	}

	TuneBuilder &partMix(uint part, uint32 volume, int32 balance, uint32 flags) {
		const uint32 data[4] = {0, volume, (uint32)balance, flags};
		return general(part, 12, data, 4);
	}

	TuneBuilder &partChange(uint part, uint newPart) {
		const uint32 data[1] = {newPart};
		return general(part, 9, data, 1);
	}

	const Common::Array<byte> &bytes() const { return _bytes.bytes(); }

private:
	QuickTimeModernTweenTest::Bytes _bytes;
};

/**
 * An instrument that writes down the calls that it gets, with the time of the player when it got
 * them.
 */
class RecordingSink : public QuickTimeModern::TuneSink {
public:
	struct Call {
		char kind;
		uint32 channel;
		int32 a;
		int32 b;
		int32 time;
	};

	RecordingSink() : _player(nullptr), _opened(0), _next(0) {}

	void setPlayer(const QuickTimeModern::TunePlayer *player) { _player = player; }

	uint opened() const { return _opened; }

	uint32 openChannel(const QuickTimeModern::TuneNoteRequest &request) override {
		_opened++;
		record('O', _next + 1, (int32)request.instrumentNumber, (int32)request.gmNumber);
		return ++_next;
	}

	void closeChannel(uint32 channel) override { record('X', channel, 0, 0); }

	void playNote(uint32 channel, uint32 pitch, uint32 velocity) override {
		if (channel)
			record('N', channel, (int32)pitch, (int32)velocity);
	}

	void setController(uint32 channel, int32 controller, int32 value) override {
		if (channel)
			record('C', channel, controller, value);
	}

	void setInstrument(uint32 channel, uint32 instrumentNumber) override {
		if (channel)
			record('I', channel, (int32)instrumentNumber, 0);
	}

	void resetChannel(uint32 channel) override {
		if (channel)
			record('R', channel, 0, 0);
	}

	void setVolume(uint32 channel, QuickTime::Fixed volume) override {
		if (channel)
			record('V', channel, volume, 0);
	}

	void setBalance(uint32 channel, int32 balance) override {
		if (channel)
			record('B', channel, balance, 0);
	}

	void setKnob(uint32 channel, int32 knob, int32 value) override {
		if (channel)
			record('K', channel, knob, value);
	}

	// The volumes and the balances that were set, a line for each
	Common::String volumes() const { return lines('V'); }
	Common::String balances() const { return lines('B'); }

	Common::Array<Call> calls;

private:
	const QuickTimeModern::TunePlayer *_player;
	uint _opened;
	uint32 _next;

	void record(char kind, uint32 channel, int32 a, int32 b) {
		Call call;
		call.kind = kind;
		call.channel = channel;
		call.a = a;
		call.b = b;
		call.time = _player ? _player->currentTime() : 0;
		calls.push_back(call);
	}

	Common::String lines(char kind) const {
		Common::String text;
		for (uint i = 0; i < calls.size(); i++) {
			if (calls[i].kind == kind)
				text += Common::String::format("%u %d\n", calls[i].channel, calls[i].a);
		}

		return text;
	}
};

/**
 * A MIDI output that writes down the messages that it gets as lines of hexadecimal bytes, with the
 * time of the clock that the test keeps.
 */
class RecordingOutput : public QuickTimeModern::MusicOutput {
public:
	struct Message {
		int32 time;
		Common::String text;
	};

	RecordingOutput() : _clock(nullptr) {}

	void setClock(const int32 *clock) { _clock = clock; }

	void send(uint32 message) override {
		const uint8 status = (uint8)message;

		// The program changes and the channel pressure have one data byte
		Message entry;
		entry.time = _clock ? *_clock : 0;
		if ((status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0)
			entry.text = Common::String::format("%02x %02x", status, (uint)((message >> 8) & 0xFF));
		else
			entry.text = Common::String::format("%02x %02x %02x", status, (uint)((message >> 8) & 0xFF), (uint)((message >> 16) & 0xFF));

		messages.push_back(entry);
	}

	void sysEx(const byte *data, uint16 length) override {
		Message entry;
		entry.time = _clock ? *_clock : 0;
		entry.text = "sysex";
		for (uint16 i = 0; i < length; i++)
			entry.text += Common::String::format(" %02x", (uint)data[i]);

		messages.push_back(entry);
	}

	void clear() { messages.clear(); }

	// What was sent, a message to a line
	Common::String text() const {
		Common::String result;
		for (uint i = 0; i < messages.size(); i++)
			result += messages[i].text + "\n";

		return result;
	}

	Common::Array<Message> messages;

private:
	const int32 *_clock;
};

} // End of namespace QuickTimeModernMusicTest

#endif
