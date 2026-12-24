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

#include "common/array.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/g_mouse_painter.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_screen_box.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/g_texture.h"
#include "gk3/graphics/hw_renderer/hw_device.h"
#include "gk3/graphics/hw_renderer/hw_device_info.h"
#include "gk3/graphics/hw_renderer/hw_texture.h"
#include "gk3/graphics/image_reader.h"
#include "gk3/graphics/image_reader_proxy.h"
#include "gk3/graphics/image_writer_proxy.h"
#include "gk3/graphics/mul_reader.h"
#include "gk3/graphics/mul_reader_v1.h"
#include "gk3/graphics/mul_reader_v2.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/surface_blend_processor.h"
#include "gk3/graphics/surface_tint_processor.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

static const uint32 kEngineFlagResources = 0x40000;
static const uint32 kEngineFlagTrackLocks = 0x4000000;
static const uint32 kEngineFlagMouseTicks = 0x4000;

static const char *const kSurfaceFormatNames[8] = { "SCREEN", "TEXTURE", "ATEXTURE", "565", "1555", "4444", "SHADOW", "LMAP" };

static const int32 kMaxTextureSizeTable[9] = { 64, 64, 128, 64, 128, 256, 0, 0, 0 };

GSurface::GSurface(bool systemMemory) : _flags(0), _format(0), _colorKeyPixel(0), _solidPixel(0xFFFF), _pixels(nullptr), _ownsPixels(false), _lockedBits(nullptr), _lockCount(0), _size(0, 0), _requestedSize(0, 0), _pitch(0), _mipMapCount(1), _mipPixels(nullptr), _modified(false), _writeLocked(false), _alphaPlane(nullptr), _alphaPitch(0), _alphaClampWarned(false) {
	if (systemMemory)
		_flags = 0x30;
}

GSurface::~GSurface() {
	release();
}

void *GSurface::operator new(size_t size) {
	return Gk3Engine::allocateCounted(size);
}

void GSurface::operator delete(void *block) {
	Gk3Engine::freeCounted(block);
}

uint32 GSurface::adjustTextureSize(Point *size) {
	if (g_engine->isHardwareRenderer()) {
		const HwDeviceInfo *deviceInfo = g_engine->getHwDeviceInfo();
		if (deviceInfo->caps.squareTexturesOnly) {
			int32 side = 1;
			int32 area = size->x * size->y;

			for (int32 squared = 1; squared < area; side *= 2)
				squared *= 4;

			size->x = side;
			size->y = side;
		}

		if (size->x < deviceInfo->caps.minTextureWidth)
			size->x = deviceInfo->caps.minTextureWidth;

		if (size->y < deviceInfo->caps.minTextureHeight)
			size->y = deviceInfo->caps.minTextureHeight;

		if (deviceInfo->caps.maxTextureWidth > 0 && size->x > deviceInfo->caps.maxTextureWidth)
			size->x = deviceInfo->caps.maxTextureWidth;

		if (deviceInfo->caps.maxTextureHeight > 0 && size->y > deviceInfo->caps.maxTextureHeight)
			size->y = deviceInfo->caps.maxTextureHeight;
	}

	int32 width = size->x;
	uint32 result;

	if (width) {
		if (((width - 1) & width) != 0) {
			uint32 bit = 0;

			for (uint32 value = (uint32)width; value > 1; value >>= 1)
				bit++;

			width = 2 << bit;
		}
	} else {
		width = 1;
	}

	result = size->y;
	size->x = width;

	if (result) {
		if (((result - 1) & result) != 0) {
			uint32 bit = 0;

			for (uint32 value = result; value > 1; value >>= 1)
				bit++;

			result = bit;
			size->y = 2 << result;
		} else {
			size->y = result;
		}
	} else {
		result = 1;
		size->y = 1;
	}

	return result;
}

const char *GSurface::getFormatName(uint32 format) {
	if (format >= 8)
		return "Unknown";

	return kSurfaceFormatNames[format];
}

int32 GSurface::addUsedMemory(int32 pixels) {
	g_engine->addSurfaceMemoryUsed(2 * pixels);
	return pixels;
}

int32 GSurface::removeUsedMemory(int32 pixels) {
	g_engine->addSurfaceMemoryUsed(-2 * pixels);
	return -pixels;
}

void GSurface::release() {
	while (_lockCount != 0)
		unlock();

	if (_pixels) {
		if ((_flags & kFlagNotCounted) == 0)
			removeUsedMemory(_size.x * _size.y);

		if (_ownsPixels)
			delete[] _pixels;

		_pixels = nullptr;
		_ownsPixels = false;
	}

	delete[] _mipPixels;
	_mipPixels = nullptr;
	_mipMapCount = 0;
	_alphaPlane = nullptr;
	_alphaPitch = 0;
}

void GSurface::setAlphaPlane(byte *plane, int32 pitch) {
	_alphaPlane = plane;
	_alphaPitch = plane ? pitch : 0;
	_alphaClampWarned = false;
}

void GSurface::warnAlphaClamp(const char *reason) {
	if (_alphaClampWarned)
		return;

	_alphaClampWarned = true;
	warning("GSurface::warnAlphaClamp(): %s, the alpha plane path clamps it", reason);
}

int32 GSurface::create(int32 width, int32 height, int format, int flags, int mode) {
	release();

	_requestedSize.x = width;
	_requestedSize.y = height;
	_format = format;

	switch (format) {
	case kFormatScreen:
		if ((g_engine->getDisplayFlags() & 0x10) != 0)
			_format = kFormat565;

		break;
	case kFormatTexture:
		if (!g_engine->isHardwareRenderer() || (g_engine->getDisplayFlags() & 0x20) != 0 || g_engine->isSoftwareRenderer())
			_format = kFormat565;

		break;
	case kFormatShadow:
	case kFormatLightMap:
		if (g_engine->isHardwareRenderer()) {
			_format = kFormatTexture;

			if ((g_engine->getDisplayFlags() & 0x20) != 0)
				_format = kFormat565;

			if (g_engine->getHwDeviceInfo()->caps.mustBlendAlpha && width > 1 && height > 1)
				_format = kFormat4444;
		} else {
			_format = kFormat565;
		}

		break;
	default:
		break;
	}

	if (width == 1 && height == 1) {
		_flags |= kFlagSolid;
		_size.x = 1;
		_size.y = 1;
		_pitch = 1;
		return 1;
	}

	if ((flags & 1) != 0) {
		Point textureSize(width, height);

		adjustTextureSize(&textureSize);
		width = textureSize.x;
		height = textureSize.y;

		if (g_engine->isHardwareRenderer()) {
			int32 tableIndex = 3 * g_engine->getRenderOptions()->getSurfaceQuality() + mode;
			if (tableIndex < 0 || tableIndex >= 9) {
				warning("GSurface::create(): texture size table index %d is out of range", tableIndex);
			} else if (kMaxTextureSizeTable[tableIndex]) {
				int32 maxSize = kMaxTextureSizeTable[tableIndex];

				if (width > maxSize)
					width = maxSize;

				if (height > maxSize)
					height = maxSize;
			}
		}
	}

	if (width <= 0 || height <= 0) {
		warning("GSurface::create(): invalid surface size %dx%d", width, height);
		return 0;
	}

	bool hardwareTexture = g_engine->isHardwareRenderer() && (flags & 1) != 0;
	bool mipChain = hardwareTexture && g_engine->getHwDeviceInfo()->caps.mipMappingSupported && (flags & 2) != 0;
	int32 rowCount = height;

	if (mipChain)
		rowCount++;

	_size.x = width;
	_size.y = height;
	_pitch = (2 * width + 3) & ~3;
	_pixels = new byte[_pitch * rowCount];
	_ownsPixels = true;
	memset(_pixels, 0, _pitch * rowCount);
	_mipMapCount = 0;
	_modified = true;

	if (hardwareTexture)
		_flags |= kFlagTexture;

	if (mipChain)
		allocMipChain();

	return addUsedMemory(_size.x * _size.y);
}

void GSurface::allocMipChain() {
	int32 levelCount = 1;
	int32 levelWidth = _size.x;
	int32 levelHeight = _size.y;
	int32 totalSize = 0;

	while (levelWidth > 1 || levelHeight > 1) {
		levelWidth = MAX<int32>(levelWidth >> 1, 1);
		levelHeight = MAX<int32>(levelHeight >> 1, 1);
		totalSize += ((2 * levelWidth + 3) & ~3) * (levelHeight + 1);
		levelCount++;
	}

	_mipPixels = new byte[totalSize];
	memset(_mipPixels, 0, totalSize);
	_mipMapCount = levelCount;
}

byte *GSurface::getMipBits(int32 level, Point *size, int32 *pitch) {
	if (level == 0) {
		*size = _size;
		*pitch = _pitch;
		return _pixels;
	}

	if (level < 0 || level >= _mipMapCount || !_mipPixels) {
		warning("GSurface::getMipBits(): the surface has no mip level %d", level);
		return nullptr;
	}

	int32 offset = 0;
	int32 levelWidth = _size.x;
	int32 levelHeight = _size.y;
	int32 levelPitch = 0;

	for (int32 current = 1; current <= level; current++) {
		offset += levelPitch * (levelHeight + 1);
		levelWidth = MAX<int32>(levelWidth >> 1, 1);
		levelHeight = MAX<int32>(levelHeight >> 1, 1);
		levelPitch = (2 * levelWidth + 3) & ~3;
	}

	size->x = levelWidth;
	size->y = levelHeight;
	*pitch = levelPitch;
	return _mipPixels + offset;
}

