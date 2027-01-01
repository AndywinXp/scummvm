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

#include "video/quicktime/common/mpeg.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTime {

namespace {

// A stretch of a stream that is looked through a window at a time
class ByteWindow {
public:
	static const uint32 kSize = 131072;

	explicit ByteWindow(Common::SeekableReadStream *stream) : _stream(stream), _size((uint64)stream->size()), _start(0), _length(0) {
		_buffer.resize(kSize);
	}

	uint64 size() const { return _size; }

	// The count bytes that start at a place, or 0 when the stream ends before them.
	//
	// The bytes stay where they are until the next call.
	const byte *get(uint64 position, uint32 count) {
		if (position + count > _size)
			return nullptr;

		if (position < _start || position + count > _start + _length) {
			load(position);
			if (_length < count)
				return nullptr;
		}

		return _buffer.data() + (position - _start);
	}

	// The bytes from a place to the end of the window, which is 0 bytes at the end of the stream.
	// The window is read again from the place when fewer than the wanted bytes are left in it,
	// unless it reaches the end of the stream.
	const byte *view(uint64 position, uint32 wanted, uint32 &available) {
		if (position >= _size) {
			available = 0;
			return nullptr;
		}

		if (position < _start || (position + wanted > _start + _length && _start + _length < _size))
			load(position);

		available = (uint32)(_start + _length - position);
		return _buffer.data() + (position - _start);
	}

	// The place of the next start code prefix 00 00 01 at or after a place, or the size when there
	// is none.
	uint64 findStartCode(uint64 position) {
		for (;;) {
			uint32 available = 0;
			const byte *data = view(position, 3, available);
			if (!data || available < 3)
				return _size;

			uint32 i = 0;
			while (i + 2 < available) {
				if (data[i + 2] > 1)
					i += 3;
				else if (data[i + 2] == 1 && data[i + 1] == 0 && data[i] == 0)
					return position + i;
				else
					i++;
			}

			// a prefix may straddle the end of the window
			position += available - 2;
		}
	}

private:
	void load(uint64 position) {
		_start = position;
		_length = readMpegBytes(_stream, position, _buffer.data(), (uint32)MIN<uint64>(kSize, _size - position));
	}

	Common::SeekableReadStream *_stream;
	uint64 _size;
	uint64 _start;
	uint32 _length;
	Common::Array<byte> _buffer;
};

// The time stamp that a packet gives to the data that starts in it
struct SyncPoint {
	uint64 streamOffset;
	int64 pts;
};

// What the packets of a system stream give for one elementary stream
struct StreamParts {
	uint32 id;
	Common::Array<MpegSegment> segments;
	Common::Array<SyncPoint> points;
	uint64 size;

	StreamParts() : id(0), size(0) {}

	void add(const MpegPacket &packet) {
		MpegSegment segment;
		segment.streamOffset = size;
		segment.fileOffset = packet.payloadOffset;
		segment.size = packet.payloadSize;
		segments.push_back(segment);

		if (packet.hasPts) {
			SyncPoint point;
			point.streamOffset = size;
			point.pts = packet.pts;
			points.push_back(point);
		}

		size += packet.payloadSize;
	}
};

// The latest of the points that lie at or before a place, counted from 0; -1 for none
int pointAt(const Common::Array<SyncPoint> &points, uint64 streamOffset) {
	int low = 0;
	int high = (int)points.size();
	while (low < high) {
		const int middle = (low + high) / 2;
		if (points[middle].streamOffset <= streamOffset)
			low = middle + 1;
		else
			high = middle;
	}

	return low - 1;
}

// The last bytes of the start codes of the streams of sound and of pictures
const uint32 kFirstAudioId = 0xC0;
const uint32 kLastAudioId = 0xDF;
const uint32 kFirstVideoId = 0xE0;
const uint32 kLastVideoId = 0xEF;

bool hasId(const Common::Array<byte> &ids, uint32 id) {
	for (uint i = 0; i < ids.size(); i++) {
		if (ids[i] == id)
			return true;
	}

	return false;
}

class PacketReader {
public:
	PacketReader(Common::SeekableReadStream *stream, uint64 start) : _window(stream), _position(start) {}

