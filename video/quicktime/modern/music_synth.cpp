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

#include "video/quicktime/modern/music_synth.h"

#include "audio/mididrv.h"
#include "common/config-manager.h"
#include "common/debug.h"

#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/music_gm.h"
#include "video/quicktime/modern/music_output.h"
#include "video/quicktime/modern/soft_synth5_bank.h"
#include "video/quicktime/modern/soft_synth_device.h"
#include "video/quicktime/modern/synth_renderer.h"

namespace QuickTimeModern {

namespace {

// The key of the configuration that names the instrument bank: a file or the folder that holds it
const char *const kInstrumentsKey = "quicktime_instruments";

// The wavetable synthesizer is the one of QuickTime 3.0 and 4.1.2, with their instruments; the
// synthesizer of QuickTime 5.0.2 plays the DLS collection of its file through the audio units
SynthBackends makeBuiltBackends() {
	SynthBackends backends;
	backends.ssai.openBank = openSsaiSynthBank;
	backends.ssai.createRenderer = createSoftwareSynthRenderer;
	backends.dls.openBank = openDLSSynthBank;
	backends.dls.createRenderer = createSoftSynth5LiveRenderer;
	return backends;
}

// The software synthesizer, when the bank of the release is found and the backend of its kind
// accepts it
MusicDevice *createSoftwareDevice(const MusicDeviceSetup &setup, const SynthBackends &backends) {
	const BankKind kind = bankKindForRelease(setup.version);
	const SynthBackend &backend = backends.forKind(kind);
	if (kind == kBankNone || !setup.mixer || !backend.openBank || !backend.createRenderer)
		return nullptr;

	BankLocation location;
	if (!locateBank(setup.search, setup.version, location)) {
		warning("QuickTime music: no instrument bank found, using the General MIDI device");
		return nullptr;
	}

	// The bank takes the stream when it can read it
	SynthBank *bank = backend.openBank(location.stream.get());
	if (!bank) {
		warning("QuickTime music: %s is not a valid instrument bank, using the General MIDI device", location.origin.c_str());
		return nullptr;
	}

	location.stream.release();
	SynthRenderer *renderer = backend.createRenderer(bank, setup.version, setup.resources);
	if (!renderer) {
		delete bank;
		warning("QuickTime music: no synthesizer for %s, using the General MIDI device", location.origin.c_str());
		return nullptr;
	}

	warning("QuickTime music: software synthesizer with the bank %s", location.origin.c_str());
	return new SoftSynthDevice(setup.mixer, bank, renderer);
}

} // End of anonymous namespace

const SynthBackend &SynthBackends::forKind(BankKind kind) const {
	static const SynthBackend none;
	if (kind == kBankSsai)
		return ssai;

	if (kind == kBankDls)
		return dls;

	return none;
}

const SynthBackends &builtSynthBackends() {
	static const SynthBackends built = makeBuiltBackends();
	return built;
}

MusicDevice *createMusicDevice(const MusicDeviceSetup &setup) {
	// The releases before 3.0 have no synthesizer: their music is MIDI
	if (!QuickTime::isLegacy(setup.version)) {
		MusicDevice *device = createSoftwareDevice(setup, setup.backends ? *setup.backends : builtSynthBackends());
		if (device)
			return device;
	}

	if (setup.midi) {
		warning("QuickTime music: MIDI device %s", setup.midiName.empty() ? "of the host" : setup.midiName.c_str());
		return new GeneralMidiSynth(new MidiDriverOutput(setup.midi), DisposeAfterUse::YES);
	}

	warning("QuickTime music: no instrument bank and no MIDI device, a music track plays silently");
	return nullptr;
}

MusicDevice *createMusicDevice(const MediaServices &services, QuickTime::Version version) {
	MusicDeviceSetup setup;
	setup.version = version;
	setup.midi = services.midi;
	setup.midiName = services.midiName;
	setup.mixer = services.mixer;
	setup.resources = services.resources;
	setup.search.moviePath = services.moviePath;
	if (ConfMan.hasKey(kInstrumentsKey))
		setup.search.configured = ConfMan.getPath(kInstrumentsKey);

	return createMusicDevice(setup);
}

} // End of namespace QuickTimeModern
