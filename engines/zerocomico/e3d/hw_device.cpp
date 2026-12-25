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
#include "common/endian.h"
#include "common/list.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "engines/util.h"
#include "graphics/pixelformat.h"
#include "graphics/renderer.h"

#include "zerocomico/e3d/hw_device.h"
#include "zerocomico/e3d/hw_device_opengl.h"
#include "zerocomico/e3d/hw_device_tinygl.h"

namespace ZeroComico {
namespace E3d {

static const int32 kHwErrorInvalidRect = (int32)0x88760096;

struct HwModeEntry {
	int32 width;
	int32 height;
	int32 bits;
};

static const HwModeEntry kHwModes[4] = {
	{ 640, 480, 32 },
	{ 640, 480, 16 },
	{ 800, 600, 32 },
	{ 800, 600, 16 }
};

static uint8 expandChannelValue(uint32 value, int32 count) {
	if (count >= 8) {
		return (uint8)value;
	}

	uint32 result = value << (8 - count);
	int32 position = 8 - count;
	while (position > 0) {
		position -= count;

		if (position >= 0) {
			result |= value << position;
		} else {
			result |= value >> -position;
		}
	}

	return (uint8)result;
}

static bool isFiniteValue(float value) {
	return value - value == 0.0f;
}

static void unwrapCoordinate(float reference, float *value) {
	float difference = *value - reference;
	if (difference > 0.5f) {
		*value -= 1.0f;
	} else if (difference < -0.5f) {
		*value += 1.0f;
	}
}

HwPixelLayout::HwPixelLayout() : valid(false), bits(0), bytes(0), alpha(false) {
	for (int32 i = 0; i < 4; i++) {
		mask[i] = 0;
		shift[i] = 0;
		count[i] = 0;
	}

	memset(expand, 0, sizeof(expand));
}

void HwPixelLayout::set(const uint32 *descriptor) {
	valid = false;
	bits = (int32)descriptor[3];
	alpha = (descriptor[1] & kHwFormatAlpha) != 0;
	bytes = 0;

	if ((descriptor[1] & kHwFormatRgb) == 0) {
		return;
	}

	if (bits == 32) {
		bytes = 4;
	} else if (bits == 16 || bits == 15) {
		bytes = 2;
	} else {
		return;
	}

	mask[0] = descriptor[4];
	mask[1] = descriptor[5];
	mask[2] = descriptor[6];
	mask[3] = alpha ? descriptor[7] : 0;

	for (int32 i = 0; i < 4; i++) {
		shift[i] = 0;
		count[i] = 0;

		if (mask[i] == 0) {
			continue;
		}

		while (((mask[i] >> shift[i]) & 1) == 0) {
			shift[i]++;
		}

		while (shift[i] + count[i] < 32 && ((mask[i] >> (shift[i] + count[i])) & 1) != 0) {
			count[i]++;
		}

		if (count[i] > 8) {
			return;
		}
	}

	for (int32 i = 0; i < 4; i++) {
		for (int32 value = 0; value < 256; value++) {
			if (count[i] == 0) {
				expand[i][value] = (uint8)((value == 0 && i == 3) ? 255 : 0);
			} else if (value < (1 << count[i])) {
				expand[i][value] = expandChannelValue((uint32)value, count[i]);
			} else {
				expand[i][value] = 0;
			}
		}
	}

	valid = (mask[0] | mask[1] | mask[2]) != 0;
}

uint32 HwPixelLayout::readPixel(const uint8 *pixel) const {
	if (bytes == 4) {
		return READ_LE_UINT32(pixel);
	}

	return READ_LE_UINT16(pixel);
}

void HwPixelLayout::writePixel(uint8 *pixel, uint32 value) const {
	if (bytes == 4) {
		WRITE_LE_UINT32(pixel, value);
	} else {
		WRITE_LE_UINT16(pixel, (uint16)value);
	}
}

uint8 HwPixelLayout::channel(uint32 value, int32 index) const {
	return expand[index][(value & mask[index]) >> shift[index]];
}

uint32 HwPixelLayout::compose(uint8 red, uint8 green, uint8 blue, uint8 alphaValue) const {
	uint32 result = 0;

	if (count[0] != 0) {
		result |= (uint32)(red >> (8 - count[0])) << shift[0];
	}

	if (count[1] != 0) {
		result |= (uint32)(green >> (8 - count[1])) << shift[1];
	}

	if (count[2] != 0) {
		result |= (uint32)(blue >> (8 - count[2])) << shift[2];
	}

	if (count[3] != 0) {
		result |= (uint32)(alphaValue >> (8 - count[3])) << shift[3];
	}

	return result;
}

uint32 HwPixelLayout::colorMask() const {
	return mask[0] | mask[1] | mask[2];
}

HwTextureBase::HwTextureBase(HwDeviceBase *owner, int32 textureWidth, int32 textureHeight, const uint32 *descriptor) {
	_device = owner;
	_keyed = false;
	_keyLow = 0;
	_keyHigh = 0;
	_version = 1;
	_lockedForWrite = false;
	_layout.set(descriptor);
	width = textureWidth;
	height = textureHeight;
	pitch = textureWidth * _layout.bytes;

	for (int32 i = 0; i < 8; i++) {
		pixelFormat[i] = descriptor[i];
	}

	uint32 size = (uint32)(textureWidth * textureHeight * _layout.bytes);

	_data.resize(size);
	memset(&_data[0], 0, size);
}

HwTextureBase::~HwTextureBase() {
	if (_device) {
		_device->unregisterTexture(this);
	}
}

void HwTextureBase::detach() {
	_device = nullptr;
}

uint8 *HwTextureBase::lock(bool readOnly) {
	if (!readOnly) {
		_lockedForWrite = true;
	}

	return &_data[0];
}

void HwTextureBase::unlock() {
	if (_lockedForWrite) {
		_version++;
		_lockedForWrite = false;
	}
}

void HwTextureBase::setColorKey(uint32 low, uint32 high) {
	_keyed = true;
	_keyLow = low;
	_keyHigh = high;
	_version++;
}

void HwTextureBase::convertToRgba(uint8 *destination) const {
	int32 total = width * height;
	const uint8 *source = &_data[0];
	uint32 rangeLow[3];
	uint32 rangeHigh[3];
	bool compare[3];

	for (int32 i = 0; i < 3; i++) {
		compare[i] = _keyed && _layout.mask[i] != 0;
		rangeLow[i] = (_keyLow & _layout.mask[i]) >> _layout.shift[i];
		rangeHigh[i] = (_keyHigh & _layout.mask[i]) >> _layout.shift[i];
	}

	for (int32 i = 0; i < total; i++) {
		uint32 raw = _layout.readPixel(source);
		uint8 red = _layout.channel(raw, 0);
		uint8 green = _layout.channel(raw, 1);
		uint8 blue = _layout.channel(raw, 2);
		uint8 alphaValue = _layout.channel(raw, 3);

		if (_keyed) {
			bool inside = true;

			for (int32 c = 0; c < 3; c++) {
				if (compare[c]) {
					uint32 value = (raw & _layout.mask[c]) >> _layout.shift[c];
					if (value < rangeLow[c] || value > rangeHigh[c]) {
						inside = false;
					}
				}
			}

			if (inside) {
				alphaValue = 0;
			} else if (alphaValue == 0) {
				alphaValue = 1;
			}
		}

		destination[0] = red;
		destination[1] = green;
		destination[2] = blue;
		destination[3] = alphaValue;
		destination += 4;
		source += _layout.bytes;
	}
}

HwDeviceBase::HwDeviceBase(int32 colorBits) {
	_colorBits = (colorBits == 16 || colorBits == 15) ? colorBits : 32;
	_width = 0;
	_height = 0;
	_backPitch = 0;
	_surfacesCreated = false;
	_depthBuffer = false;
	_texture = nullptr;
	_projectionScale = 0.0f;
	_projectionOffset = 0.0f;
	_projectionKnown = false;
	_translucent = false;
	_warnings = 0;
	_textureBytes = 0;
	memset(_backDescriptor, 0, sizeof(_backDescriptor));
	memset(_renderState, 0, sizeof(_renderState));
	memset(_stageState, 0, sizeof(_stageState));
	memset(_transforms, 0, sizeof(_transforms));

	for (int32 i = 0; i < 3; i++) {
		for (int32 j = 0; j < 4; j++) {
			_transforms[i][5 * j] = 1.0f;
		}
	}

	_renderState[kHwStateTexturePerspective] = 1;
	_renderState[kHwStateZEnable] = 1;
	_renderState[kHwStateZWriteEnable] = 1;
	_renderState[kHwStateZFunc] = kHwCompareLessEqual;
	_renderState[kHwStateCullMode] = kHwCullCounterClockwise;
	_renderState[kHwStateFillMode] = kHwFillSolid;
	_renderState[kHwStateShadeMode] = 2;
	_renderState[kHwStateSrcBlend] = kHwBlendOne;
	_renderState[kHwStateDestBlend] = kHwBlendZero;
	_renderState[kHwStateAlphaFunc] = kHwCompareAlways;
	_renderState[kHwStateTextureFactor] = 0xFFFFFFFF;

	for (int32 stage = 0; stage < kHwStageCount; stage++) {
		_stageState[stage][kHwStageColorOp] = stage == 0 ? kHwOpModulate : kHwOpDisable;
		_stageState[stage][kHwStageColorArg1] = kHwArgTexture;
		_stageState[stage][kHwStageColorArg2] = kHwArgCurrent;
		_stageState[stage][kHwStageAlphaOp] = stage == 0 ? kHwOpSelectArg1 : kHwOpDisable;
		_stageState[stage][kHwStageAlphaArg1] = kHwArgTexture;
		_stageState[stage][kHwStageAlphaArg2] = kHwArgCurrent;
		_stageState[stage][kHwStageAddress] = kHwAddressWrap;
		_stageState[stage][kHwStageAddressU] = kHwAddressWrap;
		_stageState[stage][kHwStageAddressV] = kHwAddressWrap;
		_stageState[stage][kHwStageMagFilter] = kHwFilterPoint;
		_stageState[stage][kHwStageMinFilter] = kHwFilterPoint;
	}
}

HwDeviceBase::~HwDeviceBase() {
	for (uint32 i = 0; i < _textures.size(); i++) {
		_textures[i]->detach();
	}

	_textures.clear();
}

void HwDeviceBase::projectionChanged() {
}

uint32 HwDeviceBase::getExtraRasterCaps() const {
	return 0;
}

void HwDeviceBase::unregisterTexture(HwTextureBase *texture) {
	for (uint32 i = 0; i < _textures.size(); i++) {
		if (_textures[i] == texture) {
			_textures.remove_at(i);
			_textureBytes -= texture->getByteSize();
			break;
		}
	}

	if (_texture == texture) {
		_texture = nullptr;
	}
}

float HwDeviceBase::bitsToFloat(uint32 bits) {
	float value;

	memcpy(&value, &bits, sizeof(float));
	return value;
}

void HwDeviceBase::fillDescriptor(uint32 *descriptor, int32 kind) {
	descriptor[0] = 32;
	descriptor[2] = 0;

	switch (kind) {
	case kHwTexelXrgb8888:
		descriptor[1] = kHwFormatRgb;
		descriptor[3] = 32;
		descriptor[4] = 0x00FF0000;
		descriptor[5] = 0x0000FF00;
		descriptor[6] = 0x000000FF;
		descriptor[7] = 0;
		break;

	case kHwTexelArgb8888:
		descriptor[1] = kHwFormatRgb | kHwFormatAlpha;
		descriptor[3] = 32;
		descriptor[4] = 0x00FF0000;
		descriptor[5] = 0x0000FF00;
		descriptor[6] = 0x000000FF;
		descriptor[7] = 0xFF000000;
		break;

	case kHwTexelRgb565:
		descriptor[1] = kHwFormatRgb;
		descriptor[3] = 16;
		descriptor[4] = 0xF800;
		descriptor[5] = 0x07E0;
		descriptor[6] = 0x001F;
		descriptor[7] = 0;
		break;

	case kHwTexelXrgb1555:
		descriptor[1] = kHwFormatRgb;
		descriptor[3] = 16;
		descriptor[4] = 0x7C00;
		descriptor[5] = 0x03E0;
		descriptor[6] = 0x001F;
		descriptor[7] = 0;
		break;

	case kHwTexelArgb1555:
		descriptor[1] = kHwFormatRgb | kHwFormatAlpha;
		descriptor[3] = 16;
		descriptor[4] = 0x7C00;
		descriptor[5] = 0x03E0;
		descriptor[6] = 0x001F;
		descriptor[7] = 0x8000;
		break;

	default:
		descriptor[1] = kHwFormatRgb | kHwFormatAlpha;
		descriptor[3] = 16;
		descriptor[4] = 0x0F00;
		descriptor[5] = 0x00F0;
		descriptor[6] = 0x000F;
		descriptor[7] = 0xF000;
		break;
	}
}

void HwDeviceBase::getDeviceDesc(HwDeviceDesc *description) {
	memset(description, 0, sizeof(HwDeviceDesc));
	description->hardwareDesc = true;
	description->minTextureWidth = 1;
	description->minTextureHeight = 1;
	description->maxTextureWidth = kHwMaxTextureSize;
	description->maxTextureHeight = kHwMaxTextureSize;
	description->maxTextureBlendStages = 1;
	description->videoMemoryBytes = kHwVideoMemory;
	description->rasterCaps = 0x10 | getExtraRasterCaps();
	description->textureCaps = 0x1 | 0x2 | 0x4;
	description->textureAddressCaps = 0x1 | 0x2 | 0x4;
}

bool HwDeviceBase::bindWindow(void *window, bool fullscreen, bool fpuSetup) {
	return true;
}

int32 HwDeviceBase::getDisplayBits() {
	return _colorBits == 32 ? 32 : 16;
}

bool HwDeviceBase::setDisplayMode(int32 width, int32 height, int32 bits, int32 refreshRate, bool standardMode) {
	if (bits == 32) {
		_colorBits = 32;
	} else if (bits == 16) {
		_colorBits = _colorBits == 15 ? 15 : 16;
	} else {
		return false;
	}

	return true;
}

bool HwDeviceBase::createSurfaces(int32 width, int32 height, bool fullscreen, bool stereo) {
	if (width <= 0 || height <= 0) {
		warning("HwDeviceBase::createSurfaces(): invalid size %d x %d", width, height);
		return false;
	}

	_width = width;
	_height = height;
	_surfacesCreated = createBackBuffer(width, height);
	return _surfacesCreated;
}

void HwDeviceBase::setBackBuffer(const HwPixelLayout &layout, const uint32 *descriptor, int32 pitch) {
	_backLayout = layout;
	_backPitch = pitch;

	for (int32 i = 0; i < 8; i++) {
		_backDescriptor[i] = descriptor[i];
	}
}

void HwDeviceBase::getBackBufferInfo(int32 *width, int32 *height, int32 *pitch, uint32 *descriptor) {
	if (!_surfacesCreated) {
		warning("HwDeviceBase::getBackBufferInfo(): no back buffer");
	}

	*width = _width;
	*height = _height;
	*pitch = _backPitch;

	for (int32 i = 0; i < 8; i++) {
		descriptor[i] = _backDescriptor[i];
	}
}

bool HwDeviceBase::createDepthBuffer(int32 bitsPerPixel, bool videoMemory, bool stereo) {
	_depthBuffer = true;
	return true;
}

void HwDeviceBase::restoreSurfaces() {
}

int32 HwDeviceBase::getTextureFormatCount() {
	return _colorBits == 32 ? 2 : 5;
}

void HwDeviceBase::getTextureFormat(int32 index, uint32 *descriptor) {
	static const int32 kinds32[2] = { kHwTexelXrgb8888, kHwTexelArgb8888 };
	static const int32 kinds16[5] = { kHwTexelRgb565, kHwTexelArgb1555, kHwTexelArgb4444, kHwTexelXrgb8888, kHwTexelArgb8888 };
	static const int32 kinds15[5] = { kHwTexelXrgb1555, kHwTexelArgb1555, kHwTexelArgb4444, kHwTexelXrgb8888, kHwTexelArgb8888 };

	if (index < 0 || index >= getTextureFormatCount()) {
		warning("HwDeviceBase::getTextureFormat(): index %d out of range", index);
		memset(descriptor, 0, 8 * sizeof(uint32));
		return;
	}

	if (_colorBits == 32) {
		fillDescriptor(descriptor, kinds32[index]);
	} else if (_colorBits == 16) {
		fillDescriptor(descriptor, kinds16[index]);
	} else {
		fillDescriptor(descriptor, kinds15[index]);
	}
}

HwTexture *HwDeviceBase::createTexture(int32 width, int32 height, const uint32 *descriptor, int32 flag) {
	if (!descriptor || width <= 0 || height <= 0 || width > kHwMaxTextureSize || height > kHwMaxTextureSize) {
		warning("HwDeviceBase::createTexture(): invalid texture size %d x %d", width, height);
		return nullptr;
	}

	if ((width & (width - 1)) != 0 || (height & (height - 1)) != 0) {
		warning("HwDeviceBase::createTexture(): texture size %d x %d is not a power of two", width, height);
		return nullptr;
	}

	HwPixelLayout layout;

	layout.set(descriptor);

	if (!layout.valid) {
		warning("HwDeviceBase::createTexture(): unsupported texture format");
		return nullptr;
	}

	HwTextureBase *texture = newTexture(width, height, descriptor);
	if (!texture) {
		return nullptr;
	}

	_textures.push_back(texture);
	_textureBytes += texture->getByteSize();
	return texture;
}

bool HwDeviceBase::queryVideoMemory(int32 *total, int32 *available) {
	int32 left = kHwVideoMemory - _textureBytes;
	if (left < 0) {
		left = 0;
	}

	if (total) {
		*total = kHwVideoMemory;
	}

	if (available) {
		*available = left;
	}

	return true;
}

int32 HwDeviceBase::setViewport(int32 x, int32 y, int32 width, int32 height) {
	if ((x != 0 || y != 0 || width != _width || height != _height) && (_warnings & kHwWarnViewport) == 0) {
		_warnings |= kHwWarnViewport;
		warning("HwDeviceBase::setViewport(): a viewport smaller than the back buffer is not supported");
	}

	return kHwOk;
}

int32 HwDeviceBase::setRenderState(uint32 state, uint32 value) {
	if (state >= (uint32)kHwStateCount) {
		warning("HwDeviceBase::setRenderState(): unknown render state %u", state);
		return kHwFailure;
	}

	_renderState[state] = value;
	return kHwOk;
}

int32 HwDeviceBase::setTextureStageState(int32 stage, int32 type, uint32 value) {
	if (type < 0 || type >= kHwStageStateCount) {
		warning("HwDeviceBase::setTextureStageState(): unknown stage state %d", type);
		return kHwFailure;
	}

	if (stage < 0 || stage >= 8) {
		warning("HwDeviceBase::setTextureStageState(): unknown stage %d", stage);
		return kHwFailure;
	}

	if (stage >= kHwStageCount) {
		return kHwOk;
	}

	_stageState[stage][type] = value;

	if (type == kHwStageAddress) {
		_stageState[stage][kHwStageAddressU] = value;
		_stageState[stage][kHwStageAddressV] = value;
	}

	return kHwOk;
}

int32 HwDeviceBase::setTexture(int32 stage, HwTexture *texture) {
	if (stage < 0 || stage >= 8) {
		warning("HwDeviceBase::setTexture(): unknown stage %d", stage);
		return kHwFailure;
	}

	if (stage == 0) {
		_texture = static_cast<HwTextureBase *>(texture);
	}

	return kHwOk;
}

int32 HwDeviceBase::setMaterial(const float *material) {
	return kHwOk;
}

int32 HwDeviceBase::setTransform(int32 state, const float *matrix) {
	if (state < kHwTransformWorld || state > kHwTransformProjection) {
		warning("HwDeviceBase::setTransform(): unknown transform state %d", state);
		return kHwFailure;
	}

	float *target = _transforms[state - 1];

	for (int32 i = 0; i < 16; i++) {
		target[i] = matrix[i];
	}

	if (state == kHwTransformProjection) {
		_projectionScale = matrix[10];
		_projectionOffset = -matrix[14];
		_projectionKnown = isFiniteValue(_projectionScale) && isFiniteValue(_projectionOffset) && _projectionScale != 0.0f && _projectionOffset != 0.0f;
		projectionChanged();
	}

	return kHwOk;
}

bool HwDeviceBase::isDepthTestActive() const {
	return _depthBuffer && _renderState[kHwStateZEnable] != 0;
}

bool HwDeviceBase::isDepthWriteActive() const {
	return isDepthTestActive() && _renderState[kHwStateZWriteEnable] != 0;
}

void HwDeviceBase::resolveAlphaTest(HwAlphaTest *test) {
	test->enabled = _renderState[kHwStateAlphaTestEnable] != 0;
	test->function = _renderState[kHwStateAlphaFunc];
	test->reference = _renderState[kHwStateAlphaRef] & 0xFF;

	if (_renderState[kHwStateColorKeyEnable] == 0 || !_texture || !_texture->hasColorKey()) {
		return;
	}

	if (!test->enabled) {
		test->enabled = true;
		test->function = kHwCompareGreaterEqual;
		test->reference = 1;
	} else if (test->function == kHwCompareGreaterEqual) {
		if (test->reference < 1) {
			test->reference = 1;
		}
	} else if ((_warnings & kHwWarnAlphaTest) == 0) {
		_warnings |= kHwWarnAlphaTest;
		warning("HwDeviceBase::resolveAlphaTest(): the colour key cannot be combined with alpha function %u", test->function);
	}
}

struct HwClipVertex {
	HwVertex source;
	float x;
	float y;
	float z;
	float w;
	bool created;
};

static uint32 interpolateColor(uint32 first, uint32 second, float fraction) {
	uint32 result = 0;

	for (int32 shift = 0; shift < 32; shift += 8) {
		float low = (float)((first >> shift) & 0xFF);
		float high = (float)((second >> shift) & 0xFF);
		float value = low + (high - low) * fraction + 0.5f;

		if (value < 0.0f) {
			value = 0.0f;
		}

		if (value > 255.0f) {
			value = 255.0f;
		}

		result |= (uint32)value << shift;
	}

	return result;
}

static void interpolateClipVertex(const HwClipVertex &first, const HwClipVertex &second, float fraction, HwClipVertex *result) {
	result->source = first.source;
	result->source.diffuse = interpolateColor(first.source.diffuse, second.source.diffuse, fraction);
	result->source.specular = interpolateColor(first.source.specular, second.source.specular, fraction);
	result->source.u = first.source.u + (second.source.u - first.source.u) * fraction;
	result->source.v = first.source.v + (second.source.v - first.source.v) * fraction;
	result->x = first.x + (second.x - first.x) * fraction;
	result->y = first.y + (second.y - first.y) * fraction;
	result->z = first.z + (second.z - first.z) * fraction;
	result->w = first.w + (second.w - first.w) * fraction;
	result->created = true;
}

static float planeDistance(const HwClipVertex &vertex, int32 plane) {
	if (plane == 0) {
		return vertex.z;
	}

	return vertex.w - vertex.z;
}

static int32 clipPolygon(const HwClipVertex *input, int32 count, int32 plane, HwClipVertex *output) {
	int32 written = 0;

	for (int32 i = 0; i < count; i++) {
		const HwClipVertex &current = input[i];
		const HwClipVertex &next = input[(i + 1) % count];
		float currentDistance = planeDistance(current, plane);
		float nextDistance = planeDistance(next, plane);
		bool currentInside = currentDistance >= 0.0f;
		bool nextInside = nextDistance >= 0.0f;

		if (currentInside) {
			output[written] = current;
			written++;
		}

		if (currentInside != nextInside) {
			interpolateClipVertex(current, next, currentDistance / (currentDistance - nextDistance), &output[written]);
			written++;
		}
	}

	return written;
}

int32 HwDeviceBase::buildTriangles(const HwVertex *vertices, int32 count) {
	_translucent = false;

	if (!vertices || count < 3) {
		return 0;
	}

	if (_triangles.size() < (uint32)count * 3) {
		_triangles.resize((uint32)count * 3);
	}

	bool flat = _renderState[kHwStateShadeMode] == 1;
	bool wrapU = _renderState[kHwStateWrapU] != 0;
	bool wrapV = _renderState[kHwStateWrapV] != 0;
	int32 written = 0;
	int32 dropped = 0;

	if ((wrapU || wrapV) && (_warnings & kHwWarnWrap) == 0) {
		_warnings |= kHwWarnWrap;
		warning("HwDeviceBase::buildTriangles(): texture wrap interpolation is emulated per triangle");
	}

	for (int32 base = 0; base + 3 <= count; base += 3) {
		const HwVertex *source = &vertices[base];
		if (source[0].rhw == 0.0f || source[1].rhw == 0.0f || source[2].rhw == 0.0f) {
			continue;
		}

		bool valid = true;

		for (int32 corner = 0; corner < 3; corner++) {
			if (!isFiniteValue(source[corner].x) || !isFiniteValue(source[corner].y) || !isFiniteValue(source[corner].z) || !isFiniteValue(source[corner].rhw)) {
				valid = false;
			}
		}

		if (!valid) {
			dropped++;
			continue;
		}

		HwClipVertex polygon[5];
		HwClipVertex scratch[5];

		for (int32 corner = 0; corner < 3; corner++) {
			polygon[corner].source = source[corner];
			polygon[corner].created = false;
		}

		if (flat) {
			polygon[1].source.diffuse = polygon[0].source.diffuse;
			polygon[2].source.diffuse = polygon[0].source.diffuse;
		}

		if (wrapU) {
			unwrapCoordinate(polygon[0].source.u, &polygon[1].source.u);
			unwrapCoordinate(polygon[0].source.u, &polygon[2].source.u);
		}

		if (wrapV) {
			unwrapCoordinate(polygon[0].source.v, &polygon[1].source.v);
			unwrapCoordinate(polygon[0].source.v, &polygon[2].source.v);
		}

		bool inside = true;

		for (int32 corner = 0; corner < 3; corner++) {
			const HwVertex &vertex = polygon[corner].source;

			if (vertex.rhw < 0.0f || vertex.z < 0.0f || vertex.z > 1.0f) {
				inside = false;
			}
		}

		int32 polygonCount = 3;

		if (!inside) {
			for (int32 corner = 0; corner < 3; corner++) {
				const HwVertex &vertex = polygon[corner].source;
				float depth = 1.0f / vertex.rhw;

				polygon[corner].x = (2.0f * vertex.x / (float)_width - 1.0f) * depth;
				polygon[corner].y = (1.0f - 2.0f * vertex.y / (float)_height) * depth;
				polygon[corner].z = vertex.z * depth;
				polygon[corner].w = depth;
			}

			polygonCount = clipPolygon(polygon, 3, 0, scratch);
			if (polygonCount >= 3) {
				polygonCount = clipPolygon(scratch, polygonCount, 1, polygon);
			}

			if (polygonCount < 3) {
				continue;
			}

			bool usable = true;

			for (int32 corner = 0; corner < polygonCount; corner++) {
				if (!(polygon[corner].w > 0.0f)) {
					usable = false;
				}
			}

			if (!usable) {
				if ((_warnings & kHwWarnDivide) == 0) {
					_warnings |= kHwWarnDivide;
					warning("HwDeviceBase::buildTriangles(): clipped vertex with a zero w");
				}

				continue;
			}
		}

		for (int32 fan = 1; fan + 1 < polygonCount; fan++) {
			HwVertex *target = &_triangles[(uint32)written];
			int32 indices[3] = { 0, fan, fan + 1 };

			for (int32 corner = 0; corner < 3; corner++) {
				const HwClipVertex &clipped = polygon[indices[corner]];

				target[corner] = clipped.source;

				if (clipped.created) {
					float inverse = 1.0f / clipped.w;

					target[corner].x = (clipped.x * inverse + 1.0f) * 0.5f * (float)_width;
					target[corner].y = (1.0f - clipped.y * inverse) * 0.5f * (float)_height;
					target[corner].z = clipped.z * inverse;
					target[corner].rhw = inverse;
				}

				if ((target[corner].diffuse >> 24) != 0xFF) {
					_translucent = true;
				}
			}

			written += 3;
		}
	}

	if (dropped != 0 && (_warnings & kHwWarnDropped) == 0) {
		_warnings |= kHwWarnDropped;
		warning("HwDeviceBase::buildTriangles(): triangles with a non-finite vertex are dropped");
	}

	return written;
}

static void describeArgument(bool alphaChannel, uint32 argument, int32 *source, int32 *operand) {
	switch (argument & kHwArgMask) {
	case kHwArgTexture:
		*source = kHwSourceTexture;
		break;

	case kHwArgFactor:
		*source = kHwSourceConstant;
		break;

	default:
		*source = kHwSourcePrimary;
		break;
	}

	bool complement = (argument & kHwArgComplement) != 0;
	bool replicate = (argument & kHwArgAlphaReplicate) != 0;
	if (alphaChannel || replicate) {
		*operand = complement ? kHwOperandOneMinusAlpha : kHwOperandAlpha;
	} else {
		*operand = complement ? kHwOperandOneMinusColor : kHwOperandColor;
	}
}

void HwDeviceBase::describeCombine(bool alphaChannel, uint32 operation, uint32 argument1, uint32 argument2, HwCombine *combine) {
	int32 firstSource;
	int32 firstOperand;
	int32 secondSource;
	int32 secondOperand;
	int32 used = 2;

	describeArgument(alphaChannel, argument1, &firstSource, &firstOperand);
	describeArgument(alphaChannel, argument2, &secondSource, &secondOperand);

	combine->function = kHwCombineModulate;
	combine->source[0] = firstSource;
	combine->operand[0] = firstOperand;
	combine->source[1] = secondSource;
	combine->operand[1] = secondOperand;
	combine->source[2] = kHwSourcePrimary;
	combine->operand[2] = kHwOperandAlpha;
	combine->scale = 1;
	combine->supported = true;
	combine->usesTexture = false;

	switch (operation) {
	case kHwOpSelectArg1:
		combine->function = kHwCombineReplace;
		used = 1;
		break;

	case kHwOpSelectArg2:
		combine->function = kHwCombineReplace;
		combine->source[0] = secondSource;
		combine->operand[0] = secondOperand;
		used = 1;
		break;

	case kHwOpModulate:
		break;

	case kHwOpModulate2x:
		combine->scale = 2;
		break;

	case kHwOpModulate4x:
		combine->scale = 4;
		break;

	case kHwOpAdd:
		combine->function = kHwCombineAdd;
		break;

	case kHwOpAddSigned:
		combine->function = kHwCombineAddSigned;
		break;

	case kHwOpAddSigned2x:
		combine->function = kHwCombineAddSigned;
		combine->scale = 2;
		break;

	case kHwOpSubtract:
		combine->function = kHwCombineSubtract;
		break;

	case kHwOpBlendDiffuseAlpha:
	case kHwOpBlendCurrentAlpha:
		combine->function = kHwCombineInterpolate;
		combine->source[2] = kHwSourcePrimary;
		used = 3;
		break;

	case kHwOpBlendTextureAlpha:
		combine->function = kHwCombineInterpolate;
		combine->source[2] = kHwSourceTexture;
		used = 3;
		break;

	case kHwOpBlendFactorAlpha:
		combine->function = kHwCombineInterpolate;
		combine->source[2] = kHwSourceConstant;
		used = 3;
		break;

	default:
		combine->supported = false;
		break;
	}

	for (int32 i = 0; i < used; i++) {
		if (combine->source[i] == kHwSourceTexture) {
			combine->usesTexture = true;
		}
	}
}

void HwDeviceBase::describeStage(HwStagePlan *plan) {
	const uint32 *stage = _stageState[0];

	plan->constant = _renderState[kHwStateTextureFactor];
	plan->enabled = stage[kHwStageColorOp] != kHwOpDisable;
	describeCombine(false, stage[kHwStageColorOp], stage[kHwStageColorArg1], stage[kHwStageColorArg2], &plan->color);

	if (stage[kHwStageAlphaOp] == kHwOpDisable) {
		describeCombine(true, kHwOpSelectArg1, kHwArgCurrent, kHwArgCurrent, &plan->alpha);
	} else {
		describeCombine(true, stage[kHwStageAlphaOp], stage[kHwStageAlphaArg1], stage[kHwStageAlphaArg2], &plan->alpha);
	}

	if (plan->enabled && (!plan->color.supported || !plan->alpha.supported) && (_warnings & kHwWarnStageOp) == 0) {
		_warnings |= kHwWarnStageOp;
		warning("HwDeviceBase::describeStage(): unsupported texture stage operation %u / %u, modulate is used", stage[kHwStageColorOp], stage[kHwStageAlphaOp]);
	}
}

int32 HwDeviceBase::blitMemory(const int32 *destinationRect, const uint8 *source, const uint32 *sourceFormat, int32 sourceWidth, int32 sourceHeight, int32 sourcePitch, const int32 *sourceRect, int32 colorKey, bool wait) {
	if (!_surfacesCreated || !_backLayout.valid) {
		return kHwFailure;
	}

	if (!source || !sourceFormat || !destinationRect || !sourceRect) {
		warning("HwDeviceBase::blitMemory(): missing argument");
		return kHwFailure;
	}

	int32 destinationLeft = destinationRect[0];
	int32 destinationTop = destinationRect[1];
	int32 destinationRight = destinationRect[2];
	int32 destinationBottom = destinationRect[3];
	int32 sourceLeft = sourceRect[0];
	int32 sourceTop = sourceRect[1];
	int32 sourceRight = sourceRect[2];
	int32 sourceBottom = sourceRect[3];
	if (destinationLeft >= destinationRight || destinationTop >= destinationBottom || sourceLeft >= sourceRight || sourceTop >= sourceBottom) {
		return kHwErrorInvalidRect;
	}

	if (destinationLeft < 0 || destinationTop < 0 || destinationRight > _width || destinationBottom > _height) {
		return kHwErrorInvalidRect;
	}

	if (sourceLeft < 0 || sourceTop < 0 || sourceRight > sourceWidth || sourceBottom > sourceHeight) {
		return kHwErrorInvalidRect;
	}

	HwPixelLayout sourceLayout;

	sourceLayout.set(sourceFormat);

	if (!sourceLayout.valid) {
		warning("HwDeviceBase::blitMemory(): unsupported source format");
		return kHwFailure;
	}

	int32 pitch = 0;
	uint8 *target = lockSurface(false, false, &pitch);
	if (!target) {
		return kHwFailure;
	}

	int32 destinationWidth = destinationRight - destinationLeft;
	int32 destinationHeight = destinationBottom - destinationTop;
	int32 sourceSpanX = sourceRight - sourceLeft;
	int32 sourceSpanY = sourceBottom - sourceTop;
	bool sameFormat = memcmp(sourceFormat, _backDescriptor, 8 * sizeof(uint32)) == 0;
	bool keyed = colorKey >= 0;
	uint32 keyValue = (uint32)colorKey & sourceLayout.colorMask();
	uint32 keyMask = sourceLayout.colorMask();
	int32 targetBytes = _backLayout.bytes;
	Common::Array<int32> columns((uint32)destinationWidth);

	for (int32 i = 0; i < destinationWidth; i++) {
		columns[(uint32)i] = sourceLeft + (int32)(((int64)i * sourceSpanX) / destinationWidth);
	}

	for (int32 row = 0; row < destinationHeight; row++) {
		int32 sourceY = sourceTop + (int32)(((int64)row * sourceSpanY) / destinationHeight);
		const uint8 *sourceRow = source + (ptrdiff_t)sourceY * sourcePitch;
		uint8 *targetRow = target + (ptrdiff_t)(destinationTop + row) * pitch + destinationLeft * targetBytes;

		for (int32 column = 0; column < destinationWidth; column++) {
			uint32 raw = sourceLayout.readPixel(sourceRow + columns[(uint32)column] * sourceLayout.bytes);
			if (keyed && (raw & keyMask) == keyValue) {
				continue;
			}

			if (sameFormat) {
				_backLayout.writePixel(targetRow + column * targetBytes, raw);
			} else {
				uint32 converted = _backLayout.compose(sourceLayout.channel(raw, 0), sourceLayout.channel(raw, 1), sourceLayout.channel(raw, 2), sourceLayout.channel(raw, 3));

				_backLayout.writePixel(targetRow + column * targetBytes, converted);
			}
		}
	}

	unlockSurface(false);
	return kHwOk;
}

class ScummVmDeviceFactory : public HwDeviceFactory {
public:
	ScummVmDeviceFactory(HwBackEnd backEnd, int32 colorBits);

