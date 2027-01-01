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

#ifndef VIDEO_QUICKTIME_MODERN_BANK_SSAI_H
#define VIDEO_QUICKTIME_MODERN_BANK_SSAI_H

#include "common/array.h"
#include "common/hashmap.h"
#include "common/macresman.h"
#include "common/ptr.h"
#include "common/str.h"
#include "common/stream.h"

#include "video/quicktime/common/atom_container.h"

namespace QuickTimeModern {

/**
 * One knob of an instrument or of a region of it: a number that tells which parameter of the
 * synthesizer it sets, and its value.
 */
struct SynthKnob {
	uint32 number;
	int32 value;

	/**
	 * The parameter of the synthesizer; the high byte of the number holds its
	 * kind.
	 */
	uint32 index() const { return number & 0xFFFFFF; }
};

/**
 * The identity of a sample. A sample of the bank has the 16 bytes of its identifier, as four
 * big endian words, and kind 0; one that has none is named after the instrument and its number
 * in it, with kind 1.
 */
struct SynthSampleKey {
	uint32 kind;
	uint32 id[4];

	bool operator==(const SynthSampleKey &other) const;
};

/**
 * A sample as the bank stores it: its description, and the bytes of the data as they are in
 * the bank.
 */
struct SynthSample {
	uint32 dataFormat;     // 'raw ', 'twos' or 'sowt'
	uint16 channels;
	uint16 sampleSize;     // 8 or 16 bits
	uint32 sampleRate;     // 16.16
	uint16 sampleId;
	uint32 silentSlices;
	uint32 frameCount;
	uint32 loopMode;       // 1: the loop is played with a mirror image of itself
	uint32 loopStart;
	uint32 loopEnd;
	uint32 rootKey;
	uint32 lowKey;
	uint32 highKey;
	SynthSampleKey key;
	Common::Array<byte> data;
};

typedef Common::SharedPtr<SynthSample> SynthSamplePtr;

/**
 * A part of an instrument: the sample that plays for a range of keys, and the knobs that
 * change how it plays.
 */
struct SynthRegion {
	int32 lowKey;           // The number of the note times 256.
	int32 highKey;
	SynthSamplePtr sample;
	Common::Array<SynthKnob> knobs;
};

/**
 * An instrument of the bank as the synthesizer plays it: all it refers to is in it.
 */
struct SynthInstrument {
	Common::String name;
	int32 requestedNumber;  // The number the instrument is asked for by.
	bool hasKnobs;          // Whether the instrument has a list of knobs, even an empty one.
	Common::Array<SynthKnob> knobs;
	Common::Array<SynthRegion> regions;

	SynthInstrument() : requestedNumber(0), hasKnobs(false) {}

	/**
	 * Put the knobs in a table of defaults indexed by the parameter of the knob. The knobs of
	 * a number that is not in the table are not applied.
	 *
	 * @param table  The defaults on entry and the result after.
	 * @param count  The size of the table.
	 */
	void applyKnobs(int32 *table, uint count) const;
};

typedef Common::SharedPtr<SynthInstrument> SynthInstrumentPtr;

/**
 * The description of a tone that an instrument is asked for with: the 76 bytes of a tone
 * description of the note allocator.
 */
struct SynthTone {
	uint32 synthesizerType;
	Common::String synthesizerName;
	Common::String instrumentName;
	uint32 instrumentNumber;
	uint32 gmNumber;

	SynthTone() : synthesizerType(0), instrumentNumber(0), gmNumber(0) {}

	/**
	 * Read a tone description.
	 *
	 * @return false when there are not 76 bytes
	 */
	bool read(const byte *data, uint32 size);
};

/**
 * The instrument bank of QuickTime 3.0 and 4.1.2, QuickTimeMusicalInstruments.qtx: a Windows
 * library that has a Macintosh resource fork appended, with the instruments of the Roland GS
 * set as 'ssai' resources. Each is an atom container: the tone description, the sample
 * descriptions with the samples and the knobs, and references to instruments that hold the
 * samples of a variation.
 *
 * The file ends with a trailer that lists the forks; the resource fork is read from it. Opening
 * the bank reads the map of resources and the list of instruments only, an instrument is read
 * when it is asked for.
 *
 * The list of instruments that QuickTime gives to the note allocator has an entry for each
 * 'ssai' resource, and headings of groups of them that have no instrument. The note allocator
 * works on a table of descriptors of the same entries in a fixed order: the 128 melodic
 * instruments of General MIDI, the drum kits, and the other ones after them.
 */
class SsaiBank {
public:
	/** An entry of the list of instruments. */
	struct Entry {
		Common::String name;   // As in the bank, with the blanks it pads names with.
		int16 resourceId;
		int16 number;          // The number of the instrument in the list, 0 for a heading.
		uint32 match;
		bool isInstrument;
	};

