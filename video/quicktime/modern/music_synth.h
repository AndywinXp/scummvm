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

#ifndef VIDEO_QUICKTIME_MODERN_MUSIC_SYNTH_H
#define VIDEO_QUICKTIME_MODERN_MUSIC_SYNTH_H

#include "common/array.h"
#include "common/path.h"
#include "common/str.h"
#include "common/stream.h"

#include "video/quicktime/modern/bank_locator.h"
#include "video/quicktime/modern/music_tune.h"
#include "video/quicktime/types.h"

class MidiDriver_BASE;

namespace Audio {
class Mixer;
}

namespace QuickTime {
class ResourcePack;
}

namespace QuickTimeModern {

struct MediaServices;

/**
 * Where the music of the movies goes: the device that a tune player plays on.
 *
 * It is either the General MIDI device of the host or the software synthesizer
 * of QuickTime with the instrument bank of the user. The handler does not know
 * which.
 */
class MusicDevice : public TuneSink {
public:
	enum Kind {
		kGeneralMidi,
		kSoftware
	};

	virtual Kind kind() const = 0;

	/**
	 * The release of the movie that plays on the device; it is told when a
	 * handler starts.
	 */
	virtual void setRelease(QuickTime::Version version) {}
};

/**
 * What a software synthesizer is asked to do, from the main thread, at a time of
 * its own stream. The calls of a tune player become one command each.
 */
struct SynthCommand {
	enum Op {
		kOpenChannel,
		kCloseChannel,
		kPlayNote,        // a: pitch, b: velocity
		kSetController,   // a: controller, b: value
		kSetInstrument,   // a: instrument number
		kResetChannel,
		kSetVolume,       // a: volume, 1.0 is 0x10000
		kSetBalance,      // a: balance, -128 to 128
		kSetKnob          // a: knob, b: value
	};

	Op op;
	uint64 dueFrame;      // The frame of the stream at which the renderer gets the command.
	uint32 channel;
	int32 a;
	int32 b;
	TuneNoteRequest request;   // The part that kOpenChannel asks for.

	SynthCommand() : op(kResetChannel), dueFrame(0), channel(0), a(0), b(0) {}
};

/**
 * The instrument bank that a software synthesizer plays: the instruments of the
 * user's file, which are read when a note first needs them.
 */
class SynthBank {
public:
	virtual ~SynthBank() {}

	virtual BankKind kind() const = 0;

	virtual uint instrumentCount() const = 0;

	/** The number that a tune uses for the instrument. */
	virtual uint32 instrumentNumber(uint index) const = 0;

	virtual Common::String instrumentName(uint index) const = 0;

	/**
	 * @return the index of the instrument with that number, -1 when the bank
	 * has none
	 */
	virtual int findInstrument(uint32 instrumentNumber) const = 0;

	/**
	 * Read the data of one instrument.
	 *
	 * @return a stream that the caller owns, 0 when the instrument cannot be read
	 */
	virtual Common::SeekableReadStream *loadInstrument(uint index) = 0;
};

/**
 * The synthesis of a software synthesizer: it turns commands into 16 bit stereo
 * samples. It is called from the thread of the mixer only, never at the same time
 * from two threads.
 */
class SynthRenderer {
public:
	virtual ~SynthRenderer() {}

	/** The rate of the samples, 44100 or 22050. */
	virtual uint rate() const = 0;

	/**
	 * The frames that the synthesizer works on at a time: a command takes effect
	 * between two slices, so the stream hands them over at those boundaries.
	 */
	virtual uint sliceFrames() const = 0;

	/** The number of channels that can be open at once. */
	virtual uint channelLimit() const = 0;

	/** The most commands that wait for their time. */
	virtual uint commandLimit() const { return 1024; }

	virtual void command(const SynthCommand &command) = 0;

	/**
	 * Get ready for a command that is going to be given: the instrument that it asks for is read
	 * from the bank now, so that the thread of the mixer never reads the file. It is called from
	 * the thread that makes the commands, and may run while the mixer renders.
	 */
	virtual void prepare(const SynthCommand &command) {}

	/**
	 * Make the samples of a slice.
	 *
	 * @param out     Interleaved left and right samples.
	 * @param frames  At most sliceFrames().
	 */
	virtual void render(int16 *out, uint frames) = 0;
};

/**
 * The readers and the synthesizer that go with a kind of bank. A kind with no
 * entry cannot be played by the software synthesizer.
 */
struct SynthBackend {
	SynthBackend() : openBank(nullptr), createRenderer(nullptr) {}

	/**
	 * Open a bank file. The bank takes the stream only when it is returned.
	 *
	 * @return the bank, 0 when the file is not a valid one
	 */
	SynthBank *(*openBank)(Common::SeekableReadStream *stream);

	/**
	 * Make the synthesis for a bank that openBank gave.
	 *
	 * @param resources  The resource pack, where a synthesizer finds the tables of the original;
	 *                   may be 0.
	 * @return the renderer, 0 when there is none for the bank or the tables are not there
	 */
	SynthRenderer *(*createRenderer)(SynthBank *bank, QuickTime::Version version, const QuickTime::ResourcePack *resources);
};

struct SynthBackends {
	SynthBackend ssai;
	SynthBackend dls;

	const SynthBackend &forKind(BankKind kind) const;
};

/** The backends that this build has. */
const SynthBackends &builtSynthBackends();

/**
 * Everything that the choice of the device depends on. The fields have no
 * defaults that touch the host, so that the choice can be tested.
 */
struct MusicDeviceSetup {
	QuickTime::Version version;
	MidiDriver_BASE *midi;       // The General MIDI device of the host, 0 for none.
	Common::String midiName;     // Its name, for the log.
	Audio::Mixer *mixer;         // Where the software synthesizer plays, 0 for none.
	const QuickTime::ResourcePack *resources;   // The tables of the synthesizers, 0 for none.
	BankSearch search;
	const SynthBackends *backends;   // 0: the ones that this build has.

	MusicDeviceSetup() : version(QuickTime::kVersion3_0), midi(nullptr), mixer(nullptr), resources(nullptr), backends(nullptr) {}
};

/**
 * Choose the device of the music: the software synthesizer when an instrument
 * bank for the release is found and valid, otherwise the General MIDI device of
 * the host, otherwise none.
 *
 * @return a device that the caller owns, 0 when there is none
 */
MusicDevice *createMusicDevice(const MusicDeviceSetup &setup);

/**
 * The same with the setup of the runtime: the mixer, the MIDI device and the
 * movie path that the host gave, and the instrument path of the configuration.
 */
MusicDevice *createMusicDevice(const MediaServices &services, QuickTime::Version version);

} // End of namespace QuickTimeModern

#endif
