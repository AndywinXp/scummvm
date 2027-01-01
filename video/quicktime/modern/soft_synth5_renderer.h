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

#ifndef VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_RENDERER_H
#define VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_RENDERER_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/soft_synth5.h"

namespace QuickTimeModern {

/**
 * The note channels of the tune players as the note allocator of QuickTime 5 gives them to the
 * synthesizer: every channel gets a part, and the calls on a channel become the calls that the
 * allocator makes on its part. The volume and the balance of a channel are mixed into the volume
 * and the pan controllers of the part.
 */
class SoftSynth5Channels {
public:
	/** @param synth  The synthesizer; it must outlive the channels. */
	explicit SoftSynth5Channels(SoftSynth5 *synth);

	void command(const SynthCommand &command);

	/**
	 * Read the waves of the instrument that a channel is going to ask for. It can be called
	 * from the thread that makes the commands, before they are given to the renderer.
	 */
	void prepare(const SynthCommand &command) const;

private:
	struct Channel {
		bool open;
		int32 part;
		QuickTime::Fixed volume;
		int32 balance;
		int16 requestedVolume;   // The volume controller of the channel, as the tune set it.
		int16 requestedBalance;
		int32 toneInstrumentNumber;
		int32 toneGmNumber;
		int32 polyphony;
		bool softer;

		Channel();
	};

	SoftSynth5 *_synth;
	Common::Array<Channel> _channels;
	Common::Array<bool> _partInUse;

	void open(uint channelNumber, const SynthCommand &command);
	void close(Channel &channel);
	void reset(Channel &channel);
	void setVolume(Channel &channel, QuickTime::Fixed volume);
	void setBalance(Channel &channel, int32 balance);
	void setController(Channel &channel, int32 controller, uint32 value);
	void setInstrument(Channel &channel, int32 instrumentNumber);
	int32 volumeControllerValue(const Channel &channel, int32 value) const;
	int32 balanceControllerValue(const Channel &channel, int32 range) const;
	int32 findFreePart();
};

/**
 * The software synthesizer of QuickTime 5 as the renderer of a software device, as the original
 * works when it is started offline: the calls take effect at the start of the next block.
 */
class SoftSynth5Renderer : public SynthRenderer {
public:
	/**
	 * @param collection  The instruments; it must outlive the renderer.
	 * @param factory     Makes the reverb of the device, 0 for none.
	 * @param rate        The rate of the samples, 44100 or 22050.
	 */
	SoftSynth5Renderer(DLSCollection *collection, DLSEffectFactory factory, uint rate);

	uint rate() const override { return _rate; }
	uint sliceFrames() const override { return SoftSynth5::kBlockFrames; }
	uint channelLimit() const override { return SoftSynth5::kPartCount; }
	void command(const SynthCommand &command) override { _channels.command(command); }

	/** @see SoftSynth5Channels::prepare */
	void prepare(const SynthCommand &command) override { _channels.prepare(command); }
	void render(int16 *out, uint frames) override;

	SoftSynth5 &synth() { return _synth; }

private:
	uint _rate;
	SoftSynth5 _synth;
	SoftSynth5Channels _channels;
};

} // End of namespace QuickTimeModern

#endif
