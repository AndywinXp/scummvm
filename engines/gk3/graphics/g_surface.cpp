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
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/image_reader.h"
#include "gk3/graphics/image_reader_proxy.h"
#include "gk3/graphics/image_writer_proxy.h"
#include "gk3/graphics/pixel_format.h"
#include "gk3/graphics/surface_blend_processor.h"
#include "gk3/graphics/surface_tint_processor.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

static const char *const kSurfaceFormatNames[8] = { "SCREEN", "TEXTURE", "ATEXTURE", "565", "1555", "4444", "SHADOW", "LMAP" };

GSurface::GSurface(bool systemMemory) : _flags(0), _format(0), _colorKeyPixel(0), _solidPixel(0xFFFF), _pixels(nullptr), _ownsPixels(false), _lockedBits(nullptr), _lockCount(0), _size(0, 0), _requestedSize(0, 0), _pitch(0), _mipMapCount(1) {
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
}

int32 GSurface::create(int32 width, int32 height, int format, int flags, int mode) {
	release();

	_requestedSize.x = width;
	_requestedSize.y = height;
	_format = format;

	switch (format) {
	case kFormatScreen:
	case kFormatTexture:
	case kFormatShadow:
	case kFormatLightMap:
		_format = kFormat565;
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
	}

	if (width <= 0 || height <= 0) {
		warning("GSurface::create(): invalid surface size %dx%d", width, height);
		return 0;
	}

	_size.x = width;
	_size.y = height;
	_pitch = (2 * width + 3) & ~3;
	_pixels = new byte[_pitch * height];
	_ownsPixels = true;
	memset(_pixels, 0, _pitch * height);
	_mipMapCount = 0;
	return addUsedMemory(_size.x * _size.y);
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

	if (isKeyColor(row))
		_flags |= kFlagTransparent | kFlagColorKey;

	create(width, height, format, flags, mode);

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
	} else {
		warning("GSurface::loadFromReader(): format %s is not supported by the software renderer", getFormatName(_format));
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

	return _lockedBits;
}

void GSurface::unlock() {
	if (_lockCount <= 0) {
		warning("GSurface::unlock(): the surface is not locked");
		return;
	}

	_lockCount--;

	if (_lockCount == 0)
		_lockedBits = nullptr;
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

} // End of namespace Gk3
