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

#include "video/quicktime/modern/effect_sources.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/media.h"

namespace QuickTimeModern {

static const QuickTime::OSType kVideoMediaType = MKTAG('v', 'i', 'd', 'e');

struct DecodedFrame {
	bool usedImageBuffer;    // The frame went through the picture of the codec instead of straight into the target.
	bool sequenceSensitive;  // The codec of the sequence wants its frames in order.
	uint16 completion;       // The IcmCompletion bits that the codec answered.

	DecodedFrame() : usedImageBuffer(false), sequenceSensitive(false), completion(0) {}
};

/**
 * What the video handler decodes through: one sample into a layer.
 *
 * The implementation of the handler is built on a DecompressionSequence of the
 * ICM, one per sample description. The interface exists so that the order in
 * which samples are decoded and the flags that they are decoded with (the part
 * of the handler that does not depend on pixels) are tested with a decoder that
 * logs them.
 */
class FrameDecoder {
public:
	virtual ~FrameDecoder() {}

	/**
	 * Decode one sample.
	 *
	 * @param sample            The sample counted from 1, which is the number that
	 *                          the codec is given.
	 * @param flags             IcmFrameFlag bits.
	 * @param target            Where the picture goes, 0 being the surface of the
	 *                          movie; not looked at when nothing is drawn.
	 * @return kNoErr, kCodecWouldOffscreenErr for a frame that had to go through
	 *         the picture of the codec although the flags forbade it,
	 *         kCodecNothingToBlitErr for a frame with nothing to draw, or the error
	 *         of the codec
	 */
	virtual QuickTime::ComponentResult decodeFrame(uint32 sample, uint32 descriptionId, const Common::Array<byte> &data, uint32 flags, Layer *target,
		DecodedFrame &frame) = 0;

	/**
	 * Get ready to decode the samples of a description: make the sequence, so
	 * that the codec is asked what it wants before the first frame.
	 *
	 * @param data           The data of a sample of it, which the codec is shown.
	 * @param target         Where the pictures will go.
	 */
	virtual QuickTime::ComponentResult prepare(uint32 descriptionId, const Common::Array<byte> &data, Layer *target) { return QuickTime::kNoErr; }

	/**
	 * Draw the picture that the decoder holds in its image buffer once more,
	 * without decoding anything: the sample that was decoded into it last.
	 *
	 * @param flags   IcmFrameFlag bits.
	 * @param target  Where the picture goes, 0 being the surface of the movie.
	 * @return kNoErr when the picture was drawn
	 */
	virtual QuickTime::ComponentResult redrawFrame(uint32 flags, Layer *target) { return kCodecUnimpErr; }

	/**
	 * Whether the codec that decoded last has frames that depend on the ones
	 * before it.
	 */
	virtual bool temporalCodec() const { return true; }

	/**
	 * Set the accuracy of the decoding, 512 being the normal one and 1024 the high one.
	 */
	virtual void setAccuracy(uint32 accuracy) {}

	/**
	 * Forget what was decoded: the next frame is decoded as the first of a
	 * sequence.
	 */
	virtual void reset() = 0;
};

/**
 * The video media handler, {'mhlr', 'vide', 'appl'}: shows the sample of a
 * video track that the movie time asks for.
 *
 * The handler serves the tasks of the movie itself: it does not look at
 * the sample on show as the generic handler does, it works on a queue of the
 * samples that follow the movie time, a second of the movie at the speed of
 * play. A task decodes what the time asks for from that queue, in order: a sample after
 * the one that was drawn or the one that the codec decoded last continues from
 * it, any other starts at the key frame that it depends on. A chain that is
 * drawn at once (a stopped seek, a scrub, the frames of a play) is decoded
 * straight into the movie, frame by frame; the chains that are walked to bring the
 * codec up to date (a preroll, a reverse play, a chain that cannot be drawn
 * directly) are decoded into the picture of the codec without drawing, and the
 * target is drawn from that picture. The handler knows two positions of the
 * decoder: the sample that was drawn last, and the sample whose picture is in
 * the image buffer, which a redisplay can draw without decoding.
 *
 * The matrix of the track, its clip, its matte and its graphics mode reach the
 * sequence as they change, so the handler draws into the movie with all of
 * them; only a handler that asks for a picture of its own (kHandlerNeedsBuffer)
 * is drawn into a layer, which the movie puts in place. The picture of a
 * sample is scaled to the size of the track. A time in an empty edit shows
 * nothing: the area of the track is erased by the movie.
 *
 * The movie is always drawn into a picture of its own, never the screen, so the
 * handler decodes every sample of its queue and never schedules a frame to a
 * later time. A decoder that is ideal never takes the time of the movie to decode
 * (the default of the options), so a frame is never skipped for being late
 * unless the options ask for it.
 */
class VideoMediaHandler : public GenericMediaHandler {
public:
	/**
	 * @param version  The release; the task of the handler differs between them.
	 */
	explicit VideoMediaHandler(QuickTime::Version version);
	~VideoMediaHandler() override;

