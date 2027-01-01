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

#ifndef TEST_VIDEO_QUICKTIME_VR_GLUE_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_VR_GLUE_SUPPORT_H

// What the tests of the QuickTime VR glue share: a system object that has a screen format, a clock
// that the test turns, and a runtime of a release with the movies that it opened from files or from
// bytes.

#include "backends/fs/posix/posix-fs-factory.h"
#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "backends/mutex/null/null-mutex.h"
#include "common/array.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/system.h"

#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/vr_data_support.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/runtime.h"
#include "video/quicktime/vr/player.h"

namespace QuickTimeVrGlueTest {

/**
 * A system that has a screen format, which Cinepak asks for when its decoder is
 * made, and the files of the host.
 */
class GlueSystem : public ModularMixerBackend, public ModularGraphicsBackend {
public:
	GlueSystem() {
		NullGraphicsManager *graphics = new NullGraphicsManager();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		graphics->initSize(16, 16, &format);
		_graphicsManager = graphics;
		_fsFactory = new POSIXFilesystemFactory();
	}

	uint32 getMillis(bool skipRecord = false) override { return 0; }
	void delayMillis(uint msecs) override {}
	void getTimeAndDate(TimeDate &td, bool skipRecord = false) const override { td = TimeDate(); }
	Common::MutexInternal *createMutex() override { return new NullMutexInternal(); }
	void quit() override {}
	void logMessage(LogMessageType::Type type, const char *message) override {}
};

/** The system for the length of a test. */
class GlueWorld {
public:
	GlueWorld() { g_system = new GlueSystem(); }
	~GlueWorld() {
		g_system->destroy();
		g_system = nullptr;
	}
};

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(1000) {}
	uint32 millis() override { return _now; }
	void advance(uint32 ms) { _now += ms; }

private:
	uint32 _now;
};

inline const QuickTime::Version *modernReleases() {
	static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
	return releases;
}

inline const QuickTime::Version *legacyReleases() {
	static const QuickTime::Version releases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
	return releases;
}

/**
 * A runtime of a release at a depth with a clock that the test turns, and the
 * movies that it opened.
 */
class Rig {
public:
	/**
	 * @param version    The release.
	 * @param depth      The depth of the display.
	 * @param resources  The resource pack that the controller draws its bar and
	 *                   the cursors from; 0 for none.
	 */
	Rig(QuickTime::Version version, uint depth = 32, QuickTime::ResourcePack *resources = nullptr) : _runtime(nullptr) {
		_options.timeSource = &clock;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_options.resources = resources;
		_runtime = QuickTime::Runtime::create(version, _options);
	}

	~Rig() { delete _runtime; }

	QuickTime::Runtime *runtime() { return _runtime; }

	/** Open a movie from bytes; 0 when the runtime refuses it. */
	QuickTime::Movie *open(const Common::Array<byte> &bytes) {
		_files.push_back(Common::SharedPtr<Common::Array<byte> >(new Common::Array<byte>(bytes)));
		Common::SeekableReadStream *stream = new Common::MemoryReadStream(_files.back()->data(), _files.back()->size());
		return _runtime ? _runtime->openMovie(stream, DisposeAfterUse::YES) : nullptr;
	}

	/**
	 * Open a movie of a file of the corpus: the folder is the one that an
	 * environment variable names.
	 */
	QuickTime::Movie *openFile(const char *folderVariable, const Common::String &name) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue(folderVariable);
		Common::Array<byte> bytes;

		if (folder.empty() || !QuickTimeAtomsFiles::readWholeFile(folder + "/" + name, bytes))
			return nullptr;

		return open(bytes);
	}

	ManualClock clock;

private:
	QuickTime::Options _options;
	QuickTime::Runtime *_runtime;
	Common::Array<Common::SharedPtr<Common::Array<byte> > > _files;
};

/** What a movie made by syntheticObject() holds besides its frames. */
enum ObjectKind {
	kObjectPlain,       // Nothing: an ordinary movie of frames.
	kObjectNamed,       // The name of the controller of the objects of the first format and the record of an object.
	kObjectNavigation   // The record of the navigation controller alone.
};

