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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "audio/mixer_intern.h"
#include "common/array.h"
#include "common/fs.h"
#include "common/tokenizer.h"

#include "test/system/null_osystem.h"

#undef getenv

#include "video/quicktime/modern/dls_collection.h"
#include "video/quicktime/modern/dls_device_channels.h"
#include "video/quicktime/modern/dls_envelope.h"
#include "video/quicktime/modern/dls_lfo.h"
#include "video/quicktime/modern/dls_voice_math.h"
#include "video/quicktime/modern/soft_synth_device.h"
#include "video/quicktime/modern/synth_instrument.h"
#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/soft_synth5_bank.h"
#include "video/quicktime/modern/soft_synth5_live.h"
#include "video/quicktime/modern/soft_synth5_renderer.h"
#include "video/quicktime/modern/soft_synth5_reverb.h"

// The synthesizer of QuickTime 5 against the output of the original QuickTime. When
// QUICKTIME_MUSIC_BANK names the file of the instruments (or the folder that holds it) and
// QUICKTIME_SYNTH_REFS a folder with scripts (name.txt) and the samples that the original made from
// them (name.pcm, 16 bit stereo), the names in QUICKTIME_SYNTH5_SCRIPTS are played and compared.

namespace QuickTimeModernSynth5Test {

using namespace QuickTimeModern;

inline Common::String environment(const char *name) {
	const char *value = getenv(name);
	return value ? Common::String(value) : Common::String();
}

class System {
public:
	System() : _installed(false) {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!environment("QUICKTIME_MUSIC_BANK").empty()) {
			Common::install_null_g_system();
			_installed = true;
		}
#endif
	}

	~System() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_installed)
			Common::uninstall_null_g_system();
#endif
	}

private:
	bool _installed;
};

inline Common::SeekableReadStream *openBankFile() {
	const Common::String path = environment("QUICKTIME_MUSIC_BANK");
	if (path.empty())
		return nullptr;

	Common::FSNode node((Common::Path(path)));
	if (node.isDirectory()) {
		Common::FSNode direct = node.getChild("QuickTimeMusicalInstruments.qtx");
		node = direct.exists() ? direct : node.getChild("QuickTime").getChild("QuickTimeMusicalInstruments.qtx");
	}

	return node.exists() ? node.createReadStream() : nullptr;
}

struct Line {
	int64 frame;
	Common::String op;
	int32 channel;
	Common::Array<Common::String> args;
};

inline Common::SeekableReadStream *openFile(const Common::String &name) {
	Common::FSNode node = Common::FSNode(Common::Path(environment("QUICKTIME_SYNTH_REFS"))).getChild(name);
	return node.exists() ? node.createReadStream() : nullptr;
}

inline int64 parseNumber(const Common::String &text, int base = 10) {
	return (int64)strtoll(text.c_str(), nullptr, base);
}

// The calls of a script; the length is the last line of its header
inline bool readScript(const Common::String &name, Common::Array<Line> &lines, int64 &length) {
	Common::ScopedPtr<Common::SeekableReadStream> stream(openFile(name + ".txt"));
	if (!stream)
		return false;

	length = 0;

	while (!stream->eos()) {
		Common::String text = stream->readLine();
		const int hash = text.findFirstOf('#');
		if (hash >= 0)
			text = text.substr(0, hash);

		Common::Array<Common::String> tokens;
		Common::StringTokenizer tokenizer(text, " \t\r");
		while (!tokenizer.empty())
			tokens.push_back(tokenizer.nextToken());

		if (tokens.empty())
			continue;

		if (tokens[0] == "length") {
			length = parseNumber(tokens[1]);
			continue;
		}

		if (tokens[0] == "rate" || tokens[0] == "channels" || tokens[0] == "bits" || tokens.size() < 3)
			continue;

		Line line;
		line.frame = parseNumber(tokens[0]);
		line.op = tokens[1];
		line.channel = (int32)parseNumber(tokens[2]);

		for (uint i = 3; i < tokens.size(); i++)
			line.args.push_back(tokens[i]);

		lines.push_back(line);
	}

	return true;
}

