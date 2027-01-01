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

#ifndef VIDEO_QUICKTIME_VR_SOURCE_H
#define VIDEO_QUICKTIME_VR_SOURCE_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/common/atoms.h"

namespace QuickTimeVr {

/** The file formats of QuickTime VR that a movie can hold. */
enum MovieFormat {
	kFormatNone,       // Not a QuickTime VR movie.
	kFormatVr2,        // A 'qtvr' track with the nodes, 'pano' and 'obje' tracks, and image tracks.
	kFormatPanorama1,  // The first format: a track of the 'STpn' handler and the tiles in video tracks.
	kFormatObject1     // The first format: video frames and a 'NAVG' atom in the user data of the movie.
};

/**
 * Tell which format of QuickTime VR a movie has. A 'qtvr' track wins over an
 * 'STpn' track, which wins over the user data of an object; a movie of the
 * first format that is named an object by its 'ctyp' atom ('stna') but has no
 * video track is not one.
 */
MovieFormat detectFormat(const QuickTime::MovieInfo &info);

/**
 * The first item of the user data of a movie with a type, or 0.
 *
 * @param type  The four character type of the item.
 */
const QuickTime::UserDataItem *findUserData(const QuickTime::MovieInfo &info, QuickTime::OSType type);

/**
 * The time of the media of a track that shows at a movie time, through the
 * edits of the track. The last instant of the media answers for any time after
 * its end.
 *
 * @param movieTime  In the time scale of the movie.
 * @return the time in the time scale of the media, -1 when no edit of the track
 *         shows the time
 */
QuickTime::TimeValue movieTimeToMediaTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue movieTime);

/**
 * The first movie time at which a time of the media of a track shows.
 *
 * @param mediaTime  In the time scale of the media.
 * @return the time in the time scale of the movie, -1 when no edit shows it
 */
QuickTime::TimeValue mediaTimeToMovieTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue mediaTime);

/**
 * The sample of a track that shows at a movie time.
 *
 * @param movieTime  In the time scale of the movie.
 * @param sample     Receives the sample, counted from 0.
 * @return false when no edit of the track shows the time or the track has no
 *         samples
 */
bool sampleAtMovieTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue movieTime, uint32 &sample);

/**
 * The next time at which a sample of a track starts to show, from a movie time on: a sample that starts at the
 * time counts.
 *
 * @param from      In the time scale of the movie.
 * @param duration  Receives how long the sample shows, in the time scale of the movie.
 * @return the time in the time scale of the movie, -1 when no sample starts from then on
 */
QuickTime::TimeValue nextSampleMovieTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue from, QuickTime::TimeValue &duration);

/**
 * The movie times at which the sync samples of a track start to show, in the
 * order of the samples. A sample that no edit shows is left out.
 *
 * @param times  Receives the times in the time scale of the movie.
 */
void syncSampleMovieTimes(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, Common::Array<QuickTime::TimeValue> &times);

/**
 * What the QuickTime VR code reads of a movie: the parsed tables and the bytes
 * of the samples. The engines make one over their own way of reading data; the
 * VR code never opens a file.
 */
class MovieSource {
public:
	virtual ~MovieSource() {}

	/** The parsed movie. It outlives the source. */
	virtual const QuickTime::MovieInfo &info() const = 0;

	/**
	 * Read the bytes of a sample.
	 *
	 * @param track   A track of info().
	 * @param sample  The sample, counted from 0.
	 * @return false when the sample does not exist or cannot be read
	 */
	virtual bool readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) = 0;

	/**
	 * The track with a media type.
	 *
	 * @param mediaType  The handler sub type: 'qtvr', 'pano', 'obje', 'vide'...
	 * @param nth        Which of the tracks of that type, counted from 0.
	 * @return the track, 0 when there is none
	 */
	const QuickTime::TrackInfo *findTrack(QuickTime::OSType mediaType, uint nth = 0) const;

	/**
	 * The track that another track refers to.
	 *
	 * @param from           The track that holds the reference.
	 * @param referenceType  The kind: 'imgt' for the image, 'hott' for the hot
	 *                       spot image, 'pano', 'obje'.
	 * @param index          Which of the references of that kind, counted from 1
	 *                       as the samples of the original count them.
	 * @return the track, 0 when there is no such reference
	 */
	const QuickTime::TrackInfo *referencedTrack(const QuickTime::TrackInfo &from, QuickTime::OSType referenceType, uint32 index) const;
};

/**
 * A source over a stream that holds the data of the movie itself. Tracks whose
 * data is in another file cannot be read.
 */
class StreamMovieSource : public MovieSource {
public:
	/**
	 * @param info    The parsed movie; it must outlive the source.
	 * @param stream  The movie file; it stays owned by the caller.
	 */
	StreamMovieSource(const QuickTime::MovieInfo &info, Common::SeekableReadStream *stream);

	const QuickTime::MovieInfo &info() const override { return _info; }
	bool readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) override;

private:
	const QuickTime::MovieInfo &_info;
	Common::SeekableReadStream *_stream;
};

} // End of namespace QuickTimeVr

#endif
