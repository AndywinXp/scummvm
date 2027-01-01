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

#include "video/quicktime/modern/vr_source.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"

namespace QuickTimeModern {

VrMovieSource::VrMovieSource(ModernMovie &movie) : _movie(movie) {
}

const QuickTime::MovieInfo &VrMovieSource::info() const {
	return _movie.info();
}

bool VrMovieSource::readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) {
	ModernTrack *found = _movie.trackById(track.id);
	SampleSource *samples = found ? found->media().samples() : nullptr;
	if (!samples)
		return false;

	return samples->read(sample, data) == QuickTime::kNoErr;
}

} // End of namespace QuickTimeModern
