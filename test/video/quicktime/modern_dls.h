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

#include "common/array.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"

#include "test/system/null_osystem.h"

#undef getenv

#include "video/quicktime/modern/dls_articulation.h"
#include "video/quicktime/modern/dls_collection.h"
#include "video/quicktime/modern/dls_resource.h"

// The reader of the instrument bank of QuickTime 5: the chunks of a bank built in memory, the
// file that holds the bank, and, when QUICKTIME_MUSIC_BANK names the file of the instruments (or
// the folder that holds it) and QUICKTIME_SYNTH_REFS the folder with dls_bank.txt, every
// instrument, region, articulation and wave of the real bank against what the original reader
// makes of it (the output of the original QuickTime for the same file).

namespace QuickTimeModernDlsTest {

using namespace QuickTimeModern;

// A little endian writer for the chunks of a bank
class Bytes {
public:
	Common::Array<byte> data;

	void u8(uint32 value) { data.push_back((byte)value); }
	void u16(uint32 value) {
		u8(value);
		u8(value >> 8);
	}
	void u32(uint32 value) {
		u16(value);
		u16(value >> 16);
	}
	void tag(const char *text) {
		for (int i = 0; i < 4; i++)
			u8((byte)text[i]);
	}
	void bytes(const Bytes &other) {
		for (uint i = 0; i < other.data.size(); i++)
			data.push_back(other.data[i]);
	}
	void pad() {
		if (data.size() & 1)
			u8(0);
	}
	uint32 size() const { return data.size(); }
};

// A chunk or a list: the id, the size and the content, with the pad byte
Bytes chunk(const char *id, const Bytes &content) {
	Bytes bytes;
	bytes.tag(id);
	bytes.u32(content.size());
	bytes.bytes(content);
	bytes.pad();
	return bytes;
}

Bytes list(const char *type, const Bytes &content) {
	Bytes inner;
	inner.tag(type);
	inner.bytes(content);
	return chunk("LIST", inner);
}

Bytes textChunk(const char *id, const char *text) {
	Bytes content;
	for (const char *c = text; *c; c++)
		content.u8((byte)*c);
	content.u8(0);
	return chunk(id, content);
}

// Connection blocks of an articulation
Bytes articulation(const char *id, const Common::Array<DLSConnection> &blocks) {
	Bytes content;
	content.u32(8);
	content.u32(blocks.size());
	for (uint i = 0; i < blocks.size(); i++) {
		content.u16(blocks[i].source);
		content.u16(blocks[i].control);
		content.u16(blocks[i].destination);
		content.u16(blocks[i].transform);
		content.u32((uint32)blocks[i].scale);
	}

	return chunk(id, content);
}

DLSConnection block(uint16 source, uint16 control, uint16 destination, int32 scale) {
	DLSConnection connection;
	connection.source = source;
	connection.control = control;
	connection.destination = destination;
	connection.transform = 0;
	connection.scale = scale;
	return connection;
}

Bytes waveSample(uint32 note, int32 fineTune, int32 attenuation, uint32 loopStart, uint32 loopLength) {
	Bytes content;
	content.u32(20 + (loopLength ? 16 : 0));
	content.u16(note);
	content.u16((uint32)fineTune);
	content.u32((uint32)attenuation);
	content.u32(0);
	content.u32(loopLength ? 1 : 0);
	if (loopLength) {
		content.u32(16);
		content.u32(0);
		content.u32(loopStart);
		content.u32(loopLength);
	}

	return chunk("wsmp", content);
}

Bytes region(uint32 keyLow, uint32 keyHigh, uint32 waveIndex, const Bytes &extra) {
	Bytes header;
	header.u16(keyLow);
	header.u16(keyHigh);
	header.u16(0);
	header.u16(127);
	header.u16(0);
	header.u16(0);

	Bytes link;
	link.u16(0);
	link.u16(0);
	link.u32(1);
	link.u32(waveIndex);

	Bytes content;
	content.bytes(chunk("rgnh", header));
	content.bytes(waveSample(60, 3, 65536 * 2, 0, 0));
	content.bytes(chunk("wlnk", link));
	content.bytes(extra);
	return list("rgn ", content);
}

Bytes instrument(uint32 bank, uint32 program, const char *name, const Bytes &regions, const Bytes &instrumentArticulation) {
	Bytes header;
	header.u32(0);
	header.u32(bank);
	header.u32(program);

	Bytes info;
	info.bytes(textChunk("INAM", name));

	Bytes content;
	content.bytes(chunk("insh", header));
	content.bytes(list("INFO", info));
	content.bytes(instrumentArticulation);
	content.bytes(list("lrgn", regions));
	return list("ins ", content);
}

Bytes waveList(const Bytes &samples, uint32 bits) {
	Bytes format;
	format.u16(1);
	format.u16(1);
	format.u32(22050);
	format.u32(22050 * bits / 8);
	format.u16(bits / 8);
	format.u16(bits);

	Bytes content;
	content.bytes(chunk("fmt ", format));
	content.bytes(waveSample(60, 0, 0, 2, 4));
	content.bytes(chunk("data", samples));
	return list("wave", content);
}

// A small bank: three instruments (the third replaces the first in the program table), the
// first with an articulation that its second region lacks, and two waves of 8 and 16 bit.
Bytes smallBank() {
	Common::Array<DLSConnection> instrumentBlocks;
	instrumentBlocks.push_back(block(0, 0, 521, 100)); // The release.
	instrumentBlocks.push_back(block(0, 0, 518, 200)); // The attack.
	Bytes instrumentArt = list("lart", articulation("art1", instrumentBlocks));

	Common::Array<DLSConnection> regionBlocks;
	regionBlocks.push_back(block(0, 0, 518, 300)); // The attack again, which wins.
	regionBlocks.push_back(block(0, 0, 522, 0x00050000)); // The sustain as a 16.16 number.
	regionBlocks.push_back(block(1, 2, 3, 4));            // No default connection.
	Bytes regionArt = list("lart", articulation("art1", regionBlocks));

	Bytes first;
	first.bytes(region(0, 59, 1, Bytes()));
	first.bytes(region(60, 127, 0, regionArt));

	Bytes second;
	second.bytes(region(0, 127, 0, Bytes()));

	Bytes third;
	third.bytes(region(10, 20, 1, Bytes()));

	Bytes instruments;
	instruments.bytes(instrument(0, 5, "First", first, instrumentArt));
	instruments.bytes(instrument(0x80000000, 3, "Drums", second, Bytes()));
	instruments.bytes(instrument(0, 5, "Third", third, Bytes()));

	Bytes samples8;
	samples8.u8(128);
	samples8.u8(0);
	samples8.u8(255);
	samples8.u8(130);
	samples8.u8(126);

	Bytes samples16;
	samples16.u16(0);
	samples16.u16(256);
	samples16.u16(0xFF00);
	samples16.u16(0x7FFF);

	Bytes pool;
	Bytes table;
	table.u32(8);
	table.u32(2);
	table.u32(pool.size());
	pool.bytes(waveList(samples8, 8));
	table.u32(pool.size());
	pool.bytes(waveList(samples16, 16));

	Bytes count;
	count.u32(3);

	Bytes info;
	info.bytes(textChunk("INAM", "Small"));
	info.bytes(textChunk("ICOP", "odd"));

	Bytes content;
	content.tag("DLS ");
	content.bytes(chunk("colh", count));
	content.bytes(list("INFO", info));
	content.bytes(list("lins", instruments));
	content.bytes(chunk("ptbl", table));
	content.bytes(list("wvpl", pool));

	Bytes file;
	file.tag("RIFF");
	file.u32(content.size());
	file.bytes(content);
	return file;
}

// The same for the fork of a file, which is big endian
class BigBytes : public Bytes {
public:
	void u16(uint32 value) {
		u8(value >> 8);
		u8(value);
	}
	void u32(uint32 value) {
		u16(value >> 16);
		u16(value);
	}
};

// The null system: the mutex of the collection needs one
class System {
public:
	System() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
#endif
	}

