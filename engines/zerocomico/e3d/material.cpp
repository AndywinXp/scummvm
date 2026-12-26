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

#include "common/endian.h"
#include "common/file.h"
#include "common/path.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "graphics/surface.h"
#include "video/flic_decoder.h"

#include "zerocomico/jfx_stream.h"
#include "zerocomico/jgf_image.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/e3d/material.h"

namespace ZeroComico {
namespace E3d {

static const PixmapBlitFn blitTable4to4[4] = {
	Pixmap::blitCopy4to4,
	Pixmap::blitColorKey4to4,
	Pixmap::blitCopyMaster4to4,
	Pixmap::blitColorKeyMaster4to4
};

static const PixmapBlitFn blitTable4to2[4] = {
	Pixmap::blitCopy4to2,
	Pixmap::blitColorKey4to2,
	Pixmap::blitCopy4to2,
	Pixmap::blitColorKey4to2
};

static const PixmapBlitFn blitTable2to2[4] = {
	Pixmap::blitCopy2to2,
	Pixmap::blitColorKey2to2,
	Pixmap::blitCopy2to2,
	Pixmap::blitColorKey2to2
};

static const PixmapBlitFn blitTableConvert[4] = {
	Pixmap::blitConvert,
	Pixmap::blitConvert,
	Pixmap::blitConvert,
	Pixmap::blitConvert
};

static bool sameFormat(const PixelFormat *first, const PixelFormat *second) {
	if (first->_flags != second->_flags || first->_bitsPerPixel != second->_bitsPerPixel || first->_bytesPerPixel != second->_bytesPerPixel) {
		return false;
	}

	for (int i = 0; i < 4; i++) {
		if (first->_bitCount[i] != second->_bitCount[i] || first->_mask[i] != second->_mask[i] || first->_shift[i] != second->_shift[i]) {
			return false;
		}
	}

	return true;
}

static bool isArgb32(const PixelFormat *format) {
	if (format->_flags != 0 || format->_bitsPerPixel != 32 || format->_bytesPerPixel != 4) {
		return false;
	}

	static const int expectedCount[4] = { 8, 8, 8, 8 };
	static const uint32 expectedMask[4] = { 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000 };
	static const int expectedShift[4] = { 16, 8, 0, 24 };

	for (int i = 0; i < 4; i++) {
		if (format->_bitCount[i] != expectedCount[i] || format->_mask[i] != expectedMask[i] || format->_shift[i] != expectedShift[i]) {
			return false;
		}
	}

	return true;
}

static bool decodeFirstFlcFrame(Common::SeekableReadStream *stream, Graphics::Surface *surface, float *palette) {
	Video::FlicDecoder decoder;

	if (!decoder.loadStream(stream)) {
		return false;
	}

	const Graphics::Surface *frame = decoder.decodeNextFrame();

	if (!frame) {
		return false;
	}

	surface->copyFrom(*frame);

	const byte *source = decoder.getPalette();

	for (int i = 0; i < 256; i++) {
		palette[4 * i] = (float)((double)(source[3 * i] >> 2) * 0.01587301587301587);
		palette[4 * i + 1] = (float)((double)(source[3 * i + 1] >> 2) * 0.01587301587301587);
		palette[4 * i + 2] = (float)((double)(source[3 * i + 2] >> 2) * 0.01587301587301587);
		palette[4 * i + 3] = 0.0f;
	}

	return true;
}

static Common::Path makeGamePath(E3dApi *api, const char *name) {
	Common::String text(name);

	for (uint i = 0; i < text.size(); i++) {
		if (text[i] == '\\') {
			text.setChar('/', i);
		}
	}

	if (!api->_paths._currentDirectory.empty() && !text.empty() && text[0] != '/') {
		Common::String directory(api->_paths._currentDirectory);

		for (uint i = 0; i < directory.size(); i++) {
			if (directory[i] == '\\') {
				directory.setChar('/', i);
			}
		}

		text = directory + "/" + text;
	}

	return Common::Path(text, '/').normalize();
}

RenderStateCache::RenderStateCache() {
	lastAppliedMaterial = nullptr;
	lastFillMode = 0xFFFFF;
	lastZWriteState = 0xFFFFFF;
	lastZFuncMode = 0xFFFFFF;
	zModeEnabled = 1;
	zFuncEnabled = 1;
	currentTextureFrameData = nullptr;
}

void FlcPlayer::filmTextureEffect(Texture *texture, int argument) {
	E3dApi *api = texture->_api;
	FilmState *state = (FilmState *)texture->_userData;

	if ((argument == 2 || argument == 4) && state) {
		if (state->width != texture->_width || state->height != texture->_height || !sameFormat(&texture->_pixelFormat, &state->format) || argument == 4 ||
		    scumm_stricmp(texture->_name, state->path) || scumm_stricmp(texture->_userEffectArgs, state->arguments)) {
			if (state->player) {
				destroy(state->player);
			}

			texture->_userData = nullptr;

			if ((state->format._flags & 1) && state->format._palette) {
				free(state->format._palette);
				state->format._palette = nullptr;
			}

			delete state;
		}

		if (argument == 4) {
			return;
		}
	}

	if (!texture->_userData) {
		state = new FilmState();

		const char *path = texture->_path;
		texture->_userData = (char **)state;

		if (path && *path) {
			Common::sprintf_s(state->path, "%s%s", path, texture->_name);
		} else {
			Common::strcpy_s(state->path, texture->_name);
		}

		Common::strcpy_s(state->arguments, texture->_userEffectArgs);
		state->width = texture->_width;
		state->height = texture->_height;
		state->format = texture->_pixelFormat;

		int playerFlags = 0;
		int delay = 1;
		char word[1024];
		Tokenizer tokenizer;
		tokenizer._macros = &api->_tokenizerMacros;
		tokenizer._paths = &api->_paths;
		tokenizer.openText(texture->_userEffectArgs, -1);

		while (tokenizer.getToken(0, word) >= 0) {
			if (scumm_stricmp(word, "loop")) {
				if (scumm_stricmp(word, "from_disk")) {
					if (!scumm_stricmp(word, "delay")) {
						tokenizer.readInt(&delay, 0);
					}
				} else {
					playerFlags |= 2;
				}
			} else {
				playerFlags |= 4;
			}
		}

		if (!(playerFlags & 2)) {
			playerFlags |= 1;
		}

		state->player = FlcPlayer::create(api, playerFlags, state->path, &texture->_pixelFormat, texture->_width, texture->_height, texture->_pitch, delay);

		if (!state->player) {
			api->_debugLog.fatalError("Error Opening flic in texture %s", texture->_name);
		}

		tokenizer.close();
	}

	if (!(argument & 1)) {
		state = (FilmState *)texture->_userData;
		uint8 *buffer = (uint8 *)texture->lock(0);

		if (buffer) {
			decodeFrame(state->player, buffer);
			texture->unlock(0);
		}
	}
}

Font *Font::find(E3dApi *owner, const char *fontName) {
	if (fontName) {
		Font *font = static_cast<Font *>(owner->_fontList.head);

		if (!font) {
			return nullptr;
		}

		while (scumm_stricmp(fontName, font->_name)) {
			font = static_cast<Font *>(font->_nextLink);

			if (!font) {
				return nullptr;
			}
		}

		return font;
	}

	if (!owner->_fontList.count) {
		return nullptr;
	}

	int index = 0 % owner->_fontList.count;

	if (owner->_fontList.indexTable) {
		return static_cast<Font *>(owner->_fontList.indexTable[index]);
	}

	Font *font = static_cast<Font *>(owner->_fontList.head);
	int position = 0;

	if (!font) {
		return nullptr;
	}

	while (index != position) {
		font = static_cast<Font *>(font->_nextLink);
		position++;

		if (!font) {
			return nullptr;
		}
	}

	return font;
}

bool Font::add(E3dApi *owner, Font *font) {
	if (owner->_fontList.head) {
		owner->_fontList.tail->_nextLink = font;
		font->_prevLink = owner->_fontList.tail;
		font->_nextLink = nullptr;
		owner->_fontList.tail = font;
		owner->_fontList.count++;
		return true;
	}

	owner->_fontList.head = font;
	owner->_fontList.tail = font;
	font->_nextLink = nullptr;
	font->_prevLink = nullptr;
	owner->_fontList.count = 1;
	return true;
}

TextureEffect::TextureEffect() {
	memset(_name, 0, sizeof(_name));
	_tag = 0;
	_prevLink = nullptr;
	_nextLink = nullptr;
	_api = nullptr;
	_callback = nullptr;
}

TextureEffect *TextureEffect::registerEffect(E3dApi *owner, const char *effectName, TextureEffectFn effectCallback) {
	TextureEffect *effect = new TextureEffect();
	effect->_api = owner;
	effect->_callback = effectCallback;

	if (effectName) {
		Common::strlcpy(effect->_name, effectName, sizeof(effect->_name));
	}

	if (owner->_textureEffects.head) {
		owner->_textureEffects.tail->_nextLink = effect;
		effect->_nextLink = nullptr;
		effect->_prevLink = owner->_textureEffects.tail;
		owner->_textureEffects.tail = effect;
		owner->_textureEffects.count++;
		return effect;
	}

	owner->_textureEffects.head = effect;
	owner->_textureEffects.tail = effect;
	effect->_nextLink = nullptr;
	effect->_prevLink = nullptr;
	owner->_textureEffects.count = 1;
	return effect;
}

int Pixmap::reset(char pixmapFlags) {
	_renderInterface = nullptr;
	_masterColor._b = 1.0f;
	_masterColor._g = 1.0f;
	_masterColor._r = 1.0f;
	_masterColor._a = 1.0f;
	_color._b = 1.0f;
	_color._g = 1.0f;
	_color._r = 1.0f;
	_color._a = 1.0f;
	_flags = 4 * (pixmapFlags & 0xF);
	_currentSubPixmap = 0;
	_fontContext = nullptr;
	_userData = nullptr;
	_buffer = nullptr;
	_subPixmapCount = 1;
	memset(pipeline, 0, sizeof(pipeline));
	_pitch = 0;
	_height = 0;
	_width = 0;
	_widthFactor = 0.0f;
	_heightFactor = 0.0f;
	_displayRelative = false;
	_blitMode = 0;
	_format = nullptr;
	_target = nullptr;
	_blitTable = blitTable4to4;
	return 0;
}

Pixmap::Pixmap(E3dApi *owner, char pixmapFlags, PixelFormat *pixelFormat, int pixmapWidth, int pixmapHeight) {
	memset(_name, 0, sizeof(_name));
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = owner;
	_masterColor._b = 0.0f;
	_masterColor._g = 0.0f;
	_masterColor._r = 0.0f;
	_masterColor._a = 1.0f;
	_color._a = 1.0f;
	_color._b = 0.0f;
	_color._g = 0.0f;
	_color._r = 0.0f;
	_colorKey._a = 1.0f;
	_colorKey._b = 0.0f;
	_colorKey._g = 0.0f;
	_colorKey._r = 0.0f;
	reset(pixmapFlags);

	if (pixelFormat) {
		_format = _api->_pixelFormats.find(pixelFormat, this);
	}

	_width = pixmapWidth;
	_height = pixmapHeight;
}

Pixmap::Pixmap(E3dApi *owner) {
	memset(_name, 0, sizeof(_name));
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = owner;
	_masterColor._b = 0.0f;
	_masterColor._g = 0.0f;
	_masterColor._r = 0.0f;
	_masterColor._a = 1.0f;
	_color._a = 1.0f;
	_color._b = 0.0f;
	_color._g = 0.0f;
	_color._r = 0.0f;
	_colorKey._a = 1.0f;
	_colorKey._b = 0.0f;
	_colorKey._g = 0.0f;
	_colorKey._r = 0.0f;
	reset(0);
}

Pixmap::~Pixmap() {
	if (_buffer && (_flags & 0x100)) {
		free(_buffer);
	}

	if (_fontContext) {
		delete _fontContext;
	}

	reset(0);
}

int Pixmap::create(PixelFormat *pixelFormat, int pixmapWidth, int pixmapHeight, int pixmapPitch, const float *fillColor, uint8 *data, char pixmapFlags, int frames, int extra) {
	_flags = (_flags & 0xFFFFFFC3) | (4 * (pixmapFlags & 0xF));
	PixelFormat *requestedFormat = pixelFormat;

	if (!requestedFormat) {
		requestedFormat = &_api->_pixelFormatArgb32;
	}

	if (!_format) {
		_format = _api->_pixelFormats.find(requestedFormat, this);
	}

	if (!_width) {
		_width = pixmapWidth;
	}

	if (!_height) {
		_height = pixmapHeight;
	}

	if (!_pitch) {
		_pitch = pixmapPitch;

		if (!pixmapPitch) {
			_pitch = _width * _format->_format._bytesPerPixel;
		}
	}

	_subPixmapCount = frames;
	uint32 newFlags;

	if (data) {
		_buffer = data;
		newFlags = _flags & 0xFFFFFEFF;
	} else {
		if (_buffer) {
			free(_buffer);
		}

		_buffer = (uint8 *)malloc(_height * _pitch * _subPixmapCount);
		newFlags = _flags | 0x100;
	}

	_flags = newFlags;

	if (fillColor) {
		_color._r = fillColor[0];
		_color._g = fillColor[1];
		_color._b = fillColor[2];
		_color._a = fillColor[3];
		fillRect(&_color._r, 0.0f, 0.0f, 1.0f, 1.0f);
	}

	_flags |= 1;
	return 1;
}

void *Pixmap::getBuffer(int mode, int subPixmap) {
	int index = subPixmap;

	if (subPixmap < 0) {
		index = _currentSubPixmap;
	}

	if (!_buffer) {
		return nullptr;
	}

	return &_buffer[index * _height * _pitch];
}

bool Pixmap::unlock(int mode, int subPixmap) {
	return true;
}

uint8 *Pixmap::getPixelAddress(int x, int y, int mode, int subPixmap) {
	uint8 *base = (uint8 *)getBuffer(mode, subPixmap);

	if (!_format || !base) {
		warning("Pixmap::getPixelAddress(): pixmap has no pixel storage");
		return nullptr;
	}

	return base + x * _format->_format._bytesPerPixel + y * (int32)_pitch;
}

bool Pixmap::loadImage(char *path, int subPixmap) {
	PixelFormat imageFormat;
	memset((void *)&imageFormat, 0, sizeof(imageFormat));
	int index = subPixmap;

	if (subPixmap < 0) {
		index = _currentSubPixmap;
	}

	int previous = _currentSubPixmap;
	_currentSubPixmap = index;
	int32 imageWidth = 0;
	int32 imageHeight = 0;

	if (ImageLoader::probe(_api, path, &imageWidth, &imageHeight, &imageFormat)) {
		if (!(_flags & 1)) {
			if (!_width) {
				_width = imageWidth;
			}

			if (!_height) {
				_height = imageHeight;
			}

			if (_format) {
				imageFormat = _format->_format;
			}

			create(&imageFormat, _width, _height, 0, nullptr, nullptr, 0, 1, 0);
		}

		int32 oldPitch = _pitch;
		void *pixels = getBuffer(0, -1);
		ImageLoader::loadConverted(_api, path, _width, _height, &_format->_format, pixels, oldPitch);
		unlock(0, -1);
		int restored = previous;

		if (previous < 0) {
			restored = _currentSubPixmap;
		}

		_currentSubPixmap = restored;
		return true;
	}

	return false;
}

bool Pixmap::loadNumberedImage(char *path, int number, int subPixmap, int extra) {
	PixelFormat imageFormat;
	memset((void *)&imageFormat, 0, sizeof(imageFormat));
	int index = subPixmap;

	if (subPixmap < 0) {
		index = _currentSubPixmap;
	}

	int previous = _currentSubPixmap;
	_currentSubPixmap = index;
	char fileName[256];
	char extension[256];
	char stem[256];
	char pattern[256];
	Common::strcpy_s(fileName, _api->_paths.getFileName(path));
	Common::strcpy_s(extension, _api->_paths.getExtension(path));
	Common::strcpy_s(stem, _api->_paths.replaceExtension(fileName, nullptr));
	int digits = 0;
	int position = (int)strlen(stem) - 1;

	while (position >= 0) {
		if (stem[position] != '0') {
			break;
		}

		position--;
		digits++;
	}

	stem[position + 1] = 0;
	int32 imageWidth = 0;
	int32 imageHeight = 0;

	if (digits) {
		Common::sprintf_s(pattern, "%s%%0%dd%%s", stem, digits);
		Common::sprintf_s(stem, pattern, number, extension);
	}

	if (digits && ImageLoader::probe(_api, stem, &imageWidth, &imageHeight, &imageFormat)) {
		if (!(_flags & 1)) {
			if (!_width) {
				_width = imageWidth;
			}

			if (!_height) {
				_height = imageHeight;
			}

			if (_format) {
				imageFormat = _format->_format;
			}

			create(&imageFormat, _width, _height, 0, nullptr, nullptr, 0, 1, 0);
		}

		int32 oldPitch = _pitch;
		void *pixels = getBuffer(0, -1);
		ImageLoader::loadConverted(_api, stem, _width, _height, &_format->_format, pixels, oldPitch);
		unlock(0, -1);
		int restored = previous;

		if (previous < 0) {
			restored = _currentSubPixmap;
		}

		_currentSubPixmap = restored;
		return true;
	}

	return false;
}

bool Pixmap::saveImage(char *path) {
	int bits = (_format->_format._flags & 2) != 0 ? 32 : 24;
	int32 oldPitch = _pitch;
	uint8 *pixels = (uint8 *)getBuffer(1, -1);

	if (ImageLoader::saveTga(_api, path, _width, _height, &_format->_format, pixels, oldPitch, bits)) {
		unlock(0, -1);
		return true;
	}

	unlock(0, -1);
	return false;
}

uint8 *Pixmap::getRectPointer(float x0, float y0, float x1, float y1, uint8 *data, uint32 *rectWidth, uint32 *rectHeight) {
	if (!data || !_format) {
		return nullptr;
	}

	float pixelWidth = (float)_width;
	float left = pixelWidth * x0;
	float pixelHeight = (float)_height;
	float top = pixelHeight * y0;
	float bottom = pixelHeight * y1;
	uint8 *pointer = data + (int64)top * (int32)_pitch + (int64)left * _format->_format._bytesPerPixel;

	if (rectWidth) {
		*rectWidth = (uint32)(int64)(pixelWidth * x1 - left);
	}

	if (rectHeight) {
		*rectHeight = (uint32)(int64)(bottom - top);
	}

	return pointer;
}

int Pixmap::blitNaturalSize(Pixmap *source, float x, float y, float w, float h) {
	float sourceHeight = (float)source->_height;
	float sourceWidth = (float)source->_width;

	if (sourceHeight == 0.0f || sourceWidth == 0.0f) {
		warning("Pixmap::blitNaturalSize(): empty source pixmap");
		return 0;
	}

	float destinationHeight = (float)_height * h;
	float bottom = (destinationHeight + sourceHeight * y) / sourceHeight;
	float right = ((float)_width * w + sourceWidth * x) / sourceWidth;
	return blitFitted(source, x, y, right, bottom, 0.0f, 0.0f, 1.0f, 1.0f);
}

int Pixmap::blitNaturalSizeRect(Pixmap *source, float x, float y, float w, float h, float sourceW, float sourceH) {
	float destinationHeight = (float)_height;
	float destinationWidth = (float)_width;

	if (destinationHeight == 0.0f || destinationWidth == 0.0f) {
		warning("Pixmap::blitNaturalSizeRect(): empty destination pixmap");
		return 0;
	}

	float scaledHeight = (float)source->_height * h;
	float bottom = (scaledHeight * sourceH + destinationHeight * y) / destinationHeight;
	float right = ((float)source->_width * w * sourceW + destinationWidth * x) / destinationWidth;
	return source->blitFitted(this, x, y, right, bottom, 0.0f, 0.0f, sourceW, sourceH);
}

void Pixmap::blitStretched(Pixmap *source, float x0, float y0, float x1, float y1, float u0, float v0) {
	float bottom = y1 * v0 + y0;
	float right = x1 * u0 + x0;
	source->blit(this, x0, y0, right, bottom, 0.0f, 0.0f, u0, v0);
}

int Pixmap::blitFitted(Pixmap *source, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
	float thisHeight = (float)_height;
	float thisWidth = (float)_width;
	float sourceHeight = (float)source->_height;
	float sourceWidth = (float)source->_width;
	float sv1 = thisHeight * v1;
	float su1 = thisWidth * u1;
	float sv0 = thisHeight * v0;
	float su0 = thisWidth * u0;
	float dy1 = sourceHeight * y1;
	float dx1 = sourceWidth * x1;
	float dy0 = sourceHeight * y0;
	float dx0 = sourceWidth * x0;
	blit(source, dx0, dy0, dx1, dy1, su0, sv0, su1, sv1);
	return 0;
}

void Pixmap::blit(Pixmap *destination, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
	float spanX = x1 - x0;
	float spanY = y1 - y0;

	if (spanX == 0.0f || spanY == 0.0f) {
		return;
	}

	float stepV = (v1 - v0) / spanY;
	float destinationWidth = (float)destination->_width;
	float destinationHeight = (float)destination->_height;

	if (!(x0 < (double)destinationWidth && x1 > 0.0 && y0 < (double)destinationHeight && y1 > 0.0)) {
		return;
	}

	if (x0 < 0.0f) {
		float skipped = -x0;
		x0 = 0.0f;
		u0 = (u1 - u0) / spanX * skipped + u0;
	}

	if (y0 < 0.0f) {
		float skipped = y0;
		y0 = 0.0f;
		v0 = -skipped * stepV + v0;
	}

	if (x1 > destinationWidth) {
		float excess = x1 - destinationWidth;
		x1 = destinationWidth;
		u1 = u1 - excess;
	}

	if (y1 > destinationHeight) {
		float excess = y1 - destinationHeight;
		y1 = destinationHeight;
		v1 = v1 - excess;
	}

	int sourceX0 = (int)ceilToInt64(u0);
	int sourceY0 = (int)ceilToInt64(v0);
	int destinationX0 = (int)ceilToInt64(x0);
	int destinationY0 = (int)ceilToInt64(y0);
	int destinationX1 = (int)ceilToInt64(x1);
	int destinationY1 = (int)ceilToInt64(y1);

	if (!destination->_format || !_format || _format->_index >= 8 || _blitMode > 3) {
		warning("Pixmap::blit(): pixmap without a usable blit table");
		return;
	}

	const PixmapBlitFn *table = destination->_format->_blitTables[_format->_index]._blitFunction;

	if (!table) {
		warning("Pixmap::blit(): blit table not selected");
		return;
	}

	table[_blitMode](destination, destinationX0, destinationY0, destinationX1, destinationY1, this, sourceX0, sourceY0, (int)(int64)u1, (int)(int64)v1);
}

int Pixmap::fillRect(float *fillColor, float x0, float y0, float x1, float y1) {
	float values[4];

	if (fillColor) {
		values[0] = fillColor[0];
		values[1] = fillColor[1];
		values[2] = fillColor[2];
		values[3] = fillColor[3];
	} else {
		values[0] = _color._r;
		values[1] = _color._g;
		values[2] = _color._b;
		values[3] = _color._a;
	}

	if (!_format) {
		warning("Pixmap::fillRect(): pixmap without a pixel format");
		return 0;
	}

	uint8 pixel[256];
	_format->_format.packColor(pixel, values);
	uint32 bytesPerPixel = _format->_format._bytesPerPixel;
	uint8 *pixels = (uint8 *)getBuffer(0, -1);
	uint32 rectWidth = 0;
	uint32 rectHeight = 0;
	uint8 *rect = getRectPointer(x0, y0, x1, y1, pixels, &rectWidth, &rectHeight);

	if (rect) {
		for (int32 row = 0; row < (int32)rectHeight; row++) {
			uint8 *out = rect;

			if ((int32)rectWidth > 0) {
				int32 column = 0;

				do {
					memcpy(out, pixel, bytesPerPixel);
					column++;
					out += bytesPerPixel;
				} while (column < (int32)rectWidth);
			}

			rect += _pitch;
		}
	}

	return unlock(0, -1);
}

bool Pixmap::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char text[4096];
	PixelFormat targetFormat = _api->_pixelFormatArgb32;
	_target = nullptr;