bool GSurface::takeModified() {
	bool modified = _modified;

	_modified = false;
	return modified;
}

int32 GSurface::attach(byte *pixels, int32 width, int32 height, int32 pitch) {
	release();

	_pixels = pixels;
	_ownsPixels = false;
	_requestedSize.x = width;
	_size.x = width;
	_requestedSize.y = height;
	_size.y = height;
	_pitch = pitch;
	_format = kFormat565;
	_flags |= kFlagNotCounted | kFlagAttached;
	return (int32)_flags;
}

void GSurface::loadBitmap(const char *name, int format, int flags, int mode) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	Common::String fileName = Common::String(name) + ".bmp";
	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, fileName.c_str(), 1);

	if (!file) {
		g_engine->reportMissingResource("bitmap", fileName.c_str());
		fileName = "default.bmp";
		file = *fileMgr->open(&handleStorage, fileName.c_str(), 1);

		if (!file)
			error("Error opening %s", fileName.c_str());
	}

	loadBitmapFromHandle(file, fileName.c_str(), format, flags, mode);

	if (file)
		fileMgr->close(file);
}

bool GSurface::loadBitmapIfExists(const char *name, int format, int flags, int mode) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	Common::String fileName = Common::String(name) + ".bmp";
	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, fileName.c_str(), 1);

	if (!file)
		return false;

	loadBitmapFromHandle(file, fileName.c_str(), format, flags, mode);
	fileMgr->close(file);
	return true;
}

void GSurface::loadBitmapFromHandle(int file, const char *name, int format, int flags, int mode) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int viewStorage = 0;
	int view = *fileMgr->createView(&viewStorage, file, 0, -1);
	uint32 size = fileMgr->getViewSize(view);
	const byte *data = (const byte *)fileMgr->getViewPointer(view, nullptr);

	if (!data)
		error("Error opening %s", name);

	{
		ImageReaderProxy reader(data, size, name);

		loadFromReader(&reader, name, format, flags, mode);
	}

	if (view)
		fileMgr->closeView(view);
}

bool GSurface::isKeyColor(const byte *pixel) {
	return (pixel[0] & 0xF8) == 0xF8 && (pixel[1] & 0xF8) == 0 && (pixel[2] & 0xF8) == 0xF8;
}

void GSurface::loadFromReader(ImageReader *reader, const char *name, int format, int flags, int mode) {
	release();

	int32 width = reader->getWidth();
	int32 height = reader->getHeight();
	bool textureFlag = (flags & 1) != 0;

	if (textureFlag && (!width || ((width - 1) & width) != 0 || !height || ((height - 1) & height) != 0))
		warning("GSurface::loadFromReader(): Texture %s has invalid size %ix%i (not power of 2). Please fix this horrible problem.", name, width, height);

	byte *rowBuffer = new byte[(3 * width + 3) & ~3];
	const byte *row = reader->readRow(rowBuffer);
	uint32 color = 0xF800F8;

	_flags &= ~kFlagTransparent;

	if (isKeyColor(row)) {
		_flags |= kFlagTransparent | kFlagColorKey;

		if (g_engine->isHardwareRenderer() && textureFlag && width > 1) {
			if (isKeyColor(row + 3))
				color = 0;
			else
				color = (uint32)row[5] | ((uint32)row[4] << 8) | ((uint32)row[3] << 16);
		}
	}

	int createFormat = format;

	if ((_flags & kFlagTransparent) != 0 && format == kFormatTexture && g_engine->isHardwareRenderer() && textureFlag) {
		if (!g_engine->getHwDeviceInfo()->caps.forceColorKey) {
			createFormat = kFormat1555;
			_flags &= ~kFlagColorKey;
		}

		flags &= ~2;
	}

	create(width, height, createFormat, flags, mode);

	if (!_pixels && (_flags & kFlagSolid) == 0) {
		delete[] rowBuffer;
		return;
	}

	bool needsTemporary = width != _size.x || height != _size.y;
	byte *destination;
	int32 destinationPitch;

	if (!needsTemporary) {
		destinationPitch = _pitch;
		destination = (byte *)lock(2);
	} else {
		destination = new byte[2 * width * height];
		destinationPitch = 2 * width;
	}

	byte *firstPixel = destination;

	if (_format == kFormat565) {
		uint32 keyPixel = ((color & 0xF8) << 8) | ((color >> 19) & 0x1F) | ((color >> 5) & 0x7E0);

		for (int32 y = 0; y < height; y++) {
			if (y > 0)
				row = reader->readRow(rowBuffer);

			uint16 *out = (uint16 *)(destination + y * destinationPitch);

			for (int32 x = 0; x < width; x++) {
				const byte *pixel = row + 3 * x;

				if (isKeyColor(pixel)) {
					*out = (uint16)keyPixel;
				} else {
					uint32 red = pixel[2] >> 3;
					uint32 green = pixel[1] >> 2;
					uint32 blue = pixel[0] >> 3;

					if (red < 0x1F)
						red += (pixel[2] >> 2) & 1;

					if (green < 0x3F)
						green += (pixel[1] >> 1) & 1;

					if (blue < 0x1F)
						blue += (pixel[0] >> 2) & 1;

					*out = (uint16)(blue | ((green | (red << 6)) << 5));
				}

				out++;
			}
		}
	} else if (_format == kFormatScreen || _format == kFormatTexture) {
		const PixelFormatInfo *info = Gk3Engine::getPixelFormat(_format);
		uint32 keyPixel = ((color & 0xFF) >> info->red.loss << info->red.shift) | ((color & 0xFF00) >> (info->green.loss + 8) << info->green.shift) | ((color & 0xFF0000) >> (info->blue.loss + 16) << info->blue.shift);

		for (int32 y = 0; y < height; y++) {
			if (y > 0)
				row = reader->readRow(rowBuffer);

			uint16 *out = (uint16 *)(destination + y * destinationPitch);

			for (int32 x = 0; x < width; x++) {
				const byte *pixel = row + 3 * x;

				if (isKeyColor(pixel))
					*out = (uint16)keyPixel;
				else
					*out = (uint16)((pixel[2] >> info->red.loss << info->red.shift) | (pixel[1] >> info->green.loss << info->green.shift) | (pixel[0] >> info->blue.loss << info->blue.shift));

				out++;
			}
		}
	} else if (_format == kFormat1555) {
		uint32 keyPixel = ((color & 0xF8) << 7) | ((color >> 16) & 0x8000) | ((color >> 19) & 0x1F) | ((color >> 6) & 0x3E0);

		for (int32 y = 0; y < height; y++) {
			if (y > 0)
				row = reader->readRow(rowBuffer);

			uint16 *out = (uint16 *)(destination + y * destinationPitch);

			for (int32 x = 0; x < width; x++) {
				const byte *pixel = row + 3 * x;

				if (isKeyColor(pixel)) {
					*out = (uint16)keyPixel;
				} else {
					uint32 red = pixel[2];
					uint32 green = pixel[1];
					uint32 blue = pixel[0];

					if (red < 0xF8)
						red += 4;

					if (green < 0xF8)
						green += 4;

					if (blue < 0xF8)
						blue += 4;

					*out = (uint16)(0x8000 | ((red & 0xF8) << 7) | ((green & 0xF8) << 2) | (blue >> 3));
				}

				out++;
			}
		}
	} else if (_format == kFormat4444) {
		for (int32 y = 0; y < height; y++) {
			if (y > 0)
				row = reader->readRow(rowBuffer);

			uint16 *out = (uint16 *)(destination + y * destinationPitch);

			for (int32 x = 0; x < width; x++) {
				const byte *pixel = row + 3 * x;

				*out = convertRgb444ToArgb4444((pixel[0] >> 4) | (((pixel[1] >> 4) | ((pixel[2] >> 4) << 4)) << 4));
				out++;
			}
		}
	} else {
		warning("GSurface::loadFromReader(): format %s is not supported", getFormatName(_format));
	}

	if ((_flags & kFlagTransparent) != 0 && (flags & 1) != 0 && (_flags & kFlagSolid) == 0)
		((uint16 *)firstPixel)[1] = ((uint16 *)firstPixel)[0];

	delete[] rowBuffer;

	if (needsTemporary) {
		uint16 *target = (uint16 *)lock(2);

		if (2 * _size.x == width && 2 * _size.y == height) {
			Point sourceSize(width, height);

			Gk3Engine::halveImage16(target, &_size, _pitch, (const uint16 *)destination, &sourceSize, destinationPitch, _format);
		} else {
			int32 stepX = (int32)(((int64)width << 16) / _size.x);
			int32 stepY = (int32)(((int64)height << 16) / _size.y);
			int32 sourceY = 0;
			byte *targetRow = (byte *)target;

			for (int32 y = 0; y < _size.y; y++) {
				uint16 *out = (uint16 *)targetRow;
				const uint16 *in = (const uint16 *)(destination + destinationPitch * (sourceY >> 16));
				int32 sourceX = 0;

				for (int32 x = 0; x < _size.x; x++) {
					*out = in[sourceX >> 16];
					out++;
					sourceX += stepX;
				}

				targetRow += _pitch;
				sourceY += stepY;
			}
		}

		unlock();
		delete[] destination;
	} else {
		unlock();
	}

	if ((_flags & kFlagColorKey) != 0)
		setColorKey(color);
}

void *GSurface::lock(int mode) {
	int previousCount = _lockCount;

	_lockCount++;

	if (previousCount == 0) {
		if ((_flags & kFlagSolid) != 0)
			_lockedBits = &_solidPixel;
		else
			_lockedBits = _pixels;
	}

	if (!_lockedBits)
		warning("GSurface::lock(): the surface has no pixels");

	if (mode != 1) {
		_modified = true;
		_writeLocked = true;
	}

	return _lockedBits;
}

