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

#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/tokenizer.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/bank_ssai.h"

#undef getenv

// The reader of the instrument bank of QuickTime 3.0 and 4.1.2: the resource fork that follows
// the library, the list of instruments, and an instrument with what it refers to. A small bank
// that the test makes is read always. The bank of the original QuickTime is read when the
// variable QUICKTIME_MUSIC_BANK holds the file or the folder that has it; the lists of
// instruments and the instruments that the original QuickTime reads from the same file are in the
// folder of the variable QUICKTIME_SYNTH_REFS.

namespace QuickTimeModernBankSsaiTest {

using QuickTimeModernSpriteTest::Bytes;
using QuickTimeModernSpriteTest::append;
using QuickTimeModernSpriteTest::container;
using QuickTimeModernSpriteTest::leaf;
using QuickTimeModernSpriteTest::node;
using QuickTimeModernSpriteTest::put16;
using QuickTimeModernSpriteTest::put32;

inline void putString(Bytes &bytes, const char *text, uint field) {
	const uint length = strlen(text);
	bytes.push_back((byte)length);
	for (uint i = 0; i < length; i++)
		bytes.push_back((byte)text[i]);

	for (uint i = length + 1; i < field; i++)
		bytes.push_back(0);
}

inline Bytes tone(const char *name, uint32 number, uint32 gm) {
	Bytes data;
	put32(data, MKTAG('s', 's', ' ', ' '));
	putString(data, "", 32);
	putString(data, name, 32);
	put32(data, number);
	put32(data, gm);
	return leaf(MKTAG('t', 'o', 'n', 'e'), 1, data);
}

inline Bytes knobs(uint32 count, const uint32 *pairs) {
	Bytes data;
	put32(data, count);
	put32(data, 0);
	for (uint32 i = 0; i < count * 2; i++)
		put32(data, pairs[i]);

	return leaf(MKTAG('k', 'n', 'b', 'l'), 1, data);
}

inline Bytes header(uint16 sampleId, uint32 frames, uint32 loopStart, uint32 low, uint32 high) {
	Bytes data;
	put32(data, MKTAG('r', 'a', 'w', ' '));
	put16(data, 1);
	put16(data, 8);
	put32(data, 22050 << 16);
	put16(data, sampleId);
	put32(data, 3);
	put32(data, frames);
	put32(data, 1);
	put32(data, loopStart);
	put32(data, frames);
	put32(data, 60 * 256);
	put32(data, low);
	put32(data, high);
	return leaf(MKTAG('s', 'd', 's', 'c'), 1, data);
}

inline Bytes quid(byte first) {
	Bytes data;
	for (uint i = 0; i < 16; i++)
		data.push_back((byte)(first + i));

	return leaf(MKTAG('q', 'u', 'i', 'd'), 1, data);
}

inline Bytes sampleBytes(byte first, uint count) {
	Bytes data;
	for (uint i = 0; i < count; i++)
		data.push_back((byte)(first + i * 3));

	return data;
}

// A resource of the fork that the test makes
struct Resource {
	uint32 type;
	int16 id;
	const char *name;
	Bytes data;
};

// The file of a bank: a few bytes of the library, the resource fork and the trailer that lists
// the two
inline Bytes makeFile(const Common::Array<Resource> &resources, bool trailer = true) {
	// The types in the order that they first appear
	Common::Array<uint32> types;
	for (uint i = 0; i < resources.size(); i++) {
		bool known = false;
		for (uint k = 0; k < types.size(); k++)
			known |= types[k] == resources[i].type;

		if (!known)
			types.push_back(resources[i].type);
	}

	Bytes dataSection;
	Common::Array<uint32> offsets;
	for (uint i = 0; i < resources.size(); i++) {
		offsets.push_back(dataSection.size());
		put32(dataSection, resources[i].data.size());
		append(dataSection, resources[i].data);
	}

	Bytes names;
	Common::Array<int> nameOffsets;
	for (uint i = 0; i < resources.size(); i++) {
		if (resources[i].name) {
			nameOffsets.push_back(names.size());
			names.push_back((byte)strlen(resources[i].name));
			for (uint k = 0; resources[i].name[k]; k++)
				names.push_back((byte)resources[i].name[k]);
		} else {
			nameOffsets.push_back(-1);
		}
	}

	const uint typeListSize = 2 + 8 * types.size();
	Bytes typeList;
	Bytes references;
	put16(typeList, types.size() - 1);
	for (uint t = 0; t < types.size(); t++) {
		uint count = 0;
		for (uint i = 0; i < resources.size(); i++) {
			if (resources[i].type != types[t])
				continue;

			count++;
			put16(references, (uint16)resources[i].id);
			put16(references, (uint16)nameOffsets[i]);
			put32(references, offsets[i]);
			put32(references, 0);
		}

		put32(typeList, types[t]);
		put16(typeList, count - 1);
		put16(typeList, typeListSize + (references.size() - count * 12));
	}

	const uint32 mapSize = 28 + typeList.size() + references.size() + names.size();
	Bytes map;
	for (uint i = 0; i < 16; i++)
		map.push_back(0);

	put32(map, 0);
	put16(map, 0);
	put16(map, 0);
	put16(map, 28);
	put16(map, 28 + typeList.size() + references.size());
	append(map, typeList);
	append(map, references);
	append(map, names);

	Bytes fork;
	put32(fork, 256);
	put32(fork, 256 + dataSection.size());
	put32(fork, dataSection.size());
	put32(fork, mapSize);
	for (uint i = 16; i < 256; i++)
		fork.push_back(0);

	append(fork, dataSection);
	append(fork, map);

	Bytes file;
	for (uint i = 0; i < 16; i++)
		file.push_back((byte)('A' + i));

	append(file, fork);
	if (!trailer)
		return file;

	put32(file, 0);
	put32(file, 0);
	put32(file, 0);
	put32(file, MKTAG('d', 'a', 't', 'a'));
	put32(file, 0);
	put32(file, 16);
	put32(file, MKTAG('r', 's', 'r', 'c'));
	put32(file, 16);
	put32(file, fork.size());
	const char *signature = "mkQuickTime";
	for (uint i = 0; i < 11; i++)
		file.push_back((byte)signature[i]);

	file.push_back(0xAA);
	return file;
}

inline void addRecord(Bytes &list, const char *name, int16 id, int16 number, uint32 match) {
	putString(list, name, 32);
	put16(list, (uint16)id);
	put16(list, (uint16)number);
	put32(list, match);
	put32(list, 0);
}

// Three instruments and a heading:
//   Base (1): two regions, the first with a sample of its own with an id, the second without one
//   Derived (1025): the instrument Base with other knobs
//   Parts (2): a region of the sample of Base
inline Common::Array<Resource> smallBank() {
	Common::Array<Resource> resources;

	const uint32 baseKnobs[] = {0x02000001, 10, 0x02000002, 20};
	Common::Array<Bytes> base;
	base.push_back(tone("Base", 1, 1));
	base.push_back(knobs(2, baseKnobs));

	const uint32 regionKnobs[] = {0x02000005, 55};
	Common::Array<Bytes> first;
	first.push_back(header(5, 8, 2, 0, 60 * 256));
	Common::Array<Bytes> second;
	second.push_back(header(6, 4, 0, 60 * 256 + 1, 127 * 256));
	second.push_back(knobs(1, regionKnobs));
	base.push_back(node(MKTAG('s', 'i', 'n', 'f'), 1, first));
	base.push_back(node(MKTAG('s', 'i', 'n', 'f'), 2, second));

	Common::Array<Bytes> sample;
	sample.push_back(leaf(MKTAG('s', 'd', 'a', 't'), 5, sampleBytes(10, 8)));
	sample.push_back(quid(0x40));
	base.push_back(node(MKTAG('s', 'm', 'i', 'n'), 5, sample));
	base.push_back(leaf(MKTAG('s', 'd', 'a', 't'), 6, sampleBytes(100, 4)));

	Resource baseResource = {MKTAG('s', 's', 'a', 'i'), 1, "Base        ", container(node(MKTAG('s', 'e', 'a', 'n'), 1, base))};
	resources.push_back(baseResource);

	Common::Array<Bytes> reference;
	reference.push_back(tone("Base", 1, 1));
	Common::Array<Bytes> derived;
	derived.push_back(tone("Derived", 1025, 1));
	const uint32 derivedKnobs[] = {0x02000002, 99, 0x02000009, 7};
	derived.push_back(knobs(2, derivedKnobs));
	derived.push_back(node(MKTAG('i', 'r', 'e', 'f'), 1, reference));
	Resource derivedResource = {MKTAG('s', 's', 'a', 'i'), 1025, "Derived     ", container(node(MKTAG('s', 'e', 'a', 'n'), 1, derived))};
	resources.push_back(derivedResource);

	Common::Array<Bytes> partReference;
	partReference.push_back(tone("Base", 1, 1));
	partReference.push_back(quid(0x40));
	Common::Array<Bytes> part;
	part.push_back(header(0, 0, 0, 12 * 256, 24 * 256));
	part.push_back(node(MKTAG('i', 'r', 'e', 'f'), 1, partReference));
	Common::Array<Bytes> parts;
	parts.push_back(tone("Parts", 2, 2));
	parts.push_back(node(MKTAG('s', 'i', 'n', 'f'), 1, part));
	Resource partsResource = {MKTAG('s', 's', 'a', 'i'), 2, "Parts       ", container(node(MKTAG('s', 'e', 'a', 'n'), 1, parts))};
	resources.push_back(partsResource);

	Bytes list;
	put32(list, 4);
	addRecord(list, "Group", -32767, 0, 0);
	addRecord(list, "Base        ", 1, 1, 0x06020000);
	addRecord(list, "Derived     ", 1025, 1025, 0x06020000);
	addRecord(list, "Parts       ", 2, 2, 0x06020000);
	Resource listResource = {MKTAG('i', 'c', 'l', 's'), 128, "Instrument List", list};
	resources.push_back(listResource);
	return resources;
}

inline Common::SeekableReadStream *streamOf(const Bytes &bytes) {
	byte *copy = (byte *)malloc(bytes.size() ? bytes.size() : 1);
	if (bytes.size())
		memcpy(copy, bytes.data(), bytes.size());

	return new Common::MemoryReadStream(copy, bytes.size(), DisposeAfterUse::YES);
}

inline Common::String environment(const char *name) {
	const char *value = getenv(name);
	return value ? value : "";
}

// The file system needs a system object while the bank of the original is read
class System {
public:
	System() : _installed(false) {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!environment("QUICKTIME_MUSIC_BANK").empty() && !environment("QUICKTIME_SYNTH_REFS").empty()) {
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

// The file of the bank of the original, from the file or the folder that the variable names
inline Common::SeekableReadStream *openBankFile() {
	const Common::String path = environment("QUICKTIME_MUSIC_BANK");
	if (path.empty())
		return nullptr;

	Common::FSNode node((Common::Path(path)));
	if (node.isDirectory()) {
		Common::FSNode direct = node.getChild("QuickTimeMusicalInstruments.qtx");
		node = direct.exists() ? direct : node.getChild("QuickTime").getChild("QuickTimeMusicalInstruments.qtx");
	}

	return node.createReadStream();
}

// A line of the reference list: the tokens, with the text between brackets as one of them
struct Line {
	Common::Array<Common::String> token;
	Common::String text;

	explicit Line(const Common::String &line) {
		Common::String rest = line;
		const int open = rest.findFirstOf('[');
		const int close = rest.findLastOf(']');
		if (open >= 0 && close > open) {
			text = rest.substr(open + 1, close - open - 1);
			rest = rest.substr(0, open) + "~" + rest.substr(close + 1);
		}

		Common::StringTokenizer tokenizer(rest, " ");
		while (!tokenizer.empty())
			token.push_back(tokenizer.nextToken());
	}

	uint32 u(uint i) const { return (uint32)strtoul(token[i].c_str(), nullptr, 10); }
	int32 i(uint i_) const { return (int32)strtol(token[i_].c_str(), nullptr, 10); }
	uint32 h(uint i_) const { return (uint32)strtoul(token[i_].c_str(), nullptr, 16); }
};

inline Common::String hexOf(const uint32 *words, uint count) {
	Common::String text;
	for (uint i = 0; i < count; i++)
		text += Common::String::format("%08x", words[i]);

	return text;
}

// The text of the list of knobs of a count and the digest of the bytes the original has them in
inline Common::String knobText(const Common::Array<QuickTimeModern::SynthKnob> &knobs, bool present) {
	if (!present)
		return "- -";

	Common::Array<byte> bytes;
	for (uint i = 0; i < knobs.size(); i++) {
		put32(bytes, knobs[i].number);
		put32(bytes, (uint32)knobs[i].value);
	}

	Common::MemoryReadStream stream(bytes.data(), bytes.size());
	return Common::String::format("%u ", knobs.size()) + Common::computeStreamMD5AsString(stream);
}

} // End of namespace QuickTimeModernBankSsaiTest

class QuickTimeModernBankSsaiTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernBankSsaiTest::Bytes Bytes;
	typedef QuickTimeModern::SsaiBank Bank;

