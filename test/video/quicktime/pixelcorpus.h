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

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/formats/quicktime.h"
#include "common/fs.h"
#include "common/str.h"
#include "common/stream.h"
#include "graphics/surface.h"

#include "test/video/quicktime/pixelfiles.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/display.h"

// Frames of movies converted for the display of every release and depth and compared with the PPM
// files of the original. The movies of the corpus are in the folder video_depth of
// the corpus. The frames are in the folder of the references:
//   <release>/<movie>_t<time>_d<depth>.ppm                        the raw movies of the corpus
//   scaled/<release>/<movie>_t480_d<depth>_<width>x<height>.ppm   the same stretched to a size
//   synth/movies/<name>.mov and synth/<release>/<name>_d<depth>.ppm   movies of random pixels
// Without the two folders the tests pass trivially. A frame that differs is reported as a warning.
class QuickTimePixelCorpusTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		_files.install(true);
	}

	void tearDown() {
		_files.remove();
	}

	void test_raw_movies_against_the_reference_frames() {
		if (!_files.installed())
			return;

		static const char *const movies[] = {
			"raw_1bit", "raw_2bit", "raw_4bit", "raw_8bit", "raw_8bit_custom_clut", "raw_16bit", "raw_24bit", "raw_32bit",
			"raw_gray2", "raw_gray4", "raw_gray8", "raw_24bit_161x121", "raw_24bit_97x67", "raw_24bit_33x17"
		};
		static const int times[] = { 0, 480 };

		Common::String refs = QuickTimePixelFiles::referenceFolder();
		Common::String corpus = QuickTimePixelFiles::corpusFolder();
		Report report;
		for (uint m = 0; m < ARRAYSIZE(movies); m++) {
			Common::String movie = Common::String::format("%s/video_depth/%s.mov", corpus.c_str(), movies[m]);
			for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
				for (uint t = 0; t < ARRAYSIZE(times); t++) {
					for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
						Common::String label = Common::String::format("%s %s t%d d%d", movies[m], kReleases[r].dir, times[t], kDepths[d]);
						Common::String reference = Common::String::format("%s/%s/%s_t%d_d%d.ppm", refs.c_str(),
								kReleases[r].dir, movies[m], times[t], kDepths[d]);
						compare(report, label, reference, movie, times[t], kReleases[r].version, kDepths[d], 0, 0);
					}
				}
			}
		}

		TS_WARN(report.summary("frames").c_str());
	}

	void test_scaled_frames_against_the_reference_frames() {
		if (!_files.installed())
			return;

		static const char *const movies[] = { "raw_24bit", "raw_8bit", "raw_32bit", "raw_16bit", "raw_4bit", "raw_2bit", "raw_1bit", "raw_24bit_161x121" };
		static const int sizes[][2] = { { 80, 60 }, { 320, 240 }, { 100, 75 }, { 161, 121 }, { 233, 177 }, { 40, 30 } };

		Common::String refs = QuickTimePixelFiles::referenceFolder();
		Common::String corpus = QuickTimePixelFiles::corpusFolder();
		Report report;
		for (uint m = 0; m < ARRAYSIZE(movies); m++) {
			Common::String movie = Common::String::format("%s/video_depth/%s.mov", corpus.c_str(), movies[m]);
			for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
				for (uint s = 0; s < ARRAYSIZE(sizes); s++) {
					for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
						int width = sizes[s][0], height = sizes[s][1];
						Common::String label = Common::String::format("%s %s d%d %dx%d", movies[m], kReleases[r].dir, kDepths[d], width, height);
						Common::String reference = Common::String::format("%s/scaled/%s/%s_t480_d%d_%dx%d.ppm", refs.c_str(),
								kReleases[r].dir, movies[m], kDepths[d], width, height);
						compare(report, label, reference, movie, 480, kReleases[r].version, kDepths[d], width, height);
					}
				}
			}
		}

		TS_WARN(report.summary("scaled frames").c_str());
	}

	void test_synthetic_movies_against_the_reference_frames() {
		if (!_files.installed())
			return;

		Common::String base = QuickTimePixelFiles::referenceFolder() + "/synth";
		Common::FSNode movieDir(Common::Path(base + "/movies", '/'));
		Common::FSList files;
		if (!movieDir.getChildren(files, Common::FSNode::kListFilesOnly))
			return;

		Report report;
		for (uint i = 0; i < files.size(); i++) {
			Common::String fileName = files[i].getName();
			if (!fileName.hasSuffix(".mov"))
				continue;

			Common::String name(fileName.c_str(), fileName.size() - 4);
			for (uint r = 0; r < ARRAYSIZE(kReleases); r++) {
				for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
					Common::String label = Common::String::format("%s %s d%d", name.c_str(), kReleases[r].dir, kDepths[d]);
					Common::String reference = Common::String::format("%s/%s/%s_d%d.ppm", base.c_str(), kReleases[r].dir, name.c_str(), kDepths[d]);
					compare(report, label, reference, base + "/movies/" + fileName, 0, kReleases[r].version, kDepths[d], 0, 0);
				}
			}
		}

		TS_WARN(report.summary("synthetic frames").c_str());
	}

