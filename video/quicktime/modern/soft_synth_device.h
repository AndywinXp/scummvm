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

#ifndef VIDEO_QUICKTIME_MODERN_SOFT_SYNTH_DEVICE_H
#define VIDEO_QUICKTIME_MODERN_SOFT_SYNTH_DEVICE_H

#include "audio/mixer.h"
#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/soft_synth_stream.h"

namespace QuickTimeModern {

/**
 * A device that plays the notes of the tune players on a software synthesizer: it
 * hands out the channels, turns every call into a command for the stream, and plays
 * the stream on the music channel of the mixer.
 */
class SoftSynthDevice : public MusicDevice {
public:
	/**
	 * @param mixer     Where the stream plays, 0 to play nowhere: the stream is then read by the
	 *                  caller.
	 * @param bank      The instruments; the device owns it, 0 for none.
	 * @param renderer  The synthesis; the device owns it.
	 */
	SoftSynthDevice(Audio::Mixer *mixer, SynthBank *bank, SynthRenderer *renderer);
	~SoftSynthDevice() override;

	Kind kind() const override { return kSoftware; }

	uint32 openChannel(const TuneNoteRequest &request) override;
	void closeChannel(uint32 channel) override;
	void playNote(uint32 channel, uint32 pitch, uint32 velocity) override;
	void setController(uint32 channel, int32 controller, int32 value) override;
	void setInstrument(uint32 channel, uint32 instrumentNumber) override;
	void resetChannel(uint32 channel) override;
	void setVolume(uint32 channel, QuickTime::Fixed volume) override;
	void setBalance(uint32 channel, int32 balance) override;
	void setKnob(uint32 channel, int32 knob, int32 value) override;

	SoftSynthStream &stream() { return _stream; }
	SynthRenderer *renderer() const { return _renderer.get(); }
	SynthBank *bank() const { return _bank.get(); }
	uint openChannelCount() const;

private:
	// The members go in the order that they are made: the stream stops before the renderer goes
	Common::ScopedPtr<SynthBank> _bank;
	Common::ScopedPtr<SynthRenderer> _renderer;
	SoftSynthStream _stream;
	Audio::Mixer *_mixer;
	Audio::SoundHandle _handle;
	Common::Array<bool> _open;

	bool isOpen(uint32 channel) const;
	void post(SynthCommand::Op op, uint32 channel, int32 a, int32 b);
};

/**
 * A synthesis that makes silence and writes down the commands that it gets with
 * the frame of the slice that they take effect at: the stand-in until a real
 * synthesis is there, and the probe of the chain of a device.
 */
class SilentSynthRenderer : public SynthRenderer {
public:
	struct Logged {
		uint64 sliceStart;
		SynthCommand command;
	};

	explicit SilentSynthRenderer(uint rate = 44100, uint sliceFrames = 128, uint channelLimit = 48, uint commandLimit = 1024);

	uint rate() const override { return _rate; }
	uint sliceFrames() const override { return _sliceFrames; }
	uint channelLimit() const override { return _channelLimit; }
	uint commandLimit() const override { return _commandLimit; }
	void command(const SynthCommand &command) override;
	void render(int16 *out, uint frames) override;

	const Common::Array<Logged> &log() const { return _log; }
	uint64 renderedFrames() const { return _rendered; }

private:
	enum {
		kMaxLogged = 65536
	};

	uint _rate;
	uint _sliceFrames;
	uint _channelLimit;
	uint _commandLimit;
	uint64 _rendered;
	Common::Array<Logged> _log;
};

/** A software device with the silent synthesis. */
class SilentSynthDevice : public SoftSynthDevice {
public:
	explicit SilentSynthDevice(Audio::Mixer *mixer, uint commandLimit = 1024);

	const Common::Array<SilentSynthRenderer::Logged> &log() const;
};

} // End of namespace QuickTimeModern

#endif