	// The next packet of an audio or a video stream.
	bool next(MpegPacket &packet) {
		for (;;) {
			const uint64 at = _window.findStartCode(_position);
			const byte *code = _window.get(at, 4);
			if (!code)
				return false;

			const uint32 id = code[3];
			_position = at + 4;

			if (id == 0xBA) {
				const byte *pack = _window.get(at, 5);
				// the pack header of MPEG-1 is 12 bytes, the one of MPEG-2 14 bytes and the
				// stuffing that its last byte counts
				if (pack && (pack[4] & 0xC0) == 0x40) {
					const byte *longer = _window.get(at, 14);
					_position = at + (longer ? 14 + (longer[13] & 7) : 14);
				} else {
					_position = at + 12;
				}
			} else if (id >= 0xBB) {
				const byte *header = _window.get(at, 6);
				if (!header)
					return false;

				const uint32 length = READ_BE_UINT16(header + 4);
				const uint64 end = MIN<uint64>(at + 6 + length, _window.size());
				_position = end;

				if (id >= kFirstAudioId && id <= kLastVideoId && readPacket(at, id, length, end, packet))
					return true;
			}
		}
	}

private:
	bool readPacket(uint64 at, uint32 id, uint32 length, uint64 end, MpegPacket &packet) {
		uint64 place = at + 6;

		// stuffing, then the size of the buffer of the decoder, then the time stamps
		const uint32 reach = (uint32)MIN<uint64>(MIN<uint32>(length, 40), _window.size() - place);
		const byte *data = _window.get(place, reach);
		if (!data)
			return false;

		uint32 index = 0;
		while (index < reach && data[index] == 0xFF)
			index++;

		if (index < reach && (data[index] & 0xC0) == 0x40)
			index += 2;

		packet = MpegPacket();
		if (index < reach) {
			const byte lead = data[index];
			if ((lead & 0xF0) == 0x20 && index + 5 <= reach) {
				packet.hasPts = true;
				packet.pts = readMpegClock(data + index);
				index += 5;
			} else if ((lead & 0xF0) == 0x30 && index + 10 <= reach) {
				packet.hasPts = packet.hasDts = true;
				packet.pts = readMpegClock(data + index);
				packet.dts = readMpegClock(data + index + 5);
				index += 10;
			} else if (lead == 0x0F) {
				index++;
			}
		}

		packet.streamId = id;
		packet.offset = at;
		packet.payloadOffset = place + index;
		packet.payloadSize = packet.payloadOffset < end ? (uint32)(end - packet.payloadOffset) : 0;
		return true;
	}

	ByteWindow _window;
	uint64 _position;
};

// The pictures of a video stream and the times at which they are shown
class VideoScanner {
public:
	VideoScanner(const Common::Array<SyncPoint> &points, MpegStreamInfo &info) : _points(points), _info(info), _ticks(0), _lastPoint(-1),
			_groupStart(true), _gopBase(0), _nextGopBase(0), _maxReference(-1), _groupFirst(0), _referenceBias(0), _lastReference(0),
			_anyPts(false), _firstPts(0), _firstPtsPicture(-1), _ended(false) {}

	void scan(Common::SeekableReadStream *stream) {
		ByteWindow window(stream);
		uint64 position = 0;

		for (;;) {
			position = window.findStartCode(position);
			const byte *code = window.get(position, 4);
			if (!code)
				break;

			switch (code[3]) {
			case 0xB3: {
				const byte *header = window.get(position, 12);
				MpegSequenceHeader parsed;
				if (header && parseMpegSequenceHeader(header, 12, parsed)) {
					// The first header starts the video; a later one that has a size gives the size
					// of the pictures
					if (!_info.hasVideo) {
						_info.hasVideo = true;
						_info.sequence = parsed;
						_ticks = mpegFrameTicks(parsed.frameRateCode);
					} else if (parsed.width != 0 && parsed.height != 0) {
						_info.sequence = parsed;
					}
				}

				break;
			}
			case 0xB7:
				_ended = true;
				break;
			case 0xB8:
				_groupStart = true;
				break;
			case 0x00: {
				const byte *header = window.get(position, 6);
				if (header)
					addPicture(position, (uint16)((header[4] << 2) | (header[5] >> 6)), (header[5] >> 3) & 7);

				break;
			}
			default:
				break;
			}

			position += 4;
		}

		finish();
	}

private:
	void addPicture(uint64 offset, uint16 reference, byte type) {
		if (!_info.hasVideo)
			return;

		if (_groupStart) {
			_gopBase = _nextGopBase;
			_maxReference = -1;
			_groupFirst = _info.pictures.size();
			_referenceBias = 0;
			_lastReference = reference;
			_groupStart = false;
		} else if (reference + 512 < _lastReference) {
			// the temporal reference has gone round
			_referenceBias += 1024;
		}

		_lastReference = reference;
		const int32 counted = reference + _referenceBias;

		_ended = false;

		MpegPicture picture;
		picture.streamOffset = offset;
		picture.temporalReference = reference;
		picture.type = type;
		picture.hasPts = false;

		const int point = pointAt(_points, offset);
		if (point > _lastPoint) {
			_lastPoint = point;
			picture.hasPts = true;

			const int64 base = _points[point].pts - (int64)counted * _ticks;
			if (!_anyPts) {
				_firstPts = _points[point].pts;
				_firstPtsPicture = (int)_info.pictures.size();
				// the pictures of the group that came before the first time stamp go with it
				for (uint i = _groupFirst; i < _info.pictures.size(); i++)
					_info.pictures[i].time += base - _gopBase;

				_anyPts = true;
			}

			_gopBase = base;
		}

		picture.time = _gopBase + (int64)counted * _ticks;
		_info.pictures.push_back(picture);

		_maxReference = MAX<int32>(_maxReference, counted);
		_nextGopBase = _gopBase + (int64)(_maxReference + 1) * _ticks;
	}

