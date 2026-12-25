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
#include "common/textconsole.h"

#include "zerocomico/jfx_stream.h"
#include "zerocomico/jgf_image.h"

namespace ZeroComico {

ConversionTables::ConversionTables() {
	memset(red, 0, sizeof(red));
	memset(green, 0, sizeof(green));
	memset(blue, 0, sizeof(blue));
	memset(alpha, 0, sizeof(alpha));
}

ImageConverter::ImageConverter() {
	_currentTables = nullptr;
}

uint32 ImageConverter::packColor(const Graphics::PixelFormat &format, const float *color) {
	uint32 bits[4] = { format.rBits(), format.gBits(), format.bBits(), format.aBits() };
	uint32 shifts[4] = { format.rShift, format.gShift, format.bShift, format.aShift };
	uint32 value = 0;

	for (uint32 i = 0; i < 4; i++) {
		double channel = color[i];

		if (i == 3 && bits[3] == 1) {
			if (channel < 0.5) {
				channel = 0.0;
			} else {
				channel = 1.0;
			}
		}

		uint32 mask = ((1u << bits[i]) - 1) << shifts[i];
		value |= mask & ((uint32)(int64)(float)((double)((1u << bits[i]) - 1) * channel) << shifts[i]);
	}

	if (format.bytesPerPixel == 2) {
		value &= 0xFFFF;
	} else if (format.bytesPerPixel == 3) {
		value &= 0xFFFFFF;
	}

	return value;
}

ConversionTables *ImageConverter::buildTables(const Graphics::PixelFormat &format) {
	if (format.bytesPerPixel < 2) {
		warning("ImageConverter::buildTables(): palettised destination formats are not supported");
		return nullptr;
	}

	ConversionTables *tables = new ConversionTables();
	tables->format = format;

	for (int32 i = 0; i < 256; i++) {
		float level = (float)((double)i * 0.0039215689);
		float colorRed[4] = { level, 0.0f, 0.0f, 0.0f };
		float colorGreen[4] = { 0.0f, level, 0.0f, 0.0f };
		float colorBlue[4] = { 0.0f, 0.0f, level, 0.0f };
		float colorAlpha[4] = { 0.0f, 0.0f, 0.0f, level };

		tables->red[i] = packColor(format, colorRed);
		tables->green[i] = packColor(format, colorGreen);
		tables->blue[i] = packColor(format, colorBlue);
		tables->alpha[i] = packColor(format, colorAlpha);
	}

	return tables;
}

void ImageConverter::setCurrentTables(const ConversionTables *tables) {
	_currentTables = tables;
}

byte *ImageConverter::convertFast(const byte *source, int32 sourceWidth, int32 sourceHeight, int32 sourcePitch,
                                  byte *destination, int32 destinationWidth, int32 destinationHeight, int32 destinationPitch, const ConversionTables *tables) {
	int32 bytesPerPixel = tables->format.bytesPerPixel;

	if (sourcePitch == 0) {
		sourcePitch = 4 * sourceWidth;
	}

	if (destinationWidth == 0) {
		destinationWidth = sourceWidth;

		if (destinationPitch == 0) {
			destinationPitch = sourceWidth * bytesPerPixel;
		}
	}

	if (destinationHeight == 0) {
		destinationHeight = sourceHeight;
	}

	if (destinationPitch == 0) {
		destinationPitch = destinationWidth * bytesPerPixel;
	}

	if (!destination) {
		destination = new byte[bytesPerPixel * destinationWidth * destinationHeight];
		destinationPitch = destinationWidth * bytesPerPixel;
	}

	if (sourceWidth == destinationWidth && sourceHeight == destinationHeight) {
		if (tables->format == ImageFile::argb32Format()) {
			const byte *sourceRow = source;
			byte *destinationRow = destination;

			for (int32 y = 0; y < destinationHeight; y++) {
				memcpy(destinationRow, sourceRow, bytesPerPixel * destinationWidth);
				sourceRow += sourcePitch;
				destinationRow += destinationPitch;
			}
		} else if (bytesPerPixel == 2) {
			const byte *sourceRow = source;
			byte *destinationRow = destination;

			for (int32 y = 0; y < destinationHeight; y++) {
				const byte *pixel = sourceRow;
				uint16 *out = (uint16 *)destinationRow;

				for (int32 x = 0; x < destinationWidth; x++) {
					*out = (uint16)(tables->green[pixel[1]] | tables->red[pixel[2]] | tables->blue[pixel[0]] | tables->alpha[pixel[3]]);
					out++;
					pixel += 4;
				}

				sourceRow += sourcePitch;
				destinationRow += destinationPitch;
			}
		} else if (bytesPerPixel == 4) {
			const byte *sourceRow = source;
			byte *destinationRow = destination;

			for (int32 y = 0; y < destinationHeight; y++) {
				const byte *pixel = sourceRow;
				uint32 *out = (uint32 *)destinationRow;

				for (int32 x = 0; x < destinationWidth; x++) {
					*out = tables->green[pixel[1]] | tables->red[pixel[2]] | tables->blue[pixel[0]] | tables->alpha[pixel[3]];
					out++;
					pixel += 4;
				}

				sourceRow += sourcePitch;
				destinationRow += destinationPitch;
			}
		}

		return destination;
	}

	if (bytesPerPixel != 2 && bytesPerPixel != 4) {
		return destination;
	}

	if (destinationWidth <= 0 || destinationHeight <= 0 || sourceWidth >= 32768 || sourceHeight >= 32768) {
		warning("ImageConverter::convertFast(): cannot stretch %dx%d to %dx%d", sourceWidth, sourceHeight, destinationWidth, destinationHeight);
		return destination;
	}

	if (bytesPerPixel == 2) {
		byte *destinationRow = destination;
		int32 sourceY = 0;
		int32 stepX = (sourceWidth << 16) / destinationWidth;
		int32 stepY = (sourceHeight << 16) / destinationHeight;

		for (int32 y = 0; y < destinationHeight; y++) {
			uint16 *out = (uint16 *)destinationRow;
			int32 sourceX = 0;

			for (int32 x = 0; x < destinationWidth; x++) {
				const byte *pixel = source + 4 * (sourceX >> 16) + sourcePitch * (sourceY >> 16);
				*out = (uint16)(tables->red[pixel[2]] | tables->green[pixel[1]] | tables->blue[pixel[0]] | tables->alpha[pixel[3]]);
				out++;
				sourceX += stepX;
			}

			destinationRow += destinationPitch;
			sourceY += stepY;
		}
	} else {
		stretchNearest(tables, source, sourceWidth, sourceHeight, sourcePitch, destination, destinationPitch, destinationWidth, destinationHeight);
	}

	return destination;
}

void ImageConverter::stretchNearest(const ConversionTables *tables, const byte *source, int32 sourceWidth, int32 sourceHeight, int32 sourcePitch,
                                    byte *destination, int32 destinationPitch, int32 destinationWidth, int32 destinationHeight) {
	int32 sourceY = 0;
	int32 stepX = (sourceWidth << 16) / destinationWidth;
	int32 stepY = (sourceHeight << 16) / destinationHeight;
	byte *destinationRow = destination;

	for (int32 y = 0; y < destinationHeight; y++) {
		uint32 *out = (uint32 *)destinationRow;
		int32 sourceX = 0;

		for (int32 x = 0; x < destinationWidth; x++) {
			const byte *pixel = source + sourcePitch * (sourceY >> 16) + 4 * (sourceX >> 16);
			*out = tables->red[pixel[2]] | tables->green[pixel[1]] | tables->blue[pixel[0]] | tables->alpha[pixel[3]];
			sourceX += stepX;
			out++;
		}

		sourceY += stepY;
		destinationRow += destinationPitch;
	}
}

byte *ImageConverter::convert(const byte *source, int32 sourceWidth, int32 sourceHeight, const Graphics::PixelFormat &sourceFormat, int32 sourcePitch,
                              byte *destination, int32 destinationWidth, int32 destinationHeight, const Graphics::PixelFormat *destinationFormat, int32 destinationPitch) {
	if (_currentTables && destinationFormat && sourceFormat == ImageFile::argb32Format() && _currentTables->format == *destinationFormat) {
		return convertFast(source, sourceWidth, sourceHeight, sourcePitch, destination, destinationWidth, destinationHeight, destinationPitch, _currentTables);
	}

	warning("ImageConverter::convert(): only the table conversion of ARGB32 images is supported");
	return nullptr;
}

Graphics::PixelFormat ImageFile::argb32Format() {
	return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
}

bool ImageFile::probeJgf(Common::SeekableReadStream *stream, int32 *width, int32 *height, int32 *format) {
	byte header[28];

	if (stream->size() < 28 || stream->read(header, 28) != 28) {
		return false;
	}

	if (memcmp(header, "JGF5", 4) != 0) {
		return false;
	}

	if (width) {
		*width = (int32)READ_LE_UINT32(header + 12);
	}

	if (height) {
		*height = (int32)READ_LE_UINT32(header + 16);
	}

	if (format) {
		*format = (int32)READ_LE_UINT32(header + 8);
	}

	return true;
}

bool ImageFile::loadJgf(Common::SeekableReadStream *stream, int32 *width, int32 *height, Graphics::Surface &surface) {
	byte header[28];

	if (stream->size() < 28 || stream->read(header, 28) != 28) {
		return false;
	}

	if (memcmp(header, "JGF5", 4) != 0) {
		return false;
	}

	int32 format = (int32)READ_LE_UINT32(header + 8);
	int32 imageWidth = (int32)READ_LE_UINT32(header + 12);
	int32 imageHeight = (int32)READ_LE_UINT32(header + 16);
	uint32 rawSize = READ_LE_UINT32(header + 20);

	if (width) {
		*width = imageWidth;
	}

	if (height) {
		*height = imageHeight;
	}

	if (format != 3) {
		warning("ImageFile::loadJgf(): pixel format %d is not supported", format);
		return false;
	}

	if (imageWidth <= 0 || imageHeight <= 0 || imageWidth > 32767 || imageHeight > 32767) {
		warning("ImageFile::loadJgf(): invalid size %dx%d", imageWidth, imageHeight);
		return false;
	}

	uint32 pixelBytes = (uint32)imageWidth * (uint32)imageHeight * 4;
	if (rawSize > pixelBytes) {
		warning("ImageFile::loadJgf(): raw size %u is larger than the image (%u bytes)", rawSize, pixelBytes);
		return false;
	}

	if (rawSize != pixelBytes) {
		warning("ImageFile::loadJgf(): raw size %u differs from the image size %u", rawSize, pixelBytes);
	}

	uint32 dataSize = (uint32)(stream->size() - 28);
	byte *data = new byte[dataSize];
	if (stream->read(data, dataSize) != dataSize) {
		warning("ImageFile::loadJgf(): short read");
		delete[] data;
		return false;
	}

	surface.create((int16)imageWidth, (int16)imageHeight, argb32Format());
	memset(surface.getPixels(), 0, pixelBytes);

	JfxStream *decoder = new JfxStream();
	decoder->decode(data, dataSize, (byte *)surface.getPixels(), rawSize);
	delete decoder;
	delete[] data;
	return true;
}

bool ImageFile::loadConverted(const Common::Path &path, int32 width, int32 height, ImageConverter *converter, Graphics::Surface *destination) {
	Common::SeekableReadStream *stream = JfxStream::loadFile(path);

	if (!stream) {
		return false;
	}

	int32 imageWidth = 0;
	int32 imageHeight = 0;
	int32 format = 0;
	if (!probeJgf(stream, &imageWidth, &imageHeight, &format)) {
		delete stream;
		return false;
	}

	if (width == 0) {
		width = imageWidth;
	}

	if (height == 0) {
		height = imageHeight;
	}

	if (width > destination->w || height > destination->h) {
		warning("ImageFile::loadConverted(): %dx%d does not fit the destination surface", width, height);
		delete stream;
		return false;
	}

	stream->seek(0);

	Graphics::Surface source;
	if (!loadJgf(stream, &imageWidth, &imageHeight, source)) {
		delete stream;
		return false;
	}

	delete stream;

	byte *result = converter->convert((const byte *)source.getPixels(), imageWidth, imageHeight, source.format, 0,
	                                  (byte *)destination->getPixels(), width, height, &destination->format, destination->pitch);
	source.free();
	return result != nullptr;
}

} // End of namespace ZeroComico
