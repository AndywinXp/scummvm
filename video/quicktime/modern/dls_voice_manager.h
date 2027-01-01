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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_VOICE_MANAGER_H
#define VIDEO_QUICKTIME_MODERN_DLS_VOICE_MANAGER_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/dls_voice.h"

namespace QuickTimeModern {

class DLSMusicDevice;

/**
 * A processor that adds an effect (the reverb) to the dry output of the music device: what the
 * voices sent to it goes in, and what comes out is added to the dry samples.
 */
class DLSEffectProcessor {
public:
	virtual ~DLSEffectProcessor() {}

	virtual void setSampleRate(float rate) = 0;

	/**
	 * @param input   Interleaved left and right samples of the send.
	 * @param output  The dry samples; the effect is added to them.
	 */
	virtual void process(const float *input, float *output, uint32 frames) = 0;
};

/** A note on or off of the music device. */
struct DLSNoteEvent {
	enum {
		kNote = 2
	};

	int32 type;
	float key;
	float velocity;

	DLSNoteEvent() : type(kNote), key(0.0f), velocity(0.0f) {}
};

/**
 * The voices of a music device: 256 notes that sound at once, the controllers of the channels,
 * and the mix of them into two buffers, the dry sound and the send to the reverb.
 */
class DLSVoiceManager {
public:
	static const int kVoiceCount = 256;
	static const int kChannelTableSize = 256;
	static const int kMaxRenderFrames = 2048;

	/**
	 * @param owner   The device that the voices belong to.
	 * @param effect  The processor of the effect when the device has its own, which the manager
	 *                owns; 0 for none.
	 */
	DLSVoiceManager(DLSMusicDevice *owner, DLSEffectProcessor *effect);

	void allSoundOffChannel(int32 channel);
	void allSoundOff();
	void allNotesOffChannel(int32 channel);
	DLSVoice *findFreeVoice();
	void decrementActiveVoiceCount() { _activeVoiceCount--; }

	void setEffectRate(float rate);

	/**
	 * Start or stop a note of an instrument of the patch (the program and the bank above the
	 * seventh bit); a velocity of 0 is a note off. The instrument is looked for with its bank
	 * first, then with the program alone and bank 0.
	 */
	void handleNoteEvent(uint32 patch, int32 part, int32 frameOffset, const DLSNoteEvent &event);

	void noteOff(int32 part, int32 key, int32 frameOffset);
	void releaseSustained(int32 part, int32 frameOffset);

	/**
	 * Stop voices until the number that can sound is met: the ones in their release that
	 * are quietest first, then the oldest. Nothing happens unless limits[1] is above
	 * limits[0].
	 */
	void reduceVoices(const float *limits);

	void setMasterController(uint16 controller, float value);

	/**
	 * A controller of a channel; the channel -1 is the device. The pedal of the sustain is down
	 * at 64 or more, and the held notes go when it is up. 0xD0 is the pressure of the channel,
	 * 0xE0 the pitch bend (14 bits) and 0x100 the gain factor of the channel (0 up to 4).
	 */
	void handleController(int32 channel, uint16 controller, float value, int32 frameOffset);

	void noteOnForPart(uint8 part, uint8 key, uint8 velocity, int32 frameOffset);
	void noteOffForPart(uint8 part, uint8 key, int32 frameOffset);
	void setChannelBus(uint32 channel, uint16 bus);

	/**
	 * Make the next frames. The voices are rendered once for a time stamp, and the buses that
	 * are asked for with the same one get the same samples.
	 *
	 * @param stamp   The time of the first frame.
	 * @param bus     The send to the reverb with 0 and the dry sound with 1 when the device has
	 *                no effect of its own; with one it is the dry sound plus the reverb.
	 * @return two floats for every frame, kept until the next call; 0 when the frames or the
	 *         bus are not valid
	 */
	const float *render(int32 stamp, int32 frameCount, uint16 bus);

	/**
	 * The time that the notes that start now are counted from: the frames that
	 * were rendered.
	 */
	int32 timeOffset() const { return _timeOffset; }

	/**
	 * The original counts the frames of a block once for every output that is asked for. A graph
	 * that asks for both outputs of the device in every block needs them counted once.
	 */
	void setCountBlocksOnce(bool once) { _countBlocksOnce = once; }

	int32 activeVoiceCount() const { return _activeVoiceCount; }
	DLSVoiceLayerPool &layerPool() { return _layerPool; }
	const DLSVoice &voice(int index) const { return _voices[index]; }

private:
	void stopVoice(int32 index, bool fast);

	DLSMusicDevice *_owner;
	Common::ScopedPtr<DLSEffectProcessor> _effect;
	DLSVoiceLayerPool _layerPool;
	Common::Array<DLSVoice> _voices;
	Common::Array<float> _bufferA; // The send to the reverb.
	Common::Array<float> _bufferB; // The dry sound.
	int32 _noteCount;
	int32 _activeVoiceCount;
	int32 _lastStamp;
	int32 _timeOffset;
	bool _countBlocksOnce;
	uint16 _channelTable[kChannelTableSize];
};

} // End of namespace QuickTimeModern

#endif
