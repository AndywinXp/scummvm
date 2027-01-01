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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_INSTRUMENT_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_INSTRUMENT_H

#include "common/array.h"
#include "common/mutex.h"
#include "common/ptr.h"

#include "video/quicktime/modern/bank_ssai.h"
#include "video/quicktime/modern/synth_wave.h"

namespace QuickTimeModern {

/**
 * The instruments that the synthesizer has taken from the bank, with the waves that its mixers
 * play: an instrument is made ready the first time a part asks for it and stays. The samples that
 * two instruments share (a variation refers to the samples of its base instrument) become one wave.
 */
class SynthInstrumentCache {
public:
	enum {
		kLibraryBase = 0x20000,   // The numbers from here up are the indexes of the descriptors of the bank.
		kLibraryMask = 0x1FFFF
	};

	/**
	 * @param bank        Where the instruments come from; not owned, may be 0.
	 * @param outputRate  The rate of the synthesizer, 16.16.
	 */
	SynthInstrumentCache(SsaiBank *bank, uint32 outputRate);

	/**
	 * The number of the library for a number that a part asks for: a number of the library is
	 * itself, any other is looked up as the note allocator does.
	 *
	 * @param resolved  Receives the number.
	 * @return 0 or a SynthError
	 */
	int32 resolve(int32 number, int32 &resolved) const;

	/**
	 * Read the instrument that a number names from the bank, so that acquire() finds it ready. It
	 * can be called from any thread; the bank is read under a lock.
	 */
	void prepare(int32 number);

	/**
	 * Find the instrument of a library number, or take it from the bank.
	 *
	 * @param error  Receives 0 or the error.
	 * @return the entry of the instrument, 1 and up, 0 when it cannot be had
	 */
	int32 acquire(int32 resolved, int32 &error);

	// The instrument of an entry; 0 for the entry 0 and for one that does not exist
	const SynthInstrument *instrument(int32 entry) const;

	/** The number that an entry was found for. */
	int32 resolvedNumber(int32 entry) const;

	/** The wave of a region of an entry, counted from 0. */
	const SynthWave *wave(int32 entry, uint region) const;

private:
	struct Entry {
		int32 resolved;
		SynthInstrumentPtr instrument;
		Common::Array<Common::SharedPtr<SynthWave> > waves;   // One for each region.
	};

	struct WaveEntry {
		const SynthSample *sample;
		Common::SharedPtr<SynthWave> wave;
	};

	struct Prepared {
		int32 resolved;
		SynthInstrumentPtr instrument;
	};

	SsaiBank *_bank;
	uint32 _outputRate;
	Common::Mutex _lock;                // Guards the bank and the instruments that were read ahead.
	Common::Array<Prepared> _prepared;
	Common::Array<Entry> _entries;   // Entry 0 is none.
	Common::Array<WaveEntry> _waves;

	Common::SharedPtr<SynthWave> waveFor(const SynthSample *sample);
	SynthInstrumentPtr loadFromBank(int32 resolved);
};

} // End of namespace QuickTimeModern

#endif
