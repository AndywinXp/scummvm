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

#ifndef VIDEO_QUICKTIME_MODERN_VIDEO_H
#define VIDEO_QUICKTIME_MODERN_VIDEO_H

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/media.h"

namespace QuickTimeModern {

static const QuickTime::OSType kVideoMediaType = MKTAG('v', 'i', 'd', 'e');

/**
 * What the video handler decodes through: one sample into a layer.
 *
 * The implementation of the handler is built on a DecompressionSequence of the
 * ICM, one per sample description. The interface exists so that the order in
 * which samples are decoded (the part of the handler that does not depend on
 * pixels) is tested with a recorder that logs the sample numbers, and so that
 * the handler is written before the ICM can produce pixels.
 */
class FrameDecoder {
public:
	virtual ~FrameDecoder() {}

	/**
	 * Decode one sample.
	 *
	 * @param sample         The sample counted from 0, for logs.
	 * @param descriptionId  The sample description of the sample.
	 * @param data           The compressed data of the sample.
	 * @param draw           Whether the pixels are wanted: false for the frames
	 *                       that only build the reference of the next one.
	 * @param target         Where the picture goes; 0 when nothing is drawn.
	 */
	virtual QuickTime::ComponentResult decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, bool draw, Layer *target) = 0;

	/**
	 * Forget what was decoded: the next frame is decoded as the first of a
	 * sequence.
	 */
	virtual void reset() = 0;
};

/**
 * The look-ahead of the video handler: what is decoded before the display
 * time asks for it, which is what differs between the releases.
 *
 * With an ideal CPU (the default of the options) the picture shown for a
 * movie time does not depend on the queue, only on the frames decoded in
 * order from the key frame; the queue decides when the decoding happens and
 * what a seek or a change of rate leaves ready. 3.0 decodes the sample
 * of the time when the task asks for it and keeps the frame in flight; 4.1.2
 * and 5.02 decode ahead by a look-ahead duration, complete the frames in
 * order and drop the ones a seek made stale. The handler is given the class
 * that its release uses when it is made.
 */
class VideoQueue {
public:
	virtual ~VideoQueue() {}

	/**
	 * Start again at a time and a rate: a seek, a preroll, a change of rate.
	 * What was decoded ahead is dropped.
	 */
	virtual void prime(QuickTime::TimeValue mediaTime, QuickTime::Fixed rate) = 0;

	/**
	 * Decode what is due ahead of a media time in the direction of play.
	 *
	 * @return the number of frames that were decoded
	 */
	virtual uint service(QuickTime::TimeValue mediaTime) = 0;

	/** Drop every frame that is waiting. */
	virtual void flush() = 0;

	/** The number of frames that are decoded and not yet shown. */
	virtual uint pending() const = 0;
};

/**
 * The queue of 3.0: nothing is decoded ahead of the task that asks.
 */
class SyncVideoQueue : public VideoQueue {
public:
	void prime(QuickTime::TimeValue mediaTime, QuickTime::Fixed rate) override {}
	uint service(QuickTime::TimeValue mediaTime) override { return 0; }
	void flush() override {}
	uint pending() const override { return 0; }
};

/**
 * The queue of 4.1.2 and 5.02: frames are decoded ahead and completed in
 * order (the asynchronous decoding of the original, run synchronously inside
 * the task, so that completion callbacks fire before the task returns).
 */
class AsyncVideoQueue : public VideoQueue {
public:
	AsyncVideoQueue() : _pending(0) {}

	void prime(QuickTime::TimeValue mediaTime, QuickTime::Fixed rate) override {}
	uint service(QuickTime::TimeValue mediaTime) override { return 0; }
	void flush() override { _pending = 0; }
	uint pending() const override { return _pending; }

private:
	uint _pending;
};

/**
 * The video media handler, {'mhlr', 'vide', 'appl'}: shows the sample of a
 * video track that the movie time asks for.
 *
 * For a time the handler maps the movie time to the media time, finds the
 * sample, and decodes from the key frame at or before it up to the sample,
 * in order, through a DecompressionSequence of the ICM (a frame already
 * decoded in the same sequence continues from the one after it: the delta
 * frames of a forward play, and a seek forward within a key frame interval).
 * Only the last frame is drawn into the movie; a frame that fails to decode
 * leaves the previous image. A sample whose description is not the one of
 * the open sequence is decoded in the sequence of its own description, which
 * is begun when the description is first used and ended when the handler
 * goes. A track that is not visible (kTaskVisible clear) decodes only what
 * the frames it shows depend on. A time in an empty edit shows nothing: the
 * area of the track is erased by the movie.
 *
 * The matrix and the clip of the track reach the sequence as the display
 * state changes; the matte, the graphics mode and the opcolor too. The key
 * frames come from the sync sample table; a track without one has only key
 * frames.
 */
class VideoMediaHandler : public GenericMediaHandler {
public:
	/**
	 * @param queue  The look-ahead of the release; the handler owns it.
	 */
	explicit VideoMediaHandler(VideoQueue *queue);
	~VideoMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kVideoMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override;
	QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) override;
	void timeJumped() override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override { return characteristic == kVisualCharacteristic; }

	/**
	 * Decode through another decoder than the one of the ICM (a test seam); the
	 * handler takes it. Call it before initialize(): a handler that has no
	 * decoder at that point makes the one of the ICM.
	 */
	void setFrameDecoder(FrameDecoder *decoder) { _decoder.reset(decoder); }

	/**
	 * The sample on show, counted from 0; -1 when none was drawn since the last
	 * seek.
	 */
	int32 shownSample() const { return _shownSample; }

	/** The queue that the release chose. */
	VideoQueue &queue() { return *_queue; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	Common::ScopedPtr<VideoQueue> _queue;
	Common::ScopedPtr<FrameDecoder> _decoder;
	int32 _shownSample;
	int32 _decodedSample;
};

/**
 * The component of the video handler for the release.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createVideoHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