/** The size of the frames of syntheticObject(), in pixels. */
const int kObjectFrameWidth = 16;
const int kObjectFrameHeight = 12;

/**
 * How long a frame of syntheticObject() lasts, in the 600 units of a second
 * that the movie counts.
 */
const int kObjectFrameDuration = 40;

inline void cellColor(uint row, uint column, byte &red, byte &green, byte &blue) {
	red = (byte)(20 + 30 * row);
	green = (byte)(30 + 25 * column);
	blue = (byte)(200 - 10 * (row + column));
}

/**
 * A movie of the first file format whose frames are one colour each: a video
 * track of raw 24-bit pictures, a frame for every cell of a grid of rows and
 * columns, the first row first, and the user data that makes it an object
 * (kObjectNamed), a movie for the navigation controller (kObjectNavigation), or
 * nothing (kObjectPlain).
 *
 * The object turns through 360 degrees in its columns and from -45 to 45
 * degrees in its rows.
 */
inline Common::Array<byte> syntheticObject(ObjectKind kind, uint columns = 8, uint rows = 3) {
	using namespace QuickTimeTestAtoms;

	const uint32 count = columns * rows;
	const uint32 size = kObjectFrameWidth * kObjectFrameHeight * 3;
	Writer pictures;

	for (uint row = 0; row < rows; row++) {
		for (uint column = 0; column < columns; column++) {
			byte red, green, blue;
			cellColor(row, column, red, green, blue);

			for (int pixel = 0; pixel < kObjectFrameWidth * kObjectFrameHeight; pixel++)
				pictures.u8(red).u8(green).u8(blue);
		}
	}

	TrackSpec track;
	track.id = 1;
	track.flags = 15;
	track.duration = count * kObjectFrameDuration;
	track.width = kObjectFrameWidth;
	track.height = kObjectFrameHeight;
	track.mediaDuration = count * kObjectFrameDuration;
	track.descriptions.push_back(videoDescription("raw ", kObjectFrameWidth, kObjectFrameHeight, 24));
	track.times.push_back(RunSpec(count, kObjectFrameDuration));
	track.chunks.push_back(ChunkSpec(1, 1, 1));

	// The pictures follow the header of the data atom
	for (uint32 i = 0; i < count; i++) {
		track.sizes.push_back(size);
		track.offsets.push_back(8 + i * size);
	}

	Bytes body = join(mvhd(600, count * kObjectFrameDuration), trak(track));

	if (kind == kObjectNamed) {
		// The version of the record, the grid, the number of frames of a view and how long a frame
		// lasts, how the mouse turns the object, then the angles as 16.16 numbers of degrees: the
		// turn across the picture, the pan range, the tilt range and the first view
		Writer record;
		record.u16(1).u16(columns).u16(rows).u16(1).u16(1).u16(kObjectFrameDuration).u16(1).u16(0);
		record.u32(180u << 16).u32(0).u32(360u << 16).u32(0u - (45u << 16)).u32(45u << 16).u32(0).u32(0).zeros(4);

		body = join(body, atom("udta", join(atom("ctyp", Writer().tag("stna").data()), atom("NAVG", record.data()))));
	} else if (kind == kObjectNavigation) {
		// The navigation controller reads the columns, the rows, whether the rows run back and
		// forth, and how long a view lasts; the player of the objects of the modern releases reads
		// the version first, and the angles of the whole turn
		Writer record;
		record.u16(1).u16(columns).u16(rows).u16(0).u16(1).u16(kObjectFrameDuration).u16(1).u16(0);
		record.u32(180u << 16).u32(0).u32(360u << 16).u32(0u - (45u << 16)).u32(45u << 16).u32(0).u32(0).zeros(4);

		body = join(body, atom("udta", atom("NAVG", record.data())));
	}

	return join(atom("mdat", pictures.data()), atom("moov", body));
}

/**
 * The resource pack of the library that the environment names
 * (QUICKTIME_RESOURCE_PACK), or dists/engine-data/quicktime.dat when the tests
 * run from the folder of the sources.
 *
 * @return the pack, 0 when there is none; it is kept for the rest of the run
 */
