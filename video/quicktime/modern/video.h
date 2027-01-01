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

#include "video/quicktime/modern/errors.h"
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
 * pixels) is tested with a decoder that logs the sample numbers.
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
	 * @param target         Where the picture goes, 0 being the surface of the
	 *                       movie; not looked at when nothing is drawn.
	 */
	virtual QuickTime::ComponentResult decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, bool draw, Layer *target) = 0;

	/**
	 * Forget what was decoded: the next frame is decoded as the first of a
	 * sequence.
	 */
	virtual void reset() = 0;

	/**
	 * Whether the decoder keeps the picture of a frame that it decoded without
	 * drawing until showFrame() asks for it, so that the frames after the one on
	 * show can be decoded before their time.
	 */
	virtual bool canDecodeAhead() const { return false; }

	/**
	 * Draw a frame that was decoded ahead of its time.
	 *
	 * @param sample  The sample counted from 0.
	 * @param target  Where the picture goes, 0 being the surface of the movie.
	 */
	virtual QuickTime::ComponentResult showFrame(uint32 sample, Layer *target) { return kCodecUnimpErr; }

	/**
	 * Draw the frame that was decoded last once more, without decoding it again.
	 * The handler asks for it when the sample on show is asked for again, as after
	 * a change of the matrix, the clip or the graphics mode; a decoder that cannot
	 * draw it again says so and the handler decodes the sample from its key frame.
	 *
	 * @param sample  The sample that was decoded last, counted from 0.
	 * @param target  Where the picture goes, 0 being the surface of the movie.
	 * @return kNoErr when the frame was drawn
	 */
	virtual QuickTime::ComponentResult redrawFrame(uint32 sample, Layer *target) { return kCodecUnimpErr; }
};

/**
 * What a video queue asks of the handler that owns it.
 */
class VideoQueueClient {
public:
	virtual ~VideoQueueClient() {}

	/**
	 * Whether the decoder of the handler keeps frames that are decoded ahead.
	 */
	virtual bool canDecodeAhead() const = 0;

	/** The sample that the decoder decoded last, -1 for none. */
	virtual int32 decodedSample() const = 0;

	/**
	 * The sample that follows another one.
	 *
	 * @param sample   A sample counted from 0.
	 * @param start    Receives the media time at which the next sample starts.
	 * @return the sample, -1 after the last one
	 */
	virtual int32 sampleAfter(int32 sample, QuickTime::TimeValue &start) const = 0;

	/**
	 * Decode the sample that follows the one decoded last, without drawing it.
	 */
	virtual QuickTime::ComponentResult decodeAhead(int32 sample) = 0;
};

/**
 * The look-ahead of the video handler: what is decoded before the display
 * time asks for it, which is what differs between the releases.
 *
 * With an ideal CPU (the default of the options) the picture shown for a
 * movie time does not depend on the queue, only on the frames decoded in
 * order from the key frame; the queue decides when the decoding happens and
 * what a seek or a change of rate leaves ready. 3.0 decodes the sample
 * of the time when the task asks for it and keeps nothing ahead; 4.1.2
 * and 5.02 decode the frames after the one on show before their time when the
 * decoder can hold them, complete them in order and drop the ones that a seek
 * made stale. The handler is given the class that its release uses when it is
 * made.
 */
class VideoQueue {
public:
	virtual ~VideoQueue() {}

	/**
	 * Start again at a time and a rate: a seek, a preroll. What was decoded ahead
	 * is dropped.
	 *
	 * @param mediaTime  The media time, -1 when it is not known.
	 * @param rate       The rate that play is prepared for.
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

	/**
	 * The rate of the movie changed. A turn of the direction drops what was
	 * decoded ahead; a stop or a start keeps it.
	 */
	virtual void setRate(QuickTime::Fixed rate) {}

	/**
	 * Tell the queue which handler it works for.
	 *
	 * @param client           The handler.
	 * @param mediaTimeScale   The time scale of its media.
	 */
	virtual void attach(VideoQueueClient *client, QuickTime::TimeScale mediaTimeScale) {}

	/**
	 * Claim a sample that was decoded ahead: the frames up to it leave the queue.
	 *
	 * @return whether the sample was waiting
	 */
	virtual bool take(int32 sample) { return false; }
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
 * The queue of 4.1.2 and 5.02: while the movie plays forward, the frames after
 * the one on show are decoded ahead, a fraction of a second of media at a time
 * and in order, and each one is completed (shown) when its sample is asked for.
 *
 * Only a decoder that keeps the pictures of the frames that it decoded without
 * drawing them can serve it; for any other the queue stays empty and the
 * frames are decoded when the task asks for them.
 */
class AsyncVideoQueue : public VideoQueue {
public:
	AsyncVideoQueue() : _client(nullptr), _rate(0), _timeScale(0) {}

	void prime(QuickTime::TimeValue mediaTime, QuickTime::Fixed rate) override;
	uint service(QuickTime::TimeValue mediaTime) override;
	void flush() override { _ahead.clear(); }
	uint pending() const override { return _ahead.size(); }
	void setRate(QuickTime::Fixed rate) override;
	void attach(VideoQueueClient *client, QuickTime::TimeScale mediaTimeScale) override {
		_client = client;
		_timeScale = mediaTimeScale;
	}
	bool take(int32 sample) override;

private:
	VideoQueueClient *_client;
	QuickTime::Fixed _rate;
	QuickTime::TimeScale _timeScale;
	Common::Array<int32> _ahead;   // The samples decoded ahead, in the order of decoding.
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
 * goes. A time in an empty edit shows nothing: the area of the track is
 * erased by the movie.
 *
 * The matrix of the track, its clip, its matte and its graphics mode reach the
 * sequence as they change, so the handler draws into the movie with all of
 * them; only a handler that asks for a picture of its own (kHandlerNeedsBuffer)
 * is drawn into a layer, which the movie puts in place. The picture of a
 * sample is scaled to the size of the track. The sample on show that is asked
 * for again, as after a change of the matrix, is drawn from the picture that
 * the sequence holds when it has one, and decoded again from its key frame
 * when it has not. The key frames come from the sync sample table; a track
 * without one has only key frames.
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
	 * The sample on show, counted from 0; -1 when there is none: nothing was drawn
	 * since the handler was activated, or the time left the media.
	 */
	int32 shownSample() const { return _shownSample; }

	/**
	 * The sample that the decoder decoded last, counted from 0: the one that the
	 * next delta frame continues from; -1 when it starts again at a key frame.
	 */
	int32 decodedSample() const { return _decodedSample; }

	/** The queue that the release chose. */
	VideoQueue &queue() { return *_queue; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;
	void endOfMedia() override;

private:
	class IcmDecoder;
	class QueueBridge;

	Common::ScopedPtr<VideoQueue> _queue;
	Common::ScopedPtr<FrameDecoder> _decoder;
	Common::ScopedPtr<QueueBridge> _bridge;
	int32 _shownSample;
	int32 _decodedSample;

	QuickTime::ComponentResult decodeThrough(uint32 sample, Layer *target);
	QuickTime::ComponentResult decodeOne(uint32 sample, bool draw, Layer *target);
};

/**
 * The component of the video handler for the release.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createVideoHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
