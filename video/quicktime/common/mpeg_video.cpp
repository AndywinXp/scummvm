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

#include "video/quicktime/common/mpeg_video.h"

#ifdef USE_MPEG2
extern "C" {
	#include <mpeg2dec/mpeg2.h>
}
#endif

namespace QuickTime {

#ifdef USE_MPEG2

namespace {

// The start code of the sequence header, and the code that ends a sequence
const byte kSequenceHeaderCode[4] = {0x00, 0x00, 0x01, 0xB3};
byte kSequenceEndCode[4] = {0x00, 0x00, 0x01, 0xB7};

void copyPlane(Common::Array<byte> &plane, const byte *source, uint size) {
	plane.resize(size);
	memcpy(plane.data(), source, size);
}

} // End of anonymous namespace

MpegVideoDecoder::MpegVideoDecoder(const MpegStreamInfo &info, Common::SeekableReadStream *stream) : _info(info), _stream(stream), _decoder(nullptr),
		_width(0), _height(0), _lumaPitch(0), _chromaPitch(0), _shownRank(0), _haveShown(false), _nextPicture(0xFFFFFFFF), _endSent(false) {
	if (!_stream || !info.hasVideo || info.pictures.empty() || info.displayOrder.size() != info.pictures.size() || !readHeader())
		return;

	_rank.resize(info.pictures.size());
	for (uint i = 0; i < info.displayOrder.size(); i++)
		_rank[info.displayOrder[i]] = i;

	_decoder = mpeg2_init();
}

MpegVideoDecoder::~MpegVideoDecoder() {
	if (_decoder)
		mpeg2_close((mpeg2dec_t *)_decoder);
}

// The bytes before the first picture, from the sequence header on: what a decoder that starts
// anywhere needs first
bool MpegVideoDecoder::readHeader() {
	const uint64 end = _info.pictures[0].streamOffset;
	if (end < sizeof(kSequenceHeaderCode) || end > 0x10000)
		return false;

	Common::Array<byte> bytes((uint)end);
	if (!_stream->seek(0) || _stream->read(bytes.data(), (uint32)end) != (uint32)end)
		return false;

	for (uint i = 0; i + sizeof(kSequenceHeaderCode) <= end; i++) {
		if (memcmp(&bytes[i], kSequenceHeaderCode, sizeof(kSequenceHeaderCode)) == 0) {
			_header.resize((uint)end - i);
			memcpy(_header.data(), &bytes[i], (uint)end - i);
			return true;
		}
	}

	return false;
}

// The first picture of a run from which the pictures before the one wanted can be decoded: the key
// picture that starts the group before the group of the picture, since the pictures that come
// before the key picture in the order of showing lean on the group before it
uint MpegVideoDecoder::restartPointFor(uint picture) const {
	int found = -1;
	int key = (int)picture;
	while (key >= 0 && _info.pictures[key].type != kMpegIntraPicture)
		key--;

	found = key;
	key--;
	while (key >= 0 && _info.pictures[key].type != kMpegIntraPicture)
		key--;

	return key >= 0 ? (uint)key : (found >= 0 ? (uint)found : 0);
}

void MpegVideoDecoder::restart(uint firstPicture) {
	mpeg2dec_t *decoder = (mpeg2dec_t *)_decoder;
	mpeg2_reset(decoder, 1);
	_nextPicture = firstPicture;
	_endSent = false;
	_haveShown = false;

	mpeg2_buffer(decoder, _header.data(), _header.data() + _header.size());
}

// Give the decoder the bytes of the next picture, with the number of the picture as its tag, or the
// end of the stream once the pictures are all given
bool MpegVideoDecoder::feedNext() {
	mpeg2dec_t *decoder = (mpeg2dec_t *)_decoder;
	if (_nextPicture >= _info.pictures.size()) {
		if (_endSent)
			return false;

		_endSent = true;
		mpeg2_buffer(decoder, kSequenceEndCode, kSequenceEndCode + sizeof(kSequenceEndCode));
		return true;
	}

	const uint64 from = _info.pictures[_nextPicture].streamOffset;
	const uint64 to = _nextPicture + 1 < _info.pictures.size() ? _info.pictures[_nextPicture + 1].streamOffset : (uint64)_stream->size();
	if (to < from)
		return false;

	_chunk.resize((uint)(to - from));
	if (!_chunk.empty() && (!_stream->seek(from) || _stream->read(_chunk.data(), _chunk.size()) != _chunk.size()))
		return false;

	mpeg2_tag_picture(decoder, _nextPicture, 0);
	mpeg2_buffer(decoder, _chunk.data(), _chunk.data() + _chunk.size());
	_nextPicture++;
	return true;
}

// Run the decoder until a picture comes out; it is copied, and the number it had in the stream is
// given back
bool MpegVideoDecoder::decodeNext(uint &picture) {
	mpeg2dec_t *decoder = (mpeg2dec_t *)_decoder;
	const mpeg2_info_t *info = mpeg2_info(decoder);

	for (;;) {
		const mpeg2_state_t state = mpeg2_parse(decoder);
		switch (state) {
		case STATE_BUFFER:
			if (!feedNext())
				return false;
			break;

		case STATE_SLICE:
		case STATE_END:
		case STATE_INVALID_END:
			if (info->display_fbuf && info->display_picture && (info->display_picture->flags & PIC_FLAG_TAGS)) {
				const mpeg2_sequence_t *sequence = info->sequence;
				_width = sequence->picture_width;
				_height = sequence->picture_height;
				_lumaPitch = sequence->picture_width;
				_chromaPitch = sequence->chroma_width;
				copyPlane(_luma, info->display_fbuf->buf[0], _lumaPitch * sequence->picture_height);
				copyPlane(_cb, info->display_fbuf->buf[1], _chromaPitch * sequence->chroma_height);
				copyPlane(_cr, info->display_fbuf->buf[2], _chromaPitch * sequence->chroma_height);
				picture = info->display_picture->tag;
				return picture < _info.pictures.size();
			}
			break;

		default:
			break;
		}
	}
}

bool MpegVideoDecoder::picture(uint index, MpegPlanes &planes) {
	if (!_decoder || index >= _info.displayOrder.size())
		return false;

	if (!_haveShown || _shownRank != index) {
		const uint wanted = _info.displayOrder[index];
		const uint restartAt = restartPointFor(wanted);
		if (_nextPicture == 0xFFFFFFFF || !_haveShown || index < _shownRank || restartAt > _nextPicture)
			restart(restartAt);

		bool found = false;
		while (!found) {
			uint decoded = 0;
			if (!decodeNext(decoded))
				return false;

			if (_rank[decoded] >= index) {
				_shownRank = _rank[decoded];
				_haveShown = true;
				found = true;
			}
		}
	}

	planes.luma = _luma.data();
	planes.cb = _cb.data();
	planes.cr = _cr.data();
	planes.lumaPitch = _lumaPitch;
	planes.chromaPitch = _chromaPitch;
	planes.width = _width;
	planes.height = _height;
	return true;
}

#else

MpegVideoDecoder::MpegVideoDecoder(const MpegStreamInfo &info, Common::SeekableReadStream *stream) : _info(info), _stream(stream), _decoder(nullptr),
		_width(0), _height(0), _lumaPitch(0), _chromaPitch(0), _shownRank(0), _haveShown(false), _nextPicture(0), _endSent(false) {
}

MpegVideoDecoder::~MpegVideoDecoder() {
}

bool MpegVideoDecoder::picture(uint index, MpegPlanes &planes) {
	return false;
}

#endif

} // End of namespace QuickTime