	~System() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::uninstall_null_g_system();
#endif
	}
};

Common::String environmentValue(const char *name) {
	const char *value = getenv(name);
	return value ? Common::String(value) : Common::String();
}

// The bytes of a float as the little endian words of a file, for a checksum that does not
// depend on the host
Common::String sampleChecksum(const float *samples, uint32 count) {
	Common::Array<byte> bytes;
	bytes.resize(count * 4);

	for (uint32 i = 0; i < count; i++) {
		uint32 bits;
		memcpy(&bits, &samples[i], 4);
		WRITE_LE_UINT32(&bytes[i * 4], bits);
	}

	Common::MemoryReadStream stream(bytes.data(), bytes.size());
	return Common::computeStreamMD5AsString(stream);
}

uint32 floatBits(float value) {
	uint32 bits;
	memcpy(&bits, &value, 4);
	return bits;
}

int instrumentIndex(const DLSCollection &collection, const DLSInstrument *instrument) {
	for (uint32 i = 0; i < collection.instrumentCount(); i++) {
		if (&collection.instrument(i) == instrument)
			return (int)i;
	}

	return -1;
}

void dumpInfo(Common::Array<Common::String> &lines, const char *label, const DLSInfo &info) {
	Common::String line = Common::String::format("%s info=%u", label, info.count());

	for (uint32 i = 0; i < info.count(); i++)
		line += Common::String::format(" %08x=\"%s\"", info.entry(i).id, info.entry(i).text.c_str());

	lines.push_back(line);
}

void dumpArticulation(Common::Array<Common::String> &lines, const char *label, const DLSArticulation &articulation) {
	Common::String line = Common::String::format("%s art=%u", label, articulation.connectionCount());

	for (int slot = 0; slot < kDLSArticulationSlots; slot++) {
		if (articulation.isSet(slot))
			line += Common::String::format(" %d:%d", slot, articulation.value(slot));
	}

	lines.push_back(line);
}