void GSurface::unlock() {
	if (_lockCount <= 0) {
		warning("GSurface::unlock(): the surface is not locked");
		return;
	}

	_lockCount--;

	if (_lockCount == 0) {
		if (_writeLocked)
			_modified = true;

		_writeLocked = false;
		_lockedBits = nullptr;
	}
}

bool GSurface::canLock(int mode) {
	if ((_flags & kFlagSolid) != 0)
		return true;

	if (!_pixels) {
		warning("GSurface::canLock(): the surface has no pixels");
		return false;
	}

	return true;
}

bool GSurface::blit(GSurface *source, int32 destinationX, int32 destinationY, const Rect *clipRect, const BlitFx *fx) {
	Rect destinationBounds(0, 0, _size.x, _size.y);
	Rect sourceBounds(0, 0, source->_size.x, source->_size.y);
	Rect sourceRect;

	if (clipRect) {
		sourceRect.intersection(clipRect, &sourceBounds);
		destinationX += sourceRect.left - clipRect->left;
		destinationY += sourceRect.top - clipRect->top;
	} else {
		sourceRect = sourceBounds;
	}

	if (sourceRect.left >= sourceRect.right || sourceRect.top >= sourceRect.bottom)
		return true;

	Rect unclipped(0, 0, sourceRect.right - sourceRect.left, sourceRect.bottom - sourceRect.top);
	Rect destinationRect;

	unclipped.offset(destinationX, destinationY);
	destinationRect.intersection(&unclipped, &destinationBounds);

	if (destinationRect.left >= destinationRect.right || destinationRect.top >= destinationRect.bottom)
		return true;

	sourceRect.left += destinationRect.left - unclipped.left;
	sourceRect.top += destinationRect.top - unclipped.top;
	sourceRect.right += destinationRect.right - unclipped.right;
	sourceRect.bottom += destinationRect.bottom - unclipped.bottom;

	if (!fx || !fx->function)
		return blitRects(source, &destinationRect, &sourceRect);

	if (source->canLock(0xFFFF) && canLock(0xFFFF)) {
		Point sourceOrigin(sourceRect.left, sourceRect.top);
		SurfaceBlendProcessor processor(this, source, &destinationRect, &sourceOrigin, fx);

		processor.process();
		return true;
	}

	return blitRects(source, &destinationRect, &sourceRect);
}

bool GSurface::blitRects(GSurface *source, const Rect *destinationRect, const Rect *sourceRect) {
	if ((_flags & kFlagSolid) != 0 || (source->_flags & kFlagSolid) != 0) {
		uint16 pixel = ((uint16 *)source->lock(1))[sourceRect->left + sourceRect->top * (source->_pitch >> 1)];

		source->unlock();
		((uint16 *)lock(2))[destinationRect->left + destinationRect->top * (_pitch >> 1)] = pixel;
		unlock();

		if (_alphaPlane && (_flags & kFlagSolid) == 0)
			_alphaPlane[destinationRect->left + destinationRect->top * _alphaPitch] = 255;

		return true;
	}

	return copyPixels(destinationRect, source, sourceRect, (source->_flags & kFlagTransparent) != 0);
}

bool GSurface::stretchBlit(GSurface *source, const Rect *destinationRect, const Rect *sourceRect) {
	if (destinationRect->right - destinationRect->left == sourceRect->right - sourceRect->left && destinationRect->bottom - destinationRect->top == sourceRect->bottom - sourceRect->top)
		return blitRects(source, destinationRect, sourceRect);

	return copyPixels(destinationRect, source, sourceRect, (source->_flags & kFlagTransparent) != 0);
}

bool GSurface::copyPixels(const Rect *destinationRect, GSurface *source, const Rect *sourceRect, bool useColorKey) {
	int32 destinationWidth = destinationRect->right - destinationRect->left;
	int32 destinationHeight = destinationRect->bottom - destinationRect->top;
	int32 sourceWidth = sourceRect->right - sourceRect->left;
	int32 sourceHeight = sourceRect->bottom - sourceRect->top;

	if (destinationWidth <= 0 || destinationHeight <= 0 || sourceWidth <= 0 || sourceHeight <= 0 || destinationRect->left < 0 || destinationRect->top < 0 || destinationRect->right > _size.x || destinationRect->bottom > _size.y || sourceRect->left < 0 || sourceRect->top < 0 || sourceRect->right > source->_size.x || sourceRect->bottom > source->_size.y) {
		warning("GSurface::copyPixels(): invalid rectangle");
		return true;
	}

	if (!_pixels || !source->_pixels) {
		warning("GSurface::copyPixels(): the surface has no pixels");
		return true;
	}

	if (useColorKey && (source->_flags & kFlagColorKey) == 0) {
		warning("GSurface::copyPixels(): the source surface has no color key");
		useColorKey = false;
	}

	_modified = true;

	if (_alphaPlane)
		return copyPixelsWithAlpha(destinationRect, source, sourceRect, useColorKey);

	uint16 key = source->_colorKeyPixel;
	bool overlapping = _pixels == source->_pixels;

	if (destinationWidth == sourceWidth && destinationHeight == sourceHeight) {
		int32 firstRow = 0;
		int32 endRow = destinationHeight;
		int32 rowStep = 1;

		if (overlapping && destinationRect->top > sourceRect->top) {
			firstRow = destinationHeight - 1;
			endRow = -1;
			rowStep = -1;
		}

		for (int32 y = firstRow; y != endRow; y += rowStep) {
			const uint16 *in = (const uint16 *)(source->_pixels + (sourceRect->top + y) * source->_pitch) + sourceRect->left;
			uint16 *out = (uint16 *)(_pixels + (destinationRect->top + y) * _pitch) + destinationRect->left;

			if (!useColorKey) {
				memmove(out, in, 2 * destinationWidth);
			} else if (overlapping && out > in) {
				for (int32 x = destinationWidth - 1; x >= 0; x--) {
					if (in[x] != key)
						out[x] = in[x];
				}
			} else {
				for (int32 x = 0; x < destinationWidth; x++) {
					if (in[x] != key)
						out[x] = in[x];
				}
			}
		}

		return true;
	}

	Common::Array<byte> copy;
	const byte *sourceBase = source->_pixels + sourceRect->top * source->_pitch + 2 * sourceRect->left;
	int32 sourcePitch = source->_pitch;

	if (overlapping) {
		copy.resize(2 * sourceWidth * sourceHeight);

		for (int32 y = 0; y < sourceHeight; y++)
			memcpy(&copy[2 * sourceWidth * y], sourceBase + y * sourcePitch, 2 * sourceWidth);

		sourceBase = &copy[0];
		sourcePitch = 2 * sourceWidth;
	}

	int32 stepX = (int32)(((int64)sourceWidth << 16) / destinationWidth);
	int32 stepY = (int32)(((int64)sourceHeight << 16) / destinationHeight);
	int32 sourceY = 0;

	for (int32 y = 0; y < destinationHeight; y++) {
		const uint16 *in = (const uint16 *)(sourceBase + (sourceY >> 16) * sourcePitch);
		uint16 *out = (uint16 *)(_pixels + (destinationRect->top + y) * _pitch) + destinationRect->left;
		int32 sourceX = 0;

		for (int32 x = 0; x < destinationWidth; x++) {
			uint16 pixel = in[sourceX >> 16];

			if (!useColorKey || pixel != key)
				out[x] = pixel;

			sourceX += stepX;
		}

		sourceY += stepY;
	}

	return true;
}

