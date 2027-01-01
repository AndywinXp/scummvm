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

#ifndef TEST_VIDEO_QUICKTIME_VR_LEGACY_MOVIES_H
#define TEST_VIDEO_QUICKTIME_VR_LEGACY_MOVIES_H

// The movies of the first generation in a test: a movie read from a file, and a decoder of its
// tiles that decodes a sample with the video player of the legacy engine, as the engine does for
// the frames of any movie.

#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"

#include "test/video/quicktime/legacy_video_support.h"
#include "test/video/quicktime/vr_legacy_support.h"

#include "video/quicktime/common/timemap.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/tiles.h"

namespace QuickTimeVrLegacyTest {

class LoadedFile {
public:
	LoadedFile(const Common::String &path, QuickTime::Version version) : _version(version), _ok(false) {
		if (QuickTimeAtomsFiles::readWholeFile(path, _bytes))
			parseBytes();
	}

	/**
	 * A movie that is in memory, for the tests that damage the bytes of a file.
	 */
	LoadedFile(const Common::Array<byte> &bytes, QuickTime::Version version) : _version(version), _bytes(bytes), _ok(false) {
		parseBytes();
	}

	const Common::Array<byte> &bytes() const { return _bytes; }

	bool ok() const { return _ok; }
	const QuickTime::MovieInfo &info() const { return _info; }
	Common::SeekableReadStream *stream() { return _stream.get(); }
	QuickTimeVr::MovieSource &source() { return *_source; }
	QuickTime::Version version() const { return _version; }

private:
	void parseBytes() {
		_stream.reset(new Common::MemoryReadStream(_bytes.data(), _bytes.size()));
		_ok = QuickTime::parse(_stream.get(), _version, _info) && !_info.tracks.empty();
		if (_ok)
			_source.reset(new QuickTimeVr::StreamMovieSource(_info, _stream.get()));
	}

	QuickTime::Version _version;
	Common::Array<byte> _bytes;
	Common::ScopedPtr<Common::MemoryReadStream> _stream;
	QuickTime::MovieInfo _info;
	Common::ScopedPtr<QuickTimeVr::StreamMovieSource> _source;
	bool _ok;
};

// Decodes the samples of a video track with the video player of the legacy engine at the depth that
// is asked for.
class MovieTileDecoder : public QuickTimeVr::TileDecoder {
public:
	explicit MovieTileDecoder(LoadedFile &file) : _file(file), _failures(0) {}

	~MovieTileDecoder() override {
		for (uint i = 0; i < _runs.size(); i++)
			delete _runs[i];
	}

	bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
		const QuickTime::TrackInfo *track = _file.info().trackById(trackId);
		if (!track)
			return false;

		uint depth = format.bytesPerPixel == 1 ? 8 : (format.bytesPerPixel == 2 ? (format.gBits() == 6 ? 16 : 15) : 32);
		Run *run = runFor(*track, depth);
		if (!run || !run->video)
			return false;

		const QuickTime::FrameSchedule &schedule = run->video->schedule();
		int32 time = -1;
		for (uint32 i = 0; i < schedule.count(); i++) {
			if (schedule.record(i).sample == sample && !schedule.isHidden(i)) {
				time = schedule.record(i).start;
				break;
			}
		}

		if (time < 0) {
			_failures++;
			return false;
		}

		run->host.setTime(time);
		run->video->update();

		const Graphics::Surface &surface = run->host.output().surface().rawSurface();
		tile.create(surface.w, surface.h, format);
		const QuickTime::DisplayModel &display = run->host.display();

		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				byte *out = (byte *)tile.getBasePtr(x, y);
				if (format.bytesPerPixel == 1) {
					*out = *((const byte *)surface.getBasePtr(x, y));
					continue;
				}

				byte red, green, blue;
				uint32 value = surface.getPixel(x, y);
				display.format.colorToRGB(value, red, green, blue);
				store(out, format.bytesPerPixel, format.RGBToColor(red, green, blue));
			}
		}

		return true;
	}

	uint failures() const { return _failures; }