	QuickTime::OSType mediaType() const override { return kVideoMediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override;
	QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) override;
	void prerollDone() override;
	void timeJumped() override;
	void setPlayHints(uint32 hints, uint32 mask) override;
	void displayStateChanged(bool matrix, bool clip) override;
	void graphicsModeChanged() override;
	void trackEdited() override;
	QuickTime::ComponentResult task(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result) override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override { return characteristic == kVisualCharacteristic; }
	FrameDataSource *frameDataSource() override { return &_frames; }
	void trackReferencesChanged() override;
	bool givesRawSamples() const override { return true; }
	void getTrackOpaque(bool &opaque, bool &usesComposite) const override;
	bool drawsOver() const override { return _drawsOver; }

	/**
	 * Decode through another decoder than the one of the ICM (a test seam); the
	 * handler takes it. Call it before initialize(): a handler that has no
	 * decoder at that point makes the one of the ICM.
	 */
	void setFrameDecoder(FrameDecoder *decoder) { _decoder.reset(decoder); }

	/**
	 * The sample that was drawn last, counted from 0; -1 when there is none.
	 */
	int32 shownSample() const { return _drawnSample - 1; }

	/**
	 * The sample that the decoder decoded last, counted from 0: the one that the
	 * next delta frame continues from; -1 when it starts again at a key frame.
	 */
	int32 decodedSample() const { return _decodeOrder - 1; }

	/**
	 * The sample whose picture is in the image buffer of the codec, counted
	 * from 0; -1 for none.
	 */
	int32 referenceSample() const { return _referenceSample - 1; }

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;

private:
	class IcmDecoder;

	/** What an effect on another track takes of the frames of this one. */
	class FrameSource : public FrameDataSource {
	public:
		explicit FrameSource(VideoMediaHandler &handler) : _handler(handler) {}

		int32 frameAtMovieTime(QuickTime::TimeValue movieTime) const override;
		QuickTime::ComponentResult readFrame(uint32 frame, Common::Array<byte> &data, uint32 &descriptionId) override;
		const QuickTime::SampleDescription *frameDescription(uint32 descriptionId) const override;
		bool keyFrameAtOrBefore(uint32 frame, uint32 &key) const override;
		bool frameDuration(uint32 frame, QuickTime::TimeValue &duration, QuickTime::TimeScale &scale) const override;

	private:
		VideoMediaHandler &_handler;
	};

	/**
	 * A sample of the queue: when it is shown and what the decoder has done
	 * with it.
	 */
	struct QueueEntry {
		int32 id;                          // Counts the entries in the order of the queue, for ever.
		int32 sample;                      // Counted from 1.
		QuickTime::TimeValue displayTime;  // Movie time: where the sample starts.
		QuickTime::TimeValue duration;     // Movie time.
		bool sync;                         // A key frame.
		bool endOfSegment;                 // The samples before it, in the order of play, are of another piece of the movie.
		bool beforeEdit;                   // 4.1.2 and later: it starts before the media time of its edit.
		bool completed;
		bool submitted;
		bool reference;                    // It was decoded to build the picture of the codec, not to be drawn.

		QueueEntry() : id(0), sample(0), displayTime(0), duration(0), sync(false), endOfSegment(false), beforeEdit(false), completed(false),
			submitted(false), reference(false) {}
	};

	/** The edit that the queue works in. */
	struct EditSpan {
		int32 index;                       // Counted from 1, 0 for none.
		QuickTime::TimeValue start;        // Movie time.
		QuickTime::TimeValue end;
		QuickTime::TimeValue mediaTime;
		QuickTime::Fixed rate;

		EditSpan() : index(0), start(-1), end(0), mediaTime(0), rate(0) {}
	};

	struct TaskPass {
		uint32 flags;
		uint32 result;
		QuickTime::TimeValue movieTime;
		int32 timeOffset;
		bool resetQueue;
		bool decodedCurrentFrame;
		QuickTime::ComponentResult error;
	};

	// The task (video_task.cpp)
	QuickTime::ComponentResult runTask(uint32 flags, QuickTime::TimeValue movieTime, uint32 &result);
	bool timeOutsideTrack();
	bool keepsLastPictureReady();
	bool clockOutsideTrack() override { return _version >= QuickTime::kVersion4_12 && timeOutsideTrack(); }
	void imagesTakenBack() override;
	bool pictureChangesByItself() const;
	void taskPass(TaskPass &pass);
	void decodeAndFlush(TaskPass &pass, int32 sample, bool flushQueueAfter);
	void decodeQueue(TaskPass &pass, int32 entry, int32 sample, bool syncOnly, bool wantAhead, bool decodeKey);
	bool decodeIfSampleDue(QuickTime::TimeValue movieTime);
	QuickTime::ComponentResult decodeCurrentFrame(int32 sample, QuickTime::TimeValue movieTime, bool forceDraw, bool allowAsync, uint32 *drawn);
	QuickTime::ComponentResult decompressSample(int32 sample, uint32 flags, DecodedFrame &frame);
	QuickTime::ComponentResult redisplay();
	void primeDecoder(int32 sample);
	QuickTime::ComponentResult updateSample(QuickTime::TimeValue mediaTime, Layer *target, uint32 &result);
	QuickTime::ComponentResult repaint(QuickTime::TimeValue mediaTime, Layer *target, uint32 &result);

