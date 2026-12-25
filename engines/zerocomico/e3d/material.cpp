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
	if (first->flags != second->flags || first->bitsPerPixel != second->bitsPerPixel || first->bytesPerPixel != second->bytesPerPixel) {
		return false;
	}

	for (int i = 0; i < 4; i++) {
		if (first->bitCount[i] != second->bitCount[i] || first->mask[i] != second->mask[i] || first->shift[i] != second->shift[i]) {
			return false;
		}
	}

	return true;
}

static bool isArgb32(const PixelFormat *format) {
	if (format->flags != 0 || format->bitsPerPixel != 32 || format->bytesPerPixel != 4) {
		return false;
	}

	static const int expectedCount[4] = { 8, 8, 8, 8 };
	static const uint32 expectedMask[4] = { 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000 };
	static const int expectedShift[4] = { 16, 8, 0, 24 };

	for (int i = 0; i < 4; i++) {
		if (format->bitCount[i] != expectedCount[i] || format->mask[i] != expectedMask[i] || format->shift[i] != expectedShift[i]) {
			return false;
		}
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

	if (!api->paths.currentDirectory.empty() && !text.empty() && text[0] != '/') {
		Common::String directory(api->paths.currentDirectory);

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
	E3dApi *api = texture->api;
	FilmState *state = (FilmState *)texture->userData;

	if ((argument == 2 || argument == 4) && state) {
		if (state->width != texture->width || state->height != texture->height || !sameFormat(&texture->pixelFormat, &state->format) || argument == 4 ||
		    scumm_stricmp(texture->name, state->path) || scumm_stricmp(texture->userEffectArgs, state->arguments)) {
			if (state->player) {
				destroy(state->player);
			}

			texture->userData = nullptr;

			if ((state->format.flags & 1) && state->format.palette) {
				free(state->format.palette);
				state->format.palette = nullptr;
			}

			delete state;
		}

		if (argument == 4) {
			return;
		}
	}

	if (!texture->userData) {
		state = new FilmState();

		const char *path = texture->path;
		texture->userData = (char **)state;

		if (path && *path) {
			Common::sprintf_s(state->path, "%s%s", path, texture->name);
		} else {
			Common::strcpy_s(state->path, texture->name);
		}

		Common::strcpy_s(state->arguments, texture->userEffectArgs);
		state->width = texture->width;
		state->height = texture->height;
		state->format = texture->pixelFormat;

		int playerFlags = 0;
		int delay = 1;
		char word[1024];
		Tokenizer tokenizer;
		tokenizer.macros = &api->tokenizerMacros;
		tokenizer.paths = &api->paths;
		tokenizer.openText(texture->userEffectArgs, -1);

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

		state->player = FlcPlayer::create(api, playerFlags, state->path, &texture->pixelFormat, texture->width, texture->height, texture->pitch, delay);

		if (!state->player) {
			api->debugLog.fatalError("Error Opening flic in texture %s", texture->name);
		}

		tokenizer.close();
	}

	if (!(argument & 1)) {
		state = (FilmState *)texture->userData;
		uint8 *buffer = (uint8 *)texture->lock(0);

		if (buffer) {
			decodeFrame(state->player, buffer);
			texture->unlock(0);
		}
	}
}

Font *Font::find(E3dApi *owner, const char *fontName) {
	if (fontName) {
		Font *font = static_cast<Font *>(owner->fontList.head);

		if (!font) {
			return nullptr;
		}

		while (scumm_stricmp(fontName, font->name)) {
			font = static_cast<Font *>(font->nextLink);

			if (!font) {
				return nullptr;
			}
		}

		return font;
	}

	if (!owner->fontList.count) {
		return nullptr;
	}

	int index = 0 % owner->fontList.count;

	if (owner->fontList.indexTable) {
		return static_cast<Font *>(owner->fontList.indexTable[index]);
	}

	Font *font = static_cast<Font *>(owner->fontList.head);
	int position = 0;

	if (!font) {
		return nullptr;
	}

	while (index != position) {
		font = static_cast<Font *>(font->nextLink);
		position++;

		if (!font) {
			return nullptr;
		}
	}

	return font;
}

bool Font::add(E3dApi *owner, Font *font) {
	if (owner->fontList.head) {
		owner->fontList.tail->nextLink = font;
		font->prevLink = owner->fontList.tail;
		font->nextLink = nullptr;
		owner->fontList.tail = font;
		owner->fontList.count++;
		return true;
	}

	owner->fontList.head = font;
	owner->fontList.tail = font;
	font->nextLink = nullptr;
	font->prevLink = nullptr;
	owner->fontList.count = 1;
	return true;
}

TextureEffect::TextureEffect() {
	memset(name, 0, sizeof(name));
	tag = 0;
	prevLink = nullptr;
	nextLink = nullptr;
	api = nullptr;
	callback = nullptr;
}

TextureEffect *TextureEffect::registerEffect(E3dApi *owner, const char *effectName, TextureEffectFn effectCallback) {
	TextureEffect *effect = new TextureEffect();
	effect->api = owner;
	effect->callback = effectCallback;

	if (effectName) {
		Common::strlcpy(effect->name, effectName, sizeof(effect->name));
	}

	if (owner->textureEffects.head) {
		owner->textureEffects.tail->nextLink = effect;
		effect->nextLink = nullptr;
		effect->prevLink = owner->textureEffects.tail;
		owner->textureEffects.tail = effect;
		owner->textureEffects.count++;
		return effect;
	}

	owner->textureEffects.head = effect;
	owner->textureEffects.tail = effect;
	effect->nextLink = nullptr;
	effect->prevLink = nullptr;
	owner->textureEffects.count = 1;
	return effect;
}

int Pixmap::reset(char pixmapFlags) {
	renderInterface = nullptr;
	masterColor.b = 1.0f;
	masterColor.g = 1.0f;
	masterColor.r = 1.0f;
	masterColor.a = 1.0f;
	color.b = 1.0f;
	color.g = 1.0f;
	color.r = 1.0f;
	color.a = 1.0f;
	flags = 4 * (pixmapFlags & 0xF);
	currentSubPixmap = 0;
	fontContext = nullptr;
	userData = nullptr;
	buffer = nullptr;
	subPixmapCount = 1;
	memset(pipeline, 0, sizeof(pipeline));
	pitch = 0;
	height = 0;
	width = 0;
	field98 = 0;
	widthFactor = 0.0f;
	heightFactor = 0.0f;
	displayRelative = false;
	blitMode = 0;
	format = nullptr;
	target = nullptr;
	blitTable = blitTable4to4;
	return 0;
}

Pixmap::Pixmap(E3dApi *owner, char pixmapFlags, PixelFormat *pixelFormat, int pixmapWidth, int pixmapHeight) {
	memset(name, 0, sizeof(name));
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = owner;
	masterColor.b = 0.0f;
	masterColor.g = 0.0f;
	masterColor.r = 0.0f;
	masterColor.a = 1.0f;
	color.a = 1.0f;
	color.b = 0.0f;
	color.g = 0.0f;
	color.r = 0.0f;
	colorKey.a = 1.0f;
	colorKey.b = 0.0f;
	colorKey.g = 0.0f;
	colorKey.r = 0.0f;
	reset(pixmapFlags);

	if (pixelFormat) {
		format = api->pixelFormats.find(pixelFormat, this);
	}

	width = pixmapWidth;
	height = pixmapHeight;
}

Pixmap::Pixmap(E3dApi *owner) {
	memset(name, 0, sizeof(name));
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = owner;
	masterColor.b = 0.0f;
	masterColor.g = 0.0f;
	masterColor.r = 0.0f;
	masterColor.a = 1.0f;
	color.a = 1.0f;
	color.b = 0.0f;
	color.g = 0.0f;
	color.r = 0.0f;
	colorKey.a = 1.0f;
	colorKey.b = 0.0f;
	colorKey.g = 0.0f;
	colorKey.r = 0.0f;
	reset(0);
}

Pixmap::~Pixmap() {
	if (buffer && (flags & 0x100)) {
		free(buffer);
	}

	if (fontContext) {
		delete fontContext;
	}

	reset(0);
}

int Pixmap::create(PixelFormat *pixelFormat, int pixmapWidth, int pixmapHeight, int pixmapPitch, const float *fillColor, uint8 *data, char pixmapFlags, int frames, int extra) {
	flags = (flags & 0xFFFFFFC3) | (4 * (pixmapFlags & 0xF));
	PixelFormat *requestedFormat = pixelFormat;

	if (!requestedFormat) {
		requestedFormat = &api->pixelFormatArgb32;
	}

	if (!format) {
		format = api->pixelFormats.find(requestedFormat, this);
	}

	if (!width) {
		width = pixmapWidth;
	}

	if (!height) {
		height = pixmapHeight;
	}

	if (!pitch) {
		pitch = pixmapPitch;

		if (!pixmapPitch) {
			pitch = width * format->format.bytesPerPixel;
		}
	}

	subPixmapCount = frames;
	uint32 newFlags;

	if (data) {
		buffer = data;
		newFlags = flags & 0xFFFFFEFF;
	} else {
		if (buffer) {
			free(buffer);
		}

		buffer = (uint8 *)malloc(height * pitch * subPixmapCount);
		newFlags = flags | 0x100;
	}

	flags = newFlags;

	if (fillColor) {
		color.r = fillColor[0];
		color.g = fillColor[1];
		color.b = fillColor[2];
		color.a = fillColor[3];
		fillRect(&color.r, 0.0f, 0.0f, 1.0f, 1.0f);
	}

	flags |= 1;
	return 1;
}

void *Pixmap::getBuffer(int mode, int subPixmap) {
	int index = subPixmap;

	if (subPixmap < 0) {
		index = currentSubPixmap;
	}

	if (!buffer) {
		return nullptr;
	}

	return &buffer[index * height * pitch];
}

bool Pixmap::unlock(int mode, int subPixmap) {
	return true;
}

uint8 *Pixmap::getPixelAddress(int x, int y, int mode, int subPixmap) {
	uint8 *base = (uint8 *)getBuffer(mode, subPixmap);

	if (!format || !base) {
		warning("Pixmap::getPixelAddress(): pixmap has no pixel storage");
		return nullptr;
	}

	return base + x * format->format.bytesPerPixel + y * (int32)pitch;
}

bool Pixmap::loadImage(char *path, int subPixmap) {
	PixelFormat imageFormat;
	memset(&imageFormat, 0, sizeof(imageFormat));
	int index = subPixmap;

	if (subPixmap < 0) {
		index = currentSubPixmap;
	}

	int previous = currentSubPixmap;
	currentSubPixmap = index;
	int32 imageWidth = 0;
	int32 imageHeight = 0;

	if (ImageLoader::probe(api, path, &imageWidth, &imageHeight, &imageFormat)) {
		if (!(flags & 1)) {
			if (!width) {
				width = imageWidth;
			}

			if (!height) {
				height = imageHeight;
			}

			if (format) {
				imageFormat = format->format;
			}

			create(&imageFormat, width, height, 0, nullptr, nullptr, 0, 1, 0);
		}

		int32 oldPitch = pitch;
		void *pixels = getBuffer(0, -1);
		ImageLoader::loadConverted(api, path, width, height, &format->format, pixels, oldPitch);
		unlock(0, -1);
		int restored = previous;

		if (previous < 0) {
			restored = currentSubPixmap;
		}

		currentSubPixmap = restored;
		return true;
	}

	return false;
}

bool Pixmap::loadNumberedImage(char *path, int number, int subPixmap, int extra) {
	PixelFormat imageFormat;
	memset(&imageFormat, 0, sizeof(imageFormat));
	int index = subPixmap;

	if (subPixmap < 0) {
		index = currentSubPixmap;
	}

	int previous = currentSubPixmap;
	currentSubPixmap = index;
	char fileName[256];
	char extension[256];
	char stem[256];
	char pattern[256];
	Common::strcpy_s(fileName, api->paths.getFileName(path));
	Common::strcpy_s(extension, api->paths.getExtension(path));
	Common::strcpy_s(stem, api->paths.replaceExtension(fileName, nullptr));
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

	if (digits && ImageLoader::probe(api, stem, &imageWidth, &imageHeight, &imageFormat)) {
		if (!(flags & 1)) {
			if (!width) {
				width = imageWidth;
			}

			if (!height) {
				height = imageHeight;
			}

			if (format) {
				imageFormat = format->format;
			}

			create(&imageFormat, width, height, 0, nullptr, nullptr, 0, 1, 0);
		}

		int32 oldPitch = pitch;
		void *pixels = getBuffer(0, -1);
		ImageLoader::loadConverted(api, stem, width, height, &format->format, pixels, oldPitch);
		unlock(0, -1);
		int restored = previous;

		if (previous < 0) {
			restored = currentSubPixmap;
		}

		currentSubPixmap = restored;
		return true;
	}

	return false;
}

bool Pixmap::saveImage(char *path) {
	int bits = (format->format.flags & 2) != 0 ? 32 : 24;
	int32 oldPitch = pitch;
	uint8 *pixels = (uint8 *)getBuffer(1, -1);

	if (ImageLoader::saveTga(api, path, width, height, &format->format, pixels, oldPitch, bits)) {
		unlock(0, -1);
		return true;
	}

	unlock(0, -1);
	return false;
}

uint8 *Pixmap::getRectPointer(float x0, float y0, float x1, float y1, uint8 *data, uint32 *rectWidth, uint32 *rectHeight) {
	if (!data || !format) {
		return nullptr;
	}

	double pixelWidth = (double)width;
	double left = pixelWidth * x0;
	double pixelHeight = (double)height;
	float top = (float)(pixelHeight * y0);
	float bottom = (float)(pixelHeight * y1);
	uint8 *pointer = data + (int64)top * (int32)pitch + (int64)left * format->format.bytesPerPixel;

	if (rectWidth) {
		*rectWidth = (uint32)(int64)(pixelWidth * x1 - left);
	}

	if (rectHeight) {
		*rectHeight = (uint32)(int64)(bottom - top);
	}

	return pointer;
}

int Pixmap::blitNaturalSize(Pixmap *source, float x, float y, float w, float h) {
	double sourceHeight = (double)source->height;
	float sourceWidth = (float)source->width;

	if (sourceHeight == 0.0 || sourceWidth == 0.0f) {
		warning("Pixmap::blitNaturalSize(): empty source pixmap");
		return 0;
	}

	double destinationHeight = (double)height * h;
	float bottom = (float)((destinationHeight + sourceHeight * y) / sourceHeight);
	float right = (float)(((double)width * w + sourceWidth * x) / sourceWidth);
	return blitFitted(source, x, y, right, bottom, 0.0f, 0.0f, 1.0f, 1.0f);
}

int Pixmap::blitNaturalSizeRect(Pixmap *source, float x, float y, float w, float h, float sourceW, float sourceH) {
	double destinationHeight = (double)height;
	float destinationWidth = (float)width;

	if (destinationHeight == 0.0 || destinationWidth == 0.0f) {
		warning("Pixmap::blitNaturalSizeRect(): empty destination pixmap");
		return 0;
	}

	double scaledHeight = (double)source->height * h;
	float bottom = (float)((scaledHeight * sourceH + destinationHeight * y) / destinationHeight);
	float right = (float)(((double)source->width * w * sourceW + destinationWidth * x) / destinationWidth);
	return source->blitFitted(this, x, y, right, bottom, 0.0f, 0.0f, sourceW, sourceH);
}

void Pixmap::blitStretched(Pixmap *source, float x0, float y0, float x1, float y1, float u0, float v0) {
	float bottom = y1 * v0 + y0;
	float right = x1 * u0 + x0;
	source->blit(this, x0, y0, right, bottom, 0.0f, 0.0f, u0, v0);
}

int Pixmap::blitFitted(Pixmap *source, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
	float thisHeight = (float)height;
	float thisWidth = (float)width;
	float sourceHeight = (float)source->height;
	float sourceWidth = (float)source->width;
	float sv1 = (float)((double)thisHeight * v1);
	float su1 = (float)((double)thisWidth * u1);
	float sv0 = (float)((double)thisHeight * v0);
	float su0 = (float)((double)thisWidth * u0);
	float dy1 = (float)((double)sourceHeight * y1);
	float dx1 = (float)((double)sourceWidth * x1);
	float dy0 = (float)((double)sourceHeight * y0);
	float dx0 = (float)((double)sourceWidth * x0);
	blit(source, dx0, dy0, dx1, dy1, su0, sv0, su1, sv1);
	return 0;
}

void Pixmap::blit(Pixmap *destination, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
	float spanX = x1 - x0;
	float spanY = y1 - y0;

	if (spanX == 0.0f || spanY == 0.0f) {
		return;
	}

	float stepV = (float)(((double)v1 - v0) / spanY);
	float destinationWidth = (float)destination->width;
	float destinationHeight = (float)destination->height;

	if (!(x0 < (double)destinationWidth && x1 > 0.0 && y0 < (double)destinationHeight && y1 > 0.0)) {
		return;
	}

	if (x0 < 0.0f) {
		double skipped = -x0;
		x0 = 0.0f;
		u0 = (float)(((double)u1 - u0) / spanX * skipped + u0);
	}

	if (y0 < 0.0f) {
		double skipped = y0;
		y0 = 0.0f;
		v0 = (float)(-skipped * stepV + v0);
	}

	if (x1 > (double)destinationWidth) {
		double excess = (double)x1 - destinationWidth;
		x1 = destinationWidth;
		u1 = (float)(u1 - excess);
	}

	if (y1 > (double)destinationHeight) {
		double excess = (double)y1 - destinationHeight;
		y1 = destinationHeight;
		v1 = (float)(v1 - excess);
	}

	int sourceX0 = (int)ceilToInt64(u0);
	int sourceY0 = (int)ceilToInt64(v0);
	int destinationX0 = (int)ceilToInt64(x0);
	int destinationY0 = (int)ceilToInt64(y0);
	int destinationX1 = (int)ceilToInt64(x1);
	int destinationY1 = (int)ceilToInt64(y1);

	if (!destination->format || !format || format->index >= 8 || blitMode > 3) {
		warning("Pixmap::blit(): pixmap without a usable blit table");
		return;
	}

	const PixmapBlitFn *table = destination->format->blitTables[format->index].blitFunction;

	if (!table) {
		warning("Pixmap::blit(): blit table not selected");
		return;
	}

	table[blitMode](destination, destinationX0, destinationY0, destinationX1, destinationY1, this, sourceX0, sourceY0, (int)(int64)u1, (int)(int64)v1);
}

int Pixmap::fillRect(float *fillColor, float x0, float y0, float x1, float y1) {
	float values[4];

	if (fillColor) {
		values[0] = fillColor[0];
		values[1] = fillColor[1];
		values[2] = fillColor[2];
		values[3] = fillColor[3];
	} else {
		values[0] = color.r;
		values[1] = color.g;
		values[2] = color.b;
		values[3] = color.a;
	}

	if (!format) {
		warning("Pixmap::fillRect(): pixmap without a pixel format");
		return 0;
	}

	uint8 pixel[256];
	format->format.packColor(pixel, values);
	uint32 bytesPerPixel = format->format.bytesPerPixel;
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

			rect += pitch;
		}
	}

	return unlock(0, -1);
}