private:
	struct Run {
		QuickTimeLegacyVideoTest::Host host;
		Common::ScopedPtr<QuickTimeLegacy::VideoMedia> video;
		uint32 trackId;
		uint depth;

		Run(QuickTime::Version version, uint depth, QuickTime::DisplayModel::PaletteMode mode) : host(version, depth, mode), trackId(0), depth(depth) {}
	};

	static void store(byte *out, int bytesPerPixel, uint32 value) {
		if (bytesPerPixel == 2) {
			WRITE_UINT16(out, (uint16)value);
		} else if (bytesPerPixel == 4) {
			WRITE_UINT32(out, value);
		} else {
#ifdef SCUMM_LITTLE_ENDIAN
			out[0] = (byte)value;
			out[1] = (byte)(value >> 8);
			out[2] = (byte)(value >> 16);
#else
			out[0] = (byte)(value >> 16);
			out[1] = (byte)(value >> 8);
			out[2] = (byte)value;
#endif
		}
	}

	Run *runFor(const QuickTime::TrackInfo &track, uint depth) {
		for (uint i = 0; i < _runs.size(); i++) {
			if (_runs[i]->trackId == track.id && _runs[i]->depth == depth)
				return _runs[i];
		}

		QuickTime::Version version = _file.version();
		Run *run = new Run(version, depth, depth == 8 ? QuickTime::DisplayModel::kPaletteMovie : QuickTime::DisplayModel::kPaletteSystem);
		run->trackId = track.id;
		_runs.push_back(run);

		int width = (int)(((uint32)track.width + 0x8000) >> 16);
		int height = (int)(((uint32)track.height + 0x8000) >> 16);
		Common::Rect box(width, height);
		int32 duration = _file.info().duration;

		QuickTime::registerBuiltinCodecs(run->host.components(), version);
		run->host.setStream(_file.stream());
		run->host.setBox(box);
		run->host.setSegment(0, duration, duration);
		run->video.reset(new QuickTimeLegacy::VideoMedia(run->host, _file.info(), track));
		run->video->setBox(box);
		return run;
	}

	LoadedFile &_file;
	Common::Array<Run *> _runs;
	uint _failures;
};

/**
 * The place of the 'moov' atom of a movie file, found by walking its top level atoms.
 *
 * @param start  Receives where the atom starts.
 * @param end    Receives where it ends.
 * @return false when the file has none
 */
inline bool findMovieAtom(const Common::Array<byte> &bytes, uint &start, uint &end) {
	uint position = 0;

	while (position + 8 <= bytes.size()) {
		uint32 size = READ_BE_UINT32(&bytes[position]);
		uint32 type = READ_BE_UINT32(&bytes[position + 4]);

		if (size < 8 || position + size > bytes.size())
			return false;

		if (type == MKTAG('m', 'o', 'o', 'v')) {
			start = position;
			end = position + size;
			return true;
		}

		position += size;
	}

	return false;
}

/**
 * Damage a file: change some bytes of its 'moov' atom, with numbers that come from a seed. The same
 * seed damages the same bytes.
 *
 * @param bytes   The file, damaged in place.
 * @param seed    Chooses the damage.
 * @param flips   How many bytes to change.
 */
inline void damageMovieAtom(Common::Array<byte> &bytes, uint32 seed, uint flips) {
	uint start, end;
	if (!findMovieAtom(bytes, start, end))
		return;

	uint32 state = seed * 2654435761u + 12345u;
	for (uint i = 0; i < flips; i++) {
		state = state * 1664525u + 1013904223u;
		uint position = start + 8 + (state >> 8) % (end - start - 8);

		state = state * 1664525u + 1013904223u;
		switch ((state >> 24) & 3) {
		case 0:
			bytes[position] = 0;
			break;
		case 1:
			bytes[position] = 0xFF;
			break;
		case 2:
			bytes[position] = (byte)(bytes[position] ^ (1 << ((state >> 8) & 7)));
			break;
		default:
			bytes[position] = (byte)(state >> 16);
			break;
		}
	}
}

/**
 * The md5 of the red, green and blue bytes of the picture that the first video track of a movie
 * shows at a time.
 */
inline Common::String movieFrameDigest(LoadedFile &file, MovieTileDecoder &decoder, QuickTime::TimeValue movieTime) {
	const QuickTime::TrackInfo *track = file.source().findTrack(MKTAG('v', 'i', 'd', 'e'));
	uint32 sample = 0;
	if (!track || !QuickTimeVr::sampleAtMovieTime(file.info(), *track, movieTime, sample))
		return Common::String();

	Graphics::ManagedSurface surface;
	if (!decoder.decodeTile(track->id, sample, Graphics::PixelFormat::createFormatRGB24(), surface))
		return Common::String();

	Common::Array<byte> rgb;
	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			const byte *pixel = (const byte *)surface.getBasePtr(x, y);
			rgb.push_back(pixel[0]);
			rgb.push_back(pixel[1]);
			rgb.push_back(pixel[2]);
		}
	}

	Common::MemoryReadStream stream(rgb.data(), rgb.size());
	return Common::computeStreamMD5AsString(stream);
}

} // End of namespace QuickTimeVrLegacyTest

#endif