// What the bank holds, as lines of text; the same lines come from the original reader
void dumpBank(Common::Array<Common::String> &lines, DLSCollection &collection) {
	for (int slot = 0; slot < kDLSArticulationSlots; slot++) {
		const DLSConnection &connection = DLSArticulation::defaultConnection(slot);
		lines.push_back(Common::String::format("default %d %u %u %u %04x %d", slot, connection.source, connection.control,
				connection.destination, connection.transform, connection.scale));
	}

	uint32 regions = 0;
	for (uint32 i = 0; i < collection.instrumentCount(); i++)
		regions += collection.instrument(i).regions.size();

	lines.push_back(Common::String::format("collection valid=%d instruments=%u declared=%u regions=%u waves=%u versionHigh=%u",
			collection.isValid() ? 1 : 0, collection.instrumentCount(), collection.declaredInstrumentCount(), regions,
			collection.waveCount(), collection.versionHigh()));
	dumpInfo(lines, "collection", collection.info());

	for (uint32 i = 0; i < collection.instrumentCount(); i++) {
		const DLSInstrument &instrument = collection.instrument(i);

		lines.push_back(Common::String::format("instrument %u bank=%u program=%u patch=%d regions=%u hasLocale=%d hasDlid=%d", i,
				instrument.bankNumber, instrument.programNumber, (int)instrument.patchNumber, instrument.regions.size(),
				instrument.hasLocale ? 1 : 0, instrument.hasId ? 1 : 0));
		dumpInfo(lines, "  instrument", instrument.info);
		dumpArticulation(lines, "  instrument", instrument.articulation);

		for (uint32 r = 0; r < instrument.regions.size(); r++) {
			const DLSRegion &region = instrument.regions[r];
			const DLSWaveSample &sample = region.waveSample;

			lines.push_back(Common::String::format("  region %u key=%u-%u vel=%u-%u options=%04x group=%u layer=%u "
					"wsmp=%u,%d,%d,%08x,%u,%u,%u link=%u,%u,%u,%u", r,
					region.keyRange.low, region.keyRange.high, region.velocityRange.low, region.velocityRange.high,
					region.options, region.keyGroup, region.layer, sample.unityNote, sample.fineTune, sample.attenuation,
					sample.options, sample.loopType, sample.loopStart, sample.loopLength, region.waveLink.options,
					region.waveLink.phaseGroup, region.waveLink.channel, region.waveLink.tableIndex));
			dumpInfo(lines, "    region", region.info);
			dumpArticulation(lines, "    region", region.articulation);
			lines.push_back(Common::String::format("    envelope %08x %08x %08x %08x %08x %08x", floatBits(region.envelope.delay),
					floatBits(region.envelope.attack), floatBits(region.envelope.hold), floatBits(region.envelope.decay),
					floatBits(region.envelope.sustain), floatBits(region.envelope.release)));
		}
	}

	// The programs of each bank: the banks in the order in which the instruments first name them
	Common::Array<uint32> banks;
	for (uint32 i = 0; i < collection.instrumentCount(); i++) {
		const DLSInstrument &instrument = collection.instrument(i);
		bool known = false;

		if (!instrument.hasLocale)
			continue;

		for (uint k = 0; k < banks.size(); k++)
			known = known || banks[k] == instrument.bankNumber;

		if (!known)
			banks.push_back(instrument.bankNumber);
	}

	for (uint b = 0; b < banks.size(); b++) {
		Common::String line = Common::String::format("bank %u:", banks[b]);

		for (uint32 p = 0; p < DLSCollection::kProgramsPerBank; p++) {
			const DLSInstrument *instrument = collection.bankInstrument(banks[b], p);

			if (instrument)
				line += Common::String::format(" %u=%d", p, instrumentIndex(collection, instrument));
		}

		lines.push_back(line);
	}

	for (uint32 i = 0; i < collection.instrumentCount(); i++) {
		const DLSInstrument &instrument = collection.instrument(i);
		const DLSInstrument *found = collection.findInstrument(instrument.programNumber, instrument.bankNumber);

		lines.push_back(Common::String::format("find %u %u -> %d", instrument.programNumber, instrument.bankNumber,
				instrumentIndex(collection, found)));
	}

	for (uint32 w = 0; w < collection.waveCount(); w++) {
		Common::String line = Common::String::format("wave %u before=%d", w, collection.isWaveLoaded(w) ? 1 : 0);
		const DLSWave *wave = collection.wave(w);

		if (!wave) {
			lines.push_back(line + " none");
			continue;
		}

		const DLSWaveSample &sample = wave->waveSample();

		line += Common::String::format(" valid=%d fmt=%u,%u,%u,%u,%u,%u bytes=%u count=%u wsmp=%d:%u,%d,%d,%08x,%u,%u,%u md5=",
				wave->isValid() ? 1 : 0, wave->formatTag(), wave->channels(), wave->samplesPerSecond(),
				wave->averageBytesPerSecond(), wave->blockAlign(), wave->bitsPerSample(), wave->byteCount(),
				wave->sampleCount(), wave->hasWaveSample() ? 1 : 0, sample.unityNote, sample.fineTune, sample.attenuation,
				sample.options, sample.loopType, sample.loopStart, sample.loopLength);

		if (wave->samples() && wave->sampleCount())
			line += sampleChecksum(wave->samples(), wave->sampleCount());
		else
			line += "none";

		lines.push_back(line);
	}

	for (uint32 part = 0; part < 16; part++) {
		int program = (int)((part * 8 + 3) % 128);

		collection.setPartProgram(part, program, 0);
		const DLSInstrument *instrument = collection.partInstrument(part);

		lines.push_back(Common::String::format("part %u program=%d bank=0 -> %d ready=%d", part, program,
				instrumentIndex(collection, instrument), instrument ? (collection.areWavesLoaded(*instrument) ? 1 : 0) : -1));
	}
}

