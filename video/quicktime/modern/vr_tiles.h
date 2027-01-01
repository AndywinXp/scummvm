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

#ifndef VIDEO_QUICKTIME_MODERN_VR_TILES_H
#define VIDEO_QUICKTIME_MODERN_VR_TILES_H

#include "common/array.h"
#include "common/ptr.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/vr/tiles.h"

namespace QuickTimeModern {

class ModernMovie;

/**
 * Decodes the tiles of the image tracks of a movie with the image compression
 * manager of the engine, so that a tile has the pixels that the frame of the
 * same track would have.
 *
 * A tile is one sample of a track. It is decoded into a picture of the pixel
 * format that is asked for, with the plain copy, as the original did when it
 * built the picture of a node. A sample that is not a key frame is decoded from
 * the key frame before it. A picture of indices (the hot spot images) is made
 * with the colour table of the description, which the codec writes as it is.
 */
class VrTileDecoder : public QuickTimeVr::TileDecoder {
public:
	/**
	 * @param movie  The movie that holds the tracks; it must outlive the
	 *               decoder.
	 */
	explicit VrTileDecoder(ModernMovie &movie);
	~VrTileDecoder() override;

	bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override;

private:
	/** A sequence of the manager, and the picture that it draws into. */
	struct Slot {
		uint32 trackId;
		uint32 descriptionId;
		Graphics::PixelFormat format;
		Graphics::ManagedSurface picture;
		DescriptionPalette palette;
		Common::ScopedPtr<DecompressionSequence> sequence;

		Slot() : trackId(0), descriptionId(0) {}
	};

	Slot *slotFor(uint32 trackId, uint32 descriptionId, const QuickTime::SampleDescription &description, const Graphics::PixelFormat &format);

	ModernMovie &_movie;
	Common::Array<Common::SharedPtr<Slot> > _slots;
};

} // End of namespace QuickTimeModern

#endif