inline bool makeCommand(const Line &line, SynthCommand &command) {
	command.channel = (uint32)line.channel;

	if (line.op == "open") {
		command.op = SynthCommand::kOpenChannel;
		command.request.polyphony = (int16)parseNumber(line.args[0]);
		command.request.synthesizerType = (uint32)parseNumber(line.args[2], 16);
		command.request.instrumentNumber = (uint32)parseNumber(line.args[3]);
		command.request.gmNumber = (uint32)parseNumber(line.args[4]);
	} else if (line.op == "close") {
		command.op = SynthCommand::kCloseChannel;
	} else if (line.op == "note") {
		command.op = SynthCommand::kPlayNote;
		command.a = (int32)parseNumber(line.args[0]);
		command.b = (int32)parseNumber(line.args[1]);
	} else if (line.op == "ctrl") {
		command.op = SynthCommand::kSetController;
		command.a = (int32)parseNumber(line.args[0]);
		command.b = (int32)parseNumber(line.args[1]);
	} else if (line.op == "instr") {
		command.op = SynthCommand::kSetInstrument;
		command.a = (int32)parseNumber(line.args[0]);
	} else if (line.op == "reset") {
		command.op = SynthCommand::kResetChannel;
	} else if (line.op == "volume") {
		command.op = SynthCommand::kSetVolume;
		command.a = (int32)parseNumber(line.args[0]);
	} else if (line.op == "balance") {
		command.op = SynthCommand::kSetBalance;
		command.a = (int32)parseNumber(line.args[0]);
	} else {
		return false;
	}

	return true;
}

// What was made, as 16 bit stereo frames
struct Rendering {
	Common::Array<int16> samples;
};

inline void advance(SynthRenderer &renderer, Rendering &out, int64 frames) {
	int16 block[256 * 2];

	while (frames > 0) {
		uint count = frames > 256 ? 256 : (uint)frames;

		renderer.render(block, count);

		for (uint i = 0; i < count * 2; i++)
			out.samples.push_back(block[i]);

		frames -= count;
	}
}

// Play the calls of a script on a device, from the main thread, with the stream read in slices; the
// calls of the script are at multiples of the slice
struct DevicePlayer {
	QuickTimeModern::SoftSynthDevice &device;
	Common::Array<int16> &out;
	int64 position;
	uint32 channels[256];

	DevicePlayer(QuickTimeModern::SoftSynthDevice &d, Common::Array<int16> &o) : device(d), out(o), position(0) {
		for (uint i = 0; i < ARRAYSIZE(channels); i++)
			channels[i] = 0;
	}

	void readUntil(int64 frame) {
		int16 block[256 * 2];

		while (position < frame) {
			device.stream().readBuffer(block, 256 * 2);

			for (uint i = 0; i < 256 * 2; i++)
				out.push_back(block[i]);

			position += 256;
		}
	}

	void apply(const Line &line) {
		const uint32 channel = (line.channel >= 0 && line.channel < 256) ? channels[line.channel] : 0;

		if (line.op == "open") {
			QuickTimeModern::TuneNoteRequest request;
			request.polyphony = (int16)parseNumber(line.args[0]);
			request.synthesizerType = (uint32)parseNumber(line.args[2], 16);
			request.instrumentNumber = (uint32)parseNumber(line.args[3]);
			request.gmNumber = (uint32)parseNumber(line.args[4]);

			if (line.channel >= 0 && line.channel < 256)
				channels[line.channel] = device.openChannel(request);
		} else if (line.op == "close") {
			device.closeChannel(channel);
		} else if (line.op == "note") {
			device.playNote(channel, (uint32)parseNumber(line.args[0]), (uint32)parseNumber(line.args[1]));
		} else if (line.op == "ctrl") {
			device.setController(channel, (int32)parseNumber(line.args[0]), (int32)parseNumber(line.args[1]));
		} else if (line.op == "instr") {
			device.setInstrument(channel, (uint32)parseNumber(line.args[0]));
		} else if (line.op == "reset") {
			device.resetChannel(channel);
		} else if (line.op == "volume") {
			device.setVolume(channel, (int32)parseNumber(line.args[0]));
		} else if (line.op == "balance") {
			device.setBalance(channel, (int32)parseNumber(line.args[0]));
		}
	}
};

// A synthesis that writes down, for every command, whether the instrument was prepared before the
// command was given and which command it was
class PreparingRenderer : public QuickTimeModern::SynthRenderer {
public:
	Common::Array<int> prepared;   // The ops that were prepared, in order.
	Common::Array<int> commands;   // The ops that were given, in order.

