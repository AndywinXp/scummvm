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

#include "common/config-manager.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "engines/util.h"
#include "graphics/pixelformat.h"
#include "graphics/renderer.h"

#include "gk3/gk3.h"
#include "gk3/config/g_config_file.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/soft_raster_state.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/graphics/hw_renderer/hw_render_state.h"
#include "gk3/host/registry.h"

namespace Gk3 {

#if defined(USE_TINYGL)
HwDevice *createHwDeviceTinyGL();
#endif

#if defined(USE_OPENGL_GAME)
HwDevice *createHwDeviceOpenGL();
#endif

enum HardwareOverrideType {
	kOverrideByte = 0,
	kOverrideWord = 1,
	kOverrideDword = 2,
	kOverrideBool = 3,
	kOverrideInt = 4,
	kOverrideFloat = 5,
	kOverrideMask = 6
};

static const uint32 kShadersOffset = offsetof(HwDeviceCaps, shaders);
static const uint32 kShaderSize = sizeof(HwShaderTest);

static const HardwareOverrideField kHardwareOverrideFields[35] = {
	{ "SquareTexturesOnly", offsetof(HwDeviceCaps, squareTexturesOnly), kOverrideBool, 0 },
	{ "SrcBlendDest", offsetof(HwDeviceCaps, srcBlendDestColor), kOverrideBool, 0 },
	{ "DestBlendSrc", offsetof(HwDeviceCaps, destBlendSrcColor), kOverrideBool, 0 },
	{ "CanBlendColor", offsetof(HwDeviceCaps, colorBlendingSupported), kOverrideBool, 0 },
	{ "CanBlendAlpha", offsetof(HwDeviceCaps, alphaBlendingSupported), kOverrideBool, 0 },
	{ "MustBlendAlpha", offsetof(HwDeviceCaps, mustBlendAlpha), kOverrideBool, 0 },
	{ "BlendStages", offsetof(HwDeviceCaps, maxTextureBlendStages), kOverrideDword, 0 },
	{ "SeparateStageMemory", offsetof(HwDeviceCaps, separateStageMemoryRequired), kOverrideBool, 0 },
	{ "CanMipmap", offsetof(HwDeviceCaps, mipMappingSupported), kOverrideBool, 0 },
	{ "CoordCount", offsetof(HwDeviceCaps, textureCoordinateCount), kOverrideDword, 0 },
	{ "MaxSizeX", offsetof(HwDeviceCaps, maxTextureWidth), kOverrideInt, 0 },
	{ "MaxSizeY", offsetof(HwDeviceCaps, maxTextureHeight), kOverrideInt, 0 },
	{ "MinSizeX", offsetof(HwDeviceCaps, minTextureWidth), kOverrideInt, 0 },
	{ "MinSizeY", offsetof(HwDeviceCaps, minTextureHeight), kOverrideInt, 0 },
	{ "MipLodBias", offsetof(HwDeviceCaps, mipMapLodBias), kOverrideFloat, 0 },
	{ "ExtentsAdjust", offsetof(HwDeviceCaps, extentsAdjust), kOverrideFloat, 0 },
	{ "TrilinearFilter", offsetof(HwDeviceCaps, trilinearFilteringSupported), kOverrideBool, 0 },
	{ "MaxAnisotropy", offsetof(HwDeviceCaps, anisotropyLevel), kOverrideInt, 0 },
	{ "AllowZAccess", offsetof(HwDeviceCaps, allowZAccess), kOverrideBool, 0 },
	{ "AllowTripleBuffering", offsetof(HwDeviceCaps, allowTripleBuffering), kOverrideBool, 0 },
	{ "DefaultGamma", offsetof(HwDeviceCaps, defaultGamma), kOverrideFloat, 0 },
	{ "DefaultSoftware", offsetof(HwDeviceCaps, preferSoftwareRenderer), kOverrideBool, 0 },
	{ "CanBlendAtAll", offsetof(HwDeviceCaps, canBlendAtAll), kOverrideBool, 0 },
	{ "ForceColorKey", offsetof(HwDeviceCaps, forceColorKey), kOverrideBool, 0 },
	{ "ShaderTex", kShadersOffset + kShaderSize * kShaderTex, kOverrideBool, 0 },
	{ "ShaderTexModDiffuse", kShadersOffset + kShaderSize * kShaderTexModDiffuse, kOverrideBool, 0 },
	{ "ShaderTexMod2xDiffuse", kShadersOffset + kShaderSize * kShaderTexMod2xDiffuse, kOverrideBool, 0 },
	{ "ShaderTexModTex", kShadersOffset + kShaderSize * kShaderTexModTex, kOverrideBool, 0 },
	{ "ShaderTexMod2xTex", kShadersOffset + kShaderSize * kShaderTexMod2xTex, kOverrideBool, 0 },
	{ "CanStretchBlit", offsetof(HwDeviceCaps, hardwareStretchBlitVideo), kOverrideBool, 0 },
	{ "AllowSysToVidBlit", offsetof(HwDeviceCaps, hardwareStretchBlitSystem), kOverrideBool, 0 },
	{ "FrameBufferMBs", offsetof(HwDeviceCaps, frameBufferMBsHardware), kOverrideInt, 0 },
	{ "SWFrameBufferMBs", offsetof(HwDeviceCaps, frameBufferMBsSoftware), kOverrideInt, 0 },
	{ "DefaultIncRendering", offsetof(HwDeviceCaps, defaultIncRendering), kOverrideBool, 0 },
	{ "AllowModelShadows", offsetof(HwDeviceCaps, allowModelShadows), kOverrideBool, 0 }
};

HwDevice *createHwDevice(int32 kind) {
	switch (kind) {
	case kHwBackendTinyGL:
#if defined(USE_TINYGL)
		return createHwDeviceTinyGL();
#else
		return nullptr;
#endif
	case kHwBackendOpenGL:
#if defined(USE_OPENGL_GAME)
		return createHwDeviceOpenGL();
#else
		return nullptr;
#endif
	default:
		return nullptr;
	}
}

HwDeviceCaps::HwDeviceCaps() {
	memset((void *)this, 0, sizeof(HwDeviceCaps));
	defaultGamma = 1.0f;
	preferSoftwareRenderer = false;
	forceColorKey = false;
	canBlendAtAll = true;
}

HwDeviceInfo::HwDeviceInfo(HwDevice *hwDevice) : device(hwDevice) {
	HwDeviceDesc desc;

	memset((void *)&desc, 0, sizeof(HwDeviceDesc));
	memset(appliedStageStates, 0, sizeof(appliedStageStates));
	memset(pendingStageStates, 0, sizeof(pendingStageStates));
	memset(defaultStageStates, 0, sizeof(defaultStageStates));
	device->getDeviceDesc(&desc);

	caps.minTextureWidth = desc.minTextureWidth;
	caps.minTextureHeight = desc.minTextureHeight;
	caps.maxTextureWidth = desc.maxTextureWidth;
	caps.maxTextureHeight = desc.maxTextureHeight;
	caps.extentsAdjust = desc.extentsAdjust;
	caps.textureCoordinateCount = (int32)(desc.fvfCaps & 0xFFFF);
	caps.squareTexturesOnly = (desc.textureCaps & 0x20) != 0;
	caps.maxTextureBlendStages = (int32)desc.maxTextureBlendStages;
	caps.separateStageMemoryRequired = (desc.devCaps & 0x4000) != 0;
	caps.srcBlendDestColor = (desc.srcBlendCaps & 0x100) != 0;
	caps.destBlendSrcColor = (desc.destBlendCaps & 4) != 0;
	caps.alphaBlendingSupported = (desc.srcBlendCaps & 0x10) != 0 && (desc.destBlendCaps & 0x20) != 0;
	caps.colorBlendingSupported = (desc.srcBlendCaps & 0x100) != 0 || caps.destBlendSrcColor;
	caps.mustBlendAlpha = caps.alphaBlendingSupported && !caps.colorBlendingSupported;
	caps.mipMappingSupported = (desc.textureFilterCaps & 8) != 0;
	caps.trilinearFilteringSupported = (desc.textureFilterCaps & 0x20) != 0;
	caps.anisotropyLevel = 0;

	if ((desc.rasterCaps & 0x20000) != 0)
		caps.anisotropyLevel = (int32)desc.maxAnisotropy;

	caps.hardwareStretchBlitVideo = g_engine->getHardwareStretchBlitVideo();
	caps.hardwareStretchBlitSystem = g_engine->getHardwareStretchBlitSystem();
	caps.frameBufferMBsHardware = g_engine->getFrameBufferMegabytes();
	caps.allowZAccess = true;
	caps.allowModelShadows = g_engine->getShadowsEnabled();
	caps.allowTripleBuffering = true;
	caps.mipMapLodBias = 0.0f;
	caps.defaultGamma = 1.0f;
	caps.defaultIncRendering = true;

	checkResult(setRenderState(kHwStateZEnable, 1), false);
	checkResult(setRenderState(kHwStateZWriteEnable, 1), false);
	checkResult(setRenderState(kHwStateZFunc, 4), false);
	checkResult(setRenderState(kHwStateTextureMapBlend, 2), false);
	checkResult(setRenderState(kHwStateTexturePerspective, 1), false);
	checkResult(setRenderState(kHwStateCullMode, 1), false);
	checkResult(setRenderState(kHwStateSrcBlend, 2), false);
	checkResult(setRenderState(kHwStateDestBlend, 1), false);
	checkResult(setRenderState(kHwStateShadeMode, 2), false);
	checkResult(setRenderState(kHwStateSpecularEnable, 0), false);
	checkResult(setRenderState(kHwStateColorKeyEnable, 0), false);
	checkResult(setRenderState(kHwStateDitherEnable, 1), false);
	checkResult(setRenderState(kHwStateWrap0, 0), false);
	checkResult(setRenderState(kHwStateWrap1, 0), false);
	checkResult(setRenderState(kHwStateWrap2, 0), false);
	checkResult(setRenderState(kHwStateAlphaTestEnable, 0), false);
	checkResult(setRenderState(kHwStateAlphaRef, 0x80), false);
	checkResult(setRenderState(kHwStateAlphaFunc, 5), false);
	initTextureStageStates();
}

void HwDeviceInfo::checkResult(int32 result, bool fatal) {
	if (result >= 0 || !g_engine)
		return;

	if (Gk3Engine::isDeveloperMode())
		warning("Hardware device call failure (0x%08X)", (uint32)result);

	if (fatal)
		error("Hardware device call failure (0x%08X)", (uint32)result);
}

uint32 HwDeviceInfo::floatToDword(float value) {
	uint32 bits;

	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

void HwDeviceInfo::testShader(int32 index) {
	memcpy(caps.shaders[index].renderStates, appliedStageStates, sizeof(caps.shaders[index].renderStates));

	int32 result = device->validateDevice();

	caps.shaders[index].supported = result >= 0;
}

void HwDeviceInfo::validateShaders() {
	for (int32 i = 0; i < 6; i++)
		caps.shaders[i].supported = false;

	byte pixels[16 * 16 * 2];

	memset(pixels, 0, sizeof(pixels));

	HwTextureImage image;

	image.pixels = pixels;
	image.width = 16;
	image.height = 16;
	image.pitch = 32;

	HwTexture *first = device->createTexture(&image, 1, 3, false);
	HwTexture *second = device->createTexture(&image, 1, 3, false);

	device->setTexture(0, first);
	device->setTexture(1, second);

	resetPendingTextureStageStates();
	setTextureStageState(0, kHwStageColorOp, 3);
	setTextureStageState(0, kHwStageColorArg2, 0);
	setTextureStageState(0, kHwStageAlphaOp, 3);
	setTextureStageState(0, kHwStageAlphaArg2, 0);
	flushTextureStageStates();
	testShader(kShaderDiffuse);

	resetPendingTextureStageStates();
	setTextureStageState(0, kHwStageColorOp, 2);
	setTextureStageState(0, kHwStageMagFilter, 2);
	setTextureStageState(0, kHwStageMinFilter, 2);
	flushTextureStageStates();
	testShader(kShaderTex);

	resetPendingTextureStageStates();
	setTextureStageState(0, kHwStageColorArg2, 0);
	setTextureStageState(0, kHwStageMagFilter, 2);
	setTextureStageState(0, kHwStageMinFilter, 2);
	flushTextureStageStates();
	testShader(kShaderTexModDiffuse);

	resetPendingTextureStageStates();
	setTextureStageState(0, kHwStageColorArg2, 0);
	setTextureStageState(0, kHwStageMagFilter, 2);
	setTextureStageState(0, kHwStageMinFilter, 2);
	setTextureStageState(0, kHwStageColorOp, 5);
	flushTextureStageStates();
	testShader(kShaderTexMod2xDiffuse);

	if (caps.maxTextureBlendStages > 1) {
		resetPendingTextureStageStates();
		setTextureStageState(0, kHwStageColorOp, 2);
		setTextureStageState(0, kHwStageMagFilter, 2);
		setTextureStageState(0, kHwStageMinFilter, 2);
		setTextureStageState(1, kHwStageColorOp, 4);
		setTextureStageState(1, kHwStageAlphaOp, 3);
		flushTextureStageStates();
		testShader(kShaderTexModTex);

		resetPendingTextureStageStates();
		setTextureStageState(0, kHwStageColorOp, 2);
		setTextureStageState(0, kHwStageMagFilter, 2);
		setTextureStageState(0, kHwStageMinFilter, 2);
		setTextureStageState(1, kHwStageColorOp, 5);
		setTextureStageState(1, kHwStageAlphaOp, 3);
		flushTextureStageStates();
		testShader(kShaderTexMod2xTex);
	}

	device->setTexture(0, nullptr);
	device->setTexture(1, nullptr);
	delete second;
	delete first;
}

void HwDeviceInfo::setTextureStageFilters(int32 stage, bool filtered) {
	if (!filtered) {
		checkResult(setTextureStageState(stage, kHwStageMagFilter, 1), false);
		checkResult(setTextureStageState(stage, kHwStageMinFilter, 1), false);
		return;
	}

	if ((g_engine->getEngineFlags() & 0x10000) == 0) {
		uint32 mipFilter = 2;

		if ((g_engine->getRenderOptions()->getFlags() & 1) != 0)
			mipFilter = 3;

		checkResult(setTextureStageState(stage, kHwStageMipFilter, mipFilter), false);

		int32 maxAnisotropyLevel = g_engine->getRenderOptions()->getMaxAnisotropyLevel();

		if (maxAnisotropyLevel > 0) {
			checkResult(setTextureStageState(stage, kHwStageMagFilter, 5), false);
			checkResult(setTextureStageState(stage, kHwStageMinFilter, 3), false);
			checkResult(setTextureStageState(stage, kHwStageMaxAnisotropy, (uint32)maxAnisotropyLevel), false);
		}
	}
}

void HwDeviceInfo::applyDriverOverrides() {
	applyHardwareOverrides(&caps, true);

	GRenderOptions *options = g_engine->getRenderOptions();

	if (caps.trilinearFilteringSupported)
		options->setFlags(options->getFlags() | 1);

	if (caps.anisotropyLevel > 0)
		options->setMaxAnisotropyLevel(caps.anisotropyLevel);

	if (caps.mipMapLodBias != 0.0f)
		setDefaultTextureStageState(0, kHwStageMipMapLodBias, floatToDword(caps.mipMapLodBias));
}

void HwDeviceInfo::initTextureStageStates() {
	for (int32 stage = 0; stage < 2; stage++) {
		uint32 *applied = &appliedStageStates[24 * stage];
		uint32 *pending = &pendingStageStates[24 * stage];
		uint32 *defaults = &defaultStageStates[24 * stage];

		for (int32 type = 1; type <= 23; type++) {
			applied[type] = 0xFFFFFFFF;
			pending[type] = 0;
			defaults[type] = 0;
		}

		defaults[1] = 1;
		defaults[2] = 2;
		defaults[3] = 1;
		defaults[4] = 1;
		defaults[5] = 2;
		defaults[6] = 1;
		defaults[7] = 0;
		defaults[8] = 0;
		defaults[9] = 0;
		defaults[10] = 0;
		defaults[11] = 0;
		defaults[12] = 1;
		defaults[13] = 1;
		defaults[14] = 1;
		defaults[15] = 0;
		defaults[16] = 1;
		defaults[17] = 1;
		defaults[18] = 1;
		defaults[19] = floatToDword(0.0f);
		defaults[20] = 0;
		defaults[21] = 1;
		defaults[22] = 0;
		defaults[23] = 0;
	}

	defaultStageStates[4] = 2;
	defaultStageStates[1] = 4;
}

void HwDeviceInfo::resetPendingTextureStageStates() {
	memcpy(pendingStageStates, defaultStageStates, sizeof(pendingStageStates));
}

void HwDeviceInfo::flushTextureStageStates() {
	for (int32 stage = 0; stage < 2; stage++) {
		for (int32 type = 1; type <= 23; type++) {
			int32 index = 24 * stage + type;

			if (appliedStageStates[index] != pendingStageStates[index]) {
				int32 result = device->setTextureStageState(stage, type, pendingStageStates[index]);

				checkResult(result, false);
				appliedStageStates[index] = pendingStageStates[index];
			}
		}

		if (appliedStageStates[24 * stage + 1] == 1)
			break;
	}
}

void HwDeviceInfo::setDefaultTextureStageState(int32 stage, int32 type, uint32 value) {
	int32 index = type + 24 * stage;

	defaultStageStates[index] = value;

	for (int32 i = 0; i < 6; i++)
		caps.shaders[i].renderStates[index] = value;
}

int32 HwDeviceInfo::setTextureStageState(int32 stage, int32 type, uint32 value) {
	pendingStageStates[24 * stage + type] = value;
	return 0;
}

int32 HwDeviceInfo::setRenderState(uint32 state, uint32 value) {
	if (state >= renderStateCache.size())
		renderStateCache.resize(state + 1, 0xFFFFFFFF);

	if (renderStateCache[state] == value)
		return 0;

	int32 result = device->setRenderState(state, value);

	if (result >= 0)
		renderStateCache[state] = value;

	return result;
}

const HardwareOverrideField *HwDeviceInfo::findHardwareOverrideField(const char *name) {
	for (int32 i = 0; i < 35; i++) {
		if (scumm_stricmp(kHardwareOverrideFields[i].name, name) == 0)
			return &kHardwareOverrideFields[i];
	}

	return nullptr;
}

bool HwDeviceInfo::matchAdapterPattern(const int32 *adapterId, const char *pattern) {
	uint32 range[16];

	for (int32 i = 0; i < 8; i++) {
		range[2 * i] = 0;
		range[2 * i + 1] = 0xFFFFFFFF;
	}

	const char *current = pattern;
	bool separatorExpected = false;
	bool upperPart = false;

	if (*pattern) {
		int32 field = 0;

		while (field < 16) {
			while (Common::isSpace(*current))
				current++;

			char letter = *current;

			if (!letter)
				break;

			if (!separatorExpected) {
				if (letter == '?') {
					upperPart = true;
					current++;
					separatorExpected = true;
				} else if (Common::isDigit(letter)) {
					uint32 number = (uint32)atoi(current);

					range[field + (upperPart ? 1 : 0)] = number;

					if (!upperPart)
						range[field + 1] = range[field];

					while (Common::isDigit(*current))
						current++;

					separatorExpected = true;
				} else if (letter != '-' || upperPart) {
					g_engine->reportErrorf("Number expected: %s", pattern);
					g_engine->reportErrorf("                 %*s^", (int)(pattern - current), "");
					current++;
				} else {
					current++;
					upperPart = true;
				}
			} else if (letter == '.' || letter == ',') {
				current++;
				field += 2;
				upperPart = false;
				separatorExpected = false;
			} else if (letter == '-') {
				current++;
				upperPart = true;
				separatorExpected = false;
			} else if (letter == '/' && current[1] == '/') {
				break;
			} else {
				g_engine->reportErrorf("Separator expected: %s", pattern);
				g_engine->reportErrorf("                    %*s^", (int)(pattern - current), "");
				current++;
			}

			if (!*current)
				break;
		}
	}

	for (int32 i = 0; i < 8; i++) {
		uint32 value = (uint32)adapterId[i];

		if (value < range[2 * i] || value > range[2 * i + 1])
			return false;
	}

	return true;
}

void HwDeviceInfo::applyHardwareOverrides(HwDeviceCaps *caps, bool verbose) {
	const int32 adapterId[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };

	applyOverrideFile(adapterId, caps, "HARDWARE.CFG", verbose);
	applyOverrideFile(adapterId, caps, "LOCALHW.CFG", verbose);
}

void HwDeviceInfo::applyOverrideFile(const int32 *adapterId, HwDeviceCaps *caps, const char *fileName, bool verbose) {
	GConfigFile file(fileName);

	if (!file.load(nullptr))
		return;

	if (verbose)
		g_engine->reportErrorf("%s found.  Testing for overrides.", fileName);

	GConfigSection *section;

	if (!file.getFirstSectionName(&section))
		return;

	do {
		file.restoreSection(&section);

		bool included = false;
		GConfigEntry *entry;

		for (const char *key = file.getFirstKey(&entry); key; key = GConfigFile::getNextKey(&entry)) {
			const char *value = entry->value;

			if (scumm_stricmp(key, "INCLUDE") != 0) {
				if (scumm_stricmp(key, "EXCLUDE") == 0 && matchAdapterPattern(adapterId, value))
					break;

				const HardwareOverrideField *field = findHardwareOverrideField(key);

				if (field) {
					if (value) {
						if (included) {
							byte *target = (byte *)caps + field->offset;
							bool valid = false;

							if (verbose)
								g_engine->logMessage("OVERRIDE: Forcing %s to %s", key, value);

							switch (field->type) {
							case kOverrideByte: {
								uint8 number;

								valid = Gk3Engine::fromString(value, &number);

								if (valid)
									*target = number;

								break;
							}
							case kOverrideWord: {
								uint16 number;

								valid = Gk3Engine::fromString(value, &number);

								if (valid)
									*(uint16 *)target = number;

								break;
							}
							case kOverrideDword: {
								uint32 number;

								valid = Gk3Engine::fromString(value, &number);

								if (valid)
									*(uint32 *)target = number;

								break;
							}
							case kOverrideBool: {
								bool flag;

								valid = Gk3Engine::fromString(value, &flag);

								if (valid)
									*(bool *)target = flag;

								break;
							}
							case kOverrideInt: {
								int32 number;

								valid = Gk3Engine::fromString(value, &number);

								if (valid)
									*(int32 *)target = number;

								break;
							}
							case kOverrideFloat: {
								float number;

								valid = Gk3Engine::fromString(value, &number);

								if (valid)
									*(float *)target = number;

								break;
							}
							case kOverrideMask: {
								bool flag;

								valid = Gk3Engine::fromString(value, &flag);

								if (valid) {
									if (flag)
										*(uint32 *)target |= field->mask;
									else
										*(uint32 *)target &= ~field->mask;
								}

								break;
							}
							default:
								break;
							}

							if (!valid)
								g_engine->reportErrorf("%s had bad value: %s", key, value);
						}
					} else {
						g_engine->reportErrorf("Missing value for key %s in %s", key, fileName);
					}
				} else {
					g_engine->reportErrorf("Unrecognized key in %s: %s", fileName, key);
				}
			} else if (matchAdapterPattern(adapterId, value)) {
				included = true;
			}
		}
	} while (file.getNextSectionName(&section));
}

int32 Gk3Engine::getHardwareRendererKind() {
	uint32 supported = 0;

#if defined(USE_OPENGL_GAME)
	supported |= Graphics::kRendererTypeOpenGL;
#endif
#if defined(USE_TINYGL)
	supported |= Graphics::kRendererTypeTinyGL;
#endif

	if (!supported)
		return kHwBackendNone;

	Graphics::RendererType desired = Graphics::Renderer::parseTypeCode(ConfMan.get("renderer"));
	Graphics::RendererType matching = Graphics::Renderer::getBestMatchingAvailableType(desired, supported);

	if (matching == Graphics::kRendererTypeOpenGL)
		return kHwBackendOpenGL;

	if (matching == Graphics::kRendererTypeTinyGL)
		return kHwBackendTinyGL;

	return kHwBackendNone;
}

const char *Gk3Engine::getHardwareRendererName(int32 kind) {
	if (kind == kHwBackendOpenGL)
		return "ScummVM OpenGL";

	if (kind == kHwBackendTinyGL)
		return "ScummVM TinyGL";

	return "";
}

static const int32 kNativeLogicalWidth = 1024;
static const int32 kNativeLogicalHeight = 768;

bool Gk3Engine::openHardwareMode(int32 kind, int32 width, int32 height) {
	if (kind == kHwBackendOpenGL) {
#if defined(USE_OPENGL_GAME)
		initGraphics3d(width, height);
		_openGLRendering = true;

		if (_nativeResolution)
			fitNativeResolution(&width, &height);
#else
		return false;
#endif
	} else {
		leaveOpenGLRendering();

		Graphics::PixelFormat format(2, 5, 6, 5, 0, 11, 5, 0, 0);

		::initGraphics(width, height, &format);

		if (g_system->getScreenFormat() != format)
			error("Sorry, this program requires support for 16-bit color mode.");
	}

	_hwDevice = createHwDevice(kind);

	if (!_hwDevice)
		return false;

	getHwRenderState()->presentsComposite = (kind == kHwBackendOpenGL);

	if (_nativeResolution)
		_hwDevice->setWindowSize(_nativeWindowWidth, _nativeWindowHeight);

	int32 rasterWidth = width;
	int32 rasterHeight = height;

	if (_nativeResolution && _hwDevice->supportsComposition())
		limitRasterSize(&rasterWidth, &rasterHeight);

	if (_nativeResolution && height > kNativeLogicalHeight && _hwDevice->supportsComposition()) {
		width = kNativeLogicalWidth;
		height = kNativeLogicalHeight;
		_startupWidth = width;
		_startupHeight = height;
		_displayConfig.width = width;
		_displayConfig.height = height;
	}

	if (_hwDevice->setViewport(width, height) < 0) {
		closeHardwareMode();
		return false;
	}

	if (_nativeResolution)
		_uiComposite = openComposition(width, height, rasterWidth, rasterHeight);

	if (_nativeResolution && !_uiComposite && (width != rasterWidth || height != rasterHeight)) {
		_startupWidth = rasterWidth;
		_startupHeight = rasterHeight;
		_displayConfig.width = rasterWidth;
		_displayConfig.height = rasterHeight;

		if (_hwDevice->setViewport(rasterWidth, rasterHeight) < 0) {
			closeHardwareMode();
			return false;
		}
	}

	return true;
}

bool Gk3Engine::openComposition(int32 width, int32 height, int32 rasterWidth, int32 rasterHeight) {
	if (!_hwDevice->supportsComposition())
		return false;

	if (!_hwDevice->createComposition(width, height, rasterWidth, rasterHeight)) {
		warning("Gk3Engine::openComposition(): the off-screen scene target could not be created, using the direct presentation");
		return false;
	}

	_rasterWidth = rasterWidth;
	_rasterHeight = rasterHeight;

	if (ConfMan.hasKey("antialiasing") && ConfMan.getInt("antialiasing") != 0)
		warning("Gk3Engine::openComposition(): the antialiasing setting is ignored, the off-screen scene target is not multisampled");

	return true;
}

void Gk3Engine::leaveOpenGLRendering() {
	if (!_openGLRendering)
		return;

	_openGLRendering = false;
	g_system->beginGFXTransaction();
	g_system->setGraphicsMode(ConfMan.get("gfx_mode").c_str());
	g_system->endGFXTransaction();
}

static void computeNativeFit(int32 windowWidth, int32 windowHeight, int32 *width, int32 *height) {
	int32 fitWidth = windowWidth;
	int32 fitHeight = fitWidth * 3 / 4;

	if (fitHeight > windowHeight) {
		fitHeight = windowHeight;
		fitWidth = fitHeight * 4 / 3;
	}

	fitWidth &= ~3;

	if (fitWidth < 640)
		fitWidth = 640;

	*width = fitWidth;
	*height = fitWidth * 3 / 4;
}

void Gk3Engine::fitNativeResolution(int32 *width, int32 *height) {
	int32 windowWidth = g_system->getWidth();
	int32 windowHeight = g_system->getHeight();

	if (windowWidth <= 0 || windowHeight <= 0)
		return;

	int32 fitWidth;
	int32 fitHeight;

	computeNativeFit(windowWidth, windowHeight, &fitWidth, &fitHeight);

	_nativeWindowWidth = windowWidth;
	_nativeWindowHeight = windowHeight;
	_startupWidth = fitWidth;
	_startupHeight = fitHeight;
	_displayConfig.width = fitWidth;
	_displayConfig.height = fitHeight;
	*width = fitWidth;
	*height = fitHeight;
}

bool Gk3Engine::isNativeResolutionAvailable() const {
	return _hardwareRenderer && _hardwareKind == kHwBackendOpenGL;
}

void Gk3Engine::selectNativeResolution() {
	ConfMan.setBool("native_resolution", true);
	postRestartMessage();
}

void Gk3Engine::onNativeWindowResized() {
	if (!_nativeResolution || !_hwDevice)
		return;

	int32 windowWidth = g_system->getWidth();
	int32 windowHeight = g_system->getHeight();

	if (windowWidth <= 0 || windowHeight <= 0)
		return;

	if (windowWidth == _nativeWindowWidth && windowHeight == _nativeWindowHeight)
		return;

	_nativeWindowWidth = windowWidth;
	_nativeWindowHeight = windowHeight;
	_hwDevice->setWindowSize(windowWidth, windowHeight);
	invalidateScreen();
	_nativeResizeTime = g_system->getMillis();
	_nativeResizePending = true;
}

void Gk3Engine::applyNativeResize() {
	_nativeResizePending = false;

	int32 rasterWidth;
	int32 rasterHeight;

	computeNativeFit(_nativeWindowWidth, _nativeWindowHeight, &rasterWidth, &rasterHeight);

	if (_uiComposite)
		limitRasterSize(&rasterWidth, &rasterHeight);

	int32 width = rasterWidth;
	int32 height = rasterHeight;

	if (_uiComposite && height > kNativeLogicalHeight) {
		width = kNativeLogicalWidth;
		height = kNativeLogicalHeight;
	}

	if (width == _startupWidth && height == _startupHeight) {
		if (_uiComposite && (rasterWidth != _rasterWidth || rasterHeight != _rasterHeight)) {
			if (rasterWidth != _compositionFailedWidth) {
				if (_hwDevice->resizeComposition(rasterWidth, rasterHeight)) {
					_rasterWidth = rasterWidth;
					_rasterHeight = rasterHeight;
					invalidateScreen();
					restoreSceneTarget();
					return;
				}

				_compositionFailedWidth = rasterWidth;
				warning("Gk3Engine::applyNativeResize(): the scene target could not be resized, restarting");
			}
		} else {
			return;
		}
	}

	_registry->setDisplayConfig(_displayConfig.rendererType, width, height, g_system->getFeatureState(OSystem::kFeatureFullscreenMode));
	postRestartMessage();
}

void Gk3Engine::limitRasterSize(int32 *width, int32 *height) const {
	int32 maximum = _hwDevice->getMaxCompositionSize();

	if (maximum <= 0 || (*width <= maximum && *height <= maximum))
		return;

	*width = maximum & ~3;
	*height = *width * 3 / 4;
}

void Gk3Engine::recoverFromContextLoss() {
	warning("Gk3Engine::recoverFromContextLoss(): the graphics context was lost, rebuilding the device objects");

	if (_hwDevice->recoverContext()) {
		invalidateScreen();
		restoreSceneTarget();
		return;
	}

	warning("Gk3Engine::recoverFromContextLoss(): the device objects could not be rebuilt, restarting");
	postRestartMessage();
}

void Gk3Engine::closeHardwareMode() {
	delete _hwDevice;
	_hwDevice = nullptr;
	_uiComposite = false;
	_rasterWidth = 0;
	_rasterHeight = 0;
}

void Gk3Engine::fallBackToSoftwareRenderer() {
	errorBox("Unable to detect a matching 3D hardware device. Switching to the software rasterizer.");
	_displayFallbackFlags |= 1;
	setRendererKind(true, false);
	_hardwareKind = kHwBackendNone;
	_nativeResolution = false;
}

bool Gk3Engine::setupHardwareDisplay() {
	_displayFallbackFlags = 0;
	_displayFlags = 0;
	_nativeResolution = false;
	_nativeResizePending = false;
	_uiComposite = false;
	_compositionFailedWidth = 0;
	_startupWidth = _displayConfig.width;
	_startupHeight = _displayConfig.height;
	_rasterizerChoiceIndex = 0;
	_hardwareStretchBlitVideo = false;
	_hardwareStretchBlitSystem = false;
	_shadowsEnabled = true;

	HwDeviceCaps caps;

	HwDeviceInfo::applyHardwareOverrides(&caps, false);

	int32 kind = getHardwareRendererKind();
	bool hardware = false;

	switch (_displayConfig.rendererType) {
	case 0:
	case 1:
		break;
	case 2:
	case 4:
	case 5:
		if (kind != kHwBackendNone) {
			hardware = true;
		} else {
			errorBox("Unable to detect a matching 3D hardware device. Switching to the software rasterizer.");
			_displayFallbackFlags |= 1;
		}

		break;
	case 3:
		errorBox("Unable to detect a secondary 3D hardware device. Switching to the software rasterizer.");
		_displayFallbackFlags |= 1;
		break;
	case 6:
		errorBox("Unable to find the driver that this game has been configured to use - has the hardware configuration of this machine changed recently? Switching to the software rasterizer.");
		_displayFallbackFlags |= 1;
		break;
	default:
		errorBox("Unrecognized rasterizer specified. Autodetecting setup.");
		break;
	}

	if (!hardware) {
		if (caps.frameBufferMBsSoftware > 0) {
			logMessage("OVERRIDE: Adjusting FrameBufferMBs to %d", caps.frameBufferMBsSoftware);
			_frameBufferMBsHardware = caps.frameBufferMBsSoftware;
		}

		return false;
	}

	setRendererKind(false, true);
	_hardwareKind = kind;
	_nativeResolution = kind == kHwBackendOpenGL && ConfMan.hasKey("native_resolution") && ConfMan.getBool("native_resolution");

	if (!openHardwareMode(kind, _startupWidth, _startupHeight)) {
		fallBackToSoftwareRenderer();
		return false;
	}

	HwDeviceDesc desc;

	memset((void *)&desc, 0, sizeof(HwDeviceDesc));
	_hwDevice->getDeviceDesc(&desc);

	uint32 videoMemory = desc.videoMemoryBytes;

	if (videoMemory <= 16000000) {
		if (videoMemory <= 8000000) {
			if (videoMemory <= 4000000) {
				if (videoMemory <= 2000000)
					_frameBufferMBsHardware = 1;
				else
					_frameBufferMBsHardware = 2;
			} else {
				_frameBufferMBsHardware = 4;
			}
		} else {
			_frameBufferMBsHardware = 8;
		}
	} else {
		_frameBufferMBsHardware = 16;
	}

	uint32 pixelCount = (uint32)_displayConfig.width * (uint32)_displayConfig.height;
	uint32 required = 4 * pixelCount;

	if (caps.frameBufferMBsHardware <= 0) {
		if (caps.frameBufferMBsHardware < 0) {
			uint32 adjusted = (uint32)(caps.frameBufferMBsHardware * 1048576) + videoMemory;

			logMessage("OVERRIDE: Adjusting FrameBufferMBs by %d from %d to %d", caps.frameBufferMBsHardware, (int32)videoMemory, (int32)adjusted);
			videoMemory = adjusted;
		}

		required += 2 * pixelCount;
	} else {
		logMessage("OVERRIDE: Forcing FrameBufferMBs to %d", caps.frameBufferMBsHardware);
		required += 2 * pixelCount;
		videoMemory = 1000000 * (uint32)caps.frameBufferMBsHardware;
	}

	if (!_nativeResolution && required >= videoMemory && (_displayConfig.width != 640 || _displayConfig.height != 480)) {
		errorBox(Common::String::format("Not enough frame buffer memory is available on the card to run at %dx%d, falling back to 640x480.", _displayConfig.width, _displayConfig.height));
		_displayConfig.width = 640;
		_displayConfig.height = 480;
		_displayFallbackFlags |= 2;
		_startupWidth = 640;
		_startupHeight = 480;
		closeHardwareMode();

		if (!openHardwareMode(kind, _startupWidth, _startupHeight)) {
			fallBackToSoftwareRenderer();
			return false;
		}
	}

	_hwDeviceInfo = new HwDeviceInfo(_hwDevice);

	HwPixelFormat opaque;
	HwPixelFormat maxAlpha;
	HwPixelFormat minAlpha;

	memset((void *)&opaque, 0, sizeof(HwPixelFormat));
	memset((void *)&maxAlpha, 0, sizeof(HwPixelFormat));
	memset((void *)&minAlpha, 0, sizeof(HwPixelFormat));
	_hwDevice->getTextureFormats(&opaque, &maxAlpha, &minAlpha);

	if (opaque.alphaMask == 0 && opaque.redMask == 0xF800 && opaque.greenMask == 0x07E0 && opaque.blueMask == 0x001F)
		_displayFlags |= 0x20;
	else
		warning("Gk3Engine::setupHardwareDisplay(): the opaque texture format is not 565");

	if (maxAlpha.alphaMask != 0xF000 || maxAlpha.redMask != 0x0F00 || maxAlpha.greenMask != 0x00F0 || maxAlpha.blueMask != 0x000F)
		warning("Gk3Engine::setupHardwareDisplay(): the maximum alpha texture format is not 4444");

	if (minAlpha.alphaMask != 0x8000 || minAlpha.redMask != 0x7C00 || minAlpha.greenMask != 0x03E0 || minAlpha.blueMask != 0x001F)
		warning("Gk3Engine::setupHardwareDisplay(): the minimum alpha texture format is not 1555");

	_hwDeviceInfo->applyDriverOverrides();
	_hardwareStretchBlitVideo = _hwDeviceInfo->caps.hardwareStretchBlitVideo;
	_hardwareStretchBlitSystem = _hwDeviceInfo->caps.hardwareStretchBlitSystem;

	int32 frameBufferMBs = _hwDeviceInfo->caps.frameBufferMBsHardware;

	if (frameBufferMBs <= 0)
		_frameBufferMBsHardware += frameBufferMBs;
	else
		_frameBufferMBsHardware = frameBufferMBs;

	_shadowsEnabled = _hwDeviceInfo->caps.allowModelShadows;
	_hwDeviceInfo->validateShaders();
	_rasterizerChoiceIndex = 1;
	setRendererName((Common::String("Hardware 3D Adapter: ") + getHardwareRendererName(kind)).c_str());
	return true;
}

void Gk3Engine::releaseHardwareDisplay() {
	delete _hwDeviceInfo;
	_hwDeviceInfo = nullptr;
	closeHardwareMode();
}

void Gk3Engine::flushHardwareScene() {
	if (!_hwDevice || _uiComposite || getRasterState()->sceneDepth <= 0)
		return;

	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);
	_hwDevice->flushToBackBuffer(_backBufferPixels, _displayPitch, &viewport);
}

void Gk3Engine::refreshHardwareScene() {
	if (!_hwDevice || _uiComposite || getRasterState()->sceneDepth <= 0)
		return;

	Rect viewport;

	getViewport(&viewport, nullptr, nullptr, nullptr);
	_hwDevice->importViewport(_backBufferPixels, _displayPitch, &viewport);
}

} // End of namespace Gk3
