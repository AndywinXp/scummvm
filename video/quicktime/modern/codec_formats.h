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

#ifndef VIDEO_QUICKTIME_MODERN_CODEC_FORMATS_H
#define VIDEO_QUICKTIME_MODERN_CODEC_FORMATS_H

#include "common/array.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

/**
 * The colour table of an indexed video description as red, green and blue
 * bytes, the entry that the data names at its index.
 */
struct DescriptionPalette {
	byte rgb[256 * 3];
	uint colors;

	DescriptionPalette() : colors(0) {
		memset(rgb, 0, sizeof(rgb));
	}
};

/**
 * The bits of the data of a video description: its depth, or the depth less 32
 * for the grey depths 33, 34, 36 and 40.
 *
 * @return 1, 2, 4, 8, 16, 24 or 32; 0 for a depth that does not exist
 */
uint descriptionDataDepth(uint16 depth);

/**
 * The columns and rows past the picture that a codec decodes into when a track gives its pictures to
 * the sprites: the sprites take the whole buffer of the codec, which is made for blocks of four pixels.
 */
void codecFeedExtension(QuickTime::OSType format, QuickTime::Version version, uint16 width, uint16 height, uint16 &columns, uint16 &rows);

/**
 * Whether a description holds a grey scale (depth above 32): its colour table
 * is the grey ramp of the depth.
 */
inline bool descriptionIsGrey(uint16 depth) {
	return depth > 32;
}

/**
 * The colour table of a description with data of 2, 4 or 8 bits (GetImageDescriptionCTable):
 * the table the description carries, the default table of its depth, or the
 * grey ramp of a grey depth.
 *
 * @return false when the description names no usable table
 */
bool descriptionPalette(const QuickTime::SampleDescription &description, DescriptionPalette &palette);

/**
 * The colour table that a display which follows the movie shows: the table of
 * the movie, else the one of the first video description with indexed data.
 *
 * @return false when the movie has no table
 */
bool moviePalette(const QuickTime::MovieInfo &movie, DescriptionPalette &palette);

/**
 * The colour table of a display of 1, 2, 4 or 8 bits in the modern releases:
 * the default table of the depth, with white first and black last, which is
 * also what the codecs assume for data that names no table.
 *
 * @return false for a depth that has no table
 */
bool displayPalette(uint depth, DescriptionPalette &palette);

/**
 * The colour table that the data of an indexed picture of a pixel format
 * means (the table of a GWorld of the format): the table of the description
 * when it carries one or names one, else the default table of the format
 * itself, which for a grey description in a plain format is not the grey one.
 *
 * @param format       The pixel format of the picture: 1, 2, 4 or 8, or the grey
 *                     depth 0x21, 0x22, 0x24 or 0x28.
 * @return false when there is no table
 */
bool layerPalette(const QuickTime::SampleDescription &description, QuickTime::OSType format, DescriptionPalette &palette);

/**
 * The 5-5-5 word of a colour with every component cut to its top five bits.
 */
uint32 rgb555Truncated(byte red, byte green, byte blue);

/**
 * The 5-5-5 word of a colour with every component rounded to the nearest
 * level of five bits; the highest level is reached from 252 up.
 */
uint32 rgb555Rounded(byte red, byte green, byte blue);

/**
 * A 5-5-5 word as a 5-6-5 one: the green is widened by repeating its lowest
 * bit.
 */
uint32 rgb565From555(uint32 word);

/**
 * Whether the ICM can convert the pixels of a format to the ones of a
 * destination: the format has a depth in the release and the transfer
 * kernels read it. The packed and planar YUV formats have no converter: no
 * component of those formats exists.
 */
bool pixelFormatConvertible(QuickTime::OSType tag, QuickTime::Version version);

/**
 * Sort a list of pixel formats by the speed of the conversion to the
 * destination: the formats that can be converted keep the order of the codec,
 * the ones that cannot go behind them.
 */
void sortFormatsBySpeed(Common::Array<QuickTime::OSType> &formats, QuickTime::Version version);

/**
 * The list of formats that a codec offers, as the ICM sees it: the formats
 * the codec lists, then the depth that it wants when it names one.
 */
void collectFormats(const CodecWants &wants, Common::Array<QuickTime::OSType> &formats);

/**
 * Whether a destination format is one of a list, a grey depth (the depth plus
 * 32) standing for the depth.
 *
 * @return the index in the list, -1 when it is not there
 */
int findFormat(const Common::Array<QuickTime::OSType> &formats, QuickTime::OSType destination);

} // End of namespace QuickTimeModern

#endif