	uint rate() const override { return 44100; }
	uint sliceFrames() const override { return 128; }
	uint channelLimit() const override { return 4; }
	void prepare(const QuickTimeModern::SynthCommand &command) override { prepared.push_back((int)command.op); }
	void command(const QuickTimeModern::SynthCommand &command) override { commands.push_back((int)command.op); }
	void render(int16 *out, uint frames) override { memset(out, 0, frames * 2 * sizeof(int16)); }
};

inline DLSEffectProcessor *noEffect(float) {
	return nullptr;
}

} // End of namespace QuickTimeModernSynth5Test

class QuickTimeModernSoftSynth5TestSuite : public CxxTest::TestSuite {
	QuickTimeModernSynth5Test::System *_system;

public:
	void setUp() { _system = new QuickTimeModernSynth5Test::System(); }
	void tearDown() { delete _system; }

	void test_the_controller_curves() {
		using namespace QuickTimeModern;

		TS_ASSERT_DELTA(dlsControllerTransform(0.5f, false, false, kDLSCurveLinear), 0.5, 1e-9);
		TS_ASSERT_DELTA(dlsControllerTransform(0.5f, false, false, kDLSCurveConcave), 0.25, 1e-9);
		TS_ASSERT_DELTA(dlsControllerTransform(0.5f, false, true, kDLSCurveSwitch), 1.0, 1e-9);
		TS_ASSERT_DELTA(dlsControllerTransform(0.25f, true, false, kDLSCurveLinear), -0.5, 1e-9);
		TS_ASSERT_DELTA(dlsControllerTransform(0.75f, true, false, kDLSCurveLinear), 0.5, 1e-9);
		TS_ASSERT_EQUALS(dlsControllerTransform(0.5f, false, false, 9), 0.0);
		TS_ASSERT_EQUALS(dlsLinearToDecibels(0.0), -1000.0);
		TS_ASSERT_DELTA(dlsLinearToDecibels(0.1), -20.0, 1e-9);
		TS_ASSERT_DELTA(dlsDecibelsToLinear(-20.0), 0.1, 1e-9);
		TS_ASSERT_DELTA(dlsCentsToRatio(1200.0), 2.0, 1e-12);

		DLSWordController middle;
		middle.msb = 64;
		TS_ASSERT_DELTA(middle.evaluate(true, false, kDLSCurveLinear), 0.0, 1e-5);
		TS_ASSERT_EQUALS(dlsTruncate(1e30), 0);
		TS_ASSERT_EQUALS(dlsTruncate(-2.9), -2);
	}

	void test_the_envelope_goes_through_its_stages() {
		using namespace QuickTimeModern;

		DLSEnvelope envelope;
		envelope.params.delay = 0.0f;
		envelope.params.attack = 0.01f;
		envelope.params.hold = 0.0f;
		envelope.params.decay = 0.0f;
		envelope.params.sustain = 0.5f;
		envelope.params.release = 0.1f;
		envelope.sampleRate = 1000.0f;
		envelope.prepare();
		// The times are cut, and 0.01 as a float is a little below 0.01
		TS_ASSERT_EQUALS(envelope.attackSamples, 9);
		TS_ASSERT_EQUALS(envelope.decaySamples, 5);
		TS_ASSERT_EQUALS(envelope.releaseSamples, 100);
		TS_ASSERT_EQUALS(envelope.fastReleaseSamples, 4);

		envelope.timeToRelease = DLSEnvelope::kHeld;
		envelope.stage = DLSEnvelope::kStageDelay;
		envelope.stageRemaining = 0;

		int32 frames = 100;
		int32 taken = envelope.advance(&frames);
		TS_ASSERT_EQUALS(taken, 0);
		TS_ASSERT_EQUALS(envelope.stage, (int32)DLSEnvelope::kStageAttack);

		taken = envelope.advance(&frames);
		TS_ASSERT_EQUALS(taken, 9);
		TS_ASSERT_EQUALS(frames, 91);
		TS_ASSERT_EQUALS(envelope.target, 1.0f);

		// The hold starts at full level and has no length; the decay has the shortest one
		taken = envelope.advance(&frames);
		TS_ASSERT_EQUALS(taken, 0);
		TS_ASSERT_EQUALS(envelope.level, 1.0f);
		taken = envelope.advance(&frames);
		TS_ASSERT_EQUALS(taken, 5);
		TS_ASSERT_EQUALS(envelope.stage, (int32)DLSEnvelope::kStageSustain);

		// The sustain lasts until the time of the release
		envelope.timeToRelease = 20;
		taken = envelope.advance(&frames);
		TS_ASSERT_EQUALS(taken, 20);
		TS_ASSERT_EQUALS(envelope.timeToRelease, 0);
	}

