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

// The software synthesizer as a device of the music: the choice of createMusicDevice with the
// tables in a resource pack and a real instrument bank, and the sound that the device makes for the
// calls of a tune player, which is that of the original for the same calls.
//
// QUICKTIME_MUSIC_BANK names the bank of the release (QuickTimeMusicalInstruments.qtx, or its
// folder) and QUICKTIME_SYNTH_REFS a folder with the tables (htab.bin, sskn_global.bin,
// sskn_part.bin; or the resource pack synth_tables.dat) and the scripts of note channel calls with
// the MD5 of every slice that the original made (na_<name>.txt, na_<name>.slices). Without them the
// tests pass at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "audio/mixer_intern.h"
#include "common/md5.h"
#include "common/memstream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_music_support.h"
#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/music_tune.h"
#include "video/quicktime/modern/soft_synth_device.h"
#include "video/quicktime/resources.h"

namespace QuickTimeSynthDeviceTest {

typedef Common::Array<Common::String> Lines;

inline bool readLines(const Common::String &path, Lines &lines) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return false;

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

	return true;
}

// A resource pack in memory with the three tables for the two releases that have the synthesizer
inline bool makePack(const Common::String &refs, Common::Array<byte> &pack) {
	static const struct {
		const char *file;
		const char *module;
		uint16 id;
	} tables[] = {{"htab.bin", "htab", 19033}, {"sskn_global.bin", "SSkn", 19038}, {"sskn_part.bin", "SSkn", 19039}};

	QuickTime::ResourcePackWriter writer;
	for (uint i = 0; i < ARRAYSIZE(tables); i++) {
		Common::Array<byte> data;
		if (!QuickTimeAtomsFiles::readWholeFile(refs + "/" + tables[i].file, data))
			return false;

		writer.addData(QuickTime::kVersion3_0, tables[i].module, tables[i].id, data.data(), data.size());
		writer.addData(QuickTime::kVersion4_12, tables[i].module, tables[i].id, data.data(), data.size());
	}

	Common::MemoryWriteStreamDynamic out(DisposeAfterUse::NO);
	writer.write(out);
	pack.resize(out.size());
	memcpy(pack.data(), out.getData(), out.size());
	free(const_cast<byte *>(out.getData()));
	return true;
}

inline QuickTimeModern::SoftSynthDevice *asSoftware(QuickTimeModern::MusicDevice *device) {
	return static_cast<QuickTimeModern::SoftSynthDevice *>(device);
}

// Read slices of the stream: the original makes the slices for a call that has the time of the
// frame before the ones that follow; the stream has the call at the slice that starts at its
// position
struct Player {
	Player(QuickTimeModern::SoftSynthDevice &device, const Lines &slices) : device(device), slices(slices), position(0), made(0), equal(0), first(-1) {
		device.stream().setLatency(0);
	}

	void readUntil(int64 frame) {
		while ((int64)position + 128 < frame)
			readSlice();
	}

	void readSlice() {
		int16 out[256];
		device.stream().readBuffer(out, 256);

		byte bytes[512];
		for (uint k = 0; k < 256; k++)
			WRITE_LE_INT16(bytes + k * 2, out[k]);

		Common::MemoryReadStream stream(bytes, sizeof(bytes));
		Common::String md5 = Common::computeStreamMD5AsString(stream);
		if (made < slices.size() && slices[made].hasSuffix(md5.c_str()))
			equal++;
		else if (first < 0)
			first = made;

		made++;
		position += 128;
	}

	QuickTimeModern::SoftSynthDevice &device;
	const Lines &slices;
	uint64 position;
	uint made;
	uint equal;
	int first;
};

