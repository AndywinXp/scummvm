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
#include "common/archive.h"
#include "common/memstream.h"

#include "test/video/quicktime/modern_music_support.h"
#include "test/video/quicktime/modern_music_synth_support.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/music.h"
#include "video/quicktime/modern/music_gm.h"
#include "video/quicktime/modern/music_synth.h"

// The choice of the device that the music of a movie plays on: what a file has to look like to be
// an instrument bank of a release, the places where the bank is looked for and in which order, and
// the fall back to the General MIDI device of the host when there is no bank. The files are as long
// as their headers; no real bank is needed.

namespace QuickTimeModernMusicSynthTest {

// An archive of files in memory, for the search set of the host
class MemoryFiles : public Common::Archive {
public:
	void add(const Common::String &name, const Bytes &data) { _files[name] = data; }

	bool hasFile(const Common::Path &path) const override { return _files.contains(path.toString()); }

	int listMembers(Common::ArchiveMemberList &list) const override {
		int count = 0;
		for (FileMap::const_iterator it = _files.begin(); it != _files.end(); ++it, ++count)
			list.push_back(Common::ArchiveMemberPtr(new Common::GenericArchiveMember(it->_key, *this)));

		return count;
	}

	const Common::ArchiveMemberPtr getMember(const Common::Path &path) const override {
		if (!hasFile(path))
			return Common::ArchiveMemberPtr();

		return Common::ArchiveMemberPtr(new Common::GenericArchiveMember(path, *this));
	}

	Common::SeekableReadStream *createReadStreamForMember(const Common::Path &path) const override {
		if (!hasFile(path))
			return nullptr;

		const Bytes &data = _files[path.toString()];
		return new Common::MemoryReadStream(data.data(), data.size());
	}

private:
	typedef Common::HashMap<Common::String, Bytes> FileMap;
	FileMap _files;
};

} // End of namespace QuickTimeModernMusicSynthTest

class QuickTimeModernMusicSynthTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMusicSynthTest::Bytes Bytes;
	typedef QuickTimeModernMusicSynthTest::FakeFiles FakeFiles;

	QuickTimeModernTweenTest::System *_system;
	Audio::MixerImpl *_mixer;

public:
	void setUp() {
		_system = new QuickTimeModernTweenTest::System();
		_mixer = new Audio::MixerImpl(44100, true, 1024);
		_mixer->setReady(true);
		QuickTimeModernMusicSynthTest::backendState().reset();
	}

	void tearDown() {
		delete _mixer;
		delete _system;
	}

private:
	static const char *const kName;
	static const char *const kSubfolderName;

	static bool locate(FakeFiles &files, QuickTime::Version version, const Common::String &configured, const Common::String &movie, Common::String &origin) {
		QuickTimeModern::BankSearch search;
		search.files = &files;
		search.configured = Common::Path(configured);
		search.moviePath = Common::Path(movie);
		QuickTimeModern::BankLocation found;
		const bool result = QuickTimeModern::locateBank(search, version, found);
		origin = found.origin;
		if (result) {
			TS_ASSERT(found.stream.get() != nullptr);
			TS_ASSERT_EQUALS(found.kind, QuickTimeModern::bankKindForRelease(version));
		}

		return result;
	}

