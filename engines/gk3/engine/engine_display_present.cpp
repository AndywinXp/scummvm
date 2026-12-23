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

#include "common/system.h"
#include "common/textconsole.h"
#include "engines/util.h"
#include "graphics/pixelformat.h"

#include "gk3/gk3.h"
#include "gk3/base/rect.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_vertex.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/graphics/hw_renderer/hw_render_state.h"
#include "gk3/graphics/soft_light_tables.h"
#include "gk3/graphics/soft_multiply_tables.h"
#include "gk3/sound/g_sound_mgr.h"

namespace Gk3 {

static const uint16 kBaseGammaRampRed[256] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 256, 256, 256, 256, 256,
	256, 256, 256, 512, 512, 512, 512, 512,
	512, 768, 768, 768, 768, 1024, 1024, 1024,
	1024, 1280, 1280, 1280, 1536, 1536, 1536, 1792,
	1792, 1792, 2048, 2048, 2048, 2304, 2304, 2304,
	2560, 2560, 2816, 2816, 3072, 3072, 3072, 3328,
	3328, 3584, 3584, 3840, 3840, 4096, 4096, 4352,
	4352, 4608, 4608, 4864, 5120, 5120, 5376, 5376,
	5632, 5888, 5888, 6144, 6144, 6400, 6656, 6656,
	6912, 7168, 7168, 7424, 7680, 7936, 7936, 8192,
	8448, 8448, 8704, 8960, 9216, 9472, 9472, 9728,
	9984, 10240, 10496, 10496, 10752, 11008, 11264, 11520,
	11776, 12032, 12032, 12288, 12544, 12800, 13056, 13312,
	13568, 13824, 14080, 14336, 14592, 14848, 15104, 15360,
	15616, 15872, 16128, 16384, 16640, 16896, 17152, 17408,
	17664, 17920, 18176, 18432, 18688, 18944, 19456, 19712,
	19968, 20224, 20480, 20736, 20992, 21504, 21760, 22016,
	22272, 22528, 23040, 23296, 23552, 23808, 24320, 24576,
	24832, 25088, 25600, 25856, 26112, 26624, 26880, 27136,
	27648, 27904, 28160, 28672, 28928, 29184, 29696, 29952,
	30208, 30720, 30976, 31488, 31744, 32256, 32512, 32768,
	33280, 33536, 34048, 34304, 34816, 35072, 35584, 35840,
	36352, 36864, 37120, 37632, 37888, 38400, 38656, 39168,
	39680, 39936, 40448, 40704, 41216, 41728, 41984, 42496,
	43008, 43264, 43776, 44288, 44544, 45056, 45568, 45824,
	46336, 46848, 47360, 47616, 48128, 48640, 49152, 49408,
	49920, 50432, 50944, 51456, 51968, 52224, 52736, 53248,
	53760, 54272, 54784, 55296, 55552, 56064, 56576, 57088,
	57600, 58112, 58624, 59136, 59648, 60160, 60672, 61184,
	61696, 62208, 62720, 63232, 63744, 64256, 64768, 65280
};

