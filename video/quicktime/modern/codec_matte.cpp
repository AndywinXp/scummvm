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

#include "common/endian.h"
#include "common/ptr.h"

#include "video/quicktime/display.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The size of an image description without its colour table, and where its fields are.
const uint32 kDescriptionFixedSize = 86;

// Read the image description at the start of the data: the codec, the size of the picture, its
// depth and the table of its colours.
bool readDescription(const byte *data, uint32 available, SampleDescription &description, uint32 &size) {
	if (available < kDescriptionFixedSize)
		return false;

	size = READ_BE_UINT32(data);
	if (size < kDescriptionFixedSize || size > available)
		return false;

	description.kind = kMediaVideo;
	description.format = READ_BE_UINT32(data + 4);
	description.dataRefIndex = READ_BE_UINT16(data + 14);
	description.video.version = READ_BE_UINT16(data + 16);
	description.video.revision = READ_BE_UINT16(data + 18);
	description.video.vendor = READ_BE_UINT32(data + 20);
	description.video.temporalQuality = READ_BE_UINT32(data + 24);
	description.video.spatialQuality = READ_BE_UINT32(data + 28);
	description.video.width = READ_BE_UINT16(data + 32);
	description.video.height = READ_BE_UINT16(data + 34);
	description.video.hRes = (Fixed)READ_BE_UINT32(data + 36);
	description.video.vRes = (Fixed)READ_BE_UINT32(data + 40);
	description.video.dataSize = READ_BE_UINT32(data + 44);
	description.video.frameCount = READ_BE_UINT16(data + 48);
	description.video.depth = READ_BE_UINT16(data + 82);
	description.video.clutId = (int16)READ_BE_UINT16(data + 84);

	// a table of its own follows the fixed part: the seed, the flags, the number of entries less
	// one and the entries
	if (description.video.clutId == 0 && size >= kDescriptionFixedSize + 8) {
		const byte *table = data + kDescriptionFixedSize;
		ColorTable &colors = description.video.colorTable;
		colors.seed = READ_BE_UINT32(table);
		colors.flags = READ_BE_UINT16(table + 4);
		const uint32 count = (uint32)READ_BE_UINT16(table + 6) + 1;
		if (kDescriptionFixedSize + 8 + count * 8 > size)
			return false;

		for (uint32 i = 0; i < count; i++) {
			ColorTableEntry entry;
			entry.value = READ_BE_UINT16(table + 8 + i * 8);
			entry.red = READ_BE_UINT16(table + 8 + i * 8 + 2);
			entry.green = READ_BE_UINT16(table + 8 + i * 8 + 4);
			entry.blue = READ_BE_UINT16(table + 8 + i * 8 + 6);
			colors.entries.push_back(entry);
		}

		description.video.hasColorTable = true;
	}

	return true;
}

} // End of anonymous namespace

ComponentResult ImageCodecManager::decodeMatte(const Common::Array<byte> &atom, Matte &matte) {
	const byte *data = atom.data();
	uint32 available = atom.size();

	// the atom of a matte holds a 'kmat' atom, which holds a version and flags word, the image
	// description and the compressed picture
	if (available >= 12 && READ_BE_UINT32(data + 4) == MKTAG('k', 'm', 'a', 't')) {
		data += 12;
		available -= 12;
	}

	SampleDescription description;
	uint32 descriptionSize = 0;
	if (!readDescription(data, available, description, descriptionSize))
		return kBadImageDescription;

	const uint width = description.video.width;
	const uint height = description.video.height;
	if (width == 0 || height == 0)
		return kBadImageDescription;

	const byte *picture = data + descriptionSize;
	uint32 pictureSize = available - descriptionSize;
	if (description.video.dataSize != 0 && description.video.dataSize < pictureSize)
		pictureSize = description.video.dataSize;

	// the picture is decoded into a full colour surface of a compositor of its own, and its light
	// is the alpha
	const DisplayModel display = DisplayModel::truecolor32();
	Compositor scratch(display, _version);
	scratch.setBox(Common::Rect(width, height));

	IcmDestination destination;
	destination.surface = scratch.surface().surfacePtr();
	destination.rect = Common::Rect(width, height);

	ComponentResult error = kNoErr;
	Common::ScopedPtr<DecompressionSequence> sequence(beginSequence(description, destination, scratch, error));
	if (!sequence)
		return error;

	FrameOutcome outcome;
	error = sequence->decompressFrame(picture, pictureSize, 0, outcome);
	if (error != kNoErr)
		return error;

	matte.bounds = Common::Rect(width, height);
	matte.alpha.resize(width * height);
	const Graphics::Surface &image = *scratch.surface().surfacePtr();
	bool colored = false;
	for (uint y = 0; y < height; y++) {
		for (uint x = 0; x < width; x++) {
			byte red, green, blue;
			image.format.colorToRGB(image.getPixel(x, y), red, green, blue);
			matte.alpha[y * width + x] = (byte)((red * 77 + green * 150 + blue * 29) >> 8);
			if (red != green || green != blue)
				colored = true;
		}
	}

	// A picture with colours is dithered from its colours, not from the light of them
	if (colored) {
		matte.colors.resize(width * height * 3);
		for (uint y = 0; y < height; y++) {
			for (uint x = 0; x < width; x++) {
				const uint at = (y * width + x) * 3;

				image.format.colorToRGB(image.getPixel(x, y), matte.colors[at], matte.colors[at + 1], matte.colors[at + 2]);
			}
		}
	}

	return kNoErr;
}

} // End of namespace QuickTimeModern
