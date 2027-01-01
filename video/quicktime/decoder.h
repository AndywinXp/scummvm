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

#ifndef VIDEO_QUICKTIME_DECODER_H
#define VIDEO_QUICKTIME_DECODER_H

#include "video/video_decoder.h"

#include "video/quicktime/runtime.h"

namespace QuickTime {

/**
 * The adapter that lets an engine use a movie through the ordinary ScummVM video interface. Engines
 * that need more control (several movies in one scene, their own timing) use QuickTime::Movie
 * directly.
 *
 * The frames of the video track are the times at which the picture changes
 * (Movie::nextInterestingTime with kNextTimeMediaSample, which has to report the visual tracks
 * only).
 *
 * A movie whose only sound is music has no stream to give to the mixer: the decoder plays a stream
 * of silence in its place, so that the movie runs as one with sound does while its music plays on
 * the music device of the runtime.
 *
 * A movie without sound is never started: decoding a frame sets the time of the movie and renders
 * it, so every frame comes out in order whatever the host does.
 *
 * A movie with sound has to run for the sound to be made. The movie starts when the decoder hands
 * its sound to the mixer, so that its sound is made from that moment on and not from the first
 * update. While the decoder plays, the movie runs at the rate of the decoder and the decoder asks
 * its host for an update at least every few milliseconds: every update calls Runtime::taskMovie(),
 * which is what keeps the sound coming, and decodeNextFrame() returns 0 (the last picture stays on
 * screen) when the movie has no new picture. A new picture is due when the movie's own time reaches
 * its frame, which is the picture that the movie shows at that time. The sound is played by the
 * mixer as a normal audio track, so volume, balance and sound type are those of VideoDecoder, and
 * the video is over when the movie is.
 */
class Decoder : public Video::VideoDecoder {
public:
	/** The runtime is shared between decoders and stays owned by the caller. */
	explicit Decoder(Runtime *runtime);
	~Decoder() override;

	/**
	 * The stream is owned by the decoder, also when the movie cannot be opened.
	 */
	bool loadStream(Common::SeekableReadStream *stream) override;
	void close() override;
	bool rewind() override;

	/**
	 * The movie, for the controls that the video interface does not have
	 * (matrix, tracks, controller); 0 when nothing is loaded.
	 */
	Movie *movie() { return _movie; }

protected:
	void readNextPacket() override;
	bool seekIntern(const Audio::Timestamp &time) override;

private:
	class VideoTrackHandler;
	class AudioTrackHandler;
	class SilentStream;

	/**
	 * Starts, stops or changes the rate of the movie as the playback state of
	 * the decoder says; only movies with sound run.
	 */
	void syncMovie();

	Runtime *_runtime;
	Movie *_movie;
	Common::SeekableReadStream *_stream;
	VideoTrackHandler *_video; // owned by the base class with the other tracks
	Audio::AudioStream *_silence; // the sound of a movie that has music only, owned by the decoder
	bool _hasSound;
	bool _running;
	bool _stopped; // the movie was stopped by syncMovie() and has not been started since
	Fixed _runningRate;
	uint32 _taskDue; // the time of the decoder at which a movie that runs wants its next task
};

} // End of namespace QuickTime

#endif
