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

#ifndef VIDEO_QUICKTIME_VR_PANORAMA_H
#define VIDEO_QUICKTIME_VR_PANORAMA_H

#include "common/ptr.h"

#include "video/quicktime/vr/panorama_model.h"
#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/view.h"
#include "video/quicktime/vr/warp.h"
#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

/**
 * The view of a cylindrical panorama of the second file format, in the
 * releases 3.0, 4.1.2 and 5.02: the limits and constraints of the pan, tilt and
 * field of view, the projection between points and angles, the hot spot picture,
 * and the packet that goes to the warp.
 *
 * The releases differ in how the limits are derived, in the layout of the canvas
 * and in the warp; the view compares the release for those and works the same way
 * otherwise.
 *
 * A view is made from a node, given a size, and set up: setUp() works out the
 * scales and the limits and puts the view at the start of the node, as the
 * original did when it entered a node. load() decodes the images and sets up.
 * The angle that a caller sets before that is kept and applied then in the
 * place of the default of the node.
 */
class PanoramaView : public NodeView {
public:
	/**
	 * @param node    The node as the world loaded it.
	 */
	PanoramaView(QuickTime::Version version, const NodeData &node);
	~PanoramaView() override;

	/**
	 * Decode the images of the node: the scene and, when the node has them, the
	 * hot spot pictures. The warp of the release is made here.
	 *
	 * @param format   The pixel format of the surfaces that draw() is given.
	 * @return false when the scene cannot be decoded
	 */
	bool load(TileDecoder &decoder, const Graphics::PixelFormat &format);

	/**
	 * Fill the packet that the warp reads, from the node and the view as they
	 * are now.
	 *
	 * @return false before load() succeeded
	 */
	bool buildPacket(PanoWarpPacket &packet) const;

	QuickTime::OSType type() const override { return kNodePanorama; }
	void setViewSize(int width, int height) override;
	void resetToDefaults() override;
	ViewState viewState() const override { return _state; }

	/**
	 * Work out the scales and the limits of the node and put the view where the
	 * node starts, or where the angles that were set before it say. load() calls
	 * it once the size of the picture is known; a caller that has no images (a
	 * test, a tool that only needs the angles) calls it by itself.
	 *
	 * @return false when the size or the geometry of the images is missing
	 */
	bool setUp();

	/** Whether setUp() has worked. */
	bool isSetUp() const { return _ready; }

	/**
	 * Go to the node with the view that a link asks for.
	 *
	 * The parts that the mask names are taken from @p view, the others from the
	 * node; the field of view, the tilt and the pan are set in that order, each
	 * inside the limits that the one before leaves.
	 *
	 * @param validMask  1 pan, 2 tilt, 4 field of view.
	 * @param view       The view that the link gives, in radians.
	 */
	void enterNode(uint32 validMask, const ViewState &view);

	int32 setPan(float pan) override;
	int32 setTilt(float tilt) override;
	int32 setFieldOfView(float fieldOfView) override;
	int32 getLimits(ViewKind kind, float &minimum, float &maximum) const override;
	int32 getConstraints(ViewKind kind, float &minimum, float &maximum) const override;
	int32 setConstraints(ViewKind kind, float minimum, float maximum) override;
	int32 wrapAndConstrain(ViewKind kind, float value, float &result) const override;
	uint32 constraintStatus() const override;
	bool pointToAngles(const Common::Point &point, float &pan, float &tilt) const override;
	bool anglesToPoint(float pan, float tilt, Common::Point &point) const override;
	uint32 hotSpotAt(const Common::Point &point) override;
	void visibleHotSpots(Common::Array<uint32> &ids) override;
	bool hotSpotRegion(uint32 id, QuickTime::Region &region) override;
	void setImaging(ImagingMode mode, ImagingProperty property, uint32 value) override;
	bool needsDraw() const override { return _dirty; }
	bool draw(Graphics::ManagedSurface &target, const Common::Rect &area, ImagingMode mode) override;

	/**
	 * Where a direction is in the unrolled panorama, in pixels of the stored image
	 * and not of the picture.
	 *
	 * @return false before setUp()
	 */
	bool anglesToCoord(float pan, float tilt, float &x, float &y) const;

	/**
	 * The direction of a position in the unrolled panorama: the opposite of
	 * anglesToCoord().
	 *
	 * @return false before setUp()
	 */
	bool coordToAngles(float x, float y, float &pan, float &tilt) const;

	/** The view before the last call that moved each part of it. */
	ViewState previousViewState() const;

	/** The horizontal field of view of the picture, in radians. */
	float horizontalFieldOfView() const;

	/** The kind of correction in force: 0 none, 1 partial, 2 full. */
	int correction() const;

	/**
	 * The quality that the warp is given for a mode, after the raise of the
	 * release.
	 */
	uint32 imagingQuality(ImagingMode mode) const;

	/**
	 * The state of the view, for a caller that has to work with its numbers.
	 */
	const PanoramaModel *model() const { return _model.get(); }

private:
	struct ImagingSlot {
		int correction;
		uint32 quality;
		uint32 directDraw;
	};

	QuickTime::Version _version;
	PanoramaSample _sample;
	ViewState _state;
	int _width;
	int _height;
	bool _ready;
	bool _dirty;
	bool _hotDirty;
	uint32 _pendingMask;
	ViewState _pending;
	ImagingSlot _imaging[2];
	uint32 _quality;
	TileCanvas _scene;
	TileCanvas _hotSpots;
	Common::ScopedPtr<WarpEngine> _warp;
	Common::ScopedPtr<WarpEngine> _hotWarp;
	Common::ScopedPtr<PanoramaModel> _model;
	Common::ScopedPtr<PanoramaModel> _hotModel;
	Graphics::ManagedSurface _hotPicture;

	void sync();
	void touch();
	void applyImaging(ImagingMode mode);
	bool makeHotModel();
	bool renderHotPicture();
	void fillPacket(const PanoramaModel &model, const TileCanvas &canvas, const TileSetInfo &set, uint32 quality, PanoWarpPacket &packet) const;
	int32 stripExtentOf(const PanoramaModel &model, const TileCanvas &canvas, const TileSetInfo &set) const;
	int32 tryValue(ViewKind kind, float value, float &result);
	int32 statusFor(uint32 bits) const;
};

} // End of namespace QuickTimeVr

#endif
