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

#ifndef VIDEO_QUICKTIME_MODERN_VR_HOTSPOTS_H
#define VIDEO_QUICKTIME_MODERN_VR_HOTSPOTS_H

#include "common/rect.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"

namespace QuickTimeModern {

class ModernMovie;
class ModernTrack;

/**
 * The hot spots of an object: a track of pictures whose pixels are the ids of the hot spots.
 *
 * The track is not enabled in the file. The original draws it into a picture of 8 bits that covers the
 * box of the movie, with the matrix and the clip of the image track, so that it lies over the image
 * however the view is zoomed and moved, and reads the id of a hot spot from the pixel under the
 * pointer. This draws the picture the same way when it is asked for an id and what it drew is out of
 * date: the movie has another time, or the image track another matrix or clip.
 */
class VrObjectHotSpots {
public:
	/**
	 * @param movie  The movie that holds the tracks; it must outlive this object.
	 */
	explicit VrObjectHotSpots(ModernMovie &movie);

	/**
	 * The id of the hot spot at a point.
	 *
	 * @param hotSpotTrackId  The track of the hot spot pictures.
	 * @param imageTrackId    The image track whose matrix and clip the pictures take.
	 * @param point           In the coordinates of the movie.
	 * @return the id, 0 when no hot spot is there
	 */
	uint32 idAt(uint32 hotSpotTrackId, uint32 imageTrackId, const Common::Point &point);

private:
	/** What the picture was drawn from. */
	struct Source {
		int32 sample;
		QuickTime::Matrix imageMatrix;
		QuickTime::Matrix movieMatrix;
		bool hasClip;
		QuickTime::Region clip;
		Common::Rect box;

		Source() : sample(-1), hasClip(false) {
			QuickTime::matrixIdentity(imageMatrix);
			QuickTime::matrixIdentity(movieMatrix);
		}
	};

	bool isCurrent(const ModernTrack &hotSpots, int32 sample, const ModernTrack &image, const Common::Rect &box) const;
	bool refresh(ModernTrack &hotSpots, const ModernTrack &image);
	void draw(ModernTrack &hotSpots, const Source &source);

	ModernMovie &_movie;
	Graphics::ManagedSurface _picture;
	Source _drawn;
	uint32 _drawnTrackId;
	bool _valid;
};

} // End of namespace QuickTimeModern

#endif