bool GSurface::copyPixelsWithAlpha(const Rect *destinationRect, GSurface *source, const Rect *sourceRect, bool useColorKey) {
	int32 destinationWidth = destinationRect->right - destinationRect->left;
	int32 destinationHeight = destinationRect->bottom - destinationRect->top;
	int32 sourceWidth = sourceRect->right - sourceRect->left;
	int32 sourceHeight = sourceRect->bottom - sourceRect->top;
	uint16 key = source->_colorKeyPixel;
	bool overlapping = _pixels == source->_pixels;
	bool sourceHasAlpha = source->_alphaPlane != nullptr && (source->_flags & kFlagSolid) == 0;

	if (destinationWidth == sourceWidth && destinationHeight == sourceHeight) {
		int32 firstRow = 0;
		int32 endRow = destinationHeight;
		int32 rowStep = 1;

		if (overlapping && destinationRect->top > sourceRect->top) {
			firstRow = destinationHeight - 1;
			endRow = -1;
			rowStep = -1;
		}

		for (int32 y = firstRow; y != endRow; y += rowStep) {
			const uint16 *in = (const uint16 *)(source->_pixels + (sourceRect->top + y) * source->_pitch) + sourceRect->left;
			uint16 *out = (uint16 *)(_pixels + (destinationRect->top + y) * _pitch) + destinationRect->left;
			const byte *alphaIn = nullptr;
			byte *alphaOut = _alphaPlane + (destinationRect->top + y) * _alphaPitch + destinationRect->left;

			if (sourceHasAlpha)
				alphaIn = source->_alphaPlane + (sourceRect->top + y) * source->_alphaPitch + sourceRect->left;

			if (!useColorKey) {
				memmove(out, in, 2 * destinationWidth);

				if (alphaIn)
					memmove(alphaOut, alphaIn, destinationWidth);
				else
					memset(alphaOut, 255, destinationWidth);
			} else if (overlapping && out > in) {
				for (int32 x = destinationWidth - 1; x >= 0; x--) {
					if (in[x] != key) {
						out[x] = in[x];
						alphaOut[x] = alphaIn ? alphaIn[x] : 255;
					}
				}
			} else {
				for (int32 x = 0; x < destinationWidth; x++) {
					if (in[x] != key) {
						out[x] = in[x];
						alphaOut[x] = alphaIn ? alphaIn[x] : 255;
					}
				}
			}
		}

		return true;
	}

	Common::Array<byte> copy;
	Common::Array<byte> alphaCopy;
	const byte *sourceBase = source->_pixels + sourceRect->top * source->_pitch + 2 * sourceRect->left;
	int32 sourcePitch = source->_pitch;
	const byte *alphaBase = nullptr;
	int32 alphaPitch = 0;

	if (sourceHasAlpha) {
		alphaBase = source->_alphaPlane + sourceRect->top * source->_alphaPitch + sourceRect->left;
		alphaPitch = source->_alphaPitch;
	}

	if (overlapping) {
		copy.resize(2 * sourceWidth * sourceHeight);

		for (int32 y = 0; y < sourceHeight; y++)
			memcpy(&copy[2 * sourceWidth * y], sourceBase + y * sourcePitch, 2 * sourceWidth);

		sourceBase = &copy[0];
		sourcePitch = 2 * sourceWidth;

		if (alphaBase) {
			alphaCopy.resize(sourceWidth * sourceHeight);

			for (int32 y = 0; y < sourceHeight; y++)
				memcpy(&alphaCopy[sourceWidth * y], alphaBase + y * alphaPitch, sourceWidth);

			alphaBase = &alphaCopy[0];
			alphaPitch = sourceWidth;
		}
	}

	int32 stepX = (int32)(((int64)sourceWidth << 16) / destinationWidth);
	int32 stepY = (int32)(((int64)sourceHeight << 16) / destinationHeight);
	int32 sourceY = 0;

	for (int32 y = 0; y < destinationHeight; y++) {
		const uint16 *in = (const uint16 *)(sourceBase + (sourceY >> 16) * sourcePitch);
		uint16 *out = (uint16 *)(_pixels + (destinationRect->top + y) * _pitch) + destinationRect->left;
		byte *alphaOut = _alphaPlane + (destinationRect->top + y) * _alphaPitch + destinationRect->left;
		const byte *alphaIn = alphaBase ? alphaBase + (sourceY >> 16) * alphaPitch : nullptr;
		int32 sourceX = 0;

		for (int32 x = 0; x < destinationWidth; x++) {
			uint16 pixel = in[sourceX >> 16];

			if (!useColorKey || pixel != key) {
				out[x] = pixel;
				alphaOut[x] = alphaIn ? alphaIn[sourceX >> 16] : 255;
			}

			sourceX += stepX;
		}

		sourceY += stepY;
	}

	return true;
}

void GSurface::setTransparent(int transparent) {
	if (transparent)
		_flags |= kFlagTransparent;
	else
		_flags &= ~kFlagTransparent;
}

void GSurface::setTextureFlag(int set) {
	if (set)
		_flags |= kFlagTexture;
	else
		_flags &= ~kFlagTexture;
}

uint32 GSurface::packColor(uint32 color) {
	const PixelFormatInfo *format = Gk3Engine::getPixelFormat(_format);
	return ((color & 0xFF) >> format->red.loss << format->red.shift) | ((color & 0xFF000000) >> (format->alpha.loss + 16) << format->alpha.shift) | ((color & 0xFF00) >> (format->green.loss + 8) << format->green.shift) | ((color & 0xFF0000) >> (format->blue.loss + 16) << format->blue.shift);
}

uint32 GSurface::unpackPixel(const PixelFormatInfo *format, uint32 pixel) {
	return ((pixel >> format->alpha.shift << ((format->alpha.loss + 24) & 31)) & 0xFF000000) | (byte)(pixel >> format->red.shift << format->red.loss) | ((pixel >> format->green.shift << (format->green.loss + 8)) & 0xFF00) | ((pixel >> format->blue.shift << (format->blue.loss + 16)) & 0xFF0000);
}

uint32 GSurface::pixelToColorRef(uint32 pixel) {
	return unpackPixel(Gk3Engine::getPixelFormat(_format), pixel);
}

void GSurface::setColorKey(uint32 color) {
	if (_format == kFormat1555)
		return;

	_colorKeyPixel = (uint16)packColor(color);

	if ((_flags & kFlagSolid) == 0)
		_flags |= kFlagColorKey;
}

uint32 GSurface::getColorKey() {
	return unpackPixel(Gk3Engine::getPixelFormat(_format), _colorKeyPixel);
}

uint32 GSurface::getPixel(int32 x, int32 y) {
	if (x < 0 || y < 0 || x >= _size.x || y >= _size.y)
		return 0;

	uint16 pixel = ((uint16 *)lock(1))[x + y * (_pitch >> 1)];

	unlock();
	return unpackPixel(Gk3Engine::getPixelFormat(_format), pixel);
}

uint32 GSurface::getSolidColor() {
	return unpackPixel(Gk3Engine::getPixelFormat(_format), _solidPixel);
}

int GSurface::isTransparentAt(int32 x, int32 y) {
	if (x < 0 || y < 0 || x >= _size.x || y >= _size.y)
		return 1;

	if ((_flags & kFlagTransparent) == 0)
		return 0;

	uint16 pixel = ((uint16 *)lock(1))[x + y * (_pitch >> 1)];

	unlock();

	if ((_flags & kFlagColorKey) != 0)
		return pixel == _colorKeyPixel;

	return (pixel & Gk3Engine::getPixelFormat(_format)->alpha.mask) == 0;
}

void GSurface::putTextPixel(int32 x, int32 y, uint32 pixel) {
	if (!_pixels || x < 0 || y < 0 || x >= _size.x || y >= _size.y)
		return;

	((uint16 *)(_pixels + y * _pitch))[x] = (uint16)pixel;

	if (_alphaPlane)
		_alphaPlane[y * _alphaPitch + x] = 255;

	_modified = true;
}

void GSurface::fillRect(uint32 color, const Rect *rect, const BlitFx *fx) {
	Rect bounds(0, 0, _size.x, _size.y);
	Rect clipped(bounds);

	if (rect) {
		if (!clipped.intersect(rect, &bounds))
			clipped = Rect(0, 0, 0, 0);
	}

	if (clipped.left >= clipped.right || clipped.top >= clipped.bottom)
		return;

	if (fx && fx->function && ABS(fx->srcOpacity - 1.0) >= 0.0000009999999974752427 && canLock(0xFFFF)) {
		if (ABS((double)fx->srcOpacity) >= 0.0000009999999974752427) {
			SurfaceTintProcessor processor(this, &clipped, color, fx);

			processor.process();
		}

		return;
	}

	uint16 pixel = (uint16)packColor(color);

	if ((_flags & kFlagSolid) != 0) {
		warning("GSurface::fillRect(): the surface is a solid color");
		_solidPixel = pixel;
		return;
	}

	_modified = true;

	if (_alphaPlane) {
		for (int32 y = clipped.top; y < clipped.bottom; y++) {
			uint16 *out = (uint16 *)(_pixels + y * _pitch);

			for (int32 x = clipped.left; x < clipped.right; x++)
				out[x] = pixel;

			memset(_alphaPlane + y * _alphaPitch + clipped.left, 255, clipped.right - clipped.left);
		}

		return;
	}

	for (int32 y = clipped.top; y < clipped.bottom; y++) {
		uint16 *out = (uint16 *)(_pixels + y * _pitch);

		for (int32 x = clipped.left; x < clipped.right; x++)
			out[x] = pixel;
	}
}

bool GSurface::save(const char *name, int format, int writeMagic) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, name, 2);

	if (!file)
		return false;

	SaveFileStream stream(file);
	ImageWriterProxy writer(_size.x, _size.y, format, writeMagic != 0);
	bool result = false;

	if (writer.open(&stream) && writeRows(&writer, &stream))
		result = writer.close(&stream);

	fileMgr->close(file);
	return result;
}

void Gk3Engine::copySurfaceRect16(GSurface *destination, GSurface *source, const Rect *destinationRect, const Point *sourceOrigin) {
	int32 width = destinationRect->right - destinationRect->left;
	int32 height = destinationRect->bottom - destinationRect->top;

	if (width <= 0 || height <= 0)
		return;

	byte *destinationBits = (byte *)destination->lock(2);
	int32 destinationPitch = destination->getPitch();
	const byte *sourceBits = (const byte *)source->lock(1);
	int32 sourcePitch = source->getPitch();

	byte *destinationPointer = destinationBits + destinationPitch * destinationRect->top + 2 * destinationRect->left;
	const byte *sourcePointer = sourceBits + sourcePitch * sourceOrigin->y + 2 * sourceOrigin->x;

	for (int32 y = 0; y < height; y++) {
		memcpy(destinationPointer, sourcePointer, 2 * width);
		destinationPointer += destinationPitch;
		sourcePointer += sourcePitch;
	}

	destination->unlock();
	source->unlock();
}

