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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_RENDERER_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_RENDERER_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/bank_ssai.h"
#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/synth_data.h"
#include "video/quicktime/modern/synth_engine.h"

namespace QuickTime {
class ResourcePack;
}

namespace QuickTimeModern {

/**
 * The bank of QuickTime 3.0 and 4.1.2 as the software device holds it: the reader of the file,
 * which the synthesizer asks for the instruments.
 */
class SsaiSynthBank : public SynthBank {
public:
	/**
	 * @return the bank, 0 when the file is not one; the stream is taken only when the bank is
	 *             returned
	 */
	static SsaiSynthBank *open(Common::SeekableReadStream *stream);

	~SsaiSynthBank() override;

	BankKind kind() const override { return kBankSsai; }
	uint instrumentCount() const override { return _bank->descriptorCount(); }
	uint32 instrumentNumber(uint index) const override;
	Common::String instrumentName(uint index) const override;
	int findInstrument(uint32 instrumentNumber) const override;

	// The instruments are read by the reader, not as streams: this gives none
	Common::SeekableReadStream *loadInstrument(uint index) override { return nullptr; }

	SsaiBank *reader() { return _bank.get(); }

private:
	SsaiSynthBank(Common::SeekableReadStream *stream, SsaiBank *bank);

	Common::ScopedPtr<Common::SeekableReadStream> _stream;
	Common::ScopedPtr<SsaiBank> _bank;
};

/**
 * The wavetable synthesizer of QuickTime 3.0 and 4.1.2 as a renderer for a software device: the
 * commands that the device sends for the note channels of the tune players become calls on the
 * parts of the engine, one part for each open channel.
 */
class SoftwareSynthRenderer : public SynthRenderer {
public:
	/**
	 * @param data    The tables of the synthesizer, which the renderer takes.
	 * @param bank    The instruments; it must outlive the renderer.
	 * @param rate    The rate of the samples, 44100 or 22050.
	 */
	SoftwareSynthRenderer(SynthData *data, SsaiBank *bank, uint rate, QuickTime::Version version);

	uint rate() const override { return _engine.rate(); }
	uint sliceFrames() const override { return SynthEngine::kSliceFrames; }
	uint channelLimit() const override { return kSynthPartCount; }
	void command(const SynthCommand &command) override;
	void prepare(const SynthCommand &command) override;
	void render(int16 *out, uint frames) override;

	SynthEngine &engine() { return _engine; }

private:
	Common::ScopedPtr<SynthData> _data;
	SsaiBank *_bank;
	SynthEngine _engine;
	Common::Array<bool> _inUse;         // For each part.
	Common::Array<int32> _partOfChannel; // The part of each channel, 0 for a channel that is not open.

	// What a channel asks for, which the part gets in the sum
	struct ChannelLevels {
		int32 requestedVolume;   // The volume controller that was set.
		int32 volume;            // 16.16
		int32 balance;
	};

	Common::Array<ChannelLevels> _levels;   // For each part.

	void sendLevels(int32 part, bool sendBalance);

	int32 libraryNumberFor(const TuneNoteRequest &request) const;
};

/**
 * Make the synthesizer for a bank of QuickTime 3.0 or 4.1.2 instruments.
 *
 * @param bank  A bank that SsaiSynthBank::open gave.
 * @param pack  The resource pack with the tables of the original synthesizer.
 * @return the renderer, 0 when the pack does not have the tables
 */
SynthRenderer *createSoftwareSynthRenderer(SynthBank *bank, QuickTime::Version version, const QuickTime::ResourcePack *pack);

// Open a bank file for the software device: the function that a backend of the kind gives
SynthBank *openSsaiSynthBank(Common::SeekableReadStream *stream);

} // End of namespace QuickTimeModern

#endif
