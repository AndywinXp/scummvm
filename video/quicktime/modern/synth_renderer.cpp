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

#include "video/quicktime/modern/synth_renderer.h"

#include "video/quicktime/resources.h"

namespace QuickTimeModern {

namespace {

// The resources of the original synthesizer that the pack holds, under the type that the original
// gave them.
const uint16 kTuningID = 19033;
const uint16 kGlobalKnobsID = 19038;
const uint16 kPartKnobsID = 19039;

Common::SeekableReadStream *openTable(const QuickTime::ResourcePack &pack, QuickTime::Version version, const char *type, uint16 id) {
	if (pack.has(version, type, QuickTime::ResourcePack::kData, id))
		return pack.loadData(version, type, id);

	// The two releases have the same tables
	return pack.loadData(QuickTime::kVersion3_0, type, id);
}

} // End of anonymous namespace

SoftwareSynthRenderer::SoftwareSynthRenderer(SynthData *data, SsaiBank *bank, uint rate, QuickTime::Version version)
		: _data(data), _bank(bank), _engine(*data, bank, rate, version) {
	_inUse.resize(kSynthPartCount);
	_partOfChannel.resize(kSynthPartCount);
	_levels.resize(kSynthPartCount);
	for (uint i = 0; i < _inUse.size(); i++) {
		_inUse[i] = false;
		_partOfChannel[i] = 0;
		_levels[i].requestedVolume = 0x7FFF;
		_levels[i].volume = 0x10000;
		_levels[i].balance = 0;
	}
}

void SoftwareSynthRenderer::render(int16 *out, uint frames) {
	if (frames == SynthEngine::kSliceFrames) {
		_engine.renderSlice(out);
		return;
	}

	int16 slice[SynthEngine::kSliceFrames * 2];
	_engine.renderSlice(slice);
	memcpy(out, slice, MIN<uint>(frames, SynthEngine::kSliceFrames) * 2 * sizeof(int16));
}

// The instrument that a request asks for, as a number of the library of the bank: the descriptor
// that fits the request best, as the note allocator chooses it.
int32 SoftwareSynthRenderer::libraryNumberFor(const TuneNoteRequest &request) const {
	if (!_bank)
		return -1;

	SynthTone tone;
	tone.synthesizerType = request.synthesizerType;
	tone.instrumentNumber = request.instrumentNumber;
	tone.gmNumber = request.gmNumber;
	return SynthInstrumentCache::kLibraryBase + (int32)_bank->findBest(tone);
}

// The instrument of a command that is going to be given is read from the bank now, on the thread
// that makes the commands
void SoftwareSynthRenderer::prepare(const SynthCommand &command) {
	if (command.op == SynthCommand::kOpenChannel) {
		int32 library = libraryNumberFor(command.request);
		if (library >= 0)
			_engine.prepareInstrument(library);
	} else if (command.op == SynthCommand::kSetInstrument) {
		_engine.prepareInstrument(command.a);
	}
}

void SoftwareSynthRenderer::command(const SynthCommand &command) {
	const uint channel = command.channel;

	if (command.op == SynthCommand::kOpenChannel) {
		if (channel == 0 || channel > kSynthPartCount || _partOfChannel[channel - 1] != 0)
			return;

		// A channel gets the first part that is free
		int32 part = 0;
		for (uint i = 0; i < _inUse.size() && !part; i++) {
			if (!_inUse[i])
				part = i + 1;
		}

		int32 polyphony = command.request.polyphony > 0 ? command.request.polyphony : 8;
		if (!part || _engine.setPart(part, 0, polyphony) != 0)
			return;

		_inUse[part - 1] = true;
		_partOfChannel[channel - 1] = part;

		int32 library = libraryNumberFor(command.request);
		if (library >= 0)
			_engine.setPartInstrumentNumber(part, (uint32)library);

		_levels[part - 1].requestedVolume = 0x7FFF;
		_levels[part - 1].volume = 0x10000;
		_levels[part - 1].balance = 0;
		sendLevels(part, false);
		return;
	}

	if (channel == 0 || channel > kSynthPartCount || _partOfChannel[channel - 1] == 0)
		return;

	const int32 part = _partOfChannel[channel - 1];

	switch (command.op) {
	case SynthCommand::kCloseChannel:
		// The notes of the channel stop, then the part is given back
		_engine.resetPart(part);
		_engine.setPart(part, 0, 0);
		_inUse[part - 1] = false;
		_partOfChannel[channel - 1] = 0;
		break;
	case SynthCommand::kPlayNote:
		_engine.playNote(part, command.a, command.b);
		break;
	case SynthCommand::kSetController:
		if (command.a == 7) {
			_levels[part - 1].requestedVolume = command.b;
			sendLevels(part, false);
		} else {
			_engine.setPartController(part, command.a, command.b);
		}

		break;
	case SynthCommand::kSetInstrument:
		_engine.setPartInstrumentNumber(part, (uint32)command.a);
		break;
	case SynthCommand::kResetChannel:
		_engine.resetPart(part);
		sendLevels(part, true);
		break;
	case SynthCommand::kSetVolume:
		_levels[part - 1].volume = command.a;
		sendLevels(part, false);
		break;
	case SynthCommand::kSetBalance:
		_levels[part - 1].balance = command.a;
		sendLevels(part, true);
		break;
	case SynthCommand::kSetKnob:
		// A knob that the part does not have is tried as a knob of the synthesizer
		if (_engine.setPartKnob(part, command.a, command.b) != 0 && (command.a & 0xFF000000) != 0)
			_engine.setKnob(command.a, command.b);

		break;
	case SynthCommand::kOpenChannel:
		break;
	}
}

// The volume controller of the part is the one that was asked for scaled by the volume of the
// channel (rounded down on a half); the pan is the middle one moved by the balance.
void SoftwareSynthRenderer::sendLevels(int32 part, bool sendBalance) {
	const ChannelLevels &levels = _levels[part - 1];

	_engine.setPartController(part, 7, (int32)(((int64)levels.requestedVolume * levels.volume + 0x7FFF) >> 16));
	if (sendBalance)
		_engine.setPartController(part, 10, 0x180 + levels.balance);
}

SynthRenderer *createSoftwareSynthRenderer(SynthBank *bank, QuickTime::Version version, const QuickTime::ResourcePack *pack) {
	if (!pack)
		return nullptr;

	Common::ScopedPtr<Common::SeekableReadStream> tuning(openTable(*pack, version, "htab", kTuningID));
	Common::ScopedPtr<Common::SeekableReadStream> globalKnobs(openTable(*pack, version, "SSkn", kGlobalKnobsID));
	Common::ScopedPtr<Common::SeekableReadStream> partKnobs(openTable(*pack, version, "SSkn", kPartKnobsID));
	if (!tuning || !globalKnobs || !partKnobs)
		return nullptr;

	Common::ScopedPtr<SynthData> data(new SynthData());
	if (!data->load(*tuning, *globalKnobs, *partKnobs))
		return nullptr;

	if (!bank || bank->kind() != kBankSsai)
		return nullptr;

	return new SoftwareSynthRenderer(data.release(), static_cast<SsaiSynthBank *>(bank)->reader(), 44100, version);
}

SsaiSynthBank::SsaiSynthBank(Common::SeekableReadStream *stream, SsaiBank *bank) : _stream(stream), _bank(bank) {
}

SsaiSynthBank::~SsaiSynthBank() {
	// The reader goes before the file that it reads
	_bank.reset();
}

SsaiSynthBank *SsaiSynthBank::open(Common::SeekableReadStream *stream) {
	SsaiBank *bank = SsaiBank::open(stream, DisposeAfterUse::NO);
	if (!bank)
		return nullptr;

	return new SsaiSynthBank(stream, bank);
}

uint32 SsaiSynthBank::instrumentNumber(uint index) const {
	return index < _bank->descriptorCount() ? (uint32)_bank->descriptor(index).number : 0;
}

Common::String SsaiSynthBank::instrumentName(uint index) const {
	return index < _bank->descriptorCount() ? _bank->descriptor(index).name : Common::String();
}

int SsaiSynthBank::findInstrument(uint32 number) const {
	SynthTone tone;
	tone.instrumentNumber = number;
	if ((number >= 1 && number <= 0x3FFF) || (number >= 0x4000 && number <= 0x4080))
		tone.gmNumber = number;

	return (int)_bank->findBest(tone);
}

SynthBank *openSsaiSynthBank(Common::SeekableReadStream *stream) {
	return SsaiSynthBank::open(stream);
}

} // End of namespace QuickTimeModern