	while (true) {
		if (tokenizer->getToken(0, token) < 0) {
			break;
		}

		if (!scumm_stricmp(token, "}")) {
			break;
		}

		if (!scumm_stricmp(token, "{")) {
			continue;
		}

		if (!scumm_stricmp(token, "width")) {
			tokenizer->readUnsigned(&_width, 0);
		} else if (!scumm_stricmp(token, "height")) {
			tokenizer->readUnsigned(&_height, 0);
		} else if (!scumm_stricmp(token, "load")) {
			tokenizer->getToken(0, text);
			loadImage(text, -1);
		} else if (!scumm_stricmp(token, "empty") || !scumm_stricmp(token, "initialize")) {
			if (!(_flags & 1)) {
				if (!_width) {
					_width = 128;
				}

				if (!_height) {
					_height = 128;
				}

				create(&targetFormat, _width, _height, 0, &_color._r, nullptr, 0, 1, 0);
			}
		} else if (!scumm_stricmp(token, "save")) {
			tokenizer->getToken(0, text);
			saveImage(text);
		} else if (!scumm_stricmp(token, "color")) {
			if (tokenizer->readFloat(&_color._r, 0) && tokenizer->readFloat(&_color._g, 0) && tokenizer->readFloat(&_color._b, 0) && tokenizer->readFloat(&_color._a, 0)) {
				float value = _color._a >= 0.0f ? _color._a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._a = value;
				value = _color._r >= 0.0f ? _color._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._r = value;
				value = _color._g >= 0.0f ? _color._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._g = value;
				value = _color._b >= 0.0f ? _color._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._b = value;
			}
		} else if (!scumm_stricmp(token, "master_color")) {
			if (tokenizer->readFloat(&_masterColor._r, 0) && tokenizer->readFloat(&_masterColor._g, 0) && tokenizer->readFloat(&_masterColor._b, 0) && tokenizer->readFloat(&_masterColor._a, 0)) {
				float value = _masterColor._a >= 0.0f ? _masterColor._a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._a = value;
				value = _masterColor._r >= 0.0f ? _masterColor._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._r = value;
				value = _masterColor._g >= 0.0f ? _masterColor._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._g = value;
				value = _masterColor._b >= 0.0f ? _masterColor._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._b = value;
			}
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues((char ***)&_userData, 0);
		} else if (!scumm_stricmp(token, "pipeline:")) {
			tokenizer->readUntil((uint8 *)pipeline, 0x7D);
			uint32 length = (uint32)strlen(pipeline);

			if (length + 2 >= sizeof(pipeline)) {
				warning("Pixmap::readProperties(): pipeline text is too long");
				length = (uint32)(sizeof(pipeline) - 3);
			}

			pipeline[length] = ' ';
			pipeline[length + 1] = '}';
			pipeline[length + 2] = 0;
		} else if (!scumm_stricmp(token, "target")) {
			tokenizer->getToken(0, text);
			_target = scene->findPixmap(scene->prefixName(text));

			if (_target && _target->_format) {
				targetFormat = _target->_format->_format;
			}
		} else if (!scumm_stricmp(token, "fwidth")) {
			float factor;
			tokenizer->readFloat(&factor, 0);
			_widthFactor = factor;

			if (_target) {
				float scaled = (float)((double)_target->_width * factor);
				_width = roundDownToMultiple(scaled, 4);
				_displayRelative = _target->_displayRelative;
			}
		} else if (!scumm_stricmp(token, "fheight")) {
			float factor;
			tokenizer->readFloat(&factor, 0);
			_heightFactor = factor;

			if (_target) {
				float scaled = (float)((double)_target->_height * factor);
				_height = roundDownToMultiple(scaled, 4);
				_displayRelative = _target->_displayRelative;
			}
		} else if (!scumm_stricmp(token, "Off")) {
			_flags |= 0x40;
		} else if (!scumm_stricmp(token, "On")) {
			_flags &= ~0x40u;
		} else if (!scumm_stricmp(token, "SubPixmaps")) {
			tokenizer->readUnsigned(&_subPixmapCount, 0);
		} else if (!scumm_stricmp(token, "FontContext")) {
			Font *font = nullptr;

			if (_fontContext) {
				font = _fontContext->_font;
			}

			setFontContext(font);
			_fontContext->readProperties(scene, tokenizer);
		} else {
			readBlitMode(scene, tokenizer, token);
		}
	}

