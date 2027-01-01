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

#include "video/quicktime/modern/synth_instrument.h"

#include "video/quicktime/modern/synth_data.h"

namespace QuickTimeModern {

SynthInstrumentCache::SynthInstrumentCache(SsaiBank *bank, uint32 outputRate) : _bank(bank), _outputRate(outputRate) {
	_entries.push_back(Entry());
	_entries[0].resolved = 0;
}

const SynthInstrument *SynthInstrumentCache::instrument(int32 entry) const {
	if (entry <= 0 || (uint)entry >= _entries.size())
		return nullptr;

	return _entries[entry].instrument.get();
}

int32 SynthInstrumentCache::resolvedNumber(int32 entry) const {
	if (entry <= 0 || (uint)entry >= _entries.size())
		return 0;

	return _entries[entry].resolved;
}

const SynthWave *SynthInstrumentCache::wave(int32 entry, uint region) const {
	if (entry <= 0 || (uint)entry >= _entries.size() || region >= _entries[entry].waves.size())
		return nullptr;

	return _entries[entry].waves[region].get();
}

// The tone that a number is looked up with: the number, and the General MIDI number when it is one.
static SynthTone lookupTone(int32 number) {
	SynthTone tone;
	tone.instrumentNumber = (uint32)number;
	if ((number >= 1 && number <= 0x3FFF) || (number >= 0x4000 && number <= 0x4080))
		tone.gmNumber = (uint32)number;

	return tone;
}

int32 SynthInstrumentCache::resolve(int32 number, int32 &resolved) const {
	resolved = number;
	if (!_bank)
		return kSynthIllegalInstrument;

	// A number of the library has been resolved already
	if (number >= kLibraryBase)
		return 0;

	resolved = kLibraryBase + (int32)_bank->findBest(lookupTone(number));
	return 0;
}

Common::SharedPtr<SynthWave> SynthInstrumentCache::waveFor(const SynthSample *sample) {
	for (uint i = 0; i < _waves.size(); i++) {
		if (_waves[i].sample == sample)
			return _waves[i].wave;
	}

	Common::SharedPtr<SynthWave> wave(new SynthWave());
	if (!wave->build(*sample, _outputRate))
		wave.reset();

	WaveEntry entry;
	entry.sample = sample;
	entry.wave = wave;
	_waves.push_back(entry);
	return wave;
}

// The instrument that a library number is, from what was read ahead or else from the bank
SynthInstrumentPtr SynthInstrumentCache::loadFromBank(int32 resolved) {
	Common::StackLock lock(_lock);

	for (uint i = 0; i < _prepared.size(); i++) {
		if (_prepared[i].resolved == resolved)
			return _prepared[i].instrument;
	}

	SynthTone tone;
	tone.instrumentNumber = (uint32)resolved;
	return _bank->loadTone(tone);
}

void SynthInstrumentCache::prepare(int32 number) {
	int32 resolved;
	if (resolve(number, resolved) || resolved < kLibraryBase)
		return;

	Common::StackLock lock(_lock);

	for (uint i = 0; i < _prepared.size(); i++) {
		if (_prepared[i].resolved == resolved)
			return;
	}

	SynthTone tone;
	tone.instrumentNumber = (uint32)resolved;

	Prepared entry;
	entry.resolved = resolved;
	entry.instrument = _bank->loadTone(tone);
	if (entry.instrument)
		_prepared.push_back(entry);
}

int32 SynthInstrumentCache::acquire(int32 resolved, int32 &error) {
	error = 0;

	for (uint i = 1; i < _entries.size(); i++) {
		if (_entries[i].resolved == resolved)
			return i;
	}

	error = kSynthIllegalInstrument;
	if (!_bank || resolved < kLibraryBase)
		return 0;

	SynthInstrumentPtr instrument = loadFromBank(resolved);
	if (!instrument)
		return 0;

	Entry entry;
	entry.resolved = resolved;
	entry.instrument = instrument;

	for (uint i = 0; i < instrument->regions.size(); i++) {
		Common::SharedPtr<SynthWave> wave = waveFor(instrument->regions[i].sample.get());
		if (!wave)
			return 0;

		entry.waves.push_back(wave);
	}

	error = 0;
	_entries.push_back(entry);
	return _entries.size() - 1;
}

} // End of namespace QuickTimeModern