bool Pixmap::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char text[4096];
	PixelFormat targetFormat = api->pixelFormatArgb32;
	target = nullptr;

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
			tokenizer->readUnsigned(&width, 0);
		} else if (!scumm_stricmp(token, "height")) {
			tokenizer->readUnsigned(&height, 0);
		} else if (!scumm_stricmp(token, "load")) {
			tokenizer->getToken(0, text);
			loadImage(text, -1);
		} else if (!scumm_stricmp(token, "empty") || !scumm_stricmp(token, "initialize")) {
			if (!(flags & 1)) {
				if (!width) {
					width = 128;
				}

				if (!height) {
					height = 128;
				}

				create(&targetFormat, width, height, 0, &color.r, nullptr, 0, 1, 0);
			}
		} else if (!scumm_stricmp(token, "save")) {
			tokenizer->getToken(0, text);
			saveImage(text);
		} else if (!scumm_stricmp(token, "color")) {
			if (tokenizer->readFloat(&color.r, 0) && tokenizer->readFloat(&color.g, 0) && tokenizer->readFloat(&color.b, 0) && tokenizer->readFloat(&color.a, 0)) {
				float value = color.a >= 0.0f ? color.a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.a = value;
				value = color.r >= 0.0f ? color.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.r = value;
				value = color.g >= 0.0f ? color.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.g = value;
				value = color.b >= 0.0f ? color.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.b = value;
			}
		} else if (!scumm_stricmp(token, "master_color")) {
			if (tokenizer->readFloat(&masterColor.r, 0) && tokenizer->readFloat(&masterColor.g, 0) && tokenizer->readFloat(&masterColor.b, 0) && tokenizer->readFloat(&masterColor.a, 0)) {
				float value = masterColor.a >= 0.0f ? masterColor.a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.a = value;
				value = masterColor.r >= 0.0f ? masterColor.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.r = value;
				value = masterColor.g >= 0.0f ? masterColor.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.g = value;
				value = masterColor.b >= 0.0f ? masterColor.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.b = value;
			}
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues((char ***)&userData, 0);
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
			target = scene->findPixmap(scene->prefixName(text));

			if (target && target->format) {
				targetFormat = target->format->format;
			}
		} else if (!scumm_stricmp(token, "fwidth")) {
			float factor;
			tokenizer->readFloat(&factor, 0);
			widthFactor = factor;

			if (target) {
				float scaled = (float)((double)target->width * factor);
				width = roundDownToMultiple(scaled, 4);
				displayRelative = target->displayRelative;
			}
		} else if (!scumm_stricmp(token, "fheight")) {
			float factor;
			tokenizer->readFloat(&factor, 0);
			heightFactor = factor;

			if (target) {
				float scaled = (float)((double)target->height * factor);
				height = roundDownToMultiple(scaled, 4);
				displayRelative = target->displayRelative;
			}
		} else if (!scumm_stricmp(token, "Off")) {
			flags |= 0x40;
		} else if (!scumm_stricmp(token, "On")) {
			flags &= ~0x40u;
		} else if (!scumm_stricmp(token, "SubPixmaps")) {
			tokenizer->readUnsigned(&subPixmapCount, 0);
		} else if (!scumm_stricmp(token, "FontContext")) {
			Font *font = nullptr;

			if (fontContext) {
				font = fontContext->font;
			}

			setFontContext(font);
			fontContext->readProperties(scene, tokenizer);
		} else {
			readBlitMode(scene, tokenizer, token);
		}
	}

	return true;
}

bool Pixmap::resizeToDisplay(int displayWidth, int displayHeight, int displayPitch) {
	if (!target || (widthFactor == 0.0f && heightFactor == 0.0f)) {
		return true;
	}

	target->resizeToDisplay(displayWidth, displayHeight, displayPitch);

	uint32 newWidth = width;
	uint32 newHeight = height;

	if (widthFactor != 0.0f) {
		newWidth = roundDownToMultiple((float)((double)target->width * widthFactor), 4);
	}

	if (heightFactor != 0.0f) {
		newHeight = roundDownToMultiple((float)((double)target->height * heightFactor), 4);
	}

	if (newWidth == width && newHeight == height) {
		return true;
	}

	if (!buffer || !(flags & 0x100) || !format || newWidth == 0 || newHeight == 0) {
		warning("Pixmap::resizeToDisplay(): pixmap %s cannot be resized to %u x %u", name, newWidth, newHeight);

		return false;
	}

	free(buffer);
	width = newWidth;
	height = newHeight;
	pitch = width * format->format.bytesPerPixel;
	buffer = (uint8 *)malloc(height * pitch * subPixmapCount);
	fillRect(&color.r, 0.0f, 0.0f, 1.0f, 1.0f);
	return true;
}