	void test_the_oscillator_starts_after_its_delay() {
		using namespace QuickTimeModern;

		DLSLfo lfo;
		lfo.reset();
		TS_ASSERT_DELTA(lfo.delayRemaining, -0.01f, 1e-9f);
		lfo.advance(0.005f);
		TS_ASSERT_EQUALS(lfo.output, 0.0f);
		lfo.advance(0.005f);
		TS_ASSERT_EQUALS(lfo.output, 0.0f);

		// A quarter of a period of the sine is its top, as a controller value from 0 to 1
		lfo.advance(0.05f);
		TS_ASSERT_DELTA(lfo.phase, 0.25f, 1e-6f);
		lfo.advance(0.0f);
		TS_ASSERT_DELTA(lfo.output, 1.0f, 1e-4f);
	}

	void test_the_channels_of_the_pool() {
		using namespace QuickTimeModern;

		DLSChannelPool pool(nullptr);

		// The first 32 channels have a state of their own
		DLSChannelState *first = pool.channelState(3);
		TS_ASSERT(first);
		TS_ASSERT_EQUALS(first->index, 3);
		TS_ASSERT_EQUALS(pool.channelState(3), first);
		TS_ASSERT_EQUALS(first->volume.msb, 100);
		TS_ASSERT_EQUALS(first->pitchBendRange.msb, 2);

		// The drums
		TS_ASSERT_EQUALS(pool.channelState(9)->bankSelectLSB, 1);

		// A channel from 32 on takes a free state, and gives it back when its notes are over
		DLSChannelState *far = pool.acquire(100);
		TS_ASSERT(far);
		TS_ASSERT_EQUALS(far->index, 100);
		TS_ASSERT_EQUALS(far->referenceCount, 1);
		far->setVolumeMSB(10);
		TS_ASSERT_EQUALS(pool.release(100), far);
		TS_ASSERT_EQUALS(far->referenceCount, 0);
		TS_ASSERT_EQUALS(far->volume.msb, 100);

		// Data entry goes where the registered parameter says
		first->setRpnMSB(0);
		first->setRpnLSB(0);
		first->setDataEntryMSB(12);
		TS_ASSERT_EQUALS(first->pitchBendRange.msb, 12);
		first->setRpnLSB(2);
		first->setDataEntryMSB(70);
		TS_ASSERT_EQUALS(first->coarseTuneMSB, 70);
		first->resetControllers();
		TS_ASSERT_EQUALS(first->coarseTuneMSB, 64);
	}

	void test_the_instrument_numbers_map_to_patches() {
		using namespace QuickTimeModern;

		// General MIDI programs, the bank of the drums, bank variations
		TS_ASSERT_EQUALS(SoftSynth5Part::patchOfInstrumentNumber(1), 0);
		TS_ASSERT_EQUALS(SoftSynth5Part::patchOfInstrumentNumber(128), 127);
		TS_ASSERT_EQUALS(SoftSynth5Part::patchOfInstrumentNumber(16385), 128);
		TS_ASSERT_EQUALS(SoftSynth5Part::patchOfInstrumentNumber(129), 32768);
		TS_ASSERT_EQUALS(SoftSynth5Part::patchOfInstrumentNumber(0), -1);

		for (int32 number = 1; number <= 128; number++)
			TS_ASSERT_EQUALS(SoftSynth5Part::instrumentNumberOfPatch(SoftSynth5Part::patchOfInstrumentNumber(number)), number);

		TS_ASSERT_EQUALS(SoftSynth5Part::instrumentNumberOfPatch(128), 16385);
	}