	static Bank *openSmall() {
		return Bank::open(QuickTimeModernBankSsaiTest::streamOf(QuickTimeModernBankSsaiTest::makeFile(QuickTimeModernBankSsaiTest::smallBank())));
	}

public:
	void test_a_file_that_is_no_bank_is_refused() {
		using namespace QuickTimeModernBankSsaiTest;

		Bytes noise;
		for (uint i = 0; i < 2000; i++)
			noise.push_back((byte)(i * 7));

		TS_ASSERT(!Bank::open(streamOf(noise)));
		TS_ASSERT(!Bank::open(streamOf(Bytes())));
		TS_ASSERT(!Bank::open(streamOf(makeFile(smallBank(), false))));

		Common::Array<Resource> none;
		Resource other = {MKTAG('s', 't', 'r', ' '), 1, nullptr, Bytes(8, 'x')};
		none.push_back(other);
		TS_ASSERT(!Bank::open(streamOf(makeFile(none))));
	}

	void test_the_list_of_instruments_is_read() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		TS_ASSERT_EQUALS(bank->entryCount(), 4u);
		TS_ASSERT_EQUALS(bank->count(), 3u);
		TS_ASSERT_EQUALS(bank->name(0), "Base        ");
		TS_ASSERT_EQUALS(bank->id(1), 1025);
		TS_ASSERT_EQUALS(bank->number(2), 2);
		TS_ASSERT(!bank->entry(0).isInstrument);
		TS_ASSERT_EQUALS(bank->entry(0).name, "Group");
	}

