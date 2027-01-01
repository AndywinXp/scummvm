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

	/**
	 * Gives the decoder the extension atoms of the sample description, before the first frame.
	 *
	 * Some formats keep the parameters of the stream there. An atom is a 32 bit
	 * size that includes its own eight bytes, a four character type and the data.
	 *
	 * @param extensions  The atoms that follow the fixed part of the description.
	 */
	virtual void setDescriptionExtensions(const byte *extensions, uint32 size) {}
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
Image::Codec *createJpegCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createMjpaCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createMjpbCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createMsvcCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createFlicCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createYuv2Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createSvq1Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createIndeo3Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createIndeo4Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createH263Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
//@}

/**
 * @name Components of the Photo-JPEG and Indeo modules
 *
 * The Photo-JPEG module is a codec adapter over a decoder of its own, with the band sizes of the module. The Indeo
 * modules have a component of their own: for some displays they write the pixels of the display with tables of
 * their own, which the protocol of the adapter has no room for.
 */
//@{
Component *createJpegComponent(const CodecProfile &profile, Version version);
Component *createIndeo3Component(const CodecProfile &profile, Version version);
Component *createYvu9Component(const CodecProfile &profile, Version version);
//@}

/**
 * The decoder of Sorenson Video 3, a codec of QuickTime 5.
 *
 * It makes 32 bit pixels. The stream needs the sequence header of the sample
 * description, which the decoder takes from the extension atoms
 * (QtCodec::setDescriptionExtensions) before the first frame.
 */
Image::Codec *createSvq3Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);

} // End of namespace QuickTime

#endif