	void test_a_tone_is_turned_into_an_instrument_number() {
		using namespace QuickTimeModern;

		uint32 number;
		int32 flags;

		SoftSynth5::findTone(false, 0, 5, &number, &flags);
		TS_ASSERT_EQUALS(number, 5u);
		TS_ASSERT_EQUALS(flags, 8);

		SoftSynth5::findTone(true, 129, 0, &number, &flags);
		TS_ASSERT_EQUALS(number, 129u);
		TS_ASSERT_EQUALS(flags, 9);

		// A number of the first range with a General MIDI number takes the General MIDI one
		SoftSynth5::findTone(false, 3, 16385, &number, &flags);
		TS_ASSERT_EQUALS(number, 16385u);

		SoftSynth5::findTone(false, 0x20005, 0, &number, &flags);
		TS_ASSERT_EQUALS(number, 5u);
		TS_ASSERT_EQUALS(flags, 9);
	}

	void test_the_conversion_to_16_bits_cuts_and_clamps() {
		using namespace QuickTimeModern;

		const float input[5] = {0.5f, -0.5f, 1.5f, -1.5f, 0.0000304f};
		int16 output[5];

		SoftSynth5::convertFloatsToSigned16(input, output, 5);
		TS_ASSERT_EQUALS(output[0], 16384);
		TS_ASSERT_EQUALS(output[1], -16384);
		TS_ASSERT_EQUALS(output[2], 32767);
		TS_ASSERT_EQUALS(output[3], -32768);
		TS_ASSERT_EQUALS(output[4], 0);
	}

	void test_the_bank_and_the_device_with_the_original_file() {
		using namespace QuickTimeModernSynth5Test;

		Common::ScopedPtr<Common::SeekableReadStream> file(openBankFile());
		if (!file)
			return;

		Common::ScopedPtr<QuickTimeModern::SynthBank> bank(QuickTimeModern::openDLSSynthBank(file.get()));
		TS_ASSERT(bank);
		if (!bank)
			return;

		file.release();
		TS_ASSERT_EQUALS(bank->kind(), QuickTimeModern::kBankDls);
		TS_ASSERT(bank->instrumentCount() > 128);

		const int piano = bank->findInstrument(1);
		TS_ASSERT(piano >= 0);
		TS_ASSERT_EQUALS(bank->instrumentNumber((uint)piano), 1u);
		TS_ASSERT(!bank->instrumentName((uint)piano).empty());
		TS_ASSERT_EQUALS(bank->findInstrument(0), -1);
		TS_ASSERT(bank->findInstrument(16385) >= 0);

		// The device through its stream makes what the renderer makes for the same commands
		QuickTimeModern::SynthRenderer *renderer = QuickTimeModern::createSoftSynth5Renderer(bank.get(), QuickTime::kVersion5_02, nullptr);
		TS_ASSERT(renderer);
		if (!renderer)
			return;

		QuickTimeModern::SoftSynthDevice device(nullptr, bank.release(), renderer);
		device.stream().setLatency(0);

		QuickTimeModern::TuneNoteRequest request;
		request.polyphony = 4;
		request.gmNumber = 1;
		const uint32 channel = device.openChannel(request);
		TS_ASSERT(channel);
		device.playNote(channel, 60, 100);

		Common::Array<int16> streamed;
		streamed.resize(256 * 2 * 8);
		TS_ASSERT_EQUALS(device.stream().readBuffer(&streamed[0], streamed.size()), (int)streamed.size());

		bool sounding = false;
		for (uint i = 0; i < streamed.size(); i++)
			sounding = sounding || streamed[i] != 0;

		TS_ASSERT(sounding);
		TS_ASSERT_EQUALS(device.openChannelCount(), 1u);
		device.closeChannel(channel);
	}

	// The frames until the first sample that is not 0
	static int32 firstSound(QuickTimeModern::SynthRenderer &renderer, int32 frames) {
		int16 block[256 * 2];
		int32 position = 0;
		int32 first = -1;

		while (position < frames) {
			renderer.render(block, 256);

			for (uint i = 0; first < 0 && i < 256 * 2; i++) {
				if (block[i])
					first = position + (int32)(i / 2);
			}

			position += 256;
		}

		return first;
	}