static const uint16 kBaseGammaRampGreen[256] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 256, 256, 256, 256, 256,
	256, 256, 256, 512, 512, 512, 512, 512,
	768, 768, 768, 768, 1024, 1024, 1024, 1024,
	1280, 1280, 1280, 1280, 1536, 1536, 1536, 1792,
	1792, 1792, 2048, 2048, 2048, 2304, 2304, 2560,
	2560, 2560, 2816, 2816, 3072, 3072, 3328, 3328,
	3328, 3584, 3584, 3840, 3840, 4096, 4096, 4352,
	4352, 4608, 4864, 4864, 5120, 5120, 5376, 5376,
	5632, 5888, 5888, 6144, 6144, 6400, 6656, 6656,
	6912, 7168, 7168, 7424, 7680, 7680, 7936, 8192,
	8192, 8448, 8704, 8960, 8960, 9216, 9472, 9728,
	9728, 9984, 10240, 10496, 10496, 10752, 11008, 11264,
	11520, 11776, 11776, 12032, 12288, 12544, 12800, 13056,
	13312, 13568, 13568, 13824, 14080, 14336, 14592, 14848,
	15104, 15360, 15616, 15872, 16128, 16384, 16640, 16896,
	17152, 17408, 17664, 17920, 18176, 18432, 18688, 18944,
	19200, 19456, 19712, 20224, 20480, 20736, 20992, 21248,
	21504, 21760, 22016, 22528, 22784, 23040, 23296, 23552,
	23808, 24320, 24576, 24832, 25088, 25600, 25856, 26112,
	26368, 26624, 27136, 27392, 27648, 28160, 28416, 28672,
	28928, 29440, 29696, 29952, 30464, 30720, 30976, 31488,
	31744, 32256, 32512, 32768, 33280, 33536, 34048, 34304,
	34560, 35072, 35328, 35840, 36096, 36608, 36864, 37376,
	37632, 38144, 38400, 38912, 39168, 39680, 39936, 40448,
	40704, 41216, 41472, 41984, 42240, 42752, 43264, 43520,
	44032, 44288, 44800, 45312, 45568, 46080, 46336, 46848,
	47360, 47616, 48128, 48640, 48896, 49408, 49920, 50432,
	50688, 51200, 51712, 51968, 52480, 52992, 53504, 54016,
	54272, 54784, 55296, 55808, 56064, 56576, 57088, 57600,
	58112, 58624, 58880, 59392, 59904, 60416, 60928, 61440,
	61952, 62208, 62720, 63232, 63744, 64256, 64768, 65280
};

static const uint16 kBaseGammaRampBlue[256] = {
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 256, 256, 256,
	256, 256, 256, 256, 256, 512, 512, 512,
	512, 512, 512, 768, 768, 768, 768, 768,
	1024, 1024, 1024, 1024, 1280, 1280, 1280, 1536,
	1536, 1536, 1792, 1792, 1792, 2048, 2048, 2048,
	2304, 2304, 2304, 2560, 2560, 2816, 2816, 2816,
	3072, 3072, 3328, 3328, 3584, 3584, 3840, 3840,
	4096, 4096, 4352, 4352, 4608, 4608, 4864, 4864,
	5120, 5120, 5376, 5632, 5632, 5888, 5888, 6144,
	6400, 6400, 6656, 6912, 6912, 7168, 7424, 7424,
	7680, 7936, 8192, 8192, 8448, 8704, 8960, 8960,
	9216, 9472, 9728, 9728, 9984, 10240, 10496, 10752,
	11008, 11008, 11264, 11520, 11776, 12032, 12288, 12544,
	12800, 13056, 13312, 13312, 13568, 13824, 14080, 14336,
	14592, 14848, 15104, 15360, 15616, 15872, 16128, 16384,
	16640, 17152, 17408, 17664, 17920, 18176, 18432, 18688,
	18944, 19200, 19456, 19968, 20224, 20480, 20736, 20992,
	21504, 21760, 22016, 22272, 22528, 23040, 23296, 23552,
	23808, 24320, 24576, 24832, 25344, 25600, 25856, 26368,
	26624, 26880, 27392, 27648, 27904, 28416, 28672, 28928,
	29440, 29696, 30208, 30464, 30976, 31232, 31744, 32000,
	32256, 32768, 33024, 33536, 33792, 34304, 34816, 35072,
	35584, 35840, 36352, 36608, 37120, 37632, 37888, 38400,
	38656, 39168, 39680, 39936, 40448, 40960, 41216, 41728,
	42240, 42496, 43008, 43520, 44032, 44288, 44800, 45312,
	45824, 46080, 46592, 47104, 47616, 48128, 48640, 48896,
	49408, 49920, 50432, 50944, 51456, 51968, 52224, 52736,
	53248, 53760, 54272, 54784, 55296, 55808, 56320, 56832,
	57344, 57856, 58368, 58880, 59392, 59904, 60416, 60928,
	61440, 61952, 62464, 63232, 63744, 64256, 64768, 65280
};

