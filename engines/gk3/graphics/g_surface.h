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

#ifndef GK3_GRAPHICS_G_SURFACE_H
#define GK3_GRAPHICS_G_SURFACE_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"

namespace Gk3 {

class BlitFx;
class ImageReader;
class ImageWriterProxy;
class SaveFileStream;
struct PixelFormatInfo;

class GSurface {
public:
	enum SurfaceFlags {
		kFlagTransparent = 1,
		kFlagColorKey = 2,
		kFlagTexture = 4,
		kFlagSolid = 8,
		kFlagNotCounted = 0x10,
		kFlagOutsidePool = 0x20,
		kFlagAttached = 0x40
	};

	enum SurfaceFormats {
		kFormatScreen = 0,
		kFormatTexture = 1,
		kFormatAlphaTexture = 2,
		kFormat565 = 3,
		kFormat1555 = 4,
		kFormat4444 = 5,
		kFormatShadow = 6,
		kFormatLightMap = 7
	};

	explicit GSurface(bool systemMemory);
	virtual ~GSurface();

	static void *operator new(size_t size);
	static void operator delete(void *block);

	static uint32 adjustTextureSize(Point *size);
	static uint16 convertRgb444ToArgb4444(uint32 index);
	static const char *getFormatName(uint32 format);
	static int32 addUsedMemory(int32 pixels);
	static int32 removeUsedMemory(int32 pixels);
	static void composeOverScene(uint16 *destination, int32 destinationPitch, const uint16 *ui, int32 uiPitch, const byte *alpha, int32 alphaPitch, const uint16 *scene, int32 scenePitch, int32 width, int32 height);

	void release();
	int32 create(int32 width, int32 height, int format, int flags, int mode);
	int32 attach(byte *pixels, int32 width, int32 height, int32 pitch);
	void loadBitmap(const char *name, int format, int flags, int mode);
	bool loadBitmapIfExists(const char *name, int format, int flags, int mode);
	void loadBitmapFromHandle(int file, const char *name, int format, int flags, int mode);
	void loadFromReader(ImageReader *reader, const char *name, int format, int flags, int mode);

	void *lock(int mode);
	void unlock();
	bool canLock(int mode);

	bool blit(GSurface *source, int32 destinationX, int32 destinationY, const Rect *clipRect, const BlitFx *fx);
	bool blitRects(GSurface *source, const Rect *destinationRect, const Rect *sourceRect);
	bool stretchBlit(GSurface *source, const Rect *destinationRect, const Rect *sourceRect);
	bool copyPixels(const Rect *destinationRect, GSurface *source, const Rect *sourceRect, bool useColorKey);
	void fillRect(uint32 color, const Rect *rect, const BlitFx *fx);
	void putTextPixel(int32 x, int32 y, uint32 pixel);

	void setTransparent(int transparent);
	void setTextureFlag(int set);
	void setColorKey(uint32 color);
	uint32 getColorKey();
	uint32 getPixel(int32 x, int32 y);
	uint32 getSolidColor();
	int isTransparentAt(int32 x, int32 y);
	uint32 packColor(uint32 color);
	uint32 pixelToColorRef(uint32 pixel);

	bool save(const char *name, int format, int writeMagic);
	bool writeRows(ImageWriterProxy *writer, SaveFileStream *stream);

	uint32 getFlags() const { return _flags; }
	int getFormat() const { return _format; }
	void setFormat(int format) { _format = format; }
	int32 getWidth() const { return _size.x; }
	int32 getHeight() const { return _size.y; }
	const Point *getSize() const { return &_size; }
	const Point *getRequestedSize() const { return &_requestedSize; }
	int32 getPitch() const { return _pitch; }
	uint16 getColorKeyPixel() const { return _colorKeyPixel; }
	void *getLockedBits() const { return _lockedBits; }
	int32 getMipMapCount() const { return _mipMapCount; }
	byte *getMipBits(int32 level, Point *size, int32 *pitch);
	void markModified() { _modified = true; }
	bool takeModified();

	void setAlphaPlane(byte *plane, int32 pitch);
	byte *getAlphaPlane() const { return _alphaPlane; }
	int32 getAlphaPitch() const { return _alphaPitch; }
	bool hasAlphaPlane() const { return _alphaPlane != nullptr; }
	void warnAlphaClamp(const char *reason);

private:
	static bool isKeyColor(const byte *pixel);
	static uint32 unpackPixel(const PixelFormatInfo *format, uint32 pixel);

	void allocMipChain();
	bool copyPixelsWithAlpha(const Rect *destinationRect, GSurface *source, const Rect *sourceRect, bool useColorKey);

	uint32 _flags;
	int _format;
	uint16 _colorKeyPixel;
	uint16 _solidPixel;
	byte *_pixels;
	bool _ownsPixels;
	void *_lockedBits;
	int _lockCount;
	Point _size;
	Point _requestedSize;
	int32 _pitch;
	int _mipMapCount;
	byte *_mipPixels;
	bool _modified;
	bool _writeLocked;
	byte *_alphaPlane;
	int32 _alphaPitch;
	bool _alphaClampWarned;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_SURFACE_H
