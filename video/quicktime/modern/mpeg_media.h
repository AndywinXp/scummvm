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

#ifndef VIDEO_QUICKTIME_MODERN_MPEG_MEDIA_H
#define VIDEO_QUICKTIME_MODERN_MPEG_MEDIA_H

#include "common/ptr.h"

#include "video/quicktime/common/mpeg.h"
#include "video/quicktime/common/mpeg_audio.h"
#include "video/quicktime/common/mpeg_video.h"
#include "video/quicktime/common/mpeg_yuv.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/mpeg_import.h"
#include "video/quicktime/modern/sound.h"

namespace QuickTimeModern {

class MpegSampleStream;

/** A stream of a system stream as the list of the streams names it. */
struct MpegStreamEntry {
	int32 atomId;
	Common::String name;

	MpegStreamEntry() : atomId(0) {}
};

/** The stream that plays: the kind of the stream and its number among the streams of the same kind. */
struct MpegStreamChoice {
	QuickTime::OSType subType;
	int32 streamId;

	MpegStreamChoice() : subType(0), streamId(-1) {}
};

/**
 * The media handler of the tracks that the MPEG importer makes: a whole MPEG
 * stream as one sample, whose pictures and sound the handler finds itself.
 *
 * It scans the stream when it starts, as the importer did, and then decodes the
 * picture that the media time asks for (the latest picture whose time has come,
 * the first one before that) and the sound that goes with the time of the
 * movie. A picture is a step of the track: the handler tells the movie where the
 * next one starts. The colours of a picture are the ones that QuickTime 5 gives
 * it; the pictures themselves come from a decoder that rounds its transforms
 * differently from the original, so that some pixels differ by a few levels.
 *
 * The sound is the frames of the stream decoded to 16 bit samples, in blocks
 * ahead of the time of the movie, at twice the level of the decoder (the level
 * of the original). It plays when the movie goes forward, from the sample that the
 * time falls on.
 */
class MpegMediaHandler : public GenericMediaHandler {
public:
	/**
	 * @param mediaType   The type of the media of the track: a system stream, a
	 *                    video stream or an audio stream.
	 * @param soundClock  The sound clock of the runtime, which the sound is
	 *                    reported to; 0 when the handler is tested alone.
	 */
	MpegMediaHandler(QuickTime::OSType mediaType, SoundClockComponent *soundClock);
	~MpegMediaHandler() override;

	QuickTime::OSType mediaType() const override { return _mediaType; }
	QuickTime::ComponentResult initialize(MediaHost &host, const MediaInit &init) override;
	QuickTime::ComponentResult setActive(bool active) override;
	QuickTime::ComponentResult setRate(QuickTime::Fixed rate) override;
	QuickTime::ComponentResult preroll(QuickTime::TimeValue movieTime, QuickTime::Fixed rate) override;
	void timeJumped() override;
	void setActiveSegment(QuickTime::TimeValue start, QuickTime::TimeValue end) override;
	void setVolume(int16 volume) override;
	void setBalance(int16 balance) override;
	void trackEdited() override;
	bool hasCharacteristic(QuickTime::OSType characteristic) const override;
	QuickTime::ComponentID offeredClock() const override;
	SoundOutput *soundOutput() override { return _output.get(); }

	QuickTime::TimeValue nextInterestingTime(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue *duration) const override;
	QuickTime::TimeValue nextInterestingTimeFrom(uint32 flags, QuickTime::TimeValue mediaTime, QuickTime::Fixed rate,
		QuickTime::TimeValue comparisonTime, bool &known) const override;
	bool sampleAtMediaTime(QuickTime::TimeValue mediaTime, uint32 &sample, QuickTime::TimeValue *start, QuickTime::TimeValue *duration) const override;

	/**
	 * What the scan of the stream found; empty before initialize() has
	 * succeeded.
	 */
	const QuickTime::MpegStreamInfo &streamInfo() const { return _info; }

	/**
	 * The video streams of a system stream (QuickTime 5.02): a list with the number that the
	 * description of the media gives each one, and the one that plays. A stream with no
	 * video, and the releases before 5.02, have no list.
	 *
	 * @return kNoErr, or kBadComponentSelector for a release that has no list
	 */
	QuickTime::ComponentResult videoStreamList(Common::Array<MpegStreamEntry> &list, MpegStreamChoice &selected) const;

	/** The same for the audio streams. */
	QuickTime::ComponentResult audioStreamList(Common::Array<MpegStreamEntry> &list, MpegStreamChoice &selected) const;

	/**
	 * Play another stream of the system stream. Its sound or its pictures take the place of the ones
	 * that played; the time of the movie stays.
	 *
	 * @param audio   True for the audio stream, false for the video stream.
	 * @param choice  The stream: its number is one of the list.
	 * @return kNoErr, kBadComponentSelector for a release before 5.02, kParamErr for a stream that the
	 *         stream does not have, kInvalidMedia when the stream cannot be played
	 */
	QuickTime::ComponentResult selectStream(bool audio, const MpegStreamChoice &choice);

protected:
	QuickTime::ComponentResult idle(QuickTime::TimeValue mediaTime, uint32 flags, Layer *target, uint32 &result) override;
	int32 sampleAt(QuickTime::TimeValue mediaTime) const override;

private:
	QuickTime::OSType _mediaType;
	SoundClockComponent *_clock;
	QuickTime::MpegStreamInfo _info;
	Common::ScopedPtr<MpegSampleStream> _source;
	Common::ScopedPtr<QuickTime::MpegVideoDecoder> _video;
	Common::ScopedPtr<QuickTime::MpegAudioDecoder> _audio;
	Common::ScopedPtr<SoundOutput> _output;
	QuickTime::MpegYuvConverter _converter;
	Layer *_image;                  // The picture in the pixels of the display, before it is put into the movie.
	QuickTime::TimeScale _movieScale;
	int16 _volume;
	int16 _balance;
	uint _frameRate;                // The frames of sound a second.
	bool _audioStarted;             // Sound was queued since the last time that the output was flushed.
	uint _nextFrame;                // The next frame of sound to decode.
	uint _skipSamples;              // The samples at the start of that frame that the time has gone past.
	int64 _queuedUntil;             // The time on the 90 kHz clock of the stream up to which sound is queued.

	int _videoStreamId;             // The id of the packets of the video stream that plays, -1 for the first.
	int _audioStreamId;             // The same for the audio.
	uint64 _streamStart;            // Where the stream starts in the sample.
	QuickTime::MpegStreamKind _streamKind;

	QuickTime::ComponentResult streamList(bool audio, Common::Array<MpegStreamEntry> &list, MpegStreamChoice &selected) const;
	void openDecoders();
	int32 pictureAt(QuickTime::TimeValue mediaTime) const;
	QuickTime::TimeValue pictureStart(uint index) const;
	QuickTime::TimeValue pictureLength(uint index) const;
	bool drawPicture(uint index, Layer *target);
	void ensureImage(uint width, uint height);
	void releaseImage();
	void flushSound();
	void feedSound();
	uint frameAt(int64 streamTime) const;
};

/**
 * The factories of the handlers of the three media types of the importer, for
 * the table of the built-in handlers.
 */
MediaHandlerComponent *createMpegSystemHandlerComponent(const MediaServices &services);
MediaHandlerComponent *createMpegVideoHandlerComponent(const MediaServices &services);
MediaHandlerComponent *createMpegAudioHandlerComponent(const MediaServices &services);

} // End of namespace QuickTimeModern

#endif
