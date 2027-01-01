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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_DATA_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_DATA_H

#include "common/array.h"
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/** The errors of the music architecture that the synthesizer answers. */
enum SynthError {
	kSynthIllegalVoiceAllocation = (int32)0x8000F7E6,
	kSynthIllegalPart = (int32)0x8000F7E5,
	kSynthIllegalKnob = (int32)0x8000F7E3,
	kSynthIllegalKnobValue = (int32)0x8000F7E2,
	kSynthIllegalInstrument = (int32)0x8000F7E1,
	kSynthIllegalController = (int32)0x8000F7E0
};

enum {
	kSynthPartCount = 48,
	kSynthKnobCount = 64,          // the instrument knobs of a part, 0x02000000 and up
	kSynthGlobalKnobCount = 48,    // settings, 0x01000000 and up
	kSynthStatisticKnobCount = 48, // statistics and overrides, 0x0F000000 and up
	kSynthControllerCount = 16,    // slot 0 is not used
	kSynthKnobUnset = 0x7FFFFFFF
};

/**
 * The tuning tables of the synthesizer: ratios of whole tones, semitones and
 * fine steps, and a period of a sine wave, all 16.16 or scaled as named.
 */
struct SynthTables {
	enum {
		kWholeToneRatio8192 = 18,
		kWholeToneRatio65536 = 19,
		kSemitoneRatio1024 = 168,
		kFineTuneRatio = 128,
		kSine = 256
	};

	int32 wholeToneRatio8192[kWholeToneRatio8192];    // 2^(n/6) * 8192
	int32 wholeToneRatio65536[kWholeToneRatio65536];  // 2^(n/6) * 65536
	int32 semitoneRatio1024[kSemitoneRatio1024];      // 2^(n/12) * 1024
	int32 fineTuneRatio[kFineTuneRatio];
	int32 sine[kSine];                                // one period

	/** Read the 589 big endian numbers of the table. */
	bool load(Common::SeekableReadStream &stream);

	/**
	 * 2^(n/6) as 16.16 for n from -18 to 18: the two tables of whole tones follow each other, so
	 * that the negative numbers are the end of the first one.
	 */
	int32 wholeToneRatio(int32 n) const {
		n = CLIP<int32>(n, -kWholeToneRatio8192, kWholeToneRatio65536 - 1);
		return n < 0 ? wholeToneRatio8192[kWholeToneRatio8192 + n] : wholeToneRatio65536[n];
	}
};

/** What the table of knobs says of one knob. */
struct SynthKnobRecord {
	int32 lowValue;
	int32 highValue;
	int32 defaultValue;
	int32 flags;
	int32 knobID;
};

/** The knobs of a group: a count, then five big endian numbers for each. */
class SynthKnobTable {
public:
	bool load(Common::SeekableReadStream &stream);

	uint size() const { return _rows.size(); }
	const SynthKnobRecord &row(uint index) const { return _rows[index]; }

private:
	Common::Array<SynthKnobRecord> _rows;
};

/**
 * The tables of the original that the synthesizer works from, with what is
 * derived from them: the default of every knob and the controller slots.
 */
class SynthData {
public:
	enum LookupFlag {
		kGlobalKnobs = 1,       // look in the settings and statistics
		kInstrumentKnobs = 2,   // look in the knobs of a part
		kReplaceBadValue = 8    // a value out of range becomes the default
	};

	SynthData();

	/**
	 * @param tuning        The 'htab' resource.
	 * @param globalKnobs   The knob table of the settings and statistics.
	 * @param partKnobs     The knob table of the instrument knobs.
	 * @return false when a table is damaged
	 */
	bool load(Common::SeekableReadStream &tuning, Common::SeekableReadStream &globalKnobs, Common::SeekableReadStream &partKnobs);

	bool isValid() const { return _valid; }

	const SynthTables &tables() const { return _tables; }

	int32 globalKnobDefault(uint index) const { return _globalKnobDefaults[index]; }
	int32 statisticKnobDefault(uint index) const { return _statisticKnobDefaults[index]; }
	int32 instrumentKnobDefault(uint index) const { return _instrumentKnobDefaults[index]; }
	int32 controllerDefault(uint slot) const { return _controllerDefaults[slot]; }

	/**
	 * The MIDI number of the controller of a slot, 0 for a slot that has none.
	 */
	uint32 controllerNumber(uint slot) const { return _controllerNumbers[slot]; }

	/**
	 * Find a knob and check a value for it.
	 *
	 * @param knobNumber  A knob ID, or the number of a row of the table.
	 * @param slot        Receives the knob ID, 0 for a row that is no knob.
	 * @param value       The value to check, 0 not to check one; it is replaced by the default
	 *                    when kReplaceBadValue is set and it is out of range.
	 * @param record      Receives the row of the table, may be 0.
	 * @param flags       A combination of LookupFlag.
	 * @return 0 or a SynthError
	 */
	int32 lookupKnob(int32 knobNumber, int32 &slot, int32 *value, SynthKnobRecord *record, int flags) const;

private:
	bool _valid;
	SynthTables _tables;
	SynthKnobTable _globalKnobTable;
	SynthKnobTable _instrumentKnobTable;
	int32 _globalKnobDefaults[kSynthGlobalKnobCount];
	int32 _statisticKnobDefaults[kSynthStatisticKnobCount];
	int32 _instrumentKnobDefaults[kSynthKnobCount];
	int32 _controllerDefaults[kSynthControllerCount];
	uint32 _controllerNumbers[kSynthControllerCount];
	int32 _globalKnobRows[kSynthGlobalKnobCount];
	int32 _statisticKnobRows[kSynthStatisticKnobCount];
	int32 _instrumentKnobRows[kSynthKnobCount];
};

} // End of namespace QuickTimeModern

#endif