	return true;
}

bool Pixmap::resizeToDisplay(int displayWidth, int displayHeight, int displayPitch) {
	if (!_target || (_widthFactor == 0.0f && _heightFactor == 0.0f)) {
		return true;
	}

	_target->resizeToDisplay(displayWidth, displayHeight, displayPitch);

	uint32 newWidth = _width;
	uint32 newHeight = _height;

	if (_widthFactor != 0.0f) {
		newWidth = roundDownToMultiple((float)((double)_target->_width * _widthFactor), 4);
	}

	if (_heightFactor != 0.0f) {
		newHeight = roundDownToMultiple((float)((double)_target->_height * _heightFactor), 4);
	}

	if (newWidth == _width && newHeight == _height) {
		return true;
	}

	if (!_buffer || !(_flags & 0x100) || !_format || newWidth == 0 || newHeight == 0) {
		warning("Pixmap::resizeToDisplay(): pixmap %s cannot be resized to %u x %u", _name, newWidth, newHeight);

		return false;
	}

	free(_buffer);
	_width = newWidth;
	_height = newHeight;
	_pitch = _width * _format->_format._bytesPerPixel;
	_buffer = (uint8 *)malloc(_height * _pitch * _subPixmapCount);
	fillRect(&_color._r, 0.0f, 0.0f, 1.0f, 1.0f);
	return true;
}

bool Pixmap::run(Scene *scene) {
	if (_flags & 0x40) {
		return false;
	}

	if (scene && !(_flags & 0x80) && pipeline[0]) {
		char token[1024];
		char text[1024];
		Tokenizer tokenizer;
		tokenizer._macros = &_api->_tokenizerMacros;
		tokenizer._paths = &_api->_paths;
		tokenizer.openText(pipeline, -1);

		while (tokenizer.getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
			if (!scumm_stricmp(token, ";")) {
				continue;
			}

			if (!scumm_stricmp(token, "copyfrom")) {
				tokenizer.getToken(0, text);
				Pixmap *other = scene->findPixmap(scene->prefixName(text));
				float x;
				float y;
				tokenizer.readFloat(&x, 0);
				tokenizer.readFloat(&y, 0);

				if (!other) {
					_api->_debugLog.error("Can't find %s pixmap", scene->prefixName(text));
				} else {
					other->blitNaturalSize(this, x, y, 1.0f, 1.0f);
				}
			} else if (!scumm_stricmp(token, "fitfrom")) {
				tokenizer.getToken(0, text);
				Pixmap *other = scene->findPixmap(scene->prefixName(text));

				if (other) {
					other->blitFitted(this, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
				} else {
					_api->_debugLog.error("Can't find %s pixmap", scene->prefixName(text));
				}
			} else if (!scumm_stricmp(token, "exit_if_ri_isnot")) {
				int which = readKeywordIndex(&tokenizer, text, (char *)"main_render", (char *)"shadow_render", (char *)"extra_render", (char *)nullptr);

				if (which >= 0 && scene->getRenderInterface(which) != scene->_selectedRenderInterface) {
					tokenizer.close();
					return false;
				}
			} else if (!scumm_stricmp(token, "exit_if_ri_is")) {
				int which = readKeywordIndex(&tokenizer, text, (char *)"main_render", (char *)"shadow_render", (char *)"extra_render", (char *)nullptr);

				if (which >= 0 && scene->getRenderInterface(which) == scene->_selectedRenderInterface) {
					tokenizer.close();
					return false;
				}
			} else if (!scumm_stricmp(token, "clear")) {
				fillRect(nullptr, 0.0f, 0.0f, 1.0f, 1.0f);
			} else if (!scumm_stricmp(token, "fitto")) {
				tokenizer.getToken(0, text);
				Pixmap *other = scene->findPixmap(scene->prefixName(text));

				if (!other) {
					_api->_debugLog.error("Can't find %s pixmap", scene->prefixName(text));
				} else {
					blitFitted(other, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
				}
			} else if (!scumm_stricmp(token, "copyto")) {
				tokenizer.getToken(0, text);
				Pixmap *other = scene->findPixmap(scene->prefixName(text));
				float x;
				float y;
				tokenizer.readFloat(&x, 0);
				tokenizer.readFloat(&y, 0);

				if (other) {
					blitNaturalSize(other, x, y, 1.0f, 1.0f);
				} else {
					warning("Pixmap::run(): copyto without a source pixmap");
				}
			} else if (!scumm_stricmp(token, "printxy")) {
				float x;
				float y;
				tokenizer.readFloat(&x, 0);
				tokenizer.readFloat(&y, 0);
				tokenizer.getToken(0, text);

				if (_api->_systemFont) {
					printfAt(this, _api->_systemFont, x, y, "%s", text);
				}
			} else if (!scumm_stricmp(token, "printfxy")) {
				tokenizer.getToken(0, text);
				Font *font = Font::find(_api, text);
				float x;
				float y;
				tokenizer.readFloat(&x, 0);
				tokenizer.readFloat(&y, 0);
				tokenizer.getToken(0, text);

				if (font) {
					printfAt(this, font, x, y, "%s", text);
				}
			} else if (!scumm_stricmp(token, "Off")) {
				_flags |= 0x40;
			} else if (!scumm_stricmp(token, "On")) {
				_flags &= ~0x40u;
			} else if (!scumm_stricmp(token, "load")) {
				tokenizer.getToken(0, text);
				loadImage(text, -1);
			} else if (!scumm_stricmp(token, "save")) {
				tokenizer.getToken(0, text);
				saveImage(text);
			}
		}

		tokenizer.close();
	}

	if (!(_flags & 0x80)) {
		return true;
	}

	if (scene && layer.renderInterface && layer.renderInterface != scene->_selectedRenderInterface) {
		return false;
	}

	switch (layer.mode) {
	case 1:
		fillRect(nullptr, 0.0f, 0.0f, 1.0f, 1.0f);
		return true;

	case 2:
		if (!layer.pixmap) {
			return true;
		}

		layer.pixmap->blitNaturalSize(this, layer.rectA._x, layer.rectA._y, 1.0f, 1.0f);
		return true;

	case 3:
		if (!layer.pixmap) {
			return true;
		}

		blitNaturalSize(layer.pixmap, layer.rectA._x, layer.rectA._y, 1.0f, 1.0f);
		return true;

	case 5:
		if (!layer.pixmap) {
			warning("Pixmap::run(): layer without a pixmap");
			return true;
		}

		blitFitted(layer.pixmap, layer.rectA._x, layer.rectA._y, layer.rectA._z, layer.rectA._w, 0.0f, 0.0f, 1.0f, 1.0f);
		return true;

	case 6:
		if (layer.pixmap) {
			convertTo16Bit(layer.pixmap);
		}

		return true;

	default:
		return true;
	}
}

bool Pixmap::setFontContext(Font *font) {
	if (!_fontContext) {
		_fontContext = new FontContext();
	}

	FontContext *context = _fontContext;

	if (font != context->_font) {
		if (!font) {
			warning("Pixmap::setFontContext(): missing font");
		} else {
			context->_font = font;
			context->_scaleX = font->_defaultContext._scaleX;
			context->_scaleY = font->_defaultContext._scaleY;
			context->_x = font->_defaultContext._x;
			context->_y = font->_defaultContext._y;
			context->_lineStartX = font->_defaultContext._lineStartX;
			context->_lineStartY = font->_defaultContext._lineStartY;
			context->_flags = font->_defaultContext._flags;
			context->_masterColor._r = font->_defaultContext._masterColor._r;
			context->_masterColor._g = font->_defaultContext._masterColor._g;
			context->_masterColor._b = font->_defaultContext._masterColor._b;
			context->_masterColor._a = font->_defaultContext._masterColor._a;
			context->_color._r = font->_defaultContext._color._r;
			context->_color._g = font->_defaultContext._color._g;
			context->_color._b = font->_defaultContext._color._b;
			context->_color._a = font->_defaultContext._color._a;
			context->_target = this;
			context->_interCharMult = font->_defaultContext._interCharMult;
			context->_interLineMult = font->_defaultContext._interLineMult;
			context->_interSpaceMult = font->_defaultContext._interSpaceMult;
		}
	}

	if (font) {
		_fontContext->_font = font;
	}

	return true;
}

bool Pixmap::setTextState(Font *font, int xBits, int yBits, float scaleX, float scaleY, const float *limits, int wrap, int align) {
	bool result = setFontContext(font);
	FontContext *context = _fontContext;
	memcpy(&context->_x, &xBits, sizeof(float));
	memcpy(&context->_lineStartX, &xBits, sizeof(float));
	memcpy(&context->_y, &yBits, sizeof(float));
	memcpy(&context->_lineStartY, &yBits, sizeof(float));

	if (scaleX >= 0.0f) {
		context->_scaleX = scaleX;
	}

	if (scaleY >= 0.0f) {
		context->_scaleY = scaleY;
	}

	if (limits) {
		context->_limits._x = limits[0];
		context->_limits._y = limits[1];
		context->_limits._z = limits[2];
		context->_limits._w = limits[3];
	}

	context->_target = this;

	if (wrap >= 0) {
		context->_flags = (context->_flags & 0xFFFFFFFD) | (2 * (wrap & 1));
	}

	if (align >= 0) {
		context->_flags = (context->_flags & 0xFFFFFF0F) | (16 * (align & 0xF));
	}

	context->_spacesPerTab = 4;
	return result;
}

int printfAt(Pixmap *pixmap, Font *font, float x, float y, const char *format, ...) {
	char buffer[2048];
	int xBits;
	int yBits;
	memcpy(&xBits, &x, sizeof(xBits));
	memcpy(&yBits, &y, sizeof(yBits));
	pixmap->setTextState(font, xBits, yBits, -1.0f, -1.0f, nullptr, -1, -1);
	va_list arguments;
	va_start(arguments, format);
	int result = Common::vsprintf_s(buffer, format, arguments);
	va_end(arguments);

	if (font) {
		return font->drawText(pixmap->_fontContext, buffer, 1);
	}

	return result;
}

int printfAtDefault(Pixmap *pixmap, float x, float y, const char *format, ...) {
	char buffer[2048];
	int xBits;
	int yBits;
	memcpy(&xBits, &x, sizeof(xBits));
	memcpy(&yBits, &y, sizeof(yBits));
	pixmap->setTextState(nullptr, xBits, yBits, -1.0f, -1.0f, nullptr, -1, -1);
	va_list arguments;
	va_start(arguments, format);
	int result = Common::vsprintf_s(buffer, format, arguments);
	va_end(arguments);
	Font *font = pixmap->_fontContext->_font;

	if (font) {
		return font->drawText(pixmap->_fontContext, buffer, 1);
	}

	return result;
}

int printfDefault(Pixmap *pixmap, const char *format, ...) {
	char buffer[2048];
	pixmap->setFontContext(nullptr);
	va_list arguments;
	va_start(arguments, format);
	int result = Common::vsprintf_s(buffer, format, arguments);
	va_end(arguments);
	Font *font = pixmap->_fontContext->_font;

	if (font) {
		return font->drawText(pixmap->_fontContext, buffer, 1);
	}

	return result;
}

bool Font::buildGlyphs(Pixmap *atlas) {
	uint8 *pixels = (uint8 *)atlas->getBuffer(1, 0);
	uint32 atlasPitch = atlas->_pitch;
	uint32 markerPixel = READ_LE_UINT32(pixels);
	uint32 keyPixel = READ_LE_UINT32(pixels + atlasPitch + 4);
	float keyColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	uint8 keyBytes[4];
	WRITE_LE_UINT32(keyBytes, keyPixel);
	atlas->unlock(0, -1);
	atlas->_format->_format.unpackColor(keyColor, keyBytes);

	uint32 count = 0;
	const uint8 *scan = pixels + atlasPitch + 4;
	_pixmap->_width = 0;

	while (count < atlas->_width) {
		if (READ_LE_UINT32(scan) == markerPixel) {
			break;
		}

		_pixmap->_width++;
		count++;
		scan += 4;
	}

	count = 0;
	scan = pixels + atlasPitch + 4;
	_pixmap->_height = 0;

	while (count < atlas->_height) {
		if (READ_LE_UINT32(scan) == markerPixel) {
			break;
		}

		_pixmap->_height++;
		count++;
		scan += atlasPitch;
	}

	_pixmap->_width += 2;
	_pixmap->_height += 2;
	_pixmap->create(&_api->_pixelFormatArgb32, _pixmap->_width, _pixmap->_height, 0, nullptr, nullptr, 0, 95, 0);
	_pixmap->_colorKey._a = (float)((double)(keyPixel >> 24) * 255.0);
	_pixmap->_colorKey._r = (float)((double)((keyPixel >> 16) & 0xFF) * 255.0);
	_pixmap->_colorKey._g = (float)((double)((keyPixel >> 8) & 0xFF) * 255.0);
	_pixmap->_colorKey._b = (float)((double)(keyPixel & 0xFF) * 255.0);

	int32 atlasX = _pixmap->_width;
	int32 atlasY = 0;
	float maxWidth = -1.0f;
	float maxHeight = -1.0f;

	for (int32 index = 0; index < 94; index++) {
		int32 cellWidth = _pixmap->_width;
		int32 cellHeight = _pixmap->_height;
		uint8 *base = (uint8 *)atlas->getBuffer(1, 0);
		uint8 *cell = base + atlasY * atlasPitch + 4 * atlasX;
		int32 leftTrim = 0;

		if (cellWidth) {
			const uint8 *column = cell;

			do {
				int32 keyCount = 0;
				const uint8 *row = column;

				for (int32 i = 0; i < cellHeight; i++) {
					if (READ_LE_UINT32(row) != keyPixel) {
						break;
					}

					keyCount++;
					row += atlasPitch;
				}

				if (keyCount != cellHeight) {
					break;
				}

				leftTrim++;
				column = cell + 4 * leftTrim;
			} while (leftTrim < cellWidth);
		}

		int32 lastColumn = cellWidth - 1;
		int32 rightIndex = lastColumn;

		if (lastColumn >= 0) {
			const uint8 *column = cell + 4 * lastColumn;

			do {
				int32 keyCount = 0;
				const uint8 *row = column;

				if (cellHeight) {
					int32 i = 0;

					do {
						if (READ_LE_UINT32(row) != keyPixel) {
							break;
						}

						keyCount++;
						i++;
						row += atlasPitch;
					} while (i < cellHeight);
				}

				if (keyCount != cellHeight) {
					break;
				}

				lastColumn--;
				column -= 4;
			} while (lastColumn >= 0);

			rightIndex = lastColumn;
		}

		float rightEdge = (float)((double)rightIndex + 1.0);
		float leftEdge = (float)leftTrim;
		int32 topTrim = 0;

		if (_pixmap->_height) {
			const uint8 *row = cell;

			do {
				int32 keyCount = 0;

				if (cellWidth) {
					const uint8 *pixel = row;
					int32 i = 0;

					do {
						if (READ_LE_UINT32(pixel) != keyPixel) {
							break;
						}

						keyCount++;
						i++;
						pixel += 4;
					} while (i < cellWidth);
				}

				if (keyCount != cellWidth) {
					break;
				}

				row += atlasPitch;
				topTrim++;
			} while (topTrim < (int32)_pixmap->_height);
		}

		int32 lastRow = (int32)_pixmap->_height - 1;
		float topEdge = (float)topTrim;
		int32 bottomIndex = lastRow;

		if (lastRow >= 0) {
			const uint8 *row = cell + lastRow * (int32)atlasPitch;

			do {
				int32 keyCount = 0;
				const uint8 *pixel = row;

				for (int32 i = 0; i < cellWidth; i++) {
					if (READ_LE_UINT32(pixel) != keyPixel) {
						break;
					}

					keyCount++;
					pixel += 4;
				}

				if (keyCount != cellWidth) {
					break;
				}

				lastRow--;
				row -= atlasPitch;
			} while (lastRow >= 0);

			bottomIndex = lastRow;
		}

		float bottomEdge = (float)((double)bottomIndex + 1.0);
		atlas->unlock(0, -1);
		float glyphWidth = rightEdge - leftEdge;
		float glyphHeight = bottomEdge - topEdge;
		_glyphs[index].offsetY = topEdge;
		_glyphs[index].width = glyphWidth;
		_glyphs[index].height = glyphHeight;

		if (maxWidth < _glyphs[index].width) {
			maxWidth = _glyphs[index].width;
		}

		if (maxHeight < glyphHeight) {
			maxHeight = glyphHeight;
		}

		int32 subPixmap = index;

		if (index < 0) {
			subPixmap = _pixmap->_currentSubPixmap;
		}

		_pixmap->_currentSubPixmap = subPixmap;

		if (glyphWidth <= 0.0f) {
			_pixmap->fillRect(keyColor, 0.0f, 0.0f, 1.0f, 1.0f);
		} else {
			uint32 destinationPitch = _pixmap->_pitch;
			uint8 *destination = (uint8 *)_pixmap->getBuffer(0, -1);
			uint32 sourcePitch = atlas->_pitch;
			uint8 *source = atlas->getPixelAddress((int)(int64)((float)atlasX + leftEdge), (int)(int64)((float)atlasY + topEdge), 0, -1);
			int64 rows = (int64)glyphHeight;

			while (rows > 0) {
				memcpy(destination, source, 4 * (int64)glyphWidth);
				destination += destinationPitch;
				rows--;
				source += sourcePitch;
			}

			atlas->unlock(0, -1);
			_pixmap->unlock(0, -1);
		}

		atlasX += _pixmap->_width;

		if (atlasX >= (int32)atlas->_width) {
			atlasX = 0;
			atlasY += _pixmap->_height;
		}
	}

	_maxGlyphWidth = maxWidth;
	_maxGlyphHeight = maxHeight;
	return true;
}

bool Font::load(char *path) {
	if (_pixmap) {
		delete _pixmap;
		_pixmap = nullptr;
	}

	_pixmap = new Pixmap(_api, 0, &_api->_pixelFormatArgb32, 0, 0);
	const char *extension = nullptr;
	int position = (int)strlen(path) - 1;

	while (position >= 0) {
		if (path[position] == '.') {
			extension = &path[position + 1];
			break;
		}

		position--;
	}

	if (!extension) {
		extension = "";
	}

	if (!scumm_stricmp(extension, "jgf")) {
		return true;
	}

	Pixmap atlas(_api, 0, &_api->_pixelFormatArgb32, 0, 0);
	bool result = atlas.loadImage(path, -1);

	if (result) {
		buildGlyphs(&atlas);
		return true;
	}

	return result;
}

Font::Font(E3dApi *owner, const char *fontName) {
	memset(_name, 0, sizeof(_name));
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = owner;
	Common::strlcpy(_name, fontName, sizeof(_name));
	_pixmap = nullptr;
	_userData = nullptr;
	memset((void *)_glyphs, 0, sizeof(_glyphs));
	_maxGlyphWidth = 0.0f;
	_maxGlyphHeight = 0.0f;
	_textWidth = 0.0f;
	_textHeight = 0.0f;
}

int32 Font::getUiScale(const FontContext *context) const {
	if (context->_target && context->_target->_displayRelative) {
		return _api->_uiScale;
	}

	return 1;
}

int Font::drawChar(FontContext *context, int character, char draw) {
	if (!context->_target || !context->_target->_width || !context->_target->_height) {
		warning("Font::drawChar(): font context without a target pixmap");
		return 0;
	}

	float scaleX = context->_scaleX * (float)getUiScale(context);
	float scaleY = context->_scaleY * (float)getUiScale(context);

	if (character > 32) {
		if (character - 33 >= 95) {
			warning("Font::drawChar(): character %d has no glyph", character);
			return 0;
		}

		FontGlyph *glyph = &_glyphs[character - 33];
		int subPixmap = character - 33;

		if (character - 33 < 0) {
			subPixmap = _pixmap->_currentSubPixmap;
		}

		_pixmap->_currentSubPixmap = subPixmap;

		if (draw) {
			Pixmap *target = context->_target;
			float y = (float)target->_height * context->_y + scaleY * glyph->offsetY;
			float x = (float)target->_width * context->_x;
			target->blitStretched(_pixmap, x, y, scaleX, scaleY, glyph->width, glyph->height);
		}

		int result = context->_target->_width;
		context->_x = ((float)_pixmap->_width * context->_interCharMult + glyph->width) * scaleX / (float)result + context->_x;
		return result;
	}

	switch (character) {
	case 8: {
		float step = _maxGlyphHeight * context->_interLineMult * scaleY / (float)(int)context->_target->_height;
		context->_x = context->_lineStartX;
		context->_y = context->_y - step;
		break;
	}

	case 9:
		context->_x = _maxGlyphWidth * context->_interSpaceMult * (float)(int)context->_spacesPerTab * scaleX / (float)(int)context->_target->_width + context->_x;
		break;

	case 10: {
		float step = _maxGlyphHeight * context->_interLineMult * scaleY / (float)(int)context->_target->_height;
		context->_x = context->_lineStartX;
		context->_y = step + context->_y;
		break;
	}

	case 32:
		context->_x = _maxGlyphWidth * context->_interSpaceMult * scaleX / (float)(int)context->_target->_width + context->_x;
		break;

	default:
		break;
	}

	return 0;
}

int Font::drawText(FontContext *context, char *text, char draw) {
	_pixmap->_masterColor._r = context->_color._r;
	_pixmap->_masterColor._g = context->_color._g;
	_pixmap->_masterColor._b = context->_color._b;
	_pixmap->_masterColor._a = context->_color._a;
	_textWidth = 0.0f;
	_textHeight = 0.0f;

	if (context->_flags & 2) {
		const char *delimiters = " \n\t";
		char *cursor = text;
		char *word = nullptr;

		while (*cursor && strchr(delimiters, *cursor)) {
			cursor++;
		}

		if (*cursor) {
			word = cursor;

			while (*cursor && !strchr(delimiters, *cursor)) {
				cursor++;
			}

			if (*cursor) {
				*cursor = 0;
				cursor++;
			}
		}

		_textWidth = -1.0f;

		while (word) {
			float startX = context->_x;

			for (char *letter = word; *letter; letter++) {
				drawChar(context, (signed char)*letter, 0);
			}

			drawChar(context, 32, 0);

			if (context->_x <= 1.0f) {
				context->_x = startX;
			} else {
				context->_x = startX;
				drawChar(context, 10, draw);
			}

			for (char *letter = word; *letter; letter++) {
				drawChar(context, (signed char)*letter, draw);
			}

			drawChar(context, 32, draw);

			if (_textWidth < (double)context->_x) {
				_textWidth = context->_x;
			}

			word = nullptr;

			while (*cursor && strchr(delimiters, *cursor)) {
				cursor++;
			}

			if (*cursor) {
				word = cursor;

				while (*cursor && !strchr(delimiters, *cursor)) {
					cursor++;
				}

				if (*cursor) {
					*cursor = 0;
					cursor++;
				}
			}
		}

		_textHeight = _maxGlyphHeight * context->_scaleY * (float)getUiScale(context) / (float)(int)context->_target->_height + context->_y;
		return 0;
	}

	for (char *letter = text; *letter; letter++) {
		drawChar(context, (signed char)*letter, draw);
	}

	_textWidth = context->_x;
	_textHeight = _maxGlyphHeight * context->_scaleY * (float)getUiScale(context) / (float)(int)context->_target->_height + context->_y;
	return 0;
}

bool Font::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char path[4096];
	char pipelineText[1024];
	memset(pipelineText, 0, sizeof(pipelineText));
	bool update = false;
	float colorR = 1.0f;
	float colorG = 1.0f;
	float colorB = 1.0f;
	float colorA = 1.0f;
	float masterR = 1.0f;
	float masterG = 1.0f;
	float masterB = 1.0f;
	float masterA = 1.0f;

	if (_pixmap) {
		colorR = _pixmap->_color._r;
		colorG = _pixmap->_color._g;
		colorB = _pixmap->_color._b;
		colorA = _pixmap->_color._a;
		masterR = _pixmap->_masterColor._r;
		masterG = _pixmap->_masterColor._g;
		masterB = _pixmap->_masterColor._b;
		masterA = _pixmap->_masterColor._a;
		Common::strcpy_s(pipelineText, _pixmap->pipeline);
		update = true;
	}

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{")) {
			continue;
		}

		if (!scumm_stricmp(token, "load")) {
			tokenizer->getToken(0, path);
			load(path);
			update = true;
		} else if (!scumm_stricmp(token, "DefaultContext")) {
			_defaultContext.readProperties(scene, tokenizer);
		} else if (!scumm_stricmp(token, "save")) {
			tokenizer->getToken(0, path);
		} else if (!scumm_stricmp(token, "color")) {
			if (tokenizer->readFloat(&colorR, 0) && tokenizer->readFloat(&colorG, 0) && tokenizer->readFloat(&colorB, 0) && tokenizer->readFloat(&colorA, 0)) {
				float value = colorA;

				if (value >= 0.0f) {
					if (value > 1.0f) {
						value = 1.0f;
					}
				} else {
					value = 0.0f;
				}

				if (colorR >= 0.0f) {
					if (colorR > 1.0f) {
						colorR = 1.0f;
					}
				} else {
					colorR = 0.0f;
				}

				if (colorG >= 0.0f) {
					if (colorG > 1.0f) {
						colorG = 1.0f;
					}
				} else {
					colorG = 0.0f;
				}

				float blue = colorB;

				if (blue >= 0.0f) {
					if (blue > 1.0f) {
						blue = 1.0f;
					}
				} else {
					blue = 0.0f;
				}

				colorB = blue;
				colorA = value;
			}
		} else if (!scumm_stricmp(token, "master_color")) {
			if (tokenizer->readFloat(&masterR, 0) && tokenizer->readFloat(&masterG, 0) && tokenizer->readFloat(&masterB, 0) && tokenizer->readFloat(&masterA, 0)) {
				float value = masterA;

				if (value >= 0.0f) {
					if (value > 1.0f) {
						value = 1.0f;
					}
				} else {
					value = 0.0f;
				}

				if (masterR >= 0.0f) {
					if (masterR > 1.0f) {
						masterR = 1.0f;
					}
				} else {
					masterR = 0.0f;
				}

				if (masterG >= 0.0f) {
					if (masterG > 1.0f) {
						masterG = 1.0f;
					}
				} else {
					masterG = 0.0f;
				}

				float blue = masterB;

				if (blue >= 0.0f) {
					if (blue > 1.0f) {
						blue = 1.0f;
					}
				} else {
					blue = 0.0f;
				}

				masterB = blue;
				masterA = value;
			}
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues((char ***)&_userData, 0);
		} else if (!scumm_stricmp(token, "pipeline:")) {
			tokenizer->readUntil((uint8 *)pipelineText, 0x7D);
			uint32 length = (uint32)strlen(pipelineText);

			if (length + 2 >= sizeof(pipelineText)) {
				warning("Font::readProperties(): pipeline text is too long");
				length = (uint32)(sizeof(pipelineText) - 3);
			}

			pipelineText[length] = ' ';
			pipelineText[length + 1] = '}';
			pipelineText[length + 2] = 0;
		} else if (_pixmap) {
			_pixmap->readBlitMode(scene, tokenizer, token);
		}
	}

	if (update) {
		_pixmap->_color._r = colorR;
		_pixmap->_color._g = colorG;
		_pixmap->_color._b = colorB;
		_pixmap->_color._a = colorA;
		_pixmap->_masterColor._r = masterR;
		_pixmap->_masterColor._g = masterG;
		_pixmap->_masterColor._b = masterB;
		_pixmap->_masterColor._a = masterA;
		Common::strcpy_s(_pixmap->pipeline, pipelineText);
	}

	return true;
}

FontContext::FontContext() {
	_color._b = 0.0f;
	_color._g = 0.0f;
	_color._r = 0.0f;
	_color._a = 1.0f;
	_masterColor._b = 0.0f;
	_masterColor._g = 0.0f;
	_masterColor._r = 0.0f;
	_masterColor._a = 1.0f;
	_font = nullptr;
	_target = nullptr;
	_spacesPerTab = 4;
	_interCharMult = 0.033333335f;
	_interLineMult = 1.2f;
	_interSpaceMult = 0.25f;
	_scaleY = 1.0f;
	_scaleX = 1.0f;
	_y = 0.0f;
	_x = 0.0f;
	_lineStartY = 0.0f;
	_lineStartX = 0.0f;
	_userData = nullptr;
	_limits._x = 0.0f;
	_limits._y = 0.0f;
	_limits._z = 0.0f;
	_limits._w = 0.0f;
	_flags = 4;
	_color._b = 1.0f;
	_color._g = 1.0f;
	_color._r = 1.0f;
	_color._a = 1.0f;
	_masterColor._b = 1.0f;
	_masterColor._g = 1.0f;
	_masterColor._r = 1.0f;
	_masterColor._a = 1.0f;
}

bool FontContext::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char text[4096];

	if (scene->_flags & 0x10) {
		_flags = (_flags & 0xFFFFFF08) | 4;
	}

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{")) {
			continue;
		}

		if (!scumm_stricmp(token, "wrap")) {
			_flags |= 2;
		} else if (!scumm_stricmp(token, "variable_spacing")) {
			_flags |= 4;
		} else if (!scumm_stricmp(token, "InterCharMult")) {
			tokenizer->readFloat(&_interCharMult, 0);
		} else if (!scumm_stricmp(token, "InterSpaceMult")) {
			tokenizer->readFloat(&_interSpaceMult, 0);
		} else if (!scumm_stricmp(token, "InterLineMult")) {
			tokenizer->readFloat(&_interLineMult, 0);
		} else if (!scumm_stricmp(token, "align")) {
			int index = readKeywordIndex(tokenizer, text, (char *)"none", (char *)"center", (char *)"left", (char *)"right", (char *)nullptr);

			if (index >= 0) {
				_flags = (_flags & 0xFFFFFF0F) | (16 * (index & 0xF));
			}
		} else if (!scumm_stricmp(token, "scaling")) {
			tokenizer->readFloat(&_scaleX, 0);
			tokenizer->readFloat(&_scaleY, 0);
		} else if (!scumm_stricmp(token, "position")) {
			tokenizer->readFloat(&_x, 0);
			tokenizer->readFloat(&_y, 0);
			_lineStartX = _x;
			_lineStartY = _y;
		} else if (!scumm_stricmp(token, "limits")) {
			tokenizer->readFloat(&_limits._x, 0);
			tokenizer->readFloat(&_limits._y, 0);
			tokenizer->readFloat(&_limits._z, 0);
			tokenizer->readFloat(&_limits._w, 0);
			_flags |= 1;
		} else if (!scumm_stricmp(token, "SpacesPerTab")) {
			tokenizer->readUnsigned(&_spacesPerTab, 0);
		} else if (!scumm_stricmp(token, "font")) {
			tokenizer->getToken(0, text);
			Font *found = Font::find(scene->_api, text);

			if (found) {
				_font = found;
			}
		} else if (!scumm_stricmp(token, "color")) {
			if (tokenizer->readFloat(&_masterColor._r, 0) && tokenizer->readFloat(&_masterColor._g, 0) && tokenizer->readFloat(&_masterColor._b, 0) && tokenizer->readFloat(&_masterColor._a, 0)) {
				float value = _masterColor._a >= 0.0f ? _masterColor._a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._a = value;
				value = _masterColor._r >= 0.0f ? _masterColor._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._r = value;
				value = _masterColor._g >= 0.0f ? _masterColor._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._g = value;
				value = _masterColor._b >= 0.0f ? _masterColor._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_masterColor._b = value;
			}
		} else if (!scumm_stricmp(token, "master_color")) {
			if (tokenizer->readFloat(&_color._r, 0) && tokenizer->readFloat(&_color._g, 0) && tokenizer->readFloat(&_color._b, 0) && tokenizer->readFloat(&_color._a, 0)) {
				float value = _color._a >= 0.0f ? _color._a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._a = value;
				value = _color._r >= 0.0f ? _color._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._r = value;
				value = _color._g >= 0.0f ? _color._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._g = value;
				value = _color._b >= 0.0f ? _color._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_color._b = value;
			}
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues((char ***)&_userData, 0);
		}
	}

	return true;
}

