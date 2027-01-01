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

#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "common/array.h"
#include "common/file.h"
#include "common/formats/quicktime.h"
#include "common/fs.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/system.h"
#include "image/codecs/codec.h"
#include "test/system/null_osystem.h"
#include "video/qt_data.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/component/negotiation.h"
#include "video/quicktime/display.h"

namespace QuickTimeCodecCorpus {

/**
 * Reaches the graphics manager of the null OSystem of the tests.
 *
 * Cinepak asks the screen format of the system when it is created.
 */
class CorpusGraphicsSlot : public ModularGraphicsBackend {
public:
	static GraphicsManager *&slot(ModularGraphicsBackend *backend) { return backend->*(&CorpusGraphicsSlot::_graphicsManager); }
};

/**
 * The video track of a movie file.
 */
class CorpusMovie : public Common::QuickTimeParser {
public:
	struct Description : public SampleDesc {
		Description(Track *track, uint32 tag) : SampleDesc(track, tag), depth(0), colorTableId(0), width(0), height(0), paletteSize(0) {
			memset(palette, 0, sizeof(palette));
		}

		uint16 depth;
		uint16 colorTableId;
		uint16 width;
		uint16 height;
		uint paletteSize;
		byte palette[768];
	};

	bool open(const Common::String &path) {
		Common::FSNode node(Common::Path(path, '/'));
		Common::SeekableReadStream *stream = node.createReadStream();
		return stream && parseStream(stream, DisposeAfterUse::YES);
	}

	Track *video() {
		for (uint i = 0; i < _tracks.size(); i++) {
			if (_tracks[i]->codecType == CODEC_TYPE_VIDEO)
				return _tracks[i];
		}

		return nullptr;
	}

	/** The description that a sample uses, both counted from 0. */
	uint descriptionOf(Track *track, uint32 index) const {
		uint32 inRun = index - 1;
		for (uint32 i = 0; i < track->sampleToChunkCount; i++) {
			const uint32 next = i + 1 < track->sampleToChunkCount ? track->sampleToChunk[i + 1].first : track->chunkCount;
			const uint32 samples = (next - track->sampleToChunk[i].first) * track->sampleToChunk[i].count;
			if (inRun < samples)
				return track->sampleToChunk[i].id ? track->sampleToChunk[i].id - 1 : 0;

			inRun -= samples;
		}

		return 0;
	}