// The calls of a script of note channels on a device
inline void playScript(Player &player, const Lines &script) {
	QuickTimeModern::SoftSynthDevice &device = player.device;
	uint32 channels[256];
	memset(channels, 0, sizeof(channels));
	long long length = 0;

	for (uint i = 0; i <= script.size(); i++) {
		long long frame = length;
		char word[16] = "";
		int channel = 0;
		long long a = 0, b = 0, d = 0, e = 0;
		char type[16] = "";

		if (i < script.size()) {
			if (sscanf(script[i].c_str(), "length %lld", &length) == 1)
				continue;

			if (sscanf(script[i].c_str(), "%lld %15s", &frame, word) != 2)
				continue;
		}

		player.readUntil(frame);
		if (i == script.size())
			break;

		Common::String op = word;
		if (op == "open") {
			QuickTimeModern::TuneNoteRequest request;
			if (sscanf(script[i].c_str(), "%*d %*s %d %lld %lld %15s %lld %lld", &channel, &a, &b, type, &d, &e) != 6 || channel < 0 || channel > 255)
				continue;

			request.polyphony = (int16)a;
			request.synthesizerType = (uint32)strtoul(type, nullptr, 16);
			request.instrumentNumber = (uint32)d;
			request.gmNumber = (uint32)e;
			channels[channel] = device.openChannel(request);
		} else if (sscanf(script[i].c_str(), "%*d %*s %d %lld %lld", &channel, &a, &b) >= 1 && channel >= 0 && channel < 256) {
			if (op == "close") {
				device.closeChannel(channels[channel]);
				channels[channel] = 0;
			} else if (op == "note") {
				device.playNote(channels[channel], (uint32)a, (uint32)b);
			} else if (op == "ctrl") {
				device.setController(channels[channel], (int32)a, (int32)b);
			} else if (op == "reset") {
				device.resetChannel(channels[channel]);
			} else if (op == "volume") {
				device.setVolume(channels[channel], (int32)a);
			} else if (op == "balance") {
				device.setBalance(channels[channel], (int32)a);
			} else if (op == "instr") {
				device.setInstrument(channels[channel], (uint32)a);
			}
		}
	}
}

} // End of namespace QuickTimeSynthDeviceTest

class QuickTimeSynthDeviceTestSuite : public CxxTest::TestSuite {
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

	// The software device is chosen for the releases that have the bank, with the pack that has the
	// tables; without the tables, or without the bank, the device is the one of the host
	void testChoice() {
		using namespace QuickTimeSynthDeviceTest;

		Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_REFS");
		Common::String bank = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MUSIC_BANK");
		if (refs.empty() || bank.empty())
			return;

		Common::Array<byte> packBytes;
		TS_ASSERT(makePack(refs, packBytes));
		Common::MemoryReadStream packStream(packBytes.data(), packBytes.size());
		Common::ScopedPtr<QuickTime::ResourcePack> pack(QuickTime::ResourcePack::open(packStream));
		TS_ASSERT(pack.get() != nullptr);
		if (!pack)
			return;

		QuickTimeModern::MusicDeviceSetup setup;
		setup.version = QuickTime::kVersion3_0;
		setup.mixer = _mixer;
		setup.resources = pack.get();
		setup.search.configured = Common::Path(bank);

		Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() != nullptr);
		if (device)
			TS_ASSERT_EQUALS(device->kind(), QuickTimeModern::MusicDevice::kSoftware);

		// The pack without the tables
		QuickTime::ResourcePackWriter empty;
		const byte one = 0;
		empty.addData(QuickTime::kVersion3_0, "none", 1, &one, 1);
		Common::MemoryWriteStreamDynamic emptyOut(DisposeAfterUse::YES);
		empty.write(emptyOut);
		Common::MemoryReadStream emptyStream(emptyOut.getData(), emptyOut.size());
		Common::ScopedPtr<QuickTime::ResourcePack> emptyPack(QuickTime::ResourcePack::open(emptyStream));

		// Without the tables, or for a release that has no such synthesizer, there is no software
		// device (and no MIDI device here to fall back on)
		setup.resources = emptyPack.get();
		device.reset(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() == nullptr);

		setup.resources = nullptr;
		device.reset(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() == nullptr);

		setup.resources = pack.get();
		setup.version = QuickTime::kVersion2_12;
		device.reset(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() == nullptr);