	// The pictures in the order in which they are shown
	void finish() {
		_info.pictureTicks = (uint32)_ticks;
		_info.endsWithSequenceEnd = _ended;

		const uint count = _info.pictures.size();
		_info.displayOrder.resize(count);
		for (uint i = 0; i < count; i++)
			_info.displayOrder[i] = i;

		// a stable insertion sort: the stream is nearly in order
		for (uint i = 1; i < count; i++) {
			const uint32 moved = _info.displayOrder[i];
			uint place = i;
			while (place > 0 && _info.pictures[_info.displayOrder[place - 1]].time > _info.pictures[moved].time) {
				_info.displayOrder[place] = _info.displayOrder[place - 1];
				place--;
			}

			_info.displayOrder[place] = moved;
		}

		// The pictures follow each other: only the first time stamp of the stream says when they
		// start, and a picture that the stream leaves out (the last pictures of a group that was
		// cut) leaves no gap. The picture that has the first time stamp is shown at it; the
		// pictures that are shown before it come before that time, and a stream without time stamps
		// starts at 0.
		int64 start = 0;
		if (_firstPtsPicture >= 0) {
			uint rank = 0;
			while (rank < count && _info.displayOrder[rank] != (uint32)_firstPtsPicture)
				rank++;

			start = _firstPts - (int64)rank * _ticks;
		}

		for (uint i = 0; i < count; i++)
			_info.pictures[_info.displayOrder[i]].time = start + (int64)i * _ticks;
	}

	const Common::Array<SyncPoint> &_points;
	MpegStreamInfo &_info;
	int64 _ticks;
	int _lastPoint;
	bool _groupStart;
	int64 _gopBase;
	int64 _nextGopBase;
	int32 _maxReference;
	uint _groupFirst;
	int32 _referenceBias;
	int32 _lastReference;
	bool _anyPts;
	int64 _firstPts;
	int _firstPtsPicture;
	bool _ended;
};

// The frames of an audio stream and the times at which they are heard
class AudioScanner {
public:
	AudioScanner(const Common::Array<SyncPoint> &points, MpegStreamInfo &info) : _points(points), _info(info), _lastPoint(-1) {}

	void scan(Common::SeekableReadStream *stream) {
		ByteWindow window(stream);
		const uint64 size = window.size();
		uint64 position = 0;
		bool known = false;
		int64 time = 0;
		uint32 ticks = 0;

		while (position + 4 <= size) {
			MpegAudioHeader header;
			const byte *bytes = window.get(position, 4);
			if (!bytes || !acceptable(bytes, header, known) || !followed(window, position, header, size)) {
				position++;
				continue;
			}

			if (!known) {
				known = true;
				_info.hasAudio = true;
				_info.audio = header;
			}

			// the time of the frame: that of the latest packet whose data started before it, else
			// the time that the frame before it ended
			const int point = pointAt(_points, position);
			if (point > _lastPoint) {
				_lastPoint = point;
				time = _points[point].pts;
			} else if (!_info.frames.empty()) {
				time += ticks;
			}

			MpegAudioFrame frame;
			frame.streamOffset = position;
			frame.bytes = header.frameBytes;
			frame.time = time;
			_info.frames.push_back(frame);

			ticks = header.frameTicks;
			position += header.frameBytes;
		}

		if (_info.frames.empty())
			_info.hasAudio = false;
	}

private:
	// A header is the one that the frames of the stream have when it has the layer and the rate of
	// the first one
	bool acceptable(const byte *bytes, MpegAudioHeader &header, bool known) const {
		if (!bytes || !parseMpegAudioHeader(bytes, header) || header.layer == 3)
			return false;

		return !known || (header.layer == _info.audio.layer && header.sampleRate == _info.audio.sampleRate);
	}

	// The frame is believed when the header of another frame follows it. A frame that has no room
	// for one after it is the last, whether the stream holds all of it or not: its start is the end
	// of the sound that can be told from the stream.
	bool followed(ByteWindow &window, uint64 position, const MpegAudioHeader &header, uint64 size) const {
		const uint64 next = position + header.frameBytes;
		if (next + 4 > size)
			return true;

		const byte *bytes = window.get(next, 4);
		MpegAudioHeader following;
		return bytes && parseMpegAudioHeader(bytes, following) && following.layer == header.layer && following.sampleRate == header.sampleRate;
	}