void Gk3Engine::setupDisplay() {
	_renderOptions = new GRenderOptions();

	if (!setupHardwareDisplay()) {
		leaveOpenGLRendering();

		Graphics::PixelFormat format(2, 5, 6, 5, 0, 11, 5, 0, 0);

		::initGraphics(_startupWidth, _startupHeight, &format);

		if (g_system->getScreenFormat() != format)
			error("Sorry, this program requires support for 16-bit color mode.");

		setRendererKind(true, false);
		setRendererName("Software Rasterizer");
	}

	_usePageFlip = false;
	_flipBackBufferCount = 0;
	_displayFlags |= 0x10;

	_displayPitch = (2 * _startupWidth + 3) & ~3;

	int32 size = _displayPitch * _startupHeight;

	_backBufferPixels = new byte[size];
	memset(_backBufferPixels, 0, size);
	_zBufferPixels = new byte[size];
	fillWords16(_zBufferPixels, 0xFFFFFFFF, size / 2);
	_presentBuffer = new byte[size];
	memset(_presentBuffer, 0, size);

	if (_uiComposite) {
		_uiAlphaPixels = new byte[_startupWidth * _startupHeight];
		memset(_uiAlphaPixels, 0, (size_t)(_startupWidth * _startupHeight));
	}

	_softRowOffsets = (int32 *)allocateCounted(sizeof(int32) * (_startupHeight + 1));

	int32 row = 0;
	int32 offset = 0;

	while (row < _startupHeight) {
		_softRowOffsets[row] = offset;
		offset += _displayPitch;
		row++;
	}

	_softRowOffsets[row] = _softRowOffsets[row - 1];

	_backBufferSurface = new GSurface(true);
	_backBufferSurface->attach(_backBufferPixels, _startupWidth, _startupHeight, _displayPitch);

	if (_uiComposite)
		_backBufferSurface->setAlphaPlane(_uiAlphaPixels, _startupWidth);

	if (!_hardwareRenderer)
		_displayFlags |= 0x20;

	_viewportOrigin = Point(0, 0);

	_softLightTables = new SoftLightTables();
	_softLightTables->buildTables(1.0f);
	_softMultiplyTables = new SoftMultiplyTables();
	_softMultiplyTables->build();
}

void Gk3Engine::releaseDisplay() {
	releaseHardwareDisplay();
	delete _softMultiplyTables;
	_softMultiplyTables = nullptr;
	delete _softLightTables;
	_softLightTables = nullptr;
	delete _backBufferSurface;
	_backBufferSurface = nullptr;
	freeCounted(_softRowOffsets);
	_softRowOffsets = nullptr;
	delete[] _presentBuffer;
	_presentBuffer = nullptr;
	delete[] _frontShadowPixels;
	_frontShadowPixels = nullptr;
	delete[] _zBufferPixels;
	_zBufferPixels = nullptr;
	delete[] _backBufferPixels;
	_backBufferPixels = nullptr;
	delete[] _uiAlphaPixels;
	_uiAlphaPixels = nullptr;
	delete _renderOptions;
	_renderOptions = nullptr;
	_gammaRampActive = false;
}

void Gk3Engine::applyGammaRamp(float gamma) {
	if (!(gamma > 0.0f)) {
		warning("Gk3Engine::applyGammaRamp(): gamma %f is not positive", gamma);
		return;
	}

	if (_hwDevice && getHwRenderState()->presentsComposite && _hwDevice->setGamma(gamma)) {
		_gammaRampActive = false;
		return;
	}

	uint16 ramp[3][256];
	float exponent = 1.0f / gamma;
	double scale = 65535.0 / pow(65535.0, (double)exponent);

	for (int32 i = 0; i < 256; i++) {
		double linearBase = (double)(i * 257);

		ramp[0][i] = (uint16)(int)(float)(pow(linearBase, (double)exponent) * scale);
		ramp[1][i] = (uint16)(int)(float)(pow(linearBase, (double)exponent) * scale);
		ramp[2][i] = (uint16)(int)(float)(pow(linearBase, (double)exponent) * scale);
	}

	for (int32 i = 0; i < 32; i++) {
		int32 index = (i << 3) | (i >> 2);

		_gammaRed[i] = (uint16)((ramp[0][index] >> 11) << 11);
		_gammaBlue[i] = ramp[2][index] >> 11;
	}

	for (int32 i = 0; i < 64; i++) {
		int32 index = (i << 2) | (i >> 4);

		_gammaGreen[i] = (uint16)((ramp[1][index] >> 10) << 5);
	}

	bool identity = true;

	for (int32 i = 0; i < 32; i++) {
		if (_gammaRed[i] != (uint16)(i << 11) || _gammaBlue[i] != i)
			identity = false;
	}

	for (int32 i = 0; i < 64; i++) {
		if (_gammaGreen[i] != (uint16)(i << 5))
			identity = false;
	}

	_gammaRampActive = !identity;
}

