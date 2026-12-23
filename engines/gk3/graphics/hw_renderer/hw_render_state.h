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

#ifndef GK3_GRAPHICS_HW_RENDERER_HW_RENDER_STATE_H
#define GK3_GRAPHICS_HW_RENDERER_HW_RENDER_STATE_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/graphics/g_vertex.h"

namespace Gk3 {

enum HwBlendFactor {
	kHwBlendZero = 1,
	kHwBlendOne = 2,
	kHwBlendSrcColor = 3,
	kHwBlendSrcAlpha = 5,
	kHwBlendInvSrcAlpha = 6,
	kHwBlendDestColor = 9
};

enum HwCullMode {
	kHwCullNone = 1,
	kHwCullCounterClockwise = 3
};

enum HwTextureOp {
	kHwTextureOpDisable = 1
};

enum HwTextureAddress {
	kHwAddressClamp = 3
};

enum HwTextureFilter {
	kHwFilterPoint = 1,
	kHwFilterLinear = 2
};

class HwVertexArray : public Common::Array<GVertex> {
public:
	uint32 getCapacity() const {
		return _capacity;
	}
};

class HwIndexArray : public Common::Array<uint16> {
public:
	uint32 getCapacity() const {
		return _capacity;
	}
};

class HwSurfaceList : public Common::Array<uint32> {
public:
	uint32 getCapacity() const {
		return _capacity;
	}
};

struct HwRenderState {
	HwRenderState() : visitStamp(0), presentsComposite(false) {}

	HwVertexArray meshVertices;
	HwVertexArray clipVertices;
	HwIndexArray clipIndices;
	HwSurfaceList visibleSurfaces;
	uint32 visitStamp;
	bool presentsComposite;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_HW_RENDERER_HW_RENDER_STATE_H