	/** The bytes of sample @p index, counted from 1. */
	bool sample(Track *track, uint32 index, Common::Array<byte> &out) {
		uint32 inRun = index - 1;
		uint32 chunk = 0;
		uint32 firstOfChunk = 0;
		for (uint32 i = 0; i < track->sampleToChunkCount; i++) {
			const uint32 next = i + 1 < track->sampleToChunkCount ? track->sampleToChunk[i + 1].first : track->chunkCount;
			const uint32 samples = (next - track->sampleToChunk[i].first) * track->sampleToChunk[i].count;
			if (inRun < samples) {
				chunk = track->sampleToChunk[i].first + inRun / track->sampleToChunk[i].count;
				firstOfChunk = index - 1 - inRun % track->sampleToChunk[i].count;
				break;
			}

			inRun -= samples;
		}

		uint32 offset = track->chunkOffsets[chunk];
		for (uint32 s = firstOfChunk; s < index - 1; s++)
			offset += track->sampleSize ? track->sampleSize : track->sampleSizes[s];

		const uint32 size = track->sampleSize ? track->sampleSize : track->sampleSizes[index - 1];
		out.resize(size);
		_fd->seek(offset);
		return _fd->read(out.data(), size) == size;
	}

protected:
	SampleDesc *readSampleDesc(Track *track, uint32 format, uint32 descSize) override {
		if (track->codecType != CODEC_TYPE_VIDEO)
			return nullptr;

		Description *entry = new Description(track, format);
		_fd->skip(16); // version, revision, vendor, temporal and spatial quality
		entry->width = _fd->readUint16BE();
		entry->height = _fd->readUint16BE();
		if (entry->width)
			track->width = entry->width;

		if (entry->height)
			track->height = entry->height;

		_fd->skip(14 + 32); // resolutions, data size, frame count, compressor name
		entry->depth = _fd->readUint16BE();
		entry->colorTableId = _fd->readUint16BE();

		const uint colorDepth = entry->depth & 0x1F;
		const bool grey = (entry->depth & 0x20) != 0;
		if (colorDepth == 2 || colorDepth == 4 || colorDepth == 8) {
			entry->paletteSize = 1u << colorDepth;
			if (grey) {
				const uint count = entry->paletteSize;
				int level = 255;
				const int step = 256 / (count - 1);
				for (uint i = 0; i < count; i++) {
					entry->palette[i * 3] = entry->palette[i * 3 + 1] = entry->palette[i * 3 + 2] = (byte)level;
					level = MAX(level - step, 0);
				}
			} else if (entry->colorTableId & 0x08) {
				// the default colour table of the depth
				if (colorDepth == 2)
					memcpy(entry->palette, Video::quickTimeDefaultPalette4, sizeof(Video::quickTimeDefaultPalette4));
				else if (colorDepth == 4)
					memcpy(entry->palette, Video::quickTimeDefaultPalette16, sizeof(Video::quickTimeDefaultPalette16));
				else
					memcpy(entry->palette, Video::quickTimeDefaultPalette256, sizeof(Video::quickTimeDefaultPalette256));
			} else {
				const uint32 start = _fd->readUint32BE();
				_fd->readUint16BE();
				const uint16 end = _fd->readUint16BE();
				entry->paletteSize = (uint)end + 1;
				for (uint32 i = start; i <= end && i < 256; i++) {
					_fd->readUint16BE();
					entry->palette[i * 3] = _fd->readUint16BE() >> 8;
					entry->palette[i * 3 + 1] = _fd->readUint16BE() >> 8;
					entry->palette[i * 3 + 2] = _fd->readUint16BE() >> 8;
				}
			}
		}

		return entry;
	}
};

/** A binary PPM, the way the tool of the original writes its frames. */
struct CorpusPpm {
	int w, h;
	Common::Array<byte> rgb;

