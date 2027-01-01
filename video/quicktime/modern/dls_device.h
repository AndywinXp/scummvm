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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_DEVICE_H
#define VIDEO_QUICKTIME_MODERN_DLS_DEVICE_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/dls_collection.h"
#include "video/quicktime/modern/dls_device_channels.h"
#include "video/quicktime/modern/dls_voice_manager.h"

namespace QuickTimeModern {

/**
 * Makes the processor of the effect of a device with the rate of its samples.
 */
typedef DLSEffectProcessor *(*DLSEffectFactory)(float sampleRate);

/**
 * The music device of QuickTime 5 that plays the instruments of an instrument bank: the notes and
 * the controllers of the groups (the parts of the synthesizer, up to 512 of them) make voices that
 * are mixed into floating point blocks.
 *
 * A device with its effects enabled adds the reverb to the dry sound itself and gives one output.
 * Without them it has two outputs, the send to a reverb (bus 0) and the dry sound (bus 1).
 */
class DLSMusicDevice {
public:
	/** The controllers that are not the numbers of MIDI. */
	enum {
		kControllerChannelPressure = 0xD0,
		kControllerPitchBend = 0xE0,
		kControllerGain = 0x100
	};

	/**
	 * @param collection  The instruments; it must outlive the device. The device does not own it.
	 */
	explicit DLSMusicDevice(DLSCollection *collection);
	~DLSMusicDevice();

	// What is set before the device is initialized
	void setSampleRate(float rate);
	void setEffectsEnabled(bool enabled) { _effectsEnabled = enabled; }
	void setEffectFactory(DLSEffectFactory factory) { _effectFactory = factory; }
	void setQueueEvents(bool queue) { _queueEvents = queue; }
	void setWidePitchBendRange() { _widePitchBendRange = true; }

	/**
	 * 0 gives the layers a lower level (the chain of the original with its own
	 * mixer).
	 */
	void setOutputLevelMode(int32 mode) { _outputLevelMode = mode; }

	/** Make the voices and the channels. */
	bool initialize();
	bool isInitialized() const { return _initialized; }

	DLSCollection *collection() const { return _collection; }
	DLSVoiceManager *voiceManager() const { return _voiceManager.get(); }
	DLSChannelPool *channelPool() const { return _channelPool.get(); }
	float sampleRate() const { return _sampleRate; }
	double masterControl0() const { return _masterControl0; }
	double masterControl1() const { return _masterControl1; }
	void setMasterControl0(double value) { _masterControl0 = value; }
	void setMasterControl1(double value) { _masterControl1 = value; }
	bool widePitchBendRange() const { return _widePitchBendRange; }
	int32 property1991Value() const { return _outputLevelMode; }
	bool effectsEnabled() const { return _effectsEnabled; }

	/**
	 * A message of MIDI: the status without its channel, the channel and the
	 * two data bytes.
	 */
	void handleMIDIEvent(uint8 status, uint8 channel, int32 data1, int32 data2, int32 frameOffset);
	void noteOn(int32 channel, int32 key, int32 velocity, int32 frameOffset);
	void noteOff(int32 channel, int32 key, int32 velocity, int32 frameOffset);
	void pitchBend(int32 channel, uint8 lsb, uint8 msb, int32 frameOffset);
	void channelPressure(int32 channel, uint8 pressure, int32 frameOffset);
	void controlChange(int32 channel, uint8 controller, uint8 value, int32 frameOffset);
	void programChange(int32 channel, int32 program);

	/**
	 * An instrument is going to be played: its waves are read now, or when the events that were
	 * queued are played. The patch has the program in the low 7 bits and the bank above them.
	 */
	void queueEvent(uint32 patch);
	void playEvent(uint32 patch);
	void playQueuedEvents();
	void releaseEvent(uint32 patch);

	void startNote(uint32 patch, int32 part, int32 frameOffset, const DLSNoteEvent &note);
	void stopNote(int32 part, int32 key, int32 frameOffset);
	void setMasterController(uint16 controller, float value);
	void getMasterController(uint16 controller, float *value) const;
	void sendController(int32 channel, int32 controller, float value, int32 frameOffset);
	void allSoundOff();
	void resetChannel(int32 channel);
	void setChannelBus(uint32 channel, uint16 bus);
	void reduceVoices(const float *limits);

	/**
	 * The program and the bank of a channel are set in the table of the
	 * collection.
	 */
	void setChannelProgram(uint32 channel, uint8 program, int16 bank);

	/** @see DLSVoiceManager::render */
	const float *render(int32 stamp, int32 frameCount, uint16 bus);

	static const uint32 kQueuedEventLimit = 128;

private:
	DLSCollection *_collection;
	float _sampleRate;
	bool _effectsEnabled;
	DLSEffectFactory _effectFactory;
	bool _queueEvents;
	bool _widePitchBendRange;
	int32 _outputLevelMode;
	bool _initialized;
	double _masterControl0;
	double _masterControl1;
	Common::ScopedPtr<DLSVoiceManager> _voiceManager;
	Common::ScopedPtr<DLSChannelPool> _channelPool;
	Common::Array<uint32> _queuedEvents;
};

} // End of namespace QuickTimeModern

#endif
