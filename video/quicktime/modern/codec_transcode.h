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

#ifndef VIDEO_QUICKTIME_MODERN_CODEC_TRANSCODE_H
#define VIDEO_QUICKTIME_MODERN_CODEC_TRANSCODE_H

#include "common/scummsys.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

/** The type of the image transcoder components ('imtc'). */
static const QuickTime::OSType kImageTranscoderComponentType = MKTAG('i', 'm', 't', 'c');

/**
 * The selectors of the image transcoder components: a transcoder makes the
 * description and the frames of a format that no codec decodes into those of a
 * format that one does. The subtype of its component is the format that it
 * takes, its manufacturer the format that it makes.
 */
enum ImageTranscoderSelector {
	kImageTranscoderConvertDescription = 1, // params: ImageTranscoderDescriptionParams *
	kImageTranscoderTranscodeFrame = 2,     // params: ImageTranscoderFrameParams *
	kImageTranscoderDisposeFrame = 3,       // params: the result of TranscodeFrame
	kImageTranscoderFlush = 4               // no params: the next frame is the first of a new sequence
};

/** The parameter block of kImageTranscoderConvertDescription. */
struct ImageTranscoderDescriptionParams {
	const QuickTime::SampleDescription *source;
	QuickTime::SampleDescription *destination;
	const byte *data;    // The first frame, when the sequence has it; 0 for none.
	uint32 size;

	ImageTranscoderDescriptionParams() : source(nullptr), destination(nullptr), data(nullptr), size(0) {}
};

/** The parameter block of kImageTranscoderTranscodeFrame. */
struct ImageTranscoderFrameParams {
	const byte *data;
	uint32 size;
	byte *result;        // The frame that was made, which DisposeFrame frees.
	uint32 resultSize;

	ImageTranscoderFrameParams() : data(nullptr), size(0), result(nullptr), resultSize(0) {}
};

/**
 * The typed base of the image transcoder components, {'imtc', from, to}: it decodes the
 * selectors above and calls typed virtuals. What a sequence keeps of the description that it was
 * made for belongs to the instance and is found through Component::storage.
 */
class ImageTranscoder : public QuickTime::Component {
public:
	/**
	 * Make the description of the frames that the transcoder answers of the description of the
	 * frames that it takes.
	 */
	virtual QuickTime::ComponentResult convertDescription(QuickTime::ComponentInstance *instance, const QuickTime::SampleDescription &source,
		QuickTime::SampleDescription &destination, const byte *data, uint32 size) = 0;

	/** Make a frame of the new format of a frame of the old one. */
	virtual QuickTime::ComponentResult transcodeFrame(QuickTime::ComponentInstance *instance, const byte *data, uint32 size, byte *&result, uint32 &resultSize) = 0;

	/** Free a frame that transcodeFrame made. */
	virtual void disposeFrame(QuickTime::ComponentInstance *instance, byte *frame) = 0;

	/** Forget what the description that was converted last said. */
	virtual void flush(QuickTime::ComponentInstance *instance) = 0;

	bool canDo(int16 selector) const override;
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;
};

/**
 * Register the transcoders that the releases have: the uncompressed bitmaps of AVI files, which
 * have their rows from the bottom and their colours as blue, green and red, into the format of
 * QuickTime.
 *
 * @return how many transcoders were registered
 */
uint registerModernTranscoders(QuickTime::ComponentManager &manager, QuickTime::Version version);

} // End of namespace QuickTimeModern

#endif
