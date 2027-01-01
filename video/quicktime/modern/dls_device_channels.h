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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_DEVICE_CHANNELS_H
#define VIDEO_QUICKTIME_MODERN_DLS_DEVICE_CHANNELS_H

#include "common/array.h"

#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

class DLSChannelPool;
class DLSMusicDevice;

/**
 * The controllers of one channel of the music device. The data entry bytes (the controllers 6 and
 * 38) go to the parameter that the two registered parameter bytes name: 0 is the range of the pitch
 * bend, 1 the fine tuning, 2 the coarse tuning.
 */
class DLSChannelState {
public:
	DLSWordController volume;         // 100 after a reset
	DLSWordController pan;            // 64
	DLSWordController modulation;     // 0
	DLSWordController pitchBend;      // The upper seven bits are in the msb; 64
	DLSWordController expression;     // 127
	DLSByteController channelPressure;
	DLSByteController reverbSend;     // 40
	DLSByteController chorusSend;
	DLSWordController pitchBendRange; // Semitones and cents: 2, or 12 when the device has the wide range.
	DLSWordController fineTuning;
	uint8 rpnLSB;
	uint8 rpnMSB;
	uint8 bankSelectLSB;
	uint8 bankSelectMSB;
	uint8 program;
	uint8 coarseTuneLSB;
	uint8 coarseTuneMSB;              // 64 is no transposition; the voice adds this byte minus 64 to its key.
	bool sustainPedal;
	bool portamento;
	bool sostenuto;
	float gain;                       // A factor of the gain of the layers, from 0 to 4.
	int32 index;                      // The channel that the state serves.
	bool isDefault;                   // No controller changed since the last reset.
	int32 referenceCount;
	DLSChannelPool *pool;

	DLSChannelState();

	/** Give every controller its first value. */
	void construct();
	void resetControllers();

	void setProgram(uint8 value);
	void setBankSelectLSB(uint8 value);
	void setBankSelectMSB(uint8 value);
	void setVolumeMSB(uint8 value);
	void setVolumeLSB(uint8 value);
	void setPanMSB(uint8 value);
	void setPanLSB(uint8 value);
	void setModulationMSB(uint8 value);
	void setModulationLSB(uint8 value);
	void setExpressionMSB(uint8 value);
	void setExpressionLSB(uint8 value);
	void setChannelPressure(uint8 value);
	void setPitchBend(uint8 lsb, uint8 msb);
	void setReverbSend(uint8 value);
	void setRpnLSB(uint8 value);
	void setRpnMSB(uint8 value);
	void setDataEntryLSB(uint8 value);
	void setDataEntryMSB(uint8 value);
};

/**
 * The states of the channels: the first 32 channels have a state of their own for good, and a
 * channel from 32 on takes one from the free states while a note sounds on it (or when a
 * controller is set).
 */
class DLSChannelPool {
public:
	static const int kStateCount = 256;
	static const int kDirectCount = 32;

	explicit DLSChannelPool(DLSMusicDevice *owner);

	DLSMusicDevice *device() const { return _device; }

	/**
	 * The state of a channel; a channel from 32 on is given a free state when
	 * it has none.
	 */
	DLSChannelState *channelState(uint32 channel);

	/** A note starts on the channel: its state is counted as in use. */
	DLSChannelState *acquire(uint32 channel);

	/** A note on the channel is over. */
	DLSChannelState *release(uint32 channel);

private:
	struct Node {
		DLSChannelState *channel;
		Node *next;
	};

	DLSMusicDevice *_device;
	DLSChannelState _channels[kStateCount];
	DLSChannelState *_direct[kDirectCount];
	Node _nodes[kStateCount];
	Node *_freeNodes;
	Node *_usedNodes;

	DLSChannelState *lookup(uint32 channel, int mode);
};

} // End of namespace QuickTimeModern

#endif
