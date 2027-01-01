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

#include "video/quicktime/vr/panorama.h"

namespace QuickTimeVr {

PanoramaView::PanoramaView(QuickTime::Version version, const NodeData &node) : _version(version), _sample(node.panorama), _width(0), _height(0) {
	resetToDefaults();
}

PanoramaView::~PanoramaView() {
}

bool PanoramaView::load(TileDecoder &decoder, const Graphics::PixelFormat &format) {
	PixelKind kind = pixelKindOf(format);
	if (kind == kPixelNone)
		return false;

	const QuickTime::PanoramaWarp panoramaWarp = _version >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
			(_version >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
			(_version >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone));
	const QuickTime::CanvasLayout canvasLayout = _version >= QuickTime::kVersion4_12 ? QuickTime::kCanvasUpright : QuickTime::kCanvasRotated;

	_warp.reset(createWarpEngine(panoramaWarp, _version));
	if (!_scene.load(_sample.scene, kind, canvasLayout, decoder))
		return false;

	// The images of the hot spots are indexed whatever the display is.
	if (_sample.hotSpots.trackId)
		_hotSpots.load(_sample.hotSpots, kPixelIndexed8, canvasLayout, decoder);

	return true;
}

bool PanoramaView::buildPacket(PanoWarpPacket &packet) const {
	if (_scene.isEmpty())
		return false;

	packet = PanoWarpPacket();
	packet.canvas = _scene.pixels();
	packet.canvasRowBytes = _scene.rowBytes();
	packet.canvasKind = _scene.kind();
	packet.canvasExtentX = _scene.width();
	packet.canvasExtentY = _scene.height();
	packet.panRangeMin = _sample.minPan;
	packet.panRangeMax = _sample.maxPan;
	packet.pan = _state.pan;
	packet.tilt = _state.tilt;
	packet.halfFieldOfView = _state.fieldOfView * 0.5f;
	return true;
}

void PanoramaView::setViewSize(int width, int height) {
	_width = width;
	_height = height;
}

void PanoramaView::resetToDefaults() {
	_state.pan = _sample.defaultPan;
	_state.tilt = _sample.defaultTilt;
	_state.fieldOfView = _sample.defaultFieldOfView;
}

} // End of namespace QuickTimeVr
