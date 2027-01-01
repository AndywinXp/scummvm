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

#ifndef VIDEO_QUICKTIME_MODERN_VR_SOURCE_H
#define VIDEO_QUICKTIME_MODERN_VR_SOURCE_H

#include "video/quicktime/vr/source.h"

namespace QuickTimeModern {

class ModernMovie;

/**
 * What the QuickTime VR code reads of a movie of the modern engine: the parsed
 * tables of the movie, and the bytes of the samples of its tracks.
 *
 * A sample is read through the data of its track like the samples of every
 * other media, so a track whose data lies in another file reads as well as one
 * whose data is in the movie.
 */
class VrMovieSource : public QuickTimeVr::MovieSource {
public:
	/**
	 * @param movie  The movie; it must outlive the source.
	 */
	explicit VrMovieSource(ModernMovie &movie);

	const QuickTime::MovieInfo &info() const override;
	bool readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) override;

private:
	ModernMovie &_movie;
};

} // End of namespace QuickTimeModern

#endif
