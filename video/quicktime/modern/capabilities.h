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

#ifndef VIDEO_QUICKTIME_MODERN_CAPABILITIES_H
#define VIDEO_QUICKTIME_MODERN_CAPABILITIES_H

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * What a release of the modern engine has beyond QuickTime 3.0.
 *
 * Each bit stands for a part that exists in a release and not in the one
 * before it. A bit selects the class that is created for the part (a video
 * queue, a sound queue, a media handler, a codec) when the runtime or a movie
 * is built; the code that uses the part never tests the version. A value or a
 * flag inside code that all the releases share is not a bit: the deferred rate
 * of the time base and the table of bitmap formats of the ICM are compared
 * with the release where they are used.
 */
enum Capability {
	kCapAsyncVideoQueue = 1 << 0,     // the video queue of 4.1.2, with decoding ahead of the display.
	kCapSoundQueueV4 = 1 << 1,        // the queue of the sound handler of 4.1.2.
	kCapOffsetTimeBases = 1 << 2,     // Offset and shared time bases, the output latency of sound (5.02).
	kCapUserPreferredCodecs = 1 << 3, // The codecs the user prefers beat the fastest one (5.02).
	kCapMpegMedia = 1 << 4,           // The MPEG media handler and its importer (5.02).
	kCapSvq3Codec = 1 << 5,           // The Sorenson Video 3 decompressor (5.02).
	kCapCubicVr = 1 << 6,             // Cubic QuickTime VR panoramas (5.02).
	// The 4.1.2 overlay of wired actions: the idle actions that the media queue and the movie task run, the key, move and
	// load events, and the 25 actions that 3.0 does not have. The engine of wired actions is in 3.0 too, so this bit does
	// not say whether a movie has it.
	kCapWiredActions = 1 << 7,
	kCapAviImport = 1 << 8,           // The importer that opens AVI files (4.1.2); 3.0 refuses them.
	kCapIndeo3Codec = 1 << 9,         // The Indeo 3 decompressor (4.1.2); 3.0 has none.
	kCapMovieMedia = 1 << 10          // The media handler of movies in a track (4.1.2); 3.0 has none.
};

/**
 * The capabilities of a runtime: a bit set derived from the version once.
 *
 * QuickTime 4.1.2 and 5.02 are overlays on QuickTime 3.0 (the same functions
 * with more branches), so the engine is one and this set tells which overlay
 * applies. 3.0 has no bit set; 4.1.2 has the bits of the queues and the
 * actions; 5.02 has all of them. Numeric and boolean differences are not here
 * but in a comparison of the release where the code needs one.
 */
class ModernCapabilities {
public:
	ModernCapabilities() : _bits(0), _version(QuickTime::kVersion3_0) {}

	static ModernCapabilities forVersion(QuickTime::Version version);

	bool has(Capability capability) const { return (_bits & capability) != 0; }

	/** All the bits, for logging and for tests. */
	uint32 bits() const { return _bits; }

	/**
	 * The release that the set was built for, for the code that differs
	 * between 3.0 and 4.1.2 in a detail.
	 */
	QuickTime::Version version() const { return _version; }

private:
	uint32 _bits;
	QuickTime::Version _version;
};

} // End of namespace QuickTimeModern

#endif
