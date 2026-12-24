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

#ifndef GK3_GRAPHICS_HW_RENDERER_HW_TYPES_H
#define GK3_GRAPHICS_HW_RENDERER_HW_TYPES_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/graphics/geometry_support.h"
#include "gk3/graphics/hw_renderer/hw_device.h"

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

struct HardwareOverrideField {
	const char *name;
	uint32 offset;
	int32 type;
	uint32 mask;
};

enum HwBackendKind {
	kHwBackendNone = 0,
	kHwBackendTinyGL = 1,
	kHwBackendOpenGL = 2
};

class HwDeviceInfo {
public:
	explicit HwDeviceInfo(HwDevice *hwDevice);

	void validateShaders();
	void testShader(int32 index);
	void setTextureStageFilters(int32 stage, bool filtered);
	void applyDriverOverrides();
	void initTextureStageStates();
	void resetPendingTextureStageStates();
	void flushTextureStageStates();
	void setDefaultTextureStageState(int32 stage, int32 type, uint32 value);
	int32 setTextureStageState(int32 stage, int32 type, uint32 value);
	int32 setRenderState(uint32 state, uint32 value);

	static void checkResult(int32 result, bool fatal);
	static uint32 floatToDword(float value);

	static const HardwareOverrideField *findHardwareOverrideField(const char *name);
	static bool matchAdapterPattern(const int32 *adapterId, const char *pattern);
	static void applyHardwareOverrides(HwDeviceCaps *caps, bool verbose);
	static void applyOverrideFile(const int32 *adapterId, HwDeviceCaps *caps, const char *fileName, bool verbose);

	HwDeviceCaps caps;
	HwDevice *device;
	Common::Array<uint32> renderStateCache;
	uint32 appliedStageStates[48];
	uint32 pendingStageStates[48];
	uint32 defaultStageStates[48];
};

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

struct HwTextureImage {
	const byte *pixels = nullptr;
	int32 width = 0;
	int32 height = 0;
	int32 pitch = 0;
};

class HwTexture {
public:
	virtual ~HwTexture() {}

	virtual void markDirty() = 0;
	virtual void setFilter(bool filtered) = 0;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_HW_RENDERER_HW_TYPES_H