	void test_the_descriptors_are_the_melodic_instruments_then_the_other_ones() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		TS_ASSERT_EQUALS(bank->descriptorCount(), 4u);
		TS_ASSERT_EQUALS(bank->descriptor(0).number, 1);
		TS_ASSERT_EQUALS(bank->descriptor(1).number, 2);
		TS_ASSERT(!bank->descriptor(0).named);
		TS_ASSERT_EQUALS(bank->descriptor(2).number, 0);
		TS_ASSERT_EQUALS(bank->descriptor(2).entry, 0u);
		TS_ASSERT_EQUALS(bank->descriptor(3).number, 1025);
		TS_ASSERT(bank->descriptor(3).named);

		uint32 melodic[4] = {0, 0, 0, 0};
		uint32 percussion[4] = {0, 0, 0, 0};
		int32 other = -1;
		bank->countInstruments(melodic, percussion, other);
		TS_ASSERT_EQUALS(other, 1);
		TS_ASSERT_DIFFERS(melodic[0], 0u);
		TS_ASSERT_EQUALS(percussion[0] | percussion[1] | percussion[2] | percussion[3], 0u);
	}

	void test_an_instrument_is_found_by_number_by_general_midi_number_and_by_name() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		QuickTimeModern::SynthTone tone;
		tone.instrumentNumber = 1025;
		uint32 flags = 0;
		TS_ASSERT_EQUALS(bank->findBest(tone, &flags), 3u);
		TS_ASSERT(flags & 0x200);

		tone.instrumentNumber = 0;
		tone.gmNumber = 2;
		TS_ASSERT_EQUALS(bank->findBest(tone), 1u);

		tone.gmNumber = 0;
		tone.instrumentNumber = 0xFFFFFFFF;
		tone.instrumentName = "";
		tone.gmNumber = 1;
		TS_ASSERT_EQUALS(bank->findBest(tone), 0u);

		// A number from 0x20000 is the index of a descriptor
		tone = QuickTimeModern::SynthTone();
		tone.instrumentNumber = 0x20001;
		TS_ASSERT_EQUALS(bank->findBest(tone, &flags), 1u);
		TS_ASSERT_EQUALS(flags, 9u);
	}

	void test_the_container_of_an_instrument_is_the_resource() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		QuickTime::AtomContainer atoms;
		TS_ASSERT(bank->readContainer(0, atoms));
		TS_ASSERT_EQUALS(atoms.countChildren(0, MKTAG('s', 'i', 'n', 'f')), 2u);
		TS_ASSERT(!bank->readContainer(3, atoms));
	}

	void test_an_instrument_has_its_regions_samples_and_knobs() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		QuickTimeModern::SynthInstrumentPtr base = bank->load(0);
		TS_ASSERT(base);
		if (!base)
			return;

		TS_ASSERT_EQUALS(base->name, "Base");
		TS_ASSERT_EQUALS(base->requestedNumber, 1);
		TS_ASSERT(base->hasKnobs);
		TS_ASSERT_EQUALS(base->knobs.size(), 2u);
		TS_ASSERT_EQUALS(base->knobs[1].number, 0x02000002u);
		TS_ASSERT_EQUALS(base->knobs[1].value, 20);
		TS_ASSERT_EQUALS(base->knobs[1].index(), 2u);
		TS_ASSERT_EQUALS(base->regions.size(), 2u);

		TS_ASSERT_EQUALS(base->regions[0].lowKey, 0);
		TS_ASSERT_EQUALS(base->regions[0].highKey, 60 * 256);
		TS_ASSERT_EQUALS(base->regions[1].lowKey, 60 * 256 + 1);
		TS_ASSERT(base->regions[0].knobs.empty());
		TS_ASSERT_EQUALS(base->regions[1].knobs.size(), 1u);
		TS_ASSERT_EQUALS(base->regions[1].knobs[0].value, 55);

		const QuickTimeModern::SynthSample &first = *base->regions[0].sample;
		TS_ASSERT_EQUALS(first.dataFormat, MKTAG('r', 'a', 'w', ' '));
		TS_ASSERT_EQUALS(first.channels, 1u);
		TS_ASSERT_EQUALS(first.sampleSize, 8u);
		TS_ASSERT_EQUALS(first.sampleRate, 22050u << 16);
		TS_ASSERT_EQUALS(first.frameCount, 8u);
		TS_ASSERT_EQUALS(first.loopStart, 2u);
		TS_ASSERT_EQUALS(first.loopEnd, 8u);
		TS_ASSERT_EQUALS(first.rootKey, 60u * 256);
		TS_ASSERT_EQUALS(first.key.kind, 0u);
		TS_ASSERT_EQUALS(first.key.id[0], 0x40414243u);
		TS_ASSERT(first.data == QuickTimeModernBankSsaiTest::sampleBytes(10, 8));

		// A sample with no identifier gets one of the instrument and its number in it
		const QuickTimeModern::SynthSample &second = *base->regions[1].sample;
		TS_ASSERT_EQUALS(second.key.kind, 1u);
		TS_ASSERT_EQUALS(second.key.id[1], 6u);
		TS_ASSERT(second.data == QuickTimeModernBankSsaiTest::sampleBytes(100, 4));

		int32 table[8];
		for (uint i = 0; i < 8; i++)
			table[i] = -1;

		base->applyKnobs(table, 3);
		TS_ASSERT_EQUALS(table[1], 10);
		TS_ASSERT_EQUALS(table[2], 20);
		TS_ASSERT_EQUALS(table[3], -1);
		TS_ASSERT(bank->load(0) == base);
	}

	void test_an_instrument_that_refers_to_another_has_its_regions_and_a_merge_of_the_knobs() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		QuickTimeModern::SynthInstrumentPtr base = bank->load(0);
		QuickTimeModern::SynthInstrumentPtr derived = bank->load(1);
		TS_ASSERT(base && derived);
		if (!base || !derived)
			return;

		TS_ASSERT_EQUALS(derived->name, "Derived");
		TS_ASSERT_EQUALS(derived->requestedNumber, 1025);
		TS_ASSERT_EQUALS(derived->regions.size(), 2u);
		TS_ASSERT(derived->regions[0].sample == base->regions[0].sample);
		TS_ASSERT(derived->regions[1].sample == base->regions[1].sample);
		TS_ASSERT_EQUALS(derived->regions[1].knobs.size(), 1u);

		// The knob that both have takes the value of the instrument referred to, the one
		// that only that has is written after the knobs of the instrument
		TS_ASSERT_EQUALS(derived->knobs.size(), 3u);
		TS_ASSERT_EQUALS(derived->knobs[0].number, 0x02000002u);
		TS_ASSERT_EQUALS(derived->knobs[0].value, 20);
		TS_ASSERT_EQUALS(derived->knobs[1].number, 0x02000009u);
		TS_ASSERT_EQUALS(derived->knobs[1].value, 7);
		TS_ASSERT_EQUALS(derived->knobs[2].number, 0x02000001u);
		TS_ASSERT_EQUALS(derived->knobs[2].value, 10);
	}

	void test_a_region_of_a_sample_of_another_instrument_shares_it() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		QuickTimeModern::SynthInstrumentPtr parts = bank->load(2);
		TS_ASSERT(parts);
		if (!parts)
			return;

		QuickTimeModern::SynthInstrumentPtr base = bank->load(0);
		TS_ASSERT_EQUALS(parts->regions.size(), 1u);
		TS_ASSERT(parts->regions[0].sample == base->regions[0].sample);
		TS_ASSERT_EQUALS(parts->regions[0].lowKey, 12 * 256);
		TS_ASSERT_EQUALS(parts->regions[0].highKey, 24 * 256);
		TS_ASSERT(!parts->hasKnobs);
	}

	void test_a_tone_loads_the_instrument_it_is_asked_for() {
		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		QuickTimeModern::SynthTone tone;
		tone.instrumentNumber = 2;
		uint index = 99;
		QuickTimeModern::SynthInstrumentPtr parts = bank->loadTone(tone, &index);
		TS_ASSERT(parts);
		TS_ASSERT_EQUALS(index, 2u);
		TS_ASSERT_EQUALS(parts ? parts->name : Common::String(), "Parts");

		bank->purge();
		TS_ASSERT(bank->load(2) != parts);
	}

	void test_a_bank_with_no_list_has_its_instruments_in_the_order_of_the_resources() {
		using namespace QuickTimeModernBankSsaiTest;

		Common::Array<Resource> resources;
		Common::Array<Bytes> atoms;
		atoms.push_back(tone("Seven", 7, 7));
		Resource instrument = {MKTAG('s', 's', 'a', 'i'), 7, "Seven       ", container(node(MKTAG('s', 'e', 'a', 'n'), 1, atoms))};
		resources.push_back(instrument);
		Bytes name;
		putString(name, "Library", 32);
		Resource library = {MKTAG('i', 'c', 'n', 'm'), 1, nullptr, name};
		resources.push_back(library);

		Common::ScopedPtr<Bank> bank(Bank::open(streamOf(makeFile(resources))));
		TS_ASSERT(bank);
		if (!bank)
			return;

		TS_ASSERT_EQUALS(bank->count(), 1u);
		TS_ASSERT_EQUALS(bank->entryCount(), 2u);
		TS_ASSERT_EQUALS(bank->entry(0).name, "Library");
		TS_ASSERT(!bank->entry(0).isInstrument);
		TS_ASSERT_EQUALS(bank->name(0), "Seven       ");
		TS_ASSERT_EQUALS(bank->id(0), 7);
		TS_ASSERT_EQUALS(bank->descriptorCount(), 2u);
		TS_ASSERT_EQUALS(bank->descriptor(0).number, 0);
		TS_ASSERT_EQUALS(bank->descriptor(1).number, 65538);

		QuickTimeModern::SynthInstrumentPtr seven = bank->load(0);
		TS_ASSERT(seven);
		TS_ASSERT(seven && seven->regions.empty());
	}

	void test_an_instrument_that_a_tune_carries_is_read_with_samples_of_its_own() {
		using namespace QuickTimeModernBankSsaiTest;

		Common::ScopedPtr<Bank> bank(openSmall());
		TS_ASSERT(bank);
		if (!bank)
			return;

		Common::Array<Bytes> region;
		region.push_back(header(3, 2, 0, 0, 127 * 256));
		Common::Array<Bytes> atoms;
		atoms.push_back(tone("Carried", 0, 0));
		atoms.push_back(node(MKTAG('s', 'i', 'n', 'f'), 1, region));
		atoms.push_back(leaf(MKTAG('s', 'd', 'a', 't'), 3, sampleBytes(7, 2)));
		const Bytes image = container(node(MKTAG('s', 'e', 'a', 'n'), 1, atoms));

		QuickTime::AtomContainer atomic;
		TS_ASSERT(atomic.load(image.data(), image.size()));
		QuickTimeModern::SynthInstrumentPtr first = bank->parse(atomic);
		QuickTimeModern::SynthInstrumentPtr second = bank->parse(atomic);
		TS_ASSERT(first && second);
		if (!first || !second)
			return;

		TS_ASSERT_EQUALS(first->regions.size(), 1u);
		TS_ASSERT_EQUALS(first->regions[0].sample->key.kind, 1u);
		TS_ASSERT_EQUALS(first->regions[0].sample->key.id[0], 0u);
		TS_ASSERT_EQUALS(second->regions[0].sample->key.id[0], 1u);
		TS_ASSERT(first->regions[0].sample != second->regions[0].sample);
	}

	void test_the_original_bank_has_the_instruments_of_the_original() {
		using namespace QuickTimeModernBankSsaiTest;

		QuickTimeModernBankSsaiTest::System system;
		Common::SeekableReadStream *file = openBankFile();
		if (!file)
			return;

		Common::ScopedPtr<Bank> bank(Bank::open(file));
		TS_ASSERT(bank);
		if (!bank)
			return;

		TS_ASSERT_EQUALS(bank->count(), 235u);
		TS_ASSERT_EQUALS(bank->entryCount(), 240u);
		TS_ASSERT_EQUALS(bank->descriptorCount(), 240u);

		uint32 melodic[4] = {0, 0, 0, 0};
		uint32 percussion[4] = {0, 0, 0, 0};
		int32 other = 0;
		bank->countInstruments(melodic, percussion, other);
		uint melodicCount = 0;
		uint percussionCount = 0;
		for (uint w = 0; w < 4; w++) {
			for (uint b = 0; b < 32; b++) {
				melodicCount += (melodic[w] >> b) & 1;
				percussionCount += (percussion[w] >> b) & 1;
			}
		}

		TS_ASSERT_EQUALS(melodicCount, 128u);
		TS_ASSERT_EQUALS(percussionCount, 9u);
		TS_ASSERT_EQUALS(other, 98);
	}

	// The lists of the original QuickTime for the same bank: the entries, the descriptors of the
	// note allocator, the samples and the instruments that its synthesizer reads
	void test_the_lists_and_the_instruments_are_those_of_the_original() {
		using namespace QuickTimeModernBankSsaiTest;

		const Common::String folder = environment("QUICKTIME_SYNTH_REFS");
		if (folder.empty())
			return;

		QuickTimeModernBankSsaiTest::System system;
		Common::SeekableReadStream *file = openBankFile();
		if (!file)
			return;

		Common::ScopedPtr<Bank> bank(Bank::open(file));
		TS_ASSERT(bank);
		if (!bank)
			return;

		Common::FSNode refs = Common::FSNode(Common::Path(folder)).getChild("bank_ssai.txt");
		Common::ScopedPtr<Common::SeekableReadStream> list(refs.createReadStream());
		if (!list)
			return;

		// Every sample of the bank, by identifier
		Common::HashMap<Common::String, QuickTimeModern::SynthSamplePtr> samples;
		for (uint i = 0; i < bank->count(); i++) {
			QuickTimeModern::SynthInstrumentPtr instrument = bank->load(i);
			TSM_ASSERT(bank->name(i).c_str(), instrument);
			for (uint r = 0; instrument && r < instrument->regions.size(); r++)
				samples[hexOf(instrument->regions[r].sample->key.id, 4)] = instrument->regions[r].sample;
		}

		uint checked[128];
		memset(checked, 0, sizeof(checked));
		uint instruments = 0;
		uint regions = 0;
		uint samplesChecked = 0;
		uint currentInstrument = 0;
		QuickTimeModern::SynthInstrumentPtr current;
		while (!list->eos()) {
			const Common::String text = list->readLine();
			if (text.empty() || text[0] == '#')
				continue;

			const Line line(text);
			const char kind = text[0];
			if (kind == 'E' && line.token[1] != "count") {
				const Bank::Entry &entry = bank->entry(line.u(1) - 1);
				TS_ASSERT_EQUALS(entry.resourceId, line.i(2));
				TS_ASSERT_EQUALS(entry.number, line.i(3));
				TS_ASSERT_EQUALS(entry.match, line.h(4));
				TS_ASSERT_EQUALS(entry.name, line.text);
			} else if (kind == 'M') {
				uint32 melodic[4] = {0, 0, 0, 0};
				uint32 percussion[4] = {0, 0, 0, 0};
				int32 other = 0;
				bank->countInstruments(melodic, percussion, other);
				for (uint i = 0; i < 4; i++) {
					TS_ASSERT_EQUALS(melodic[i], line.h(1 + i));
					TS_ASSERT_EQUALS(percussion[i], line.h(5 + i));
				}

				TS_ASSERT_EQUALS(other, line.i(9));
			} else if (kind == 'D') {
				const Bank::Descriptor &d = bank->descriptor(line.u(1));
				TS_ASSERT_EQUALS(d.number, line.i(2));
				TS_ASSERT_EQUALS(d.match, line.h(3));
				TS_ASSERT_EQUALS(d.named ? 1u : 0u, line.u(4));
				TS_ASSERT_EQUALS(d.named ? d.name : Common::String(), line.text);
				TS_ASSERT_EQUALS(d.entry + 1, line.u(6) ? line.u(6) : d.entry + 1);
			} else if (kind == 'S') {
				QuickTimeModern::SynthSamplePtr sample = samples.getValOrDefault(line.token[2], QuickTimeModern::SynthSamplePtr());
				TSM_ASSERT(line.token[2].c_str(), sample);
				if (!sample)
					continue;

				samplesChecked++;
				TS_ASSERT_EQUALS(sample->key.kind, line.u(1));
				TS_ASSERT_EQUALS(sample->dataFormat, line.h(3));
				TS_ASSERT_EQUALS(sample->channels, line.u(4));
				TS_ASSERT_EQUALS(sample->sampleSize, line.u(5));
				TS_ASSERT_EQUALS(sample->sampleRate, line.u(6));
				TS_ASSERT_EQUALS(sample->sampleId, line.u(7));
				TS_ASSERT_EQUALS(sample->silentSlices, line.u(8));
				TS_ASSERT_EQUALS(sample->frameCount, line.u(9));
				TS_ASSERT_EQUALS(sample->loopMode, line.u(10));
				TS_ASSERT_EQUALS(sample->loopStart, line.u(11));
				TS_ASSERT_EQUALS(sample->loopEnd, line.u(12));
				TS_ASSERT_EQUALS(sample->rootKey, line.u(13));
				TS_ASSERT_EQUALS(sample->lowKey, line.u(14));
				TS_ASSERT_EQUALS(sample->highKey, line.u(15));
				TS_ASSERT_EQUALS(sample->data.size(), line.u(17));
				Common::MemoryReadStream stream(sample->data.data(), sample->data.size());
				TS_ASSERT_EQUALS(Common::computeStreamMD5AsString(stream), line.token[18]);
			} else if (kind == 'I') {
				const int id = line.i(1);
				uint index = bank->count();
				for (uint i = 0; i < bank->count(); i++) {
					if (bank->id(i) == id)
						index = i;
				}

				TSM_ASSERT_DIFFERS(line.token[1].c_str(), index, bank->count());
				if (index == bank->count()) {
					current.reset();
					continue;
				}

				instruments++;
				currentInstrument = (uint)id;
				current = bank->load(index);
				TS_ASSERT(current);
				if (!current)
					continue;

				TS_ASSERT_EQUALS(current->name, line.text);
				TS_ASSERT_EQUALS(current->requestedNumber, line.i(3));
				TS_ASSERT_EQUALS(current->regions.size(), line.u(5));
				TS_ASSERT_EQUALS(knobText(current->knobs, current->hasKnobs), line.token[6] + " " + line.token[7]);

				// The descriptor that the original chose for the instrument
				const uint chosen = line.u(4) - 0x20000;
				TS_ASSERT_EQUALS(bank->entry(bank->descriptor(chosen).entry).resourceId, id);
			} else if (kind == 'R' && current && (uint)line.i(1) == currentInstrument) {
				const uint r = line.u(2) - 1;
				TS_ASSERT(r < current->regions.size());
				if (r >= current->regions.size())
					continue;

				const QuickTimeModern::SynthRegion &region = current->regions[r];
				regions++;
				TS_ASSERT_EQUALS(region.lowKey, line.i(3));
				TS_ASSERT_EQUALS(region.highKey, line.i(4));
				TS_ASSERT_EQUALS(region.sample->key.kind, line.u(5));
				TS_ASSERT_EQUALS(hexOf(region.sample->key.id, 4), line.token[6]);
				TS_ASSERT_EQUALS(knobText(region.knobs, !region.knobs.empty()), line.token[7] + " " + line.token[8]);
			}
		}

		TS_ASSERT_EQUALS(instruments, 235u);
		TS_ASSERT_EQUALS(regions, 1544u);
		TS_ASSERT_EQUALS(samplesChecked, 495u);
	}
};
