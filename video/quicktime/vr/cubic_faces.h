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

#ifndef VIDEO_QUICKTIME_VR_CUBIC_FACES_H
#define VIDEO_QUICKTIME_VR_CUBIC_FACES_H

#include "common/array.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/vr/cubic_math.h"
#include "video/quicktime/vr/cubic_raster.h"
#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

/**
 * The pictures of the faces of a cube, with the matrix of each that puts it in
 * front of the camera. Every face is one sample of an image track and has the
 * layout of the display it is drawn for, or one byte of hot spot id for a
 * picture of hot spots.
 */
class CubicFaceSet {
public:
	CubicFaceSet();

	/**
	 * Decode the faces. A face that cannot be decoded gets the picture that
	 * stands for a missing one: a grid for a picture, nothing for hot spots.
	 *
	 * @param set           The image track and the sample of the first face;
	 *                      the other faces follow it.
	 * @param format        The format of the pictures; CLUT8 for hot spots.
	 * @param orientations  The orientation of every face; the faces that it
	 *                      does not cover have the default orientations.
	 * @return false when no face could be decoded
	 */
	bool load(TileDecoder &decoder, const TileSetInfo &set, uint count, const Graphics::PixelFormat &format, const Common::Array<CubicFace> &orientations);

	bool isEmpty() const { return _faces.empty(); }
	uint count() const { return _faces.size(); }
	PixelKind kind() const { return _kind; }

	int width(uint face) const { return _faces[face].width; }
	int height(uint face) const { return _faces[face].height; }

	/** The pixel of a face, a hot spot id for a picture of hot spots. */
	byte pixelAt(uint face, int x, int y) const;

	/**
	 * The projection of every face for a camera.
	 *
	 * @param view    The matrix of the camera.
	 * @param result  Receives the matrix of every face.
	 */
	void projections(const CubicMatrix &view, Common::Array<CubicMatrix> &result) const;

	/** The pictures of the faces as the drawing reads them. */
	void textures(Common::Array<CubicTexture> &result) const;

private:
	struct Face {
		Common::Array<byte> pixels;  // One row and one column more than the picture, which are zero.
		int width;
		int height;
		int rowBytes;
		CubicMatrix inverse;         // From a pixel of the picture to the face.

		Face() : width(0), height(0), rowBytes(0) {}
	};

	Common::Array<Face> _faces;
	PixelKind _kind;
	bool _hotSpots;

	static void drawPlaceholder(Face &face, const Graphics::PixelFormat &format);
	static void store(Face &face, const Graphics::ManagedSurface &picture, int bytes);
};

} // End of namespace QuickTimeVr

#endif
