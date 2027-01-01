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

#ifndef VIDEO_QUICKTIME_COMMON_MPEG_VIDEO_H
#define VIDEO_QUICKTIME_COMMON_MPEG_VIDEO_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/stream.h"

#include "video/quicktime/common/mpeg.h"
#include "video/quicktime/common/mpeg_yuv.h"

namespace QuickTime {

/**
 * The pictures of an MPEG video stream, decoded one at a time in the order in
 * which they are shown.
 *
 * The stream is the elementary video stream that scanMpegStream() described. The
 * decoder keeps the picture that it returned last and goes on from it for the
 * next one; a picture that is before it, or far ahead of it, is reached from
 * a key picture before it that starts a group of pictures that does not need the
 * pictures before it (the one before that when the group leans on the group
 * before it).
 */
class MpegVideoDecoder {
public:
	/**
	 * @param info    What the scan found. It must stay as it is while the decoder
	 *                is used.
	 * @param stream  The elementary video stream. The decoder owns it.
	 */
	MpegVideoDecoder(const MpegStreamInfo &info, Common::SeekableReadStream *stream);
	~MpegVideoDecoder();

	/**
	 * Whether pictures can be decoded: the stream has video and the decoder is
	 * there.
	 */
	bool isOpen() const { return _decoder != nullptr; }

	/**
	 * The picture at a place in the order of showing.
	 *
	 * @param index   The place, counted from 0.
	 * @param planes  Receives the planes, of the size that the picture is coded in (a
	 *                whole number of blocks of 16 pixels); they stay as they are until
	 *                the next call.
	 * @return false when there is no such picture or it cannot be decoded
	 */
	bool picture(uint index, MpegPlanes &planes);

	/**
	 * The place in the order of showing of the picture that was decoded last, or
	 * -1 for none.
	 */
	int32 shownIndex() const { return _haveShown ? (int32)_shownRank : -1; }

private:
	const MpegStreamInfo &_info;
	Common::ScopedPtr<Common::SeekableReadStream> _stream;
	void *_decoder;                   // The decoder of the library.
	Common::Array<uint32> _rank;      // The place in the order of showing of every picture, in the order of the stream.
	Common::Array<byte> _header;      // What comes before the first picture: the sequence header and what goes with it.
	Common::Array<byte> _chunk;       // The bytes that the decoder was last given.
	Common::Array<byte> _luma;        // The picture that was returned last.
	Common::Array<byte> _cb;
	Common::Array<byte> _cr;
	uint _width;
	uint _height;
	uint _lumaPitch;
	uint _chromaPitch;
	uint _shownRank;
	bool _haveShown;
	uint _nextPicture;                // The next picture, in the order of the stream, that the decoder is given.
	bool _endSent;                    // The end of the stream was given to the decoder.

	bool readHeader();
	void restart(uint firstPicture);
	uint restartPointFor(uint picture) const;
	bool feedNext();
	bool decodeNext(uint &picture);
};

} // End of namespace QuickTime

#endif
