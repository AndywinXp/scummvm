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

#include "video/quicktime/modern/soft_synth5.h"
#include "video/quicktime/modern/soft_synth5_bank.h"
#include "video/quicktime/modern/soft_synth5_live.h"
#include "video/quicktime/modern/soft_synth5_renderer.h"
#include "video/quicktime/modern/soft_synth5_reverb.h"

namespace QuickTimeModern {

namespace {

const uint32 kNameTag = MKTAG('I', 'N', 'A', 'M');
const uint kSampleRate = 44100;
const double kLiveSampleRate = 22050.0;

} // End of anonymous namespace

DLSSynthBank::DLSSynthBank(Common::SeekableReadStream *stream) : _stream(stream) {
}

DLSSynthBank::~DLSSynthBank() {
}

DLSSynthBank *DLSSynthBank::open(Common::SeekableReadStream *stream) {
	Common::ScopedPtr<DLSSynthBank> bank(new DLSSynthBank(nullptr));

	if (!bank->_collection.open(stream, DisposeAfterUse::NO))
		return nullptr;

	// The collection reads from the stream as long as the bank lives
	bank->_stream.reset(stream);
	return bank.release();
}

// The number that a tune gives for the instrument
uint32 DLSSynthBank::instrumentNumber(uint index) const {
	if (index >= _collection.instrumentCount())
		return 0;

	return (uint32)SoftSynth5Part::instrumentNumberOfPatch((int32)_collection.instrument(index).patchNumber);
}

Common::String DLSSynthBank::instrumentName(uint index) const {
	if (index >= _collection.instrumentCount())
		return Common::String();

	const Common::String *name = _collection.instrument(index).info.find(kNameTag);

	return name ? *name : Common::String();
}

int DLSSynthBank::findInstrument(uint32 number) const {
	int32 patch = SoftSynth5Part::patchOfInstrumentNumber((int32)number);

	if (patch < 0)
		return -1;

	const DLSInstrument *found = _collection.findInstrument((uint32)patch & 0x7F, (uint32)patch >> 7);

	for (uint i = 0; found && i < _collection.instrumentCount(); i++) {
		if (&_collection.instrument(i) == found)
			return (int)i;
	}

	return -1;
}

SynthBank *openDLSSynthBank(Common::SeekableReadStream *stream) {
	return DLSSynthBank::open(stream);
}

SynthRenderer *createSoftSynth5Renderer(SynthBank *bank, QuickTime::Version version, const QuickTime::ResourcePack *resources) {
	if (!bank || bank->kind() != kBankDls)
		return nullptr;

	return new SoftSynth5Renderer(&static_cast<DLSSynthBank *>(bank)->collection(), makeMatrixReverbEffect, kSampleRate);
}

SynthRenderer *createSoftSynth5LiveRenderer(SynthBank *bank, QuickTime::Version version, const QuickTime::ResourcePack *resources) {
	if (!bank || bank->kind() != kBankDls)
		return nullptr;

	return new SoftSynth5LiveRenderer(&static_cast<DLSSynthBank *>(bank)->collection(), kLiveSampleRate);
}

} // End of namespace QuickTimeModern
