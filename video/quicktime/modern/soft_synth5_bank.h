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

#ifndef VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_BANK_H
#define VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_BANK_H

#include "common/ptr.h"

#include "video/quicktime/modern/dls_collection.h"
#include "video/quicktime/modern/music_synth.h"

namespace QuickTimeModern {

/**
 * The instrument bank of QuickTime 5.0.x as the software device holds it: the collection that is
 * read from the file of the instruments.
 */
class DLSSynthBank : public SynthBank {
public:
	/**
	 * @return the bank, 0 when the file is not one; the stream is taken only when the bank is returned
	 */
	static DLSSynthBank *open(Common::SeekableReadStream *stream);

	~DLSSynthBank() override;

	BankKind kind() const override { return kBankDls; }
	uint instrumentCount() const override { return _collection.instrumentCount(); }
	uint32 instrumentNumber(uint index) const override;
	Common::String instrumentName(uint index) const override;
	int findInstrument(uint32 instrumentNumber) const override;

	// The instruments are read by the collection, not as streams: this gives none
	Common::SeekableReadStream *loadInstrument(uint index) override { return nullptr; }

	DLSCollection &collection() { return _collection; }

private:
	explicit DLSSynthBank(Common::SeekableReadStream *stream);

	Common::ScopedPtr<Common::SeekableReadStream> _stream;
	DLSCollection _collection;
};

/**
 * Open a bank file for the software device: the function that the backend of
 * the kind gives.
 */
SynthBank *openDLSSynthBank(Common::SeekableReadStream *stream);

/**
 * Make the synthesizer of QuickTime 5.0.x as it works when it is started offline, for a bank that
 * openDLSSynthBank gave: 44100 Hz, with the reverb in the device, and the calls take effect at
 * the start of the next block. This is what the tests compare with the output of the original.
 *
 * @return the renderer, 0 when the bank is not one of that kind
 */
SynthRenderer *createSoftSynth5Renderer(SynthBank *bank, QuickTime::Version version, const QuickTime::ResourcePack *resources);

/**
 * Make the synthesizer of QuickTime 5.0.x as it plays in real time: the device goes through the
 * graph of audio units (send mixer, reverb, main mixer, limiter) at 22050 Hz.
 */
SynthRenderer *createSoftSynth5LiveRenderer(SynthBank *bank, QuickTime::Version version, const QuickTime::ResourcePack *resources);

} // End of namespace QuickTimeModern

#endif
