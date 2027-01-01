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
#include "video/quicktime/common/atoms.h"

namespace QuickTime {

/**
 * What a decoder that picks the entries of a display of 256 colours needs to know of the display.
 *
 * The dither lookup has a number for each colour cell, made of 5 bits of red, 5 of green and the 4
 * high bits of blue; the number holds the four entries that dither that colour, one in each byte.
 */
struct DisplayEntries {
	const byte *palette;  // Red, green and blue bytes of the entries.
	uint colors;          // The number of entries.
	const uint32 *dither; // The dither lookup of the display.
	uint misalignment;    // The address of the first pixel in the memory of the display, modulo 8.
	int columns;          // The size of the rectangle that the picture is drawn in; 0 for the picture as it is.
	int rows;
	int32 xScale;         // The factors that stretch the part of the picture that is drawn to that rectangle, 16.16 numbers.
	int32 yScale;
	Common::Rect source;  // The part of the picture that is drawn.

	DisplayEntries() : palette(nullptr), colors(0), dither(nullptr), misalignment(0), columns(0), rows(0), xScale(0x10000), yScale(0x10000) {}
};

/**
 * Base of the decoders of the built-in set.
 *
 * The module of a release does not decode the same way for raw output and for
 * the bitmap of a display (the Apple Video module of 2.12 has a defect in its
 * raw decoder only), so the adapter says how the frames leave before it
 * decodes them.
 */
struct ScaledDraw;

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
	 * Tells the decoder how many rows the segments of 64 KiB of the bitmap of the display hold, before every frame.
	 *
	 * @param rows  The rows of a segment, 0 when the bitmap is not written in segments.
	 */
	virtual void setSegmentRows(uint rows) {}

	/**
	 * Tells the decoder the pixel size that the destination asks for, before every frame: 8, 16 or 32.
	 *
	 * A decoder that writes pixels of the size that the destination wants (an indexed one for 8 bits, red,
	 * green and blue otherwise) takes it from here.
	 *
	 * @param size  The wanted pixel size, as the decompressor answered it.
	 */
	virtual void setWantedPixelSize(uint16 size) {}

	/**
	 * Tells the decoder the accuracy of the sequence, before every frame.
	 *
	 * @param accuracy  The accuracy of the sequence, 512 being the normal one.
	 */
	virtual void setAccuracy(uint32 accuracy) {}

	/**
	 * Tells the decoder that the picture is drawn to a display of 1, 2 or 4 bits, before every frame.
	 *
	 * @param lowDepth  True when the words of the picture are converted to the colours of such a display.
	 */
	virtual void setLowDepthDisplay(bool lowDepth) {}

	/**
	 * Puts back the display pixels that the converter cannot make.
	 *
	 * The adapter calls it after it converted the rows [top, bottom) of a frame
	 * to the display at full size. Some modules write a few of those pixels
	 * differently from the shared kernels.
	 *
	 * @param display    The display that was written.
	 * @param frame      The picture of the decoder that was converted.
	 * @param info       What the converter knew about the pixels of the frame.
	 * @param converter  The converter that made the display, to make pixels of the frame again.
	 */
	virtual void adjustDisplay(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) {}

	/**
	 * Gives the decoder the extension atoms of the sample description, before the first frame.
	 *
	 * Some formats keep the parameters of the stream there. An atom is a 32 bit
	 * size that includes its own eight bytes, a four character type and the data.
	 *
	 * @param extensions  The atoms that follow the fixed part of the description.
	 */
	virtual void setDescriptionExtensions(const byte *extensions, uint32 size) {}

	/**
	 * Gives the decoder the colour table of the sample description, before every frame.
	 *
	 * @param palette  Red, green and blue bytes of the entries, null for a description without
	 *                 a table.
	 * @param colors   The number of entries.
	 */
	virtual void setDescriptionPalette(const byte *palette, uint colors) {}

	/**
	 * Gives the decoder the colour table that the sample description holds, with its 16 bit components,
	 * before every frame.
	 *
	 * @param table  The table, null for a description that holds none.
	 */
	virtual void setDescriptionColorTable(const ColorTable *table) {}

	/**
	 * The number of rows of the last frame that its sample reached.
	 *
	 * A sample that is shorter than its picture converts only the rows that it covers, and the
	 * rows below are left to the destination as they are. A decoder that always makes the whole
	 * picture answers a negative number.
	 */
	virtual int rowsDecoded() const { return -1; }