	bool load(const Common::String &path) {
		Common::FSNode node(Common::Path(path, '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
		if (!stream || stream->readLine() != "P6")
			return false;

		const Common::String dims = stream->readLine();
		stream->readLine();
		w = h = 0;
		sscanf(dims.c_str(), "%d %d", &w, &h);
		rgb.resize(w * h * 3);
		return w > 0 && h > 0 && stream->read(rgb.data(), rgb.size()) == rgb.size();
	}
};

/**
 * The red, green and blue bytes of a display bitmap.
 *
 * For some of the modules the tool of the original dumps displays of 8, 15, 16 and 24 bits from a
 * buffer laid out in segments of 64 KB that hold a whole number of groups of @p lineGroup rows,
 * with rows of an even number of bytes. When @p lineGroup is not 0, the rows are read from the flat
 * bitmap the way the tool reads them, which skips the unused end of every segment. Pixels that fall
 * beyond the bitmap are marked as not valid.
 */
void readDisplay(const Graphics::Surface &bitmap, const byte *palette, uint lineGroup, Common::Array<byte> &rgb, Common::Array<byte> &valid) {
	const int width = bitmap.w;
	const int height = bitmap.h;
	const uint bytesPerPixel = bitmap.format.bytesPerPixel;
	const uint stride = (width * bytesPerPixel + 1) & ~1u;
	const bool segmented = lineGroup != 0 && stride * lineGroup <= 65536;
	const uint rowsPerSegment = segmented ? (65536 / (stride * lineGroup)) * lineGroup : height;
	const uint gap = segmented ? 65536 - rowsPerSegment * stride : 0;

	Common::Array<byte> flat;
	flat.resize(stride * height);
	for (int y = 0; y < height; y++)
		memcpy(&flat[y * stride], bitmap.getBasePtr(0, y), width * bytesPerPixel);

	rgb.resize(width * height * 3);
	memset(rgb.data(), 0, rgb.size());
	valid.resize(width * height);
	for (int y = 0; y < height; y++) {
		const uint rowStart = y * stride + gap * (y / rowsPerSegment);
		for (int x = 0; x < width; x++) {
			const uint offset = rowStart + x * bytesPerPixel;
			byte *out = &rgb[(y * width + x) * 3];

			// the bytes of a pixel that reaches past the bitmap read as zeros
			byte pixelBytes[4] = {0, 0, 0, 0};
			const uint available = offset < flat.size() ? MIN<uint>(bytesPerPixel, flat.size() - offset) : 0;
			if (available)
				memcpy(pixelBytes, &flat[offset], available);

			valid[y * width + x] = available == bytesPerPixel;
			Graphics::Surface pixel;
			pixel.init(1, 1, bytesPerPixel, pixelBytes, bitmap.format);
			const uint32 value = pixel.getPixel(0, 0);
			if (palette && bytesPerPixel == 1) {
				out[0] = palette[value * 3];
				out[1] = palette[value * 3 + 1];
				out[2] = palette[value * 3 + 2];
			} else {
				bitmap.format.colorToRGB(value, out[0], out[1], out[2]);
			}
		}
	}
}

void framePixel(const Graphics::Surface &frame, const byte *palette, int x, int y, byte rgb[3]) {
	const uint32 value = frame.getPixel(x, y);
	if (frame.format.bytesPerPixel == 1) {
		rgb[0] = palette[value * 3];
		rgb[1] = palette[value * 3 + 1];
		rgb[2] = palette[value * 3 + 2];
	} else {
		frame.format.colorToRGB(value, rgb[0], rgb[1], rgb[2]);
	}
}

} // End of namespace QuickTimeCodecCorpus

/**
 * Runs the samples of corpus movies through the built-in decompressors and compares the
 * frames with the output of the original.
 *
 * The component manager finds the codec, PreDecompress negotiates and
 * DecompressBand decodes, the way the engine does it. The frames are compared
 * with the ones that the original engine writes for the same movie, release
 * and sample, made with the present-sequence mode of its dump tool.
 * QUICKTIME_CODEC_REFS names the folder that holds the list of cases (cases.txt,
 * one line per case: name|release|movie|first sample|last sample, and optionally
 * the matrix scale and the display depth) and the references. A reference is the
 * PPM of the frame, which gives pixel counts for a difference, or a line of
 * hashes.txt: the file name of the frame without its extension, a bar and the md5
 * of its red, green and blue bytes. Every case has to match, except the ones that
 * known_differences.txt lists (name|release|scale|depth, one per line); those are
 * only reported. QUICKTIME_CODEC_DUMP names a folder where the frames of the
 * library are written as PPMs, to look at a case that fails. Without
 * QUICKTIME_CODEC_REFS the test does nothing.
 */
class QuickTimeCodecCorpusTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
		_graphics = new NullGraphicsManager();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		_graphics->initSize(16, 16, &format);
		QuickTimeCodecCorpus::CorpusGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = _graphics;
	}

	void tearDown() {
		QuickTimeCodecCorpus::CorpusGraphicsSlot::slot(dynamic_cast<ModularGraphicsBackend *>(g_system)) = nullptr;
		delete _graphics;
		Common::uninstall_null_g_system();
	}

