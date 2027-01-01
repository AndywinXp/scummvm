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

#include "video/quicktime/vr/cubic.h"

namespace QuickTimeVr {

CubicView::CubicView(QuickTime::Version version, const NodeData &node) : _version(version), _sample(node.panorama) {
	resetToDefaults();
}

CubicView::~CubicView() {
}

bool CubicView::load(TileDecoder &decoder, const Graphics::PixelFormat &format) {
	PixelKind kind = pixelKindOf(format);
	if (kind == kPixelNone || _version < QuickTime::kVersion5_02 || !_sample.cubic)
		return false;

	// Every face is one tile of the image track; the faces are decoded here by the cubic package.
	_faces.clear();
	return false;
}

bool CubicView::projectToFace(const Common::Point &point, uint &face, Common::Point &facePoint) const {
	return false;
}

void CubicView::resetToDefaults() {
	_state.pan = _sample.defaultPan;
	_state.tilt = _sample.defaultTilt;
	_state.fieldOfView = _sample.defaultFieldOfView;
}

} // End of namespace QuickTimeVr
