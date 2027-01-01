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

#ifndef VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_H
#define VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_H

#include "common/array.h"
#include "common/scummsys.h"

namespace QuickTimeModern {

/** The answers of the units; 0 is success. */
enum AudioUnitStatus {
	kAudioUnitOk = 0,
	kAudioUnitParamErr = -50,
	kAudioUnitFormatNotSupported = -10868,
	kAudioUnitUninitialized = -10867,
	kAudioUnitFailedInitialization = -10875,
	kAudioUnitNoConnection = -10876,
	kAudioUnitInvalidElement = -10877,
	kAudioUnitInvalidParameter = -10878,
	kAudioUnitTooManyFrames = -10874
};

enum AudioRenderAction {
	kAudioActionPreRender = 1 << 2,
	kAudioActionPostRender = 1 << 3
};

/**
 * The block of samples a unit is asked for: the time of its first frame in
 * samples.
 */
struct AudioTimeStamp {
	double sampleTime;

	AudioTimeStamp() : sampleTime(0.0) {}
};

/**
 * Interleaved float samples. A caller that has a block of its own sets data to it; a caller that
 * has none leaves data null and the unit gives the block that it holds, which stays valid until
 * the unit renders again.
 */
struct AudioBuffer {
	uint32 channels;
	uint32 frames;
	float *data;

	AudioBuffer() : channels(2), frames(0), data(nullptr) {}
};

/**
 * Anything that makes float samples: a unit of the graph or a device that plays into it.
 */
class AudioSource {
public:
	virtual ~AudioSource() {}

	/**
	 * Make the samples of one output for the block that starts at the time of the stamp.
	 *
	 * @param stamp  The block; two calls with the same time ask for the same block.
	 * @param bus    The output of the source.
	 * @param data   The frames and channels wanted, and where to put them.
	 * @return 0, or what went wrong
	 */
	virtual int32 render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) = 0;

	/**
	 * The sample rate of the graph that the source plays in, told when it joins.
	 */
	virtual void setSampleRate(double rate) {}
};

/**
 * Told before a unit pulls its input and after it has made its block.
 */
class AudioRenderObserver {
public:
	virtual ~AudioRenderObserver() {}

	virtual int32 renderNotify(uint32 actionFlags, const AudioTimeStamp &stamp, uint32 bus,
	                           const AudioBuffer &data) = 0;
};

/**
 * A node of the graph: it pulls the blocks of its inputs, each of which is another unit or a
 * device, and makes one output.
 */
class AudioUnit : public AudioSource {
public:
	AudioUnit();

	/**
	 * Make the number of inputs: a shorter list gets empty inputs, a longer one is cut.
	 */
	void setInputCount(uint32 count);
	uint32 inputCount() const { return _inputs.size(); }

	/**
	 * Take the samples of an input from a unit of the graph.
	 *
	 * @param element     The input of this unit.
	 * @param source      The unit, 0 to disconnect.
	 * @param sourceBus   The output of the unit that is wanted.
	 * @return kAudioUnitInvalidElement when the unit has no such input
	 */
	int32 makeConnection(uint32 element, AudioSource *source, uint32 sourceBus);

	/**
	 * Take the samples of an input from a device of the client. The device is asked for the
	 * output that has the number of the input.
	 */
	int32 setInputSource(uint32 element, AudioSource *source);

	bool hasInput(uint32 element) const;

	void setRenderNotify(AudioRenderObserver *observer) { _observer = observer; }

	virtual int32 initialize() { return kAudioUnitOk; }
	virtual void uninitialize() {}

	virtual int32 getParameter(uint32 parameter, float *value) { return kAudioUnitInvalidParameter; }
	virtual int32 setParameter(uint32 parameter, float value) { return kAudioUnitInvalidParameter; }

protected:
	/** Ask an input for a block. */
	int32 pullInput(uint32 element, const AudioTimeStamp &stamp, AudioBuffer *data);

	int32 callRenderNotify(bool postRender, uint32 actionFlags, const AudioTimeStamp &stamp,
	                       uint32 bus, const AudioBuffer &data);

private:
	struct Input {
		AudioSource *source;
		uint32 bus;

		Input() : source(nullptr), bus(0) {}
	};

	Common::Array<Input> _inputs;
	AudioRenderObserver *_observer;
};

/**
 * A unit with one input that works on the block that it pulled and keeps its answer: a second
 * call for the same time gets the block again and does not pull.
 */
class AudioEffectUnit : public AudioUnit {
public:
	/**
	 * The channels of the block that the unit keeps, and its frames: 2 and
	 * 1024.
	 */
	enum {
		kChannels = 2,
		kBlockFrames = 1024
	};

	explicit AudioEffectUnit(float sampleRate);

	void setSampleRate(double rate) override { _sampleRate = (float)rate; }
	float sampleRate() const { return _sampleRate; }

	int32 getParameter(uint32 parameter, float *value) override;
	int32 setParameter(uint32 parameter, float value) override;

	int32 render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) override;

protected:
	/**
	 * Make the samples of the output from the ones that the input gave. The input and the
	 * output hold `channels` interleaved floats for each frame.
	 */
	virtual int32 convertInput(const float *input, float *output, uint32 frames, uint32 channels) = 0;

	void makeParameters(uint32 count) { _parameters.resize(count); }

	Common::Array<float> _block;
	int32 _lastSampleTime;   // The time of the block that _block holds, -1 before the first.

private:
	float _sampleRate;
	Common::Array<float> _parameters;
};

/**
 * An effect that processes each channel on its own with one object for each.
 */
class AudioChannelProcessor {
public:
	virtual ~AudioChannelProcessor() {}

	/**
	 * @param input   The first sample of the channel; the next one is `channels` floats on.
	 * @param output  The same for the output.
	 */
	virtual void process(const float *input, float *output, uint32 frames, uint32 channels) = 0;
};

class AudioChannelEffectUnit : public AudioEffectUnit {
public:
	explicit AudioChannelEffectUnit(float sampleRate);
	~AudioChannelEffectUnit() override;

	/** Make the processors of the two channels. */
	int32 initialize() override;

protected:
	int32 convertInput(const float *input, float *output, uint32 frames, uint32 channels) override;

	virtual AudioChannelProcessor *createChannelProcessor() = 0;

private:
	AudioChannelProcessor *_processors[kChannels];
};

} // End of namespace QuickTimeModern

#endif