	void test_the_synthesizer_plays_through_the_graph() {
		using namespace QuickTimeModernSynth5Test;

		Common::ScopedPtr<Common::SeekableReadStream> file(openBankFile());
		if (!file)
			return;

		QuickTimeModern::DLSCollection collection;
		TS_ASSERT(collection.open(file.release(), DisposeAfterUse::YES));

		QuickTimeModern::SoftSynth5LiveRenderer renderer(&collection, 22050.0);
		TS_ASSERT_EQUALS(renderer.rate(), 22050u);
		TS_ASSERT_EQUALS(renderer.sliceFrames(), 256u);

		QuickTimeModern::SynthCommand open;
		open.op = QuickTimeModern::SynthCommand::kOpenChannel;
		open.channel = 1;
		open.request.polyphony = 4;
		open.request.gmNumber = 1;
		renderer.command(open);

		// Nothing sounds before the note, and the note starts in the next block
		TS_ASSERT_EQUALS(firstSound(renderer, 2048), -1);

		QuickTimeModern::SynthCommand note;
		note.op = QuickTimeModern::SynthCommand::kPlayNote;
		note.channel = 1;
		note.a = 60;
		note.b = 100;
		renderer.command(note);

		const int32 first = firstSound(renderer, 2048);
		TS_ASSERT(first >= 0 && first < 512);

		// A note long after starts where the graph is: the blocks made before do not delay it
		note.b = 0;
		renderer.command(note);
		firstSound(renderer, 22050 * 4);
		note.b = 100;
		renderer.command(note);

		int32 startTime = -1;
		for (int i = 0; i < QuickTimeModern::DLSVoiceManager::kVoiceCount; i++) {
			const QuickTimeModern::DLSVoice &voice = renderer.synth().device()->voiceManager()->voice(i);
			if (voice.isActive() && !voice.releasing)
				startTime = voice.startTime;
		}

		TS_ASSERT(startTime >= 0);
		TS_ASSERT_DELTA((double)startTime, (double)renderer.graph()->framesRendered(), 512.0);
	}

	// The device that createMusicDevice makes for 5.0.2 with the synthesizer started offline, which
	// plays what the original plays for the same calls (the scripts have their calls at the starts
	// of the blocks of 256 frames); QUICKTIME_SYNTH5_DEVICE_SCRIPTS names them
	void test_the_reference_scripts_through_the_device() {
		using namespace QuickTimeModernSynth5Test;

		const Common::String names = environment("QUICKTIME_SYNTH5_DEVICE_SCRIPTS");
		const Common::String bankPath = environment("QUICKTIME_MUSIC_BANK");
		if (names.empty() || bankPath.empty() || environment("QUICKTIME_SYNTH_REFS").empty())
			return;

		Audio::MixerImpl mixer(44100, true, 1024);
		mixer.setReady(true);

		QuickTimeModern::SynthBackends offline;
		offline.dls.openBank = QuickTimeModern::openDLSSynthBank;
		offline.dls.createRenderer = QuickTimeModern::createSoftSynth5Renderer;

		Common::StringTokenizer tokenizer(names, " ,");
		while (!tokenizer.empty()) {
			const Common::String name = tokenizer.nextToken();
			Common::Array<Line> lines;
			int64 length;

			if (!readScript(name, lines, length)) {
				TS_FAIL("no script");
				continue;
			}

			QuickTimeModern::MusicDeviceSetup setup;
			setup.version = QuickTime::kVersion5_02;
			setup.mixer = &mixer;
			setup.backends = &offline;
			setup.search.configured = Common::Path(bankPath);

			Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
			TS_ASSERT(device);
			if (!device || device->kind() != QuickTimeModern::MusicDevice::kSoftware) {
				TS_FAIL("no software device");
				continue;
			}

			QuickTimeModern::SoftSynthDevice &software = *static_cast<QuickTimeModern::SoftSynthDevice *>(device.get());
			software.stream().setLatency(0);
			TS_ASSERT_EQUALS(software.stream().getRate(), 44100);

			Rendering rendering;
			DevicePlayer player(software, rendering.samples);

			for (uint i = 0; i < lines.size(); i++) {
				player.readUntil(lines[i].frame);
				player.apply(lines[i]);
			}

			player.readUntil(length);

			Common::ScopedPtr<Common::SeekableReadStream> reference(openFile(name + ".pcm"));
			if (!reference) {
				TS_FAIL("no reference");
				continue;
			}

			const uint32 referenceSamples = reference->size() / 2;
			uint32 different = 0;
			int32 maximum = 0;
			const uint32 count = MIN<uint32>(referenceSamples, rendering.samples.size());

			for (uint32 i = 0; i < count; i++) {
				int32 difference = (int32)(int16)reference->readUint16LE() - rendering.samples[i];

				if (difference < 0)
					difference = -difference;

				if (difference)
					different++;

				if (difference > maximum)
					maximum = difference;
			}

			TS_ASSERT_EQUALS(rendering.samples.size(), referenceSamples);
			TS_ASSERT_EQUALS(different, 0u);
			TS_ASSERT_LESS_THAN_EQUALS(maximum, 1);
		}
	}

