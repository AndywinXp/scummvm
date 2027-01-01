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

#ifndef VIDEO_QUICKTIME_CODECS_QT_CODECS_H
#define VIDEO_QUICKTIME_CODECS_QT_CODECS_H

#include "image/codecs/codec.h"

#include "video/quicktime/codecs/codec_component.h"

namespace QuickTime {

/**
 * Base of the decoders of the built-in set.
 *
 * The module of a release does not decode the same way for raw output and for
 * the bitmap of a display (the Apple Video module of 2.12 has a defect in its
 * raw decoder only), so the adapter says how the frames leave before it
 * decodes them.
 */
class QtCodec : public Image::Codec {
public:
	/**
	 * Tells the decoder how the frames leave, before the first one is decoded.
	 *
	 * @param type        Raw or bitmap output.
	 * @param bitmapType  The layout of the display for bitmap output, a BitmapType.
	 */
	virtual void setOutput(OutputType type, uint8 bitmapType) {}

	/**
	 * Puts back the display pixels that the converter cannot make.
	 *
	 * The adapter calls it after it converted the rows [top, bottom) of a frame
	 * to the display at full size. Some modules write a few of those pixels
	 * differently from the shared kernels.
	 */
	virtual void adjustDisplay(Graphics::Surface &display, int top, int bottom) {}
};

/**
 * @name Decoders of the built-in set
 *
 * Each one wraps the ScummVM decoder of its format, or is a small decoder of
 * its own, and does around it what the module of the release does. A damaged
 * sample is refused with a null frame instead of reaching the ScummVM decoder,
 * which would stop the program, and the behaviours of the release that change
 * pixels are applied. After a refusal the frame of the last good sample stays
 * in place.
 */
//@{
Image::Codec *createCinepakCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createRpzaCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createRleCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createSmcCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createRawCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
//@}

} // End of namespace QuickTime

#endif