	const Common::Array<SyncPoint> &_points;
	MpegStreamInfo &_info;
	int _lastPoint;
};

}  // End of anonymous namespace

MpegStreamInfo::MpegStreamInfo() : kind(kMpegNoStream), start(0), size(0), isSystem(false), hasVideo(false), videoSize(0), pictureTicks(0),
		endsWithSequenceEnd(false), hasAudio(false), audioSize(0), firstTime(0), lastTime(0) {}

int64 MpegStreamInfo::firstPictureTime() const { return displayOrder.empty() ? 0 : shown(0).time; }

int64 MpegStreamInfo::lastPictureTime() const {
	if (displayOrder.empty())
		return 0;

	return shown(displayOrder.size() - 1).time + (endsWithSequenceEnd ? pictureTicks : 0);
}
int64 MpegStreamInfo::firstFrameTime() const { return frames.empty() ? 0 : frames[0].time; }
int64 MpegStreamInfo::lastFrameTime() const { return frames.empty() ? 0 : frames.back().time; }

bool scanMpegStream(Common::SeekableReadStream *stream, uint64 start, MpegStreamKind kind, MpegStreamInfo &info, int videoStreamId, int audioStreamId) {
	info = MpegStreamInfo();
	info.kind = kind;
	info.start = start;
	info.size = (uint64)stream->size() > start ? (uint64)stream->size() - start : 0;
	info.isSystem = kind == kMpegSystemStream;

	StreamParts video;
	StreamParts audio;
	bool videoSeen = false;
	bool audioSeen = false;

	if (info.isSystem) {
		PacketReader reader(stream, start);
		MpegPacket packet;
		while (reader.next(packet)) {
			const bool isVideo = packet.streamId >= kFirstVideoId && packet.streamId <= kLastVideoId;
			const bool isAudio = packet.streamId >= kFirstAudioId && packet.streamId <= kLastAudioId;

			if (isVideo && !hasId(info.videoStreamIds, packet.streamId))
				info.videoStreamIds.push_back((byte)packet.streamId);

			if (isAudio && !hasId(info.audioStreamIds, packet.streamId))
				info.audioStreamIds.push_back((byte)packet.streamId);

			if (isVideo && (videoStreamId >= 0 ? (int)packet.streamId == videoStreamId : (!videoSeen || packet.streamId == video.id))) {
				videoSeen = true;
				video.id = packet.streamId;
				video.add(packet);
			} else if (isAudio && (audioStreamId >= 0 ? (int)packet.streamId == audioStreamId : (!audioSeen || packet.streamId == audio.id))) {
				audioSeen = true;
				audio.id = packet.streamId;
				audio.add(packet);
			}
		}
	} else if (kind == kMpegVideoStream) {
		MpegPacket whole;
		whole.payloadOffset = start;
		whole.payloadSize = (uint32)info.size;
		video.add(whole);
		videoSeen = true;
	} else if (kind == kMpegAudioStream) {
		MpegPacket whole;
		whole.payloadOffset = start;
		whole.payloadSize = (uint32)info.size;
		audio.add(whole);
		audioSeen = true;
	} else {
		return false;
	}

	if (videoSeen) {
		MpegSegmentStream es(stream, video.segments);
		VideoScanner scanner(video.points, info);
		scanner.scan(&es);
		if (info.hasVideo && !info.pictures.empty()) {
			info.videoSegments = video.segments;
			info.videoSize = video.size;
		} else {
			// A sequence header without a picture is no video
			info.hasVideo = false;
			info.pictures.clear();
			info.displayOrder.clear();
		}
	}

	if (audioSeen) {
		MpegSegmentStream es(stream, audio.segments);
		AudioScanner scanner(audio.points, info);
		scanner.scan(&es);
		if (info.hasAudio) {
			info.audioSegments = audio.segments;
			info.audioSize = audio.size;
		}
	}

	if (!info.hasVideo && !info.hasAudio)
		return false;

	bool first = true;
	if (info.hasVideo && !info.pictures.empty()) {
		info.firstTime = info.firstPictureTime();
		info.lastTime = info.lastPictureTime();
		first = false;
	}

	if (info.hasAudio) {
		info.firstTime = first ? info.firstFrameTime() : MIN(info.firstTime, info.firstFrameTime());
		info.lastTime = first ? info.lastFrameTime() : MAX(info.lastTime, info.lastFrameTime());
	}

	return true;
}

}  // End of namespace QuickTime