bool Pixmap::readBlitMode(Scene *scene, Tokenizer *tokenizer, char *word) {
	_blitMode = 0;

	if (!scumm_stricmp(word, "copy")) {
		_blitMode = 0;
		return true;
	}

	if (scumm_stricmp(word, "colorkey")) {
		if (!scumm_stricmp(word, "copy_mc")) {
			_blitMode = 2;
			return true;
		}

		if (!scumm_stricmp(word, "colorkey_mc")) {
			_blitMode = 3;

			if (tokenizer->readFloat(&_colorKey._r, 0) && tokenizer->readFloat(&_colorKey._g, 0) && tokenizer->readFloat(&_colorKey._b, 0) && tokenizer->readFloat(&_colorKey._a, 0)) {
				float value = _colorKey._a >= 0.0f ? _colorKey._a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKey._a = value;
				value = _colorKey._r >= 0.0f ? _colorKey._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKey._r = value;
				value = _colorKey._g >= 0.0f ? _colorKey._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKey._g = value;
				value = _colorKey._b >= 0.0f ? _colorKey._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKey._b = value;
			}
		}

		return true;
	}

	_blitMode = 1;

	if (!tokenizer->readFloat(&_colorKey._r, 0)) {
		return true;
	}

	if (!tokenizer->readFloat(&_colorKey._g, 0)) {
		return true;
	}

	if (!tokenizer->readFloat(&_colorKey._b, 0)) {
		return true;
	}

	if (!tokenizer->readFloat(&_colorKey._a, 0)) {
		return true;
	}

	float value = _colorKey._a >= 0.0f ? _colorKey._a : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	_colorKey._a = value;
	value = _colorKey._r >= 0.0f ? _colorKey._r : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	_colorKey._r = value;
	value = _colorKey._g >= 0.0f ? _colorKey._g : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	_colorKey._g = value;
	value = _colorKey._b >= 0.0f ? _colorKey._b : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	_colorKey._b = value;
	return true;
}

Material::Material() {
	memset(_name, 0, sizeof(_name));
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = nullptr;
	_ambient._b = 0.0f;
	_ambient._g = 0.0f;
	_ambient._r = 0.0f;
	_diffuse._b = 0.0f;
	_diffuse._g = 0.0f;
	_diffuse._r = 0.0f;
	_specular._b = 0.0f;
	_specular._g = 0.0f;
	_specular._r = 0.0f;
	_subMaterialCount = 0;
	_subMaterialTail = nullptr;
	_subMaterialHead = nullptr;
	_subMaterialTable = nullptr;
	_flagsB = 0;
	_flagsA = 0;
	_texture = nullptr;
	_lightMap = nullptr;
	_bumpMap = nullptr;
	_flagsD = 0;
	_flagsC = 0;
	_transparencyMode = 0;
	_opacity = 1.0f;
	_diffuse._r = 1.0f;
	_diffuse._g = 1.0f;
	_diffuse._b = 1.0f;
	_ambient._r = 0.1f;
	_ambient._g = 0.1f;
	_ambient._b = 0.1f;
	_specular._r = 0.0f;
	_specular._g = 0.0f;
	_specular._b = 0.0f;
	_flagsB |= 0x3000;
	_particleParamA = 100.0f;
	_particleParamB = 100.0f;
	_userData = nullptr;
	_fillModeIndex = 0;
	_drawFunctionAlt = nullptr;
	_drawFunction = nullptr;
	_specularPower = 0.0f;
	_specularLevel = 0.0f;
	_distanceNear = 0.0f;
	_distanceFar = 0.0f;
}

int Material::refresh() {
	return 1;
}

int Material::buildColorTable() {
	return 1;
}

RenderTexture *Material::createTexture(const char *textureName, const char *texturePath) {
	return nullptr;
}

Texture::Texture() {
	memset(_name, 0, sizeof(_name));
	_tag = 0;
	_nextLink = nullptr;
	_prevLink = nullptr;
	_api = nullptr;
	_colorKeyLow._b = 0.0f;
	_colorKeyLow._g = 0.0f;
	_colorKeyLow._r = 0.0f;
	_colorKeyHigh._b = 0.0f;
	_colorKeyHigh._g = 0.0f;
	_colorKeyHigh._r = 0.0f;
	memset((void *)&_pixelFormat, 0, sizeof(_pixelFormat));
	_width = 0;
	_height = 0;
	_pitch = 0;
	_color._r = 1.0f;
	_flags = 0;
	_color._b = 1.0f;
	_color._g = 1.0f;
	_color._a = 1.0f;
	_vScale = 1.0f;
	_uScale = 1.0f;
	_userEffectIndex = 0;
	_userData = nullptr;
	_userEffectState = 1;
	memset(_userEffectArgs, 0, sizeof(_userEffectArgs));
	_path = nullptr;
	_offsetU = 0.0f;
	_offsetIncU = 0.0f;
	_offsetV = 0.0f;
	_offsetIncV = 0.0f;
	_rotationAngle = 0.0f;
	_pivotU = 0.0f;
	_pivotV = 0.0f;
	_rotationInc = 0.0f;
	_pixmap = nullptr;
	_subTextures = nullptr;
	_sharedTexture = nullptr;
	_alphaCompare = -1.0f;
	_surface = nullptr;
	_minFilter = 0;
	_magFilter = 0;
	_addressMode = 0;
	_stageOps[0] = 4;
	_stageOps[1] = 2;
	_stageOps[2] = 0;
	_stageOps[3] = 4;
	_stageOps[4] = 2;
	_stageOps[5] = 1;
}

int Texture::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char argument[1024];
	int opened = 0;

	if (scene->_flags & 0x10) {
		_flags &= 0x2000;
		_color._g = 1.0f;
		_color._b = 1.0f;
		_offsetU = 0.0f;
		_offsetIncU = 0.0f;
		_offsetV = 0.0f;
		_offsetIncV = 0.0f;
		_rotationAngle = 0.0f;
		_rotationInc = 0.0f;
		_pivotU = 0.0f;
		_pivotV = 0.0f;
		_color._a = 1.0f;
		_alphaCompare = -1.0f;
	}

	while (tokenizer->getToken(0, token) >= 0) {
		if (!scumm_stricmp(token, "}")) {
			if (!opened) {
				return -1;
			}

			return 1;
		}

		if (!scumm_stricmp(token, "{")) {
			opened = 1;
		} else if (!scumm_stricmp(token, "Weight")) {
			tokenizer->readFloat(&_color._r, 0);
		} else if (!scumm_stricmp(token, "Scaling")) {
			tokenizer->readFloat(&_color._g, 0);
			tokenizer->readFloat(&_color._b, 0);
		} else if (!scumm_stricmp(token, "Offset")) {
			tokenizer->readFloat(&_offsetU, 0);
			tokenizer->readFloat(&_offsetV, 0);
			_flags |= 0x40000;
			scene->_flags |= 0x2000;
		} else if (!scumm_stricmp(token, "OffsetInc")) {
			tokenizer->readFloat(&_offsetIncU, 0);
			tokenizer->readFloat(&_offsetIncV, 0);
			_flags |= 0x40000;
			scene->_flags |= 0x2000;
		} else if (!scumm_stricmp(token, "Rotation")) {
			tokenizer->readFloat(&_pivotU, 0);
			tokenizer->readFloat(&_pivotV, 0);
			tokenizer->readFloat(&_rotationAngle, 0);
			_flags |= 0x80000;
			scene->_flags |= 0x2000;
		} else if (!scumm_stricmp(token, "RotationInc")) {
			tokenizer->readFloat(&_rotationInc, 0);
			_flags |= 0x80000;
			scene->_flags |= 0x2000;
		} else if (!scumm_stricmp(token, "Size")) {
			tokenizer->readInt(&_width, 0);
			tokenizer->readInt(&_height, 0);
		} else if (!scumm_stricmp(token, "Persp") || !scumm_stricmp(token, "Perspective")) {
			_flags |= 0x400;
		} else if (!scumm_stricmp(token, "bilinear")) {
			_flags |= 0x100;
		} else if (!scumm_stricmp(token, "linear")) {
			_flags &= ~0x100u;
		} else if (!scumm_stricmp(token, "bumpmod") || !scumm_stricmp(token, "colorkey")) {
			_flags |= 0x200;

			if (tokenizer->readFloat(&_colorKeyLow._r, 0) && tokenizer->readFloat(&_colorKeyLow._g, 0) && tokenizer->readFloat(&_colorKeyLow._b, 0)) {
				float value = _colorKeyLow._r >= 0.0f ? _colorKeyLow._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyLow._r = value;
				value = _colorKeyLow._g >= 0.0f ? _colorKeyLow._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyLow._g = value;
				value = _colorKeyLow._b >= 0.0f ? _colorKeyLow._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyLow._b = value;
			}

			_colorKeyHigh._r = _colorKeyLow._r;
			_colorKeyHigh._g = _colorKeyLow._g;
			_colorKeyHigh._b = _colorKeyLow._b;
		} else if (!scumm_stricmp(token, "alphacmp")) {
			tokenizer->readFloat(&_alphaCompare, 0);
		} else if (!scumm_stricmp(token, "colorkey256")) {
			_flags |= 0x200;

			if (tokenizer->readFloat(&_colorKeyLow._r, 0) && tokenizer->readFloat(&_colorKeyLow._g, 0) && tokenizer->readFloat(&_colorKeyLow._b, 0)) {
				float value = _colorKeyLow._r >= 0.0f ? _colorKeyLow._r : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				_colorKeyLow._r = value;
				value = _colorKeyLow._g >= 0.0f ? _colorKeyLow._g : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				_colorKeyLow._g = value;
				value = _colorKeyLow._b >= 0.0f ? _colorKeyLow._b : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				_colorKeyLow._b = value;
				_colorKeyLow._r = (float)((double)0.0039215689f * _colorKeyLow._r);
				_colorKeyLow._g = (float)((double)0.0039215689f * _colorKeyLow._g);
				_colorKeyLow._b = (float)((double)0.0039215689f * _colorKeyLow._b);
			}

			_colorKeyHigh._r = _colorKeyLow._r;
			_colorKeyHigh._g = _colorKeyLow._g;
			_colorKeyHigh._b = _colorKeyLow._b;
		} else if (!scumm_stricmp(token, "colorkey_range")) {
			_flags |= 0x200;

			if (tokenizer->readFloat(&_colorKeyLow._r, 0) && tokenizer->readFloat(&_colorKeyLow._g, 0) && tokenizer->readFloat(&_colorKeyLow._b, 0)) {
				float value = _colorKeyLow._r >= 0.0f ? _colorKeyLow._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyLow._r = value;
				value = _colorKeyLow._g >= 0.0f ? _colorKeyLow._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyLow._g = value;
				value = _colorKeyLow._b >= 0.0f ? _colorKeyLow._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyLow._b = value;
			}

			if (tokenizer->readFloat(&_colorKeyHigh._r, 0) && tokenizer->readFloat(&_colorKeyHigh._g, 0) && tokenizer->readFloat(&_colorKeyHigh._b, 0)) {
				float value = _colorKeyHigh._r >= 0.0f ? _colorKeyHigh._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyHigh._r = value;
				value = _colorKeyHigh._g >= 0.0f ? _colorKeyHigh._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyHigh._g = value;
				value = _colorKeyHigh._b >= 0.0f ? _colorKeyHigh._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_colorKeyHigh._b = value;
			}
		} else if (!scumm_stricmp(token, "envmap")) {
			_flags |= 0x20000;
		} else if (!scumm_stricmp(token, "palettized")) {
			_flags |= 0x1000;
		} else if (!scumm_stricmp(token, "alpha")) {
			_flags |= 0x8000;
		} else if (!scumm_stricmp(token, "alphakey")) {
			_flags |= 0x10000;
		} else if (!scumm_stricmp(token, "hires") || !scumm_stricmp(token, "highres")) {
			_flags |= 0x800;
		} else if (!scumm_stricmp(token, "modulate")) {
			_flags = (_flags & 0xFFFFFF00) | 1;
		} else if (!scumm_stricmp(token, "additive")) {
			_flags = (_flags & 0xFFFFFF00) | 8;
		} else if (!scumm_stricmp(token, "max")) {
			_flags = (_flags & 0xFFFFFF00) | 4;
		} else if (!scumm_stricmp(token, "average")) {
			_flags = (_flags & 0xFFFFFF00) | 2;
		} else if (!scumm_stricmp(token, "enlight")) {
			_flags = (_flags & 0xFFFFFF00) | 0x10;
		} else if (!scumm_stricmp(token, "blending")) {
			_flags = (_flags & 0xFFFFFF00) | 0x20;
			tokenizer->readFloat(&_color._a, 0);
		} else if (!scumm_stricmp(token, "alphablending")) {
			_flags = (_flags & 0xFFFFFF00) | 0x40;
			_color._a = 1.0f;
		} else if (!scumm_stricmp(token, "SubTextures")) {
			if (!_subTextures) {
				_subTextures = new SubTextures();
			}

			tokenizer->getToken(0, argument);
			Common::strlcpy(_subTextures->_name, argument, sizeof(_subTextures->_name));
			tokenizer->readInt(&_subTextures->_frameCount, 0);
			tokenizer->readInt(&_subTextures->_subWidth, 0);
			tokenizer->readInt(&_subTextures->_subHeight, 0);
			tokenizer->readInt(&_subTextures->_columns, 0);
			tokenizer->readInt(&_subTextures->_rows, 0);
		} else if (!scumm_stricmp(token, "UserEffect")) {
			tokenizer->getToken(0, argument);
			TextureEffect *effect = static_cast<TextureEffect *>(scene->_api->_textureEffects.head);
			int effectIndex = 0;

			if (effect) {
				while (scumm_stricmp(argument, effect->_name)) {
					effect = static_cast<TextureEffect *>(effect->_nextLink);
					effectIndex++;

					if (!effect) {
						effectIndex = -1;
						break;
					}
				}
			} else {
				effectIndex = -1;
			}

			_userEffectIndex = effectIndex;

			if (effectIndex >= 0) {
				_flags |= 0x4000;
			}

			tokenizer->getToken(1, argument);
			Common::strlcpy(_userEffectArgs, argument, sizeof(_userEffectArgs));
			scene->_flags |= 0x2000;
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues(&_userData, 0);
		}
	}

	return 1;
}

void *Texture::lock(int flag) {
	return nullptr;
}

void Texture::unlock(int flag) {
}

Texture *Texture::clone(int flag) {
	return nullptr;
}

void *Texture::copyHeader(void *destination) {
	return nullptr;
}

void Texture::release() {
	if (!(_flags & 0x2000)) {
		if (_subTextures) {
			_subTextures->freeSubTextures();
			delete _subTextures;
			_subTextures = nullptr;
		}

		if (_pixmap) {
			if (!(_pixmap->_flags & 0x200)) {
				delete _pixmap;
				_pixmap = nullptr;
			}
		}
	}
}

Pixmap *Texture::createPixmap(Scene *scene, char *pixmapName, char flag) {
	if (!_pixmap) {
		_pixmap = new TexturePixmap(_api);
	}

	TexturePixmap *texturePixmap = static_cast<TexturePixmap *>(_pixmap);
	texturePixmap->_texture = this;

	if (flag) {
		_pixmap->_renderInterface = scene->_mainRenderInterface;

		if (sameFormat(&_api->_pixelFormatArgb32, &_pixelFormat)) {
			texturePixmap->_sharedTextureBuffer = true;
			void *data = lock(0);
			_pixmap->create(&_pixelFormat, _width, _height, _pitch, nullptr, (uint8 *)data, 2, 1, 0);
			unlock(0);
		} else {
			texturePixmap->_sharedTextureBuffer = false;
			_pixmap->create(&_api->_pixelFormatArgb32, _width, _height, 0, nullptr, nullptr, 0, 1, 0);
			void *data = _pixmap->getBuffer(0, -1);
			readPixels((char *)data, _pixmap->_width, _pixmap->_height, &_api->_pixelFormatArgb32, _pixmap->_pitch);
			_pixmap->unlock(0, -1);
		}
	}

	if (pixmapName) {
		Common::strlcpy(_pixmap->_name, pixmapName, sizeof(_pixmap->_name));
	}

	return _pixmap;
}

TexturePixmap::TexturePixmap(E3dApi *owner) : Pixmap(owner) {
	_texture = nullptr;
	_sharedTextureBuffer = false;
}

void *TexturePixmap::getBuffer(int mode, int subPixmap) {
	if (_sharedTextureBuffer) {
		return _texture->lock(0);
	}

	return Pixmap::getBuffer(mode, subPixmap);
}

bool TexturePixmap::unlock(int mode, int subPixmap) {
	if (_sharedTextureBuffer) {
		_texture->unlock(0);
	}

	return _sharedTextureBuffer;
}

bool TexturePixmap::run(Scene *scene) {
	bool result = Pixmap::run(scene);

	if (!_sharedTextureBuffer && result) {
		_texture->writePixels(_buffer, _width, _height, &_api->_pixelFormatArgb32, _pitch);
	}

	return true;
}

int Material::update(Scene *scene, int flag) {
	ObjectNode **table = scene->_selectedRenderInterface->_materials.indexTable;
	int32 tableCount = scene->_selectedRenderInterface->_materials.count;
	int result = 0;

	if (_texture && (_texture->_flags & 0x4000)) {
		_texture->_userEffectState = flag;
		result = 1;
	}

	if (_lightMap && (_lightMap->_flags & 0x4000)) {
		_lightMap->_userEffectState = flag;
		result = 1;
	}

	if (_bumpMap && (_bumpMap->_flags & 0x4000)) {
		_bumpMap->_userEffectState = flag;
		result = 1;
	}

	for (SubMaterial *sub = _subMaterialHead; sub; sub = sub->next) {
		if (!table || sub->index < 0 || sub->index >= tableCount) {
			warning("Material::update(): sub-material %s has no material", sub->name);
			continue;
		}

		Material *other = static_cast<Material *>(table[sub->index]);
		result |= other->update(scene, flag);
	}

	return result;
}

