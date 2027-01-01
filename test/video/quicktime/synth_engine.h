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

// Tests of the software synthesizer of QuickTime 3.0 and 4.1.2.
//
// The reference data are the output of the original synthesizer for the same instruments: a script
// of calls on the parts with the time of each (<name>.eng), and the MD5 of every slice of 128
// frames that the original made for it (<name>.slices). QUICKTIME_SYNTH_REFS names the folder that
// holds them with the tables of the synthesizer (htab.bin, sskn_global.bin, sskn_part.bin);
// QUICKTIME_MUSIC_BANK names the instrument bank of the release (the file
// QuickTimeMusicalInstruments.qtx, or its folder). Without them the tests that need them pass at
// once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/file.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "video/quicktime/modern/bank_ssai.h"
#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/synth_data.h"
#include "video/quicktime/modern/synth_engine.h"
#include "video/quicktime/modern/synth_math.h"
#include "video/quicktime/modern/synth_renderer.h"

namespace QuickTimeSynthEngineTest {

using namespace QuickTimeModern;

typedef Common::Array<Common::String> Lines;

inline Lines splitLines(const Common::Array<byte> &bytes) {
	Lines lines;
	Common::String current;
	for (uint i = 0; i < bytes.size(); i++) {
		if (bytes[i] == '\n') {
			lines.push_back(current);
			current.clear();
		} else if (bytes[i] != '\r') {
			current += (char)bytes[i];
		}
	}

	if (!current.empty())
		lines.push_back(current);

	return lines;
}

inline bool readLines(const Common::String &path, Lines &lines) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return false;

	lines = splitLines(bytes);
	return true;
}

// The bank file: the name of the file, or of the folder that holds it.
inline SsaiBank *openBank(const Common::String &path) {
	Common::FSNode node{Common::Path(path)};
	if (node.isDirectory())
		node = node.getChild("QuickTimeMusicalInstruments.qtx");

	Common::SeekableReadStream *stream = node.createReadStream();
	return stream ? SsaiBank::open(stream) : nullptr;
}

// Plays a script of calls on an engine and compares every slice it makes with the reference.
struct ScriptResult {
	uint slices;
	uint matching;
	int firstDifference;      // The slice, -1 for none.
	Common::String note;
	Common::String errors;

	ScriptResult() : slices(0), matching(0), firstDifference(-1) {}
};

inline ScriptResult runScript(SynthEngine &engine, const Lines &script, const Lines &slices, Common::WriteStream *dump = nullptr) {
	ScriptResult result;
	uint32 position = 0;   // The frame at which the next slice starts.

	for (uint i = 0; i <= script.size(); i++) {
		int32 a = 0, b = 0, c = 0;
		char word[16] = "";

		if (i < script.size() && sscanf(script[i].c_str(), "%15s %d %d %d", word, &a, &b, &c) < 1)
			continue;

		Common::String op = i < script.size() ? word : "end";

		if (op == "time") {
			// Slices are made while a whole one fits before the time
			while (position + SynthEngine::kSliceFrames < (uint32)a) {
				int16 out[SynthEngine::kSliceFrames * 2];
				engine.renderSlice(out);

				byte bytes[SynthEngine::kSliceFrames * 4];
				for (uint k = 0; k < SynthEngine::kSliceFrames * 2; k++)
					WRITE_LE_INT16(bytes + k * 2, out[k]);

				if (dump)
					dump->write(bytes, sizeof(bytes));

				Common::MemoryReadStream stream(bytes, sizeof(bytes));
				Common::String md5 = Common::computeStreamMD5AsString(stream);
				uint index = result.slices++;

				if (index < slices.size() && slices[index].hasSuffix(md5.c_str())) {
					result.matching++;
				} else if (result.firstDifference < 0) {
					result.firstDifference = index;
					result.note = Common::String::format("slice %u (frame %u)", index, position);
				}

				position += SynthEngine::kSliceFrames;
			}
		} else if (op == "part") {
			engine.setPart(a, b, c);
		} else if (op == "instr") {
			int32 error = engine.setPartInstrumentNumber(a, (uint32)b);
			if (error && result.errors.empty())
				result.errors = Common::String::format("instrument %x of part %d: error %x at frame %u", b, a, (uint32)error, position);
		} else if (op == "ctrl") {
			engine.setPartController(a, b, c);
		} else if (op == "note") {
			engine.playNote(a, b, c);
		} else if (op == "reset") {
			engine.resetPart(a);
		} else if (op == "pknob") {
			engine.setPartKnob(a, b, c);
		} else if (op == "knob") {
			engine.setKnob(a, b);
		} else if (op == "tune") {
			engine.setMasterTune((uint16)a);
		}
	}

	return result;
}

