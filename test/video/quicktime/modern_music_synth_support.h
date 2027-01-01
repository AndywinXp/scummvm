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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_MUSIC_SYNTH_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_MUSIC_SYNTH_SUPPORT_H

#include "audio/mididrv.h"
#include "common/array.h"
#include "common/hashmap.h"
#include "common/memstream.h"
#include "common/str.h"

#include "video/quicktime/modern/bank_locator.h"
#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/soft_synth_device.h"

// What the tests of the software synthesizer share: instrument bank files of the two kinds that are
// only as long as their headers, the files that a search looks in, and the synthesizer that a
// device is made of.

namespace QuickTimeModernMusicSynthTest {

typedef Common::Array<byte> Bytes;

inline void put16(Bytes &bytes, uint32 offset, uint32 value) {
	bytes[offset] = (byte)value;
	bytes[offset + 1] = (byte)(value >> 8);
}

inline void put32(Bytes &bytes, uint32 offset, uint32 value) {
	put16(bytes, offset, value);
	put16(bytes, offset + 2, value >> 16);
}

inline void putTag(Bytes &bytes, uint32 offset, const char *tag) {
	for (uint i = 0; tag[i]; i++)
		bytes[offset + i] = (byte)tag[i];
}

// A program file of one section: the image ends at 0x400. The files that the original shipped are
// like this, with the bank after the image or in a resource fork behind it.
inline Bytes programImage(uint32 total) {
	Bytes bytes;
	bytes.resize(total);
	for (uint32 i = 0; i < total; i++)
		bytes[i] = 0;

	bytes[0] = 'M';
	bytes[1] = 'Z';
	put32(bytes, 0x3C, 0x40);
	putTag(bytes, 0x40, "PE");
	put16(bytes, 0x40 + 6, 1);       // One section.
	put16(bytes, 0x40 + 20, 16);     // Its entry follows the optional header.
	const uint32 entry = 0x40 + 24 + 16;
	put32(bytes, entry + 16, 0x200); // Size of the raw data.
	put32(bytes, entry + 20, 0x200); // Where it is.
	return bytes;
}

inline void addTrailer(Bytes &bytes) {
	const char *trailer = "mkQuickTime";
	uint32 at = bytes.size() - 12;
	putTag(bytes, at, trailer);
	bytes[at + 11] = 0xAA;
}

// The kind that QuickTime 3.0 and 4.1.2 have
inline Bytes ssaiFile(uint32 total = 0x1000) {
	Bytes bytes = programImage(total);
	addTrailer(bytes);
	return bytes;
}

// The kind that QuickTime 5.0.2 has: a DLS collection right after the image, then the resource fork
inline Bytes dlsFile(uint32 total = 0x1000) {
	Bytes bytes = programImage(total);
	putTag(bytes, 0x400, "RIFF");
	put32(bytes, 0x404, total - 0x400 - 8);
	putTag(bytes, 0x408, "DLS ");
	addTrailer(bytes);
	return bytes;
}

// A file that is only a DLS collection
inline Bytes plainDlsFile() {
	Bytes bytes;
	bytes.resize(64);
	for (uint i = 0; i < bytes.size(); i++)
		bytes[i] = 0;

	putTag(bytes, 0, "RIFF");
	put32(bytes, 4, 56);
	putTag(bytes, 8, "DLS ");
	return bytes;
}

/** A stream that counts what is read from it. */
class CountingStream : public Common::SeekableReadStream {
public:
	explicit CountingStream(const Bytes &bytes) : _stream(bytes.data(), bytes.size()), _read(0) {}

	bool eos() const override { return _stream.eos(); }
	uint32 read(void *buffer, uint32 size) override {
		const uint32 got = _stream.read(buffer, size);
		_read += got;
		return got;
	}

	int64 pos() const override { return _stream.pos(); }
	int64 size() const override { return _stream.size(); }
	bool seek(int64 offset, int whence = SEEK_SET) override { return _stream.seek(offset, whence); }

	uint32 bytesRead() const { return _read; }

private:
	Common::MemoryReadStream _stream;
	uint32 _read;
};

/**
 * The files of a search: the folders and files of a test, and the ones that the
 * search set of the host would hold.
 */
class FakeFiles : public QuickTimeModern::BankFileSystem {
public:
	void addFile(const Common::String &path, const Bytes &data) { _files[path] = data; }
	void addFolder(const Common::String &path) { _folders[normalize(path)] = true; }
	void addToSearchSet(const Common::String &name, const Bytes &data) { _searchSet[name] = data; }