	/**
	 * Decodes a frame into the entries of a display of 256 colours.
	 *
	 * Some decoders do not hand out colours for the engine to dither: they pick
	 * the entry of every pixel themselves. A frame that changes only part of the
	 * picture leaves the entries of the rest as they were.
	 *
	 * @param stream   The compressed frame.
	 * @param display  The display that the entries are for.
	 * @return The picture, one entry to a byte, or null for a damaged frame and for a
	 *         decoder that does not write entries.
	 */
	virtual const Graphics::Surface *decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) { return nullptr; }

	/**
	 * Decodes a frame and draws it scaled and cut into a destination, as the decompressor of component
	 * video makes it for a scaled copy.
	 *
	 * @return false for a decoder that does not draw scaled, or an error
	 */
	virtual bool drawScaled(Common::SeekableReadStream &stream, const ScaledDraw &draw, Graphics::Surface &destination) { return false; }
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
Image::Codec *createDmb1Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createAvrCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createMsvcCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createFlicCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createYuv2Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);

/**
 * The samples of a picture of component video: the luma of every pixel and the chroma of every pair
 * of pixels.
 */
class YuvSamples {
public:
	virtual ~YuvSamples() {}

	/**
	 * @param row     The row of the picture.
	 * @param column  The column of the pixel.
	 * @return false for a pixel that the picture does not have
	 */
	virtual bool luma(int32 row, int32 column, int &value) const = 0;

	/**
	 * @param pair  The number of the pair of pixels, the pixels 2 * pair and 2 * pair + 1.
	 * @param cb    Receives the blue chroma, from -128 to 127.
	 * @param cr    Receives the red chroma, from -128 to 127.
	 * @return false for a pair that the picture does not have
	 */
	virtual bool chroma(int32 row, int32 pair, int &cb, int &cr) const = 0;
};

/**
 * Draw a picture of component video scaled to the pixels of a destination, the way the decompressor
 * of component video makes the picture of a scaled copy of normal accuracy.
 *
 * The picture is sampled at positions that start a little inside its first pixel and move by the
 * inverse of the scale, so that the last pixel of the destination falls inside the picture. Pairs
 * of destination pixels share the chroma of the first of them; where the pairs start depends on
 * the address of the first pixel that is written.
 *
 * @param samples      The picture.
 * @param width        The width of the picture, as the description says.
 * @param height       The height of the picture, as the description says.
 * @param source       The part of the picture that is drawn.
 * @param target       Where the part lands; it holds the pixels that are drawn and the ones that the
 *                     destination cuts.
 * @param visible      The pixels of the target that are written, a part of it.
 * @param xScale       The horizontal scale, 16.16, positive.
 * @param yScale       The vertical scale, 16.16, positive.
 * @param destination  The pixels of the visible part, its first pixel being the corner of it.
 * @return false when the destination has no layout that the function writes
 */
bool drawYuvScaled(const YuvSamples &samples, uint16 width, uint16 height, const Common::Rect &source, const Common::Rect &target,
	const Common::Rect &visible, Fixed xScale, Fixed yScale, Graphics::Surface &destination);

/**
 * The quotient of two numbers as a 16.16 number, as the fixed point division of QuickTime makes it.
 */
int32 fixedPointQuotient(int32 numerator, int32 denominator);

/** Where a scaled picture goes: the geometry of drawYuvScaled. */
struct ScaledDraw {
	Common::Rect source;
	Common::Rect target;
	Common::Rect visible;
	Fixed xScale;
	Fixed yScale;
	uint32 dataSize;   // The size of the data of a frame that the description says, 0 for none.

	ScaledDraw() : xScale(0x10000), yScale(0x10000), dataSize(0) {}
};

/**
 * Draw the packed 4:2:2 picture of a 'yuv2' sample scaled to a destination.
 */
bool drawYuv2Scaled(const byte *data, uint32 size, uint16 width, uint16 height, const ScaledDraw &draw, Graphics::Surface &destination);
Image::Codec *createSvq1Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createIndeo3Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createIndeo4Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createH263Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createBmpCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
Image::Codec *createGifCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version);
//@}

/**
 * The pixel size that the Windows bitmap decompressor of a release asks for.
 *
 * A bitmap of 1, 4 or 8 bits with the colour table 33, 36 or 40 is a grey one, which the pixel
 * size says by adding 32; a bitmap of 24 bits is drawn at 32.
 */
uint16 bmpWantedPixelSize(uint16 depth, int clutId, Version version);

/**
 * Whether the Windows bitmap decompressor of a release takes a description of
 * this depth.
 */
bool bmpAcceptsDepth(uint16 depth, Version version);

/**
 * Whether the Windows bitmap decompressor can go on with the samples of a second description
 * after those of the first.
 *
 * Release 5.02 asks for the same depth, colour table and way of coding; the earlier ones do not
 * ask the decompressor.
 */
bool bmpDescriptionsEquivalent(const SampleDescription &first, const SampleDescription &second, Version version);

/**
 * @name Components of the Photo-JPEG and Indeo modules
 *
 * The Photo-JPEG module is a codec adapter over a decoder of its own, with the band sizes of the
 * module. The Indeo modules have a component of their own: for some displays they write the pixels
 * of the display with tables of their own, which the protocol of the adapter has no room for.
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