bool GSurface::writeRows(ImageWriterProxy *writer, SaveFileStream *stream) {
	int32 width = _size.x;
	int32 height = _size.y;
	byte *row = new byte[3 * width];
	const uint16 *pixels = (const uint16 *)lock(1);
	int32 pitchInPixels = _pitch / 2;
	bool result = true;

	for (int32 y = 0; y < height && result; y++) {
		const uint16 *in = pixels + y * pitchInPixels;

		for (int32 x = 0; x < width; x++) {
			const PixelFormatInfo *format = Gk3Engine::getPixelFormat(_format);
			uint32 pixel = in[x];
			uint32 color = unpackPixel(format, pixel);

			row[3 * x] = (byte)(color >> 16);
			row[3 * x + 1] = (byte)(color >> 8);
			row[3 * x + 2] = (byte)(pixel >> format->red.shift << format->red.loss);
		}

		if (!writer->writeRow(stream, row))
			result = false;
	}

	unlock();
	delete[] row;
	return result;
}

GResource::GResource(const char *name) : _loaded(0), _lockCount(0), _lastUseFrame(0) {
	uint16 &nextSerial = g_engine->getResourceSerialCounter();

	_serial = nextSerial++;

	if (!nextSerial)
		nextSerial = 1;

	init(name);
}

GResource::GResource(GResource *source, const char *name) : _loaded(0), _lockCount(0), _lastUseFrame(0) {
	uint16 &nextSerial = g_engine->getResourceSerialCounter();

	_serial = nextSerial++;

	if (!nextSerial)
		nextSerial = 1;

	if (!name)
		name = source->_name;

	init(name);
	source->lock();
	_loaded = 1;
	source->unlock();
}

GResource::GResource(void *unused, const char *name) : _loaded(0), _lockCount(0), _lastUseFrame(0) {
	uint16 &nextSerial = g_engine->getResourceSerialCounter();

	_serial = nextSerial++;

	if (!nextSerial)
		nextSerial = 1;

	init(name);
}

GResource::~GResource() {
	_serial = 0;
}

void *GResource::operator new(size_t size) {
	return Gk3Engine::allocateCounted(size);
}

void GResource::operator delete(void *block) {
	Gk3Engine::freeCounted(block);
}

char *GResource::init(const char *name) {
	_lockCount = 0;
	_loaded = 0;
	_lastUseFrame = g_engine->getFrameCounter();
	copyResourceName(_name, &_nameLength, name);
	return _name;
}

void GResource::copyResourceName(char *destination, uint8 *length, const char *name) {
	int32 nameLength = strlen(name);

	if (nameLength >= 31) {
		warning("GResource::copyResourceName(): Name %s is too long (%d chars) - must be %d chars or less", name, nameLength, 30);
		nameLength = 30;
	}

	*length = (uint8)nameLength;

	for (int32 i = 0; i < nameLength; i++) {
		char letter = name[i];

		if (letter >= 'a' && letter <= 'z')
			letter -= 'a' - 'A';

		destination[i] = letter;
	}

	destination[nameLength] = 0;
	destination[30] = 0;
}

void GResource::touch() {
	if (!_loaded)
		load();

	_lastUseFrame = g_engine->getFrameCounter();
}

int GResource::load() {
	_loaded = 1;
	_lastUseFrame = g_engine->getFrameCounter();

	if ((g_engine->getEngineFlags() & kEngineFlagResources) != 0)
		debug("GEngine: Loading %s '%s'", getTypeName(), _name);

	return 0;
}

int GResource::unload() {
	if (!_lockCount && _loaded) {
		_loaded = 0;

		if ((g_engine->getEngineFlags() & kEngineFlagResources) != 0)
			debug("GEngine: Unloading %s '%s'", getTypeName(), _name);
	}

	return _lockCount;
}

int GResource::lock() {
	if (!_loaded)
		load();

	_lastUseFrame = g_engine->getFrameCounter();

	if ((g_engine->getEngineFlags() & kEngineFlagTrackLocks) != 0)
		debug("GEngine: Locking %s '%s' (now %d)", getTypeName(), _name, _lockCount + 1);

	_lockCount++;
	return _lockCount;
}

int GResource::unlock() {
	if ((g_engine->getEngineFlags() & kEngineFlagTrackLocks) != 0)
		debug("GEngine: Unlocking %s '%s' (now %d)", getTypeName(), _name, _lockCount - 1);

	if (_lockCount <= 0)
		return 0;

	_lockCount--;
	return _lockCount;
}

int GResource::unlockAll() {
	while (_lockCount > 0)
		unlock();

	return _lockCount;
}

bool GResource::isLocked() {
	return _lockCount > 0;
}

void GResource::serializeFields(Persist *persist) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	if (persist->isSaving()) {
		Persist::persistValue(persist, "m_LockCount", &_lockCount, &defaultZeroInt);
	} else {
		int32 lockCount;

		Persist::persistValue(persist, "m_LockCount", &lockCount, &defaultZeroInt);

		if (lockCount > 0)
			load();

		_lockCount = lockCount;
	}

	Persist::persistValue(persist, "m_LastUseFrame", &_lastUseFrame, &defaultZeroUnsigned);
}

void GResource::postLoad(Persist *persist) {
}

Common::String GResource::describe() {
	return Common::String::format("%-20s: %s", getTypeName(), _name);
}

void GResource::transferLocks(GResource *from, GResource *to) {
	if (from == to)
		return;

	int count = _lockCount;

	if (from && count) {
		for (int i = 0; i < count; i++)
			from->unlock();
	}

	if (to && count) {
		for (int i = 0; i < count; i++)
			to->lock();
	}
}

ResourceArray::ResourceArray(int32 growStep) : PtrArray(growStep) {
}

ResourceArray::~ResourceArray() {
	if (getOwnsItems())
		deleteAll();
}

void ResourceArray::deleteItem(void *item) {
	if (item)
		delete (GResource *)item;
}

GResourceTable::GResourceTable(int32 growStep) : ResourceArray(growStep) {
}

GResource *GResourceTable::findByName(const char *name, int32 *index) {
	if (index)
		*index = -1;

	if (!name)
		return nullptr;

	char buffer[31];
	uint8 length;

	GResource::copyResourceName(buffer, &length, name);

	int32 count = getCount();

	for (int32 i = 0; i < count; i++) {
		GResource *resource = (GResource *)*elementAt(i);

		if (!resource) {
			if (index && *index == -1)
				*index = i;

			continue;
		}

		if (resource->getNameLength() == length && !memcmp(resource->getName(), buffer, length)) {
			if (index)
				*index = i;

			return resource;
		}
	}

	return nullptr;
}

void GResourceTable::destroy(GResource *resource) {
	int32 index = indexOf(resource);

	if (index < 0) {
		warning("GResourceTable::destroy(): the resource is not in the table");
		return;
	}

	GResource *stored = (GResource *)*elementAt(index);

	if (stored)
		delete stored;

	setAtGrow(index, nullptr);
}

GTexture::GTexture(const char *name) : GResource(name) {
	init();
}

GTexture::GTexture(const char *name, int format, int quality) : GResource(name) {
	init();
	_format = format;
	_quality = quality;
}

GTexture::GTexture(void *unused, const char *name) : GResource(unused, name) {
	init();
}

void GTexture::init() {
	_surfaces = nullptr;
	_deviceTextures = nullptr;
	_surfaceCount = 0;
	_quality = 2;
	_flags = (g_engine->isSoftwareRenderer() ? 1 : 0) | 4;
	_format = 1;
	_dirtyMipMask = 0;
	_mipLevelCount = 1;
	_mipBuffer = nullptr;
	_mipBits[0] = nullptr;
	_mipBits[1] = nullptr;
	_mipBits[2] = nullptr;
	_mipBits[3] = nullptr;
}

GTexture::~GTexture() {
	unlockAll();
	unload();
}

const char *GTexture::getTypeName() {
	return "texture";
}

void GTexture::create(const Point *size, bool canMip) {
	unload();
	GResource::load();
	lock();
	allocSurfaces(1);

	_surfaces[0] = new GSurface(false);

	int surfaceFlags = 1;

	if (canMip) {
		surfaceFlags = 3;
		_flags |= 2;
	}

	_surfaces[0]->create(size->x, size->y, _format, surfaceFlags, 2);
	_surfaceCount = 1;

	if ((_flags & 1) != 0 && (canMip || !g_engine->isChineseBuild()))
		allocMipBuffers();

	unlock();
	_flags &= ~4;
	_dirtyMipMask = 0xFFFFFFFE;
}

int GTexture::load() {
	if (_loaded)
		return 0;

	FileMgr *fileMgr = g_engine->getFileMgr();

	GResource::load();
	syncDeviceFlag();

	Common::String bitmapName = Common::String(_name) + ".bmp";
	int handleStorage = 0;
	int file = *fileMgr->open(&handleStorage, bitmapName.c_str(), 1);

	if (!file) {
		Common::String multiName = Common::String(_name) + ".mul";

		file = *fileMgr->open(&handleStorage, multiName.c_str(), 1);

		if (file) {
			loadMul(file, multiName.c_str());
		} else {
			g_engine->reportMissingResource(getTypeName(), bitmapName.c_str());
			bitmapName = "default.bmp";
			file = *fileMgr->open(&handleStorage, bitmapName.c_str(), 1);

			if (!file)
				error("Error opening %s", bitmapName.c_str());

			loadBitmap(file, bitmapName.c_str());
		}
	} else {
		loadBitmap(file, bitmapName.c_str());
	}

	_dirtyMipMask = 0xFFFFFFFE;

	if (file)
		fileMgr->close(file);

	return 0;
}