	int32 getDriverCount() override;
	void getDriver(int32 index, HwDriverDesc *driver) override;
	int32 getDriverModeCount(int32 driver) override;
	void getDriverMode(int32 driver, int32 mode, DisplayModeRecord *record) override;
	int32 getRenderDeviceCount(int32 driver) override;
	void getRenderDevice(int32 driver, int32 index, HwRenderDeviceDesc *device) override;
	HwDevice *createDevice(int32 driver, int32 renderDevice) override;

private:
	HwBackEnd _backEnd;
	int32 _colorBits;
};

ScummVmDeviceFactory::ScummVmDeviceFactory(HwBackEnd backEnd, int32 colorBits) : _backEnd(backEnd), _colorBits(colorBits) {
}

int32 ScummVmDeviceFactory::getDriverCount() {
	return 1;
}

void ScummVmDeviceFactory::getDriver(int32 index, HwDriverDesc *driver) {
	memset(driver, 0, sizeof(HwDriverDesc));
	Common::strlcpy(driver->name, "scummvm", sizeof(driver->name));
	Common::strlcpy(driver->description, "ScummVM", sizeof(driver->description));
	driver->primary = true;
	driver->windowedCapable = true;
}

int32 ScummVmDeviceFactory::getDriverModeCount(int32 driver) {
	return (int32)ARRAYSIZE(kHwModes);
}

void ScummVmDeviceFactory::getDriverMode(int32 driver, int32 mode, DisplayModeRecord *record) {
	if (mode < 0 || mode >= (int32)ARRAYSIZE(kHwModes)) {
		warning("ScummVmDeviceFactory::getDriverMode(): mode %d out of range", mode);
		return;
	}

	record->width = (uint32)kHwModes[mode].width;
	record->height = (uint32)kHwModes[mode].height;
	record->refreshRate = 60;
	record->bitsPerPixel = (uint32)kHwModes[mode].bits;
	record->caps2 = 0;
	HwDeviceBase::fillDescriptor(record->pixelFormat, kHwModes[mode].bits == 32 ? kHwTexelXrgb8888 : kHwTexelRgb565);
}

int32 ScummVmDeviceFactory::getRenderDeviceCount(int32 driver) {
	return 1;
}

void ScummVmDeviceFactory::getRenderDevice(int32 driver, int32 index, HwRenderDeviceDesc *device) {
	memset(device, 0, sizeof(HwRenderDeviceDesc));
	Common::strlcpy(device->name, _backEnd == kHwBackEndOpenGl ? "ScummVM OpenGL" : "ScummVM TinyGL", sizeof(device->name));
	device->kind = kHwRendererHardware;
	device->hardwareRaster = true;
	device->hardwareTransform = false;
	device->renderBitDepths = 0x100 | 0x400;
}

HwDevice *ScummVmDeviceFactory::createDevice(int32 driver, int32 renderDevice) {
	if (_backEnd == kHwBackEndOpenGl) {
		return createOpenGlDevice(_colorBits);
	}

	if (_backEnd == kHwBackEndTinyGl) {
		return createTinyGlDevice(_colorBits);
	}

	return nullptr;
}

bool selectHwBackEnd(HwBackEnd *backEnd) {
	uint32 supported = 0;

#if defined(USE_OPENGL_GAME)
	supported |= Graphics::kRendererTypeOpenGL;
#endif
#if defined(USE_TINYGL)
	supported |= Graphics::kRendererTypeTinyGL;
#endif

	*backEnd = kHwBackEndNone;

	if ((Graphics::Renderer::getAvailableTypes() & supported) == 0) {
		return false;
	}

	Graphics::RendererType desired = Graphics::Renderer::parseTypeCode(ConfMan.get("renderer"));
	Graphics::RendererType matching = Graphics::Renderer::getBestMatchingAvailableType(desired, supported);
	if (matching == Graphics::kRendererTypeOpenGL) {
		*backEnd = kHwBackEndOpenGl;
	} else if (matching == Graphics::kRendererTypeTinyGL) {
		*backEnd = kHwBackEndTinyGl;
	}

	return *backEnd != kHwBackEndNone;
}

bool initHwGraphics(HwBackEnd backEnd, int32 width, int32 height) {
	if (backEnd == kHwBackEndOpenGl) {
#if defined(USE_OPENGL_GAME)
		initGraphics3d(width, height);
		return true;
#else
		return false;
#endif
	}

	if (backEnd == kHwBackEndTinyGl) {
		Common::List<Graphics::PixelFormat> formats;

		formats.push_back(Graphics::PixelFormat::createFormatBGRA32());
		formats.push_back(Graphics::PixelFormat::createFormatRGBA32());
		initGraphics(width, height, formats);
		return true;
	}

	return false;
}

HwDeviceFactory *createHwDeviceFactory(HwBackEnd backEnd, int32 colorBits) {
	if (backEnd != kHwBackEndTinyGl && backEnd != kHwBackEndOpenGl) {
		return nullptr;
	}

	return new ScummVmDeviceFactory(backEnd, colorBits);
}

} // End of namespace E3d
} // End of namespace ZeroComico