// Plays a script of the calls that a tune player makes on its note channels through the renderer of
// the software device, the way the original replays them: a call takes effect before the slice
// that holds its time.
inline ScriptResult runChannelScript(SoftwareSynthRenderer &renderer, const Lines &script, const Lines &slices) {
	ScriptResult result;
	uint32 position = 0;
	int64 length = 0;
	int64 now = 0;

	for (uint i = 0; i <= script.size(); i++) {
		long long frame = 0;
		char word[16] = "";
		int channel = 0;
		long long a = 0, b = 0, d = 0, e = 0;
		char type[16] = "";

		bool last = i == script.size();
		if (!last) {
			if (sscanf(script[i].c_str(), "length %lld", &length) == 1)
				continue;

			if (sscanf(script[i].c_str(), "%lld %15s", &frame, word) != 2)
				continue;
		} else {
			frame = length;
		}

		while (frame > now && (int64)position + SynthEngine::kSliceFrames < frame) {
			int16 out[SynthEngine::kSliceFrames * 2];
			renderer.render(out, SynthEngine::kSliceFrames);

			byte bytes[SynthEngine::kSliceFrames * 4];
			for (uint k = 0; k < SynthEngine::kSliceFrames * 2; k++)
				WRITE_LE_INT16(bytes + k * 2, out[k]);

			Common::MemoryReadStream stream(bytes, sizeof(bytes));
			Common::String md5 = Common::computeStreamMD5AsString(stream);
			uint index = result.slices++;

			if (index < slices.size() && slices[index].hasSuffix(md5.c_str())) {
				result.matching++;
			} else if (result.firstDifference < 0) {
				result.firstDifference = index;
				result.note = Common::String::format("slice %u (frame %u)", index, position);
			}

			position += SynthEngine::kSliceFrames;
		}

		if (frame > now)
			now = frame;

		if (last)
			break;

		Common::String op = word;
		SynthCommand command;
		command.dueFrame = frame;

		if (op == "open") {
			if (sscanf(script[i].c_str(), "%*d %*s %d %lld %lld %15s %lld %lld", &channel, &a, &b, type, &d, &e) != 6)
				continue;

			command.op = SynthCommand::kOpenChannel;
			command.channel = channel;
			command.request.polyphony = (int16)a;
			command.request.synthesizerType = (uint32)strtoul(type, nullptr, 16);
			command.request.instrumentNumber = (uint32)d;
			command.request.gmNumber = (uint32)e;
		} else if (sscanf(script[i].c_str(), "%*d %*s %d %lld %lld", &channel, &a, &b) >= 1) {
			command.channel = channel;
			command.a = (int32)a;
			command.b = (int32)b;

			if (op == "close")
				command.op = SynthCommand::kCloseChannel;
			else if (op == "note")
				command.op = SynthCommand::kPlayNote;
			else if (op == "ctrl")
				command.op = SynthCommand::kSetController;
			else if (op == "instr")
				command.op = SynthCommand::kSetInstrument;
			else if (op == "reset")
				command.op = SynthCommand::kResetChannel;
			else if (op == "volume")
				command.op = SynthCommand::kSetVolume;
			else if (op == "balance")
				command.op = SynthCommand::kSetBalance;
			else
				continue;
		} else {
			continue;
		}

		renderer.command(command);
	}

	return result;
}

} // End of namespace QuickTimeSynthEngineTest