	void test_frames_against_the_original() {
		const char *refs = getenv("QUICKTIME_CODEC_REFS");
		if (!refs)
			return;

		Common::FSNode list(Common::Path(Common::String(refs) + "/cases.txt", '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(list.createReadStream());
		TS_ASSERT(stream);
		if (!stream)
			return;

		HashList hashes, known;
		Common::FSNode hashFile(Common::Path(Common::String(refs) + "/hashes.txt", '/'));
		Common::ScopedPtr<Common::SeekableReadStream> hashStream(hashFile.createReadStream());
		while (hashStream && !hashStream->eos()) {
			const Common::String line = hashStream->readLine();
			const int bar = line.findLastOf('|');
			if (bar > 0)
				hashes.setVal(line.substr(0, bar), line.substr(bar + 1));
		}

		Common::FSNode knownFile(Common::Path(Common::String(refs) + "/known_differences.txt", '/'));
		Common::ScopedPtr<Common::SeekableReadStream> knownStream(knownFile.createReadStream());
		while (knownStream && !knownStream->eos()) {
			const Common::String line = knownStream->readLine();
			if (!line.empty())
				known.setVal(line, "known");
		}

		while (!stream->eos()) {
			const Common::String line = stream->readLine();
			if (line.empty())
				continue;

			Common::Array<Common::String> fields;
			for (uint start = 0, i = 0; i <= line.size(); i++) {
				if (i == line.size() || line[i] == '|') {
					fields.push_back(line.substr(start, i - start));
					start = i + 1;
				}
			}

			// the last two fields are optional: the matrix scale (1, 2 or 4 for half size) and the
			// display depth (15, 24 or 32)
			if (fields.size() >= 5) {
				const int scale = fields.size() > 5 ? atoi(fields[5].c_str()) : 1;
				const int depth = fields.size() > 6 ? atoi(fields[6].c_str()) : 32;
				runCase(refs, hashes, known, fields[0], atoi(fields[1].c_str()), fields[2], atoi(fields[3].c_str()), atoi(fields[4].c_str()),
					scale ? scale : 1, depth);
			}
		}
	}

	/**
	 * Decodes the frames of corpus movies through the adapter, as raw output in the native format,
	 * and through the stock decoder of ScummVM, and counts the frames that are identical. The stock
	 * decoders are expected to agree where the movie has no content they draw differently from the
	 * module; the other counts are only reported. QUICKTIME_TEST_MOVIES names the folder of the
	 * corpus; without the variable the test does nothing.
	 */
	void test_frames_against_the_stock_decoders() {
		using namespace QuickTime;
		using namespace QuickTimeCodecCorpus;
		const char *folder = getenv("QUICKTIME_TEST_MOVIES");
		if (!folder)
			return;

		static const struct {
			const char *path;
			bool expectIdentical;
		} kMovies[] = {
			{"video_codecs/smc_160x120.mov", true},
			{"video_depth/rle_8bit.mov", true},
			{"video_depth/rle_16bit.mov", true},
			{"video_depth/rle_24bit.mov", true},
			{"video_codecs/cvid_keyint_1.mov", false},
			{"video_codecs/rpza_160x120.mov", false},
			{"video_depth/raw_24bit.mov", false}
		};

		const Version version = kVersion2_12;
		for (uint m = 0; m < ARRAYSIZE(kMovies); m++) {
			CorpusMovie movie;
			if (!movie.open(Common::String(folder) + "/" + kMovies[m].path))
				continue;

			CorpusMovie::Track *track = movie.video();
			TS_ASSERT(track != nullptr);
			if (!track)
				continue;

			CorpusMovie::Description *description = (CorpusMovie::Description *)track->sampleDescs[0];
			const uint16 width = track->width;
			const uint16 height = track->height;

			QuickTimeLegacy::ComponentManager manager(version);
			registerBuiltinCodecs(manager, kVersion2_12);
			DecompressRequest query;
			query.width = width;
			query.height = height;
			query.depth = description->depth;
			query.palette = description->palette;
			query.paletteSize = description->paletteSize;
			query.outputType = kOutputRaw;
			query.sourceRect = Common::Rect(width, height);
			DecompressorChoice choice;
			TS_ASSERT_EQUALS(findBestDecompressor(manager, version, description->getCodecTag(), kBitmapDib, query, choice), kNoErr);
			if (!choice.instance)
				continue;

			Graphics::PixelFormat rawFormat = Graphics::PixelFormat::createFormatCLUT8();
			if (choice.capabilities.wantedPixelSize == 16)
				rawFormat = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
			else if (choice.capabilities.wantedPixelSize == 24)
				rawFormat = Graphics::PixelFormat::createFormatRGB24();
			else if (choice.capabilities.wantedPixelSize == 32)
				rawFormat = Graphics::PixelFormat::createFormatARGB32();

			Graphics::Surface raw;
			raw.create(width + choice.capabilities.extendWidth, height + choice.capabilities.extendHeight, rawFormat);
			Common::ScopedPtr<Image::Codec> stock(Image::createQuickTimeCodec(description->getCodecTag(), width, height, description->depth));
			TS_ASSERT(stock);
			if (!stock)
				continue;

			uint identical = 0, different = 0, refused = 0;
			const int frames = MIN<int>(6, track->frameCount);
			for (int k = 1; k <= frames; k++) {
				Common::Array<byte> data;
				TS_ASSERT(movie.sample(track, k, data));

				DecompressRequest request = query;
				request.compressed = data.data();
				request.compressedSize = data.size();
				request.frameNumber = k;
				request.stopRow = height;
				request.destination = &raw;
				request.bitmapType = kBitmapDib;
				TS_ASSERT_EQUALS(callDecompressBand(manager, choice.instance, request), kNoErr);

				Common::MemoryReadStream stream(data.data(), data.size());
				const Graphics::Surface *direct = stock->decodeFrame(stream);
				if (!direct) {
					refused++;
					continue;
				}

				bool same = true;
				for (int y = 0; y < height && same; y++) {
					for (int x = 0; x < width && same; x++) {
						byte a[3], b[3];
						framePixel(raw, description->palette, x, y, a);
						framePixel(*direct, description->palette, x, y, b);
						same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
					}
				}

				if (same)
					identical++;
				else
					different++;
			}

			if (kMovies[m].expectIdentical)
				TSM_ASSERT_EQUALS(kMovies[m].path, different + refused, 0u);

			TS_WARN(Common::String::format("%s: %u frames identical to the stock decoder, %u different, %u refused by it", kMovies[m].path,
				identical, different, refused).c_str());
			manager.close(choice.instance);
			raw.free();
		}
	}

private:
	NullGraphicsManager *_graphics;

	// What the engine keeps for a sample description: the codec that won the negotiation and the
	// buffer it writes to.
	struct Instance {
		QuickTime::DecompressorChoice choice;
		Graphics::Surface raw;
		bool ready;
		Instance() : ready(false) {}
	};

	typedef Common::HashMap<Common::String, Common::String> HashList;

	void runCase(const Common::String &refs, const HashList &hashes, const HashList &known, const Common::String &name, int release,
			const Common::String &moviePath, int first, int last, int scale, int depth) {
		using namespace QuickTime;
		using namespace QuickTimeCodecCorpus;

		CorpusMovie movie;
		TS_ASSERT(movie.open(moviePath));
		CorpusMovie::Track *track = movie.video();
		TS_ASSERT(track != nullptr);
		if (!track)
			return;

		const Version version = release == 1 ? kVersion1_1 : (release == 2 ? kVersion2_01 : kVersion2_12);
		const DisplayModel display = DisplayModel::forDepth(depth == 16 ? 15 : depth);
		FrameConverter converter(display, version);

		QuickTimeLegacy::ComponentManager manager(version);
		TS_ASSERT_EQUALS(registerBuiltinCodecs(manager, version), 5u);

		// the bitmap type that the display of the original reports: the 16-bit releases fall back
		// to a bitmap that no codec writes at 32 bits
		uint8 bitmapType = kBitmapDib;
		if (depth == 8)
			bitmapType = kBitmapIndex8;
		else if (depth == 24)
			bitmapType = kBitmapRgb888;
		else if (depth == 16 || depth == 15)
			bitmapType = kBitmapRgb555;
		else if (depth == 32 && release == 212)
			bitmapType = kBitmapBgra32;

		const uint16 imageWidth = track->width;
		const uint16 imageHeight = track->height;
		const uint16 width = scale == 4 ? imageWidth / 2 : imageWidth * scale;
		const uint16 height = scale == 4 ? imageHeight / 2 : imageHeight * scale;
		Matrix matrix;
		memset(&matrix, 0, sizeof(matrix));
		matrix.m[0][0] = matrix.m[1][1] = scale == 2 ? 0x20000 : (scale == 4 ? 0x8000 : 0x10000);
		matrix.m[2][2] = 0x40000000;

		Common::Array<Instance> instances;
		instances.resize(track->sampleDescs.size());

		Graphics::Surface output;
		output.create(width, height, display.format);

		uint identical = 0, identicalSegmented = 0, byHash = 0, different = 0, missing = 0, failed = 0, worst = 0;
		int firstDifferent = 0;
		const char *kind = "raw";
		for (int k = 1; k <= last; k++) {
			Common::Array<byte> data;
			TS_ASSERT(movie.sample(track, k, data));

			const uint index = movie.descriptionOf(track, k);
			CorpusMovie::Description *description = (CorpusMovie::Description *)track->sampleDescs[index];
			Instance &instance = instances[index];
			const uint16 descWidth = description->width ? description->width : imageWidth;
			const uint16 descHeight = description->height ? description->height : imageHeight;

			DecompressRequest query;
			query.width = descWidth;
			query.height = descHeight;
			query.depth = description->depth;
			query.palette = description->palette;
			query.paletteSize = description->paletteSize;
			query.outputType = kOutputBitmap;
			query.sourceRect = Common::Rect(descWidth, descHeight);
			query.destRect = Common::Rect(width, height);
			query.matrix = scale == 1 ? nullptr : &matrix;
			query.dither = converter.ditherTable();

			if (!instance.ready) {
				TS_ASSERT_EQUALS(findBestDecompressor(manager, version, description->getCodecTag(), bitmapType, query, instance.choice), kNoErr);
				if (!instance.choice.instance)
					return;

				const CodecCapabilities &caps = instance.choice.capabilities;
				if (caps.outputType == kOutputRaw) {
					Graphics::PixelFormat rawFormat = Graphics::PixelFormat::createFormatCLUT8();
					if (caps.wantedPixelSize == 16)
						rawFormat = Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
					else if (caps.wantedPixelSize == 24)
						rawFormat = Graphics::PixelFormat::createFormatRGB24();
					else if (caps.wantedPixelSize == 32)
						rawFormat = Graphics::PixelFormat::createFormatARGB32();

					instance.raw.create(descWidth + caps.extendWidth, descHeight + caps.extendHeight, rawFormat);
				}

				instance.ready = true;
			}

			DecompressRequest request = query;
			request.compressed = data.data();
			request.compressedSize = data.size();
			request.frameNumber = k;
			request.stopRow = descHeight;
			request.matrix = query.matrix;
			request.outputType = instance.choice.capabilities.outputType;
			request.bitmapType = bitmapType;
			request.converter = &converter;
			request.destination = request.outputType == kOutputRaw ? &instance.raw : &output;
			kind = request.outputType == kOutputRaw ? "raw" : "bitmap";
			const ComponentResult result = callDecompressBand(manager, instance.choice.instance, request);
			if (result != kNoErr) {
				failed++;
				continue;
			}

			if (k < first)
				continue;

			if (request.outputType == kOutputRaw) {
				const uint pixelDepth = description->depth > 32 ? description->depth - 32 : description->depth;
				SourceInfo info;
				info.palette = description->palette;
				info.depth = (uint8)MIN<uint>(pixelDepth, 8);
				info.paletteSize = description->paletteSize ? description->paletteSize : (1u << info.depth);
				if (scale == 1)
					converter.convert(instance.raw.getSubArea(Common::Rect(descWidth, descHeight)), info, output, 0, descHeight);
				else
					converter.convertScaled(instance.raw.getSubArea(Common::Rect(descWidth, descHeight)), Common::Rect(descWidth, descHeight), info, output,
						Common::Rect(width, height));
			}

			const byte *outputPalette = display.isIndexed() ? converter.outputPalette() : nullptr;
			if (getenv("QUICKTIME_CODEC_DUMP")) {
				Common::Array<byte> dumped, dumpedValid;
				readDisplay(output, outputPalette, 0, dumped, dumpedValid);
				Common::DumpFile dump;
				if (dump.open(Common::Path(Common::String::format("%s/%s.r%d.s%d.port.ppm", getenv("QUICKTIME_CODEC_DUMP"), name.c_str(), release, k), '/'))) {
					dump.writeString(Common::String::format("P6\n%d %d\n255\n", width, height));
					dump.write(dumped.data(), dumped.size());
				}
			}

			CorpusPpm reference;
			const Common::String stem = Common::String::format("%s.r%d.s%d.d%d%s", name.c_str(), release, k, depth,
				scale == 1 ? "" : Common::String::format(".x%d", scale).c_str());
			const bool picture = reference.load(refs + "/" + stem + ".ppm");
			if (!picture && !hashes.contains(stem)) {
				missing++;
				continue;
			}

			// the original lays displays of more than 64 KB out in segments for some of the
			// modules: a frame is also accepted when it is the clean frame read that way
			uint differing = 0, level = 0;
			bool segmentedLayout = false;
			static const uint kLineGroups[] = {0, 1, 2, 4, 8};
			for (uint layout = 0; layout < (depth < 32 ? ARRAYSIZE(kLineGroups) : 1u); layout++) {
				Common::Array<byte> shown, shownValid;
				readDisplay(output, outputPalette, kLineGroups[layout], shown, shownValid);
				uint count = 0, worstLevel = 0;
				if (picture) {
					for (int y = 0; y < height && y < reference.h; y++) {
						for (int x = 0; x < width && x < reference.w; x++) {
							if (!shownValid[y * width + x])
								continue;

							const byte *got = &shown[(y * width + x) * 3];
							const byte *expected = &reference.rgb[(y * reference.w + x) * 3];
							const uint delta = MAX(MAX(ABS((int)got[0] - expected[0]), ABS((int)got[1] - expected[1])), ABS((int)got[2] - expected[2]));
							if (delta) {
								count++;
								worstLevel = MAX(worstLevel, delta);
							}
						}
					}
				} else {
					// without a picture the frames only tell whether they are the same
					Common::MemoryReadStream bytes(shown.data(), shown.size());
					count = Common::computeStreamMD5AsString(bytes) == hashes[stem] ? 0 : 1;
				}

				if (layout == 0 || count < differing) {
					differing = count;
					level = worstLevel;
					segmentedLayout = layout != 0;
				}
			}

			if (!picture)
				byHash++;

			if (differing == 0) {
				identical++;
				if (segmentedLayout)
					identicalSegmented++;
			} else {
				different++;
				worst = MAX(worst, level);
				if (!firstDifferent)
					firstDifferent = k;
			}
		}

		for (uint i = 0; i < instances.size(); i++) {
			if (instances[i].choice.instance)
				manager.close(instances[i].choice.instance);

			instances[i].raw.free();
		}

		output.free();
		TS_WARN(Common::String::format("%s r%d scale %d depth %d: %s output, %u identical (%u in the segment layout), %u different"
			" (first %d, worst level %u), %u failed, %u without reference, %u compared by hash", name.c_str(), release, scale, depth, kind,
			identical, identicalSegmented, different, firstDifferent, worst, failed, missing, byHash).c_str());

		const Common::String key = Common::String::format("%s|%d|%d|%d", name.c_str(), release, scale, depth);
		if (!known.contains(key))
			TSM_ASSERT_EQUALS(key.c_str(), different + failed, 0u);
	}
};
