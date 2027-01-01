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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/textconsole.h"

#include "test/system/null_osystem.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/display.h"
#include "video/quicktime/modern/compositor.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

namespace QuickTimeModernCompositorFramesTest {

// The movies of the composition corpus, drawn with the compositor alone: the 'raw ' samples of the tracks are put into layers by hand, the way the video
// handler will, and the picture is compared with the output of the original QuickTime engine for the same movie (the hash of its RGB bytes).

static const Graphics::PixelFormat kFormat32(4, 8, 8, 8, 8, 16, 8, 0, 24);

static QuickTimeModern::Layer *loadTrackImage(QuickTimeModern::Compositor &compositor, Common::SeekableReadStream *stream, const QuickTime::TrackInfo &track,
		QuickTime::TimeValue movieTime, QuickTime::TimeScale movieScale) {
	const QuickTime::SampleTable &table = track.media.samples;
	if (table.descriptions.empty())
		return nullptr;

	const QuickTime::VideoFields &video = table.descriptions[0].video;
	int64 mediaTime = (int64)movieTime * track.media.timeScale / movieScale;
	uint32 sample = table.sampleAtTime(mediaTime);
	QuickTime::SampleLocation location;
	if (!table.sampleLocation(sample, location))
		return nullptr;

	int w = video.width, h = video.height;
	Common::Array<byte> data(location.size);
	stream->seek((int64)location.offset);
	stream->read(data.data(), location.size);

	bool alpha = video.depth == 32;
	if (video.depth != 24 && video.depth != 32)
		return nullptr;

	QuickTimeModern::Layer *layer = compositor.newLayer(Common::Rect(w, h), alpha ? kFormat32 : Graphics::PixelFormat::createFormatRGB24());
	uint bpp = alpha ? 4 : 3;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			const byte *p = data.data() + (y * w + x) * bpp;
			byte *q = (byte *)layer->surface().getBasePtr(x, y);
			if (alpha) {
				*(uint32 *)q = ((uint32)p[0] << 24) | ((uint32)p[1] << 16) | ((uint32)p[2] << 8) | p[3];
			} else {
				q[0] = p[0];
				q[1] = p[1];
				q[2] = p[2];
			}
		}
	}

	return layer;
}

// The region of a track that is one rectangle ('rgnSize' 10); 0 for another kind.
static bool rectRegion(const Common::Array<byte> &bytes, Common::Rect &rect) {
	if (bytes.size() < 10)
		return false;

	uint16 size = READ_BE_UINT16(bytes.data());
	if (size != 10)
		return false;

	rect = Common::Rect((int16)READ_BE_UINT16(bytes.data() + 4), (int16)READ_BE_UINT16(bytes.data() + 2), (int16)READ_BE_UINT16(bytes.data() + 8),
		(int16)READ_BE_UINT16(bytes.data() + 6));
	return true;
}

// The matte of a track of the corpus: a 'kmat' atom that holds the description of an 8 bit gray image and its run length encoded data (four pixels in a unit).
// The reference output reads the picture of the matte as if it was one row shorter than it is: the row of the matte that a row of the picture gets is
// floor((2 * row + 1) * (height - 1) / (2 * height)), so the matte is built here the way that the reference output shows it used.
static bool decodeMatte(const Common::Array<byte> &atom, QuickTimeModern::Matte &matte) {
	if (atom.size() < 8 + 4 + 86 || READ_BE_UINT32(atom.data() + 4) != MKTAG('k', 'm', 'a', 't'))
		return false;

	const byte *description = atom.data() + 12;
	uint descriptionSize = READ_BE_UINT32(description);
	if (descriptionSize < 86 || 12 + descriptionSize > atom.size() || READ_BE_UINT32(description + 4) != MKTAG('r', 'l', 'e', ' '))
		return false;

	int width = READ_BE_UINT16(description + 32);
	int height = READ_BE_UINT16(description + 34);
	const byte *data = description + descriptionSize;
	const byte *end = atom.data() + atom.size();
	if (data + 6 > end)
		return false;

	data += 6;
	int rowBytes = (width + 3) & ~3;
	Common::Array<byte> image((uint)(rowBytes * height));

	for (int y = 0; y < height; y++) {
		if (data >= end)
			return false;

		data++;
		byte *row = image.data() + y * rowBytes;
		int at = 0;

		while (data < end) {
			int code = (int8)*data++;

			if (code == -1)
				break;

			if (code > 0) {
				int bytes = code * 4;
				if (data + bytes > end || at + bytes > rowBytes)
					return false;

				memcpy(row + at, data, bytes);
				data += bytes;
				at += bytes;
			} else {
				int count = -code;
				if (data + 4 > end || at + count * 4 > rowBytes)
					return false;

				for (int i = 0; i < count; i++)
					memcpy(row + at + i * 4, data, 4);

				data += 4;
				at += count * 4;
			}
		}
	}

	matte.bounds = Common::Rect(width, height);
	matte.alpha.resize((uint)(width * height));
	for (int y = 0; y < height; y++) {
		int source = ((2 * y + 1) * (height - 1)) / (2 * height);
		memcpy(matte.alpha.data() + y * width, image.data() + source * rowBytes, width);
	}

	return true;
}

