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

#ifndef VIDEO_QUICKTIME_VR_CUBIC_H
#define VIDEO_QUICKTIME_VR_CUBIC_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/view.h"
#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

/**
 * The view of a cubic panorama (5.02): six faces, each a picture, seen through a
 * camera that looks anywhere (pan and tilt, no roll) with a field of view.
 *
 * Every face is projected into the picture by a matrix; the polygons are cut to
 * the picture, scan converted in 16.16 and sampled with the nearest pixel or
 * with a bilinear blend by the quality. A cube has no pan range to speak of and
 * no conversion between points and angles: those calls keep the answer
 * kErrUnimplemented of the base class, as the original's do.
 */
class CubicView : public NodeView {
public:
	/**
	 * @param node    The node as the world loaded it; its panorama sample holds
	 *                the faces.
	 */
	CubicView(QuickTime::Version version, const NodeData &node);
	~CubicView() override;

	/**
	 * Decode the face pictures, one sample of the image track for each face.
	 *
	 * @param format   The pixel format of the surfaces that draw() is given.
	 * @return false when a face cannot be decoded
	 */
	bool load(TileDecoder &decoder, const Graphics::PixelFormat &format);

	/**
	 * Find the face and the pixel of it that a point of the picture shows. The
	 * hot spot pictures are read through it.
	 *
	 * @param point      In the coordinates of the picture.
	 * @param face       Receives the number of the face.
	 * @param facePoint  Receives the pixel of the face.
	 * @return false when the point shows no face
	 */
	bool projectToFace(const Common::Point &point, uint &face, Common::Point &facePoint) const;

	QuickTime::OSType type() const override { return kNodePanorama; }
	void resetToDefaults() override;
	ViewState viewState() const override { return _state; }

private:
	QuickTime::Version _version;
	PanoramaSample _sample;
	ViewState _state;
	Common::Array<TileCanvas> _faces;
};

} // End of namespace QuickTimeVr

#endif