void Gk3Engine::presentBackBuffer(const Rect *clientRect) {
	if (!_backBufferPixels) {
		warning("Gk3Engine::presentBackBuffer(): the display is not set up");
		return;
	}

	if (clientRect->left < 0 || clientRect->top < 0 || clientRect->right > _startupWidth || clientRect->bottom > _startupHeight) {
		warning("Gk3Engine::presentBackBuffer(): the client rectangle is outside the back buffer");
		return;
	}

	if (_uiComposite) {
		Rect full(0, 0, _startupWidth, _startupHeight);

		_hwDevice->uploadUi(_backBufferPixels, _displayPitch, _uiAlphaPixels, _startupWidth, &full);
		_hwDevice->presentComposite();

		if (_hwDevice->isContextLost()) {
			recoverFromContextLoss();
			return;
		}

		g_system->updateScreen();
		return;
	}

	int32 width = clientRect->right - clientRect->left;
	int32 height = clientRect->bottom - clientRect->top;
	int32 offset = clientRect->top * _displayPitch + clientRect->left * 2;
	const byte *source = _backBufferPixels + offset;

	if (_gammaRampActive) {
		byte *target = _presentBuffer + offset;

		for (int32 y = 0; y < height; y++) {
			const uint16 *in = (const uint16 *)(source + y * _displayPitch);
			uint16 *out = (uint16 *)(target + y * _displayPitch);

			for (int32 x = 0; x < width; x++) {
				uint16 pixel = in[x];

				out[x] = _gammaRed[pixel >> 11] | _gammaGreen[(pixel >> 5) & 0x3F] | _gammaBlue[pixel & 0x1F];
			}
		}

		source = target;
	}

	bool presentsComposite = false;

	if (_hardwareRenderer) {
		getHwDeviceInfo()->device->present(source, _displayPitch);
		presentsComposite = getHwRenderState()->presentsComposite;
	}

	if (!presentsComposite)
		g_system->copyRectToScreen(source, _displayPitch, clientRect->left, clientRect->top, width, height);
	else if (_frontShadowPixels) {
		for (int32 y = 0; y < height; y++)
			memcpy(_frontShadowPixels + offset + y * _displayPitch, source + y * _displayPitch, 2 * width);
	}

	g_system->updateScreen();
}

int32 Gk3Engine::getFrameRate() const {
	return _frameRate;
}

int32 Gk3Engine::getBaseLayerTime() {
	return getTime();
}

void Gk3Engine::drawRectOutline(int surface, uint32 color, const Rect *rect) {
	Rect top(rect->left, rect->top, rect->right, rect->top + 1);
	Rect bottom(rect->left, rect->bottom - 1, rect->right, rect->bottom);
	Rect left(rect->left, rect->top, rect->left + 1, rect->bottom);
	Rect right(rect->right - 1, rect->top, rect->right, rect->bottom);

	fillSpriteRect(surface, color, &top, nullptr);
	fillSpriteRect(surface, color, &bottom, nullptr);
	fillSpriteRect(surface, color, &left, nullptr);
	fillSpriteRect(surface, color, &right, nullptr);
}

GSoundMgr *Gk3Engine::getSoundMgr() const {
	return _soundMgr;
}

} // End of namespace Gk3