inline QuickTime::ResourcePack *resourcePack() {
	static Common::SharedPtr<QuickTime::ResourcePack> pack;
	static bool tried = false;

	if (!tried) {
		tried = true;
		const Common::String name = QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK");
		Common::FSNode node((Common::Path(name.empty() ? Common::String("dists/engine-data/quicktime.dat") : name)));
		Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());

		if (stream)
			pack.reset(QuickTime::ResourcePack::open(*stream));
	}

	return pack.get();
}

/**
 * The size of the view of syntheticCube(), and of each of its faces, in pixels.
 */
const int kCubeViewSize = 64;
const int kCubeFaceSize = 16;

/**
 * The colour of the face of syntheticCube() that is at the front (pan 0), on
 * the right (90), behind (180), on the left (270), above and below.
 */
inline void cubeFaceColor(int face, byte &red, byte &green, byte &blue) {
	static const byte kColors[6][3] = {{220, 40, 40}, {40, 180, 60}, {40, 80, 230}, {240, 220, 30}, {220, 40, 220}, {30, 210, 220}};
	red = kColors[face][0];
	green = kColors[face][1];
	blue = kColors[face][2];
}

/**
 * A movie of the second file format with a cubic panorama: a world and a node
 * of one panorama, whose six faces are each one colour. The faces are in the
 * order of the samples of a track of raw 24-bit pictures that is not enabled,
 * as the tiles of a panorama are; the faces of the sides are in the order
 * front, left, behind, right, then above and below, so that cubeFaceColor()
 * gives the colour of the face that is looked at.
 *
 * @param withSound  Add a track of silent sound, so that the movie has sound.
 * @param viewSize   The width and the height of the view.
 */