int Material::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char dest[1024];
	char linkTarget[1024];
	char linkMode[1024];
	char linkSource[1024];
	memset(dest, 0, sizeof(dest));
	bool environmentMap = false;
	int textureResult = 0;
	const char *texturePath = nullptr;
	Texture scratchTexture;
	scratchTexture._api = _api;

	if (scene->_currentPath) {
		texturePath = scene->_currentPath->_path;
	}

	if (scene->_flags & 0x10) {
		_flagsD = 0;
		_flagsC = 0;
		_flagsB = 0;
		_transparencyMode = 0;
	}

	_flagsB = (_flagsB & 0x8FFF) | 0x3000;

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{")) {
			continue;
		}

		if (!scumm_stricmp(token, "Fill_Solid")) {
			_fillModeIndex = 0;
		} else if (!scumm_stricmp(token, "Fill_WireFrame")) {
			_fillModeIndex = 1;
		} else if (!scumm_stricmp(token, "Fill_Point")) {
			_fillModeIndex = 2;
		} else if (!scumm_stricmp(token, "None")) {
			_flagsC = 0;
		} else if (!scumm_stricmp(token, "Lambert")) {
			_flagsC = 1;
		} else if (!scumm_stricmp(token, "Gouraud")) {
			_flagsC = 2;
		} else if (!scumm_stricmp(token, "Phong")) {
			_flagsC = 3;
		} else if (!scumm_stricmp(token, "Metal")) {
			_flagsC = 4;
		} else if (!scumm_stricmp(token, "Ambient")) {
			if (tokenizer->readFloat(&_ambient._r, 0) && tokenizer->readFloat(&_ambient._g, 0) && tokenizer->readFloat(&_ambient._b, 0)) {
				float value = _ambient._r >= 0.0f ? _ambient._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_ambient._r = value;
				value = _ambient._g >= 0.0f ? _ambient._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_ambient._g = value;
				value = _ambient._b >= 0.0f ? _ambient._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_ambient._b = value;
			}
		} else if (!scumm_stricmp(token, "Diffuse")) {
			if (tokenizer->readFloat(&_diffuse._r, 0) && tokenizer->readFloat(&_diffuse._g, 0) && tokenizer->readFloat(&_diffuse._b, 0)) {
				float value = _diffuse._r >= 0.0f ? _diffuse._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_diffuse._r = value;
				value = _diffuse._g >= 0.0f ? _diffuse._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_diffuse._g = value;
				value = _diffuse._b >= 0.0f ? _diffuse._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_diffuse._b = value;
			}
		} else if (!scumm_stricmp(token, "Specular")) {
			if (tokenizer->readFloat(&_specular._r, 0) && tokenizer->readFloat(&_specular._g, 0) && tokenizer->readFloat(&_specular._b, 0)) {
				float value = _specular._r >= 0.0f ? _specular._r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_specular._r = value;
				value = _specular._g >= 0.0f ? _specular._g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_specular._g = value;
				value = _specular._b >= 0.0f ? _specular._b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				_specular._b = value;
			}
		} else if (!scumm_stricmp(token, "Ambient256")) {
			if (tokenizer->readFloat(&_ambient._r, 0) && tokenizer->readFloat(&_ambient._g, 0) && tokenizer->readFloat(&_ambient._b, 0)) {
				_ambient.clamp(0.0f, 255.0f);
				_ambient._r = (float)((double)0.0039215689f * _ambient._r);
				_ambient._g = (float)((double)0.0039215689f * _ambient._g);
				_ambient._b = (float)((double)0.0039215689f * _ambient._b);
			}
		} else if (!scumm_stricmp(token, "Diffuse256")) {
			if (tokenizer->readFloat(&_diffuse._r, 0) && tokenizer->readFloat(&_diffuse._g, 0) && tokenizer->readFloat(&_diffuse._b, 0)) {
				float value = _diffuse._r >= 0.0f ? _diffuse._r : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				_diffuse._r = value;
				value = _diffuse._g >= 0.0f ? _diffuse._g : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				_diffuse._g = value;
				value = _diffuse._b >= 0.0f ? _diffuse._b : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				_diffuse._b = value;
				_diffuse._r = (float)((double)0.0039215689f * _diffuse._r);
				_diffuse._g = (float)((double)0.0039215689f * _diffuse._g);
				_diffuse._b = (float)((double)0.0039215689f * _diffuse._b);
			}
		} else if (!scumm_stricmp(token, "Specular256")) {
			if (tokenizer->readFloat(&_specular._r, 0) && tokenizer->readFloat(&_specular._g, 0) && tokenizer->readFloat(&_specular._b, 0)) {
				_specular.clamp(0.0f, 255.0f);
				_specular._r = (float)((double)0.0039215689f * _specular._r);
				_specular._g = (float)((double)0.0039215689f * _specular._g);
				_specular._b = (float)((double)0.0039215689f * _specular._b);
			}
		} else if (!scumm_stricmp(token, "Shininess")) {
			tokenizer->readFloat(&_specularPower, 0);
		} else if (!scumm_stricmp(token, "Strength")) {
			tokenizer->readFloat(&_specularLevel, 0);
		} else if (!scumm_stricmp(token, "twosides")) {
			_flagsB |= 2;
		} else if (!scumm_stricmp(token, "wrapu")) {
			_flagsB |= 4;
		} else if (!scumm_stricmp(token, "wrapv")) {
			_flagsB |= 8;
		} else if (!scumm_stricmp(token, "wrapuv")) {
			_flagsB |= 0xC;
		} else if (!scumm_stricmp(token, "zwrite")) {
			_flagsB |= 0x1000;
		} else if (!scumm_stricmp(token, "no_zwrite")) {
			_flagsB &= ~0x1000;
		} else if (!scumm_stricmp(token, "ztest")) {
			_flagsB |= 0x2000;
		} else if (!scumm_stricmp(token, "no_ztest")) {
			_flagsB &= ~0x2000;
		} else if (!scumm_stricmp(token, "transgroup_sorting") || !scumm_stricmp(token, "transpgroup_sorting")) {
			_flagsB |= 0x4000;
		} else if (!scumm_stricmp(token, "no_sorting")) {
			_flagsB &= ~0x4000;
		} else if (!scumm_stricmp(token, "particles")) {
			_flagsB |= 0x800;
		} else if (!scumm_stricmp(token, "particles_params")) {
			_flagsB |= 0x800;
			tokenizer->readFloat(&_particleParamA, 0);
			tokenizer->readFloat(&_particleParamB, 0);
		} else if (!scumm_stricmp(token, "distance_detail")) {
			_flagsB |= 0x400;
			tokenizer->readFloat(&_distanceNear, 0);
			tokenizer->readFloat(&_distanceFar, 0);
		} else if (!scumm_stricmp(token, "copy")) {
			_flagsD = 16;

			if (_texture) {
				Common::strlcpy(_texture->_name, dest, sizeof(_texture->_name));
			} else {
				_texture = createTexture(dest, texturePath);

				if (!_texture) {
					int error = _api->_debugLog.error("Error creating texture in material %s", _name);

					if ((scratchTexture._pixelFormat._flags & 1) && scratchTexture._pixelFormat._palette) {
						free(scratchTexture._pixelFormat._palette);
					}

					return error;
				}
			}
		} else if (!scumm_stricmp(token, "Transparency")) {
			scratchTexture._flags = 0;
			scratchTexture._color._a = 1.0f;
			scratchTexture._color._r = 1.0f;
			textureResult = scratchTexture.Texture::readProperties(scene, tokenizer);
			_transparencyMode = (uint8)scratchTexture._flags;
			_opacity = scratchTexture._color._a;
			_flagsB = (_flagsB & 0xAFFF) | 0x4000;
		} else if (!scumm_stricmp(token, "Texture") || !scumm_stricmp(token, "SlideMap")) {
			tokenizer->getToken(0, dest);

			if (_texture) {
				Common::strlcpy(_texture->_name, dest, sizeof(_texture->_name));
			} else {
				_texture = createTexture(dest, texturePath);

				if (!_texture) {
					int error = _api->_debugLog.error("Error creating texture in material %s", _name);

					if ((scratchTexture._pixelFormat._flags & 1) && scratchTexture._pixelFormat._palette) {
						free(scratchTexture._pixelFormat._palette);
					}

					return error;
				}
			}

			textureResult = _texture->readProperties(scene, tokenizer);
			_flagsD |= 2;

			if (_texture->_flags & 0x20000) {
				environmentMap = true;
			}
		} else if (!scumm_stricmp(token, "LightMap")) {
			tokenizer->getToken(0, dest);

			if (_lightMap) {
				Common::strlcpy(_lightMap->_name, dest, sizeof(_lightMap->_name));
			} else {
				_lightMap = createTexture(dest, texturePath);

				if (!_lightMap) {
					int error = _api->_debugLog.error("Error creating lightmap in material %s", _name);

					if ((scratchTexture._pixelFormat._flags & 1) && scratchTexture._pixelFormat._palette) {
						free(scratchTexture._pixelFormat._palette);
					}

					return error;
				}
			}

			textureResult = _lightMap->readProperties(scene, tokenizer);
			_flagsD |= 4;

			if (_lightMap->_flags & 0x20000) {
				environmentMap = true;
			}
		} else if (!scumm_stricmp(token, "BumpMap")) {
			tokenizer->getToken(0, dest);

			if (_bumpMap) {
				Common::strlcpy(_bumpMap->_name, dest, sizeof(_bumpMap->_name));
			} else {
				_bumpMap = createTexture(dest, texturePath);

				if (!_bumpMap) {
					int error = _api->_debugLog.error("Error creating bumpmap in material %s", _name);

					if ((scratchTexture._pixelFormat._flags & 1) && scratchTexture._pixelFormat._palette) {
						free(scratchTexture._pixelFormat._palette);
					}

					return error;
				}
			}

			textureResult = _bumpMap->readProperties(scene, tokenizer);
			_flagsD |= 8;

			if (_bumpMap->_flags & 0x20000) {
				environmentMap = true;
			}
		} else if (!scumm_stricmp(token, "SubMaterial")) {
			tokenizer->getToken(0, dest);
			SubMaterial *sub = new SubMaterial();
			memset((void *)sub, 0, sizeof(SubMaterial));
			_flagsB |= 0x20;
			char *prefixed = scene->prefixName(dest);

			if (prefixed) {
				Common::strlcpy(sub->name, prefixed, sizeof(sub->name));
			}

			if (_subMaterialHead) {
				_subMaterialTail->next = sub;
				sub->prev = _subMaterialTail;
				sub->next = nullptr;
				_subMaterialTail = sub;
				_subMaterialCount++;
			} else {
				_subMaterialHead = sub;
				_subMaterialTail = sub;
				sub->next = nullptr;
				sub->prev = nullptr;
				_subMaterialCount = 1;
			}
		} else if (!scumm_stricmp(token, "ModifySubMaterial")) {
			int subIndex = 0;
			tokenizer->readInt(&subIndex, 0);
			tokenizer->getToken(0, dest);

			if (!_subMaterialCount) {
				if ((scratchTexture._pixelFormat._flags & 1) && scratchTexture._pixelFormat._palette) {
					free(scratchTexture._pixelFormat._palette);
				}

				return 0;
			}

			int position = subIndex % _subMaterialCount;
			SubMaterial *sub = nullptr;

			if (position < 0) {
				warning("Material::readProperties(): negative sub-material index");
			} else if (_subMaterialTable) {
				sub = _subMaterialTable[position];
			} else {
				sub = _subMaterialHead;
				int step = 0;

				while (sub && position != step) {
					sub = sub->next;
					step++;
				}
			}

			if (!sub) {
				if ((scratchTexture._pixelFormat._flags & 1) && scratchTexture._pixelFormat._palette) {
					free(scratchTexture._pixelFormat._palette);
				}

				return 0;
			}

			_flagsB |= 0x20;
			char *prefixed = scene->prefixName(dest);
			ObjectNode *node = _api->_currentRenderInterfaceMaterials->head;
			int found = 0;

			if (node) {
				while (scumm_stricmp(prefixed, node->_name)) {
					node = node->_nextLink;
					found++;

					if (!node) {
						found = -1;
						break;
					}
				}
			} else {
				found = -1;
			}

			sub->index = found;
		} else if (!scumm_stricmp(token, "link")) {
			tokenizer->getToken(0, linkTarget);
			tokenizer->getToken(0, linkMode);
			tokenizer->getToken(0, linkSource);

			if (!_propertyList._count) {
				initProperties();
			}

			if (!PropertyLink::create(scene, &_propertyList, linkTarget, linkMode, linkSource)) {
				_api->_debugLog.error("Error trying to link properties in object %s", _name);
			}
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues(&_userData, 0);
		} else if (textureResult < 0) {
			break;
		}
	}

	if (environmentMap) {
		_flagsB |= 1;
	}

	prepareFlags();

	if ((scratchTexture._pixelFormat._flags & 1) && scratchTexture._pixelFormat._palette) {
		free(scratchTexture._pixelFormat._palette);
	}

	return 1;
}

uint32 *Material::readBinary(Scene *scene, uint32 *data) {
	const char *texturePath = nullptr;

	if (scene->_currentPath) {
		texturePath = scene->_currentPath->_path;
	}

	uint32 first = READ_LE_UINT32(&data[0]);
	_flagsC = (uint16)(first & 0xFFFF);
	_flagsD = (uint16)(first >> 16);
	uint32 bits = READ_LE_UINT32(&data[1]);
	memcpy(&_ambient._r, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[2]);
	memcpy(&_ambient._g, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[3]);
	memcpy(&_ambient._b, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[4]);
	memcpy(&_diffuse._r, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[5]);
	memcpy(&_diffuse._g, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[6]);
	memcpy(&_diffuse._b, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[7]);
	memcpy(&_specular._r, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[8]);
	memcpy(&_specular._g, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[9]);
	memcpy(&_specular._b, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[10]);
	memcpy(&_specularPower, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[11]);
	memcpy(&_specularLevel, &bits, sizeof(float));
	uint32 *cursor = data + 12;

	if (_flagsD & 2) {
		_texture = createTexture((const char *)(data + 12), texturePath);

		if (!_texture) {
			_api->_debugLog.error("Error Allocating Texture %s", (const char *)data + 48);
			return nullptr;
		}

		bits = READ_LE_UINT32(&data[20]);
		memcpy(&_texture->_color._r, &bits, sizeof(float));
		bits = READ_LE_UINT32(&data[21]);
		memcpy(&_texture->_color._g, &bits, sizeof(float));
		bits = READ_LE_UINT32(&data[22]);
		memcpy(&_texture->_color._b, &bits, sizeof(float));
		cursor = data + 23;
	}

	prepareFlags();

	while (READ_LE_UINT32(cursor) != 0xFFFFED00) {
		cursor++;
	}

	return cursor + 1;
}

int Material::copyTo(RenderMaterial *destination) {
	return 0;
}

int Material::release() {
	if (_texture) {
		_texture->release();
		_texture = nullptr;
	}

	if (_lightMap) {
		_lightMap->release();
		_lightMap = nullptr;
	}

	if (_bumpMap) {
		_bumpMap->release();
		_bumpMap = nullptr;
	}

	SubMaterial *sub = _subMaterialHead;

	while (sub) {
		SubMaterial *next = sub->next;
		delete sub;
		sub = next;
	}

	if (_subMaterialTable) {
		free(_subMaterialTable);
		_subMaterialTable = nullptr;
	}

	_subMaterialHead = nullptr;
	_subMaterialTail = nullptr;
	_subMaterialCount = 0;

	if (!(_flagsB & 0x8000)) {
		ListNode *node = _propertyList._head;

		while (node) {
			ListNode *next = node->_next;
			void *value = node->_value;

			if (value) {
				operator delete(value);
			}

			if (value != (void *)node && !(_propertyList._flags & 2)) {
				delete reinterpret_cast<Property *>(node);
			}

			node = next;
		}

		_propertyList.clear(false);
	}

	return 0;
}

int16 Material::prepareFlags() {
	_flagsA = 0;

	switch (_flagsC) {
	case 0:
		_flagsA = 0;
		break;

	case 1:
	case 2:
	case 3:
	case 4:
		_flagsA = 1;
		break;

	default:
		break;
	}

	if (_flagsB & 1) {
		_flagsA |= 4;
	}

	int16 result = 0;
	Scene *scene = _api->_currentScene;

	if (scene) {
		_flagsA |= (uint16)scene->_materialFlagsOr;
		result = (int16)_flagsA;
		_flagsA = (uint16)(result & scene->_materialFlagsMask);
	}

	return result;
}

int invokeMaterialCallbacks(Mesh *mesh, Material *material, int first, int count) {
	E3dApi *api = material->_api;
	int result = 0;
	SubMaterial *sub = material->_subMaterialHead;

	while (sub) {
		ObjectList *list = api->_currentRenderInterfaceMaterials;
		ObjectNode *node = nullptr;

		if (list->count > 0 && sub->index >= 0) {
			int position = sub->index % list->count;

			if (list->indexTable) {
				node = list->indexTable[position];
			} else {
				node = list->head;
				int step = 0;

				while (node && position != step) {
					node = node->_nextLink;
					step++;
				}
			}
		}

		if (!node) {
			warning("invokeMaterialCallbacks(): sub-material %s has no material", sub->name);
			return result;
		}

		Material *other = static_cast<Material *>(node);
		result = other->_drawFunction(mesh, other, first, count);
		sub = sub->next;
	}

	return result;
}

int Texture::writePixels(uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *sourceFormat, int sourcePitch) {
	char *pixels = (char *)lock(0);
	_api->_pixelFormats.convert(source, sourceWidth, sourceHeight, sourceFormat, sourcePitch, pixels, _width, _height, &_pixelFormat, _pitch, 0);
	unlock(0);
	return 0;
}

int Texture::readPixels(char *destination, int destinationWidth, int destinationHeight, PixelFormat *destinationFormat, int destinationPitch) {
	uint8 *pixels = (uint8 *)lock(1);
	_api->_pixelFormats.convert(pixels, _width, _height, &_pixelFormat, _pitch, destination, destinationWidth, destinationHeight, destinationFormat, destinationPitch, 0);
	unlock(0);
	return 0;
}

SubTextures::SubTextures() {
	memset(_name, 0, sizeof(_name));
	_subWidth = 0;
	_subHeight = 0;
	_columns = 0;
	_rows = 0;
	_currentFrame = 0;
	_frameCount = 0;
	_imageCount = 0;
	_uStep = 0.0f;
	_vStep = 0.0f;
	_frames = nullptr;
	_images = nullptr;
}

void SubTextures::freeSubTextures() {
	if (_images) {
		for (int32 i = 0; i < _imageCount; i++) {
			Texture *image = _images[i].texture;
			image->release();
			image = _images[i].texture;

			if (image) {
				if ((image->_pixelFormat._flags & 1) && image->_pixelFormat._palette) {
					free(image->_pixelFormat._palette);
					image->_pixelFormat._palette = nullptr;
				}

				delete image;
			}
		}
	}

	if (_images) {
		free(_images);
		_images = nullptr;
	}

	if (_frames) {
		free(_frames);
		_frames = nullptr;
	}
}

int SubTextures::createSubTextures(RenderInterfaceBase *renderInterface, Scene *scene, RenderMaterial *material, Texture *target) {
	E3dApi *api = scene->_api;
	int32 tilesPerImage = _columns * _rows;

	if (!tilesPerImage) {
		warning("SubTextures::createSubTextures(): empty tile grid in %s", _name);
		return -1;
	}

	int32 count = _frameCount / tilesPerImage;
	Texture *owner = target;
	Texture *restore = nullptr;
	target->_subTextures = nullptr;
	target->_width = 32;
	target->_height = 32;
	renderInterface->initTexture(scene, material, static_cast<RenderTexture *>(target));
	uint32 shared = target->_flags & 0x2000;

	if (shared && target->_subTextures) {
		return -1;
	}

	if (shared && !target->_subTextures) {
		restore = target;
		owner = target->_sharedTexture;

		if (!owner) {
			warning("SubTextures::createSubTextures(): shared texture without a source");
			return -1;
		}
	}

	owner->_subTextures = this;

	if (_images) {
		free(_images);
		_images = nullptr;
	}

	_images = (SubTextureImage *)malloc(count * sizeof(SubTextureImage));

	if (_frames) {
		free(_frames);
		_frames = nullptr;
	}

	_frames = (SubTextureFrame *)malloc(_frameCount * sizeof(SubTextureFrame));
	_currentFrame = 0;
	_imageCount = count;

	for (int32 i = 0; i < count; i++) {
		Texture *image = owner->clone(0);
		char stem[256];
		Common::strcpy_s(stem, api->_paths.replaceExtension(_name, nullptr));
		Common::sprintf_s(image->_name, "*sub_%s_%04d", stem, i);
		image->_width = _subWidth;
		image->_height = _subHeight;
		renderInterface->initTexture(scene, material, static_cast<RenderTexture *>(image));
		_images[i].texture = image;
		char pixmapName[256];
		Common::sprintf_s(pixmapName, "subpix_%s_%04d\t", stem, i);
		_images[i].pixmap = image->createPixmap(scene, pixmapName, 1);
	}

	int32 tile = 0;
	int32 imageIndex = 0;
	float u = 0.0f;
	float v = 0.0f;
	_uStep = 1.0f / (float)_columns;
	_vStep = 1.0f / (float)_rows;
	Pixmap loaded(api);

	for (int32 frame = 0; frame < _frameCount; frame++) {
		loaded.loadNumberedImage(_name, frame, 0, 0);
		_frames[frame].image = &_images[imageIndex];
		_frames[frame].u = u;
		_frames[frame].v = v;
		float bottom = _vStep + v;
		float right = _uStep + u;
		loaded.blitFitted(_frames[frame].image->pixmap, u, v, right, bottom, 0.0f, 0.0f, 1.0f, 1.0f);
		_frames[frame].image->pixmap->run(scene);
		u = right;

		if (right >= 1.0f) {
			v = _vStep + v;
			u = 0.0f;
		}

		tile++;

		if (tile == tilesPerImage) {
			tile = 0;
			u = 0.0f;
			v = 0.0f;
			imageIndex++;
		}
	}

	if (restore) {
		restore->_subTextures = this;
	}

	return 1;
}

