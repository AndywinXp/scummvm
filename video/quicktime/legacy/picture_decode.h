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

#ifndef VIDEO_QUICKTIME_LEGACY_PICTURE_DECODE_H
#define VIDEO_QUICKTIME_LEGACY_PICTURE_DECODE_H

#include "common/ptr.h"
#include "graphics/managed_surface.h"
#include "graphics/pixelformat.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/display.h"
#include "video/quicktime/legacy/picture.h"
#include "video/quicktime/legacy/picture_nodes.h"

namespace QuickTimeLegacy {

/** Describe the image of a node as the sample description of a video track. */
void describeNode(const PictureNode &node, QuickTime::SampleDescription &entry);

/** The layout of bitmaps that a display asks the decompressors for. */
uint8 bitmapTypeOf(const QuickTime::DisplayModel &display, Version version);

/**
 * The surface of an image in the layout that a decompressor writes: indices,
 * X1R5G5B5 words, red, green and blue, or alpha, red, green and blue.
 */
Graphics::PixelFormat rawFormatOf(uint16 wantedPixelSize);

class VideoDescription;

/**
 * The decompressor of an image that writes its own layout (raw output): the way
 * the pictures of a movie and the DIBs of a picture read the pixels of an image.
 *
 * The decoder is opened for the description of a node. It keeps the decoded
 * image, so that a sample that builds on the one before it is decoded after it.
 */
class RawNodeDecoder {
public:
	explicit RawNodeDecoder(PictureHost &host);
	~RawNodeDecoder();

	/**
	 * Find the decompressor of the description of a node.
	 *
	 * 2.12 answers an error of the sample description when the decompressor
	 * cannot be set up, 1.1 and 2.01 the error 'invalid track'.
	 *
	 * @return 0, or the error
	 */
	int32 open(const PictureNode &node);

	/** The size in bits of the pixels that the decompressor writes. */
	uint16 wantedDepth() const { return _wantedDepth; }

	/**
	 * Decompress a sample: rows 0 up to the height of the description.
	 *
	 * @param frameNumber  The number of the sample, for the codecs that keep
	 *                     state from one to the next.
	 */
	int32 decode(const byte *data, uint32 size, int32 frameNumber);

	Graphics::ManagedSurface &surface() { return _frame; }

private:
	PictureHost &_host;
	QuickTime::DisplayModel _display;
	QuickTime::FrameConverter _converter;
	QuickTime::SampleDescription _entry;
	Common::ScopedPtr<VideoDescription> _description;
	Graphics::ManagedSurface _frame;
	QuickTime::DecompressRequest _request;
	uint16 _wantedDepth;
	uint16 _height;
};

} // End of namespace QuickTimeLegacy

#endif