	/** An entry of the table of descriptors. */
	struct Descriptor {
		int32 number;          // The instrument number, 0 for a heading.
		uint32 match;
		bool named;            // False for the General MIDI instruments and the kits.
		Common::String name;
		uint entry;            // The index in the list of entries.
	};

	/**
	 * Read a bank. The bank owns the file and closes it with itself, also when it is not one.
	 *
	 * @return the bank, 0 when the file is not a bank of this kind or is damaged
	 */
	static SsaiBank *open(Common::SeekableReadStream *file, DisposeAfterUse::Flag dispose = DisposeAfterUse::YES);

	~SsaiBank();

	/** The number of instruments, those that have an 'ssai' resource. */
	uint count() const { return _instruments.size(); }

	const Common::String &name(uint instrument) const;

	/** The id of the resource of an instrument. */
	int16 id(uint instrument) const;

	/** The number that the list gives to an instrument. */
	int32 number(uint instrument) const;

	/** All the entries of the list, with the headings. */
	uint entryCount() const { return _entries.size(); }
	const Entry &entry(uint index) const;

	uint descriptorCount() const { return _descriptors.size(); }
	const Descriptor &descriptor(uint index) const;

	/**
	 * Read the atom container of an instrument as the bank has it.
	 *
	 * @return false when there is no such instrument or the resource is damaged
	 */
	bool readContainer(uint instrument, QuickTime::AtomContainer &container);

	/**
	 * Read an instrument and what it refers to. The instruments that were read stay in
	 * memory until purge().
	 *
	 * @return the instrument, 0 when it or an instrument it refers to cannot be read
	 */
	SynthInstrumentPtr load(uint instrument);

	/**
	 * Read an instrument that is not in the bank, an atom container that a tune carries. What it
	 * refers to is looked for in the bank; the samples it has get identifiers of their own.
	 *
	 * @return the instrument, 0 when it is damaged or refers to what the bank has not
	 */
	SynthInstrumentPtr parse(const QuickTime::AtomContainer &atomic);

	/**
	 * Read the instrument that a tone is asked for.
	 *
	 * @param tone  The tone; its names and numbers choose the instrument as findBest() does.
	 * @param index Receives the index of the instrument when not 0.
	 */
	SynthInstrumentPtr loadTone(const SynthTone &tone, uint *index = nullptr);

	/**
	 * Choose the descriptor that fits a tone best: the instrument number is looked for first,
	 * then the General MIDI number and the name.
	 *
	 * @param tone   What is asked for; an instrument number from 0x20000 to 0x2FFFF is the
	 *               index of a descriptor.
	 * @param flags  Receives how well the descriptor fits when not 0.
	 * @return the index of the descriptor, 0 when the table is empty
	 */
	uint findBest(const SynthTone &tone, uint32 *flags = nullptr) const;

	/**
	 * Count the instruments and say which of the numbers are there.
	 *
	 * @param melodic    Receives a bit for each General MIDI melodic instrument, 128 bits.
	 * @param percussion Receives a bit for each General MIDI drum kit.
	 * @param other      Receives how many instruments have another number.
	 */
	void countInstruments(uint32 melodic[4], uint32 percussion[4], int32 &other) const;

	/** Give up the instruments and samples that were read. */
	void purge();

private:
	class ForkArchive;

	SsaiBank();

	bool init(Common::SeekableReadStream *file, DisposeAfterUse::Flag dispose);
	bool readList();
	void buildDescriptors();
	bool readContainerOfEntry(uint entry, QuickTime::AtomContainer &container);
	SynthInstrumentPtr loadEntry(uint entry, uint depth);
	SynthInstrumentPtr build(const QuickTime::AtomContainer &source, uint32 identity, uint depth);
	SynthInstrumentPtr loadReferenced(const QuickTime::AtomContainer &source, QuickTime::AtomContainer::Atom reference, uint depth);
	SynthSamplePtr findSample(const SynthSampleKey &key) const;

	Common::SeekableReadStream *_file;
	DisposeAfterUse::Flag _dispose;
	Common::MacResManager _fork;
	Common::Array<Entry> _entries;
	Common::Array<uint> _instruments;
	Common::Array<Descriptor> _descriptors;
	Common::HashMap<int, SynthInstrumentPtr> _loaded;
	Common::Array<SynthSamplePtr> _samples;
	uint32 _nextAnonymous;
};

} // End of namespace QuickTimeModern

#endif