bool Pixmap::run(Scene *scene) {
	if (flags & 0x40) {
		return false;
	}

	if (scene && !(flags & 0x80) && pipeline[0]) {
		char token[1024];
		char text[1024];
		Tokenizer tokenizer;
		tokenizer.macros = &api->tokenizerMacros;
		tokenizer.paths = &api->paths;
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
					api->debugLog.error("Can't find %s pixmap", scene->prefixName(text));
				} else {
					other->blitNaturalSize(this, x, y, 1.0f, 1.0f);
				}
			} else if (!scumm_stricmp(token, "fitfrom")) {
				tokenizer.getToken(0, text);
				Pixmap *other = scene->findPixmap(scene->prefixName(text));

				if (other) {
					other->blitFitted(this, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
				} else {
					api->debugLog.error("Can't find %s pixmap", scene->prefixName(text));
				}
			} else if (!scumm_stricmp(token, "exit_if_ri_isnot")) {
				int which = readKeywordIndex(&tokenizer, text, (char *)"main_render", (char *)"shadow_render", (char *)"extra_render", (char *)nullptr);

				if (which >= 0 && scene->getRenderInterface(which) != scene->selectedRenderInterface) {
					tokenizer.close();
					return false;
				}
			} else if (!scumm_stricmp(token, "exit_if_ri_is")) {
				int which = readKeywordIndex(&tokenizer, text, (char *)"main_render", (char *)"shadow_render", (char *)"extra_render", (char *)nullptr);

				if (which >= 0 && scene->getRenderInterface(which) == scene->selectedRenderInterface) {
					tokenizer.close();
					return false;
				}
			} else if (!scumm_stricmp(token, "clear")) {
				fillRect(nullptr, 0.0f, 0.0f, 1.0f, 1.0f);
			} else if (!scumm_stricmp(token, "fitto")) {
				tokenizer.getToken(0, text);
				Pixmap *other = scene->findPixmap(scene->prefixName(text));

				if (!other) {
					api->debugLog.error("Can't find %s pixmap", scene->prefixName(text));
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

				if (api->systemFont) {
					printfAt(this, api->systemFont, x, y, "%s", text);
				}
			} else if (!scumm_stricmp(token, "printfxy")) {
				tokenizer.getToken(0, text);
				Font *font = Font::find(api, text);
				float x;
				float y;
				tokenizer.readFloat(&x, 0);
				tokenizer.readFloat(&y, 0);
				tokenizer.getToken(0, text);

				if (font) {
					printfAt(this, font, x, y, "%s", text);
				}
			} else if (!scumm_stricmp(token, "Off")) {
				flags |= 0x40;
			} else if (!scumm_stricmp(token, "On")) {
				flags &= ~0x40u;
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

	if (!(flags & 0x80)) {
		return true;
	}

	if (scene && layer.renderInterface && layer.renderInterface != scene->selectedRenderInterface) {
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

		layer.pixmap->blitNaturalSize(this, layer.rectA.x, layer.rectA.y, 1.0f, 1.0f);
		return true;

	case 3:
		if (!layer.pixmap) {
			return true;
		}

		blitNaturalSize(layer.pixmap, layer.rectA.x, layer.rectA.y, 1.0f, 1.0f);
		return true;

	case 5:
		if (!layer.pixmap) {
			warning("Pixmap::run(): layer without a pixmap");
			return true;
		}

		blitFitted(layer.pixmap, layer.rectA.x, layer.rectA.y, layer.rectA.z, layer.rectA.w, 0.0f, 0.0f, 1.0f, 1.0f);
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
	if (!fontContext) {
		fontContext = new FontContext();
	}

	FontContext *context = fontContext;

	if (font != context->font) {
		if (!font) {
			warning("Pixmap::setFontContext(): missing font");
		} else {
			context->font = font;
			context->scaleX = font->defaultContext.scaleX;
			context->scaleY = font->defaultContext.scaleY;
			context->x = font->defaultContext.x;
			context->y = font->defaultContext.y;
			context->lineStartX = font->defaultContext.lineStartX;
			context->lineStartY = font->defaultContext.lineStartY;
			context->flags = font->defaultContext.flags;
			context->masterColor.r = font->defaultContext.masterColor.r;
			context->masterColor.g = font->defaultContext.masterColor.g;
			context->masterColor.b = font->defaultContext.masterColor.b;
			context->masterColor.a = font->defaultContext.masterColor.a;
			context->color.r = font->defaultContext.color.r;
			context->color.g = font->defaultContext.color.g;
			context->color.b = font->defaultContext.color.b;
			context->color.a = font->defaultContext.color.a;
			context->target = this;
			context->interCharMult = font->defaultContext.interCharMult;
			context->interLineMult = font->defaultContext.interLineMult;
			context->interSpaceMult = font->defaultContext.interSpaceMult;
		}
	}

	if (font) {
		fontContext->font = font;
	}

	return true;
}

bool Pixmap::setTextState(Font *font, int xBits, int yBits, float scaleX, float scaleY, const float *limits, int wrap, int align) {
	bool result = setFontContext(font);
	FontContext *context = fontContext;
	memcpy(&context->x, &xBits, sizeof(float));
	memcpy(&context->lineStartX, &xBits, sizeof(float));
	memcpy(&context->y, &yBits, sizeof(float));
	memcpy(&context->lineStartY, &yBits, sizeof(float));

	if (scaleX >= 0.0f) {
		context->scaleX = scaleX;
	}

	if (scaleY >= 0.0f) {
		context->scaleY = scaleY;
	}

	if (limits) {
		context->limits.x = limits[0];
		context->limits.y = limits[1];
		context->limits.z = limits[2];
		context->limits.w = limits[3];
	}

	context->target = this;

	if (wrap >= 0) {
		context->flags = (context->flags & 0xFFFFFFFD) | (2 * (wrap & 1));
	}

	if (align >= 0) {
		context->flags = (context->flags & 0xFFFFFF0F) | (16 * (align & 0xF));
	}

	context->spacesPerTab = 4;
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
		return font->drawText(pixmap->fontContext, buffer, 1);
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
	Font *font = pixmap->fontContext->font;

	if (font) {
		return font->drawText(pixmap->fontContext, buffer, 1);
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
	Font *font = pixmap->fontContext->font;

	if (font) {
		return font->drawText(pixmap->fontContext, buffer, 1);
	}

	return result;
}

bool Font::buildGlyphs(Pixmap *atlas) {
	uint8 *pixels = (uint8 *)atlas->getBuffer(1, 0);
	uint32 atlasPitch = atlas->pitch;
	uint32 markerPixel = READ_LE_UINT32(pixels);
	uint32 keyPixel = READ_LE_UINT32(pixels + atlasPitch + 4);
	float keyColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	uint8 keyBytes[4];
	WRITE_LE_UINT32(keyBytes, keyPixel);
	atlas->unlock(0, -1);
	atlas->format->format.unpackColor(keyColor, keyBytes);

	uint32 count = 0;
	const uint8 *scan = pixels + atlasPitch + 4;
	pixmap->width = 0;

	while (count < atlas->width) {
		if (READ_LE_UINT32(scan) == markerPixel) {
			break;
		}

		pixmap->width++;
		count++;
		scan += 4;
	}

	count = 0;
	scan = pixels + atlasPitch + 4;
	pixmap->height = 0;

	while (count < atlas->height) {
		if (READ_LE_UINT32(scan) == markerPixel) {
			break;
		}

		pixmap->height++;
		count++;
		scan += atlasPitch;
	}

	pixmap->width += 2;
	pixmap->height += 2;
	pixmap->create(&api->pixelFormatArgb32, pixmap->width, pixmap->height, 0, nullptr, nullptr, 0, 95, 0);
	pixmap->colorKey.a = (float)((double)(keyPixel >> 24) * 255.0);
	pixmap->colorKey.r = (float)((double)((keyPixel >> 16) & 0xFF) * 255.0);
	pixmap->colorKey.g = (float)((double)((keyPixel >> 8) & 0xFF) * 255.0);
	pixmap->colorKey.b = (float)((double)(keyPixel & 0xFF) * 255.0);

	int32 atlasX = pixmap->width;
	int32 atlasY = 0;
	float maxWidth = -1.0f;
	float maxHeight = -1.0f;

	for (int32 index = 0; index < 94; index++) {
		int32 cellWidth = pixmap->width;
		int32 cellHeight = pixmap->height;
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

		if (pixmap->height) {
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
			} while (topTrim < (int32)pixmap->height);
		}

		int32 lastRow = (int32)pixmap->height - 1;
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
		double glyphHeight = bottomEdge - topEdge;
		glyphs[index].offsetY = topEdge;
		glyphs[index].width = glyphWidth;
		glyphs[index].height = (float)glyphHeight;

		if (maxWidth < (double)glyphs[index].width) {
			maxWidth = glyphs[index].width;
		}

		if (maxHeight < glyphHeight) {
			maxHeight = (float)glyphHeight;
		}

		int32 subPixmap = index;

		if (index < 0) {
			subPixmap = pixmap->currentSubPixmap;
		}

		pixmap->currentSubPixmap = subPixmap;

		if (glyphWidth <= 0.0f) {
			pixmap->fillRect(keyColor, 0.0f, 0.0f, 1.0f, 1.0f);
		} else {
			uint32 destinationPitch = pixmap->pitch;
			uint8 *destination = (uint8 *)pixmap->getBuffer(0, -1);
			uint32 sourcePitch = atlas->pitch;
			uint8 *source = atlas->getPixelAddress((int)(int64)((double)atlasX + leftEdge), (int)(int64)((double)atlasY + topEdge), 0, -1);
			float rowCount = (float)glyphHeight;
			int64 rows = (int64)rowCount;

			while (rows > 0) {
				memcpy(destination, source, 4 * (int64)glyphWidth);
				destination += destinationPitch;
				rows--;
				source += sourcePitch;
			}

			atlas->unlock(0, -1);
			pixmap->unlock(0, -1);
		}

		atlasX += pixmap->width;

		if (atlasX >= (int32)atlas->width) {
			atlasX = 0;
			atlasY += pixmap->height;
		}
	}

	maxGlyphWidth = maxWidth;
	maxGlyphHeight = maxHeight;
	return true;
}

bool Font::load(char *path) {
	if (pixmap) {
		delete pixmap;
		pixmap = nullptr;
	}

	pixmap = new Pixmap(api, 0, &api->pixelFormatArgb32, 0, 0);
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

	Pixmap atlas(api, 0, &api->pixelFormatArgb32, 0, 0);
	bool result = atlas.loadImage(path, -1);

	if (result) {
		buildGlyphs(&atlas);
		return true;
	}

	return result;
}

Font::Font(E3dApi *owner, const char *fontName) {
	memset(name, 0, sizeof(name));
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = owner;
	Common::strlcpy(name, fontName, sizeof(name));
	pixmap = nullptr;
	userData = nullptr;
	memset(glyphs, 0, sizeof(glyphs));
	maxGlyphWidth = 0.0f;
	maxGlyphHeight = 0.0f;
	textWidth = 0.0f;
	textHeight = 0.0f;
}

int32 Font::getUiScale(const FontContext *context) const {
	if (context->target && context->target->displayRelative) {
		return api->uiScale;
	}

	return 1;
}

int Font::drawChar(FontContext *context, int character, char draw) {
	if (!context->target || !context->target->width || !context->target->height) {
		warning("Font::drawChar(): font context without a target pixmap");
		return 0;
	}

	float scaleX = context->scaleX * (float)getUiScale(context);
	float scaleY = context->scaleY * (float)getUiScale(context);

	if (character > 32) {
		if (character - 33 >= 94) {
			warning("Font::drawChar(): character %d has no glyph", character);
			return 0;
		}

		FontGlyph *glyph = &glyphs[character - 33];
		int subPixmap = character - 33;

		if (character - 33 < 0) {
			subPixmap = pixmap->currentSubPixmap;
		}

		pixmap->currentSubPixmap = subPixmap;

		if (draw) {
			Pixmap *target = context->target;
			float y = (float)((double)target->height * context->y + scaleY * glyph->offsetY);
			float x = (float)((double)target->width * context->x);
			target->blitStretched(pixmap, x, y, scaleX, scaleY, glyph->width, glyph->height);
		}

		int result = context->target->width;
		context->x = (float)(((double)pixmap->width * context->interCharMult + glyph->width) * scaleX / (double)result + context->x);
		return result;
	}

	switch (character) {
	case 8: {
		double step = maxGlyphHeight * context->interLineMult * scaleY / (double)(int)context->target->height;
		context->x = context->lineStartX;
		context->y = (float)(context->y - step);
		break;
	}

	case 9:
		context->x = (float)(maxGlyphWidth * context->interSpaceMult * (double)(int)context->spacesPerTab * scaleX / (double)(int)context->target->width + context->x);
		break;

	case 10: {
		double step = maxGlyphHeight * context->interLineMult * scaleY / (double)(int)context->target->height;
		context->x = context->lineStartX;
		context->y = (float)(step + context->y);
		break;
	}

	case 32:
		context->x = (float)(maxGlyphWidth * context->interSpaceMult * scaleX / (double)(int)context->target->width + context->x);
		break;

	default:
		break;
	}

	return 0;
}

int Font::drawText(FontContext *context, char *text, char draw) {
	pixmap->masterColor.r = context->color.r;
	pixmap->masterColor.g = context->color.g;
	pixmap->masterColor.b = context->color.b;
	pixmap->masterColor.a = context->color.a;
	textWidth = 0.0f;
	textHeight = 0.0f;

	if (context->flags & 2) {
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

		textWidth = -1.0f;

		while (word) {
			float startX = context->x;

			for (char *letter = word; *letter; letter++) {
				drawChar(context, (signed char)*letter, 0);
			}

			drawChar(context, 32, 0);

			if (context->x <= 1.0f) {
				context->x = startX;
			} else {
				context->x = startX;
				drawChar(context, 10, draw);
			}

			for (char *letter = word; *letter; letter++) {
				drawChar(context, (signed char)*letter, draw);
			}

			drawChar(context, 32, draw);

			if (textWidth < (double)context->x) {
				textWidth = context->x;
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

		textHeight = (float)(maxGlyphHeight * context->scaleY * (double)getUiScale(context) / (double)(int)context->target->height + context->y);
		return 0;
	}

	for (char *letter = text; *letter; letter++) {
		drawChar(context, (signed char)*letter, draw);
	}

	textWidth = context->x;
	textHeight = (float)(maxGlyphHeight * context->scaleY * (double)getUiScale(context) / (double)(int)context->target->height + context->y);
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

	if (pixmap) {
		colorR = pixmap->color.r;
		colorG = pixmap->color.g;
		colorB = pixmap->color.b;
		colorA = pixmap->color.a;
		masterR = pixmap->masterColor.r;
		masterG = pixmap->masterColor.g;
		masterB = pixmap->masterColor.b;
		masterA = pixmap->masterColor.a;
		Common::strcpy_s(pipelineText, pixmap->pipeline);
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
			defaultContext.readProperties(scene, tokenizer);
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
			tokenizer->readTypedValues((char ***)&userData, 0);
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
		} else if (pixmap) {
			pixmap->readBlitMode(scene, tokenizer, token);
		}
	}

	if (update) {
		pixmap->color.r = colorR;
		pixmap->color.g = colorG;
		pixmap->color.b = colorB;
		pixmap->color.a = colorA;
		pixmap->masterColor.r = masterR;
		pixmap->masterColor.g = masterG;
		pixmap->masterColor.b = masterB;
		pixmap->masterColor.a = masterA;
		Common::strcpy_s(pixmap->pipeline, pipelineText);
	}

	return true;
}

FontContext::FontContext() {
	color.b = 0.0f;
	color.g = 0.0f;
	color.r = 0.0f;
	color.a = 1.0f;
	masterColor.b = 0.0f;
	masterColor.g = 0.0f;
	masterColor.r = 0.0f;
	masterColor.a = 1.0f;
	font = nullptr;
	target = nullptr;
	spacesPerTab = 4;
	interCharMult = 0.033333335f;
	interLineMult = 1.2f;
	interSpaceMult = 0.25f;
	scaleY = 1.0f;
	scaleX = 1.0f;
	y = 0.0f;
	x = 0.0f;
	lineStartY = 0.0f;
	lineStartX = 0.0f;
	userData = nullptr;
	limits.x = 0.0f;
	limits.y = 0.0f;
	limits.z = 0.0f;
	limits.w = 0.0f;
	flags = 4;
	color.b = 1.0f;
	color.g = 1.0f;
	color.r = 1.0f;
	color.a = 1.0f;
	masterColor.b = 1.0f;
	masterColor.g = 1.0f;
	masterColor.r = 1.0f;
	masterColor.a = 1.0f;
}

bool FontContext::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char text[4096];

	if (scene->flags & 0x10) {
		flags = (flags & 0xFFFFFF08) | 4;
	}

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{")) {
			continue;
		}

		if (!scumm_stricmp(token, "wrap")) {
			flags |= 2;
		} else if (!scumm_stricmp(token, "variable_spacing")) {
			flags |= 4;
		} else if (!scumm_stricmp(token, "InterCharMult")) {
			tokenizer->readFloat(&interCharMult, 0);
		} else if (!scumm_stricmp(token, "InterSpaceMult")) {
			tokenizer->readFloat(&interSpaceMult, 0);
		} else if (!scumm_stricmp(token, "InterLineMult")) {
			tokenizer->readFloat(&interLineMult, 0);
		} else if (!scumm_stricmp(token, "align")) {
			int index = readKeywordIndex(tokenizer, text, (char *)"none", (char *)"center", (char *)"left", (char *)"right", (char *)nullptr);

			if (index >= 0) {
				flags = (flags & 0xFFFFFF0F) | (16 * (index & 0xF));
			}
		} else if (!scumm_stricmp(token, "scaling")) {
			tokenizer->readFloat(&scaleX, 0);
			tokenizer->readFloat(&scaleY, 0);
		} else if (!scumm_stricmp(token, "position")) {
			tokenizer->readFloat(&x, 0);
			tokenizer->readFloat(&y, 0);
			lineStartX = x;
			lineStartY = y;
		} else if (!scumm_stricmp(token, "limits")) {
			tokenizer->readFloat(&limits.x, 0);
			tokenizer->readFloat(&limits.y, 0);
			tokenizer->readFloat(&limits.z, 0);
			tokenizer->readFloat(&limits.w, 0);
			flags |= 1;
		} else if (!scumm_stricmp(token, "SpacesPerTab")) {
			tokenizer->readUnsigned(&spacesPerTab, 0);
		} else if (!scumm_stricmp(token, "font")) {
			tokenizer->getToken(0, text);
			Font *found = Font::find(scene->api, text);

			if (found) {
				font = found;
			}
		} else if (!scumm_stricmp(token, "color")) {
			if (tokenizer->readFloat(&masterColor.r, 0) && tokenizer->readFloat(&masterColor.g, 0) && tokenizer->readFloat(&masterColor.b, 0) && tokenizer->readFloat(&masterColor.a, 0)) {
				float value = masterColor.a >= 0.0f ? masterColor.a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.a = value;
				value = masterColor.r >= 0.0f ? masterColor.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.r = value;
				value = masterColor.g >= 0.0f ? masterColor.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.g = value;
				value = masterColor.b >= 0.0f ? masterColor.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				masterColor.b = value;
			}
		} else if (!scumm_stricmp(token, "master_color")) {
			if (tokenizer->readFloat(&color.r, 0) && tokenizer->readFloat(&color.g, 0) && tokenizer->readFloat(&color.b, 0) && tokenizer->readFloat(&color.a, 0)) {
				float value = color.a >= 0.0f ? color.a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.a = value;
				value = color.r >= 0.0f ? color.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.r = value;
				value = color.g >= 0.0f ? color.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.g = value;
				value = color.b >= 0.0f ? color.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				color.b = value;
			}
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues((char ***)&userData, 0);
		}
	}

	return true;
}

bool Pixmap::readBlitMode(Scene *scene, Tokenizer *tokenizer, char *word) {
	blitMode = 0;

	if (!scumm_stricmp(word, "copy")) {
		blitMode = 0;
		return true;
	}

	if (scumm_stricmp(word, "colorkey")) {
		if (!scumm_stricmp(word, "copy_mc")) {
			blitMode = 2;
			return true;
		}

		if (!scumm_stricmp(word, "colorkey_mc")) {
			blitMode = 3;

			if (tokenizer->readFloat(&colorKey.r, 0) && tokenizer->readFloat(&colorKey.g, 0) && tokenizer->readFloat(&colorKey.b, 0) && tokenizer->readFloat(&colorKey.a, 0)) {
				float value = colorKey.a >= 0.0f ? colorKey.a : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKey.a = value;
				value = colorKey.r >= 0.0f ? colorKey.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKey.r = value;
				value = colorKey.g >= 0.0f ? colorKey.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKey.g = value;
				value = colorKey.b >= 0.0f ? colorKey.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKey.b = value;
			}
		}

		return true;
	}

	blitMode = 1;

	if (!tokenizer->readFloat(&colorKey.r, 0)) {
		return true;
	}

	if (!tokenizer->readFloat(&colorKey.g, 0)) {
		return true;
	}

	if (!tokenizer->readFloat(&colorKey.b, 0)) {
		return true;
	}

	if (!tokenizer->readFloat(&colorKey.a, 0)) {
		return true;
	}

	float value = colorKey.a >= 0.0f ? colorKey.a : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	colorKey.a = value;
	value = colorKey.r >= 0.0f ? colorKey.r : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	colorKey.r = value;
	value = colorKey.g >= 0.0f ? colorKey.g : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	colorKey.g = value;
	value = colorKey.b >= 0.0f ? colorKey.b : 0.0f;

	if (value > 1.0f) {
		value = 1.0f;
	}

	colorKey.b = value;
	return true;
}

Material::Material() {
	memset(name, 0, sizeof(name));
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = nullptr;
	ambient.b = 0.0f;
	ambient.g = 0.0f;
	ambient.r = 0.0f;
	diffuse.b = 0.0f;
	diffuse.g = 0.0f;
	diffuse.r = 0.0f;
	specular.b = 0.0f;
	specular.g = 0.0f;
	specular.r = 0.0f;
	field6C.b = 0.0f;
	field6C.g = 0.0f;
	field6C.r = 0.0f;
	subMaterialCount = 0;
	subMaterialTail = nullptr;
	subMaterialHead = nullptr;
	fieldAC = 0;
	subMaterialTable = nullptr;
	flagsB = 0;
	field98 = nullptr;
	flagsA = 0;
	texture = nullptr;
	lightMap = nullptr;
	bumpMap = nullptr;
	flagsD = 0;
	flagsC = 0;
	field80 = 0;
	opacity = 1.0f;
	diffuse.r = 1.0f;
	diffuse.g = 1.0f;
	diffuse.b = 1.0f;
	ambient.r = 0.1f;
	ambient.g = 0.1f;
	ambient.b = 0.1f;
	specular.r = 0.0f;
	specular.g = 0.0f;
	specular.b = 0.0f;
	field6C.r = 0.0f;
	field6C.g = 0.0f;
	field6C.b = 0.0f;
	flagsB |= 0x3000;
	particleParamA = 100.0f;
	particleParamB = 100.0f;
	userData = nullptr;
	fillModeIndex = 0;
	unk003C = 0;
	drawFunctionAlt = nullptr;
	drawFunction = nullptr;
	specularPower = 0.0f;
	specularLevel = 0.0f;
	distanceNear = 0.0f;
	distanceFar = 0.0f;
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
	memset(name, 0, sizeof(name));
	tag = 0;
	nextLink = nullptr;
	prevLink = nullptr;
	api = nullptr;
	colorKeyLow.b = 0.0f;
	colorKeyLow.g = 0.0f;
	colorKeyLow.r = 0.0f;
	colorKeyHigh.b = 0.0f;
	colorKeyHigh.g = 0.0f;
	colorKeyHigh.r = 0.0f;
	memset(&pixelFormat, 0, sizeof(pixelFormat));
	width = 0;
	height = 0;
	pitch = 0;
	color.r = 1.0f;
	flags = 0;
	color.b = 1.0f;
	color.g = 1.0f;
	color.a = 1.0f;
	vScale = 1.0f;
	uScale = 1.0f;
	userEffectIndex = 0;
	userData = nullptr;
	userEffectState = 1;
	memset(userEffectArgs, 0, sizeof(userEffectArgs));
	path = nullptr;
	offsetU = 0.0f;
	offsetIncU = 0.0f;
	offsetV = 0.0f;
	offsetIncV = 0.0f;
	rotationAngle = 0.0f;
	pivotU = 0.0f;
	pivotV = 0.0f;
	rotationInc = 0.0f;
	pixmap = nullptr;
	subTextures = nullptr;
	sharedTexture = nullptr;
	alphaCompare = -1.0f;
	surface = nullptr;
	minFilter = 0;
	magFilter = 0;
	field128 = 0;
	field12C = 0;
	addressMode = 0;
	stageOps[0] = 4;
	stageOps[1] = 2;
	stageOps[2] = 0;
	stageOps[3] = 4;
	stageOps[4] = 2;
	stageOps[5] = 1;
}

int Texture::readProperties(Scene *scene, Tokenizer *tokenizer) {
	char token[1024];
	char argument[1024];
	int opened = 0;

	if (scene->flags & 0x10) {
		flags &= 0x2000;
		color.g = 1.0f;
		color.b = 1.0f;
		offsetU = 0.0f;
		offsetIncU = 0.0f;
		offsetV = 0.0f;
		offsetIncV = 0.0f;
		rotationAngle = 0.0f;
		rotationInc = 0.0f;
		pivotU = 0.0f;
		pivotV = 0.0f;
		color.a = 1.0f;
		alphaCompare = -1.0f;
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
			tokenizer->readFloat(&color.r, 0);
		} else if (!scumm_stricmp(token, "Scaling")) {
			tokenizer->readFloat(&color.g, 0);
			tokenizer->readFloat(&color.b, 0);
		} else if (!scumm_stricmp(token, "Offset")) {
			tokenizer->readFloat(&offsetU, 0);
			tokenizer->readFloat(&offsetV, 0);
			flags |= 0x40000;
			scene->flags |= 0x2000;
		} else if (!scumm_stricmp(token, "OffsetInc")) {
			tokenizer->readFloat(&offsetIncU, 0);
			tokenizer->readFloat(&offsetIncV, 0);
			flags |= 0x40000;
			scene->flags |= 0x2000;
		} else if (!scumm_stricmp(token, "Rotation")) {
			tokenizer->readFloat(&pivotU, 0);
			tokenizer->readFloat(&pivotV, 0);
			tokenizer->readFloat(&rotationAngle, 0);
			flags |= 0x80000;
			scene->flags |= 0x2000;
		} else if (!scumm_stricmp(token, "RotationInc")) {
			tokenizer->readFloat(&rotationInc, 0);
			flags |= 0x80000;
			scene->flags |= 0x2000;
		} else if (!scumm_stricmp(token, "Size")) {
			tokenizer->readInt(&width, 0);
			tokenizer->readInt(&height, 0);
		} else if (!scumm_stricmp(token, "Persp") || !scumm_stricmp(token, "Perspective")) {
			flags |= 0x400;
		} else if (!scumm_stricmp(token, "bilinear")) {
			flags |= 0x100;
		} else if (!scumm_stricmp(token, "linear")) {
			flags &= ~0x100u;
		} else if (!scumm_stricmp(token, "bumpmod") || !scumm_stricmp(token, "colorkey")) {
			flags |= 0x200;

			if (tokenizer->readFloat(&colorKeyLow.r, 0) && tokenizer->readFloat(&colorKeyLow.g, 0) && tokenizer->readFloat(&colorKeyLow.b, 0)) {
				float value = colorKeyLow.r >= 0.0f ? colorKeyLow.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyLow.r = value;
				value = colorKeyLow.g >= 0.0f ? colorKeyLow.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyLow.g = value;
				value = colorKeyLow.b >= 0.0f ? colorKeyLow.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyLow.b = value;
			}

			colorKeyHigh.r = colorKeyLow.r;
			colorKeyHigh.g = colorKeyLow.g;
			colorKeyHigh.b = colorKeyLow.b;
		} else if (!scumm_stricmp(token, "alphacmp")) {
			tokenizer->readFloat(&alphaCompare, 0);
		} else if (!scumm_stricmp(token, "colorkey256")) {
			flags |= 0x200;

			if (tokenizer->readFloat(&colorKeyLow.r, 0) && tokenizer->readFloat(&colorKeyLow.g, 0) && tokenizer->readFloat(&colorKeyLow.b, 0)) {
				float value = colorKeyLow.r >= 0.0f ? colorKeyLow.r : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				colorKeyLow.r = value;
				value = colorKeyLow.g >= 0.0f ? colorKeyLow.g : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				colorKeyLow.g = value;
				value = colorKeyLow.b >= 0.0f ? colorKeyLow.b : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				colorKeyLow.b = value;
				colorKeyLow.r = (float)((double)0.0039215689f * colorKeyLow.r);
				colorKeyLow.g = (float)((double)0.0039215689f * colorKeyLow.g);
				colorKeyLow.b = (float)((double)0.0039215689f * colorKeyLow.b);
			}

			colorKeyHigh.r = colorKeyLow.r;
			colorKeyHigh.g = colorKeyLow.g;
			colorKeyHigh.b = colorKeyLow.b;
		} else if (!scumm_stricmp(token, "colorkey_range")) {
			flags |= 0x200;

			if (tokenizer->readFloat(&colorKeyLow.r, 0) && tokenizer->readFloat(&colorKeyLow.g, 0) && tokenizer->readFloat(&colorKeyLow.b, 0)) {
				float value = colorKeyLow.r >= 0.0f ? colorKeyLow.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyLow.r = value;
				value = colorKeyLow.g >= 0.0f ? colorKeyLow.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyLow.g = value;
				value = colorKeyLow.b >= 0.0f ? colorKeyLow.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyLow.b = value;
			}

			if (tokenizer->readFloat(&colorKeyHigh.r, 0) && tokenizer->readFloat(&colorKeyHigh.g, 0) && tokenizer->readFloat(&colorKeyHigh.b, 0)) {
				float value = colorKeyHigh.r >= 0.0f ? colorKeyHigh.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyHigh.r = value;
				value = colorKeyHigh.g >= 0.0f ? colorKeyHigh.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyHigh.g = value;
				value = colorKeyHigh.b >= 0.0f ? colorKeyHigh.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				colorKeyHigh.b = value;
			}
		} else if (!scumm_stricmp(token, "envmap")) {
			flags |= 0x20000;
		} else if (!scumm_stricmp(token, "palettized")) {
			flags |= 0x1000;
		} else if (!scumm_stricmp(token, "alpha")) {
			flags |= 0x8000;
		} else if (!scumm_stricmp(token, "alphakey")) {
			flags |= 0x10000;
		} else if (!scumm_stricmp(token, "hires") || !scumm_stricmp(token, "highres")) {
			flags |= 0x800;
		} else if (!scumm_stricmp(token, "modulate")) {
			flags = (flags & 0xFFFFFF00) | 1;
		} else if (!scumm_stricmp(token, "additive")) {
			flags = (flags & 0xFFFFFF00) | 8;
		} else if (!scumm_stricmp(token, "max")) {
			flags = (flags & 0xFFFFFF00) | 4;
		} else if (!scumm_stricmp(token, "average")) {
			flags = (flags & 0xFFFFFF00) | 2;
		} else if (!scumm_stricmp(token, "enlight")) {
			flags = (flags & 0xFFFFFF00) | 0x10;
		} else if (!scumm_stricmp(token, "blending")) {
			flags = (flags & 0xFFFFFF00) | 0x20;
			tokenizer->readFloat(&color.a, 0);
		} else if (!scumm_stricmp(token, "alphablending")) {
			flags = (flags & 0xFFFFFF00) | 0x40;
			color.a = 1.0f;
		} else if (!scumm_stricmp(token, "SubTextures")) {
			if (!subTextures) {
				subTextures = new SubTextures();
			}

			tokenizer->getToken(0, argument);
			Common::strlcpy(subTextures->name, argument, sizeof(subTextures->name));
			tokenizer->readInt(&subTextures->frameCount, 0);
			tokenizer->readInt(&subTextures->subWidth, 0);
			tokenizer->readInt(&subTextures->subHeight, 0);
			tokenizer->readInt(&subTextures->columns, 0);
			tokenizer->readInt(&subTextures->rows, 0);
		} else if (!scumm_stricmp(token, "UserEffect")) {
			tokenizer->getToken(0, argument);
			TextureEffect *effect = static_cast<TextureEffect *>(scene->api->textureEffects.head);
			int effectIndex = 0;

			if (effect) {
				while (scumm_stricmp(argument, effect->name)) {
					effect = static_cast<TextureEffect *>(effect->nextLink);
					effectIndex++;

					if (!effect) {
						effectIndex = -1;
						break;
					}
				}
			} else {
				effectIndex = -1;
			}

			userEffectIndex = effectIndex;

			if (effectIndex >= 0) {
				flags |= 0x4000;
			}

			tokenizer->getToken(1, argument);
			Common::strlcpy(userEffectArgs, argument, sizeof(userEffectArgs));
			scene->flags |= 0x2000;
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues(&userData, 0);
		}
	}

	return 1;
}

void *Texture::lock(int flag) {
	return nullptr;
}

void Texture::unlock(int flag) {
}

void Texture::release() {
	if (!(flags & 0x2000)) {
		if (subTextures) {
			subTextures->freeSubTextures();
			delete subTextures;
			subTextures = nullptr;
		}

		if (pixmap) {
			if (!(pixmap->flags & 0x200)) {
				delete pixmap;
				pixmap = nullptr;
			}
		}
	}
}

Pixmap *Texture::createPixmap(Scene *scene, char *pixmapName, char flag) {
	if (!pixmap) {
		pixmap = new TexturePixmap(api);
	}

	TexturePixmap *texturePixmap = static_cast<TexturePixmap *>(pixmap);
	texturePixmap->texture = this;

	if (flag) {
		pixmap->renderInterface = scene->mainRenderInterface;

		if (sameFormat(&api->pixelFormatArgb32, &pixelFormat)) {
			texturePixmap->sharedTextureBuffer = true;
			void *data = lock(0);
			pixmap->create(&pixelFormat, width, height, pitch, nullptr, (uint8 *)data, 2, 1, 0);
			unlock(0);
		} else {
			texturePixmap->sharedTextureBuffer = false;
			pixmap->create(&api->pixelFormatArgb32, width, height, 0, nullptr, nullptr, 0, 1, 0);
			void *data = pixmap->getBuffer(0, -1);
			readPixels((char *)data, pixmap->width, pixmap->height, &api->pixelFormatArgb32, pixmap->pitch);
			pixmap->unlock(0, -1);
		}
	}

	if (pixmapName) {
		Common::strlcpy(pixmap->name, pixmapName, sizeof(pixmap->name));
	}

	return pixmap;
}

TexturePixmap::TexturePixmap(E3dApi *owner) : Pixmap(owner) {
	texture = nullptr;
	sharedTextureBuffer = false;
}

void *TexturePixmap::getBuffer(int mode, int subPixmap) {
	if (sharedTextureBuffer) {
		return texture->lock(0);
	}

	return Pixmap::getBuffer(mode, subPixmap);
}

bool TexturePixmap::unlock(int mode, int subPixmap) {
	if (sharedTextureBuffer) {
		texture->unlock(0);
	}

	return sharedTextureBuffer;
}

bool TexturePixmap::run(Scene *scene) {
	bool result = Pixmap::run(scene);

	if (!sharedTextureBuffer && result) {
		texture->writePixels(buffer, width, height, &api->pixelFormatArgb32, pitch);
	}

	return true;
}

int Material::update(Scene *scene, int flag) {
	ObjectNode **table = scene->selectedRenderInterface->materials.indexTable;
	int32 tableCount = scene->selectedRenderInterface->materials.count;
	int result = 0;

	if (texture && (texture->flags & 0x4000)) {
		texture->userEffectState = flag;
		result = 1;
	}

	if (lightMap && (lightMap->flags & 0x4000)) {
		lightMap->userEffectState = flag;
		result = 1;
	}

	if (bumpMap && (bumpMap->flags & 0x4000)) {
		bumpMap->userEffectState = flag;
		result = 1;
	}

	for (SubMaterial *sub = subMaterialHead; sub; sub = sub->next) {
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
	Texture temp;
	temp.api = api;

	if (scene->currentPath) {
		texturePath = scene->currentPath->path;
	}

	if (scene->flags & 0x10) {
		flagsD = 0;
		flagsC = 0;
		flagsB = 0;
		field80 = 0;
	}

	flagsB = (flagsB & 0x8FFF) | 0x3000;

	while (tokenizer->getToken(0, token) >= 0 && scumm_stricmp(token, "}")) {
		if (!scumm_stricmp(token, "{")) {
			continue;
		}

		if (!scumm_stricmp(token, "Fill_Solid")) {
			fillModeIndex = 0;
		} else if (!scumm_stricmp(token, "Fill_WireFrame")) {
			fillModeIndex = 1;
		} else if (!scumm_stricmp(token, "Fill_Point")) {
			fillModeIndex = 2;
		} else if (!scumm_stricmp(token, "None")) {
			flagsC = 0;
		} else if (!scumm_stricmp(token, "Lambert")) {
			flagsC = 1;
		} else if (!scumm_stricmp(token, "Gouraud")) {
			flagsC = 2;
		} else if (!scumm_stricmp(token, "Phong")) {
			flagsC = 3;
		} else if (!scumm_stricmp(token, "Metal")) {
			flagsC = 4;
		} else if (!scumm_stricmp(token, "Ambient")) {
			if (tokenizer->readFloat(&ambient.r, 0) && tokenizer->readFloat(&ambient.g, 0) && tokenizer->readFloat(&ambient.b, 0)) {
				float value = ambient.r >= 0.0f ? ambient.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				ambient.r = value;
				value = ambient.g >= 0.0f ? ambient.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				ambient.g = value;
				value = ambient.b >= 0.0f ? ambient.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				ambient.b = value;
			}
		} else if (!scumm_stricmp(token, "Diffuse")) {
			if (tokenizer->readFloat(&diffuse.r, 0) && tokenizer->readFloat(&diffuse.g, 0) && tokenizer->readFloat(&diffuse.b, 0)) {
				float value = diffuse.r >= 0.0f ? diffuse.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				diffuse.r = value;
				value = diffuse.g >= 0.0f ? diffuse.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				diffuse.g = value;
				value = diffuse.b >= 0.0f ? diffuse.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				diffuse.b = value;
			}
		} else if (!scumm_stricmp(token, "Specular")) {
			if (tokenizer->readFloat(&specular.r, 0) && tokenizer->readFloat(&specular.g, 0) && tokenizer->readFloat(&specular.b, 0)) {
				float value = specular.r >= 0.0f ? specular.r : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				specular.r = value;
				value = specular.g >= 0.0f ? specular.g : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				specular.g = value;
				value = specular.b >= 0.0f ? specular.b : 0.0f;

				if (value > 1.0f) {
					value = 1.0f;
				}

				specular.b = value;
			}
		} else if (!scumm_stricmp(token, "Ambient256")) {
			if (tokenizer->readFloat(&ambient.r, 0) && tokenizer->readFloat(&ambient.g, 0) && tokenizer->readFloat(&ambient.b, 0)) {
				ambient.clamp(0.0f, 255.0f);
				ambient.r = (float)((double)0.0039215689f * ambient.r);
				ambient.g = (float)((double)0.0039215689f * ambient.g);
				ambient.b = (float)((double)0.0039215689f * ambient.b);
			}
		} else if (!scumm_stricmp(token, "Diffuse256")) {
			if (tokenizer->readFloat(&diffuse.r, 0) && tokenizer->readFloat(&diffuse.g, 0) && tokenizer->readFloat(&diffuse.b, 0)) {
				float value = diffuse.r >= 0.0f ? diffuse.r : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				diffuse.r = value;
				value = diffuse.g >= 0.0f ? diffuse.g : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				diffuse.g = value;
				value = diffuse.b >= 0.0f ? diffuse.b : 0.0f;

				if (value > 255.0f) {
					value = 255.0f;
				}

				diffuse.b = value;
				diffuse.r = (float)((double)0.0039215689f * diffuse.r);
				diffuse.g = (float)((double)0.0039215689f * diffuse.g);
				diffuse.b = (float)((double)0.0039215689f * diffuse.b);
			}
		} else if (!scumm_stricmp(token, "Specular256")) {
			if (tokenizer->readFloat(&specular.r, 0) && tokenizer->readFloat(&specular.g, 0) && tokenizer->readFloat(&specular.b, 0)) {
				specular.clamp(0.0f, 255.0f);
				specular.r = (float)((double)0.0039215689f * specular.r);
				specular.g = (float)((double)0.0039215689f * specular.g);
				specular.b = (float)((double)0.0039215689f * specular.b);
			}
		} else if (!scumm_stricmp(token, "Shininess")) {
			tokenizer->readFloat(&specularPower, 0);
		} else if (!scumm_stricmp(token, "Strength")) {
			tokenizer->readFloat(&specularLevel, 0);
		} else if (!scumm_stricmp(token, "twosides")) {
			flagsB |= 2;
		} else if (!scumm_stricmp(token, "wrapu")) {
			flagsB |= 4;
		} else if (!scumm_stricmp(token, "wrapv")) {
			flagsB |= 8;
		} else if (!scumm_stricmp(token, "wrapuv")) {
			flagsB |= 0xC;
		} else if (!scumm_stricmp(token, "zwrite")) {
			flagsB |= 0x1000;
		} else if (!scumm_stricmp(token, "no_zwrite")) {
			flagsB &= ~0x1000;
		} else if (!scumm_stricmp(token, "ztest")) {
			flagsB |= 0x2000;
		} else if (!scumm_stricmp(token, "no_ztest")) {
			flagsB &= ~0x2000;
		} else if (!scumm_stricmp(token, "transgroup_sorting") || !scumm_stricmp(token, "transpgroup_sorting")) {
			flagsB |= 0x4000;
		} else if (!scumm_stricmp(token, "no_sorting")) {
			flagsB &= ~0x4000;
		} else if (!scumm_stricmp(token, "particles")) {
			flagsB |= 0x800;
		} else if (!scumm_stricmp(token, "particles_params")) {
			flagsB |= 0x800;
			tokenizer->readFloat(&particleParamA, 0);
			tokenizer->readFloat(&particleParamB, 0);
		} else if (!scumm_stricmp(token, "distance_detail")) {
			flagsB |= 0x400;
			tokenizer->readFloat(&distanceNear, 0);
			tokenizer->readFloat(&distanceFar, 0);
		} else if (!scumm_stricmp(token, "copy")) {
			flagsD = 16;

			if (texture) {
				Common::strlcpy(texture->name, dest, sizeof(texture->name));
			} else {
				texture = createTexture(dest, texturePath);

				if (!texture) {
					int error = api->debugLog.error("Error creating texture in material %s", name);

					if ((temp.pixelFormat.flags & 1) && temp.pixelFormat.palette) {
						free(temp.pixelFormat.palette);
					}

					return error;
				}
			}
		} else if (!scumm_stricmp(token, "Transparency")) {
			temp.flags = 0;
			temp.color.a = 1.0f;
			temp.color.r = 1.0f;
			textureResult = temp.Texture::readProperties(scene, tokenizer);
			field80 = (uint8)temp.flags;
			opacity = temp.color.a;
			flagsB = (flagsB & 0xAFFF) | 0x4000;
		} else if (!scumm_stricmp(token, "Texture") || !scumm_stricmp(token, "SlideMap")) {
			tokenizer->getToken(0, dest);

			if (texture) {
				Common::strlcpy(texture->name, dest, sizeof(texture->name));
			} else {
				texture = createTexture(dest, texturePath);

				if (!texture) {
					int error = api->debugLog.error("Error creating texture in material %s", name);

					if ((temp.pixelFormat.flags & 1) && temp.pixelFormat.palette) {
						free(temp.pixelFormat.palette);
					}

					return error;
				}
			}

			textureResult = texture->readProperties(scene, tokenizer);
			flagsD |= 2;

			if (texture->flags & 0x20000) {
				environmentMap = true;
			}
		} else if (!scumm_stricmp(token, "LightMap")) {
			tokenizer->getToken(0, dest);

			if (lightMap) {
				Common::strlcpy(lightMap->name, dest, sizeof(lightMap->name));
			} else {
				lightMap = createTexture(dest, texturePath);

				if (!lightMap) {
					int error = api->debugLog.error("Error creating lightmap in material %s", name);

					if ((temp.pixelFormat.flags & 1) && temp.pixelFormat.palette) {
						free(temp.pixelFormat.palette);
					}

					return error;
				}
			}

			textureResult = lightMap->readProperties(scene, tokenizer);
			flagsD |= 4;

			if (lightMap->flags & 0x20000) {
				environmentMap = true;
			}
		} else if (!scumm_stricmp(token, "BumpMap")) {
			tokenizer->getToken(0, dest);

			if (bumpMap) {
				Common::strlcpy(bumpMap->name, dest, sizeof(bumpMap->name));
			} else {
				bumpMap = createTexture(dest, texturePath);

				if (!bumpMap) {
					int error = api->debugLog.error("Error creating bumpmap in material %s", name);

					if ((temp.pixelFormat.flags & 1) && temp.pixelFormat.palette) {
						free(temp.pixelFormat.palette);
					}

					return error;
				}
			}

			textureResult = bumpMap->readProperties(scene, tokenizer);
			flagsD |= 8;

			if (bumpMap->flags & 0x20000) {
				environmentMap = true;
			}
		} else if (!scumm_stricmp(token, "SubMaterial")) {
			tokenizer->getToken(0, dest);
			SubMaterial *sub = new SubMaterial();
			memset(sub, 0, sizeof(SubMaterial));
			flagsB |= 0x20;
			char *prefixed = scene->prefixName(dest);

			if (prefixed) {
				Common::strlcpy(sub->name, prefixed, sizeof(sub->name));
			}

			if (subMaterialHead) {
				subMaterialTail->next = sub;
				sub->prev = subMaterialTail;
				sub->next = nullptr;
				subMaterialTail = sub;
				subMaterialCount++;
			} else {
				subMaterialHead = sub;
				subMaterialTail = sub;
				sub->next = nullptr;
				sub->prev = nullptr;
				subMaterialCount = 1;
			}
		} else if (!scumm_stricmp(token, "ModifySubMaterial")) {
			int subIndex = 0;
			tokenizer->readInt(&subIndex, 0);
			tokenizer->getToken(0, dest);

			if (!subMaterialCount) {
				if ((temp.pixelFormat.flags & 1) && temp.pixelFormat.palette) {
					free(temp.pixelFormat.palette);
				}

				return 0;
			}

			int position = subIndex % subMaterialCount;
			SubMaterial *sub = nullptr;

			if (position < 0) {
				warning("Material::readProperties(): negative sub-material index");
			} else if (subMaterialTable) {
				sub = subMaterialTable[position];
			} else {
				sub = subMaterialHead;
				int step = 0;

				while (sub && position != step) {
					sub = sub->next;
					step++;
				}
			}

			if (!sub) {
				if ((temp.pixelFormat.flags & 1) && temp.pixelFormat.palette) {
					free(temp.pixelFormat.palette);
				}

				return 0;
			}

			flagsB |= 0x20;
			char *prefixed = scene->prefixName(dest);
			ObjectNode *node = api->currentRenderInterfaceMaterials->head;
			int found = 0;

			if (node) {
				while (scumm_stricmp(prefixed, node->name)) {
					node = node->nextLink;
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

			if (!propertyList.count) {
				initProperties();
			}

			if (!PropertyLink::create(scene, &propertyList, linkTarget, linkMode, linkSource)) {
				api->debugLog.error("Error trying to link properties in object %s", name);
			}
		} else if (!scumm_stricmp(token, "userdata:")) {
			tokenizer->readTypedValues(&userData, 0);
		} else if (textureResult < 0) {
			break;
		}
	}

	if (environmentMap) {
		flagsB |= 1;
	}

	prepareFlags();

	if ((temp.pixelFormat.flags & 1) && temp.pixelFormat.palette) {
		free(temp.pixelFormat.palette);
	}

	return 1;
}

uint32 *Material::readBinary(Scene *scene, uint32 *data) {
	const char *texturePath = nullptr;

	if (scene->currentPath) {
		texturePath = scene->currentPath->path;
	}

	uint32 first = READ_LE_UINT32(&data[0]);
	flagsC = (uint16)(first & 0xFFFF);
	flagsD = (uint16)(first >> 16);
	uint32 bits = READ_LE_UINT32(&data[1]);
	memcpy(&ambient.r, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[2]);
	memcpy(&ambient.g, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[3]);
	memcpy(&ambient.b, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[4]);
	memcpy(&diffuse.r, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[5]);
	memcpy(&diffuse.g, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[6]);
	memcpy(&diffuse.b, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[7]);
	memcpy(&specular.r, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[8]);
	memcpy(&specular.g, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[9]);
	memcpy(&specular.b, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[10]);
	memcpy(&specularPower, &bits, sizeof(float));
	bits = READ_LE_UINT32(&data[11]);
	memcpy(&specularLevel, &bits, sizeof(float));
	uint32 *cursor = data + 12;

	if (flagsD & 2) {
		texture = createTexture((const char *)(data + 12), texturePath);

		if (!texture) {
			api->debugLog.error("Error Allocating Texture %s", (const char *)data + 48);
			return nullptr;
		}

		bits = READ_LE_UINT32(&data[20]);
		memcpy(&texture->color.r, &bits, sizeof(float));
		bits = READ_LE_UINT32(&data[21]);
		memcpy(&texture->color.g, &bits, sizeof(float));
		bits = READ_LE_UINT32(&data[22]);
		memcpy(&texture->color.b, &bits, sizeof(float));
		cursor = data + 23;
	}

	prepareFlags();

	while (READ_LE_UINT32(cursor) != 0xFFFFED00) {
		cursor++;
	}

	return cursor + 1;
}

int Material::release() {
	if (texture) {
		texture->release();
		texture = nullptr;
	}

	if (lightMap) {
		lightMap->release();
		lightMap = nullptr;
	}

	if (bumpMap) {
		bumpMap->release();
		bumpMap = nullptr;
	}

	SubMaterial *sub = subMaterialHead;

	while (sub) {
		SubMaterial *next = sub->next;
		delete sub;
		sub = next;
	}

	if (subMaterialTable) {
		free(subMaterialTable);
		subMaterialTable = nullptr;
	}

	subMaterialHead = nullptr;
	subMaterialTail = nullptr;
	subMaterialCount = 0;
	fieldAC = 0;

	if (!(flagsB & 0x8000)) {
		if (field98) {
			operator delete(field98);
			field98 = nullptr;
		}

		ListNode *node = propertyList.head;

		while (node) {
			ListNode *next = node->next;
			void *value = node->value;

			if (value) {
				operator delete(value);
			}

			if (value != (void *)node && !(propertyList.flags & 2)) {
				delete reinterpret_cast<Property *>(node);
			}

			node = next;
		}

		propertyList.clear(false);
	}

	return 0;
}

int16 Material::prepareFlags() {
	flagsA = 0;

	switch (flagsC) {
	case 0:
		flagsA = 0;
		break;

	case 1:
	case 2:
	case 3:
	case 4:
		flagsA = 1;
		break;

	default:
		break;
	}

	if (flagsB & 1) {
		flagsA |= 4;
	}

	int16 result = 0;
	Scene *scene = api->currentScene;

	if (scene) {
		flagsA |= (uint16)scene->materialFlagsOr;
		result = (int16)flagsA;
		flagsA = (uint16)(result & scene->materialFlagsMask);
	}

	return result;
}

int Material::copyTo(RenderMaterial *destination) {
	destination->flagsA = flagsA;
	destination->flagsB = flagsB;
	destination->flagsC = flagsC;
	destination->flagsD = flagsD;
	destination->fillModeIndex = fillModeIndex;
	destination->unk003C = unk003C;
	destination->drawFunctionAlt = drawFunctionAlt;
	destination->drawFunction = drawFunction;
	destination->ambient = ambient;
	destination->diffuse = diffuse;
	destination->specular = specular;
	destination->field6C = field6C;
	destination->specularPower = specularPower;
	destination->specularLevel = specularLevel;
	destination->field80 = field80;
	destination->opacity = opacity;
	destination->distanceNear = distanceNear;
	destination->distanceFar = distanceFar;
	destination->particleParamA = particleParamA;
	destination->particleParamB = particleParamB;
	destination->field98 = field98;

	if (texture) {
		Texture *copy = destination->createTexture(texture->name, texture->path);

		if (copy) {
			texture->copyHeader(copy);
			destination->texture = copy;
		} else {
			warning("Material::copyTo(): cannot create the texture copy");
		}
	}

	const char *copyPath = texture ? texture->path : nullptr;

	if (lightMap) {
		Texture *copy = destination->createTexture(lightMap->name, copyPath);

		if (copy) {
			lightMap->copyHeader(copy);
			destination->lightMap = copy;
		} else {
			warning("Material::copyTo(): cannot create the light map copy");
		}
	}

	if (bumpMap) {
		Texture *copy = destination->createTexture(bumpMap->name, copyPath);

		if (copy) {
			bumpMap->copyHeader(copy);
			destination->bumpMap = copy;
		} else {
			warning("Material::copyTo(): cannot create the bump map copy");
		}
	}

	for (SubMaterial *sub = subMaterialHead; sub; sub = sub->next) {
		SubMaterial *copy = new SubMaterial();
		memset(copy, 0, sizeof(SubMaterial));
		memcpy(copy->name, sub->name, sizeof(copy->name));
		copy->index = sub->index;

		if (destination->subMaterialHead) {
			destination->subMaterialTail->next = copy;
			copy->prev = destination->subMaterialTail;
			copy->next = nullptr;
			destination->subMaterialTail = copy;
			destination->subMaterialCount++;
		} else {
			destination->subMaterialHead = copy;
			destination->subMaterialTail = copy;
			copy->next = nullptr;
			copy->prev = nullptr;
			destination->subMaterialCount = 1;
		}
	}

	destination->flagsB |= 0x8000;
	destination->userData = userData;
	return 0;
}

int invokeMaterialCallbacksSlot40(Mesh *mesh, Material *material, int first, int count) {
	E3dApi *api = material->api;
	int result = 0;
	SubMaterial *sub = material->subMaterialHead;

	while (sub) {
		ObjectList *list = api->currentRenderInterfaceMaterials;
		ObjectNode *node = nullptr;

		if (list->count > 0 && sub->index >= 0) {
			int position = sub->index % list->count;

			if (list->indexTable) {
				node = list->indexTable[position];
			} else {
				node = list->head;
				int step = 0;

				while (node && position != step) {
					node = node->nextLink;
					step++;
				}
			}
		}

		if (!node) {
			warning("invokeMaterialCallbacksSlot40(): sub-material %s has no material", sub->name);
			return result;
		}

		Material *other = static_cast<Material *>(node);
		result = other->drawFunctionAlt(mesh, other, first, count);
		sub = sub->next;
	}

	return result;
}

int invokeMaterialCallbacks(Mesh *mesh, Material *material, int first, int count) {
	E3dApi *api = material->api;
	int result = 0;
	SubMaterial *sub = material->subMaterialHead;

	while (sub) {
		ObjectList *list = api->currentRenderInterfaceMaterials;
		ObjectNode *node = nullptr;

		if (list->count > 0 && sub->index >= 0) {
			int position = sub->index % list->count;

			if (list->indexTable) {
				node = list->indexTable[position];
			} else {
				node = list->head;
				int step = 0;

				while (node && position != step) {
					node = node->nextLink;
					step++;
				}
			}
		}

		if (!node) {
			warning("invokeMaterialCallbacks(): sub-material %s has no material", sub->name);
			return result;
		}

		Material *other = static_cast<Material *>(node);
		result = other->drawFunction(mesh, other, first, count);
		sub = sub->next;
	}

	return result;
}

int Texture::writePixels(uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *sourceFormat, int sourcePitch) {
	char *pixels = (char *)lock(0);
	api->pixelFormats.convert(source, sourceWidth, sourceHeight, sourceFormat, sourcePitch, pixels, width, height, &pixelFormat, pitch, 0);
	unlock(0);
	return 0;
}

int Texture::readPixels(char *destination, int destinationWidth, int destinationHeight, PixelFormat *destinationFormat, int destinationPitch) {
	uint8 *pixels = (uint8 *)lock(1);
	api->pixelFormats.convert(pixels, width, height, &pixelFormat, pitch, destination, destinationWidth, destinationHeight, destinationFormat, destinationPitch, 0);
	unlock(0);
	return 0;
}

Texture *Texture::clone(int flag) {
	return nullptr;
}

void *Texture::copyHeader(void *destination) {
	Texture *copy = static_cast<Texture *>(destination);
	copy->flags = flags;
	copy->path = path;
	copy->width = width;
	copy->height = height;
	copy->pitch = pitch;
	copy->color = color;
	copy->offsetU = offsetU;
	copy->offsetIncU = offsetIncU;
	copy->offsetV = offsetV;
	copy->offsetIncV = offsetIncV;
	copy->rotationAngle = rotationAngle;
	copy->pivotU = pivotU;
	copy->pivotV = pivotV;
	copy->rotationInc = rotationInc;
	copy->colorKeyLow = colorKeyLow;
	copy->colorKeyHigh = colorKeyHigh;
	copy->pixelFormat = pixelFormat;
	copy->alphaCompare = alphaCompare;
	copy->userEffectState = userEffectState;
	copy->userEffectIndex = userEffectIndex;
	memcpy(copy->userEffectArgs, userEffectArgs, sizeof(userEffectArgs));
	copy->sharedTexture = sharedTexture;
	copy->pixmap = nullptr;
	copy->subTextures = nullptr;
	copy->userData = nullptr;
	return destination;
}

SubTextures::SubTextures() {
	memset(name, 0, sizeof(name));
	subWidth = 0;
	subHeight = 0;
	columns = 0;
	rows = 0;
	currentFrame = 0;
	frameCount = 0;
	imageCount = 0;
	unk003C = 0;
	uStep = 0.0f;
	vStep = 0.0f;
	frames = nullptr;
	images = nullptr;
	unk0050 = 0;
}

void SubTextures::freeSubTextures() {
	if (images) {
		for (int32 i = 0; i < imageCount; i++) {
			Texture *image = images[i].texture;
			image->release();
			image = images[i].texture;

			if (image) {
				if ((image->pixelFormat.flags & 1) && image->pixelFormat.palette) {
					free(image->pixelFormat.palette);
					image->pixelFormat.palette = nullptr;
				}

				delete image;
			}
		}
	}

	if (images) {
		free(images);
		images = nullptr;
	}

	if (frames) {
		free(frames);
		frames = nullptr;
	}
}

int SubTextures::createSubTextures(RenderInterfaceBase *renderInterface, Scene *scene, RenderMaterial *material, Texture *target) {
	E3dApi *api = scene->api;
	int32 tilesPerImage = columns * rows;

	if (!tilesPerImage) {
		warning("SubTextures::createSubTextures(): empty tile grid in %s", name);
		return -1;
	}

	int32 count = frameCount / tilesPerImage;
	Texture *owner = target;
	Texture *restore = nullptr;
	target->subTextures = nullptr;
	target->width = 32;
	target->height = 32;
	renderInterface->initTexture(scene, material, static_cast<RenderTexture *>(target));
	uint32 shared = target->flags & 0x2000;

	if (shared && target->subTextures) {
		return -1;
	}

	if (shared && !target->subTextures) {
		restore = target;
		owner = target->sharedTexture;

		if (!owner) {
			warning("SubTextures::createSubTextures(): shared texture without a source");
			return -1;
		}
	}

	owner->subTextures = this;

	if (images) {
		free(images);
		images = nullptr;
	}

	images = (SubTextureImage *)malloc(count * sizeof(SubTextureImage));

	if (frames) {
		free(frames);
		frames = nullptr;
	}

	frames = (SubTextureFrame *)malloc(frameCount * sizeof(SubTextureFrame));
	currentFrame = 0;
	imageCount = count;

	for (int32 i = 0; i < count; i++) {
		Texture *image = owner->clone(0);
		char stem[256];
		Common::strcpy_s(stem, api->paths.replaceExtension(name, nullptr));
		Common::sprintf_s(image->name, "*sub_%s_%04d", stem, i);
		image->width = subWidth;
		image->height = subHeight;
		renderInterface->initTexture(scene, material, static_cast<RenderTexture *>(image));
		images[i].texture = image;
		char pixmapName[256];
		Common::sprintf_s(pixmapName, "subpix_%s_%04d\t", stem, i);
		images[i].pixmap = image->createPixmap(scene, pixmapName, 1);
	}

	int32 tile = 0;
	int32 imageIndex = 0;
	float u = 0.0f;
	float v = 0.0f;
	uStep = (float)(1.0 / (double)columns);
	vStep = (float)(1.0 / (double)rows);
	Pixmap loaded(api);

	for (int32 frame = 0; frame < frameCount; frame++) {
		loaded.loadNumberedImage(name, frame, 0, 0);
		frames[frame].image = &images[imageIndex];
		frames[frame].u = u;
		frames[frame].v = v;
		float bottom = vStep + v;
		float right = uStep + u;
		loaded.blitFitted(frames[frame].image->pixmap, u, v, right, bottom, 0.0f, 0.0f, 1.0f, 1.0f);
		frames[frame].image->pixmap->run(scene);
		u = right;

		if (right >= 1.0f) {
			v = vStep + v;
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
		restore->subTextures = this;
	}

	return 1;
}

int SubTextures::setFrame(int frame) {
	int result = frame;

	if (frame < 0) {
		result = 0;
	}

	if (result >= frameCount) {
		result = frameCount - 1;
	}

	unk003C = 0;
	currentFrame = result;
	return result;
}

Texture *SubTextures::getFrameData() {
	return frames[currentFrame].image->texture;
}

Texture *SubTextures::getFrameInfo(float *u, float *v) {
	if (u) {
		*u = frames[currentFrame].u;
	}

	if (v) {
		*v = frames[currentFrame].v;
	}

	return frames[currentFrame].image->texture;
}

Property *Material::findProperty(const char *propertyName) {
	if (!propertyList.count) {
		initProperties();
	}

	return static_cast<Property *>(propertyList.find(propertyName, 2));
}

void *Material::initProperties() {
	Property *property = new Property("blending", 131076, &opacity);
	propertyList.append(property, 0);
	property = new Property("diffuse", 262156, &diffuse);
	propertyList.append(property, 0);
	property = new Property("diffuseR", 131076, &diffuse.r);
	propertyList.append(property, 0);
	property = new Property("diffuseG", 131076, &diffuse.g);
	propertyList.append(property, 0);
	property = new Property("diffuseB", 131076, &diffuse.b);
	void *result = propertyList.append(property, 0);

	if (texture) {
		property = new Property("texture_UScale", 131076, &texture->color.g);
		propertyList.append(property, 0);
		property = new Property("texture_VScale", 131076, &texture->color.b);
		propertyList.append(property, 0);
		property = new Property("texture_UOffset", 131076, &texture->offsetU);
		propertyList.append(property, 0);
		property = new Property("texture_VOffset", 131076, &texture->offsetV);
		propertyList.append(property, 0);
		property = new Property("texture_Angle", 131076, &texture->rotationInc);
		propertyList.append(property, 0);
		property = new Property("texture_usereffect_state", 65540, &texture->userEffectState);
		return propertyList.append(property, 0);
	}

	return result;
}

FlcPlayer *FlcPlayer::create(E3dApi *api, int playerFlags, const char *path, PixelFormat *destinationFormat, int width, int height, int pitch, int delay) {
	Common::Path gamePath = makeGamePath(api, path);
	Common::SeekableReadStream *file = JfxStream::loadFile(gamePath);

	if (!file) {
		warning("FlcPlayer::create(): cannot open '%s' (resolved to '%s', current directory '%s')", path, gamePath.toString().c_str(), api->paths.currentDirectory.c_str());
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
	memset(player->palette, 0, sizeof(player->palette));
	player->dataSize = (int32)READ_LE_UINT32(header) - 128;
	player->frameCount = READ_LE_UINT16(header + 6);
	player->frameWidth = READ_LE_UINT16(header + 8);
	player->frameHeight = READ_LE_UINT16(header + 10);
	player->destHeight = height;
	player->destPitch = pitch;
	player->delayCounter = 0;
	player->destWidth = width;
	player->frameDelay = delay;
	PixelFormat *playerFormat = destinationFormat;

	if (!playerFormat) {
		playerFormat = &api->pixelFormatIndexed8;
	}

	player->format = *playerFormat;
	player->flags = playerFlags;
	player->currentFrame = 0;
	player->firstFrame = 0;
	player->cursor = 128;
	player->stream = file;
	player->decoder = nullptr;

	if (width == player->frameWidth && height == player->frameHeight) {
		player->flags = playerFlags | 8;
		player->rowBytes = pitch;
	} else {
		player->rowBytes = player->frameWidth * player->format.bytesPerPixel;
	}

	file->seek(0);
	player->decoder = new Video::FlicDecoder();

	if (!player->decoder->loadStream(file)) {
		warning("FlcPlayer::create(): %s is not a FLC file", path);
		delete player->decoder;
		player->decoder = nullptr;
		player->stream = nullptr;

		if ((player->format.flags & 1) && player->format.palette) {
			free(player->format.palette);
			player->format.palette = nullptr;
		}

		delete player;
		return nullptr;
	}

	return player;
}

FlcPlayer *FlcPlayer::rewind(FlcPlayer *player) {
	player->cursor = 128;
	player->currentFrame = 0;
	return player;
}

void FlcPlayer::destroy(FlcPlayer *player) {
	if (!player) {
		return;
	}

	delete player->decoder;
	player->decoder = nullptr;
	player->stream = nullptr;

	if ((player->format.flags & 1) && player->format.palette) {
		free(player->format.palette);
		player->format.palette = nullptr;
	}

	delete player;
}

int FlcPlayer::decodeFrame(FlcPlayer *player, uint8 *buffer) {
	if (player->delayCounter > 0) {
		player->delayCounter--;
		return 0;
	}

	player->delayCounter = player->frameDelay;

	if (player->currentFrame >= player->frameCount) {
		if (!(player->flags & 4)) {
			return 0;
		}

		rewind(player);
	}

	if (!(player->flags & 8)) {
		return 0;
	}

	Common::SeekableReadStream *input = player->stream;
	int32 chunkStart = player->cursor;
	input->seek(chunkStart);
	uint32 chunkSize = input->readUint32LE();
	uint16 chunkType = input->readUint16LE();

	if (chunkType == 0xF100) {
		while (true) {
			player->cursor = chunkStart + chunkSize;

			if (player->firstFrame) {
				player->currentFrame++;
				return 1;
			}

			player->frameCount++;
			chunkStart = player->cursor;
			player->firstFrame = 1;
			input->seek(chunkStart);
			chunkSize = input->readUint32LE();
			chunkType = input->readUint16LE();

			if (chunkType != 0xF100) {
				break;
			}
		}
	}

	input->seek(chunkStart);
	const Graphics::Surface *frame = player->decoder->decodeNextFrame();
	player->cursor = chunkStart + chunkSize;

	if (frame) {
		if (player->decoder->hasDirtyPalette()) {
			const byte *source = player->decoder->getPalette();

			for (int i = 0; i < 256; i++) {
				float color[4];
				color[0] = (float)((double)(source[3 * i] >> 2) * 0.01587301587301587);
				color[1] = (float)((double)(source[3 * i + 1] >> 2) * 0.01587301587301587);
				color[2] = (float)((double)(source[3 * i + 2] >> 2) * 0.01587301587301587);
				color[3] = 0.0f;

				if (!(player->format.flags & 1)) {
					uint8 packed[4] = { 0, 0, 0, 0 };
					player->format.packColor(packed, color);
					player->palette[i] = READ_LE_UINT32(packed);
				} else {
					if (!player->format.palette) {
						player->format.palette = (float *)malloc(16 * (1 << player->format.bitsPerPixel));
						memset(player->format.palette, 0, 16 * (1 << player->format.bitsPerPixel));
					}

					float *entry = &player->format.palette[4 * i];
					entry[0] = color[0];
					entry[1] = color[1];
					entry[2] = color[2];
					entry[3] = color[3];
				}
			}
		}

		uint32 bytesPerPixel = player->format.bytesPerPixel;

		for (int y = 0; y < player->frameHeight && y < frame->h; y++) {
			const uint8 *row = (const uint8 *)frame->getBasePtr(0, y);
			uint8 *out = buffer + y * player->rowBytes;

			for (int x = 0; x < player->frameWidth && x < frame->w; x++) {
				if (bytesPerPixel == 1) {
					out[x] = row[x];
				} else if (bytesPerPixel == 2) {
					WRITE_LE_UINT16(out + 2 * x, (uint16)player->palette[row[x]]);
				} else if (bytesPerPixel == 4) {
					WRITE_LE_UINT32(out + 4 * x, player->palette[row[x]]);
				}
			}
		}
	}

	player->currentFrame++;
	return 1;
}

uint8 *PixelFormat::packColor(uint8 *destination, float *color) {
	if (flags & 1) {
		float best = 1000000.0f;
		int bestIndex = 0;
		int count = 1 << bitsPerPixel;
		float *entry = palette;

		if (entry) {
			int i = 0;

			if (count > 0) {
				do {
					double green = color[1] - entry[1];
					double blue = color[2] - entry[2];
					double red = color[0] - entry[0];
					double distance = blue * blue + green * green + red * red;

					if (distance == 0.0) {
						*destination = (uint8)i;
						return destination;
					}

					if (distance < best) {
						best = (float)distance;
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
		double channel = color[i];

		if (i == 3 && bitCount[3] == 1) {
			if (channel < 0.5) {
				channel = 0.0;
			} else {
				channel = 1.0;
			}
		}

		value |= mask[i] & ((uint32)(int64)((double)(uint32)((1 << bitCount[i]) - 1) * channel) << shift[i]);
	}

	for (uint32 i = 0; i < bytesPerPixel && i < 4; i++) {
		destination[i] = (uint8)(value >> (8 * i));
	}

	return destination;
}

void PixelFormat::unpackColor(float *color, uint8 *source) {
	if (flags & 1) {
		uint8 index = source[0];
		color[0] = palette[4 * index];
		color[1] = palette[4 * index + 1];
		color[2] = palette[4 * index + 2];
		color[3] = palette[4 * index + 3];
		return;
	}

	uint32 value = 0;

	for (uint32 i = 0; i < bytesPerPixel && i < 4; i++) {
		value |= (uint32)source[i] << (8 * i);
	}

	for (int i = 0; i < 4; i++) {
		if ((1 << bitCount[i]) != 1) {
			color[i] = (float)((double)((value & mask[i]) >> shift[i]) / (double)(uint32)((1 << bitCount[i]) - 1));
		}
	}
}

int PixelFormat::initDefaultFormats(E3dApi *api) {
	api->pixelFormatRgb24.mask[0] = 16711680;
	api->pixelFormatRgb32.mask[0] = 16711680;
	api->pixelFormatArgb32.mask[0] = 16711680;
	api->pixelFormatRgb24.flags = 0;
	api->pixelFormatRgb24.bitsPerPixel = 24;
	api->pixelFormatRgb24.bytesPerPixel = 3;
	api->pixelFormatRgb24.bitCount[0] = 8;
	api->pixelFormatRgb24.bitCount[1] = 8;
	api->pixelFormatRgb24.bitCount[2] = 8;
	api->pixelFormatRgb24.bitCount[3] = 0;
	api->pixelFormatRgb24.mask[1] = 65280;
	api->pixelFormatRgb24.mask[2] = 255;
	api->pixelFormatRgb24.mask[3] = 0;
	api->pixelFormatRgb24.shift[0] = 16;
	api->pixelFormatRgb24.shift[1] = 8;
	api->pixelFormatRgb24.shift[2] = 0;
	api->pixelFormatRgb24.shift[3] = 0;
	api->pixelFormatRgb24.palette = nullptr;
	api->pixelFormatRgb32.flags = 0;
	api->pixelFormatRgb32.bitsPerPixel = 24;
	api->pixelFormatRgb32.bytesPerPixel = 4;
	api->pixelFormatRgb32.bitCount[0] = 8;
	api->pixelFormatRgb32.bitCount[1] = 8;
	api->pixelFormatRgb32.bitCount[2] = 8;
	api->pixelFormatRgb32.bitCount[3] = 0;
	api->pixelFormatRgb32.mask[1] = 65280;
	api->pixelFormatRgb32.mask[2] = 255;
	api->pixelFormatRgb32.mask[3] = 0;
	api->pixelFormatRgb32.shift[0] = 16;
	api->pixelFormatRgb32.shift[1] = 8;
	api->pixelFormatRgb32.shift[2] = 0;
	api->pixelFormatRgb32.shift[3] = 0;
	api->pixelFormatRgb32.palette = nullptr;
	api->pixelFormatArgb32.flags = 0;
	api->pixelFormatArgb32.bitsPerPixel = 32;
	api->pixelFormatArgb32.bytesPerPixel = 4;
	api->pixelFormatArgb32.bitCount[0] = 8;
	api->pixelFormatArgb32.bitCount[1] = 8;
	api->pixelFormatArgb32.bitCount[2] = 8;
	api->pixelFormatArgb32.bitCount[3] = 8;
	api->pixelFormatArgb32.mask[1] = 65280;
	api->pixelFormatArgb32.mask[2] = 255;
	api->pixelFormatArgb32.mask[3] = 0xFF000000;
	api->pixelFormatArgb32.shift[0] = 16;
	api->pixelFormatArgb32.shift[1] = 8;
	api->pixelFormatArgb32.shift[2] = 0;
	api->pixelFormatArgb32.shift[3] = 24;
	api->pixelFormatArgb32.palette = nullptr;
	api->pixelFormatRgb32Depth5.init(0, 24, 4, 5, 5, 5, 0, 2031616, 7936, 31, 0, 16, 8, 0, 0, nullptr);
	api->pixelFormatArgb32Depth5.init(0, 32, 4, 5, 5, 5, 5, 2031616, 7936, 31, 520093696, 16, 8, 0, 24, nullptr);
	api->pixelFormatRgb565.init(0, 16, 2, 5, 6, 5, 0, 63488, 2016, 31, 0, 11, 5, 0, 0, nullptr);
	api->pixelFormatRgb555.init(0, 15, 2, 5, 5, 5, 0, 31744, 992, 31, 0, 10, 5, 0, 0, nullptr);
	api->pixelFormatIndexed8.init(1, 8, 1, 0, 0, 0, 0, 255, 0, 0, 0, 0, 0, 0, 0, nullptr);
	return 0;
}

TexelConversion *createChannelTables(PixelFormat *format) {
	TexelConversion *conversion = new TexelConversion();
	memset(conversion, 0, sizeof(TexelConversion));
	conversion->format = *format;

	for (int i = 0; i < 256; i++) {
		float level = (float)((double)i * 0.0039215689);
		float red[4] = { level, 0.0f, 0.0f, 0.0f };
		float green[4] = { 0.0f, level, 0.0f, 0.0f };
		float blue[4] = { 0.0f, 0.0f, level, 0.0f };
		float alpha[4] = { 0.0f, 0.0f, 0.0f, level };
		uint8 packed[4];
		memset(packed, 0, sizeof(packed));
		format->packColor(packed, red);
		conversion->redTable[i] = READ_LE_UINT32(packed);
		memset(packed, 0, sizeof(packed));
		format->packColor(packed, green);
		conversion->greenTable[i] = READ_LE_UINT32(packed);
		memset(packed, 0, sizeof(packed));
		format->packColor(packed, blue);
		conversion->blueTable[i] = READ_LE_UINT32(packed);
		memset(packed, 0, sizeof(packed));

		if (!(format->flags & 1)) {
			format->packColor(packed, alpha);
		} else {
			packed[0] = (uint8)format->nearestPaletteIndex(alpha, 1000000.0f);
		}

		conversion->alphaTable[i] = READ_LE_UINT32(packed);
	}

	return conversion;
}

TexelConversion *PixelFormatList::setConvertFlag(TexelConversion *conversion) {
	convertFlag = conversion;
	return conversion;
}

char *PixelFormatList::copyOrStretch(char *source, int sourceWidth, int sourceHeight, int sourcePitch, char *destination, int destinationWidth, int destinationHeight, int destinationPitch, TexelConversion *conversion) {
	int rowPitch = sourcePitch;

	if (!rowPitch) {
		rowPitch = 4 * sourceWidth;
	}

	int copyWidth = destinationWidth;
	int outputPitch = destinationPitch;
	uint32 bytesPerPixel = conversion->format.bytesPerPixel;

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
		if (isArgb32(&conversion->format)) {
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
					uint16 value = (uint16)(conversion->greenTable[pixel[1]] | conversion->redTable[pixel[2]] | conversion->blueTable[pixel[0]] | conversion->alphaTable[pixel[3]]);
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
			WRITE_LE_UINT16(out, (uint16)(redTable[(value >> 16) & 0xFF] | greenTable[(value >> 8) & 0xFF] | blueTable[value & 0xFF] | alphaTable[value >> 24]));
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
			WRITE_LE_UINT32(out, greenTable[pixel[1]] | redTable[pixel[2]] | blueTable[pixel[0]] | alphaTable[pixel[3]]);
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
			WRITE_LE_UINT32(out, redTable[(value >> 16) & 0xFF] | greenTable[(value >> 8) & 0xFF] | blueTable[value & 0xFF] | alphaTable[value >> 24]);
			xAccumulator += stepX;
			out += 4;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}
}

char *PixelFormatList::convert(uint8 *source, int sourceWidth, int sourceHeight, PixelFormat *sourceFormat, int sourcePitch, char *destination, int destinationWidth, int destinationHeight, PixelFormat *destinationFormat, int destinationPitch, int bilinear) {
	if (convertFlag && destinationFormat) {
		if (isArgb32(sourceFormat) && sameFormat(destinationFormat, &convertFlag->format)) {
			return copyOrStretch((char *)source, sourceWidth, sourceHeight, sourcePitch, destination, destinationWidth, destinationHeight, destinationPitch, convertFlag);
		}
	}

	if (!sourcePitch) {
		sourcePitch = sourceWidth * sourceFormat->bytesPerPixel;
	}

	if (!destinationFormat) {
		destinationFormat = sourceFormat;
	}

	int width = destinationWidth;

	if (!width) {
		width = sourceWidth;

		if (!destinationPitch) {
			destinationPitch = sourceWidth * destinationFormat->bytesPerPixel;
		}
	}

	int height = destinationHeight;

	if (!height) {
		height = sourceHeight;
	}

	if (!destinationPitch) {
		destinationPitch = width * destinationFormat->bytesPerPixel;
	}

	char *output = destination;

	if (!output) {
		output = (char *)malloc(height * width * destinationFormat->bytesPerPixel);

		if (!output) {
			return output;
		}

		destinationPitch = width * destinationFormat->bytesPerPixel;
	}

	if (bilinear) {
		warning("PixelFormatList::convert(): bilinear conversion is not supported");
	}

	float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	if (sourceWidth == width && sourceHeight == height) {
		if (sameFormat(destinationFormat, sourceFormat)) {
			uint32 rowBytes = width * destinationFormat->bytesPerPixel;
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
				if ((destinationFormat->flags & 1) && (sourceFormat->flags & 1) && destinationFormat->palette && sourceFormat->palette &&
				    destinationFormat->palette[4 * *in] == sourceFormat->palette[4 * *in] && destinationFormat->palette[4 * *in + 1] == sourceFormat->palette[4 * *in + 1] &&
				    destinationFormat->palette[4 * *in + 2] == sourceFormat->palette[4 * *in + 2] && destinationFormat->palette[4 * *in + 3] == sourceFormat->palette[4 * *in + 3]) {
					*out = *in;
				} else {
					uint8 pixel[4] = { 0, 0, 0, 0 };

					for (uint32 i = 0; i < sourceFormat->bytesPerPixel && i < 4; i++) {
						pixel[i] = in[i];
					}

					sourceFormat->unpackColor(color, pixel);
					destinationFormat->packColor(out, color);
				}

				out += destinationFormat->bytesPerPixel;
				in += sourceFormat->bytesPerPixel;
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
			const uint8 *in = source + sourcePitch * (yAccumulator >> 16) + sourceFormat->bytesPerPixel * (xAccumulator >> 16);

			if ((destinationFormat->flags & 1) && (sourceFormat->flags & 1) && destinationFormat->palette && sourceFormat->palette &&
			    destinationFormat->palette[4 * *in] == sourceFormat->palette[4 * *in] && destinationFormat->palette[4 * *in + 1] == sourceFormat->palette[4 * *in + 1] &&
			    destinationFormat->palette[4 * *in + 2] == sourceFormat->palette[4 * *in + 2] && destinationFormat->palette[4 * *in + 3] == sourceFormat->palette[4 * *in + 3]) {
				*out = *in;
			} else {
				uint8 pixel[4] = { 0, 0, 0, 0 };

				for (uint32 i = 0; i < sourceFormat->bytesPerPixel && i < 4; i++) {
					pixel[i] = in[i];
				}

				sourceFormat->unpackColor(color, pixel);
				destinationFormat->packColor(out, color);
			}

			xAccumulator += stepX;
			out += destinationFormat->bytesPerPixel;
		}

		yAccumulator += stepY;
		outRow += destinationPitch;
	}

	return output;
}

void PixelFormat::init(int16 formatFlags, char bits, char bytes, int redBits, int greenBits, int blueBits, int alphaBits, int redMask, int greenMask, int blueMask, int alphaMask, int redShift, int greenShift, int blueShift, int alphaShift, float *paletteData) {
	flags = formatFlags;
	bitsPerPixel = bits;
	bytesPerPixel = bytes;
	bitCount[0] = redBits;
	bitCount[1] = greenBits;
	bitCount[2] = blueBits;
	bitCount[3] = alphaBits;
	mask[0] = redMask;
	mask[1] = greenMask;
	mask[2] = blueMask;
	mask[3] = alphaMask;
	shift[0] = redShift;
	shift[1] = greenShift;
	shift[2] = blueShift;
	shift[3] = alphaShift;
	palette = paletteData;
}

void PixelFormat::freePalette() {
	if (flags & 1) {
		if (palette) {
			free(palette);
			palette = nullptr;
		}
	}
}

int PixelFormat::nearestPaletteIndex(float *color, float limit) {
	double best = 1000000.0;
	int bestIndex = 0;
	int count = 1 << bitsPerPixel;

	if (palette && count > 0) {
		float *entry = palette;

		for (int i = 0; i < count; i++) {
			double green = color[1] - entry[1];
			double blue = color[2] - entry[2];
			double red = color[0] - entry[0];
			double distance = blue * blue + green * green + red * red;

			if (distance == 0.0) {
				return i;
			}

			if (distance < best) {
				bestIndex = i;
				best = (float)distance;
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
	entryHead = nullptr;
	entryTail = nullptr;
	entryCount = 0;
	spareBlock = nullptr;
	convertFlag = nullptr;
	colorTablesInitialized = false;
	memset(multiplyTable, 0, sizeof(multiplyTable));
}

PixelFormatList::~PixelFormatList() {
	if (spareBlock) {
		operator delete(spareBlock);
	}

	ListNode *node = entryHead;

	while (node) {
		ListNode *next = node->next;
		PixelFormatEntry *entry = static_cast<PixelFormatEntry *>(node->value);

		for (int i = 0; i < 8; i++) {
			if (entry->blitTables[i].channelTable[0] && entry->blitTables[i].channelTable[0] != multiplyTable) {
				free(entry->blitTables[i].channelTable[0]);
			}
		}

		delete entry;
		delete node;
		node = next;
	}

	entryCount = 0;
	entryTail = nullptr;
	entryHead = nullptr;
	spareBlock = nullptr;
}

char PixelFormatList::initColorTables() {
	char result = colorTablesInitialized;

	if (!colorTablesInitialized) {
		colorTablesInitialized = true;

		for (int row = 0; row < 256; row++) {
			for (int column = 0; column < 256; column++) {
				result = (char)(int64)((double)column * ((double)row * 0.00392156862745098));
				multiplyTable[row * 256 + column] = (uint8)result;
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

	destination->api->pixelFormats.convert(sourcePixels, sourceX1 - sourceX0, sourceY1 - sourceY0, &source->format->format, source->pitch,
	                                       (char *)destinationPixels, x1 - x0, y1 - y0, &destination->format->format, destination->pitch, 0);
	source->unlock(0, -1);
	destination->unlock(0, -1);
	return true;
}

bool Pixmap::blitCopy4to4(Pixmap *destination, int x0, int y0, int x1, int y1, Pixmap *source, int sourceX0, int sourceY0, int sourceX1, int sourceY1) {
	uint8 *sourcePixels = source->getPixelAddress(sourceX0, sourceY0, 1, -1);
	uint8 *destinationPixels = destination->getPixelAddress(x0, y0, 0, -1);
	int32 sourcePitch = source->pitch;
	int32 destinationPitch = destination->pitch;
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
	int32 sourcePitch = source->pitch;
	int32 destinationPitch = destination->pitch;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (!spanWidth || !spanHeight) {
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	uint32 key = ((uint32)(uint8)(int64)(source->colorKey.a * 255.0) << 24) | ((uint32)(uint8)(int64)(source->colorKey.r * 255.0) << 16) |
	             ((uint32)(uint8)(int64)(source->colorKey.g * 255.0) << 8) | (uint32)(uint8)(int64)(source->colorKey.b * 255.0);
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
	int32 destinationPitch = destination->pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->pitch;
	int32 spanWidth = x1 - x0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (!spanWidth || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->format->blitTables[source->format->index];

	if (!tables->channelTable[0]) {
		warning("Pixmap::blitCopyMaster4to4(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const uint8 *tableB = (const uint8 *)tables->channelTable[2] - 256 * (int64)(source->masterColor.b * -255.0);
	const uint8 *tableG = (const uint8 *)tables->channelTable[1] - 256 * (int64)(source->masterColor.g * -255.0);
	const uint8 *tableR = (const uint8 *)tables->channelTable[0] - 256 * (int64)(source->masterColor.r * -255.0);
	const uint8 *tableA = (const uint8 *)tables->channelTable[3] - 256 * (int64)(source->masterColor.a * -255.0);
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
	int32 destinationPitch = destination->pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->pitch;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->format->blitTables[source->format->index];

	if (!tables->channelTable[0]) {
		warning("Pixmap::blitColorKeyMaster4to4(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const uint8 *tableB = (const uint8 *)tables->channelTable[2] - 256 * (int64)(source->masterColor.b * -255.0);
	const uint8 *tableG = (const uint8 *)tables->channelTable[1] - 256 * (int64)(source->masterColor.g * -255.0);
	const uint8 *tableR = (const uint8 *)tables->channelTable[0] - 256 * (int64)(source->masterColor.r * -255.0);
	const uint8 *tableA = (const uint8 *)tables->channelTable[3] - 256 * (int64)(source->masterColor.a * -255.0);
	uint32 key = ((uint32)(uint8)(int64)(source->colorKey.a * 255.0) << 24) | ((uint32)(uint8)(int64)(source->colorKey.r * 255.0) << 16) |
	             ((uint32)(uint8)(int64)(source->colorKey.g * 255.0) << 8) | (uint32)(uint8)(int64)(source->colorKey.b * 255.0);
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
	int32 destinationPitch = destination->pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->pitch;
	int32 spanWidth = x1 - x0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->format->blitTables[source->format->index];

	if (!tables->channelTable[0]) {
		warning("Pixmap::blitCopy4to2(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const Color4 *master = &destination->api->neutralMasterColor;

	if (source->blitMode == 2 || source->blitMode == 3) {
		master = &source->masterColor;
	}

	const uint8 *tableB = (const uint8 *)tables->channelTable[2] - 512 * (int64)(master->b * -63.0);
	const uint8 *tableG = (const uint8 *)tables->channelTable[1] - 512 * (int64)(master->g * -63.0);
	const uint8 *tableR = (const uint8 *)tables->channelTable[0] - 512 * (int64)(master->r * -63.0);
	const uint8 *tableA = (const uint8 *)tables->channelTable[3] - 512 * (int64)(master->a * -63.0);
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
	int32 destinationPitch = destination->pitch;
	int32 spanHeight = y1 - y0;
	int32 sourcePitch = source->pitch;
	int32 spanWidth = x1 - x0;

	if (!sourcePixels || !destinationPixels) {
		return false;
	}

	if (x1 == x0 || !spanHeight) {
		return false;
	}

	BlitTables *tables = &destination->format->blitTables[source->format->index];

	if (!tables->channelTable[0]) {
		warning("Pixmap::blitColorKey4to2(): blit tables not built");
		return false;
	}

	int32 stepX = (int32)((uint32)(sourceX1 - sourceX0) << 16) / spanWidth;
	int32 stepY = (int32)((uint32)(sourceY1 - sourceY0) << 16) / spanHeight;
	const Color4 *master = &destination->api->neutralMasterColor;

	if (source->blitMode == 2 || source->blitMode == 3) {
		master = &source->masterColor;
	}

	const uint8 *tableB = (const uint8 *)tables->channelTable[2] - 512 * (int64)(master->b * -63.0);
	const uint8 *tableG = (const uint8 *)tables->channelTable[1] - 512 * (int64)(master->g * -63.0);
	const uint8 *tableR = (const uint8 *)tables->channelTable[0] - 512 * (int64)(master->r * -63.0);
	const uint8 *tableA = (const uint8 *)tables->channelTable[3] - 512 * (int64)(master->a * -63.0);
	uint32 key = ((uint32)(uint8)(int64)(source->colorKey.a * 255.0) << 24) | ((uint32)(uint8)(int64)(source->colorKey.r * 255.0) << 16) |
	             ((uint32)(uint8)(int64)(source->colorKey.g * 255.0) << 8) | (uint32)(uint8)(int64)(source->colorKey.b * 255.0);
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
	int32 sourcePitch = source->pitch;
	int32 spanWidth = x1 - x0;
	int32 spanHeight = y1 - y0;
	int32 destinationPitch = destination->pitch;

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
	int32 sourcePitch = source->pitch;
	int32 destinationPitch = destination->pitch;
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
	float keyColor[4] = { source->colorKey.r, source->colorKey.g, source->colorKey.b, source->colorKey.a };
	uint8 keyBytes[4] = { 0, 0, 0, 0 };
	source->format->format.packColor(keyBytes, keyColor);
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
	if (channelTable[0]) {
		return;
	}

	list->initColorTables();

	if (source->bytesPerPixel == 4 && destination->bytesPerPixel == 4) {
		channelTable[0] = list->multiplyTable;
		channelTable[1] = list->multiplyTable;
		channelTable[2] = list->multiplyTable;
		channelTable[3] = list->multiplyTable;
	}

	if (source->bytesPerPixel == 4 && destination->bytesPerPixel == 2) {
		uint8 *block = (uint8 *)malloc(0x20000);
		memset(block, 0, 0x20000);
		channelTable[0] = block;
		channelTable[1] = block + 0x8000;
		channelTable[3] = block + 0x18000;
		channelTable[2] = block + 0x10000;
		float maxRed = (float)((double)(1 << source->bitCount[0]) - 1.0);
		float maxGreen = (float)((double)(1 << source->bitCount[1]) - 1.0);
		float maxBlue = (float)((double)(1 << source->bitCount[2]) - 1.0);
		float maxAlpha = (float)((double)(1 << source->bitCount[3]) - 1.0);

		for (int32 level = 0; level < 64; level++) {
			int32 rowOffset = level << 8;

			for (int32 value = 0; value < 256; value++) {
				double scaled = (double)value * 0.0039215689;
				float channel = (float)scaled;
				float master = (float)((double)level * 0.015873017);
				float product = (float)(scaled * master);
				float red[4] = { product, 0.0f, 0.0f, 0.0f };
				float green[4] = { 0.0f, product, 0.0f, 0.0f };
				float blue[4] = { 0.0f, 0.0f, product, 0.0f };
				float alpha[4] = { 0.0f, 0.0f, 0.0f, product };
				destination->packColor((uint8 *)channelTable[0] + 2 * rowOffset + 2 * (int64)((double)channel * maxRed), red);
				destination->packColor((uint8 *)channelTable[1] + 2 * rowOffset + 2 * (int64)((double)channel * maxGreen), green);
				destination->packColor((uint8 *)channelTable[2] + 2 * rowOffset + 2 * (int64)((double)channel * maxBlue), blue);
				uint8 *alphaEntry = (uint8 *)channelTable[3] + 2 * rowOffset + 2 * (int64)((double)channel * maxAlpha);

				if (!(destination->flags & 1)) {
					destination->packColor(alphaEntry, alpha);
				} else {
					*alphaEntry = (uint8)destination->nearestPaletteIndex(alpha, 1000000.0f);
				}
			}
		}
	}
}

PixelFormatEntry *PixelFormatEntry::init(PixelFormatList *list, const PixelFormat *entryFormat, const char *formatName) {
	format.flags = 0;
	format.palette = nullptr;

	for (int i = 0; i < 8; i++) {
		blitTables[i].channelTable[3] = nullptr;
		blitTables[i].channelTable[2] = nullptr;
		blitTables[i].channelTable[1] = nullptr;
		blitTables[i].channelTable[0] = nullptr;
		blitTables[i].blitFunction = nullptr;
	}

	Common::strlcpy(name, formatName, sizeof(name));
	format = *entryFormat;
	index = list->entryCount;
	ListNode *node = new ListNode();
	node->key = name;
	node->value = this;
	node->prev = nullptr;
	node->next = nullptr;

	if (list->entryHead) {
		list->entryTail->next = node;
		node->next = nullptr;
		node->prev = list->entryTail;
		list->entryTail = node;
		list->entryCount++;
		return this;
	}

	list->entryHead = node;
	list->entryTail = node;
	node->next = nullptr;
	node->prev = nullptr;
	list->entryCount = 1;
	return this;
}

PixelFormatEntry *PixelFormatList::find(PixelFormat *format, Pixmap *pixmap) {
	ListNode *node = entryHead;

	while (node) {
		PixelFormatEntry *entry = static_cast<PixelFormatEntry *>(node->value);

		if (sameFormat(format, &entry->format)) {
			return entry;
		}

		node = node->next;
	}

	char formatName[56];
	Common::sprintf_s(formatName, "%d(%d),%d%d%d%d", format->bytesPerPixel, format->bitsPerPixel, format->bitCount[0], format->bitCount[1], format->bitCount[2], format->bitCount[3]);
	PixelFormatEntry *entry = new PixelFormatEntry();
	memset(entry, 0, sizeof(PixelFormatEntry));
	entry->init(this, format, formatName);
	entry->defaultBlitTable = pixmap->blitTable;
	selectBlitTable();
	return entry;
}

void PixelFormatList::selectBlitTable() {
	for (ListNode *outerNode = entryHead; outerNode; outerNode = outerNode->next) {
		PixelFormatEntry *outer = static_cast<PixelFormatEntry *>(outerNode->value);
		int slot = 0;

		for (ListNode *innerNode = entryHead; innerNode; innerNode = innerNode->next) {
			PixelFormatEntry *inner = static_cast<PixelFormatEntry *>(innerNode->value);

			if (slot >= 8) {
				warning("PixelFormatList::selectBlitTable(): more than eight pixel formats");
				break;
			}

			BlitTables *tables = &outer->blitTables[slot];

			if (inner->format.bytesPerPixel == 4) {
				if (outer->format.bytesPerPixel == 4) {
					tables->init(this, &inner->format, &outer->format);
					tables->blitFunction = blitTable4to4;
					slot++;
					continue;
				}

				if (outer->format.bytesPerPixel == 2) {
					tables->init(this, &inner->format, &outer->format);
					tables->blitFunction = blitTable4to2;
					slot++;
					continue;
				}
			}

			if (inner->format.bytesPerPixel == 2 && outer->format.bytesPerPixel == 2) {
				tables->init(this, &inner->format, &outer->format);
				tables->blitFunction = blitTable2to2;
				slot++;
			} else if (sameFormat(&outer->format, &inner->format)) {
				tables->init(this, &inner->format, &outer->format);
				tables->blitFunction = outer->defaultBlitTable;
				slot++;
			} else {
				tables->init(this, &inner->format, &outer->format);
				tables->blitFunction = blitTableConvert;
				slot++;
			}
		}
	}
}

int Pixmap::convertTo16Bit(Pixmap *destination) {
	uint8 *sourceRow = (uint8 *)getBuffer(0, -1);
	uint8 *destinationRow = (uint8 *)destination->getBuffer(0, -1);
	uint32 pairs = width >> 1;

	if (!sourceRow || !destinationRow) {
		warning("Pixmap::convertTo16Bit(): pixmap without pixel storage");
		return 0;
	}

	for (uint32 row = 0; row < height; row++) {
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

		destinationRow += destination->pitch;
		sourceRow += pitch;
	}

	destination->unlock(0, -1);
	return unlock(0, -1);
}

int Material::applyRenderStates(int mode, int b, int c) {
	static const int fillModeTable[3] = { 3, 2, 1 };
	RenderMaterial *renderMaterial = static_cast<RenderMaterial *>(this);
	RenderStateCache &cache = api->displayFramework.renderGlobals.stateCache;
	DisplayDevice *device = api->displayDevice;
	HwDevice *hardware = device->renderDevice;
	int result = mode;

	if (mode == -1) {
		if (cache.lastAppliedMaterial == this) {
			return result;
		}
	} else if (mode != 2) {
		return result;
	}

	cache.lastAppliedMaterial = this;
	hardware->setMaterial(renderMaterial->surfaceMaterial);
	hardware->setRenderState(kHwStateShadeMode, renderMaterial->shadeMode);
	int fill = fillModeTable[cache.lastAppliedMaterial->fillModeIndex];

	if (api->currentScene->flags & 0x200000) {
		fill = 2;
	}

	if (cache.lastFillMode != fill) {
		cache.lastFillMode = fill;
		hardware->setRenderState(kHwStateFillMode, fill);
	}

	if (flagsD & 2) {
		Texture *frame = texture;

		if (frame->subTextures) {
			frame = frame->subTextures->getFrameData();
		}

		cache.currentTextureFrameData = frame;
		hardware->setTexture(0, static_cast<HwTexture *>(frame->surface));
		hardware->setTextureStageState(0, kHwStageColorOp, frame->stageOps[0]);
		hardware->setTextureStageState(0, kHwStageColorArg1, frame->stageOps[1]);
		hardware->setTextureStageState(0, kHwStageColorArg2, frame->stageOps[2]);
		hardware->setTextureStageState(0, kHwStageAlphaOp, frame->stageOps[3]);
		hardware->setTextureStageState(0, kHwStageAlphaArg1, frame->stageOps[4]);
		hardware->setTextureStageState(0, kHwStageAlphaArg2, frame->stageOps[5]);
		hardware->setTextureStageState(0, kHwStageMagFilter, frame->magFilter);
		hardware->setTextureStageState(0, kHwStageMinFilter, frame->minFilter);

		if (frame->addressMode) {
			hardware->setTextureStageState(0, kHwStageAddress, frame->addressMode);
		} else {
			hardware->setTextureStageState(0, kHwStageAddress, 1);
			hardware->setRenderState(kMaterialStateWrapU, (flagsB >> 2) & 1);
			hardware->setRenderState(kMaterialStateWrapV, (flagsB >> 3) & 1);
		}

		hardware->setRenderState(kHwStateTexturePerspective, (frame->flags >> 10) & 1);

		if (frame->flags & 0x200) {
			hardware->setRenderState(kHwStateColorKeyEnable, 1);
		} else {
			hardware->setRenderState(kHwStateColorKeyEnable, 0);
		}
	} else {
		hardware->setTexture(0, nullptr);
	}

	hardware->setRenderState(kHwStateSrcBlend, renderMaterial->blendSrc);
	hardware->setRenderState(kHwStateDestBlend, renderMaterial->blendDst);
	hardware->setRenderState(kHwStateAlphaBlendEnable, renderMaterial->blendEnable);
	Texture *frame = cache.currentTextureFrameData;

	if (renderMaterial->blendEnable && frame) {
		if (frame->alphaCompare >= 0.0f) {
			hardware->setRenderState(kHwStateAlphaRef, (uint32)(int64)(frame->alphaCompare * 65536.0));
			hardware->setRenderState(kHwStateAlphaFunc, 7);
		}

		if (frame->alphaCompare >= 0.0f) {
			hardware->setRenderState(kHwStateAlphaTestEnable, 1);
		} else {
			hardware->setRenderState(kHwStateAlphaTestEnable, 0);
		}
	} else {
		hardware->setRenderState(kHwStateAlphaTestEnable, 0);
	}

	if (cache.zModeEnabled) {
		int zWrite = renderMaterial->zWrite;

		if (cache.lastZWriteState != zWrite) {
			int depthKind = 0;

			if (zWrite) {
				depthKind = device->depthKind;
			}

			hardware->setRenderState(kHwStateZWriteEnable, depthKind);
			cache.lastZWriteState = renderMaterial->zWrite;
		}
	}

	result = cache.zFuncEnabled;

	if (cache.zFuncEnabled) {
		result = renderMaterial->zFunc;

		if (cache.lastZFuncMode != result) {
			result = hardware->setRenderState(kHwStateZFunc, result != 0 ? 4 : 8);
			cache.lastZFuncMode = renderMaterial->zFunc;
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
	delete stream;

	if (!found) {
		return false;
	}

	if (format) {
		switch (imageFormat) {
		case 1:
			*format = api->pixelFormatIndexed8;
			break;

		case 2:
			*format = api->pixelFormatRgb565;
			break;

		case 3:
			*format = api->pixelFormatArgb32;
			break;

		default:
			break;
		}
	}

	return true;
}

void *ImageLoader::loadConverted(E3dApi *api, const char *path, int width, int height, PixelFormat *destinationFormat, void *block, int pitch) {
	PixelFormat sourceFormat;
	memset(&sourceFormat, 0, sizeof(sourceFormat));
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

	int rowBytes = width * target->bytesPerPixel;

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

	if (stream) {
		loaded = ImageFile::loadJgf(stream, &imageWidth, &imageHeight, decoded);
		delete stream;
	}

	if (!loaded) {
		if (!block) {
			free(output);
		}

		return nullptr;
	}

	if (!target->palette && (target->flags & 1) && sourceFormat.palette) {
		target->palette = (float *)malloc(16 * (1 << target->bitsPerPixel));

		if (target->palette) {
			memset(target->palette, 0, 16 * (1 << target->bitsPerPixel));
			memcpy(target->palette, sourceFormat.palette, 16 * (1 << target->bitsPerPixel));
		}
	}

	char *result = api->pixelFormats.convert((uint8 *)decoded.getPixels(), imageWidth, imageHeight, &sourceFormat, 0, (char *)output, width, height, target, rowBytes, 0);
	decoded.free();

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
	memset(&outputFormat, 0, sizeof(outputFormat));

	if (bits == 32) {
		outputFormat = api->pixelFormatArgb32;
	} else if (bits == 24) {
		outputFormat = api->pixelFormatRgb24;
	} else {
		warning("ImageLoader::saveTga(): unsupported bit depth %d", bits);
		return false;
	}

	Common::DumpFile file;

	if (!file.open(Common::Path(path))) {
		return false;
	}

	if (!pitch) {
		pitch = width * sourceFormat->bytesPerPixel;
	}

	uint32 outputBytes = outputFormat.bytesPerPixel;
	uint8 *output = (uint8 *)malloc(height * width * outputBytes);
	uint8 *outRow = output;
	const uint8 *inRow = pixels;
	float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	for (int row = 0; row < height; row++) {
		for (int column = 0; column < width; column++) {
			const uint8 *in = inRow + column * sourceFormat->bytesPerPixel;
			uint8 *out = outRow + column * outputBytes;
			uint8 pixel[4] = { 0, 0, 0, 0 };

			for (uint32 i = 0; i < sourceFormat->bytesPerPixel && i < 4; i++) {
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
		api->debugLog.fatalError("Error writing tga header");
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
