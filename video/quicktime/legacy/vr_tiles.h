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

#ifndef VIDEO_QUICKTIME_LEGACY_VR_TILES_H
#define VIDEO_QUICKTIME_LEGACY_VR_TILES_H

#include "common/array.h"
#include "common/stream.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/vr/tiles.h"

namespace QuickTimeLegacy {

class LegacyRuntime;

/**
 * Decodes the tiles of the image tracks of a movie with the video player of the
 * legacy engine, as the engine does for the frames of any movie, so that a tile
 * has the pixels that a frame of the same track has on a display of the depth
 * that the tile is wanted in.
 *
 * Every track and depth that is asked for has a player of its own, which draws
 * into a picture of the size of the track. A tile of indices is the picture of
 * a display with the palette of the movie: the indices of the data as they are.
 */
class VrTileDecoder : public QuickTimeVr::TileDecoder {
public:
	/**
	 * @param runtime  The runtime of the movie, whose decompressors the players
	 *                 use.
	 * @param info     The parsed movie; it must outlive the decoder.
	 * @param stream   The data of the movie; it must outlive the decoder.
	 */
	VrTileDecoder(LegacyRuntime &runtime, const QuickTime::MovieInfo &info, Common::SeekableReadStream *stream);
	~VrTileDecoder() override;

	bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override;

private:
	class Run;

	Run *runFor(const QuickTime::TrackInfo &track, uint depth);

	LegacyRuntime &_runtime;
	const QuickTime::MovieInfo &_info;
	Common::SeekableReadStream *_stream;
	Common::Array<Run *> _runs;
};

} // End of namespace QuickTimeLegacy

#endif
