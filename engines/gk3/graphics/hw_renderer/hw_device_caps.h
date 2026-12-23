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

#ifndef GK3_GRAPHICS_HW_RENDERER_HW_DEVICE_CAPS_H
#define GK3_GRAPHICS_HW_RENDERER_HW_DEVICE_CAPS_H

#include "common/scummsys.h"

namespace Gk3 {

class HwShaderTest {
public:
	bool supported;
	uint32 renderStates[48];
};

class HwDeviceCaps {
public:
	HwDeviceCaps();

	bool squareTexturesOnly;
	bool srcBlendDestColor;
	bool destBlendSrcColor;
	bool colorBlendingSupported;
	bool alphaBlendingSupported;
	bool mustBlendAlpha;
	int32 maxTextureBlendStages;
	bool separateStageMemoryRequired;
	bool mipMappingSupported;
	int32 textureCoordinateCount;
	int32 maxTextureWidth;
	int32 maxTextureHeight;
	int32 minTextureWidth;
	int32 minTextureHeight;
	float mipMapLodBias;
	float extentsAdjust;
	bool trilinearFilteringSupported;
	int32 anisotropyLevel;
	bool allowZAccess;
	bool allowTripleBuffering;
	float defaultGamma;
	bool preferSoftwareRenderer;
	bool canBlendAtAll;
	bool forceColorKey;
	HwShaderTest shaders[6];
	bool hardwareStretchBlitVideo;
	bool hardwareStretchBlitSystem;
	int32 frameBufferMBsHardware;
	int32 frameBufferMBsSoftware;
	bool defaultIncRendering;
	bool allowModelShadows;
};

enum HwShaderIndex {
	kShaderDiffuse = 0,
	kShaderTex = 1,
	kShaderTexModDiffuse = 2,
	kShaderTexMod2xDiffuse = 3,
	kShaderTexModTex = 4,
	kShaderTexMod2xTex = 5
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_HW_RENDERER_HW_DEVICE_CAPS_H