int SubTextures::setFrame(int frame) {
	int result = frame;

	if (frame < 0) {
		result = 0;
	}

	if (result >= _frameCount) {
		result = _frameCount - 1;
	}

	_currentFrame = result;
	return result;
}

Texture *SubTextures::getFrameData() {
	return _frames[_currentFrame].image->texture;
}

Texture *SubTextures::getFrameInfo(float *u, float *v) {
	if (u) {
		*u = _frames[_currentFrame].u;
	}

	if (v) {
		*v = _frames[_currentFrame].v;
	}

	return _frames[_currentFrame].image->texture;
}

Property *Material::findProperty(const char *propertyName) {
	if (!_propertyList._count) {
		initProperties();
	}

	return static_cast<Property *>(_propertyList.find(propertyName, 2));
}

void *Material::initProperties() {
	Property *property = new Property("blending", 131076, &_opacity);
	_propertyList.append(property, 0);
	property = new Property("diffuse", 262156, &_diffuse);
	_propertyList.append(property, 0);
	property = new Property("diffuseR", 131076, &_diffuse._r);
	_propertyList.append(property, 0);
	property = new Property("diffuseG", 131076, &_diffuse._g);
	_propertyList.append(property, 0);
	property = new Property("diffuseB", 131076, &_diffuse._b);
	void *result = _propertyList.append(property, 0);

	if (_texture) {
		property = new Property("texture_UScale", 131076, &_texture->_color._g);
		_propertyList.append(property, 0);
		property = new Property("texture_VScale", 131076, &_texture->_color._b);
		_propertyList.append(property, 0);
		property = new Property("texture_UOffset", 131076, &_texture->_offsetU);
		_propertyList.append(property, 0);
		property = new Property("texture_VOffset", 131076, &_texture->_offsetV);
		_propertyList.append(property, 0);
		property = new Property("texture_Angle", 131076, &_texture->_rotationInc);
		_propertyList.append(property, 0);
		property = new Property("texture_usereffect_state", 65540, &_texture->_userEffectState);
		return _propertyList.append(property, 0);
	}

	return result;
}

FlcPlayer *FlcPlayer::create(E3dApi *api, int playerFlags, const char *path, PixelFormat *destinationFormat, int width, int height, int pitch, int delay) {
	Common::Path gamePath = makeGamePath(api, path);
	Common::SeekableReadStream *file = JfxStream::loadFile(gamePath);

	if (!file) {
		warning("FlcPlayer::create(): cannot open '%s' (resolved to '%s', current directory '%s')", path, gamePath.toString().c_str(), api->_paths._currentDirectory.c_str());
		return nullptr;
	}

	uint8 header[128];

	if (file->size() < 128 || file->read(header, 128) != 128) {
		warning("FlcPlayer::create(): %s is too short", path);
		delete file;
		return nullptr;
	}

	uint16 magic = READ_LE_UINT16(header + 4);

	if (magic != 0xAF11 && magic != 0xAF12) {
		delete file;
		return nullptr;
	}

	FlcPlayer *player = new FlcPlayer();
	memset(player->_palette, 0, sizeof(player->_palette));
	player->_dataSize = (int32)READ_LE_UINT32(header) - 128;
	player->_frameCount = READ_LE_UINT16(header + 6);
	player->_frameWidth = READ_LE_UINT16(header + 8);
	player->_frameHeight = READ_LE_UINT16(header + 10);
	player->_destHeight = height;
	player->_destPitch = pitch;
	player->_delayCounter = 0;
	player->_destWidth = width;
	player->_frameDelay = delay;
	PixelFormat *playerFormat = destinationFormat;

	if (!playerFormat) {
		playerFormat = &api->_pixelFormatIndexed8;
	}

	player->_format = *playerFormat;
	player->_flags = playerFlags;
	player->_currentFrame = 0;
	player->_firstFrame = 0;
	player->_cursor = 128;
	player->_stream = file;
	player->_decoder = nullptr;

	if (width == player->_frameWidth && height == player->_frameHeight) {
		player->_flags = playerFlags | 8;
		player->_rowBytes = pitch;
	} else {
		player->_rowBytes = player->_frameWidth * player->_format._bytesPerPixel;
	}

	file->seek(0);
	player->_decoder = new Video::FlicDecoder();

	if (!player->_decoder->loadStream(file)) {
		warning("FlcPlayer::create(): %s is not a FLC file", path);
		delete player->_decoder;
		player->_decoder = nullptr;
		player->_stream = nullptr;

		if ((player->_format._flags & 1) && player->_format._palette) {
			free(player->_format._palette);
			player->_format._palette = nullptr;
		}

		delete player;
		return nullptr;
	}

	return player;
}

FlcPlayer *FlcPlayer::rewind(FlcPlayer *player) {
	player->_cursor = 128;
	player->_currentFrame = 0;

	if (player->_decoder) {
		player->_decoder->rewind();
	}

	return player;
}

void FlcPlayer::destroy(FlcPlayer *player) {
	if (!player) {
		return;
	}

	delete player->_decoder;
	player->_decoder = nullptr;
	player->_stream = nullptr;

	if ((player->_format._flags & 1) && player->_format._palette) {
		free(player->_format._palette);
		player->_format._palette = nullptr;
	}

	delete player;
}

int FlcPlayer::decodeFrame(FlcPlayer *player, uint8 *buffer) {
	if (player->_delayCounter > 0) {
		player->_delayCounter--;
		return 0;
	}

	player->_delayCounter = player->_frameDelay;

	if (player->_currentFrame >= player->_frameCount) {
		if (!(player->_flags & 4)) {
			return 0;
		}

		rewind(player);
	}

	if (!(player->_flags & 8)) {
		return 0;
	}

	Common::SeekableReadStream *input = player->_stream;
	int32 chunkStart = player->_cursor;
	input->seek(chunkStart);
	uint32 chunkSize = input->readUint32LE();
	uint16 chunkType = input->readUint16LE();

	if (chunkType == 0xF100) {
		while (true) {
			player->_cursor = chunkStart + chunkSize;

			if (player->_firstFrame) {
				player->_currentFrame++;
				return 1;
			}

			player->_frameCount++;
			chunkStart = player->_cursor;
			player->_firstFrame = 1;
			input->seek(chunkStart);
			chunkSize = input->readUint32LE();
			chunkType = input->readUint16LE();

			if (chunkType != 0xF100) {
				break;
			}
		}
	}

	input->seek(chunkStart);
	const Graphics::Surface *frame = player->_decoder->decodeNextFrame();
	player->_cursor = chunkStart + chunkSize;

	if (frame) {
		if (player->_decoder->hasDirtyPalette()) {
			const byte *source = player->_decoder->getPalette();

			for (int i = 0; i < 256; i++) {
				float color[4];
				color[0] = (float)((double)(source[3 * i] >> 2) * 0.01587301587301587);
				color[1] = (float)((double)(source[3 * i + 1] >> 2) * 0.01587301587301587);
				color[2] = (float)((double)(source[3 * i + 2] >> 2) * 0.01587301587301587);
				color[3] = 0.0f;

				if (!(player->_format._flags & 1)) {
					uint8 packed[4] = { 0, 0, 0, 0 };
					player->_format.packColor(packed, color);
					player->_palette[i] = READ_LE_UINT32(packed);
				} else {
					if (!player->_format._palette) {
						player->_format._palette = (float *)malloc(16 * (1 << player->_format._bitsPerPixel));
						memset(player->_format._palette, 0, 16 * (1 << player->_format._bitsPerPixel));
					}

					float *entry = &player->_format._palette[4 * i];
					entry[0] = color[0];
					entry[1] = color[1];
					entry[2] = color[2];
					entry[3] = color[3];
				}
			}
		}

		uint32 bytesPerPixel = player->_format._bytesPerPixel;

		for (int y = 0; y < player->_frameHeight && y < frame->h; y++) {
			const uint8 *row = (const uint8 *)frame->getBasePtr(0, y);
			uint8 *out = buffer + y * player->_rowBytes;

			for (int x = 0; x < player->_frameWidth && x < frame->w; x++) {
				if (bytesPerPixel == 1) {
					out[x] = row[x];
				} else if (bytesPerPixel == 2) {
					WRITE_LE_UINT16(out + 2 * x, (uint16)player->_palette[row[x]]);
				} else if (bytesPerPixel == 4) {
					WRITE_LE_UINT32(out + 4 * x, player->_palette[row[x]]);
				}
			}
		}
	}

	player->_currentFrame++;
	return 1;
}

uint8 *PixelFormat::packColor(uint8 *destination, float *color) {
	if (_flags & 1) {
		float best = 1000000.0f;
		int bestIndex = 0;
		int count = 1 << _bitsPerPixel;
		float *entry = _palette;

		if (entry) {
			int i = 0;

			if (count > 0) {
				do {
					float green = color[1] - entry[1];
					float blue = color[2] - entry[2];
					float red = color[0] - entry[0];
					float distance = blue * blue + green * green + red * red;

					if (distance == 0.0f) {
						*destination = (uint8)i;
						return destination;
					}

					if (distance < best) {
						best = distance;
						bestIndex = i;
					}

					i++;
					entry += 4;
				} while (i < count);

				if (best > 1000000.0f) {
					bestIndex = -bestIndex;
				}
			}
		}

		*destination = (uint8)bestIndex;
		return destination;
	}

	uint32 value = 0;

	for (uint32 i = 0; i < 4; i++) {
		float channel = color[i];

		if (i == 3 && _bitCount[3] == 1) {
			if (channel < 0.5f) {
				channel = 0.0f;
			} else {
				channel = 1.0f;
			}
		}

		value |= _mask[i] & ((uint32)(int64)(float)((double)(uint32)((1 << _bitCount[i]) - 1) * (double)channel) << _shift[i]);
	}

	for (uint32 i = 0; i < _bytesPerPixel && i < 4; i++) {
		destination[i] = (uint8)(value >> (8 * i));
	}

	return destination;
}

void PixelFormat::unpackColor(float *color, uint8 *source) {
	if (_flags & 1) {
		uint8 index = source[0];
		color[0] = _palette[4 * index];
		color[1] = _palette[4 * index + 1];
		color[2] = _palette[4 * index + 2];
		color[3] = _palette[4 * index + 3];
		return;
	}

	uint32 value = 0;

	for (uint32 i = 0; i < _bytesPerPixel && i < 4; i++) {
		value |= (uint32)source[i] << (8 * i);
	}

	for (int i = 0; i < 4; i++) {
		if ((1 << _bitCount[i]) != 1) {
			color[i] = (float)((value & _mask[i]) >> _shift[i]) / (float)(uint32)((1 << _bitCount[i]) - 1);
		}
	}
}

int PixelFormat::initDefaultFormats(E3dApi *api) {
	api->_pixelFormatRgb24._mask[0] = 16711680;
	api->_pixelFormatRgb32._mask[0] = 16711680;
	api->_pixelFormatArgb32._mask[0] = 16711680;
	api->_pixelFormatRgb24._flags = 0;
	api->_pixelFormatRgb24._bitsPerPixel = 24;
	api->_pixelFormatRgb24._bytesPerPixel = 3;
	api->_pixelFormatRgb24._bitCount[0] = 8;
	api->_pixelFormatRgb24._bitCount[1] = 8;
	api->_pixelFormatRgb24._bitCount[2] = 8;
	api->_pixelFormatRgb24._bitCount[3] = 0;
	api->_pixelFormatRgb24._mask[1] = 65280;
	api->_pixelFormatRgb24._mask[2] = 255;
	api->_pixelFormatRgb24._mask[3] = 0;
	api->_pixelFormatRgb24._shift[0] = 16;
	api->_pixelFormatRgb24._shift[1] = 8;
	api->_pixelFormatRgb24._shift[2] = 0;
	api->_pixelFormatRgb24._shift[3] = 0;
	api->_pixelFormatRgb24._palette = nullptr;
	api->_pixelFormatRgb32._flags = 0;
	api->_pixelFormatRgb32._bitsPerPixel = 24;
	api->_pixelFormatRgb32._bytesPerPixel = 4;
	api->_pixelFormatRgb32._bitCount[0] = 8;
	api->_pixelFormatRgb32._bitCount[1] = 8;
	api->_pixelFormatRgb32._bitCount[2] = 8;
	api->_pixelFormatRgb32._bitCount[3] = 0;
	api->_pixelFormatRgb32._mask[1] = 65280;
	api->_pixelFormatRgb32._mask[2] = 255;
	api->_pixelFormatRgb32._mask[3] = 0;
	api->_pixelFormatRgb32._shift[0] = 16;
	api->_pixelFormatRgb32._shift[1] = 8;
	api->_pixelFormatRgb32._shift[2] = 0;
	api->_pixelFormatRgb32._shift[3] = 0;
	api->_pixelFormatRgb32._palette = nullptr;
	api->_pixelFormatArgb32._flags = 0;
	api->_pixelFormatArgb32._bitsPerPixel = 32;
	api->_pixelFormatArgb32._bytesPerPixel = 4;
	api->_pixelFormatArgb32._bitCount[0] = 8;
	api->_pixelFormatArgb32._bitCount[1] = 8;
	api->_pixelFormatArgb32._bitCount[2] = 8;
	api->_pixelFormatArgb32._bitCount[3] = 8;
	api->_pixelFormatArgb32._mask[1] = 65280;
	api->_pixelFormatArgb32._mask[2] = 255;
	api->_pixelFormatArgb32._mask[3] = 0xFF000000;
	api->_pixelFormatArgb32._shift[0] = 16;
	api->_pixelFormatArgb32._shift[1] = 8;
	api->_pixelFormatArgb32._shift[2] = 0;
	api->_pixelFormatArgb32._shift[3] = 24;
	api->_pixelFormatArgb32._palette = nullptr;
	api->_pixelFormatRgb32Depth5.init(0, 24, 4, 5, 5, 5, 0, 2031616, 7936, 31, 0, 16, 8, 0, 0, nullptr);
	api->_pixelFormatArgb32Depth5.init(0, 32, 4, 5, 5, 5, 5, 2031616, 7936, 31, 520093696, 16, 8, 0, 24, nullptr);
	api->_pixelFormatRgb565.init(0, 16, 2, 5, 6, 5, 0, 63488, 2016, 31, 0, 11, 5, 0, 0, nullptr);
	api->_pixelFormatRgb555.init(0, 15, 2, 5, 5, 5, 0, 31744, 992, 31, 0, 10, 5, 0, 0, nullptr);
	api->_pixelFormatIndexed8.init(1, 8, 1, 0, 0, 0, 0, 255, 0, 0, 0, 0, 0, 0, 0, nullptr);
	return 0;
}

TexelConversion *createChannelTables(PixelFormat *format) {
	TexelConversion *conversion = new TexelConversion();
	memset((void *)conversion, 0, sizeof(TexelConversion));
	conversion->_format = *format;

	for (int i = 0; i < 256; i++) {
		float level = (float)i * 0.003921569f;
		float red[4] = { level, 0.0f, 0.0f, 0.0f };
		float green[4] = { 0.0f, level, 0.0f, 0.0f };
		float blue[4] = { 0.0f, 0.0f, level, 0.0f };
		float alpha[4] = { 0.0f, 0.0f, 0.0f, level };
		uint8 packed[4];
		memset(packed, 0, sizeof(packed));
		format->packColor(packed, red);
		conversion->_redTable[i] = READ_LE_UINT32(packed);
		memset(packed, 0, sizeof(packed));
		format->packColor(packed, green);
		conversion->_greenTable[i] = READ_LE_UINT32(packed);
		memset(packed, 0, sizeof(packed));
		format->packColor(packed, blue);
		conversion->_blueTable[i] = READ_LE_UINT32(packed);
		memset(packed, 0, sizeof(packed));

		if (!(format->_flags & 1)) {
			format->packColor(packed, alpha);
		} else {
			packed[0] = (uint8)format->nearestPaletteIndex(alpha, 1000000.0f);
		}

		conversion->_alphaTable[i] = READ_LE_UINT32(packed);
	}

	return conversion;
}

TexelConversion *PixelFormatList::setConvertFlag(TexelConversion *conversion) {
	_convertFlag = conversion;
	return conversion;
}

char *PixelFormatList::copyOrStretch(char *source, int sourceWidth, int sourceHeight, int sourcePitch, char *destination, int destinationWidth, int destinationHeight, int destinationPitch, TexelConversion *conversion) {
	int rowPitch = sourcePitch;

	if (!rowPitch) {
		rowPitch = 4 * sourceWidth;
	}

	int copyWidth = destinationWidth;
	int outputPitch = destinationPitch;
	uint32 bytesPerPixel = conversion->_format._bytesPerPixel;

	if (!copyWidth) {
		copyWidth = sourceWidth;

		if (!outputPitch) {
			outputPitch = sourceWidth * bytesPerPixel;
		}
	}

	int copyHeight = destinationHeight;

	if (!copyHeight) {
		copyHeight = sourceHeight;
	}

	if (!outputPitch) {
		outputPitch = copyWidth * bytesPerPixel;
	}

	char *output = destination;

	if (!output) {
		output = (char *)malloc(copyHeight * copyWidth * bytesPerPixel);

		if (!output) {
			return output;
		}

		outputPitch = copyWidth * bytesPerPixel;
	}

	if (sourceWidth == copyWidth && sourceHeight == copyHeight) {
		if (isArgb32(&conversion->_format)) {
			uint32 rowBytes = copyWidth * bytesPerPixel;
			char *in = source;
			char *out = output;

			for (int row = 0; row < copyHeight; row++) {
				memcpy(out, in, rowBytes);
				in += rowPitch;
				out += outputPitch;
			}

			return output;
		}

		if (bytesPerPixel == 2) {
			char *out = output;
			const uint8 *in = (const uint8 *)source;

			for (int row = 0; row < copyHeight; row++) {
				const uint8 *pixel = in;
				uint8 *outPixel = (uint8 *)out;

				for (int col = 0; col < copyWidth; col++) {
					uint16 value = (uint16)(conversion->_greenTable[pixel[1]] | conversion->_redTable[pixel[2]] | conversion->_blueTable[pixel[0]] | conversion->_alphaTable[pixel[3]]);
					WRITE_LE_UINT16(outPixel, value);
					outPixel += 2;
					pixel += 4;
				}

				in += rowPitch;
				out += outputPitch;
			}
		} else if (bytesPerPixel == 4) {
			conversion->copyToDword(source, rowPitch, output, outputPitch, copyWidth, copyHeight);
		}

		return output;
	}

	if (bytesPerPixel == 2) {
		conversion->stretchToWord(source, sourceWidth, sourceHeight, rowPitch, (uint16 *)output, outputPitch, copyWidth, copyHeight);
	} else if (bytesPerPixel == 4) {
		conversion->stretchToDword(source, sourceWidth, sourceHeight, rowPitch, (int *)output, outputPitch, copyWidth, copyHeight);
	}

	return output;
}

