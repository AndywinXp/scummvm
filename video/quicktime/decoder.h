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
 * The adapter that lets an engine use a movie through the ordinary ScummVM video interface.
 * Engines that need more control (several movies in one scene, their own timing) use QuickTime::Movie directly.
 */
class Decoder : public Video::VideoDecoder {
public:
	/** The runtime is shared between decoders and stays owned by the caller. */
	explicit Decoder(Runtime *runtime);
	~Decoder() override;

	bool loadStream(Common::SeekableReadStream *stream) override;
	void close() override;

	Movie *movie() { return _movie; }

	// The interface of VideoDecoder that maps one to one on the movie.
	bool isRewindable() const override { return true; }
	bool isSeekable() const override { return true; }
	bool seekIntern(const Audio::Timestamp &time) override;
	bool setReverse(bool reverse);

protected:
	void readNextPacket() override;
	bool useAudioSync() const override { return false; } // the movie keeps picture and sound together itself

private:
	class VideoTrackHandler;
	class AudioTrackHandler;

	Runtime *_runtime;
	Movie *_movie;
};

} // End of namespace QuickTime

#endif
