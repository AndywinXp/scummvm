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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_COLLECTION_H
#define VIDEO_QUICKTIME_MODERN_DLS_COLLECTION_H

#include "common/array.h"
#include "common/mutex.h"
#include "common/stream.h"

#include "video/quicktime/modern/dls_instrument.h"
#include "video/quicktime/modern/dls_riff.h"
#include "video/quicktime/modern/dls_wave.h"

namespace QuickTimeModern {

/**
 * An instrument bank in the Downloadable Sounds format: the instruments with
 * their regions and articulations, read when the bank is opened, and the wave
 * pool, whose waves are read from the file the first time they are asked for.
 *
 * Everything but the waves is read only once the bank is open. wave() can be
 * called from any thread; the first call for a wave reads it (use prepare() at a
 * program change so that a thread that renders sound never waits for the file).
 */
class DLSCollection {
public:
	/**
	 * The number of parts that have a program (the channels of the music
	 * device).
	 */
	static const uint32 kPartCount = 16;

	/** The number of programs of a bank. */
	static const uint32 kProgramsPerBank = 128;

	DLSCollection();
	~DLSCollection();

	/**
	 * Open the instrument file of QuickTime 5 (QuickTimeMusicalInstruments.qtx,
	 * or a bank file that starts at its first byte).
	 *
	 * @param file     The file; the collection reads from it as long as it lives.
	 * @param dispose  Whether the collection deletes the file.
	 * @return false when the file has no bank
	 */
	bool open(Common::SeekableReadStream *file, DisposeAfterUse::Flag dispose);

	/**
	 * Read a bank from a stream that starts with its RIFF chunk.
	 *
	 * @return false when it is not a bank, or has no instruments, no wave table
	 *         or no wave pool
	 */
	bool load(Common::SeekableReadStream *stream, DisposeAfterUse::Flag dispose);

	/** Whether a bank was read. */
	bool isValid() const { return _isValid; }

	/** The INFO list of the bank (its name is the text INAM). */
	const DLSInfo &info() const { return _info; }

	/** The version of the format, from the 'vers' chunk. */
	uint32 versionHigh() const { return _versionHigh; }
	uint32 versionLow() const { return _versionLow; }

	/** The number of instruments the bank declares (the 'colh' chunk). */
	uint32 declaredInstrumentCount() const { return _declaredInstruments; }

	uint32 instrumentCount() const { return _instruments.size(); }
	const DLSInstrument &instrument(uint32 index) const { return *_instruments[index]; }

	/**
	 * The first instrument, in the order of the file, that has a program and a
	 * bank. The bank of the drums is 1 (see DLSInstrument).
	 */
	const DLSInstrument *findInstrument(uint32 programNumber, uint32 bankNumber) const;

	/**
	 * The instrument that a program of a bank is in the tables of the bank: the
	 * last instrument of the file that has them.
	 */
	const DLSInstrument *bankInstrument(uint32 bankNumber, uint32 programNumber) const;

	/**
	 * Give a part its program and its bank. The waves of the instrument are read
	 * (see prepare()).
	 *
	 * @param part  A number below kPartCount; others are ignored.
	 */
	void setPartProgram(uint32 part, int program, int bank);

	/**
	 * The instrument of a part, 0 when the part has none or the bank has no
	 * such program.
	 */
	const DLSInstrument *partInstrument(uint32 part) const;

	/** The number of waves in the wave pool. */
	uint32 waveCount() const { return _waveOffsets.size(); }

	/**
	 * Where a wave is in the wave pool: the offset of its list from the first
	 * chunk of the pool, as the wave table has it.
	 */
	uint32 waveOffset(uint32 tableIndex) const { return _waveOffsets[tableIndex]; }

	/**
	 * A wave of the pool, read from the file if it was not yet.
	 *
	 * @param tableIndex  The index in the wave table, as the wave link of a region has it.
	 * @return the wave, 0 when the index is not in the table or the wave cannot be read
	 */
	const DLSWave *wave(uint32 tableIndex);

	/** Whether a wave was read. */
	bool isWaveLoaded(uint32 tableIndex) const;

	/** The wave of a region. */
	const DLSWave *regionWave(const DLSRegion &region) { return wave(region.waveLink.tableIndex); }

	/** Read the waves of all the regions of an instrument. */
	void prepare(const DLSInstrument &instrument);

	/** Whether the waves of all the regions of an instrument were read. */
	bool areWavesLoaded(const DLSInstrument &instrument) const;

private:
	struct Bank {
		uint32 number;
		const DLSInstrument *programs[kProgramsPerBank];
	};

	void clear();
	bool readRoot(Common::SeekableReadStream *stream);
	void readInstruments(Common::SeekableReadStream *stream, const DLSChunk &list);
	void readTable(Common::SeekableReadStream *stream);
	void addToBank(const DLSInstrument *instrument);
	const Bank *findBank(uint32 number) const;

	Common::SeekableReadStream *_stream;
	bool _ownsStream;
	bool _isValid;
	DLSInfo _info;
	uint32 _versionHigh;
	uint32 _versionLow;
	uint32 _declaredInstruments;
	Common::Array<DLSInstrument *> _instruments;
	Common::Array<Bank> _banks;

	// The wave pool: where each wave is in the list, and the waves that were read.
	uint32 _wavePoolStart;
	uint32 _wavePoolSize;
	Common::Array<uint32> _waveOffsets;
	Common::Array<DLSWave *> _waves;
	mutable Common::Mutex _waveMutex;

	int _partPrograms[kPartCount];
	int _partBanks[kPartCount];
};

} // End of namespace QuickTimeModern

#endif