int GTexture::unload() {
	if (_mipBuffer) {
		int32 count = computeMipLevels();

		GSurface::removeUsedMemory(count);
		delete[] _mipBuffer;
		_mipBuffer = nullptr;
	}

	for (int i = 0; i < _surfaceCount; i++) {
		if (_deviceTextures && _deviceTextures[i]) {
			delete _deviceTextures[i];
			_deviceTextures[i] = nullptr;
		}

		if (_surfaces && _surfaces[i]) {
			delete _surfaces[i];
			_surfaces[i] = nullptr;
		}
	}

	delete[] _deviceTextures;
	delete[] _surfaces;
	_deviceTextures = nullptr;
	_surfaces = nullptr;
	_surfaceCount = 0;
	_mipBits[0] = nullptr;
	_mipBits[1] = nullptr;
	_mipBits[2] = nullptr;
	_mipBits[3] = nullptr;
	return GResource::unload();
}

bool GTexture::isLocked() {
	return GResource::isLocked() && (_flags & 8) == 0;
}

void GTexture::serializeFields(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;
	const int defaultQuality = 1;
	const bool defaultFalse = false;

	Persist::persistHexValue(persist, "m_Flags", &_flags, &defaultZeroUnsigned);
	Persist::persistValue(persist, "m_Format", &_format);
	persist->persistQuality("m_Quality", &_quality, &defaultQuality);

	if (!persist->isSaving()) {
		syncDeviceFlag();

		if (g_engine->isHardwareRenderer()) {
			if ((_flags & 0x10) != 0)
				_format = 1;
		} else if ((_flags & 0x10) != 0) {
			_format = 0;
		}
	}

	if ((_flags & 4) == 0) {
		Point size(0, 0);
		bool canMip = false;

		if (persist->isSaving()) {
			GSurface *surface = getSurface(0);

			size.x = surface->getWidth();
			size.y = surface->getHeight();
			canMip = (_flags & 2) != 0;
		}

		Persist::persistPointWithDefault(persist, "size", &size.x);
		Persist::persistBool(persist, "canMip", &canMip, &defaultFalse);

		if (!persist->isSaving()) {
			unlockAll();
			create(&size, canMip);
		}
	}

	GResource::serializeFields(persist);

	bool transparent = (getSurface(0)->getFlags() & GSurface::kFlagTransparent) != 0;

	Persist::persistBool(persist, "transparent", &transparent, &defaultFalse);

	if (!persist->isSaving())
		getSurface(0)->setTransparent(transparent);
}

Point *GTexture::getMipSize(Point *size, int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	GSurface *surface = getSurface(0);

	size->x = surface->getWidth() >> level;
	size->y = surface->getHeight() >> level;
	return size;
}

int32 GTexture::getMipPitch(int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	if (level)
		return getSurface(0)->getWidth() >> (level - 1);

	return getSurface(0)->getPitch();
}

void GTexture::copyFrom(GTexture *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface(0);

	getSurface(0)->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
	markDirty();
}

void GTexture::copyFromSprite(GSprite *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface();

	getSurface(0)->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
	markDirty();
}

void GTexture::markDirty() {
	if (_loaded) {
		_dirtyMipMask = 0xFFFFFFFE;
		_lastUseFrame = g_engine->getFrameCounter();

		for (int i = 0; i < _surfaceCount; i++) {
			if (_deviceTextures && _deviceTextures[i])
				_deviceTextures[i]->markDirty();
		}
	}
}

void *GTexture::lockMipBits(int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	if (level) {
		if ((_dirtyMipMask & (1 << level)) != 0)
			buildMipLevel(level);

		return _mipBits[level];
	}

	return getSurface(0)->lock(0xFFFF);
}

void GTexture::unlockMipBits(int level) {
	touch();

	if (level > _mipLevelCount - 1)
		level = _mipLevelCount - 1;

	if (!level)
		getSurface(0)->unlock();
}

GSurface *GTexture::getSurface(int index) {
	touch();

	if (!_surfaces || index < 0 || index >= _surfaceCount) {
		warning("GTexture::getSurface(): surface %d is outside the %d surfaces of '%s'", index, _surfaceCount, _name);
		return nullptr;
	}

	return _surfaces[index];
}

HwTexture *GTexture::getDeviceTexture(int index) {
	GSurface *surface = getSurface(index);
	if (!surface)
		return nullptr;

	if ((surface->getFlags() & GSurface::kFlagSolid) != 0)
		return nullptr;

	if (_surfaceCount <= 1 && _dirtyMipMask)
		buildMipChain();

	if (!_deviceTextures) {
		warning("GTexture::getDeviceTexture(): the texture '%s' has no device texture slots", _name);
		return nullptr;
	}

	bool modified = surface->takeModified();

	if (_deviceTextures[index]) {
		if (modified)
			_deviceTextures[index]->markDirty();

		return _deviceTextures[index];
	}

	HwDevice *device = g_engine->getHwDevice();
	if (!device) {
		warning("GTexture::getDeviceTexture(): there is no hardware device");
		return nullptr;
	}

	HwTextureImage levels[16];
	int32 levelCount = surface->getMipMapCount();
	if (levelCount < 1)
		levelCount = 1;

	if (levelCount > 16)
		levelCount = 16;

	for (int32 level = 0; level < levelCount; level++) {
		Point levelSize(0, 0);
		int32 levelPitch = 0;

		levels[level].pixels = surface->getMipBits(level, &levelSize, &levelPitch);
		levels[level].width = levelSize.x;
		levels[level].height = levelSize.y;
		levels[level].pitch = levelPitch;
	}

	_deviceTextures[index] = device->createTexture(levels, levelCount, surface->getFormat(), false);
	return _deviceTextures[index];
}

void GTexture::buildMipChain() {
	GSurface *surface = _surfaces[0];

	for (int32 level = 1; level < surface->getMipMapCount(); level++) {
		Point sourceSize;
		Point destinationSize;
		int32 sourcePitch;
		int32 destinationPitch;
		byte *source = surface->getMipBits(level - 1, &sourceSize, &sourcePitch);
		byte *destination = surface->getMipBits(level, &destinationSize, &destinationPitch);

		Gk3Engine::halveImage16((uint16 *)destination, &destinationSize, destinationPitch, (const uint16 *)source, &sourceSize, sourcePitch, surface->getFormat());
		surface->markModified();
	}

	_dirtyMipMask = 0;
}

void GTexture::allocSurfaces(int count) {
	_surfaceCount = count;
	_surfaces = new GSurface *[count];
	memset(_surfaces, 0, count * sizeof(GSurface *));

	if (g_engine->isHardwareRenderer()) {
		_deviceTextures = new HwTexture *[count];
		memset(_deviceTextures, 0, count * sizeof(HwTexture *));
	}
}

void GTexture::loadBitmap(int file, const char *name) {
	lock();
	allocSurfaces(1);

	_surfaces[0] = new GSurface(false);
	_surfaces[0]->loadBitmapFromHandle(file, name, _format, 7, _quality);

	if ((_flags & 1) != 0)
		allocMipBuffers();

	unlock();
}

void GTexture::loadMul(int handle, const char *name) {
	FileMgr *fileMgr = g_engine->getFileMgr();
	int viewStorage = 0;
	int view = *fileMgr->createView(&viewStorage, handle, 0, -1);
	const byte *data = (const byte *)fileMgr->getViewPointer(view, nullptr);
	uint32 size = fileMgr->getViewSize(view);

	if (size >= 8 && READ_LE_UINT32(data) == 0x4D554C54) {
		MulReaderV1 reader(data, size);

		loadMulImages(&reader, name);
	} else if (size >= 0x10 && READ_LE_UINT32(data) == 0x4D554C32) {
		MulReaderV2 reader(data, size);

		loadMulImages(&reader, name);
	} else {
		error("%s is not a recognized multi image (MUL) file type", name);
	}

	if (view)
		fileMgr->closeView(view);
}

void GTexture::loadMulImages(MulReader *reader, const char *name) {
	int32 count = reader->getImageCount();

	if (count < 1)
		error("%s is not a valid multi image (MUL) file", name);

	lock();
	allocSurfaces(count);

	for (int i = 0; i < _surfaceCount; i++) {
		_surfaces[i] = new GSurface(false);
		reader->readImage(_surfaces[i], name, _format, 5);
	}

	unlock();
}

void GTexture::syncDeviceFlag() {
	if (g_engine->isHardwareRenderer())
		_flags &= ~1;
	else
		_flags |= 1;
}

void GTexture::allocMipBuffers() {
	int32 count = computeMipLevels();

	_mipBuffer = new uint16[count];
	GSurface::addUsedMemory(count);

	GSurface *surface = getSurface(0);
	int32 size = surface->getWidth() * surface->getHeight();
	uint16 *cursor = _mipBuffer;

	for (int level = 1; level < _mipLevelCount; level++) {
		_mipBits[level] = cursor;
		size >>= 2;
		cursor += size;
	}
}

int32 GTexture::computeMipLevels() {
	int32 total = 0;
	GSurface *surface = getSurface(0);
	int32 width = surface->getWidth();
	int32 height = surface->getHeight();
	int32 pixels = width * height;

	_mipLevelCount = 1;

	do {
		if (width <= 1)
			break;

		if (height <= 1)
			break;

		pixels >>= 2;
		total += pixels;
		width >>= 1;
		height >>= 1;
		_mipLevelCount++;
	} while (_mipLevelCount < 4);

	return total;
}

