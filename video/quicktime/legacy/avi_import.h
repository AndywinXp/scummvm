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

#ifndef VIDEO_QUICKTIME_LEGACY_AVI_IMPORT_H
#define VIDEO_QUICKTIME_LEGACY_AVI_IMPORT_H

#include "video/quicktime/common/importer.h"

namespace QuickTimeLegacy {

/**
 * The AVI importer of QuickTime 2.01 and 2.12: the movie that those releases
 * make of an AVI file, in the form that their engine reads.
 *
 * The file must have an index (the flag in its main header and an 'idx1'
 * chunk) and at least a video stream or a sound stream; a file that lacks
 * what the importer needs is refused as an invalid movie. The movie has the
 * time scale 600, the box of the main header and the volume and rate of a new
 * movie. Of the streams the last video one and the last sound one are used:
 * the frames of the video are the entries of the index whose tag names the
 * stream, each lasting as the frame time of the main header says; the
 * description of the video takes the code of its decompressor from the header
 * of the stream, in lower case. The sound is played as it is, in the number of
 * channels and bits that the wave format gives and at its sample rate,
 * whatever the format says: a format of 4 bits has no frame to play.
 *
 * The two releases that import AVI files differ in the sound of the movie and in its duration.
 */
class AviImporter : public QuickTime::MovieImporter {
public:
	AviImporter(QuickTime::Version version);

	const char *name() const override { return "AVI"; }

	/** The file starts as the RIFF form of an AVI file. */
	bool recognizes(Common::SeekableReadStream *stream) override;

	QuickTime::ComponentResult import(Common::SeekableReadStream *stream, QuickTime::MovieInfo &info) override;

private:
	QuickTime::Version _version;
};

/**
 * The importer that a release has; the caller owns it.
 *
 * @return the importer, or 0 for the release that does not import AVI files
 */
QuickTime::MovieImporter *createAviImporter(QuickTime::Version version);

} // End of namespace QuickTimeLegacy

#endif
