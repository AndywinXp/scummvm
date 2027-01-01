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

private:
	QuickTime::Version _version;
	PanoramaSample _sample;
	ViewState _state;
	int _width;
	int _height;
	TileCanvas _scene;
	TileCanvas _hotSpots;
	Common::ScopedPtr<WarpEngine> _warp;
};

} // End of namespace QuickTimeVr

#endif