		// The pack of the generator of the resource files, when it was given
		Common::String file = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_PACK");
		if (!file.empty()) {
			Common::Array<byte> fileBytes;
			TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(file, fileBytes));
			Common::MemoryReadStream fileStream(fileBytes.data(), fileBytes.size());
			Common::ScopedPtr<QuickTime::ResourcePack> made(QuickTime::ResourcePack::open(fileStream));
			TS_ASSERT(made.get() != nullptr);
			if (made) {
				TS_ASSERT(made->has(QuickTime::kVersion3_0, "htab", QuickTime::ResourcePack::kData, 19033));
				TS_ASSERT(made->has(QuickTime::kVersion4_12, "SSkn", QuickTime::ResourcePack::kData, 19038));
				TS_ASSERT(made->has(QuickTime::kVersion4_12, "SSkn", QuickTime::ResourcePack::kData, 19039));
				setup.version = QuickTime::kVersion4_12;
				setup.resources = made.get();
				device.reset(QuickTimeModern::createMusicDevice(setup));
				TS_ASSERT(device.get() != nullptr);
				if (device)
					TS_ASSERT_EQUALS(device->kind(), QuickTimeModern::MusicDevice::kSoftware);
			}
		}
	}

	// The calls of two scripts of note channels give the slices that the original made
	void testSoundOfTheDevice() {
		using namespace QuickTimeSynthDeviceTest;

		Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_REFS");
		Common::String bank = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MUSIC_BANK");
		if (refs.empty() || bank.empty())
			return;

		Common::Array<byte> packBytes;
		TS_ASSERT(makePack(refs, packBytes));
		Common::MemoryReadStream packStream(packBytes.data(), packBytes.size());
		Common::ScopedPtr<QuickTime::ResourcePack> pack(QuickTime::ResourcePack::open(packStream));
		if (!pack)
			return;

		const char *names[] = {"na_polyphony", "na_tune_with_video"};
		for (uint n = 0; n < ARRAYSIZE(names); n++) {
			Lines script, slices;
			if (!readLines(refs + "/" + names[n] + ".txt", script) || !readLines(refs + "/" + names[n] + ".slices", slices))
				continue;

			QuickTimeModern::MusicDeviceSetup setup;
			setup.version = QuickTime::kVersion3_0;
			setup.mixer = _mixer;
			setup.resources = pack.get();
			setup.search.configured = Common::Path(bank);

			Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
			TS_ASSERT(device.get() != nullptr);
			if (!device || device->kind() != QuickTimeModern::MusicDevice::kSoftware)
				return;

			Player player(*asSoftware(device.get()), slices);
			playScript(player, script);

			Common::String message = Common::String::format("%s: %u slices, %u equal, first difference at slice %d", names[n], player.made,
					player.equal, player.first);
			TSM_ASSERT_EQUALS(message.c_str(), player.equal, player.made);
			TSM_ASSERT_EQUALS(message.c_str(), player.made, slices.size());
		}
	}

	// A tune player on the device: the notes of a tune are heard
	void testTunePlayer() {
		using namespace QuickTimeSynthDeviceTest;

		Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SYNTH_REFS");
		Common::String bank = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MUSIC_BANK");
		if (refs.empty() || bank.empty())
			return;

		Common::Array<byte> packBytes;
		TS_ASSERT(makePack(refs, packBytes));
		Common::MemoryReadStream packStream(packBytes.data(), packBytes.size());
		Common::ScopedPtr<QuickTime::ResourcePack> pack(QuickTime::ResourcePack::open(packStream));
		if (!pack)
			return;

		QuickTimeModern::MusicDeviceSetup setup;
		setup.version = QuickTime::kVersion4_12;
		setup.mixer = _mixer;
		setup.resources = pack.get();
		setup.search.configured = Common::Path(bank);

		Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() != nullptr);
		if (!device || device->kind() != QuickTimeModern::MusicDevice::kSoftware)
			return;

		QuickTimeModern::SoftSynthDevice *software = asSoftware(device.get());
		software->stream().setLatency(0);
		QuickTimeModern::TunePlayer player(software);

		QuickTimeModernMusicTest::TuneBuilder header;
		header.noteRequest(1, 1).noteRequest(2, 33).endMarker();
		TS_ASSERT_EQUALS(player.setHeader(header.bytes().data(), header.bytes().size()), 2u);
		TS_ASSERT_EQUALS(software->openChannelCount(), 2u);

		QuickTimeModernMusicTest::TuneBuilder tune;
		tune.note(1, 60, 100, 300).note(2, 40, 110, 300).rest(600).endMarker();
		TS_ASSERT(player.queue(tune.bytes().data(), tune.bytes().size(), 0x10000, 0, 0x7FFFFFFF, QuickTimeModern::kTuneStartNow));

		// Two seconds, a tick at a time of 600 to the second
		uint64 loud = 0;
		for (uint step = 0; step < 100; step++) {
			player.advance((int64)12 << 16);

			int16 out[882 * 2];
			software->stream().readBuffer(out, 882 * 2);
			for (uint k = 0; k < 882 * 2; k++)
				loud += (uint64)abs(out[k]);
		}

		TS_ASSERT(loud > 1000000);
		player.releaseParts();
		TS_ASSERT_EQUALS(software->openChannelCount(), 0u);
	}
};