	// The device that is made for 5.0.2 plays through the audio units, at their rate, and a note
	// that is given long after the start begins where the graph is
	void test_a_live_device_starts_a_note_at_the_sample_of_the_graph() {
		using namespace QuickTimeModernSynth5Test;

		const Common::String bankPath = environment("QUICKTIME_MUSIC_BANK");
		if (bankPath.empty())
			return;

		Audio::MixerImpl mixer(44100, true, 1024);
		mixer.setReady(true);

		QuickTimeModern::MusicDeviceSetup setup;
		setup.version = QuickTime::kVersion5_02;
		setup.mixer = &mixer;
		setup.search.configured = Common::Path(bankPath);

		Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device);
		if (!device || device->kind() != QuickTimeModern::MusicDevice::kSoftware) {
			TS_FAIL("no software device");
			return;
		}

		QuickTimeModern::SoftSynthDevice &software = *static_cast<QuickTimeModern::SoftSynthDevice *>(device.get());
		software.stream().setLatency(0);
		TS_ASSERT_EQUALS(software.stream().getRate(), 22050);

		QuickTimeModern::SoftSynth5LiveRenderer *renderer = static_cast<QuickTimeModern::SoftSynth5LiveRenderer *>(software.renderer());
		TS_ASSERT(renderer);
		if (!renderer)
			return;

		QuickTimeModern::TuneNoteRequest request;
		request.polyphony = 4;
		request.gmNumber = 1;

		const uint32 channel = software.openChannel(request);
		TS_ASSERT(channel);

		Common::Array<int16> block;
		block.resize(256 * 2);

		for (int i = 0; i < 22050 * 4 / 256; i++)
			software.stream().readBuffer(&block[0], block.size());

		software.playNote(channel, 60, 100);
		software.stream().readBuffer(&block[0], block.size());

		int32 startTime = -1;
		for (int i = 0; i < QuickTimeModern::DLSVoiceManager::kVoiceCount; i++) {
			const QuickTimeModern::DLSVoice &voice = renderer->synth().device()->voiceManager()->voice(i);
			if (voice.isActive() && !voice.releasing)
				startTime = voice.startTime;
		}

