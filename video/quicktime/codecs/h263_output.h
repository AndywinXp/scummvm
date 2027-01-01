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

#ifndef VIDEO_QUICKTIME_CODECS_H263_OUTPUT_H
#define VIDEO_QUICKTIME_CODECS_H263_OUTPUT_H

#include "common/array.h"
#include "common/noncopyable.h"
#include "common/scummsys.h"
#include "graphics/surface.h"

#include "video/quicktime/codecs/h263_decoder.h"
#include "video/quicktime/common/pixel/yuv.h"

namespace QuickTime {

/**
 * The way that a release of QuickTime turns the pictures of the H.263 decoder into red, green and
 * blue.
 */
enum H263OutputStyle {
	kH263ComponentVideo,   // The planes go to the converter of packed component video of the engine, as they are.
	kH263Direct,           // The planes go to the converter of the decoder as they are, which skips the blocks that the picture did not code.
	kH263Deblocked,        // The edges between the blocks are smoothed, then the planes go to the converter of the decoder.
	kH263Filtered          // A median filter runs over the luma of the macroblocks that were predicted with a quantizer above eight, then as the one before.
};

/**
 * The picture that the H.263 decoder shows: the planes of its pictures turned into 32 bit pixels.
 *
 * The later releases do not convert the blocks of the macroblocks that a picture
 * did not code when the picture before was shown, where the pixels of them are
 * already: the filters of the picture would not give the same ones.
 */
class H263Output : public Common::NonCopyable {
public:
	/**
	 * @param width   The part of the pictures that is shown: a multiple of 8, at most the width of
	 *                the pictures.
	 * @param height  The height of the part of the pictures that is shown, as for the width.
	 */
	H263Output(H263OutputStyle style, int width, int height);
	~H263Output();

	/**
	 * Shows the last picture of a decoder.
	 *
	 * @param all      Whether every block is converted; else the ones that the
	 *                 picture marks as not coded stay as they are.
	 */
	void update(const H263Decoder &decoder, bool all);

	/**
	 * Changes the way that the pictures are converted, from the next one on.
	 */
	void setStyle(H263OutputStyle style) { _style = style; }
	H263OutputStyle style() const { return _style; }

	/**
	 * Makes the pictures of component video the levels of grey of the luma, for a display of one bit.
	 */
	void setGrey(bool grey) { _grey = grey; }

	/** The pixels: 32 bits with red, green and blue in the three low bytes. */
	const Graphics::Surface &surface() const { return _surface; }

	static Graphics::PixelFormat pixelFormat();

private:
	void convertComponentVideo(const H263Decoder &decoder);
	void convertBlocks(const H263Decoder &decoder, bool all);

	H263OutputStyle _style;
	bool _grey;
	int _width;
	int _height;
	YuvToRgb _componentVideo;
	int16 _redFromCr[256];
	int16 _blueFromCb[256];
	int16 _greenFromCb[256];
	int16 _greenFromCr[256];
	Common::Array<byte> _planes[3];   // A copy of the picture that the filters change.
	Graphics::Surface _surface;
};

} // End of namespace QuickTime

#endif