	Common::SeekableReadStream *openFile(const Common::Path &path) override {
		const Common::String name = normalize(path.toString());
		opened.push_back(name);
		return open(_files, name);
	}

	bool isFolder(const Common::Path &path) override {
		return _folders.contains(normalize(path.toString()));
	}

	Common::SeekableReadStream *openFromSearchSet(const Common::Path &name) override {
		opened.push_back("set:" + name.toString());
		return open(_searchSet, name.toString());
	}

	Common::Array<Common::String> opened;

private:
	typedef Common::HashMap<Common::String, Bytes> FileMap;

	FileMap _files;
	FileMap _searchSet;
	Common::HashMap<Common::String, bool> _folders;

	static Common::String normalize(Common::String path) {
		while (path.size() > 1 && path.lastChar() == '/')
			path.deleteLastChar();

		return path;
	}

	static Common::SeekableReadStream *open(const FileMap &map, const Common::String &name) {
		if (!map.contains(name))
			return nullptr;

		const Bytes &data = map[name];
		return new Common::MemoryReadStream(data.data(), data.size());
	}
};

/** A bank of two instruments that the fake backends make. */
class FakeBank : public QuickTimeModern::SynthBank {
public:
	explicit FakeBank(QuickTimeModern::BankKind kind) : _kind(kind) {}

	QuickTimeModern::BankKind kind() const override { return _kind; }
	uint instrumentCount() const override { return 2; }
	uint32 instrumentNumber(uint index) const override { return index + 1; }
	Common::String instrumentName(uint index) const override { return index ? "Second" : "First"; }
	int findInstrument(uint32 number) const override { return number >= 1 && number <= 2 ? (int)number - 1 : -1; }
	Common::SeekableReadStream *loadInstrument(uint index) override { return nullptr; }

private:
	QuickTimeModern::BankKind _kind;
};

/** What the fake backends were asked, and whether they take a bank. */
struct BackendState {
	bool acceptBanks;
	bool makeRenderers;
	uint banksOpened;
	uint renderersMade;
	QuickTime::Version lastVersion;
	QuickTimeModern::BankKind lastKind;

	BackendState() { reset(); }

	void reset() {
		acceptBanks = true;
		makeRenderers = true;
		banksOpened = 0;
		renderersMade = 0;
		lastVersion = QuickTime::kVersion3_0;
		lastKind = QuickTimeModern::kBankNone;
	}
};

inline BackendState &backendState() {
	static BackendState state;
	return state;
}

inline QuickTimeModern::SynthBank *openFakeBank(Common::SeekableReadStream *stream) {
	BackendState &state = backendState();
	if (!state.acceptBanks)
		return nullptr;

	const QuickTimeModern::BankKind kind = QuickTimeModern::detectBankKind(*stream);
	if (kind == QuickTimeModern::kBankNone)
		return nullptr;

	state.banksOpened++;
	state.lastKind = kind;
	delete stream;
	return new FakeBank(kind);
}

inline QuickTimeModern::SynthRenderer *createFakeRenderer(QuickTimeModern::SynthBank *bank, QuickTime::Version version,
		const QuickTime::ResourcePack *resources) {
	BackendState &state = backendState();
	if (!state.makeRenderers)
		return nullptr;

	state.renderersMade++;
	state.lastVersion = version;
	return new QuickTimeModern::SilentSynthRenderer();
}

inline QuickTimeModern::SynthBackends fakeBackends() {
	QuickTimeModern::SynthBackends backends;
	backends.ssai.openBank = openFakeBank;
	backends.ssai.createRenderer = createFakeRenderer;
	backends.dls.openBank = openFakeBank;
	backends.dls.createRenderer = createFakeRenderer;
	return backends;
}

/** A MIDI device that counts what it gets. */
class CountingDriver : public MidiDriver_BASE {
public:
	CountingDriver() : messages(0), sysExes(0) {}

	void send(uint32 message) override { messages++; }
	void sysEx(const byte *data, uint16 length) override { sysExes++; }

	uint messages;
	uint sysExes;
};

} // End of namespace QuickTimeModernMusicSynthTest

#endif