		TS_ASSERT(startTime >= 0);
		TS_ASSERT_DELTA((double)startTime, (double)renderer->graph()->framesRendered(), 512.0);
	}

	void test_the_device_prepares_the_instrument_before_it_gives_the_command() {
		using namespace QuickTimeModernSynth5Test;
		using QuickTimeModern::SynthCommand;

		PreparingRenderer *renderer = new PreparingRenderer();
		QuickTimeModern::SoftSynthDevice device(nullptr, nullptr, renderer);
		device.stream().setLatency(0);

		QuickTimeModern::TuneNoteRequest request;
		request.gmNumber = 1;

		const uint32 channel = device.openChannel(request);
		TS_ASSERT(channel);
		TS_ASSERT_EQUALS(renderer->prepared.size(), 1u);
		TS_ASSERT_EQUALS(renderer->commands.size(), 0u);

		device.setInstrument(channel, 5);
		device.playNote(channel, 60, 100);
		TS_ASSERT_EQUALS(renderer->prepared.size(), 3u);
		TS_ASSERT_EQUALS(renderer->prepared[0], (int)SynthCommand::kOpenChannel);
		TS_ASSERT_EQUALS(renderer->prepared[1], (int)SynthCommand::kSetInstrument);
		TS_ASSERT_EQUALS(renderer->commands.size(), 0u);

		// The commands are given when the stream gets to them
		int16 block[128 * 2];
		device.stream().readBuffer(block, 128 * 2);
		TS_ASSERT_EQUALS(renderer->commands.size(), 3u);
	}

	// An instrument that was read ahead is the one that the synthesizer then finds
	void test_an_instrument_of_the_wavetable_bank_is_read_ahead() {
		using namespace QuickTimeModernSynth5Test;

		const Common::String path = environment("QUICKTIME_MUSIC_BANK_SSAI");
		if (path.empty())
			return;

		Common::FSNode node((Common::Path(path)));
		if (!node.exists())
			return;

		Common::ScopedPtr<QuickTimeModern::SsaiBank> bank(QuickTimeModern::SsaiBank::open(node.createReadStream()));
		TS_ASSERT(bank);
		if (!bank)
			return;

		QuickTimeModern::SynthInstrumentCache ahead(bank.get(), 44100 << 16);
		QuickTimeModern::SynthInstrumentCache lazy(bank.get(), 44100 << 16);
		ahead.prepare(1);

		int32 resolved = 0;
		int32 error = 0;
		TS_ASSERT_EQUALS(ahead.resolve(1, resolved), 0);
		const int32 entryAhead = ahead.acquire(resolved, error);
		TS_ASSERT_EQUALS(error, 0);
		TS_ASSERT_EQUALS(lazy.resolve(1, resolved), 0);
		const int32 entryLazy = lazy.acquire(resolved, error);
		TS_ASSERT_EQUALS(error, 0);
		TS_ASSERT(entryAhead > 0 && entryLazy > 0);
		TS_ASSERT_EQUALS(ahead.instrument(entryAhead)->regions.size(), lazy.instrument(entryLazy)->regions.size());
	}

	void test_the_scripts_match_the_reference() {
		using namespace QuickTimeModernSynth5Test;

		const Common::String names = environment("QUICKTIME_SYNTH5_SCRIPTS");
		if (names.empty() || environment("QUICKTIME_SYNTH_REFS").empty())
			return;

		Common::ScopedPtr<Common::SeekableReadStream> bankFile(openBankFile());
		if (!bankFile)
			return;

		DLSCollection collection;
		TS_ASSERT(collection.open(bankFile.release(), DisposeAfterUse::YES));

		Common::StringTokenizer tokenizer(names, " ,");
		while (!tokenizer.empty()) {
			const Common::String name = tokenizer.nextToken();
			Common::Array<Line> lines;
			int64 length;

			if (!readScript(name, lines, length)) {
				TS_FAIL("no script");
				continue;
			}

			SoftSynth5Renderer renderer(&collection, environment("QUICKTIME_SYNTH5_DRY").empty() ? makeMatrixReverbEffect : noEffect, 44100);
			Rendering rendering;
			int64 position = 0;

			for (uint i = 0; i < lines.size(); i++) {
				if (lines[i].frame > position) {
					advance(renderer, rendering, lines[i].frame - position);
					position = lines[i].frame;
				}

				SynthCommand command;
				if (makeCommand(lines[i], command))
					renderer.command(command);
			}

			if (length > position)
				advance(renderer, rendering, length - position);

			Common::ScopedPtr<Common::SeekableReadStream> reference(openFile(name + ".pcm"));
			if (!reference) {
				TS_TRACE((name + ": no reference").c_str());
				continue;
			}

			const uint32 referenceSamples = reference->size() / 2;
			uint32 different = 0;
			int32 maximum = 0;
			uint32 firstDifference = 0;
			const uint32 count = MIN<uint32>(referenceSamples, rendering.samples.size());

			for (uint32 i = 0; i < count; i++) {
				int32 expected = (int16)reference->readUint16LE();
				int32 difference = expected - rendering.samples[i];

				if (difference < 0)
					difference = -difference;

				if (difference) {
					if (!different)
						firstDifference = i;

					different++;
				}

				if (difference > maximum)
					maximum = difference;
			}

			TS_TRACE(Common::String::format("%s: %u samples (reference %u), %u differ, largest difference %d, first at %u", name.c_str(),
					rendering.samples.size(), referenceSamples, different, maximum, firstDifference).c_str());
			TS_ASSERT_EQUALS(rendering.samples.size(), referenceSamples);
			TS_ASSERT_LESS_THAN_EQUALS(maximum, 1);
		}
	}
};
