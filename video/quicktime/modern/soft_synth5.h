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

#ifndef VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_H
#define VIDEO_QUICKTIME_MODERN_SOFT_SYNTH5_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/dls_device.h"

namespace QuickTimeModern {

class SoftSynth5;

/**
 * A part of the synthesizer of QuickTime 5: a group of the music device. The notes and the
 * controllers that the note allocator gives to the part become calls on the device, with the
 * conversions that the synthesizer does on the way.
 */
class SoftSynth5Part {
public:
	int32 instrument;         // The number of the instrument of the part, 0 for none.
	int32 index;              // The group of the device; -1 for the model that new parts are copies of.
	SoftSynth5 *owner;
	bool noteNow;             // The notes of the part are played at once and not scheduled.
	int32 controllers[256];   // What the part was last given.

	SoftSynth5Part();

	/**
	 * The patch of the device (the program and the bank above its seventh bit)
	 * for the instrument, -1 for none.
	 */
	int32 devicePatch() const;

	/**
	 * Give the part an instrument; the device is told so that it reads the waves, and the
	 * controllers of the part are set for the pitch bend range of the instrument.
	 *
	 * @param notify  The device queues the instrument for the task of the synthesizer when it
	 *                works with a clock; it plays the instrument now when it is offline.
	 */
	int32 setInstrument(int32 number, bool notify);

	/** @return the patch when the part has no instrument (a negative number) */
	int32 playNote(int32 pitch, int32 velocity);

	void setController(int32 controller, int32 value);
	int32 getController(uint32 controller) const;

	/**
	 * Give the controllers of the part their first values and tell the device.
	 */
	int32 resetControllers();
	int32 reset();

	/**
	 * The patch of the device for an instrument number of the note allocator,
	 * -1 for none.
	 */
	static int32 patchOfInstrumentNumber(int32 number);

	/**
	 * The instrument number of the note allocator for a patch of the device.
	 */
	static int32 instrumentNumberOfPatch(int32 patch);
};

/**
 * Where the events of a synthesizer that works with a clock wait for their time. A synthesizer
 * that is offline has none: it plays its calls at once and the scheduled ones are lost.
 */
class SoftSynth5Events {
public:
	virtual ~SoftSynth5Events() {}

	virtual void scheduleNote(int32 patch, int32 group, uint8 pitch, uint8 velocity) = 0;
	virtual void scheduleParameter(int32 element, uint16 parameter, double value) = 0;

	/** Forget the events that wait. */
	virtual void clear() = 0;
};

/**
 * The synthesizer of QuickTime 5 that the note allocator talks to: parts that are groups of a
 * music device, which it makes when it is first asked to do something.
 *
 * It works as the original does when it is started offline: it makes the sound of the
 * blocks that are asked for, at once, and the calls that it gets take effect in the next block.
 */
class SoftSynth5 {
public:
	static const int kPartCount = 512;
	static const int kBlockFrames = 256;

	enum {
		kIllegalPartErr = -2075
	};

	/**
	 * @param collection  The instruments; it must outlive the synthesizer.
	 * @param factory     Makes the reverb of the device, 0 for none.
	 * @param sampleRate  The rate of the sound that is made.
	 */
	SoftSynth5(DLSCollection *collection, DLSEffectFactory factory, double sampleRate);
	~SoftSynth5();

	/**
	 * Read the waves of the instrument that a number of the note allocator names, so that a
	 * part that is given it later does not wait for the file. It can be called from any thread.
	 */
	void prepareInstrumentNumber(int32 instrumentNumber) const;

	/** Make the device and the parts. */
	int32 ensureInitialized();

	double sampleRate() const { return _sampleRate; }
	bool isOffline() const { return _offline; }
	int32 offlineSampleCount() const { return _offlineSampleCount; }
	DLSMusicDevice *device() const { return _device.get(); }

	/**
	 * Make the calls that the synthesizer does with a clock wait for it, in a
	 * queue of events.
	 */
	void setEvents(SoftSynth5Events *events);

	// What a part asks of the device: the notes and the parameters that play at once, and the ones that wait
	void startNote(int32 patch, int32 group, uint8 pitch, uint8 velocity, int32 offsetSampleFrame);
	void setParameter(int32 element, int32 parameter, double value, int32 offsetSampleFrame);
	void scheduleNote(int32 patch, int32 group, uint8 pitch, uint8 velocity);
	void scheduleParameter(int32 element, uint16 parameter, double value);
	void clearEvents();

	/**
	 * The part with that number. The table of the parts grows to hold a number that is less
	 * than 50 beyond its end.
	 *
	 * @return 0, or kIllegalPartErr (the part is 0 then)
	 */
	int32 getPart(int32 partNumber, SoftSynth5Part **part);

	int32 setPartInstrumentNumber(int32 partNumber, int32 instrumentNumber);

	/**
	 * The same, with the device told that the instrument is to be read by the
	 * task of the synthesizer.
	 */
	int32 setPartInstrumentNumberNotifying(int32 partNumber, int32 instrumentNumber);
	int32 getPartInstrumentNumber(int32 partNumber);
	int32 playNote(int32 partNumber, int32 pitch, int32 velocity);
	int32 setPartController(int32 partNumber, int32 controller, int32 value);
	int32 getPartController(int32 partNumber, int32 controller);
	int32 resetPart(int32 partNumber);
	int32 setPart(int32 partNumber, int32 midiChannel, int32 polyphony);

	/** The knob 0x10000 of a part says whether its notes are played at once. */
	int32 setPartKnob(int32 partNumber, int32 knob, int32 value);

	/** The volume of the device from a Fixed number, with decibels. */
	int32 setMasterVolume(int32 fixedVolume);
	int32 setMasterTune(int32 masterTune);
	int32 getMasterTune();

	/**
	 * What the note allocator makes of the description of a tone: the number of the instrument
	 * and what kind of number it is.
	 *
	 * @param synthesizerIsSoftware  The tone names the synthesizer of QuickTime.
	 */
	static void findTone(bool synthesizerIsSoftware, uint32 instrumentNumber, uint32 gmNumber, uint32 *instrumentNumberOut, int32 *flagsOut);

	/**
	 * Make a block of frames (up to kBlockFrames) of 16 bit stereo samples, and move the time
	 * of the synthesizer by it.
	 */
	void renderBlock(int16 *out, int32 frames);

	/**
	 * The float to 16 bit conversion of the original: the value times 32768,
	 * cut and clamped.
	 */
	static void convertFloatsToSigned16(const float *source, int16 *destination, int32 count);

private:
	DLSCollection *_collection;
	DLSEffectFactory _effectFactory;
	double _sampleRate;
	bool _offline;
	bool _initialized;
	int32 _initResult;
	int32 _offlineSampleCount;
	Common::ScopedPtr<DLSMusicDevice> _device;
	SoftSynth5Events *_events;
	Common::Array<SoftSynth5Part> _parts;
};

} // End of namespace QuickTimeModern

#endif