inline Common::Array<byte> syntheticCube(bool withSound = false, int viewSize = kCubeViewSize) {
	using namespace QuickTimeTestAtoms;
	namespace Data = QuickTimeVrDataTest;

	// The atom containers: the world, the node and the panorama with the angles and the orientation
	// of its faces
	Data::Atom node = Data::root();
	node.add(Data::stringAtom(1, "Cube Faces")).add(Data::nodeHeaderAtom("pano", 1, 1));

	Data::Atom nodes("vrnp", 1);
	nodes.add(Data::nodeAtom(1, "pano"));
	Data::Atom world = Data::root();
	world.add(Data::stringAtom(1, "Cube Scene")).add(Data::worldHeaderAtom(1)).add(nodes);

	Data::PanoramaSpec spec;
	spec.imageWidth = spec.imageHeight = kCubeFaceSize;
	spec.framesAcross = spec.framesDown = 1;
	spec.type = Data::fourCC("cube");

	Data::Writer view;
	view.f32(0.0f).f32(360.0f).f32(-90.0f).f32(90.0f).f32(5.0f).f32(120.0f).f32(0.0f).f32(0.0f).f32(90.0f);

	// The faces turn by these quaternions (w, x, y, z) from the front; the next numbers are the
	// centre, the aspect and the skew
	const float h = 0.70710678f;
	static const float kFaces[6][4] = {{1, 0, 0, 0}, {h, 0, -h, 0}, {0, 0, 1, 0}, {h, 0, h, 0}, {h, h, 0, 0}, {h, -h, 0, 0}};
	Data::Writer faces;
	for (int i = 0; i < 6; i++)
		faces.f32(kFaces[i][0]).f32(kFaces[i][1]).f32(kFaces[i][2]).f32(kFaces[i][3]).f32(0.0f).f32(0.0f).f32(1.0f).f32(0.0f);

	Data::Atom sample = Data::root();
	sample.add(spec.atom()).add(Data::Atom("cuvw", 1, view.data())).add(Data::Atom("cufa", 1, faces.data()));

	// The samples are laid out in the data atom one after the other
	Writer data;
	Common::Array<uint32> sampleOffsets;
	Common::Array<uint32> sampleSizes;
	const Bytes worldImage = Data::containerImage(world);
	const Bytes nodeImage = Data::containerImage(node);
	const Bytes sampleImage = Data::containerImage(sample);
	const Bytes *firsts[2] = {&nodeImage, &sampleImage};

	for (int i = 0; i < 2; i++) {
		sampleOffsets.push_back(8 + data.size());
		sampleSizes.push_back(firsts[i]->size());
		data.bytes(*firsts[i]);
	}

	const uint32 duration = 6 * 100;
	Writer description;
	description.u32(16 + worldImage.size()).tag("qtvr").zeros(6).u16(1).bytes(worldImage);

	TrackSpec world1;
	world1.id = 1;
	world1.flags = 15;
	world1.duration = duration;
	world1.width = world1.height = viewSize;
	world1.mediaType = "qtvr";
	world1.mediaDuration = duration;
	world1.descriptions.push_back(description.data());
	world1.times.push_back(RunSpec(1, duration));
	world1.chunks.push_back(ChunkSpec(1, 1, 1));
	world1.sizes.push_back(sampleSizes[0]);
	world1.offsets.push_back(sampleOffsets[0]);

	TrackSpec pano = world1;
	pano.id = 2;
	pano.mediaType = "pano";
	pano.descriptions.clear();
	pano.descriptions.push_back(Writer().u32(16).u32(0).zeros(6).u16(1).data());
	pano.sizes[0] = sampleSizes[1];
	pano.offsets[0] = sampleOffsets[1];

	TrackSpec image;
	image.id = 3;
	image.flags = 14;
	image.duration = duration;
	image.width = image.height = kCubeFaceSize;
	image.mediaDuration = duration;
	image.descriptions.push_back(videoDescription("raw ", kCubeFaceSize, kCubeFaceSize, 24));
	image.times.push_back(RunSpec(6, 100));
	image.chunks.push_back(ChunkSpec(1, 1, 1));

	for (int face = 0; face < 6; face++) {
		byte red, green, blue;
		cubeFaceColor(face, red, green, blue);
		image.sizes.push_back(kCubeFaceSize * kCubeFaceSize * 3);
		image.offsets.push_back(8 + data.size());

		for (int pixel = 0; pixel < kCubeFaceSize * kCubeFaceSize; pixel++)
			data.u8(red).u8(green).u8(blue);
	}

	// A tenth of a second of silence: 8-bit samples, 8000 in every second
	TrackSpec sound = soundTrack(800, 800, 8000, 1);
	sound.id = 4;
	sound.duration = 60;
	sound.offsets.clear();
	sound.offsets.push_back(8 + data.size());

	if (withSound) {
		for (int i = 0; i < 800; i++)
			data.u8(0);
	}

	// The tracks that refer to others say so in an atom after their header
	Bytes tracks;
	const TrackSpec *specs[4] = {&world1, &pano, &image, &sound};
	const char *types[4] = {"pano", "imgt", nullptr, nullptr};
	const uint32 targets[4] = {pano.id, image.id, 0, 0};
	for (int i = 0; i < (withSound ? 4 : 3); i++) {
		Bytes track = trak(*specs[i]);

		if (types[i]) {
			const uint32 headerSize = READ_BE_UINT32(&track[8]);
			const Bytes reference = atom("tref", atom(types[i], Writer().u32(targets[i]).data()));
			Writer rebuilt;
			rebuilt.bytes(Bytes(&track[8], headerSize)).bytes(reference).bytes(Bytes(&track[8 + headerSize], track.size() - 8 - headerSize));
			track = atom("trak", rebuilt.data());
		}

		tracks = join(tracks, track);
	}

	const Bytes body = join(mvhd(600, duration), tracks, atom("udta", atom("ctyp", Writer().tag("qtvr").data())));
	return join(atom("mdat", data.data()), atom("moov", body));
}

/**
 * The red, green and blue of a pixel of a picture, whatever its format; the
 * palette is the one of a picture of indices.
 */
inline void colorOf(const Graphics::Surface &picture, const byte *palette, int x, int y, byte &red, byte &green, byte &blue) {
	if (picture.format.bytesPerPixel == 1) {
		const byte index = *(const byte *)picture.getBasePtr(x, y);
		red = palette ? palette[index * 3] : index;
		green = palette ? palette[index * 3 + 1] : index;
		blue = palette ? palette[index * 3 + 2] : index;
		return;
	}

	picture.format.colorToRGB(picture.getPixel(x, y), red, green, blue);
}