// The file of the instruments: the file named by QUICKTIME_MUSIC_BANK, or the one of that folder
Common::SeekableReadStream *openBankFile() {
	Common::String path = environmentValue("QUICKTIME_MUSIC_BANK");
	if (path.empty())
		return nullptr;

	Common::FSNode node((Common::Path(path)));
	if (node.isDirectory()) {
		Common::FSNode file = node.getChild("QuickTimeMusicalInstruments.qtx");
		if (!file.exists())
			file = node.getChild("QuickTime").getChild("QuickTimeMusicalInstruments.qtx");

		node = file;
	}

	return node.exists() ? node.createReadStream() : nullptr;
}

} // End of namespace QuickTimeModernDlsTest

class QuickTimeModernDlsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernDlsTest::Bytes Bytes;
	typedef QuickTimeModernDlsTest::BigBytes BigBytes;

	QuickTimeModernDlsTest::System *_system;

	// The bank of QuickTime 5 has the offset of its bank in a resource of the fork of its file
	static bool isQuickTime5Bank(Common::SeekableReadStream *file) {
		Common::Array<byte> size;
		return QuickTimeModern::dlsReadForkResource(file, MKTAG('d', 'l', 's', 'z'), -2000, size);
	}

public:
	void setUp() { _system = new QuickTimeModernDlsTest::System(); }
	void tearDown() { delete _system; }

	void testChunkIteratorSkipsThePadByte() {
		Bytes content;
		content.u8(1);
		content.u8(2);
		content.u8(3);

		Bytes bytes;
		bytes.bytes(chunk("odd ", content));
		bytes.bytes(chunk("even", Bytes()));

		Common::MemoryReadStream stream(bytes.data.data(), bytes.data.size());
		QuickTimeModern::DLSChunkIterator chunks(&stream, 0, bytes.size());
		QuickTimeModern::DLSChunk first, second, none;

		TS_ASSERT(chunks.next(first));
		TS_ASSERT_EQUALS(first.id, MKTAG('o', 'd', 'd', ' '));
		TS_ASSERT_EQUALS(first.size, 3u);
		TS_ASSERT_EQUALS(first.next(), 12u);
		TS_ASSERT(chunks.next(second));
		TS_ASSERT_EQUALS(second.id, MKTAG('e', 'v', 'e', 'n'));
		TS_ASSERT_EQUALS(second.size, 0u);
		TS_ASSERT(!chunks.next(none));

		// A size that goes past the end of the numbers does not make the chunks come round again
		Bytes huge;
		huge.tag("huge");
		huge.u32(0xFFFFFFFF);
		huge.u32(0);
		Common::MemoryReadStream hugeStream(huge.data.data(), huge.data.size());
		QuickTimeModern::DLSChunkIterator hugeChunks(&hugeStream, 0, 0xFFFFFFFF);
		TS_ASSERT(hugeChunks.next(first));
		TS_ASSERT(!hugeChunks.next(second));
	}

	void testInfoTextEndsAtTheFirstZero() {
		Bytes text;
		text.u8('a');
		text.u8('b');
		text.u8(0);
		text.u8('c');
		text.u8(0);

		Bytes info;
		info.bytes(chunk("INAM", text));
		info.bytes(QuickTimeModernDlsTest::textChunk("ICOP", "copy"));
		info.bytes(QuickTimeModernDlsTest::textChunk("INAM", "again"));

		Bytes bytes = QuickTimeModernDlsTest::list("INFO", info);
		Common::MemoryReadStream stream(bytes.data.data(), bytes.data.size());
		QuickTimeModern::DLSChunk header;
		QuickTimeModern::DLSInfo list;

		TS_ASSERT(readDLSChunk(&stream, header));
		list.read(&stream, header);
		TS_ASSERT_EQUALS(list.count(), 2u);
		TS_ASSERT(list.find(MKTAG('I', 'N', 'A', 'M')));
		// The second text of an id replaces the first and keeps its place.
		TS_ASSERT_EQUALS(*list.find(MKTAG('I', 'N', 'A', 'M')), "again");
		TS_ASSERT_EQUALS(*list.find(MKTAG('I', 'C', 'O', 'P')), "copy");
		TS_ASSERT_EQUALS(list.entry(0).id, MKTAG('I', 'N', 'A', 'M'));
		TS_ASSERT(!list.find(MKTAG('I', 'S', 'F', 'T')));
	}

	void testDefaultConnections() {
		using QuickTimeModern::DLSArticulation;

		// Each default connection is found again by its source, control and destination.
		for (int slot = 0; slot < QuickTimeModern::kDLSArticulationSlots; slot++)
			TS_ASSERT_EQUALS(DLSArticulation::findSlot(DLSArticulation::defaultConnection(slot)), slot);

		TS_ASSERT_EQUALS(DLSArticulation::findSlot(QuickTimeModernDlsTest::block(1, 2, 3, 0)), -1);
		TS_ASSERT_EQUALS(DLSArticulation::defaultConnection(QuickTimeModern::kDLSSlotEnvelopeSustain).scale, 1000);
		TS_ASSERT_EQUALS(DLSArticulation::defaultConnection(QuickTimeModern::kDLSSlotEnvelopeRelease).scale, QuickTimeModern::kDLSNoTime);
		// The frequency of the first low frequency oscillator is 5 Hz.
		TS_ASSERT_EQUALS(DLSArticulation::defaultConnection(0).scale, -55791972);
	}

	void testArticulationValues() {
		QuickTimeModern::DLSArticulation articulation;

		TS_ASSERT_EQUALS(articulation.connectionCount(), 0u);
		TS_ASSERT_EQUALS(articulation.value(8), 1000);

		// A sustain above 16 bits is a 16.16 number
		articulation.setValue(8, 0x00050000);
		TS_ASSERT_EQUALS(articulation.value(8), 5);
		articulation.setValue(8, 700);
		TS_ASSERT_EQUALS(articulation.value(8), 700);

		// The pan offset is in tenths of a percent, or a 16.16 number of percent
		articulation.setValue(QuickTimeModern::kDLSSlotPanOffset, 500);
		TS_ASSERT_EQUALS(articulation.value(QuickTimeModern::kDLSSlotPanOffset), 500);
		articulation.setValue(QuickTimeModern::kDLSSlotPanOffset, 0x00030000);
		TS_ASSERT_EQUALS(articulation.value(QuickTimeModern::kDLSSlotPanOffset), 6);

		QuickTimeModern::DLSArticulation other;
		other.setValue(5, 77);
		other.setValue(8, 1);
		articulation.mergeFrom(other);
		TS_ASSERT_EQUALS(articulation.value(5), 77);
		TS_ASSERT_EQUALS(articulation.value(8), 700);
		TS_ASSERT_EQUALS(articulation.connection(5).scale, 77);
		TS_ASSERT_EQUALS(articulation.connection(5).destination, 518);

		articulation.reset();
		TS_ASSERT_EQUALS(articulation.connectionCount(), 0u);
	}

	void testEnvelopeTimes() {
		QuickTimeModern::DLSArticulation articulation;

		// Nothing set: no times, the sustain of the default connection
		QuickTimeModern::DLSEnvelopeTimes times = dlsEnvelopeTimes(articulation);
		TS_ASSERT_EQUALS(times.delay, 0.0f);
		TS_ASSERT_EQUALS(times.attack, 0.0f);
		TS_ASSERT_EQUALS(times.sustain, 1.0f);
		TS_ASSERT_EQUALS(times.release, 0.0f);

		// 1200 * 65536 units are an octave of the second
		articulation.setValue(QuickTimeModern::kDLSSlotEnvelopeAttack, 78643200);
		articulation.setValue(QuickTimeModern::kDLSSlotEnvelopeDecay, -78643200);
		articulation.setValue(QuickTimeModern::kDLSSlotEnvelopeRelease, 0);
		times = dlsEnvelopeTimes(articulation);
		TS_ASSERT_DELTA(times.attack, 2.0f, 1e-6f);
		TS_ASSERT_DELTA(times.decay, 0.5f, 1e-6f);
		TS_ASSERT_EQUALS(times.release, 0.0f);
	}

	void testSmallBank() {
		using namespace QuickTimeModernDlsTest;
		using QuickTimeModern::DLSCollection;
		using QuickTimeModern::DLSInstrument;
		using QuickTimeModern::DLSRegion;

		Bytes file = smallBank();
		DLSCollection collection;

		TS_ASSERT(collection.load(new Common::MemoryReadStream(file.data.data(), file.data.size()), DisposeAfterUse::NO));
		TS_ASSERT(collection.isValid());
		TS_ASSERT_EQUALS(collection.instrumentCount(), 3u);
		TS_ASSERT_EQUALS(collection.declaredInstrumentCount(), 3u);
		TS_ASSERT_EQUALS(collection.waveCount(), 2u);
		TS_ASSERT_EQUALS(collection.waveOffset(0), 0u);
		TS_ASSERT(collection.waveOffset(1) > 0);
		TS_ASSERT_EQUALS(*collection.info().find(MKTAG('I', 'N', 'A', 'M')), "Small");
		TS_ASSERT_EQUALS(*collection.info().find(MKTAG('I', 'C', 'O', 'P')), "odd");

		const DLSInstrument &first = collection.instrument(0);
		TS_ASSERT_EQUALS(first.programNumber, 5u);
		TS_ASSERT_EQUALS(first.bankNumber, 0u);
		TS_ASSERT_EQUALS(first.patchNumber, 5u);
		TS_ASSERT_EQUALS(*first.info.find(MKTAG('I', 'N', 'A', 'M')), "First");
		TS_ASSERT_EQUALS(first.regions.size(), 2u);
		TS_ASSERT_EQUALS(first.articulation.connectionCount(), 2u);

		// The region that has no articulation takes the one of the instrument.
		const DLSRegion &plain = first.regions[0];
		TS_ASSERT_EQUALS(plain.articulation.value(QuickTimeModern::kDLSSlotEnvelopeAttack), 200);
		TS_ASSERT_EQUALS(plain.articulation.value(QuickTimeModern::kDLSSlotEnvelopeRelease), 100);
		TS_ASSERT_EQUALS(plain.waveSample.unityNote, 60u);
		TS_ASSERT_EQUALS(plain.waveSample.fineTune, 3);
		TS_ASSERT_EQUALS(plain.waveSample.attenuation, 131072);
		TS_ASSERT_EQUALS(plain.keyRange.low, 0u);
		TS_ASSERT_EQUALS(plain.keyRange.high, 59u);
		TS_ASSERT_EQUALS(plain.waveLink.tableIndex, 1u);

		// The one that has its own keeps it, takes the rest from the instrument, and ignores
		// a connection that is no default connection.
		const DLSRegion &own = first.regions[1];
		TS_ASSERT_EQUALS(own.articulation.value(QuickTimeModern::kDLSSlotEnvelopeAttack), 300);
		TS_ASSERT_EQUALS(own.articulation.value(QuickTimeModern::kDLSSlotEnvelopeRelease), 100);
		TS_ASSERT_EQUALS(own.articulation.value(8), 5);
		TS_ASSERT_EQUALS(own.articulation.connectionCount(), 3u);
		TS_ASSERT_EQUALS(own.waveLink.tableIndex, 0u);

		// The bank of the drums is 1
		const DLSInstrument &drums = collection.instrument(1);
		TS_ASSERT_EQUALS(drums.bankNumber, 1u);
		TS_ASSERT_EQUALS(drums.patchNumber, 3u + 128u);

		TS_ASSERT_EQUALS(collection.findInstrument(5, 0), &first);
		TS_ASSERT_EQUALS(collection.findInstrument(3, 1), &drums);
		TS_ASSERT(!collection.findInstrument(3, 0));
		// The table of the programs has the last instrument that names a program
		TS_ASSERT_EQUALS(collection.bankInstrument(0, 5), &collection.instrument(2));
		TS_ASSERT_EQUALS(collection.bankInstrument(1, 3), &drums);
		TS_ASSERT(!collection.bankInstrument(1, 5));
		TS_ASSERT(!collection.bankInstrument(0, 200));

		const DLSRegion *found[4];
		TS_ASSERT_EQUALS(first.findRegions(30, 100, found, 4), 1u);
		TS_ASSERT_EQUALS(found[0], &first.regions[0]);
		TS_ASSERT_EQUALS(first.findRegions(61, 0, found, 4), 1u);
		TS_ASSERT_EQUALS(found[0], &first.regions[1]);
		TS_ASSERT_EQUALS(first.findRegions(61, 0, found, 0), 0u);
		TS_ASSERT_EQUALS(collection.instrument(2).findRegions(9, 0, found, 4), 0u);
	}

	void testSmallBankWaves() {
		using namespace QuickTimeModernDlsTest;
		using QuickTimeModern::DLSCollection;
		using QuickTimeModern::DLSWave;

		Bytes file = smallBank();
		DLSCollection collection;

		TS_ASSERT(collection.load(new Common::MemoryReadStream(file.data.data(), file.data.size()), DisposeAfterUse::NO));
		TS_ASSERT(!collection.isWaveLoaded(0));
		TS_ASSERT(!collection.isWaveLoaded(1));
		TS_ASSERT(!collection.areWavesLoaded(collection.instrument(0)));

		// The 8 bit samples are unsigned, the 16 bit samples are divided by 256.
		const DLSWave *eight = collection.wave(0);
		TS_ASSERT(eight && eight->isValid());
		TS_ASSERT(collection.isWaveLoaded(0));
		TS_ASSERT_EQUALS(eight->bitsPerSample(), 8u);
		TS_ASSERT_EQUALS(eight->samplesPerSecond(), 22050u);
		TS_ASSERT_EQUALS(eight->byteCount(), 5u);
		TS_ASSERT_EQUALS(eight->sampleCount(), 5u);
		TS_ASSERT_EQUALS(eight->frameCount(), 5u);
		TS_ASSERT_EQUALS(eight->samples()[0], 0.0f);
		TS_ASSERT_EQUALS(eight->samples()[1], -128.0f);
		TS_ASSERT_EQUALS(eight->samples()[2], 127.0f);
		TS_ASSERT_EQUALS(eight->samples()[3], 2.0f);
		TS_ASSERT_EQUALS(eight->samples()[4], -2.0f);
		TS_ASSERT(eight->hasWaveSample());
		TS_ASSERT_EQUALS(eight->waveSample().loopStart, 2u);
		TS_ASSERT_EQUALS(eight->waveSample().loopLength, 4u);
		TS_ASSERT_EQUALS(collection.wave(0), eight);

		const DLSWave *sixteen = collection.wave(1);
		TS_ASSERT(sixteen && sixteen->isValid());
		TS_ASSERT_EQUALS(sixteen->sampleCount(), 4u);
		TS_ASSERT_EQUALS(sixteen->samples()[0], 0.0f);
		TS_ASSERT_EQUALS(sixteen->samples()[1], 1.0f);
		TS_ASSERT_EQUALS(sixteen->samples()[2], -1.0f);
		TS_ASSERT_EQUALS(sixteen->samples()[3], 32767.0f / 256.0f);

		TS_ASSERT(!collection.wave(2));
		TS_ASSERT(collection.areWavesLoaded(collection.instrument(0)));
	}

	void testPartPrograms() {
		using namespace QuickTimeModernDlsTest;
		using QuickTimeModern::DLSCollection;

		Bytes file = smallBank();
		DLSCollection collection;

		TS_ASSERT(collection.load(new Common::MemoryReadStream(file.data.data(), file.data.size()), DisposeAfterUse::NO));
		TS_ASSERT(!collection.partInstrument(0));

		// A part that has a program has the waves of its instrument ready.
		collection.setPartProgram(4, 5, 0);
		TS_ASSERT_EQUALS(collection.partInstrument(4), &collection.instrument(2));
		TS_ASSERT(collection.areWavesLoaded(collection.instrument(2)));
		TS_ASSERT(!collection.areWavesLoaded(collection.instrument(0)));
		collection.setPartProgram(4, 3, 1);
		TS_ASSERT_EQUALS(collection.partInstrument(4), &collection.instrument(1));
		collection.setPartProgram(4, 9, 0);
		TS_ASSERT(!collection.partInstrument(4));
		collection.setPartProgram(16, 5, 0);
		TS_ASSERT(!collection.partInstrument(16));
	}

	// A bank that ends anywhere, or that has a size that is wrong, is read without harm
	void testDamagedBank() {
		using namespace QuickTimeModernDlsTest;
		using QuickTimeModern::DLSCollection;

		Bytes file = smallBank();

		for (uint32 length = 0; length < file.size(); length += 3) {
			DLSCollection collection;
			collection.load(new Common::MemoryReadStream(file.data.data(), length), DisposeAfterUse::YES);

			for (uint32 i = 0; i < collection.waveCount(); i++)
				collection.wave(i);
		}

		// Every byte of the bank set to the largest value in turn
		for (uint32 position = 0; position < file.size(); position += 2) {
			Common::Array<byte> damaged = file.data;
			damaged[position] = 0xFF;

			DLSCollection collection;
			collection.load(new Common::MemoryReadStream(damaged.data(), damaged.size()), DisposeAfterUse::YES);

			for (uint32 i = 0; i < collection.waveCount(); i++)
				collection.wave(i);
		}
	}

	void testNotABank() {
		Bytes junk;
		junk.tag("RIFF");
		junk.u32(4);
		junk.tag("WAVE");

		QuickTimeModern::DLSCollection collection;
		TS_ASSERT(!collection.load(new Common::MemoryReadStream(junk.data.data(), junk.data.size()), DisposeAfterUse::NO));
		TS_ASSERT(!collection.isValid());

		// A bank without a wave table is not valid
		Bytes content;
		content.tag("DLS ");
		Bytes file;
		file.tag("RIFF");
		file.u32(content.size());
		file.bytes(content);
		TS_ASSERT(!collection.load(new Common::MemoryReadStream(file.data.data(), file.data.size()), DisposeAfterUse::NO));
	}

	// A file like the one of the instruments: the bank behind some other data, and after it a
	// resource fork with the offset of the bank, and the trailer
	void testBankInTheFileOfTheInstruments() {
		using namespace QuickTimeModernDlsTest;

		Bytes bank = smallBank();
		const uint32 bankOffset = 0x300;

		Bytes file;
		for (uint32 i = 0; i < bankOffset; i++)
			file.u8(i & 0xFF);

		file.bytes(bank);
		uint32 dataSize = file.size();

		// The resource fork: the header, the data of the resource 'dlsz', and the map. The map
		// has the copy of the header, the next map, the file reference and the attributes, the
		// offsets of the list of types and of the names, the list of types (one type) and the
		// list of its resources (two, of which the second is the one that is wanted).
		const uint32 dataStart = 0x100;
		const uint32 dataLength = 8;
		const uint32 mapSize = 28 + 2 + 8 + 12 * 2;
		BigBytes fork;
		fork.u32(dataStart);
		fork.u32(dataStart + dataLength);
		fork.u32(dataLength);
		fork.u32(mapSize);
		while (fork.size() < dataStart)
			fork.u8(0);

		fork.u32(4);
		fork.u32(bankOffset);

		fork.u32(dataStart);
		fork.u32(dataStart + dataLength);
		fork.u32(dataLength);
		fork.u32(mapSize);
		fork.u32(0);
		fork.u16(0);
		fork.u16(0);
		fork.u16(28);
		fork.u16(mapSize);
		fork.u16(0);
		fork.u32(MKTAG('d', 'l', 's', 'z'));
		fork.u16(1);
		fork.u16(10);
		fork.u16(7);
		fork.u16(0xFFFF);
		fork.u32(0x00000008);
		fork.u32(0);
		fork.u16(0xF830);
		fork.u16(0xFFFF);
		fork.u32(0x00000000);
		fork.u32(0);

		uint32 forkOffset = file.size();
		file.bytes(fork);

		// The trailer: a zero entry, the entries of the forks and the signature
		BigBytes trailer;
		trailer.u32(0);
		trailer.u32(0);
		trailer.u32(0);
		trailer.u32(MKTAG('d', 'a', 't', 'a'));
		trailer.u32(0);
		trailer.u32(dataSize);
		trailer.u32(MKTAG('r', 's', 'r', 'c'));
		trailer.u32(forkOffset);
		trailer.u32(fork.size());
		const char *signature = "mkQuickTime";
		for (int i = 0; i < 11; i++)
			trailer.u8((byte)signature[i]);

		trailer.u8(0xAA);
		file.bytes(trailer);

		Common::MemoryReadStream stream(file.data.data(), file.data.size());
		uint32 offset = 0;
		TS_ASSERT(QuickTimeModern::dlsFindBankOffset(&stream, offset));
		TS_ASSERT_EQUALS(offset, bankOffset);

		QuickTimeModern::DLSCollection collection;
		TS_ASSERT(collection.open(new Common::MemoryReadStream(file.data.data(), file.data.size()), DisposeAfterUse::YES));
		TS_ASSERT_EQUALS(collection.instrumentCount(), 3u);
		TS_ASSERT(collection.wave(1));
		TS_ASSERT_EQUALS(collection.wave(1)->sampleCount(), 4u);

		// A bank that has no fork starts at the first byte
		Common::MemoryReadStream plain(bank.data.data(), bank.data.size());
		TS_ASSERT(QuickTimeModern::dlsFindBankOffset(&plain, offset));
		TS_ASSERT_EQUALS(offset, 0u);
	}

	// Every instrument, region, articulation and wave of the real bank, against the reader of the
	// original
	void testRealBank() {
		Common::SeekableReadStream *file = QuickTimeModernDlsTest::openBankFile();
		if (!file)
			return;

		bool isBank = isQuickTime5Bank(file);
		QuickTimeModern::DLSCollection collection;

		// The files of QuickTime 3 and 4.1.2 hold the instruments in another form
		if (!isBank) {
			TS_ASSERT(!collection.open(file, DisposeAfterUse::YES));
			TS_ASSERT(!collection.isValid());
			return;
		}

		TS_ASSERT(collection.open(file, DisposeAfterUse::YES));
		TS_ASSERT(collection.isValid());

		Common::String references = QuickTimeModernDlsTest::environmentValue("QUICKTIME_SYNTH_REFS");
		if (references.empty())
			return;

		Common::FSNode referenceFile = Common::FSNode(Common::Path(references)).getChild("dls_bank.txt");
		if (!referenceFile.exists())
			return;

		Common::ScopedPtr<Common::SeekableReadStream> expected(referenceFile.createReadStream());
		Common::Array<Common::String> lines;
		QuickTimeModernDlsTest::dumpBank(lines, collection);

		uint mismatches = 0;
		uint index = 0;
		while (!expected->eos()) {
			Common::String line = expected->readLine();
			if (expected->eos() && line.empty())
				break;

			if (index >= lines.size() || lines[index] != line) {
				if (mismatches < 8)
					TS_FAIL(Common::String::format("line %u: expected '%s' got '%s'", index + 1, line.c_str(),
							index < lines.size() ? lines[index].c_str() : "(none)").c_str());

				mismatches++;
			}

			index++;
		}

		TS_ASSERT_EQUALS(mismatches, 0u);
		TS_ASSERT_EQUALS(index, lines.size());
	}
};
