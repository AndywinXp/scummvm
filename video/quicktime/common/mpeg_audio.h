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

#ifndef VIDEO_QUICKTIME_COMMON_MPEG_AUDIO_H
#define VIDEO_QUICKTIME_COMMON_MPEG_AUDIO_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/stream.h"

#include "video/quicktime/common/mpeg.h"

namespace QuickTime {

/**
 * The frames of an MPEG audio stream (layers I and II), decoded to 16 bit
 * samples a few frames at a time, at the level that QuickTime 5 plays them at:
 * twice the full scale of the decoder.
 *
 * The stream is the elementary audio stream that scanMpegStream() described.
 * A run of frames can be asked for anywhere: the decoder starts a few frames
 * before it so that the filters are in the state that they have when the stream
 * is played from its start, and drops what those frames give.
 */
class MpegAudioDecoder {
public:
	/**
	 * @param info    What the scan found. It must stay as it is while the decoder
	 *                is used.
	 * @param stream  The elementary audio stream. The decoder owns it.
	 */
	MpegAudioDecoder(const MpegStreamInfo &info, Common::SeekableReadStream *stream);

	/**
	 * Whether frames can be decoded: the stream has audio and the decoder is
	 * there.
	 */
	bool isOpen() const;

	/** The frames of sound a second. */
	uint rate() const { return _info.audio.sampleRate; }

	/** 1 or 2. */
	uint channels() const { return _info.audio.channels(); }

	/**
	 * Decode a run of frames.
	 *
	 * @param first  The first frame, counted from 0.
	 * @param count  How many frames; fewer are decoded at the end of the stream.
	 * @param pcm    Receives the samples, the channels interleaved.
	 * @return the number of frames that were decoded
	 */
	uint decode(uint first, uint count, Common::Array<int16> &pcm);

private:
	const MpegStreamInfo &_info;
	Common::ScopedPtr<Common::SeekableReadStream> _stream;
	Common::Array<byte> _bytes;
};

} // End of namespace QuickTime

#endif
