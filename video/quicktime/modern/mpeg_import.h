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

#ifndef VIDEO_QUICKTIME_MODERN_MPEG_IMPORT_H
#define VIDEO_QUICKTIME_MODERN_MPEG_IMPORT_H

#include "video/quicktime/common/importer.h"
#include "video/quicktime/common/mpeg.h"

namespace QuickTimeModern {

/**
 * The media type of a track that holds a system stream: video and sound
 * together.
 */
static const QuickTime::OSType kMpegSystemMediaType = MKTAG('M', 'P', 'E', 'G');

/**
 * The media types of a track that holds a video stream and one that holds an
 * audio stream.
 */
static const QuickTime::OSType kMpegVideoMediaType = MKTAG('m', '1', 'v', ' ');
static const QuickTime::OSType kMpegAudioMediaType = MKTAG('m', '1', 'a', ' ');

/**
 * The format of the sample description of a track that holds a system
 * stream, a video stream and an audio stream. The description is that format
 * and an atom container with a 'time' atom: the first and the last time of the
 * stream on the clock of 90 kHz and its flags and data rate, as numbers of 32
 * bits (the times of 64 bits, the high half first) in the order of a file.
 */
static const QuickTime::OSType kMpegSystemDescriptionFormat = MKTAG('m', '1', 's', ' ');
static const QuickTime::OSType kMpegVideoDescriptionFormat = MKTAG('m', '1', 'v', ' ');
static const QuickTime::OSType kMpegAudioDescriptionFormat = MKTAG('m', '1', 'a', ' ');

/**
 * The MPEG importer of QuickTime 5.02, which makes a movie of an MPEG-1 file.
 *
 * The file is a system stream, a video stream or an audio stream of layer I or
 * II. The movie has the time scale 600 and a single track. Its media is the
 * whole stream as one sample, on the clock of 90 kHz: the media type is 'MPEG' for
 * a system stream, 'm1v ' for a video stream and 'm1a ' for an audio stream. The
 * duration is the time from the earliest to the latest time of anything in the
 * stream, counted to the start of the last picture or frame; the box of the
 * movie is the size of the pictures with the shape of their pixels taken into
 * account. Streams of MPEG-2 are refused.
 *
 * Playing the media is the business of the MPEG media handler, which finds the
 * pictures and the sound in the stream again; the importer only measures it.
 */
class MpegImporter : public QuickTime::MovieImporter {
public:
	const char *name() const override { return "MPEG"; }

	/**
	 * The file starts as a stream of MPEG audio or video, or as a system
	 * stream.
	 */
	bool recognizes(Common::SeekableReadStream *stream) override;

	QuickTime::ComponentResult import(Common::SeekableReadStream *stream, QuickTime::MovieInfo &info) override;
};

/** The importer that a release has; the caller owns it. */
QuickTime::MovieImporter *createMpegImporter(QuickTime::Version version);

/**
 * The size of the picture of a stream: the size that its header gives it, changed
 * for the pixels that are not square.
 */
void mpegPictureSize(const QuickTime::MpegSequenceHeader &header, int32 &width, int32 &height);

} // End of namespace QuickTimeModern

#endif
