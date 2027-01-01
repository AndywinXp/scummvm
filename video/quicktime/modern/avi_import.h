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

#ifndef VIDEO_QUICKTIME_MODERN_AVI_IMPORT_H
#define VIDEO_QUICKTIME_MODERN_AVI_IMPORT_H

#include "video/quicktime/common/importer.h"

namespace QuickTimeModern {

/**
 * The AVI importer of QuickTime 4.1.2 and 5.02, which makes a movie of the
 * streams of an AVI file.
 *
 * The movie has the time scale 600. Of the streams of the file the importer
 * takes the first one of video and the first one of audio; each becomes a
 * track whose media refers to the chunks of the file: a video sample is a
 * chunk of the stream, an audio sample is one frame of the sound. The
 * sample references come from the 'idx1' index, or from the indexes of the
 * streams of the OpenDML extension when the headers carry them in the form
 * that the release reads, or from a walk through the chunks of the movie list
 * when the file has no index. Frames of no size that the index lists after a
 * frame prolong that frame. A track whose media is empty is not made.
 *
 * The video media has the time scale 600 or 2997 when the frame time of the
 * file is a whole number of ticks of it, and microseconds otherwise (scaled
 * down for a very long movie); the sound media has the sample rate. The codec
 * of a video stream is the four character code of the bitmap header, or the
 * code that the registered decompressors name for it. The sound formats are
 * described as QuickTime does: PCM, a-law and u-law, and the formats of the
 * Windows codecs by the code 'ms' followed by their number.
 *
 * 4.1.2 and 5.02 differ in how the streams are numbered, in the frame rate and
 * in the index. Streams of digital video that carry video and audio in the same
 * chunks are not imported.
 */
class AviImporter : public QuickTime::MovieImporter {
public:
	explicit AviImporter(QuickTime::Version version);

	const char *name() const override { return "AVI"; }

	/** The file starts as the RIFF form of an AVI file. */
	bool recognizes(Common::SeekableReadStream *stream) override;

	QuickTime::ComponentResult import(Common::SeekableReadStream *stream, QuickTime::MovieInfo &info) override;

private:
	QuickTime::Version _version;
};

/** The importer that a release has; the caller owns it. */
QuickTime::MovieImporter *createAviImporter(QuickTime::Version version);

} // End of namespace QuickTimeModern

#endif
