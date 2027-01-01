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

#include "common/memstream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/datahandler.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/image_import.h"

// The images of a key sample that are files of their own, named by a data reference, and what the
// importer of a picture file says of them.

class QuickTimeModernSpriteImagesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSpriteTest::Bytes Bytes;
	typedef QuickTimeModernSpriteTest::SpriteSpec Sprite;
	typedef QuickTimeModernSpriteTest::HandlerRig Rig;

	static const uint kVersions = 3;

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[kVersions] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

	// The key sample: the atoms that the shared data holds and one sprite
	static Bytes keySampleWith(const Common::Array<Bytes> &shared, const Sprite &sprite) {
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> root;
		root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
		root.push_back(sprite.atom());
		return container(node(MKTAG('s', 'e', 'a', 'n'), 1, root));
	}

	static Common::Array<uint32> firstIsKey() {
		Common::Array<uint32> keys;
		keys.push_back(0);
		return keys;
	}

	static Bytes text(const char *value) {
		Bytes bytes;
		for (const char *c = value; *c; c++)
			bytes.push_back((byte)*c);

		bytes.push_back(0);
		return bytes;
	}

	// A grey picture of 8 by 8 pixels: a baseline frame of one block that holds nothing
	static Bytes greyJpeg() {
		Bytes stream;
		static const byte kStart[] = {0xFF, 0xD8, 0xFF, 0xDB, 0x00, 0x43, 0x00};
		for (uint i = 0; i < sizeof(kStart); i++)
			stream.push_back(kStart[i]);

		for (int i = 0; i < 64; i++)
			stream.push_back(1);

		static const byte kFrame[] = {0xFF, 0xC0, 0x00, 0x0B, 0x08, 0x00, 0x08, 0x00, 0x08, 0x01, 0x01, 0x11, 0x00};
		for (uint i = 0; i < sizeof(kFrame); i++)
			stream.push_back(kFrame[i]);

		for (byte table = 0x00; table <= 0x10; table += 0x10) {
			static const byte kTable[] = {0xFF, 0xC4, 0x00, 0x14};
			for (uint i = 0; i < sizeof(kTable); i++)
				stream.push_back(kTable[i]);

			stream.push_back(table);
			stream.push_back(1);
			for (int i = 1; i < 16; i++)
				stream.push_back(0);

			stream.push_back(0);
		}

		static const byte kScan[] = {0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x00, 0x3F, 0x00, 0x3F, 0xFF, 0xD9};
		for (uint i = 0; i < sizeof(kScan); i++)
			stream.push_back(kScan[i]);

		return stream;
	}

	// The files that a host has, by name
	class Files : public QuickTime::DataRefResolver {
	public:
		Files() : _opened(0) {}

		void add(const char *name, const Bytes &data) {
			_names.push_back(name);
			_files.push_back(data);
		}

		Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
			_opened++;
			for (uint i = 0; i < _names.size(); i++) {
				if (_names[i] == ref.path)
					return new Common::MemoryReadStream(_files[i].data(), _files[i].size());
			}

			return nullptr;
		}

		Common::Array<Common::String> _names;
		Common::Array<Bytes> _files;
		uint _opened;
	};

	// A key sample whose only image is the file that the reference names
	static Bytes keyWithFile(const char *name) {
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> parts;
		parts.push_back(leaf(MKTAG('i', 'm', 'r', 'e'), 1, text(name)));
		parts.push_back(leaf(MKTAG('i', 'm', 'r', 't'), 1, bytes32(MKTAG('u', 'r', 'l', ' '))));

		Common::Array<Bytes> images;
		images.push_back(node(MKTAG('i', 'm', 'a', 'g'), 0, parts));

		Common::Array<Bytes> shared;
		shared.push_back(node(MKTAG('i', 'm', 'c', 't'), 1, images));
		return keySampleWith(shared, Sprite(1).showing(1).at(10, 10).inLayer(0).show(true));
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_importer_describes_a_jpeg_file() {
		QuickTimeModern::ImportedImage image;
		const Bytes file = greyJpeg();
		TS_ASSERT(QuickTimeModern::importPictureFile("picture.JPG", file, QuickTime::kVersion4_12, image));
		TS_ASSERT_EQUALS(image.dataOffset, 0u);
		TS_ASSERT_EQUALS(image.dataSize, (uint32)file.size());
		TS_ASSERT_EQUALS(image.description.size(), 86u);
		// the compressor, the size, the depth of a grey picture
		TS_ASSERT_EQUALS(READ_BE_UINT32(image.description.data() + 4), MKTAG('j', 'p', 'e', 'g'));
		TS_ASSERT_EQUALS(READ_BE_UINT16(image.description.data() + 32), 8u);
		TS_ASSERT_EQUALS(READ_BE_UINT16(image.description.data() + 34), 8u);
		TS_ASSERT_EQUALS(READ_BE_UINT16(image.description.data() + 82), 40u);
		TS_ASSERT_EQUALS(READ_BE_UINT32(image.description.data() + 36), 0x480000u);
		TS_ASSERT_EQUALS(READ_BE_UINT32(image.description.data() + 44), (uint32)file.size());
	}

	void test_the_importer_takes_the_extension_and_the_contents() {
		QuickTimeModern::ImportedImage image;
		const Bytes file = greyJpeg();
		TS_ASSERT(QuickTimeModern::importPictureFile("a.jpeg", file, QuickTime::kVersion5_02, image));
		TS_ASSERT(QuickTimeModern::importPictureFile("a.jpe", file, QuickTime::kVersion5_02, image));
		TS_ASSERT(!QuickTimeModern::importPictureFile("a.png", file, QuickTime::kVersion5_02, image));
		TS_ASSERT(!QuickTimeModern::importPictureFile("a", file, QuickTime::kVersion5_02, image));

		Bytes other = file;
		other[0] = 0x89;
		TS_ASSERT(!QuickTimeModern::importPictureFile("a.jpg", other, QuickTime::kVersion5_02, image));

		// a picture that ends before its scan header is not one
		Bytes cut = file;
		cut.resize(40);
		TS_ASSERT(!QuickTimeModern::importPictureFile("a.jpg", cut, QuickTime::kVersion5_02, image));
	}

	void test_the_importer_reads_the_density_of_a_jfif_header() {
		// the header of JFIF with a density in dots per inch, before the frame
		Bytes file;
		static const byte kJfif[] = {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F', 'I', 'F', 0x00, 0x01, 0x01, 0x01, 0x00, 0x60, 0x00, 0x60, 0x00, 0x00};
		for (uint i = 0; i < sizeof(kJfif); i++)
			file.push_back(kJfif[i]);

		const Bytes grey = greyJpeg();
		for (uint i = 2; i < grey.size(); i++)
			file.push_back(grey[i]);

		QuickTimeModern::ImportedImage image;
		TS_ASSERT(QuickTimeModern::importPictureFile("a.jpg", file, QuickTime::kVersion4_12, image));
		TS_ASSERT_EQUALS(READ_BE_UINT32(image.description.data() + 36), 96u << 16);
		TS_ASSERT_EQUALS(READ_BE_UINT32(image.description.data() + 40), 96u << 16);
	}

	void test_a_sprite_shows_an_image_that_is_a_file_from_4_1_2_on() {
		for (uint i = 1; i < kVersions; i++) {
			Common::Array<Bytes> samples;
			samples.push_back(keyWithFile("picture.jpg"));

			Rig rig(version(i), samples, firstIsKey());
			Files files;
			files.add("picture.jpg", greyJpeg());
			QuickTimeModern::registerDataHandlers(rig.host._manager, rig.host._streams, &files);
			rig.task(0);

			TS_ASSERT(files._opened > 0);
			TS_ASSERT_EQUALS(rig.handler->imageCount(), 1u);
			TS_ASSERT_EQUALS(rig.pixel(12, 12), 0x808080u);
			TS_ASSERT_EQUALS(rig.pixel(5, 5), 0u);
		}
	}

	void test_a_sprite_shows_nothing_for_a_file_that_is_not_there_or_not_taken() {
		Common::Array<Bytes> samples;
		samples.push_back(keyWithFile("missing.jpg"));
		Rig missing(QuickTime::kVersion4_12, samples, firstIsKey());
		Files files;
		files.add("picture.png", greyJpeg());
		QuickTimeModern::registerDataHandlers(missing.host._manager, missing.host._streams, &files);
		missing.task(0);
		TS_ASSERT_EQUALS(missing.pixel(12, 12), 0u);

		// the name is there but no importer takes the kind of file
		Common::Array<Bytes> other;
		other.push_back(keyWithFile("picture.png"));
		Rig unsupported(QuickTime::kVersion4_12, other, firstIsKey());
		QuickTimeModern::registerDataHandlers(unsupported.host._manager, unsupported.host._streams, &files);
		unsupported.task(0);
		TS_ASSERT_EQUALS(unsupported.pixel(12, 12), 0u);
	}

	void test_3_0_does_not_read_the_reference_of_an_image() {
		Common::Array<Bytes> samples;
		samples.push_back(keyWithFile("picture.jpg"));

		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		Files files;
		files.add("picture.jpg", greyJpeg());
		QuickTimeModern::registerDataHandlers(rig.host._manager, rig.host._streams, &files);
		rig.task(0);

		TS_ASSERT_EQUALS(files._opened, 0u);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), 0u);
	}
};