public:
	// What a release plays: a bank for 3.0 and 4.1.2, a collection for 5.0.2, none before 3.0
	void testKindOfRelease() {
		TS_ASSERT_EQUALS(QuickTimeModern::bankKindForRelease(QuickTime::kVersion3_0), QuickTimeModern::kBankSsai);
		TS_ASSERT_EQUALS(QuickTimeModern::bankKindForRelease(QuickTime::kVersion4_12), QuickTimeModern::kBankSsai);
		TS_ASSERT_EQUALS(QuickTimeModern::bankKindForRelease(QuickTime::kVersion5_02), QuickTimeModern::kBankDls);
		TS_ASSERT_EQUALS(QuickTimeModern::bankKindForRelease(QuickTime::kVersion1_1), QuickTimeModern::kBankNone);
		TS_ASSERT_EQUALS(QuickTimeModern::bankKindForRelease(QuickTime::kVersion2_01), QuickTimeModern::kBankNone);
		TS_ASSERT_EQUALS(QuickTimeModern::bankKindForRelease(QuickTime::kVersion2_12), QuickTimeModern::kBankNone);
	}

	// The kind of a file comes from its headers, and a big file is not read
	void testDetectKind() {
		using namespace QuickTimeModernMusicSynthTest;

		const Bytes ssai = ssaiFile(0x200000);
		CountingStream ssaiStream(ssai);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(ssaiStream), QuickTimeModern::kBankSsai);
		TS_ASSERT(ssaiStream.bytesRead() < 1024);

		const Bytes dls = dlsFile(0x200000);
		CountingStream dlsStream(dls);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(dlsStream), QuickTimeModern::kBankDls);
		TS_ASSERT(dlsStream.bytesRead() < 1024);

		const Bytes plain = plainDlsFile();
		CountingStream plainStream(plain);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(plainStream), QuickTimeModern::kBankDls);

		// No trailer, a trailer that is not ours, a collection that is not a DLS one
		Bytes noTrailer = programImage(0x1000);
		CountingStream noTrailerStream(noTrailer);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(noTrailerStream), QuickTimeModern::kBankNone);

		Bytes wrongTag = dlsFile();
		putTag(wrongTag, 0x408, "WAVE");
		CountingStream wrongTagStream(wrongTag);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(wrongTagStream), QuickTimeModern::kBankSsai);

		// Short files and junk
		Bytes empty;
		CountingStream emptyStream(empty);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(emptyStream), QuickTimeModern::kBankNone);

		Bytes junk;
		junk.resize(5000);
		for (uint i = 0; i < junk.size(); i++)
			junk[i] = (byte)(i * 7);

		CountingStream junkStream(junk);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(junkStream), QuickTimeModern::kBankNone);

		// A header that points outside the file or lists too many sections
		Bytes wild = ssaiFile();
		put32(wild, 0x3C, 0x7FFFFFF0);
		CountingStream wildStream(wild);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(wildStream), QuickTimeModern::kBankSsai);

		Bytes manySections = dlsFile();
		put16(manySections, 0x40 + 6, 5000);
		CountingStream manyStream(manySections);
		TS_ASSERT_EQUALS(QuickTimeModern::detectBankKind(manyStream), QuickTimeModern::kBankSsai);
	}

	// The path of the configuration comes first: a file of any name, or a folder that holds the
	// file
	void testConfiguredPath() {
		using namespace QuickTimeModernMusicSynthTest;

		FakeFiles files;
		files.addFile("/user/mybank.bin", ssaiFile());
		files.addFolder("/folder");
		files.addFile("/folder/QuickTimeMusicalInstruments.qtx", ssaiFile());
		files.addFolder("/other");
		files.addFile("/other/QuickTime/QuickTimeMusicalInstruments.qtx", ssaiFile());
		files.addToSearchSet(kName, ssaiFile());

		Common::String origin;
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "/user/mybank.bin", "", origin));
		TS_ASSERT_EQUALS(origin, "/user/mybank.bin");
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "/folder", "", origin));
		TS_ASSERT_EQUALS(origin, "/folder/QuickTimeMusicalInstruments.qtx");
		TS_ASSERT(locate(files, QuickTime::kVersion4_12, "/other", "", origin));
		TS_ASSERT_EQUALS(origin, "/other/QuickTime/QuickTimeMusicalInstruments.qtx");

		// A path with nothing in it, or with a file of the other kind, falls through to the search
		// set
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "/nothing/here", "", origin));
		TS_ASSERT_EQUALS(origin, kName);
		files.addFile("/user/dlsbank.dls", plainDlsFile());
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "/user/dlsbank.dls", "", origin));
		TS_ASSERT_EQUALS(origin, kName);
	}

	// The places in the order of the search: the configuration, the search set, the folder of the
	// movie and the one above it
	void testOrder() {
		using namespace QuickTimeModernMusicSynthTest;

		FakeFiles files;
		files.addFolder("/cfg");
		files.addFolder("/movies/a");
		Common::String origin;
		TS_ASSERT(!locate(files, QuickTime::kVersion3_0, "/cfg", "/movies/a/m.mov", origin));

		const char *const expected[] = {
			"/cfg/QuickTimeMusicalInstruments.qtx",
			"/cfg/QuickTime/QuickTimeMusicalInstruments.qtx",
			"set:QuickTimeMusicalInstruments.qtx",
			"set:QuickTime/QuickTimeMusicalInstruments.qtx",
			"/movies/a/QuickTimeMusicalInstruments.qtx",
			"/movies/a/QuickTime/QuickTimeMusicalInstruments.qtx",
			"/movies/QuickTimeMusicalInstruments.qtx",
			"/movies/QuickTime/QuickTimeMusicalInstruments.qtx"
		};

		TS_ASSERT_EQUALS(files.opened.size(), ARRAYSIZE(expected));
		for (uint i = 0; i < files.opened.size() && i < ARRAYSIZE(expected); i++)
			TS_ASSERT_EQUALS(files.opened[i], expected[i]);

		// The movie folder wins over the one above it, and the search set over both
		files.addFile("/movies/QuickTimeMusicalInstruments.qtx", ssaiFile());
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "", "/movies/a/m.mov", origin));
		TS_ASSERT_EQUALS(origin, "/movies/QuickTimeMusicalInstruments.qtx");
		files.addFile("/movies/a/QuickTime/QuickTimeMusicalInstruments.qtx", ssaiFile());
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "", "/movies/a/m.mov", origin));
		TS_ASSERT_EQUALS(origin, "/movies/a/QuickTime/QuickTimeMusicalInstruments.qtx");
		files.addToSearchSet(kSubfolderName, ssaiFile());
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "", "/movies/a/m.mov", origin));
		TS_ASSERT_EQUALS(origin, kSubfolderName);

		// A movie path that is a folder is the folder of the movie
		FakeFiles other;
		other.addFolder("/movies/b");
		other.addFile("/movies/b/QuickTimeMusicalInstruments.qtx", ssaiFile());
		TS_ASSERT(locate(other, QuickTime::kVersion3_0, "", "/movies/b", origin));
		TS_ASSERT_EQUALS(origin, "/movies/b/QuickTimeMusicalInstruments.qtx");
	}

	// A bank of one kind is never given to the release of the other kind
	void testKindsAreKeptApart() {
		using namespace QuickTimeModernMusicSynthTest;

		FakeFiles files;
		files.addFolder("/folder");
		files.addFile("/folder/QuickTimeMusicalInstruments.qtx", dlsFile());
		Common::String origin;
		TS_ASSERT(!locate(files, QuickTime::kVersion3_0, "/folder", "", origin));
		TS_ASSERT(!locate(files, QuickTime::kVersion4_12, "/folder", "", origin));
		TS_ASSERT(locate(files, QuickTime::kVersion5_02, "/folder", "", origin));

		files.addFile("/folder/QuickTimeMusicalInstruments.qtx", ssaiFile());
		TS_ASSERT(locate(files, QuickTime::kVersion3_0, "/folder", "", origin));
		TS_ASSERT(locate(files, QuickTime::kVersion4_12, "/folder", "", origin));
		TS_ASSERT(!locate(files, QuickTime::kVersion5_02, "/folder", "", origin));

		// A plain collection is one for 5.0.2
		files.addFile("/folder/QuickTimeMusicalInstruments.qtx", plainDlsFile());
		TS_ASSERT(locate(files, QuickTime::kVersion5_02, "/folder", "", origin));

		// The releases that have no synthesizer look for nothing
		const uint opened = files.opened.size();
		TS_ASSERT(!locate(files, QuickTime::kVersion2_12, "/folder", "", origin));
		TS_ASSERT_EQUALS(files.opened.size(), opened);
	}

	// The search set of the host: the names of the file, with and without the folder
	void testSearchSetOfTheHost() {
		using namespace QuickTimeModernMusicSynthTest;

		MemoryFiles *archive = new MemoryFiles();
		archive->add("QuickTime/QuickTimeMusicalInstruments.qtx", dlsFile());
		SearchMan.add("quicktime-test-bank", archive, 100, DisposeAfterUse::YES);

		QuickTimeModern::BankSearch search;
		QuickTimeModern::BankLocation found;
		TS_ASSERT(QuickTimeModern::locateBank(search, QuickTime::kVersion5_02, found));
		TS_ASSERT_EQUALS(found.origin, kSubfolderName);
		TS_ASSERT_EQUALS(found.kind, QuickTimeModern::kBankDls);
		TS_ASSERT_EQUALS(found.stream->pos(), 0);

		QuickTimeModern::BankLocation notFound;
		TS_ASSERT(!QuickTimeModern::locateBank(search, QuickTime::kVersion3_0, notFound));
		TS_ASSERT(notFound.stream.get() == nullptr);

		SearchMan.remove("quicktime-test-bank");
	}

	// A file of the host that is no bank, and a path that does not exist, are not banks
	void testHostFiles() {
		QuickTimeModern::BankSearch search;
		search.configured = Common::Path("test/video/quicktime/modern_music_synth.h");
		QuickTimeModern::BankLocation found;
		TS_ASSERT(!QuickTimeModern::locateBank(search, QuickTime::kVersion3_0, found));

		search.configured = Common::Path("/this/folder/does/not/exist");
		search.moviePath = Common::Path("/this/folder/does/not/exist/movie.mov");
		TS_ASSERT(!QuickTimeModern::locateBank(search, QuickTime::kVersion5_02, found));
	}

	// The device: the software synthesizer when a bank for the release is found and valid
	void testSoftwareDevice() {
		using namespace QuickTimeModernMusicSynthTest;

		FakeFiles files;
		files.addFolder("/folder");
		files.addFile("/folder/QuickTimeMusicalInstruments.qtx", ssaiFile());
		CountingDriver driver;
		const QuickTimeModern::SynthBackends backends = fakeBackends();

		QuickTimeModern::MusicDeviceSetup setup;
		setup.version = QuickTime::kVersion4_12;
		setup.midi = &driver;
		setup.mixer = _mixer;
		setup.search.files = &files;
		setup.search.configured = Common::Path("/folder");
		setup.backends = &backends;

		Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() != nullptr);
		if (!device)
			return;

		TS_ASSERT_EQUALS(device->kind(), QuickTimeModern::MusicDevice::kSoftware);
		BackendState &state = backendState();
		TS_ASSERT_EQUALS(state.banksOpened, 1u);
		TS_ASSERT_EQUALS(state.renderersMade, 1u);
		TS_ASSERT_EQUALS(state.lastVersion, QuickTime::kVersion4_12);
		TS_ASSERT_EQUALS(state.lastKind, QuickTimeModern::kBankSsai);

		// The notes go to the synthesizer and not to the MIDI device
		const uint32 channel = device->openChannel(QuickTimeModern::TuneNoteRequest());
		TS_ASSERT_EQUALS(channel, 1u);
		device->playNote(channel, 60, 100);
		device->closeChannel(channel);
		TS_ASSERT_EQUALS(driver.messages, 0u);
	}

	// The 5.0.2 synthesizer gets the collection
	void testSoftwareDeviceOfTheNewRelease() {
		using namespace QuickTimeModernMusicSynthTest;

		FakeFiles files;
		files.addFile("/bank.qtx", dlsFile());
		const QuickTimeModern::SynthBackends backends = fakeBackends();
		QuickTimeModern::MusicDeviceSetup setup;
		setup.version = QuickTime::kVersion5_02;
		setup.mixer = _mixer;
		setup.search.files = &files;
		setup.search.configured = Common::Path("/bank.qtx");
		setup.backends = &backends;

		Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() != nullptr);
		TS_ASSERT_EQUALS(backendState().lastKind, QuickTimeModern::kBankDls);
		TS_ASSERT_EQUALS(backendState().lastVersion, QuickTime::kVersion5_02);

		// The same file does not play on 3.0: nothing to play on, and no device when there is no
		// MIDI
		backendState().reset();
		setup.version = QuickTime::kVersion3_0;
		device.reset(QuickTimeModern::createMusicDevice(setup));
		TS_ASSERT(device.get() == nullptr);
		TS_ASSERT_EQUALS(backendState().banksOpened, 0u);
	}

	// No bank, a bank that the reader refuses, no synthesis for it, no mixer, a release before 3.0
	// and a kind that has no backend: the General MIDI device, or nothing without one
	void testFallbackToGeneralMidi() {
		using namespace QuickTimeModernMusicSynthTest;

		FakeFiles files;
		files.addFolder("/folder");
		files.addFile("/folder/QuickTimeMusicalInstruments.qtx", ssaiFile());
		CountingDriver driver;
		QuickTimeModern::SynthBackends backends = fakeBackends();

		QuickTimeModern::MusicDeviceSetup setup;
		setup.version = QuickTime::kVersion3_0;
		setup.midi = &driver;
		setup.mixer = _mixer;
		setup.search.files = &files;
		setup.search.configured = Common::Path("/folder");
		setup.backends = &backends;

		for (uint scene = 0; scene < 6; scene++) {
			backendState().reset();
			setup.search.configured = Common::Path("/folder");
			setup.mixer = _mixer;
			setup.version = QuickTime::kVersion3_0;
			backends = fakeBackends();
			switch (scene) {
			case 0:
				setup.search.configured = Common::Path("/empty");
				break;
			case 1:
				backendState().acceptBanks = false;
				break;
			case 2:
				backendState().makeRenderers = false;
				break;
			case 3:
				setup.mixer = nullptr;
				break;
			case 4:
				setup.version = QuickTime::kVersion2_12;
				break;
			default:
				backends.ssai.openBank = nullptr;
				break;
			}

			setup.midi = &driver;
			Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(setup));
			TS_ASSERT(device.get() != nullptr);
			if (!device)
				continue;

			TS_ASSERT_EQUALS(device->kind(), QuickTimeModern::MusicDevice::kGeneralMidi);

			// It is the General MIDI device: a note reaches the driver
			const uint before = driver.messages;
			QuickTimeModern::TuneNoteRequest request;
			request.polyphony = 1;
			request.instrumentNumber = 20;
			request.gmNumber = 20;
			const uint32 channel = device->openChannel(request);
			TS_ASSERT(channel != 0);
			device->playNote(channel, 60, 100);
			TS_ASSERT(driver.messages > before);
			device->closeChannel(channel);
			device.reset();

			// And without a MIDI device there is nothing
			setup.midi = nullptr;
			device.reset(QuickTimeModern::createMusicDevice(setup));
			TS_ASSERT(device.get() == nullptr);
		}
	}

	// The device of the runtime, with the settings of the host and the configuration: a MIDI device
	// or nothing while no synthesizer is built
	void testDeviceOfTheRuntime() {
		QuickTimeModern::MediaServices services;
		TS_ASSERT(QuickTimeModern::createMusicDevice(services, QuickTime::kVersion3_0) == nullptr);

		QuickTimeModernMusicSynthTest::CountingDriver driver;
		services.midi = &driver;
		services.mixer = _mixer;
		Common::ScopedPtr<QuickTimeModern::MusicDevice> device(QuickTimeModern::createMusicDevice(services, QuickTime::kVersion5_02));
		TS_ASSERT(device.get() != nullptr);
		if (device)
			TS_ASSERT_EQUALS(device->kind(), QuickTimeModern::MusicDevice::kGeneralMidi);
	}

	// The component of the handler plays on the device that it is given, and gives it up with
	// itself
	void testComponentOwnsTheDevice() {
		QuickTimeModern::SilentSynthDevice *device = new QuickTimeModern::SilentSynthDevice(nullptr);
		QuickTimeModern::MusicHandlerComponent component(device);
		TS_ASSERT_EQUALS(component.device(), device);

		QuickTimeModern::MusicHandlerComponent none(static_cast<QuickTimeModern::MusicDevice *>(nullptr));
		TS_ASSERT(none.device() == nullptr);
	}
};

const char *const QuickTimeModernMusicSynthTestSuite::kName = "QuickTimeMusicalInstruments.qtx";
const char *const QuickTimeModernMusicSynthTestSuite::kSubfolderName = "QuickTime/QuickTimeMusicalInstruments.qtx";
