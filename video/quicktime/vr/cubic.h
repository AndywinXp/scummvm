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

#include "video/quicktime/vr/cubic_camera.h"
#include "video/quicktime/vr/cubic_faces.h"
#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/view.h"
#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

/**
 * The view of a cubic panorama (5.02): six faces, each a picture, seen through a
 * camera that looks anywhere (pan and tilt, no roll) with a field of view.
 *
 * The view keeps the pan, the tilt and the field of view inside the limits
 * of the node, which the calls of the base class read and narrow. A cube
 * has no conversion between points and angles: pointToAngles() and
 * anglesToPoint() keep the answer of the base class.
 *
 * The camera is made when the node is entered, which is when the size of the
 * picture is first set; a view that is asked something before that answers for
 * the node as it starts. The faces are read by load(), and a node that has a
 * picture of hot spots has its own faces for it, seen through the same camera.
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
	 * Decode the face pictures, one sample of the image track for each face,
	 * and the faces of the hot spot picture when the node has one.
	 *
	 * A face that cannot be decoded shows a grid, and has no hot spot.
	 *
	 * @param format   The pixel format of the surfaces that draw() is given.
	 * @return false when no face can be decoded, or the release has no cubes, or
	 *         the format is one that the faces cannot be drawn in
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
	void setViewSize(int width, int height) override;
	void resetToDefaults() override;
	int32 setPan(float pan) override;
	int32 setTilt(float tilt) override;
	int32 setFieldOfView(float fieldOfView) override;
	ViewState viewState() const override { return _state; }
	int32 getLimits(ViewKind kind, float &minimum, float &maximum) const override;
	int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const override;
	int32 setConstraints(ViewKind kind, float minimum, float maximum) override;
	int32 wrapAndConstrain(ViewKind kind, float value, float &result) const override;
	uint32 constraintStatus() const override { return _limitFlags; }
	uint32 hotSpotAt(const Common::Point &point) override;
	void visibleHotSpots(Common::Array<uint32> &ids) override;
	bool hotSpotRegion(uint32 id, QuickTime::Region &region) override;
	void setImaging(ImagingMode mode, ImagingProperty property, uint32 value) override;
	bool needsDraw() const override { return _dirty; }
	const Graphics::PixelFormat *pictureFormat() const override { return &_pictureFormat; }
	bool draw(Graphics::ManagedSurface &target, const Common::Rect &area, ImagingMode mode) override;

private:
	QuickTime::Version _version;
	PanoramaSample _sample;
	ViewState _state;
	Common::ScopedPtr<CubicCamera> _camera;
	CubicFaceSet _faces;
	CubicFaceSet _hotSpotFaces;
	Common::Array<byte> _hotSpotPicture;  // The ids of the hot spots in the picture, made when they are asked for.
	bool _hotSpotPictureValid;
	int _width;
	int _height;
	bool _sizeKnown;
	bool _viewTouched;     // The view was set by a call, not by the node.
	uint32 _limitFlags;    // The limits that the last calls had to enforce, as ConstraintBits.
	uint32 _staticQuality;
	uint32 _motionQuality;
	bool _dirty;
	Graphics::PixelFormat _pictureFormat;

	void activate();
	void ensureActive();
	void applyDefaults();
	void mirror();
	void viewMatrix(CubicMatrix &matrix) const;
	bool projectInto(const CubicFaceSet &faces, const Common::Point &point, uint &face, Common::Point &facePoint) const;
	void makeHotSpotPicture();
	void setPanRange(float panMin, float panMax);
	void setTiltRange(float tiltMin, float tiltMax);
	void setPanLimits(float panMin, float panMax);
};

} // End of namespace QuickTimeVr

#endif
