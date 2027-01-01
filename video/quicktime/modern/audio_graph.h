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

#ifndef VIDEO_QUICKTIME_MODERN_AUDIO_GRAPH_H
#define VIDEO_QUICKTIME_MODERN_AUDIO_GRAPH_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/audio_unit.h"
#include "video/quicktime/modern/audio_unit_limiter.h"
#include "video/quicktime/modern/audio_unit_mixer.h"
#include "video/quicktime/modern/audio_unit_output.h"
#include "video/quicktime/modern/audio_unit_reverb.h"

namespace QuickTimeModern {

/**
 * The units that the software synthesizer plays through.
 *
 * Every device that is added (an AudioSource with two outputs: output 0 is what goes to the
 * reverb, output 1 the dry sound) is connected to a free input of the send mixer and of the main
 * mixer. The send mixer feeds the reverb, the reverb is the first input of the main mixer, the
 * main mixer goes through the peak limiter to the output, which hands over 16 bit stereo in
 * blocks of 256 frames.
 *
 * A device that is added or removed is connected or disconnected when the next block starts.
 * The graph has no lock: it is used from the thread that renders, or before the rendering begins.
 */
class AudioGraph : public AudioRenderObserver {
public:
	enum {
		kBlockFrames = AudioOutputUnit::kBlockFrames,
		kMaxDevices = 128,
		kMaxQueuedActions = 511
	};

	/** The outputs of a device. */
	enum {
		kReverbSendBus = 0,
		kDryBus = 1
	};

	/** @param sampleRate  22050 or 44100. */
	explicit AudioGraph(double sampleRate = 22050.0);
	~AudioGraph() override;

	/**
	 * Connect a device to the next free inputs of the two mixers. The first device starts the
	 * graph.
	 *
	 * @return 0, or what went wrong; the device is not connected then
	 */
	int32 addDevice(AudioSource *device);

	/**
	 * Disconnect a device. When the last one is gone the graph stops and the units start again
	 * from silence at the next device.
	 */
	int32 removeDevice(AudioSource *device);

	uint32 deviceCount() const { return _deviceCount; }
	bool isRunning() const { return _running; }

	double sampleRate() const { return _sampleRate; }

	/**
	 * Told before and after every block, after the devices that were added or removed since the
	 * last block are connected.
	 */
	void setRenderObserver(AudioRenderObserver *observer) { _observer = observer; }

	/**
	 * The time of the output in microseconds: the frames that were rendered, at the rate of the
	 * graph.
	 */
	double outputTime() const;

	/** The frames that were rendered. */
	uint64 framesRendered() const { return _framesRendered; }

	/**
	 * Make 16 bit stereo. The frames are made in blocks of 256; what is left of the last block
	 * is given at the next call.
	 *
	 * @param out     2 * frames samples.
	 */
	void renderPcm16(int16 *out, uint32 frames);

	/**
	 * The samples of the last block as the limiter made them, before they were converted: 256
	 * frames of interleaved floats, 0 when none was made.
	 */
	const float *lastFloatBlock() const { return _floatBlock.empty() ? nullptr : _floatBlock.data(); }

	/**
	 * The graph is the observer of its output unit: it connects and disconnects what is
	 * waiting, then tells its own observer.
	 */
	int32 renderNotify(uint32 actionFlags, const AudioTimeStamp &stamp, uint32 bus, const AudioBuffer &data) override;

	// The units, for the tests of their own
	AudioMixer *sendMixer() { return _sendMixer.get(); }
	AudioMixer *mainMixer() { return _mainMixer.get(); }
	AudioMatrixReverb *reverb() { return _reverb.get(); }
	AudioPeakLimiter *limiter() { return _limiter.get(); }
	AudioOutputUnit *output() { return _output.get(); }

private:
	struct Device {
		AudioSource *source;
		int32 sendBus;
		int32 mainBus;
	};

	struct Action {
		bool connect;
		AudioSource *source;
		int32 sendBus;
		int32 mainBus;
	};

	void buildUnits();
	void tearDown();
	void queueAction(const Action &action);
	void applyActions();
	int32 findFreeBus(const bool *used) const;
	void renderQuantum();

	double _sampleRate;
	Common::ScopedPtr<AudioMixer> _sendMixer;
	Common::ScopedPtr<AudioMixer> _mainMixer;
	Common::ScopedPtr<AudioMatrixReverb> _reverb;
	Common::ScopedPtr<AudioPeakLimiter> _limiter;
	Common::ScopedPtr<AudioOutputUnit> _output;
	AudioRenderObserver *_observer;
	bool _sendBusUsed[kMaxDevices];
	bool _mainBusUsed[kMaxDevices];
	Common::Array<Device> _devices;
	Common::Array<Action> _actions;
	uint32 _deviceCount;
	bool _running;
	uint64 _framesRendered;
	Common::Array<int16> _pcmBlock;
	Common::Array<float> _floatBlock;
	uint32 _pcmUsed;
};

} // End of namespace QuickTimeModern

#endif