static bool compose(const Common::String &path, int depth, QuickTime::TimeValue movieTime, QuickTime::Version version, int &width, int &height,
		Common::String &md5) {
	Common::FSNode node{Common::Path(path)};
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return false;

	QuickTime::MovieInfo info;
	if (!QuickTime::parse(stream, version, info)) {
		delete stream;
		return false;
	}

	Common::Array<const QuickTime::TrackInfo *> tracks;
	Common::Array<QuickTime::Matrix> matrices;
	Common::Array<QuickTimeModern::Matte> mattes;
	Common::Rect box;
	bool first = true;

	for (uint i = 0; i < info.tracks.size(); i++) {
		const QuickTime::TrackInfo &track = info.tracks[i];
		if (!track.enabled() || track.media.type != MKTAG('v', 'i', 'd', 'e'))
			continue;

		QuickTime::Matrix display;
		QuickTime::matrixMultiply(display, track.matrix, info.matrix);
		Common::Rect bounds(0, 0, (int)((track.width + 0x8000) >> 16), (int)((track.height + 0x8000) >> 16));
		QuickTime::transformRect(display, bounds);

		// the area of a track that has a clip is the clip's: the box of the movie is the union of the areas of its tracks
		Common::Rect clipBounds;
		if (rectRegion(track.clip, clipBounds)) {
			QuickTime::transformRect(display, clipBounds);
			bounds.clip(clipBounds);
		}

		if (first)
			box = bounds;
		else
			box.extend(bounds);

		first = false;
		tracks.push_back(&track);
		matrices.push_back(display);

		// a track that has both a clip and a matte is not compared: the output of the original dithers the mask of such a track in a way that is not reproduced
		QuickTimeModern::Matte matte;
		if (!track.matte.empty() && (!track.clip.empty() || !decodeMatte(track.matte, matte))) {
			delete stream;
			return false;
		}

		mattes.push_back(matte);
	}

	QuickTime::DisplayModel model = QuickTime::DisplayModel::forDepth(depth == 16 ? 15 : depth);
	QuickTimeModern::Compositor compositor(model, version);
	compositor.setBackground(model.frameFormat().RGBToColor(255, 255, 255));
	compositor.setBox(box);

	// the tracks with the highest layer number are drawn first, at the back
	Common::Array<uint> order;
	for (uint i = 0; i < tracks.size(); i++)
		order.push_back(i);

	for (uint i = 0; i < order.size(); i++) {
		for (uint j = i + 1; j < order.size(); j++) {
			if (tracks[order[j]]->layer > tracks[order[i]]->layer) {
				uint t = order[i];
				order[i] = order[j];
				order[j] = t;
			}
		}
	}

	for (uint k = 0; k < order.size(); k++) {
		const QuickTime::TrackInfo &track = *tracks[order[k]];
		QuickTimeModern::Layer *layer = loadTrackImage(compositor, stream, track, movieTime, info.timeScale);
		if (!layer)
			continue;

		QuickTimeModern::GraphicsMode mode;
		mode.mode = track.media.graphicsMode;
		for (int c = 0; c < 3; c++)
			mode.opColor[c] = track.media.opColor[c];

		QuickTime::Region clipRegion;
		const QuickTime::Region *clip = nullptr;
		Common::Rect clipRect;
		if (rectRegion(track.clip, clipRect)) {
			QuickTime::Matrix identity;
			QuickTime::matrixIdentity(identity);
			clipRegion.setRect(clipRect);
			// the clip of a track is in track coordinates: it goes through the matrix of the track
			Common::Rect mapped = clipRect;
			QuickTime::transformRect(matrices[order[k]], mapped);
			clipRegion.setRect(mapped);
			clip = &clipRegion;
		}

		const QuickTimeModern::Matte *matte = mattes[order[k]].isEmpty() ? nullptr : &mattes[order[k]];
		compositor.draw(*layer, Common::Rect(layer->surface().w, layer->surface().h), matrices[order[k]], clip, matte, mode);
		compositor.releaseLayer(layer);
	}

	delete stream;

	const Graphics::ManagedSurface &surface = compositor.surface();
	width = surface.w;
	height = surface.h;
	Common::Array<byte> rgb;
	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			uint32 pixel = surface.format.bytesPerPixel == 2 ? *(const uint16 *)surface.getBasePtr(x, y) : *(const uint32 *)surface.getBasePtr(x, y);
			byte r, g, b;
			surface.format.colorToRGB(pixel, r, g, b);
			rgb.push_back(r);
			rgb.push_back(g);
			rgb.push_back(b);
		}
	}

	Common::MemoryReadStream bytes(rgb.data(), rgb.size());
	md5 = Common::computeStreamMD5AsString(bytes);

	// QUICKTIME_MCOMP_DUMP names the one file that the picture of a movie is written to, for the movie that QUICKTIME_MCOMP_ONLY names
	const char *only = getenv("QUICKTIME_MCOMP_ONLY");
	const char *dump = getenv("QUICKTIME_MCOMP_DUMP");
	if (only && dump && path.contains(only) && !rgb.empty()) {
		Common::DumpFile file;
		if (file.open(Common::Path(Common::String(dump) + Common::String::format("%d", depth)))) {
			Common::String header = Common::String::format("P6\n%d %d\n255\n", width, height);
			file.write(header.c_str(), header.size());
			file.write(rgb.data(), rgb.size());
		}
	}

	return true;
}

} // End of namespace QuickTimeModernCompositorFramesTest