class QuickTimeSynthMathTestSuite : public CxxTest::TestSuite {
public:
	void testSaturatingAdd() {
		using namespace QuickTimeModern;
		TS_ASSERT_EQUALS(synthSaturatingAdd(0x7FFFFFFF, 1), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(synthSaturatingAdd((int32)0x80000000, -1), (int32)0x80000000);
		TS_ASSERT_EQUALS(synthSaturatingAdd(100, -300), -200);
	}

	void testLogAndExponent() {
		using namespace QuickTimeModern;
		TS_ASSERT_EQUALS(synthFixLog2(0x10000), 0);
		TS_ASSERT_EQUALS(synthFixLog2(0x20000), 0x10000);
		TS_ASSERT_EQUALS(synthFixExp2(0), 0x10000);
		TS_ASSERT_EQUALS(synthFixExp2(0x10000), 0x20000);
		TS_ASSERT_EQUALS(synthFixExp2(-0x10000), 0x8000);
		TS_ASSERT_EQUALS(synthFixExp2(16 << 16), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(synthFixExp2(-(17 << 16)), 0);
		TS_ASSERT_EQUALS(synthFixPow(0x20000, 0x30000), 0x80000);
	}

	void testMulDivRound() {
		using namespace QuickTimeModern;
		TS_ASSERT_EQUALS(synthMulDivRound(10, 3, 4), 8);       // 7.5 rounds to 8
		TS_ASSERT_EQUALS(synthMulDivRound(-10, 3, 4), -8);
		TS_ASSERT_EQUALS(synthMulDivRound(10, -3, -4), 8);
		TS_ASSERT_EQUALS(synthMulDivRound(5, 5, 0), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(synthMulDivRound(0x40000000, 4, 1), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(synthMulDivRound(-0x40000000, 4, 1), (int32)0x80000000);
		TS_ASSERT_EQUALS(synthUnsignedMulDiv(0x10000, 0x20000, 0x10000), 0x20000);
		TS_ASSERT_EQUALS(synthUnsignedMulDiv(0xFFFFFFFF, 0xFFFFFFFF, 1), 0x7FFFFFFF);
	}

	void testFracCos() {
		using namespace QuickTimeModern;
		TS_ASSERT_EQUALS(synthFracCos(0), 0x40000000);
		TS_ASSERT_EQUALS(synthFracCos(0xC910 * 4), -0x40000000);   // half a turn
		TS_ASSERT(abs(synthFracCos(0xC910 * 2)) < 4);              // a quarter turn
	}
};

class QuickTimeSynthEngineTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void testReferenceScripts() {
		using namespace QuickTimeSynthEngineTest;

		Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_REFS");
		Common::String bankFolder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MUSIC_BANK");
		if (refs.empty() || bankFolder.empty())
			return;

		Common::Array<byte> tuning, globalKnobs, partKnobs;
		TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(refs + "/htab.bin", tuning));
		TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(refs + "/sskn_global.bin", globalKnobs));
		TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(refs + "/sskn_part.bin", partKnobs));

		Common::MemoryReadStream tuningStream(tuning.data(), tuning.size());
		Common::MemoryReadStream globalStream(globalKnobs.data(), globalKnobs.size());
		Common::MemoryReadStream partStream(partKnobs.data(), partKnobs.size());
		QuickTimeModern::SynthData data;
		TS_ASSERT(data.load(tuningStream, globalStream, partStream));

		Common::ScopedPtr<SsaiBank> bank(openBank(bankFolder));
		TS_ASSERT(bank);
		if (!bank)
			return;

		Lines names;
		readLines(refs + "/scripts.txt", names);
		Common::String only = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_ONLY");

		for (uint n = 0; n < names.size(); n++) {
			if (!only.empty() && only != names[n])
				continue;

			Lines script, slices;
			if (!readLines(refs + "/" + names[n] + ".eng", script) || !readLines(refs + "/" + names[n] + ".slices", slices))
				continue;

			// The first line of a script says the rate
			uint rate = 44100;
			if (!script.empty() && script[0].hasPrefix("rate ")) {
				rate = atoi(script[0].c_str() + 5);
				script.remove_at(0);
			}

			QuickTimeModern::SynthEngine engine(data, bank.get(), rate, QuickTime::kVersion3_0);
			Common::DumpFile dumpFile;
			Common::String dumpPath = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_DUMP");
			bool dumping = !dumpPath.empty() && dumpFile.open(Common::Path(dumpPath));
			ScriptResult result = runScript(engine, script, slices, dumping ? &dumpFile : nullptr);

			Common::String message = Common::String::format("%s: %u slices, %u equal, first difference: %s", names[n].c_str(), result.slices, result.matching,
					result.firstDifference < 0 ? "none" : result.note.c_str());
			message += " " + result.errors;
			if (!QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_VERBOSE").empty())
				TS_WARN(message.c_str());

			TSM_ASSERT_EQUALS(message.c_str(), result.matching, result.slices);
		}
	}

	// The calls of the note channels of a tune player through the renderer of the device
	void testChannelScripts() {
		using namespace QuickTimeSynthEngineTest;

		Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_REFS");
		Common::String bankFolder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MUSIC_BANK");
		if (refs.empty() || bankFolder.empty())
			return;

		Common::ScopedPtr<SsaiBank> bank(openBank(bankFolder));
		TS_ASSERT(bank);
		if (!bank)
			return;

		Lines names;
		readLines(refs + "/channel_scripts.txt", names);

		for (uint n = 0; n < names.size(); n++) {
			Lines script, slices;
			if (!readLines(refs + "/" + names[n] + ".txt", script) || !readLines(refs + "/" + names[n] + ".slices", slices))
				continue;

			Common::Array<byte> tuning, globalKnobs, partKnobs;
			TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(refs + "/htab.bin", tuning));
			TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(refs + "/sskn_global.bin", globalKnobs));
			TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(refs + "/sskn_part.bin", partKnobs));
			Common::MemoryReadStream tuningStream(tuning.data(), tuning.size());
			Common::MemoryReadStream globalStream(globalKnobs.data(), globalKnobs.size());
			Common::MemoryReadStream partStream(partKnobs.data(), partKnobs.size());
			QuickTimeModern::SynthData *data = new QuickTimeModern::SynthData();
			TS_ASSERT(data->load(tuningStream, globalStream, partStream));

			QuickTimeModern::SoftwareSynthRenderer renderer(data, bank.get(), 44100, QuickTime::kVersion3_0);
			ScriptResult result = runChannelScript(renderer, script, slices);

			Common::String message = Common::String::format("%s: %u slices, %u equal, first difference: %s", names[n].c_str(), result.slices,
					result.matching, result.firstDifference < 0 ? "none" : result.note.c_str());
			if (!QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_VERBOSE").empty())
				TS_WARN(message.c_str());

			TSM_ASSERT_EQUALS(message.c_str(), result.matching, result.slices);
		}
	}
};