inline Common::Event mouseEvent(Common::EventType type, int x, int y) {
	Common::Event event;
	event.type = type;
	event.mouse = Common::Point(x, y);
	return event;
}

inline Common::Event keyEvent(Common::EventType type, Common::KeyCode keycode, int flags = 0) {
	Common::Event event;
	event.type = type;
	event.kbd.keycode = keycode;
	event.kbd.flags = flags;
	return event;
}

/**
 * Let the host's loop of a movie run for some passes: the clock moves a little,
 * the runtime does its task and the picture of the movie is taken.
 *
 * @return the picture of the movie
 */
inline const Graphics::Surface *show(Rig &rig, QuickTime::Movie *movie, uint passes = 2) {
	movie->setActive(true);

	for (uint i = 0; i < passes; i++) {
		rig.clock.advance(20);
		rig.runtime()->task();
	}

	return movie->render();
}

/**
 * Whether two pictures have the same size and the same colours at every pixel.
 */
inline bool samePicture(const Graphics::Surface &first, const Graphics::Surface &second, const byte *firstPalette = nullptr,
		const byte *secondPalette = nullptr) {
	if (first.w != second.w || first.h != second.h)
		return false;

	for (int y = 0; y < first.h; y++) {
		for (int x = 0; x < first.w; x++) {
			byte a[3], b[3];
			colorOf(first, firstPalette, x, y, a[0], a[1], a[2]);
			colorOf(second, secondPalette, x, y, b[0], b[1], b[2]);

			if (a[0] != b[0] || a[1] != b[1] || a[2] != b[2])
				return false;
		}
	}

	return true;
}

/**
 * How many of the pixels on a grid of every third are not the colour of the
 * first one: a picture of one colour has none.
 */
inline uint distinctPixels(const Graphics::Surface &picture) {
	uint count = 0;

	for (int y = 0; y < picture.h; y += 3) {
		for (int x = 0; x < picture.w; x += 3) {
			if (picture.getPixel(x, y) != picture.getPixel(0, 0))
				count++;
		}
	}

	return count;
}

/**
 * The md5 of the red, green and blue bytes of some rows of a picture, whatever
 * its format.
 *
 * @param firstRow  The first row.
 * @param endRow    The row after the last.
 * @return the digits of the md5, in lower case
 */
inline Common::String rowsDigest(const Graphics::Surface &picture, const byte *palette, int firstRow, int endRow) {
	Common::Array<byte> bytes;

	for (int y = firstRow; y < endRow; y++) {
		for (int x = 0; x < picture.w; x++) {
			byte rgb[3];
			colorOf(picture, palette, x, y, rgb[0], rgb[1], rgb[2]);
			bytes.push_back(rgb[0]);
			bytes.push_back(rgb[1]);
			bytes.push_back(rgb[2]);
		}
	}

	if (bytes.empty())
		return Common::String();

	Common::MemoryReadStream stream(&bytes[0], bytes.size());
	return Common::computeStreamMD5AsString(stream);
}

/**
 * Write the picture as a PPM, for the look of a failing case; the folder is the
 * one that QUICKTIME_VR_GLUE_DUMP names.
 */
inline void dumpPicture(const char *name, const Graphics::Surface &picture, const byte *palette = nullptr) {
	const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_GLUE_DUMP");
	if (folder.empty())
		return;

	Common::DumpFile file;
	if (!file.open(Common::Path(folder + "/" + name + ".ppm")))
		return;

	const Common::String header = Common::String::format("P6\n%d %d\n255\n", picture.w, picture.h);
	file.write(header.c_str(), header.size());

	for (int y = 0; y < picture.h; y++) {
		for (int x = 0; x < picture.w; x++) {
			byte rgb[3];
			colorOf(picture, palette, x, y, rgb[0], rgb[1], rgb[2]);
			file.write(rgb, 3);
		}
	}
}

} // End of namespace QuickTimeVrGlueTest

#endif