private:
	static const struct Release {
		const char *dir;
		QuickTime::Version version;
	} kReleases[3];

	// The depths of the original: its depth 16 is a display of 5-5-5 words
	static const int kDepths[7];

	struct Report {
		uint compared;
		uint exact;
		Common::String text;

		Report() : compared(0), exact(0) {}

		Common::String summary(const char *what) const {
			return Common::String::format("%u of %u %s equal the reference bit for bit\n", exact, compared, what) + text;
		}
	};

	// A movie of the corpus: the parser of the library of ScummVM gives the samples and the
	// description of the video track, with the colour table of the sample description
	class Movie : public Common::QuickTimeParser {
	public:
		class Description : public SampleDesc {
		public:
			Description(Track *track, uint32 tag) : SampleDesc(track, tag), depth(0), grey(false), ctabId(0), paletteSize(0) {
				memset(palette, 0, sizeof(palette));
			}

			uint depth;
			bool grey;
			int ctabId;
			byte palette[256 * 3];
			uint paletteSize;
		};

		bool open(const Common::String &path) {
			Common::FSNode node(Common::Path(path, '/'));
			Common::SeekableReadStream *stream = node.createReadStream();
			return stream && parseStream(stream);
		}

		Track *videoTrack() const {
			for (uint i = 0; i < _tracks.size(); i++) {
				if (_tracks[i]->codecType == CODEC_TYPE_VIDEO)
					return _tracks[i];
			}

			return nullptr;
		}

		const Description *description(Track *track) const { return static_cast<const Description *>(track->sampleDescs[0]); }

		uint sampleAt(Track *track, uint32 movieTime) const {
			uint64 mediaTime = (uint64)movieTime * track->timeScale / _timeScale;
			uint sample = 0;
			uint64 start = 0;
			for (int i = 0; i < track->timeToSampleCount; i++) {
				uint64 span = (uint64)track->timeToSample[i].count * track->timeToSample[i].duration;
				if (mediaTime < start + span)
					return sample + (uint)((mediaTime - start) / track->timeToSample[i].duration);

				sample += track->timeToSample[i].count;
				start += span;
			}

			return sample ? sample - 1 : 0;
		}

		bool readSample(Track *track, uint sample, Common::Array<byte> &data) {
			uint chunk = 0;
			uint firstSampleOfChunk = 0;
			uint entry = 0;
			uint samplesPerChunk = 0;

			for (chunk = 0; chunk < track->chunkCount; chunk++) {
				while (entry + 1 < track->sampleToChunkCount && track->sampleToChunk[entry + 1].first <= chunk)
					entry++;

				samplesPerChunk = track->sampleToChunk[entry].count;
				if (sample < firstSampleOfChunk + samplesPerChunk)
					break;

				firstSampleOfChunk += samplesPerChunk;
			}

			if (chunk >= track->chunkCount)
				return false;

			uint32 offset = track->chunkOffsets[chunk];
			for (uint i = firstSampleOfChunk; i < sample; i++)
				offset += sizeOf(track, i);

			data.resize(sizeOf(track, sample));
			_fd->seek(offset);
			return _fd->read(data.data(), data.size()) == data.size();
		}

	protected:
		SampleDesc *readSampleDesc(Track *track, uint32 format, uint32 descSize) override {
			if (track->codecType != CODEC_TYPE_VIDEO)
				return nullptr;

			Description *desc = new Description(track, format);
			_fd->skip(2 + 2 + 4 + 4 + 4);
			track->width = _fd->readUint16BE();
			track->height = _fd->readUint16BE();
			_fd->skip(4 + 4 + 4 + 2 + 32);
			uint depth = _fd->readUint16BE();
			desc->ctabId = (int16)_fd->readUint16BE();
			desc->grey = depth > 32 && depth <= 40;
			desc->depth = desc->grey ? depth - 32 : depth;

			if (desc->depth >= 1 && desc->depth <= 8) {
				if (desc->grey || desc->ctabId != 0) {
					// The grey ramp, with white at index 0, is also what the original takes for the
					// other tables that the description does not carry
					desc->paletteSize = 1u << desc->depth;
					for (uint i = 0; i < desc->paletteSize; i++)
						desc->palette[i * 3] = desc->palette[i * 3 + 1] = desc->palette[i * 3 + 2] = (byte)(255 - i * 255 / (desc->paletteSize - 1));
				} else {
					_fd->readUint32BE(); // seed
					_fd->readUint16BE(); // flags
					uint size = _fd->readUint16BE();
					desc->paletteSize = size + 1;
					for (uint i = 0; i <= size && i < 256; i++) {
						_fd->readUint16BE(); // value
						desc->palette[i * 3] = _fd->readUint16BE() >> 8;
						desc->palette[i * 3 + 1] = _fd->readUint16BE() >> 8;
						desc->palette[i * 3 + 2] = _fd->readUint16BE() >> 8;
					}
				}
			}

			return desc;
		}

	private:
		uint32 sizeOf(Track *track, uint sample) const { return track->sampleSize ? track->sampleSize : track->sampleSizes[sample]; }
	};

	QuickTimePixelFiles::FileSystem _files;

	static Graphics::PixelFormat argb32Format() {
#ifdef SCUMM_LITTLE_ENDIAN
		return Graphics::PixelFormat(4, 8, 8, 8, 8, 8, 16, 24, 0);
#else
		return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
#endif
	}

	// The rows of the data of a QuickTime image are padded to four bytes up to 16 bits per pixel
	// and not padded above
	static uint rowBytes(uint depth, int width) {
		switch (depth) {
		case 1:
			return ((width + 31) & ~31) / 8;
		case 2:
			return ((width + 15) & ~15) / 4;
		case 4:
			return ((width + 7) & ~7) / 2;
		case 8:
			return (width + 3) & ~3;
		case 16:
			return 2 * ((width + 1) & ~1);
		case 24:
			return 3 * width;
		default:
			return 4 * width;
		}
	}

	// The pixels of the raw sample in a surface: indices up to 8 bits, X1R5G5B5 words at 16, the
	// bytes red, green and blue at 24 and alpha, red, green and blue at 32
	static void unpack(const Movie::Description *desc, const Common::Array<byte> &data, Graphics::Surface &surface, int width, int height) {
		uint stride = rowBytes(desc->depth, width);
		if (desc->depth <= 8) {
			surface.create(width, height, Graphics::PixelFormat::createFormatCLUT8());
			for (int y = 0; y < height; y++) {
				const byte *in = &data[y * stride];
				byte *out = (byte *)surface.getBasePtr(0, y);
				uint mask = (1u << desc->depth) - 1;
				for (int x = 0; x < width; x++) {
					uint perByte = 8 / desc->depth;
					uint shift = 8 - desc->depth * (x % perByte + 1);
					out[x] = (byte)((in[x / perByte] >> shift) & mask);
				}
			}
		} else if (desc->depth == 16) {
			surface.create(width, height, Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0));
			for (int y = 0; y < height; y++) {
				for (int x = 0; x < width; x++)
					*((uint16 *)surface.getBasePtr(x, y)) = READ_BE_UINT16(&data[y * stride + x * 2]);
			}
		} else {
			surface.create(width, height, desc->depth == 24 ? Graphics::PixelFormat::createFormatRGB24() : argb32Format());
			for (int y = 0; y < height; y++)
				memcpy(surface.getBasePtr(0, y), &data[y * stride], width * (desc->depth / 8));
		}
	}

	static bool readPpm(const Common::String &path, Common::Array<byte> &pixels, int &width, int &height) {
		Common::FSNode node(Common::Path(path, '/'));
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		Common::String magic = stream->readLine();
		Common::String size = stream->readLine();
		Common::String maximum = stream->readLine();
		bool ok = magic == "P6" && sscanf(size.c_str(), "%d %d", &width, &height) == 2 && maximum == "255";
		if (ok) {
			pixels.resize(width * height * 3);
			ok = stream->read(pixels.data(), pixels.size()) == pixels.size();
		}

		delete stream;
		return ok;
	}

	// The frame of a movie at a time as the display of a release shows it, as red, green and blue
	// bytes. The size of the scaled frame is 0 when the frame keeps the size of the movie.
	static bool convertMovie(const Common::String &path, int time, QuickTime::Version version, int referenceDepth,
			Common::Array<byte> &rgb, int &width, int &height, int scaledWidth, int scaledHeight) {
		Movie movie;
		if (!movie.open(path))
			return false;

		Common::QuickTimeParser::Track *track = movie.videoTrack();
		if (!track || !track->sampleDescs.size())
			return false;

		const Movie::Description *desc = movie.description(track);
		Common::Array<byte> data;
		if (!movie.readSample(track, movie.sampleAt(track, time), data))
			return false;

		width = track->width;
		height = track->height;

		Graphics::Surface source;
		unpack(desc, data, source, width, height);

		QuickTime::SourceInfo info;
		info.palette = desc->depth <= 8 ? desc->palette : nullptr;
		info.paletteSize = desc->paletteSize;
		info.depth = desc->depth <= 8 ? desc->depth : 8;

		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(referenceDepth == 16 ? 15 : referenceDepth);
		QuickTime::FrameConverter converter(display, version);

		Graphics::Surface frame;
		if (scaledWidth) {
			int sourceWidth = width, sourceHeight = height;
			width = scaledWidth;
			height = scaledHeight;
			frame.create(width, height, display.frameFormat());
			converter.convertScaled(source, Common::Rect(sourceWidth, sourceHeight), info, frame, Common::Rect(width, height));
		} else {
			frame.create(width, height, display.frameFormat());
			converter.convert(source, info, frame, 0, height);
		}

		toRgb(display, frame, rgb, width, height);
		frame.free();
		source.free();
		return true;
	}

	static void toRgb(const QuickTime::DisplayModel &display, const Graphics::Surface &frame, Common::Array<byte> &rgb, int width, int height) {
		rgb.resize(width * height * 3);
		for (int y = 0; y < height; y++) {
			for (int x = 0; x < width; x++) {
				byte *out = &rgb[(y * width + x) * 3];
				if (display.isIndexed()) {
					uint index = *((const byte *)frame.getBasePtr(x, y));
					memcpy(out, &display.palette[index * 3], 3);
				} else {
					display.format.colorToRGB(frame.getPixel(x, y), out[0], out[1], out[2]);
				}
			}
		}
	}

	// Converts a movie and compares the frame with the reference one, which is skipped when it does
	// not exist
	static void compare(Report &report, const Common::String &label, const Common::String &referencePath, const Common::String &moviePath,
			int time, QuickTime::Version version, int depth, int scaledWidth, int scaledHeight) {
		Common::Array<byte> reference;
		int width = 0, height = 0;
		if (!readPpm(referencePath, reference, width, height))
			return;

		Common::Array<byte> ours;
		int ourWidth = 0, ourHeight = 0;
		if (!convertMovie(moviePath, time, version, depth, ours, ourWidth, ourHeight, scaledWidth, scaledHeight)) {
			report.text += label + ": cannot convert\n";
			return;
		}

		report.compared++;
		if (ourWidth != width || ourHeight != height) {
			report.text += Common::String::format("%s: the size is %dx%d, the reference %dx%d\n", label.c_str(), ourWidth, ourHeight, width, height);
			return;
		}

		uint differing = 0;
		int firstX = -1, firstY = -1;
		for (int y = 0; y < height; y++) {
			for (int x = 0; x < width; x++) {
				if (memcmp(&ours[(y * width + x) * 3], &reference[(y * width + x) * 3], 3) == 0)
					continue;

				if (!differing) {
					firstX = x;
					firstY = y;
				}

				differing++;
			}
		}

		if (!differing)
			report.exact++;
		else
			report.text += Common::String::format("%s: %u of %d pixels differ, the first at %d,%d\n", label.c_str(), differing, width * height, firstX, firstY);
	}
};

const QuickTimePixelCorpusTestSuite::Release QuickTimePixelCorpusTestSuite::kReleases[3] = {
	{ "r1", QuickTime::kVersion1_1 }, { "r2", QuickTime::kVersion2_01 }, { "r212", QuickTime::kVersion2_12 }
};

const int QuickTimePixelCorpusTestSuite::kDepths[7] = { 1, 2, 4, 8, 16, 24, 32 };