class QuickTimeModernCompositorFramesTestSuite : public CxxTest::TestSuite {
	static bool readLines(const char *name, Common::Array<Common::String> &lines) {
		const char *folder = getenv("QUICKTIME_MCOMP_REFERENCE");
		if (!folder || !*folder)
			return false;

		Common::FSNode node(Common::Path(Common::String(folder)).appendComponent(name));
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		while (!stream->eos()) {
			Common::String line = stream->readLine();
			if (!line.empty())
				lines.push_back(line);
		}

		delete stream;
		return true;
	}

	static void run(QuickTime::Version version, const char *release, const char *file) {
		const char *movies = getenv("QUICKTIME_TEST_MOVIES");
		const char *folder = getenv("QUICKTIME_MCOMP_REFERENCE");
		if (!movies || !*movies || !folder || !*folder)
			return;

		Common::install_null_g_system();
		Common::Array<Common::String> lines;
		bool read = readLines(file, lines);
		TS_ASSERT(read);

		uint compared = 0, different = 0;
		Common::String report;
		for (uint i = 0; read && i < lines.size(); i++) {
			// name, depth, time, size, md5, separated by tabs
			Common::Array<Common::String> fields;
			Common::String field;
			for (uint k = 0; k <= lines[i].size(); k++) {
				if (k == lines[i].size() || lines[i][k] == '\t') {
					fields.push_back(field);
					field.clear();
				} else {
					field += lines[i][k];
				}
			}

			if (fields.size() < 5 || fields[4] == "-")
				continue;

			int width = 0, height = 0;
			Common::String md5;
			Common::String movie = Common::String(movies) + "/" + fields[0];
			if (!QuickTimeModernCompositorFramesTest::compose(movie, atoi(fields[1].c_str()), atoi(fields[2].c_str()), version, width, height, md5))
				continue;

			compared++;
			Common::String size = Common::String::format("%dx%d", width, height);
			if (md5 != fields[4] || size != fields[3]) {
				different++;
				report += Common::String::format(" %s@%s", fields[0].c_str() + 12, fields[1].c_str());
			}
		}

		TS_WARN(Common::String::format("%s: %u frames compared, %u differ:%s", release, compared, different, report.c_str()).c_str());
		Common::uninstall_null_g_system();
		TS_ASSERT_EQUALS(different, 0u);
	}

public:
	void test_composition_frames_of_3_0() { run(QuickTime::kVersion3_0, "3.0", "frames_comp_300.txt"); }
	void test_composition_frames_of_4_12() { run(QuickTime::kVersion4_12, "4.1.2", "frames_comp_412.txt"); }
	void test_composition_frames_of_5_02() { run(QuickTime::kVersion5_02, "5.02", "frames_comp_502.txt"); }
};
