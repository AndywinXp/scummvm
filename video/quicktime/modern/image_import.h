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

#ifndef VIDEO_QUICKTIME_MODERN_IMAGE_IMPORT_H
#define VIDEO_QUICKTIME_MODERN_IMAGE_IMPORT_H

#include "common/array.h"
#include "common/str.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * What the graphics importer of a picture file gives a track that keeps the picture: the image
 * description, serialized as the description of a sample is, and the place of the picture's data in
 * the file.
 */
struct ImportedImage {
	Common::Array<byte> description;
	uint32 dataOffset;
	uint32 dataSize;

	ImportedImage() : dataOffset(0), dataSize(0) {}
};

/**
 * Find the importer of a picture file and ask it for the description of the picture.
 *
 * The importer is chosen from the extension of the name of the file, as for a file that a data
 * reference names, and it has to recognise the contents. Only the importer of JPEG files is there,
 * the others leave the picture not ready.
 *
 * @param fileName  The name of the file, without the folders.
 * @param file      The contents of the file.
 * @param version   The release.
 * @param image     Receives the description and the place of the data.
 * @return whether an importer took the file and the description was made
 */
bool importPictureFile(const Common::String &fileName, const Common::Array<byte> &file, QuickTime::Version version, ImportedImage &image);

/**
 * Read an image description that is stored as a file holds it, at the start of some bytes, into the
 * description of a sample table.
 *
 * @param data             The bytes: the size of the description, its fields and its colour table.
 * @param available        How many bytes there are.
 * @param tableInFileOrder The numbers of the colour table are as the file has them; otherwise as a machine
 *                         of the time held them.
 * @param description      Receives the fields.
 * @param size             Receives the size of the description, where the picture starts after it.
 * @return false when the bytes are not a description
 */
bool readImageDescription(const byte *data, uint32 available, bool tableInFileOrder, QuickTime::SampleDescription &description, uint32 &size);

} // End of namespace QuickTimeModern

#endif