	// The queue (video_queue.cpp)
	void fetchAndQueue(QuickTime::TimeValue fetchTime, int32 lookahead, bool force);
	void flushQueue();
	void flushQueueUntil(int32 id);
	QueueEntry *entryOf(int32 id);
	int32 nextOf(int32 id) const;
	int32 previousOf(int32 id) const;
	int32 firstEntry() const;
	int32 lastEntry() const;
	void markQueueDirty();
	void forgetEdit();
	void rebaseQueue();
	bool makeRoomForEntry();
	void sizeQueue();
	bool editInfo(int32 index, EditSpan &span) const;
	int32 editIndexAt(QuickTime::TimeValue movieTime) const;
	void cacheEdit(const EditSpan &span);
	static QuickTime::Fixed invertRate(QuickTime::Fixed rate);

	// The track of an effect (video_effect.cpp)
	bool findEffect(MediaHost &host) const;
	bool findEffectSource(MediaHost &host) const;
	bool findDrawsOver(MediaHost &host) const;
	void effectPass(TaskPass &pass);
	bool effectTime(QuickTime::TimeValue movieTime, int32 sample, EffectTime &time) const;
	QuickTime::ComponentResult drawEffect(int32 sample, const EffectTime &time);

	// What the media says; the samples are counted from 1 here
	int32 sampleNumberAt(QuickTime::TimeValue mediaTime) const;
	bool sampleTime(int32 sample, QuickTime::TimeValue &start, QuickTime::TimeValue &duration) const;
	bool resolveSampleWindow(int32 sample, int32 &rangeStart, int32 &rangeEnd, bool &exact);
	QuickTime::TimeValue sampleStartInMovie(int32 sample, QuickTime::TimeValue baseTime, QuickTime::TimeValue offset, QuickTime::Fixed rate) const;
	int32 rewoundStart(bool force, QuickTime::TimeValue fetchTime, QuickTime::TimeValue editBaseMediaTime, QuickTime::TimeValue mediaStart, int32 tail,
		int32 requested);

	const QuickTime::Version _version;
	Common::ScopedPtr<FrameDecoder> _decoder;
	Layer *_target;                         // Where the task draws.

	// Where the decoder is; the samples are counted from 1 and 0 stands for none
	int32 _drawnSample;
	int32 _referenceSample;
	int32 _decodeOrder;
	QuickTime::TimeValue _drawnTime;       // The movie time at which the sample drawn last starts.
	QuickTime::Matrix _trackMatrix;        // The matrix and the clip that the pictures were drawn with.
	QuickTime::Region _clip;
	bool _hasClip;
	int32 _windowStart;
	int32 _windowEnd;
	bool _temporalCodec;
	bool _queueNeedsReset;
	bool _updateOnTimeChange;              // The codec of the last frame draws a picture that changes by itself: it is decoded again at every task.
	bool _updateOnNextIdle;                // Likewise, from 4.1.2, when the codec asks to be drawn at the next idle.
	bool _requireSyncSample;               // The last frame went through the picture of a codec that wants its frames in order: only a key frame goes straight.

	// What the last task and the state of play left
	bool _stoppedAfterForward;
	QuickTime::Fixed _taskRate;
	QuickTime::TimeValue _lastTaskTime;
	bool _forward;
	QuickTime::Fixed _frameStep;
	int32 _decodeLead;
	int32 _serviceMode;
	QuickTime::TimeValue _queueLead;
	bool _allKeyFrames;
	uint32 _codecFlags;
	QuickTime::Fixed _prerollRate;
	bool _prerolling;
	QuickTime::TimeValue _prerollTime;
	QuickTime::TimeValue _primedTime;      // The movie time that a preroll prepared the queue for, until a task or a flush; -1 for none.

	Common::Array<QueueEntry> _queue;
	int32 _poolSize;                        // The number of entries that the queue holds at most.
	int32 _nextId;
	QuickTime::TimeValue _queuedTime;       // The movie time that the queue reaches, -1 for none.
	QuickTime::TimeValue _queuedMediaTime;  // The media time where it goes on, -1 for none.
	EditSpan _edit;                         // The edit of the last fetch.

	// The track is an effect: its picture is made from the pictures of its sources at the time of the movie
	bool _isEffect;
	bool _drawsOver;                       // The codec draws only what it shows, so the picture of the track hides nothing.
	bool _isEffectSource;                  // An effect takes its pictures from this track, which is not shown by itself.
	FrameSource _frames;
	Common::ScopedPtr<EffectSources> _effectSources;
	QuickTime::TimeValue _effectTime;      // The time of the movie that the picture on show was made for, -1 for none.

	// The task that is running (the movie asks the handler for one at a time)
	bool _inTask;
	uint32 _taskFlags;
	QuickTime::TimeValue _taskTime;
	uint32 _serviceSerial;
};

/**
 * The component of the video handler for the release.
 *
 * @return the component; the caller registers it
 */
MediaHandlerComponent *createVideoHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
