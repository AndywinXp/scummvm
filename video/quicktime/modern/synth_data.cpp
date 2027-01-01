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

#include "video/quicktime/modern/synth_data.h"

#include "common/util.h"

namespace QuickTimeModern {

bool SynthTables::load(Common::SeekableReadStream &stream) {
	int32 *const groups[] = {wholeToneRatio8192, wholeToneRatio65536, semitoneRatio1024, fineTuneRatio, sine};
	const uint counts[] = {kWholeToneRatio8192, kWholeToneRatio65536, kSemitoneRatio1024, kFineTuneRatio, kSine};

	for (uint group = 0; group < ARRAYSIZE(groups); group++) {
		for (uint i = 0; i < counts[group]; i++) {
			if (stream.eos())
				return false;

			groups[group][i] = stream.readSint32BE();
		}
	}

	return !stream.err() && !stream.eos();
}

bool SynthKnobTable::load(Common::SeekableReadStream &stream) {
	_rows.clear();

	uint count = stream.readUint16BE();
	for (uint i = 0; i < count; i++) {
		SynthKnobRecord record;
		record.lowValue = stream.readSint32BE();
		record.highValue = stream.readSint32BE();
		record.defaultValue = stream.readSint32BE();
		record.flags = stream.readSint32BE();
		record.knobID = stream.readSint32BE();
		if (stream.err() || stream.eos())
			return false;

		_rows.push_back(record);
	}

	return true;
}

SynthData::SynthData() : _valid(false) {
	memset(&_tables, 0, sizeof(_tables));
	memset(_globalKnobDefaults, 0, sizeof(_globalKnobDefaults));
	memset(_statisticKnobDefaults, 0, sizeof(_statisticKnobDefaults));
	memset(_instrumentKnobDefaults, 0, sizeof(_instrumentKnobDefaults));
	memset(_controllerDefaults, 0, sizeof(_controllerDefaults));
	memset(_controllerNumbers, 0, sizeof(_controllerNumbers));
	memset(_globalKnobRows, 0, sizeof(_globalKnobRows));
	memset(_statisticKnobRows, 0, sizeof(_statisticKnobRows));
	memset(_instrumentKnobRows, 0, sizeof(_instrumentKnobRows));
}

bool SynthData::load(Common::SeekableReadStream &tuning, Common::SeekableReadStream &globalKnobs, Common::SeekableReadStream &partKnobs) {
	_valid = false;

	if (!_tables.load(tuning) || !_globalKnobTable.load(globalKnobs) || !_instrumentKnobTable.load(partKnobs))
		return false;

	// The statistics 0x0F000000 and up and the settings 0x01000000 and up share the table
	for (uint row = 0; row < _globalKnobTable.size(); row++) {
		const SynthKnobRecord &record = _globalKnobTable.row(row);
		if (record.knobID <= 0)
			continue;

		uint32 group = (uint32)record.knobID & 0xFF000000;
		uint index = (uint32)record.knobID & 0xFFFFFF;
		if (group == 0x0F000000) {
			if (record.knobID >= 0x0F000028)
				return false;

			_statisticKnobDefaults[index] = record.defaultValue;
			_statisticKnobRows[index] = row + 1;
		} else {
			if (group != 0x01000000 || record.knobID >= 0x01000021)
				return false;

			_globalKnobDefaults[index] = record.defaultValue;
			_globalKnobRows[index] = row + 1;
		}
	}

	// The controllers of the Music Architecture that a part has, with the MIDI number of each
	static const struct {
		uint slot;
		uint32 number;
		int32 value;
	} controllers[] = {
		{12, 1, 0}, {3, 5, 0}, {1, 7, 0x7FFF}, {11, 10, 0}, {2, 11, 0x7FFF}, {5, 32, 0}, {6, 40, 0},
		{7, 41, 0}, {8, 42, 0x7FFF}, {9, 43, 0x7FFF}, {10, 64, 0}, {4, 65, 0}, {13, 91, 0}, {14, 19, 0}
	};

	for (uint i = 0; i < ARRAYSIZE(controllers); i++) {
		_controllerDefaults[controllers[i].slot] = controllers[i].value;
		_controllerNumbers[controllers[i].slot] = controllers[i].number;
	}

	for (uint i = 0; i < kSynthKnobCount; i++)
		_instrumentKnobDefaults[i] = kSynthKnobUnset;

	for (uint row = 0; row < _instrumentKnobTable.size(); row++) {
		const SynthKnobRecord &record = _instrumentKnobTable.row(row);
		if (record.knobID <= 0)
			continue;

		if (((uint32)record.knobID & 0xFF000000) != 0x02000000 || record.knobID >= 0x02000040)
			return false;

		uint index = (uint32)record.knobID & 0xFFFFFF;
		_instrumentKnobDefaults[index] = record.defaultValue;
		_instrumentKnobRows[index] = row + 1;
	}

	_valid = true;
	return true;
}

int32 SynthData::lookupKnob(int32 knobNumber, int32 &slot, int32 *value, SynthKnobRecord *record, int flags) const {
	const SynthKnobTable *table;
	const int32 *rows;
	int32 prefix;
	int32 upper;

	slot = 0;

	if (flags & kGlobalKnobs) {
		table = &_globalKnobTable;
		rows = _globalKnobRows;
		prefix = 0x01000000;
		upper = 0x01000021;

		if (((uint32)knobNumber & 0xFF000000) == 0x0F000000) {
			rows = _statisticKnobRows;
			prefix = 0x0F000000;
			upper = 0x0F000028;
		}
	} else if (flags & kInstrumentKnobs) {
		table = &_instrumentKnobTable;
		rows = _instrumentKnobRows;
		prefix = 0x02000000;
		upper = 0x02000040;
	} else {
		return -50;
	}

	// Knob 0 is no knob: nothing to find, nothing to check
	if (knobNumber == 0)
		return 0;

	int32 row;
	if (((uint32)knobNumber & 0xFF000000) == (uint32)prefix) {
		if (upper <= knobNumber)
			return kSynthIllegalKnob;

		row = rows[(uint32)knobNumber & 0xFFFFFF];
		if (row == 0)
			return kSynthIllegalKnob;
	} else {
		// A number below the size of the table is the number of a row
		if (knobNumber < 0 || (int32)table->size() < knobNumber)
			return kSynthIllegalKnob;

		row = knobNumber;
	}

	const SynthKnobRecord &found = table->row(row - 1);
	if (value && (found.lowValue > *value || found.highValue < *value)) {
		if (flags & kReplaceBadValue)
			*value = found.defaultValue;
		else
			return kSynthIllegalKnobValue;
	}

	if (record)
		*record = found;

	slot = found.knobID < 0 ? 0 : found.knobID;

	return 0;
}

} // End of namespace QuickTimeModern