void TexelConversion::stretchToWord(void *source, int sourceWidth, int sourceHeight, int sourcePitch, uint16 *destination, int destinationPitch, int destinationWidth, int destinationHeight) {
	if (destinationWidth == 0 || destinationHeight == 0) {
		warning("TexelConversion::stretchToWord(): empty destination");
		return;
	}

	int32 stepX = (int32)((uint32)sourceWidth << 16) / destinationWidth;
	int32 stepY = (int32)((uint32)sourceHeight << 16) / destinationHeight;
	int32 yAccumulator = 0;
	uint8 *outRow = (uint8 *)destination;

	for (int row = 0; row < destinationHeight; row++) {
		int32 xAccumulator = 0;
		uint8 *out = outRow;

		for (int col = 0; col < destinationWidth; col++) {
			const uint8 *pixel = (const uint8 *)source + 4 * (xAccumulator >> 16) + sourcePitch * (yAccumulator >> 16);
			uint32 value = READ_LE_UINT32(pixel);
			WRITE_LE_UINT16(out, (uint16)(_redTable[(value >> 16) & 0xFF] | _greenTable[(value >> 8) & 0xFF] | _blueTable[value & 0xFF] | _alphaTable[value >> 24]));
			xAccumulator += stepX;
			out += 2;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}
}

void TexelConversion::copyToDword(void *source, int sourcePitch, void *destination, int destinationPitch, int width, int height) {
	const uint8 *inRow = (const uint8 *)source;
	uint8 *outRow = (uint8 *)destination;

	for (int row = 0; row < height; row++) {
		const uint8 *pixel = inRow;
		uint8 *out = outRow;

		for (int col = 0; col < width; col++) {
			WRITE_LE_UINT32(out, _greenTable[pixel[1]] | _redTable[pixel[2]] | _blueTable[pixel[0]] | _alphaTable[pixel[3]]);
			pixel += 4;
			out += 4;
		}

		inRow += sourcePitch;
		outRow += destinationPitch;
	}
}

void TexelConversion::stretchToDword(void *source, int sourceWidth, int sourceHeight, int sourcePitch, int *destination, int destinationPitch, int destinationWidth, int destinationHeight) {
	if (destinationWidth == 0 || destinationHeight == 0) {
		warning("TexelConversion::stretchToDword(): empty destination");
		return;
	}

	int32 stepX = (int32)((uint32)sourceWidth << 16) / destinationWidth;
	int32 stepY = (int32)((uint32)sourceHeight << 16) / destinationHeight;
	int32 yAccumulator = 0;
	uint8 *outRow = (uint8 *)destination;

	for (int row = 0; row < destinationHeight; row++) {
		int32 xAccumulator = 0;
		uint8 *out = outRow;

		for (int col = 0; col < destinationWidth; col++) {
			const uint8 *pixel = (const uint8 *)source + 4 * (xAccumulator >> 16) + sourcePitch * (yAccumulator >> 16);
			uint32 value = READ_LE_UINT32(pixel);
			WRITE_LE_UINT32(out, _redTable[(value >> 16) & 0xFF] | _greenTable[(value >> 8) & 0xFF] | _blueTable[value & 0xFF] | _alphaTable[value >> 24]);
			xAccumulator += stepX;
			out += 4;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}
}

char *PixelFormatList::convert(uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *sourceFormat, int sourcePitch, char *destination, int destinationWidth, int destinationHeight, PixelFormat *destinationFormat, int destinationPitch, int bilinear) {
	if (_convertFlag && destinationFormat) {
		if (isArgb32(sourceFormat) && sameFormat(destinationFormat, &_convertFlag->_format)) {
			return copyOrStretch((char *)source, sourceWidth, sourceHeight, sourcePitch, destination, destinationWidth, destinationHeight, destinationPitch, _convertFlag);
		}
	}

	if (!sourcePitch) {
		sourcePitch = sourceWidth * sourceFormat->_bytesPerPixel;
	}

	if (!destinationFormat) {
		destinationFormat = sourceFormat;
	}

	int width = destinationWidth;

	if (!width) {
		width = sourceWidth;

		if (!destinationPitch) {
			destinationPitch = sourceWidth * destinationFormat->_bytesPerPixel;
		}
	}

	int height = destinationHeight;

	if (!height) {
		height = sourceHeight;
	}

	if (!destinationPitch) {
		destinationPitch = width * destinationFormat->_bytesPerPixel;
	}

	char *output = destination;

	if (!output) {
		output = (char *)malloc(height * width * destinationFormat->_bytesPerPixel);

		if (!output) {
			return output;
		}

		destinationPitch = width * destinationFormat->_bytesPerPixel;
	}

	if (bilinear) {
		warning("PixelFormatList::convert(): bilinear conversion is not supported");
	}

	float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	if (sourceWidth == width && sourceHeight == height) {
		if (sameFormat(destinationFormat, sourceFormat)) {
			uint32 rowBytes = width * destinationFormat->_bytesPerPixel;
			const uint8 *in = source;
			char *out = output;

			for (int row = 0; row < height; row++) {
				memcpy(out, in, rowBytes);
				in += sourcePitch;
				out += destinationPitch;
			}

			return output;
		}

		const uint8 *inRow = source;
		uint8 *outRow = (uint8 *)output;

		for (int row = 0; row < height; row++) {
			const uint8 *in = inRow;
			uint8 *out = outRow;

			for (int col = 0; col < width; col++) {
				if ((destinationFormat->_flags & 1) && (sourceFormat->_flags & 1) && destinationFormat->_palette && sourceFormat->_palette &&
				    destinationFormat->_palette[4 * *in] == sourceFormat->_palette[4 * *in] && destinationFormat->_palette[4 * *in + 1] == sourceFormat->_palette[4 * *in + 1] &&
				    destinationFormat->_palette[4 * *in + 2] == sourceFormat->_palette[4 * *in + 2] && destinationFormat->_palette[4 * *in + 3] == sourceFormat->_palette[4 * *in + 3]) {
					*out = *in;
				} else {
					uint8 pixel[4] = { 0, 0, 0, 0 };

					for (uint32 i = 0; i < sourceFormat->_bytesPerPixel && i < 4; i++) {
						pixel[i] = in[i];
					}

					sourceFormat->unpackColor(color, pixel);
					destinationFormat->packColor(out, color);
				}

				out += destinationFormat->_bytesPerPixel;
				in += sourceFormat->_bytesPerPixel;
			}

			inRow += sourcePitch;
			outRow += destinationPitch;
		}

		return output;
	}

	if (width == 0 || height == 0) {
		warning("PixelFormatList::convert(): empty destination");
		return output;
	}

	int32 stepX = (int32)((uint32)sourceWidth << 16) / width;
	int32 stepY = (int32)((uint32)sourceHeight << 16) / height;
	int32 yAccumulator = 0;
	uint8 *outRow = (uint8 *)output;

	for (int row = 0; row < height; row++) {
		int32 xAccumulator = 0;
		uint8 *out = outRow;

		for (int col = 0; col < width; col++) {
			const uint8 *in = source + sourcePitch * (yAccumulator >> 16) + sourceFormat->_bytesPerPixel * (xAccumulator >> 16);

			if ((destinationFormat->_flags & 1) && (sourceFormat->_flags & 1) && destinationFormat->_palette && sourceFormat->_palette &&
			    destinationFormat->_palette[4 * *in] == sourceFormat->_palette[4 * *in] && destinationFormat->_palette[4 * *in + 1] == sourceFormat->_palette[4 * *in + 1] &&
			    destinationFormat->_palette[4 * *in + 2] == sourceFormat->_palette[4 * *in + 2] && destinationFormat->_palette[4 * *in + 3] == sourceFormat->_palette[4 * *in + 3]) {
				*out = *in;
			} else {
				uint8 pixel[4] = { 0, 0, 0, 0 };

				for (uint32 i = 0; i < sourceFormat->_bytesPerPixel && i < 4; i++) {
					pixel[i] = in[i];
				}

				sourceFormat->unpackColor(color, pixel);
				destinationFormat->packColor(out, color);
			}

			xAccumulator += stepX;
			out += destinationFormat->_bytesPerPixel;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}

	return output;
}

void PixelFormat::init(int16 formatFlags, char bits, char bytes, int redBits, int greenBits, int blueBits, int alphaBits, int redMask, int greenMask, int blueMask, int alphaMask, int redShift, int greenShift, int blueShift, int alphaShift, float *paletteData) {
	_flags = formatFlags;
	_bitsPerPixel = bits;
	_bytesPerPixel = bytes;
	_bitCount[0] = redBits;
	_bitCount[1] = greenBits;
	_bitCount[2] = blueBits;
	_bitCount[3] = alphaBits;
	_mask[0] = redMask;
	_mask[1] = greenMask;
	_mask[2] = blueMask;
	_mask[3] = alphaMask;
	_shift[0] = redShift;
	_shift[1] = greenShift;
	_shift[2] = blueShift;
	_shift[3] = alphaShift;
	_palette = paletteData;
}

void PixelFormat::freePalette() {
	if (_flags & 1) {
		if (_palette) {
			free(_palette);
			_palette = nullptr;
		}
	}
}

int PixelFormat::nearestPaletteIndex(float *color, float limit) {
	float best = 1000000.0f;
	int bestIndex = 0;
	int count = 1 << _bitsPerPixel;

	if (_palette && count > 0) {
		float *entry = _palette;

		for (int i = 0; i < count; i++) {
			float green = color[1] - entry[1];
			float blue = color[2] - entry[2];
			float red = color[0] - entry[0];
			float distance = blue * blue + green * green + red * red;

			if (distance == 0.0f) {
				return i;
			}

			if (distance < best) {
				bestIndex = i;
				best = distance;
			}

			entry += 4;
		}
	}

	if (best > limit) {
		return -bestIndex;
	}

	return bestIndex;
}

PixelFormatList::PixelFormatList() {
	_entryHead = nullptr;
	_entryTail = nullptr;
	_entryCount = 0;
	_convertFlag = nullptr;
	_colorTablesInitialized = false;
	memset(_multiplyTable, 0, sizeof(_multiplyTable));
}

PixelFormatList::~PixelFormatList() {
	ListNode *node = _entryHead;

	while (node) {
		ListNode *next = node->_next;
		PixelFormatEntry *entry = static_cast<PixelFormatEntry *>(node->_value);

		for (int i = 0; i < 8; i++) {
			if (entry->_blitTables[i]._channelTable[0] && entry->_blitTables[i]._channelTable[0] != _multiplyTable) {
				free(entry->_blitTables[i]._channelTable[0]);
			}
		}

		delete entry;
		delete node;
		node = next;
	}

	_entryCount = 0;
	_entryTail = nullptr;
	_entryHead = nullptr;
}

char PixelFormatList::initColorTables() {
	char result = _colorTablesInitialized;

	if (!_colorTablesInitialized) {
		_colorTablesInitialized = true;

		for (int row = 0; row < 256; row++) {
			float scaledRow = (float)((double)row * 0.00392156862745098);

			for (int column = 0; column < 256; column++) {
				result = (char)(int64)((float)column * scaledRow);
				_multiplyTable[row * 256 + column] = (uint8)result;
			}
		}
	}

	return result;
}

bool Pixmap::blitConvert(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	destination->_api->_pixelFormats.convert(sourcePixels, sourceX1 - sourceX0, sourceY1 - sourceY0, &source->_format->_format, source->_pitch,
	                                       (char *)destinationPixels, x1 - x0, y1 - y0, &destination->_format->_format, destination->_pitch, 0);
	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitCopy4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 sourcePitch = source->_pitch;
	int32 destinationPitch = destination->_pitch;
	int32 spanWidth = x1 - x0;
	int32 spanHeight = y1 - y0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		const uint8 *inRow = sourcePixels + sourcePitch * (yAccumulator >> 16);
		int32 xAccumulator = 0;

		for (int32 column = 0; column < spanWidth; column++) {
			WRITE_LE_UINT32(outRow + 4 * column, READ_LE_UINT32(inRow + 4 * (xAccumulator >> 16)));
			xAccumulator += stepX;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitColorKey4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 spanWidth = x1 - x0;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->_pitch;
	int32 destinationPitch = destination->_pitch;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (!spanWidth || !spanHeight) {
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	uint32 key = ((uint32)(uint8)(int64)(source->_colorKey._a * 255.0f) << 24) | ((uint32)(uint8)(int64)(source->_colorKey._r * 255.0f) << 16) |
	             ((uint32)(uint8)(int64)(source->_colorKey._g * 255.0f) << 8) | (uint32)(uint8)(int64)(source->_colorKey._b * 255.0f);
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		int32 xAccumulator = 0;

		for (int32 column = 0; column < spanWidth; column++) {
			uint32 pixel = READ_LE_UINT32(sourcePixels + sourcePitch * (yAccumulator >> 16) + 4 * (xAccumulator >> 16));

			if (pixel != key) {
				WRITE_LE_UINT32(outRow + 4 * column, pixel);
			}

			xAccumulator += stepX;
		}

		outRow += destinationPitch;
		yAccumulator += stepY;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitCopyMaster4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 destinationPitch = destination->_pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->_pitch;
	int32 spanWidth = x1 - x0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (!spanWidth || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->_format->_blitTables[source->_format->_index];

	if (!tables->_channelTable[0]) {
		warning("Pixmap::blitCopyMaster4to4(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const uint8 *tableB = (const uint8 *)tables->_channelTable[2] - 256 * (int64)(source->_masterColor._b * -255.0f);
	const uint8 *tableG = (const uint8 *)tables->_channelTable[1] - 256 * (int64)(source->_masterColor._g * -255.0f);
	const uint8 *tableR = (const uint8 *)tables->_channelTable[0] - 256 * (int64)(source->_masterColor._r * -255.0f);
	const uint8 *tableA = (const uint8 *)tables->_channelTable[3] - 256 * (int64)(source->_masterColor._a * -255.0f);
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		int32 xAccumulator = 0;
		uint8 *out = outRow;

		for (int32 column = 0; column < spanWidth; column++) {
			const uint8 *pixel = sourcePixels + sourcePitch * (yAccumulator >> 16) + 4 * (xAccumulator >> 16);
			out[0] = tableB[pixel[0]];
			out[1] = tableG[pixel[1]];
			out[2] = tableR[pixel[2]];
			out[3] = tableA[pixel[3]];
			xAccumulator += stepX;
			out += 4;
		}

		outRow += destinationPitch;
		yAccumulator += stepY;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitColorKeyMaster4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 spanWidth = x1 - x0;
	int32 destinationPitch = destination->_pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->_pitch;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->_format->_blitTables[source->_format->_index];

	if (!tables->_channelTable[0]) {
		warning("Pixmap::blitColorKeyMaster4to4(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const uint8 *tableB = (const uint8 *)tables->_channelTable[2] - 256 * (int64)(source->_masterColor._b * -255.0f);
	const uint8 *tableG = (const uint8 *)tables->_channelTable[1] - 256 * (int64)(source->_masterColor._g * -255.0f);
	const uint8 *tableR = (const uint8 *)tables->_channelTable[0] - 256 * (int64)(source->_masterColor._r * -255.0f);
	const uint8 *tableA = (const uint8 *)tables->_channelTable[3] - 256 * (int64)(source->_masterColor._a * -255.0f);
	uint32 key = ((uint32)(uint8)(int64)(source->_colorKey._a * 255.0f) << 24) | ((uint32)(uint8)(int64)(source->_colorKey._r * 255.0f) << 16) |
	             ((uint32)(uint8)(int64)(source->_colorKey._g * 255.0f) << 8) | (uint32)(uint8)(int64)(source->_colorKey._b * 255.0f);
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		int32 xAccumulator = 0;
		uint8 *out = outRow;

		for (int32 column = 0; column < spanWidth; column++) {
			const uint8 *pixel = sourcePixels + sourcePitch * (yAccumulator >> 16) + 4 * (xAccumulator >> 16);

			if (READ_LE_UINT32(pixel) != key) {
				out[0] = tableB[pixel[0]];
				out[1] = tableG[pixel[1]];
				out[2] = tableR[pixel[2]];
				out[3] = tableA[pixel[3]];
			}

			xAccumulator += stepX;
			out += 4;
		}

		outRow += destinationPitch;
		yAccumulator += stepY;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitCopy4to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 destinationPitch = destination->_pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->_pitch;
	int32 spanWidth = x1 - x0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->_format->_blitTables[source->_format->_index];

	if (!tables->_channelTable[0]) {
		warning("Pixmap::blitCopy4to2(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const Color4 *master = &destination->_api->_neutralMasterColor;

	if (source->_blitMode == 2 || source->_blitMode == 3) {
		master = &source->_masterColor;
	}

	const uint8 *tableB = (const uint8 *)tables->_channelTable[2] - 512 * (int64)(master->_b * -63.0f);
	const uint8 *tableG = (const uint8 *)tables->_channelTable[1] - 512 * (int64)(master->_g * -63.0f);
	const uint8 *tableR = (const uint8 *)tables->_channelTable[0] - 512 * (int64)(master->_r * -63.0f);
	const uint8 *tableA = (const uint8 *)tables->_channelTable[3] - 512 * (int64)(master->_a * -63.0f);
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		int32 xAccumulator = 0;
		uint8 *out = outRow;

		for (int32 column = 0; column < spanWidth; column++) {
			const uint8 *pixel = sourcePixels + sourcePitch * (yAccumulator >> 16) + 4 * (xAccumulator >> 16);
			uint32 value = READ_LE_UINT16(tableB + 2 * pixel[0]);
			value |= READ_LE_UINT16(tableG + 2 * pixel[1]);
			value |= READ_LE_UINT16(tableR + 2 * pixel[2]);
			value |= READ_LE_UINT16(tableA + 2 * pixel[3]);
			WRITE_LE_UINT16(out, (uint16)value);
			xAccumulator += stepX;
			out += 2;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitColorKey4to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 destinationPitch = destination->_pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->_pitch;
	int32 spanWidth = x1 - x0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->_format->_blitTables[source->_format->_index];

	if (!tables->_channelTable[0]) {
		warning("Pixmap::blitColorKey4to2(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const Color4 *master = &destination->_api->_neutralMasterColor;

	if (source->_blitMode == 2 || source->_blitMode == 3) {
		master = &source->_masterColor;
	}

	const uint8 *tableB = (const uint8 *)tables->_channelTable[2] - 512 * (int64)(master->_b * -63.0f);
	const uint8 *tableG = (const uint8 *)tables->_channelTable[1] - 512 * (int64)(master->_g * -63.0f);
	const uint8 *tableR = (const uint8 *)tables->_channelTable[0] - 512 * (int64)(master->_r * -63.0f);
	const uint8 *tableA = (const uint8 *)tables->_channelTable[3] - 512 * (int64)(master->_a * -63.0f);
	uint32 key = ((uint32)(uint8)(int64)(source->_colorKey._a * 255.0f) << 24) | ((uint32)(uint8)(int64)(source->_colorKey._r * 255.0f) << 16) |
	             ((uint32)(uint8)(int64)(source->_colorKey._g * 255.0f) << 8) | (uint32)(uint8)(int64)(source->_colorKey._b * 255.0f);
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		int32 xAccumulator = 0;
		uint8 *out = outRow;

		for (int32 column = 0; column < spanWidth; column++) {
			const uint8 *pixel = sourcePixels + sourcePitch * (yAccumulator >> 16) + 4 * (xAccumulator >> 16);

			if (READ_LE_UINT32(pixel) != key) {
				uint32 value = READ_LE_UINT16(tableB + 2 * pixel[0]);
				value |= READ_LE_UINT16(tableG + 2 * pixel[1]);
				value |= READ_LE_UINT16(tableR + 2 * pixel[2]);
				value |= READ_LE_UINT16(tableA + 2 * pixel[3]);
				WRITE_LE_UINT16(out, (uint16)value);
			}

			xAccumulator += stepX;
			out += 2;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitCopy2to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 sourcePitch = source->_pitch;
	int32 spanWidth = x1 - x0;
	int32 spanHeight = y1 - y0;
	int32 destinationPitch = destination->_pitch;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		const uint8 *inRow = sourcePixels + sourcePitch * (yAccumulator >> 16);
		int32 xAccumulator = 0;

		for (int32 column = 0; column < spanWidth; column++) {
			WRITE_LE_UINT16(outRow + 2 * column, READ_LE_UINT16(inRow + 2 * (xAccumulator >> 16)));
			xAccumulator += stepX;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitColorKey2to2(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 sourcePitch = source->_pitch;
	int32 destinationPitch = destination->_pitch;
	int32 spanWidth = x1 - x0;
	int32 spanHeight = y1 - y0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	float keyColor[4] = { source->_colorKey._r, source->_colorKey._g, source->_colorKey._b, source->_colorKey._a };
	uint8 keyBytes[4] = { 0, 0, 0, 0 };
	source->_format->_format.packColor(keyBytes, keyColor);
	uint16 key = (uint16)(keyBytes[0] | (keyBytes[1] << 8));
	int32 yAccumulator = 0;
	uint8 *outRow = destinationPixels;

	for (int32 row = 0; row < spanHeight; row++) {
		int32 xAccumulator = 0;

		for (int32 column = 0; column < spanWidth; column++) {
			uint16 pixel = READ_LE_UINT16(sourcePixels + sourcePitch * (yAccumulator >> 16) + 2 * (xAccumulator >> 16));

			if (pixel != key) {
				WRITE_LE_UINT16(outRow + 2 * column, pixel);
			}

			xAccumulator += stepX;
		}

		outRow += destinationPitch;
		yAccumulator += stepY;
	}

	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

void BlitTables::init(PixelFormatList *list, PixelFormat *source, PixelFormat *destination) {
	if (_channelTable[0]) {
		return;
	}

	list->initColorTables();

	if (source->_bytesPerPixel == 4 && destination->_bytesPerPixel == 4) {
		_channelTable[0] = list->_multiplyTable;
		_channelTable[1] = list->_multiplyTable;
		_channelTable[2] = list->_multiplyTable;
		_channelTable[3] = list->_multiplyTable;
	}

	if (source->_bytesPerPixel == 4 && destination->_bytesPerPixel == 2) {
		uint8 *block = (uint8 *)malloc(0x20000);
		memset(block, 0, 0x20000);
		_channelTable[0] = block;
		_channelTable[1] = block + 0x8000;
		_channelTable[3] = block + 0x18000;
		_channelTable[2] = block + 0x10000;
		float maxRed = (float)(1 << source->_bitCount[0]) - 1.0f;
		float maxGreen = (float)(1 << source->_bitCount[1]) - 1.0f;
		float maxBlue = (float)(1 << source->_bitCount[2]) - 1.0f;
		float maxAlpha = (float)(1 << source->_bitCount[3]) - 1.0f;

		for (int32 level = 0; level < 64; level++) {
			int32 rowOffset = level << 8;

			for (int32 value = 0; value < 256; value++) {
				float channel = (float)value * 0.003921569f;
				float master = (float)level * 0.015873017f;
				float product = channel * master;
				float red[4] = { product, 0.0f, 0.0f, 0.0f };
				float green[4] = { 0.0f, product, 0.0f, 0.0f };
				float blue[4] = { 0.0f, 0.0f, product, 0.0f };
				float alpha[4] = { 0.0f, 0.0f, 0.0f, product };
				destination->packColor((uint8 *)_channelTable[0] + 2 * rowOffset + 2 * (int64)(channel * maxRed), red);
				destination->packColor((uint8 *)_channelTable[1] + 2 * rowOffset + 2 * (int64)(channel * maxGreen), green);
				destination->packColor((uint8 *)_channelTable[2] + 2 * rowOffset + 2 * (int64)(channel * maxBlue), blue);
				uint8 *alphaEntry = (uint8 *)_channelTable[3] + 2 * rowOffset + 2 * (int64)(channel * maxAlpha);

				if (!(destination->_flags & 1)) {
					destination->packColor(alphaEntry, alpha);
				} else {
					*alphaEntry = (uint8)destination->nearestPaletteIndex(alpha, 1000000.0f);
				}
			}
		}
	}
}

PixelFormatEntry *PixelFormatEntry::init(PixelFormatList *list, const PixelFormat *entryFormat, const char *formatName) {
	_format._flags = 0;
	_format._palette = nullptr;

	for (int i = 0; i < 8; i++) {
		_blitTables[i]._channelTable[3] = nullptr;
		_blitTables[i]._channelTable[2] = nullptr;
		_blitTables[i]._channelTable[1] = nullptr;
		_blitTables[i]._channelTable[0] = nullptr;
		_blitTables[i]._blitFunction = nullptr;
	}

	Common::strlcpy(_name, formatName, sizeof(_name));
	_format = *entryFormat;
	_index = list->_entryCount;
	ListNode *node = new ListNode();
	node->_key = _name;
	node->_value = this;
	node->_prev = nullptr;
	node->_next = nullptr;

	if (list->_entryHead) {
		list->_entryTail->_next = node;
		node->_next = nullptr;
		node->_prev = list->_entryTail;
		list->_entryTail = node;
		list->_entryCount++;
		return this;
	}

	list->_entryHead = node;
	list->_entryTail = node;
	node->_next = nullptr;
	node->_prev = nullptr;
	list->_entryCount = 1;
	return this;
}

PixelFormatEntry *PixelFormatList::find(PixelFormat *format, Pixmap *pixmap) {
	ListNode *node = _entryHead;

	while (node) {
		PixelFormatEntry *entry = static_cast<PixelFormatEntry *>(node->_value);

		if (sameFormat(format, &entry->_format)) {
			return entry;
		}

		node = node->_next;
	}

	char formatName[56];
	Common::sprintf_s(formatName, "%d(%d),%d%d%d%d", format->_bytesPerPixel, format->_bitsPerPixel, format->_bitCount[0], format->_bitCount[1], format->_bitCount[2], format->_bitCount[3]);
	PixelFormatEntry *entry = new PixelFormatEntry();
	memset((void *)entry, 0, sizeof(PixelFormatEntry));
	entry->init(this, format, formatName);
	entry->_defaultBlitTable = pixmap->_blitTable;
	selectBlitTable();
	return entry;
}

void PixelFormatList::selectBlitTable() {
	for (ListNode *outerNode = _entryHead; outerNode; outerNode = outerNode->_next) {
		PixelFormatEntry *outer = static_cast<PixelFormatEntry *>(outerNode->_value);
		int slot = 0;

		for (ListNode *innerNode = _entryHead; innerNode; innerNode = innerNode->_next) {
			PixelFormatEntry *inner = static_cast<PixelFormatEntry *>(innerNode->_value);

			if (slot >= 8) {
				warning("PixelFormatList::selectBlitTable(): more than eight pixel formats");
				break;
			}

			BlitTables *tables = &outer->_blitTables[slot];

			if (inner->_format._bytesPerPixel == 4) {
				if (outer->_format._bytesPerPixel == 4) {
					tables->init(this, &inner->_format, &outer->_format);
					tables->_blitFunction = blitTable4to4;
					slot++;
					continue;
				}

				if (outer->_format._bytesPerPixel == 2) {
					tables->init(this, &inner->_format, &outer->_format);
					tables->_blitFunction = blitTable4to2;
					slot++;
					continue;
				}
			}

			if (inner->_format._bytesPerPixel == 2 && outer->_format._bytesPerPixel == 2) {
				tables->init(this, &inner->_format, &outer->_format);
				tables->_blitFunction = blitTable2to2;
				slot++;
			} else if (sameFormat(&outer->_format, &inner->_format)) {
				tables->init(this, &inner->_format, &outer->_format);
				tables->_blitFunction = outer->_defaultBlitTable;
				slot++;
			} else {
				tables->init(this, &inner->_format, &outer->_format);
				tables->_blitFunction = blitTableConvert;
				slot++;
			}
		}
	}
}

int Pixmap::convertTo16Bit(Pixmap *destination) {
	uint8 *sourceRow = (uint8 *)getBuffer(0, -1);
	uint8 *destinationRow = (uint8 *)destination->getBuffer(0, -1);
	uint32 pairs = _width >> 1;

	if (!sourceRow || !destinationRow) {
		warning("Pixmap::convertTo16Bit(): pixmap without pixel storage");
		return 0;
	}

	for (uint32 row = 0; row < _height; row++) {
		const uint8 *in = sourceRow;
		uint8 *out = destinationRow;

		for (uint32 pair = 0; pair < pairs; pair++) {
			uint32 first = READ_LE_UINT32(in);
			uint32 low = first & 0xF8;
			uint32 middle = ((first & 0xFC00) | ((first >> 3) & 0x1F0000)) >> 2;
			uint32 second = READ_LE_UINT32(in + 4);
			WRITE_LE_UINT32(out, ((low | middle) >> 3) | (((second & 0xFFF80000) | (8 * ((second & 0xFC00) | (4 * (second & 0xF8))))) << 8));
			in += 8;
			out += 4;
		}

		destinationRow += destination->_pitch;
		sourceRow += _pitch;
	}

	destination->unlock(0, -1);
	return unlock(0, -1);
}

int Material::applyRenderStates(int mode) {
	static const int fillModeTable[3] = { 3, 2, 1 };
	RenderMaterial *renderMaterial = static_cast<RenderMaterial *>(this);
	RenderStateCache &cache = _api->_displayFramework._renderGlobals.stateCache;
	DisplayDevice *device = _api->_displayDevice;
	HwDevice *hardware = device->_renderDevice;
	int result = mode;

	if (mode == -1) {
		if (cache.lastAppliedMaterial == this) {
			return result;
		}
	} else if (mode != 2) {
		return result;
	}

	cache.lastAppliedMaterial = this;
	hardware->setMaterial(renderMaterial->_surfaceMaterial);
	hardware->setRenderState(kHwStateShadeMode, renderMaterial->_shadeMode);
	int fill = fillModeTable[cache.lastAppliedMaterial->_fillModeIndex];

	if (_api->_currentScene->_flags & 0x200000) {
		fill = 2;
	}

	if (cache.lastFillMode != fill) {
		cache.lastFillMode = fill;
		hardware->setRenderState(kHwStateFillMode, fill);
	}

	if (_flagsD & 2) {
		Texture *frame = _texture;

		if (frame->_subTextures) {
			frame = frame->_subTextures->getFrameData();
		}

		cache.currentTextureFrameData = frame;
		hardware->setTexture(0, static_cast<HwTexture *>(frame->_surface));
		hardware->setTextureStageState(0, kHwStageColorOp, frame->_stageOps[0]);
		hardware->setTextureStageState(0, kHwStageColorArg1, frame->_stageOps[1]);
		hardware->setTextureStageState(0, kHwStageColorArg2, frame->_stageOps[2]);
		hardware->setTextureStageState(0, kHwStageAlphaOp, frame->_stageOps[3]);
		hardware->setTextureStageState(0, kHwStageAlphaArg1, frame->_stageOps[4]);
		hardware->setTextureStageState(0, kHwStageAlphaArg2, frame->_stageOps[5]);
		hardware->setTextureStageState(0, kHwStageMagFilter, frame->_magFilter);
		hardware->setTextureStageState(0, kHwStageMinFilter, frame->_minFilter);

		if (frame->_addressMode) {
			hardware->setTextureStageState(0, kHwStageAddress, frame->_addressMode);
		} else {
			hardware->setTextureStageState(0, kHwStageAddress, 1);
			hardware->setRenderState(kMaterialStateWrapU, (_flagsB >> 2) & 1);
			hardware->setRenderState(kMaterialStateWrapV, (_flagsB >> 3) & 1);
		}

		hardware->setRenderState(kHwStateTexturePerspective, (frame->_flags >> 10) & 1);

		if (frame->_flags & 0x200) {
			hardware->setRenderState(kHwStateColorKeyEnable, 1);
		} else {
			hardware->setRenderState(kHwStateColorKeyEnable, 0);
		}
	} else {
		hardware->setTexture(0, nullptr);
	}

	hardware->setRenderState(kHwStateSrcBlend, renderMaterial->_blendSrc);
	hardware->setRenderState(kHwStateDestBlend, renderMaterial->_blendDst);
	hardware->setRenderState(kHwStateAlphaBlendEnable, renderMaterial->_blendEnable);
	Texture *frame = cache.currentTextureFrameData;

	if (renderMaterial->_blendEnable && frame) {
		if (frame->_alphaCompare >= 0.0f) {
			hardware->setRenderState(kHwStateAlphaRef, (uint32)(int64)(frame->_alphaCompare * 65536.0f));
			hardware->setRenderState(kHwStateAlphaFunc, 7);
		}

		if (frame->_alphaCompare >= 0.0f) {
			hardware->setRenderState(kHwStateAlphaTestEnable, 1);
		} else {
			hardware->setRenderState(kHwStateAlphaTestEnable, 0);
		}
	} else {
		hardware->setRenderState(kHwStateAlphaTestEnable, 0);
	}

	if (cache.zModeEnabled) {
		int zWrite = renderMaterial->_zWrite;

		if (cache.lastZWriteState != zWrite) {
			int depthKind = 0;

			if (zWrite) {
				depthKind = device->_depthKind;
			}

			hardware->setRenderState(kHwStateZWriteEnable, depthKind);
			cache.lastZWriteState = renderMaterial->_zWrite;
		}
	}

	result = cache.zFuncEnabled;

	if (cache.zFuncEnabled) {
		result = renderMaterial->_zFunc;

		if (cache.lastZFuncMode != result) {
			result = hardware->setRenderState(kHwStateZFunc, result != 0 ? 4 : 8);
			cache.lastZFuncMode = renderMaterial->_zFunc;
		}
	}

	return result;
}

bool ImageLoader::probe(E3dApi *api, const char *path, int32 *width, int32 *height, PixelFormat *format) {
	Common::SeekableReadStream *stream = JfxStream::loadFile(makeGamePath(api, path));

	if (!stream) {
		return false;
	}

	int32 imageFormat = 0;
	bool found = ImageFile::probeJgf(stream, width, height, &imageFormat);

	if (!found && !scumm_stricmp(api->_paths.getExtension(path), ".flc")) {
		uint8 header[128];

		stream->seek(0);

		if (stream->read(header, sizeof(header)) == sizeof(header) && (READ_LE_UINT16(header + 4) == 0xAF11 || READ_LE_UINT16(header + 4) == 0xAF12)) {
			if (width) {
				*width = READ_LE_UINT16(header + 8);
			}

			if (height) {
				*height = READ_LE_UINT16(header + 10);
			}

			imageFormat = 1;
			found = true;
		}
	}

	delete stream;

	if (!found) {
		return false;
	}

	if (format) {
		switch (imageFormat) {
		case 1:
			*format = api->_pixelFormatIndexed8;
			break;

		case 2:
			*format = api->_pixelFormatRgb565;
			break;

		case 3:
			*format = api->_pixelFormatArgb32;
			break;

		default:
			break;
		}
	}

	return true;
}

void *ImageLoader::loadConverted(E3dApi *api, const char *path, int width, int height, PixelFormat *destinationFormat, void *block, int pitch) {
	PixelFormat sourceFormat;
	memset((void *)&sourceFormat, 0, sizeof(sourceFormat));
	int32 imageWidth = 0;
	int32 imageHeight = 0;

	if (!probe(api, path, &imageWidth, &imageHeight, &sourceFormat)) {
		return nullptr;
	}

	PixelFormat *target = destinationFormat;

	if (!target) {
		target = &sourceFormat;
	}

	if (!width) {
		width = imageWidth;
	}

	if (!height) {
		height = imageHeight;
	}

	int rowBytes = width * target->_bytesPerPixel;

	if (pitch) {
		rowBytes = pitch;
	}

	void *output = block;

	if (!output) {
		output = malloc(height * rowBytes);

		if (!output) {
			return nullptr;
		}
	}

	Common::SeekableReadStream *stream = JfxStream::loadFile(makeGamePath(api, path));
	Graphics::Surface decoded;
	bool loaded = false;
	float *flcPalette = nullptr;

	if (stream) {
		loaded = ImageFile::loadJgf(stream, &imageWidth, &imageHeight, decoded);

		if (!loaded && !scumm_stricmp(api->_paths.getExtension(path), ".flc")) {
			stream->seek(0);
			flcPalette = (float *)malloc(16 * 256);
			loaded = flcPalette && decodeFirstFlcFrame(stream, &decoded, flcPalette);
			stream = nullptr;

			if (loaded) {
				sourceFormat._palette = flcPalette;
			}
		}

		delete stream;
	}

	if (!loaded) {
		free(flcPalette);

		if (!block) {
			free(output);
		}

		return nullptr;
	}

	if (!target->_palette && (target->_flags & 1) && sourceFormat._palette) {
		target->_palette = (float *)malloc(16 * (1 << target->_bitsPerPixel));

		if (target->_palette) {
			memset(target->_palette, 0, 16 * (1 << target->_bitsPerPixel));
			memcpy(target->_palette, sourceFormat._palette, 16 * (1 << target->_bitsPerPixel));
		}
	}

	char *result = api->_pixelFormats.convert((uint8 *)decoded.getPixels(), imageWidth, imageHeight, &sourceFormat, 0, (char *)output, width, height, target, rowBytes, 0);
	decoded.free();
	free(flcPalette);

	if (!result) {
		if (!block) {
			free(output);
		}

		return nullptr;
	}

	return output;
}

bool ImageLoader::saveTga(E3dApi *api, const char *path, int width, int height, PixelFormat *sourceFormat, uint8 *pixels, int pitch, int bits) {
	PixelFormat outputFormat;
	memset((void *)&outputFormat, 0, sizeof(outputFormat));

	if (bits == 32) {
		outputFormat = api->_pixelFormatArgb32;
	} else if (bits == 24) {
		outputFormat = api->_pixelFormatRgb24;
	} else {
		warning("ImageLoader::saveTga(): unsupported bit depth %d", bits);
		return false;
	}

	Common::DumpFile file;

	if (!file.open(Common::Path(path))) {
		return false;
	}

	if (!pitch) {
		pitch = width * sourceFormat->_bytesPerPixel;
	}

	uint32 outputBytes = outputFormat._bytesPerPixel;
	uint8 *output = (uint8 *)malloc(height * width * outputBytes);
	uint8 *outRow = output;
	const uint8 *inRow = pixels;
	float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	for (int row = 0; row < height; row++) {
		for (int column = 0; column < width; column++) {
			const uint8 *in = inRow + column * sourceFormat->_bytesPerPixel;
			uint8 *out = outRow + column * outputBytes;
			uint8 pixel[4] = { 0, 0, 0, 0 };

			for (uint32 i = 0; i < sourceFormat->_bytesPerPixel && i < 4; i++) {
				pixel[i] = in[i];
			}

			sourceFormat->unpackColor(color, pixel);
			outputFormat.packColor(out, color);
		}

		inRow += pitch;
		outRow += width * outputBytes;
	}

	uint8 header[18];
	memset(header, 0, sizeof(header));
	header[2] = 2;
	WRITE_LE_UINT16(header + 12, (uint16)width);
	WRITE_LE_UINT16(header + 14, (uint16)height);
	header[16] = (uint8)bits;
	header[17] = 32;

	if (file.write(header, 18) != 18) {
		api->_debugLog.fatalError("Error writing tga header");
		free(output);
		return false;
	}

	file.write(output, height * width * outputBytes);
	free(output);
	file.close();
	return true;
}

} // End of namespace E3d
} // End of namespace ZeroComico
