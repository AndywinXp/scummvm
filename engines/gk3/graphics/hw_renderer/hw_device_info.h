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

#ifndef GK3_GRAPHICS_HW_RENDERER_HW_DEVICE_INFO_H
#define GK3_GRAPHICS_HW_RENDERER_HW_DEVICE_INFO_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_caps.h"

namespace Gk3 {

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

} // End of namespace Gk3

#endif // GK3_GRAPHICS_HW_RENDERER_HW_DEVICE_INFO_H