void GTexture::buildMipLevel(int level) {
	if (((1 << level) & _dirtyMipMask) == 0)
		return;

	for (int current = 1; current <= level; current++) {
		if (((1 << current) & _dirtyMipMask) == 0)
			continue;

		uint16 *source;

		if (current == 1)
			source = (uint16 *)getSurface(0)->lock(0xFFFF);
		else
			source = _mipBits[current - 1];

		Point sourceSize;
		Point destinationSize;

		getMipSize(&sourceSize, current - 1);

		int32 sourcePitch = getMipPitch(current - 1);
		uint16 *destination = _mipBits[current];

		getMipSize(&destinationSize, current);

		int32 destinationPitch = getMipPitch(current);

		if ((getSurface(0)->getFlags() & GSurface::kFlagTransparent) != 0) {
			uint16 *destinationRow = destination;
			const uint16 *sourceRow = source;

			for (int32 y = 0; y < destinationSize.y; y++) {
				const uint16 *in = sourceRow;
				uint16 *out = destinationRow;

				for (int32 x = 0; x < destinationSize.x; x++) {
					*out = *in;
					out++;
					in += 2;
				}

				destinationRow = (uint16 *)((byte *)destinationRow + destinationPitch);
				sourceRow = (const uint16 *)((const byte *)sourceRow + 2 * sourcePitch);
			}
		} else {
			int format = _format;

			if (format)
				format = 3;

			Gk3Engine::halveImage16(destination, &destinationSize, destinationPitch, source, &sourceSize, sourcePitch, format);
		}

		if (current == 1)
			getSurface(0)->unlock();
	}

	_dirtyMipMask &= 0xFFFFFFFFu << (level + 1);
}

GSprite::GSprite(const char *name) : GResource(name) {
	initMembers();
}

GSprite::GSprite(const char *name, int format) : GResource(name) {
	initMembers();
	_format = format;
}

GSprite::GSprite(int dynamicCtor, const char *name) : GResource((void *)nullptr, name) {
	initMembers();
}

void GSprite::initMembers() {
	_flags = 5;
	_surface = nullptr;
	_format = 0;
}

GSprite::~GSprite() {
	unlockAll();
	unload();
}

const char *GSprite::getTypeName() {
	return "sprite";
}

void GSprite::create(int32 width, int32 height) {
	unload();
	GResource::load();

	_surface = new GSurface(false);
	_surface->create(width, height, _format, 0, 2);
	_surface->setColorKey(0xF800F8);
	_flags &= ~4;
}

void GSprite::attachSurface(byte *pixels, int32 width, int32 height, int32 pitch) {
	unlockAll();
	unload();
	GResource::load();
	lock();

	_surface = new GSurface(false);
	_surface->attach(pixels, width, height, pitch);
	_flags = (_flags & ~6) | 2;
}

void GSprite::attachSurface(byte *pixels, int32 width, int32 height, int32 pitch, byte *alphaPlane, int32 alphaPitch) {
	attachSurface(pixels, width, height, pitch);
	_surface->setAlphaPlane(alphaPlane, alphaPitch);
}

void GSprite::setTransparent(uint8 transparent) {
	touch();
	_surface->setTransparent(transparent);
}

void GSprite::setPixelHitTest(bool enabled) {
	touch();

	if (enabled)
		_flags |= 1;
	else
		_flags &= ~1;
}

void GSprite::setPersistPixels(bool enabled) {
	if (enabled)
		_flags |= 8;
	else
		_flags &= ~8;
}

void GSprite::setVisible(bool visible) {
	if (visible)
		_flags &= ~0x10;
	else
		_flags |= 0x10;
}

int GSprite::load() {
	if (!_loaded) {
		GResource::load();

		_surface = new GSurface(false);
		_surface->loadBitmap(_name, _format, 0, 2);
		_surface->setColorKey(0xF800F8);
	}

	return 0;
}

bool GSprite::loadIfExists() {
	if (_loaded)
		return true;

	_surface = new GSurface(false);

	if (_surface->loadBitmapIfExists(_name, _format, 0, 2)) {
		GResource::load();
		_surface->setColorKey(0xF800F8);
		return true;
	}

	unload();
	return false;
}

int GSprite::unload() {
	delete _surface;
	_surface = nullptr;
	return GResource::unload();
}

bool GSprite::isLocked() {
	if (GResource::isLocked()) {
		if ((_flags & 2) == 0 && (_flags & 0x10) == 0)
			return true;
	}

	return false;
}

void GSprite::serializeFields(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;
	const bool defaultFalse = false;
	Point createdSize(0, 0);

	Persist::persistHexValue(persist, "m_Flags", &_flags, &defaultZeroUnsigned);
	Persist::persistValue(persist, "m_Format", &_format);

	if ((_flags & 4) == 0) {
		if (persist->isSaving()) {
			touch();
			createdSize.x = _surface->getWidth();
			createdSize.y = _surface->getHeight();
		}

		Persist::persistPointWithDefault(persist, "createdSize", &createdSize.x);

		if (!persist->isSaving()) {
			unlockAll();
			create(createdSize.x, createdSize.y);
		}

		if ((_flags & 8) != 0) {
			void *bits = lockBits();

			touch();
			persist->persistBinary("m_Surface", bits, createdSize.y * _surface->getPitch());
			unlockBits();
		}
	}

	GResource::serializeFields(persist);

	if ((_flags & 0x20) != 0) {
		Point liveResolution;

		g_engine->getScreenRect()->getSize(&liveResolution);

		Point savedResolution = liveResolution;

		touch();

		Point currentSize(_surface->getWidth(), _surface->getHeight());

		Persist::persistPointWithDefault(persist, "currentRes", &savedResolution.x);
		Persist::persistPointWithDefault(persist, "currentSize", &currentSize.x);

		if (!persist->isSaving() && savedResolution.x == liveResolution.x && savedResolution.y == liveResolution.y)
			resize(&currentSize, false);
	}

	bool transparent = isTransparent() != 0;

	Persist::persistBool(persist, "transparent", &transparent, &defaultFalse);

	uint32 color = getSurface()->getColorKey();

	Persist::persistHexValue(persist, "colorKey", &color, &defaultZeroUnsigned);

	if (!persist->isSaving()) {
		setTransparent(transparent);
		getSurface()->setColorKey(color);
	}
}

int GSprite::isTransparent() {
	touch();
	return _surface->getFlags() & GSurface::kFlagTransparent;
}

bool GSprite::hitTest(const Point *point) {
	touch();

	if (point->x < 0 || point->y < 0)
		return false;

	if (point->x >= _surface->getWidth())
		return false;

	if (point->y >= _surface->getHeight())
		return false;

	if ((_flags & 1) != 0)
		return _surface->isTransparentAt(point->x, point->y) == 0;

	return true;
}

uint32 GSprite::getPixel(int32 x, int32 y) {
	touch();
	return _surface->getPixel(x, y);
}

void GSprite::blit(GSprite *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface();

	_surface->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
}

void GSprite::blitTexture(GTexture *source, const Point *destinationPoint, const Rect *clipRect, const BlitFx *fx) {
	GSurface *sourceSurface = source->getSurface(0);

	_surface->blit(sourceSurface, destinationPoint->x, destinationPoint->y, clipRect, fx);
}

void GSprite::stretchBlit(GSprite *source, const Rect *destinationRect, const Rect *sourceRect) {
	Point origin(0, 0);
	Rect defaultDestination;
	Rect defaultSource;

	if (!destinationRect) {
		touch();

		Point size(_surface->getWidth(), _surface->getHeight());

		defaultDestination = Rect(&origin, &size);
		destinationRect = &defaultDestination;
	}

	if (!sourceRect) {
		source->touch();

		Point size(source->_surface->getWidth(), source->_surface->getHeight());

		defaultSource = Rect(&origin, &size);
		sourceRect = &defaultSource;
	}

	_surface->stretchBlit(source->getSurface(), destinationRect, sourceRect);
}

void GSprite::fillRect(uint32 color, const Rect *rect, const BlitFx *fx) {
	touch();
	_surface->fillRect(color, rect, fx);
}

void GSprite::resize(const Point *size, bool force) {
	touch();
	_flags |= 0x20;

	if (force || size->x != _surface->getWidth() || size->y != _surface->getHeight()) {
		GSurface *newSurface = new GSurface(false);

		newSurface->create(size->x, size->y, _format, 0, 2);

		Rect destinationRect(0, 0, newSurface->getWidth(), newSurface->getHeight());
		Rect sourceRect(0, 0, _surface->getWidth(), _surface->getHeight());

		newSurface->copyPixels(&destinationRect, _surface, &sourceRect, false);
		delete _surface;
		_surface = newSurface;
		_surface->setColorKey(0xF800F8);
	}
}

void *GSprite::lockBits() {
	lock();
	return _surface->lock(0xFFFF);
}

void *GSprite::getLockedBits() {
	touch();
	return _surface->getLockedBits();
}

bool GSprite::hasLockedBits() {
	return _loaded && _surface->getLockedBits() != nullptr;
}

void GSprite::unlockBits() {
	_surface->unlock();
	unlock();
}

GSurface *GSprite::getSurface() {
	touch();
	return _surface;
}

GScreenBox::GScreenBox() : _font(nullptr), _textPos(0, 0), _backgroundSprite(0), _overlaySprite(0), _boxRect(0, 0, 0, 0), _overlayRect(0, 0, 0, 0), _hideCursor(nullptr) {
}

GScreenBox::~GScreenBox() {
	if (_backgroundSprite)
		g_engine->releaseSpriteRef(_backgroundSprite);

	if (_overlaySprite)
		g_engine->releaseSpriteRef(_overlaySprite);

	delete _hideCursor;
	_savedPrimary.release();
	_savedSecondary.release();
	_composedSprite.release();
}

void GScreenBox::setFont(Font *font) {
	_font = font;
}

