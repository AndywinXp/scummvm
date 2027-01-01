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

#ifndef VIDEO_QUICKTIME_MODERN_MUSIC_GM_H
#define VIDEO_QUICKTIME_MODERN_MUSIC_GM_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/music_output.h"
#include "video/quicktime/modern/music_synth.h"
#include "video/quicktime/modern/music_tune.h"

namespace QuickTimeModern {

/**
 * A General MIDI device for the channels of the tune players: the part of the
 * QuickTime Music Architecture that turns what a tune plays into MIDI messages.
 *
 * The device has 15 parts that play melodic instruments on the channels 1 to 9
 * and 11 to 16 and one for the drums on channel 10. A channel that is opened
 * takes the first channel that is free for its kind, resets it and gives it its
 * instrument; a request that no part is free for gets no channel. The
 * controllers are 16 bit values of which the high byte goes out (and the low byte
 * of those under 32 on the controller 32 higher), the volume and the balance of the
 * channel scale the controllers 7 and 10, and the notes that come with a fraction of
 * a semitone go out with a pitch bend.
 */
class GeneralMidiSynth : public MusicDevice {
public:
	/**
	 * @param output   Where the messages go.
	 * @param dispose  YES: the synthesizer deletes the output after it has given its channels back;
	 *                 NO: the output must outlive the synthesizer.
	 */
	explicit GeneralMidiSynth(MusicOutput *output, DisposeAfterUse::Flag dispose = DisposeAfterUse::NO);
	~GeneralMidiSynth() override;

	Kind kind() const override { return kGeneralMidi; }

	/**
	 * The device of QuickTime 4.1.2 and later ends the notes of a part that is
	 * reset.
	 */
	void setRelease(QuickTime::Version version) override { _resetEndsNotes = version >= QuickTime::kVersion4_12; }

	uint32 openChannel(const TuneNoteRequest &request) override;
	void closeChannel(uint32 channel) override;
	void playNote(uint32 channel, uint32 pitch, uint32 velocity) override;
	void setController(uint32 channel, int32 controller, int32 value) override;
	void setInstrument(uint32 channel, uint32 instrumentNumber) override;
	void resetChannel(uint32 channel) override;
	void setVolume(uint32 channel, QuickTime::Fixed volume) override;
	void setBalance(uint32 channel, int32 balance) override;

	/**
	 * Whether a part that is reset first ends the notes that it has sounding with a
	 * message each (the device of QuickTime 4.1.2 and 5.02 does).
	 */
	void setResetEndsNotes(bool ends) { _resetEndsNotes = ends; }

	uint32 openChannelCount() const;

	/**
	 * The MIDI channel (1 to 16) of a channel of the tune player, 0 for none.
	 */
	uint32 midiChannelOf(uint32 channel) const;

private:
	enum {
		kMelodicParts = 15,
		kDrumParts = 1,
		kVoices = 48,
		kControllers = 128
	};

	struct Part {
		int midiChannel;                   // 1 to 16, 0 when the part is free.
		int polyphony;
		int instrument;
		int16 controller[kControllers];
		int16 sounding;                    // The note that a pitch bend belongs to, with 8 bits of fraction.
		QuickTime::Fixed volumeScale;
		bool bendActive;
		bool noteSounding[kControllers];   // The notes that were started and not ended.

		Part() : midiChannel(0), polyphony(0), instrument(0), sounding(0), volumeScale(0x10000), bendActive(false) {
			memset(controller, 0, sizeof(controller));
			memset(noteSounding, 0, sizeof(noteSounding));
		}
	};

	// What was asked of a channel, which the part that it is bound to does not keep
	struct Channel {
		bool open;
		bool percussion;
		int part;                          // The index of the part, -1 when it has none.
		uint32 instrumentNumber;
		uint32 gmNumber;
		QuickTime::Fixed volume;
		int32 balance;
		int16 requested[kControllers];     // What the tune set the controllers to: the base of the volume and the balance.

		Channel() : open(false), percussion(false), part(-1), instrumentNumber(0), gmNumber(0), volume(0x10000), balance(0) {
			resetRequested();
		}

		void resetRequested();
	};

	Common::ScopedPtr<MusicOutput> _ownedOutput;   // Declared first: it is deleted after the channels are closed.
	MusicOutput *_output;
	Common::Array<Part> _parts;
	Common::Array<Channel> _channels;
	bool _channelInUse[16];
	uint32 _melodicInUse;
	uint32 _drumsInUse;
	bool _reset;
	bool _resetEndsNotes;

	void sendShort(uint8 status, uint8 first, uint8 second);
	void sendShort(uint8 status, uint8 first);
	void resetPart(Part &part);
	void setPartController(Part &part, int32 controller, int32 value);
	void setPartInstrument(Part &part, uint32 instrument);
	void playPartNote(Part &part, int32 pitch, int32 velocity);
	Channel *channelOf(uint32 channel);
	int32 volumeController(const Channel &channel, int32 value) const;
	int32 balanceController(const Channel &channel, int32 range) const;
};

} // End of namespace QuickTimeModern

#endif