void GScreenBox::setBackground(int sprite) {
	if (_backgroundSprite != sprite) {
		if (_backgroundSprite)
			g_engine->releaseSpriteRef(_backgroundSprite);

		_backgroundSprite = sprite;

		if (sprite) {
			g_engine->addSpriteRef(sprite);

			const Point *size = g_engine->getSpriteSize(_backgroundSprite);
			int32 width = size->x;
			int32 left = g_engine->getScreenCenter()->x - size->x / 2;
			int32 top = g_engine->getScreenCenter()->y - size->y / 2;
			int32 height = size->y;

			_boxRect = Rect(left, top, left + width, top + height);
		}
	}
}

void GScreenBox::setOverlay(int sprite, const Point *position) {
	if (_overlaySprite != sprite) {
		if (_overlaySprite)
			g_engine->releaseSpriteRef(_overlaySprite);

		_overlaySprite = sprite;

		if (sprite) {
			g_engine->addSpriteRef(sprite);

			const Point *size = g_engine->getSpriteSize(_overlaySprite);

			_overlayRect = Rect(position->x, position->y, size->x + position->x, size->y + position->y);
		}
	}
}

void GScreenBox::show() {
	HideCursor *newHideCursor = new HideCursor(true);

	delete _hideCursor;
	_hideCursor = newHideCursor;

	int32 height = _boxRect.bottom - _boxRect.top;
	int32 width = _boxRect.right - _boxRect.left;
	if (width <= 0 || height <= 0) {
		warning("GScreenBox::show(): the box has no size");
		return;
	}

	Point origin(0, 0);

	_composedSprite.release();
	_composedSprite.create("Gk3ScreenGrabber", width, height, 0);
	_composedSprite.blitFrom(_backgroundSprite, &origin, nullptr);
	g_engine->getSpriteObject(_composedSprite.getHandle())->setVisible(false);

	_savedSecondary.release();
	_savedSecondary.create("Gk3ScreenGrabber", width, height, 0);

	Rect screenRect = g_engine->clientToScreenRect(&_boxRect);

	_savedSecondary.blitFrom(g_engine->getSecondarySprite(), &origin, &screenRect);
	g_engine->getSpriteObject(_savedSecondary.getHandle())->setVisible(false);

	_savedPrimary.release();
	_savedPrimary.create("Gk3ScreenGrabber", width, height, 0);

	if (g_engine->isUiComposite()) {
		_savedPrimaryAlpha.resize((uint32)(width * height));
		g_engine->getSpriteObject(_savedPrimary.getHandle())->getSurface()->setAlphaPlane(&_savedPrimaryAlpha[0], width);
	}

	_savedPrimary.blitFrom(g_engine->getPrimarySprite(), &origin, &_boxRect);
	g_engine->getSpriteObject(_savedPrimary.getHandle())->setVisible(false);

	if (_overlaySprite) {
		Point overlayPosition(_overlayRect.left, _overlayRect.top);

		_composedSprite.blitFrom(_overlaySprite, &overlayPosition, nullptr);
	}

	if (_text.size())
		_font->drawText(_composedSprite.getHandle(), &_textPos, 2, 27, _text.c_str(), (int32)_text.size(), nullptr, nullptr);

	Rect shifted;

	_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

	Point secondaryPosition(shifted.left, shifted.top);
	Point primaryPosition(_boxRect.left, _boxRect.top);

	g_engine->blitSprite(g_engine->getSecondarySprite(), _composedSprite.getHandle(), &secondaryPosition, nullptr, nullptr);
	g_engine->blitSprite(g_engine->getPrimarySprite(), _composedSprite.getHandle(), &primaryPosition, nullptr, nullptr);
	g_engine->presentUiNow();
}

void GScreenBox::hide() {
	if (_savedSecondary.getHandle() && _savedPrimary.getHandle()) {
		Rect shifted;

		_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

		Point secondaryPosition(shifted.left, shifted.top);
		Point primaryPosition(_boxRect.left, _boxRect.top);

		g_engine->blitSprite(g_engine->getSecondarySprite(), _savedSecondary.getHandle(), &secondaryPosition, nullptr, nullptr);
		g_engine->blitSprite(g_engine->getPrimarySprite(), _savedPrimary.getHandle(), &primaryPosition, nullptr, nullptr);
	} else {
		warning("GScreenBox::hide(): the box is not shown");
	}

	g_engine->setRedrawFrames(3);
	g_engine->flushInputMessages();
	_composedSprite.release();
	_savedSecondary.release();
	_savedPrimary.release();
	delete _hideCursor;
	_hideCursor = nullptr;
}

void GScreenBox::setScreenState(bool state) {
	if (state) {
		if (_composedSprite.getHandle()) {
			Rect screenRect = g_engine->clientToScreenRect(&_boxRect);
			Point secondaryPosition(screenRect.left, screenRect.top);
			Point primaryPosition(_boxRect.left, _boxRect.top);

			g_engine->blitSprite(g_engine->getSecondarySprite(), _composedSprite.getHandle(), &secondaryPosition, nullptr, nullptr);
			g_engine->blitSprite(g_engine->getPrimarySprite(), _composedSprite.getHandle(), &primaryPosition, nullptr, nullptr);
			g_engine->presentUiNow();
		}
	} else if (_savedSecondary.getHandle()) {
		Rect shifted;

		_boxRect.offsetBy(&shifted, g_engine->getWindowOrigin());

		Point secondaryPosition(shifted.left, shifted.top);
		Point primaryPosition(_boxRect.left, _boxRect.top);

		g_engine->blitSprite(g_engine->getSecondarySprite(), _savedSecondary.getHandle(), &secondaryPosition, nullptr, nullptr);
		g_engine->blitSprite(g_engine->getPrimarySprite(), _savedPrimary.getHandle(), &primaryPosition, nullptr, nullptr);
		g_engine->presentUiNow();
	}
}

GMousePainter::GMousePainter() : _sprite(0), _size(0, 0), _hotSpot(0, 0) {
	_oldPainter = g_engine->getMousePainter();
	g_engine->setMousePainter(this);
}

GMousePainter::GMousePainter(int dynamicCtor) : _sprite(0), _size(0, 0), _hotSpot(0, 0), _oldPainter(nullptr) {
}

GMousePainter::~GMousePainter() {
	g_engine->setMousePainter(_oldPainter);
}

ClassInfo *GMousePainter::initClassInfo() {
	return new ClassInfo("GMousePainter", 1, 76, 50, reinterpret_cast<CreateInstanceFunction>(&GMousePainter::createInstance), reinterpret_cast<PersistCallbackFunction>(&GMousePainter::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&GMousePainter::serializeStatics), 0, nullptr);
}

GMousePainter *GMousePainter::createInstance() {
	GMousePainter *painter = new GMousePainter(0);
	ClassInfo *info = ClassInfo::findByName("GMousePainter");

	if (info)
		info->registerHeapInstance(painter, kInstanceKindCore);

	return painter;
}

void GMousePainter::serializeFieldsCallback(GMousePainter *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

GMousePainter *GMousePainter::getPainter() {
	return g_engine->getMousePainter();
}

GMousePainter *GMousePainter::createDefaultPainter() {
	g_engine->setDefaultMousePainter(new GMousePainter());
	return g_engine->getDefaultMousePainter();
}

void GMousePainter::destroyDefaultPainter() {
	delete g_engine->getDefaultMousePainter();
	g_engine->setDefaultMousePainter(nullptr);
}

void GMousePainter::invalidateInterface(int visible) {
}

void GMousePainter::setSprite(int spriteHandle) {
	_sprite = spriteHandle;

	const Point *size = g_engine->getSpriteSize(spriteHandle);

	_size.x = size->x;
	_size.y = size->y;
}

void GMousePainter::setBlitFx(const BlitFx *blitFx) {
	if (blitFx)
		_blitFx = *blitFx;
	else
		_blitFx.function = 0;
}

void GMousePainter::setHotSpot(const Point *hotSpot) {
	_hotSpot.x = hotSpot->x;
	_hotSpot.y = hotSpot->y;
}

Rect GMousePainter::getRect(const Point *position) {
	int32 left = position->x - _hotSpot.x;
	int32 top = position->y - _hotSpot.y;
	return Rect(left, top, left + _size.x, top + _size.y);
}

void GMousePainter::draw(int surface, const Point *position) {
	Rect rect = getRect(position);
	Point origin(rect.left, rect.top);

	if (_sprite)
		g_engine->blitSprite(surface, _sprite, &origin, nullptr, &_blitFx);
}

void GMousePainter::paintHook4() {
	if ((g_engine->getEngineFlags() & kEngineFlagMouseTicks) != 0)
		g_engine->drawPaintIndicator(false, 0, 255, 0);
}

void GMousePainter::paintHook5() {
	if ((g_engine->getEngineFlags() & kEngineFlagMouseTicks) != 0)
		g_engine->drawPaintIndicator(true, 255, 0, 0);
}

void GMousePainter::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const BlitFx defaultBlitFx;

	persist->persistInstanceReference("oldPainter", (void **)&_oldPainter, ClassInfo::findByName("GMousePainter"));
	persist->persistSpriteHandle("mSprite", &_sprite, &defaultSpriteHandle);
	Persist::persistPointWithDefault(persist, "mSize", &_size.x);
	Persist::persistBlitFx(persist, "mBlitFx", &_blitFx, &defaultBlitFx);
	Persist::persistPointWithDefault(persist, "mHotSpot", &_hotSpot.x);
}

void GMousePainter::serializeStatics(Persist *persist) {
	persist->persistInstanceReference("painter", (void **)g_engine->getMousePainterSlot(), ClassInfo::findByName("GMousePainter"));
}

} // End of namespace Gk3
