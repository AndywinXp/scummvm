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
#include "common/stream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_support.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/modern/sound_convert.h"
#include "video/quicktime/modern/sound_qdmc.h"


// QDMC, the first QDesign Music. The packets are of streams that were made with the encoder of the
// format and then decoded by the original; the numbers that follow them are the checksum (FNV-1a
// over the bytes of the samples, low byte first) of everything that it made of them.

namespace {

const byte kQdmcMono22Packets[1110] = {
	221, 75, 183, 86, 164, 43, 154, 5, 5, 84, 2, 181, 44, 160, 73, 85, 205, 196, 203, 2, 154, 46, 168, 153,
	197, 101, 117, 33, 200, 66, 73, 213, 172, 4, 43, 101, 121, 89, 46, 245, 146, 224, 156, 168, 89, 107, 126, 181,
	203, 130, 39, 48, 186, 29, 6, 27, 109, 192, 239, 11, 219, 152, 85, 44, 74, 17, 98, 70, 23, 224, 103, 140,
	144, 81, 231, 79, 93, 132, 4, 151, 17, 116, 133, 101, 198, 200, 26, 245, 122, 155, 16, 210, 54, 35, 199, 132,
	188, 81, 47, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 106, 116, 132, 13, 42, 25, 181, 128, 8, 63, 117, 127, 213,
	5, 151, 242, 123, 248, 181, 184, 160, 32, 145, 212, 140, 184, 110, 36, 240, 66, 106, 94, 72, 177, 101, 33, 52,
	93, 51, 154, 211, 8, 150, 63, 139, 209, 193, 17, 142, 209, 6, 160, 125, 132, 101, 244, 91, 160, 20, 35, 180,
	220, 27, 217, 229, 71, 200, 25, 149, 255, 223, 51, 212, 168, 195, 220, 193, 112, 16, 2, 100, 163, 48, 234, 228,
	1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 165, 241, 200, 30,
	160, 41, 226, 137, 171, 142, 228, 46, 84, 56, 105, 158, 175, 152, 53, 215, 5, 4, 94, 40, 136, 130, 133, 84,
	130, 19, 44, 79, 212, 208, 80, 79, 147, 38, 121, 81, 11, 25, 181, 16, 73, 236, 39, 147, 167, 177, 26, 197,
	212, 136, 10, 100, 136, 209, 24, 152, 48, 218, 0, 227, 64, 35, 96, 96, 141, 169, 145, 38, 113, 140, 38, 96,
	145, 19, 82, 70, 93, 26, 237, 132, 253, 199, 118, 70, 189, 30, 2, 99, 76, 105, 46, 163, 94, 22, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0,
};

const byte kQdmcStereo11Packets[834] = {
	159, 233, 110, 39, 108, 65, 130, 5, 51, 74, 92, 72, 153, 117, 234, 131, 203, 8, 222, 163, 4, 11, 42, 2,
	81, 193, 9, 150, 196, 220, 133, 208, 164, 233, 130, 154, 240, 43, 205, 75, 82, 188, 206, 75, 102, 73, 124, 2,
	74, 124, 25, 113, 133, 92, 192, 52, 4, 4, 170, 70, 144, 34, 174, 37, 205, 11, 48, 166, 201, 218, 55, 167,
	17, 16, 44, 32, 182, 176, 172, 82, 153, 64, 243, 213, 51, 53, 162, 92, 8, 101, 162, 96, 73, 32, 135, 187,
	44, 94, 176, 204, 35, 84, 70, 54, 52, 231, 82, 148, 214, 126, 21, 237, 22, 223, 138, 145, 1, 52, 173, 194,
	247, 75, 97, 55, 72, 160, 15, 64, 53, 138, 237, 53, 250, 126, 163, 236, 211, 79, 161, 247, 138, 64, 123, 92,
	101, 20, 51, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 39, 247, 171, 164, 206, 60, 226, 130, 154, 49,
	11, 222, 240, 2, 242, 226, 159, 167, 65, 26, 210, 228, 203, 103, 44, 23, 56, 49, 213, 243, 114, 201, 44, 196,
	169, 126, 205, 136, 223, 130, 133, 48, 19, 100, 1, 241, 4, 154, 159, 3, 163, 161, 94, 80, 146, 241, 101, 213,
	66, 67, 10, 214, 130, 4, 20, 53, 2, 65, 226, 74, 38, 222, 226, 43, 79, 158, 9, 72, 176, 54, 205, 64,
	160, 22, 194, 164, 213, 130, 34, 141, 80, 159, 92, 19, 100, 22, 60, 69, 45, 187, 139, 75, 26, 45, 232, 178,
	177, 168, 5, 250, 148, 127, 210, 227, 11, 195, 164, 75, 254, 214, 70, 15, 70, 254, 49, 12, 54, 26, 13, 163,
	232, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 212, 24, 230, 75, 12, 55, 94, 200, 200, 101, 249, 36, 163, 89, 210, 104, 226, 107, 13, 205,
	11, 177, 43, 193, 23, 41, 162, 23, 66, 12, 181, 80, 162, 95, 200, 229, 58, 167, 104, 76, 201, 149, 32, 77,
	226, 8, 172, 89, 250, 68, 33, 189, 128, 224, 172, 89, 134, 76, 211, 47, 168, 113, 154, 23, 194, 89, 179, 246,
	83, 226, 23, 178, 121, 89, 9, 166, 226, 66, 76, 192, 172, 68, 130, 76, 144, 38, 107, 22, 162, 20, 139, 35,
	192, 114, 96, 180, 156, 20, 151, 17, 167, 44, 196, 50, 218, 18, 42, 175, 215, 111, 163, 84, 80, 104, 70, 212,
	40, 117, 70, 33, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

const byte kQdmcStereo44Packets[1668] = {
	182, 99, 183, 239, 104, 72, 44, 160, 73, 192, 42, 215, 153, 150, 52, 242, 196, 223, 83, 162, 214, 46, 79, 122,
	165, 78, 81, 163, 88, 40, 145, 38, 159, 47, 25, 118, 175, 228, 23, 136, 35, 46, 153, 70, 32, 248, 154, 117,
	252, 66, 86, 179, 222, 35, 11, 141, 102, 65, 25, 44, 243, 120, 221, 162, 89, 8, 41, 134, 90, 40, 129, 184,
	128, 128, 228, 170, 89, 214, 140, 52, 41, 23, 82, 169, 5, 72, 163, 242, 207, 167, 210, 104, 238, 181, 102, 164,
	81, 155, 120, 133, 180, 189, 36, 35, 36, 140, 126, 0, 163, 42, 140, 145, 67, 199, 195, 96, 163, 246, 11, 70,
	185, 72, 8, 80, 170, 162, 185, 17, 18, 132, 222, 168, 241, 255, 91, 8, 89, 84, 131, 144, 147, 19, 66, 70,
	173, 208, 255, 196, 24, 25, 181, 90, 118, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 71, 246, 65, 56, 75, 61, 33, 46, 11, 184, 197, 11, 104, 36, 91, 45, 160, 185, 229, 130,
	112, 21, 175, 171, 19, 19, 187, 144, 102, 33, 26, 125, 154, 199, 77, 32, 248, 226, 227, 156, 225, 139, 20, 169,
	20, 81, 94, 137, 79, 78, 5, 79, 205, 79, 172, 106, 33, 53, 208, 196, 130, 162, 215, 242, 153, 212, 23, 66,
	164, 8, 196, 52, 196, 39, 87, 234, 133, 8, 13, 245, 66, 34, 23, 20, 128, 105, 94, 242, 19, 208, 8, 22,
	140, 105, 136, 70, 45, 179, 49, 58, 1, 10, 149, 194, 168, 29, 128, 81, 92, 16, 218, 175, 42, 20, 20, 92,
	33, 229, 107, 163, 118, 255, 75, 167, 198, 216, 107, 163, 86, 154, 53, 224, 26, 181, 130, 97, 212, 70, 173, 148,
	11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 120, 92, 128, 108, 93, 66, 226, 90, 208, 114, 138, 247, 242, 154, 101, 69,
	48, 2, 119, 33, 52, 241, 66, 162, 190, 230, 52, 55, 57, 113, 221, 17, 11, 81, 46, 200, 72, 81, 190, 252,
	17, 202, 231, 123, 165, 233, 66, 174, 89, 242, 8, 156, 128, 133, 92, 176, 146, 79, 142, 124, 165, 57, 133, 164,
	202, 133, 152, 89, 243, 254, 84, 26, 22, 172, 178, 150, 89, 169, 149, 20, 65, 126, 154, 117, 212, 173, 235, 133,
	70, 240, 186, 18, 157, 52, 186, 5, 137, 105, 212, 106, 89, 1, 24, 245, 222, 24, 1, 163, 118, 0, 232, 83,
	49, 58, 163, 118, 255, 75, 215, 66, 173, 52, 106, 5, 111, 3, 132, 205, 51, 163, 199, 54, 35, 254, 34, 115,
	70, 173, 152, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

// The extension of the sound description of a mono movie at 11127 Hz: the format, the numbers of
// the stream and the end of the atoms.
const byte kQdmcExtension[64] = {
	0, 0, 0, 12, 'f', 'r', 'm', 'a', 'Q', 'D', 'M', 'C',
	0, 0, 0, 36, 'Q', 'D', 'C', 'A', 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0x2b, 0x77, 0, 0, 0x1f, 0x40, 0, 0, 8, 0, 0, 0, 0, 64, 0, 0, 0, 184,
	0, 0, 0, 8, 0, 0, 0, 0,
	0, 0, 0, 0, 2, 0x32, 8, 0x90
};

}

class QuickTimeModernSoundQdmcTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::QdmcDecoder QdmcDecoder;
	typedef QuickTimeModern::QdmcParameters QdmcParameters;

	static uint32 hashOf(const Common::Array<int16> &samples) {
		uint32 hash = 0x811c9dc5u;
		for (uint i = 0; i < samples.size(); i++) {
			hash = (hash ^ ((uint16)samples[i] & 0xff)) * 0x01000193u;
			hash = (hash ^ ((uint16)samples[i] >> 8)) * 0x01000193u;
		}

		return hash;
	}

	static QdmcParameters parameters(int channels, int rate, int bitRate) {
		QdmcParameters p;
		p.channels = channels;
		p.sampleRate = rate;
		p.bitRate = bitRate;
		return p;
	}

	static Common::Array<int16> decode(const QdmcParameters &p, const byte *data, uint packets) {
		QdmcDecoder decoder;
		Common::Array<int16> out;
		if (!decoder.configure(p)) {
			TS_FAIL("the numbers of the stream are refused");
			return out;
		}

		const uint perPacket = decoder.framesPerPacket() * p.channels;
		out.resize(perPacket * packets);
		for (uint i = 0; i < packets; i++)
			decoder.decodePacket(data + i * decoder.packetBytes(), decoder.packetBytes(), out.data() + i * perPacket);

		return out;
	}

	static QuickTime::SampleDescription description(int channels, int rate, int packetFrames, int packetBytes, const byte *extension, uint extensionSize) {
		QuickTime::SampleDescription d;
		d.kind = QuickTime::kMediaSound;
		d.format = MKTAG('Q', 'D', 'M', 'C');
		d.sound.version = 1;
		d.sound.channels = (uint16)channels;
		d.sound.sampleSize = 16;
		d.sound.sampleRate = (uint32)rate << 16;
		d.sound.samplesPerPacket = packetFrames;
		d.sound.bytesPerPacket = packetBytes / channels;
		d.sound.bytesPerFrame = packetBytes;
		d.sound.bytesPerSample = 2;
		QuickTime::DescExtension wave;
		wave.type = MKTAG('w', 'a', 'v', 'e');
		wave.data.resize(extensionSize);
		memcpy(wave.data.data(), extension, extensionSize);
		d.extensions.push_back(wave);
		return d;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_three_packets_of_a_mono_stream_at_22050_Hz_decode_to_the_samples_of_the_original() {
		const Common::Array<int16> out = decode(parameters(1, 22050, 16000), kQdmcMono22Packets, 3);
		TS_ASSERT_EQUALS(out.size(), 3u * 4096);
		TS_ASSERT_EQUALS(hashOf(out), 0x24b268fcu);
	}

	void test_three_packets_of_a_stereo_stream_at_11025_Hz_decode_to_the_samples_of_the_original() {
		const Common::Array<int16> out = decode(parameters(2, 11025, 12000), kQdmcStereo11Packets, 3);
		TS_ASSERT_EQUALS(out.size(), 3u * 2048 * 2);
		TS_ASSERT_EQUALS(hashOf(out), 0x4968f112u);
	}

	void test_three_packets_of_a_stereo_stream_at_44100_Hz_decode_to_the_samples_of_the_original() {
		const Common::Array<int16> out = decode(parameters(2, 44100, 24000), kQdmcStereo44Packets, 3);
		TS_ASSERT_EQUALS(out.size(), 3u * 8192 * 2);
		TS_ASSERT_EQUALS(hashOf(out), 0x254be1fau);
	}

	void test_the_size_of_a_packet_follows_from_the_rate_and_the_bit_rate() {
		uint32 frames = 0, bytes = 0;
		TS_ASSERT(QuickTimeModern::qdmcPacketSize(parameters(1, 11127, 8000), frames, bytes));
		TS_ASSERT_EQUALS(frames, 2048u);
		TS_ASSERT_EQUALS(bytes, 184u);
		TS_ASSERT(QuickTimeModern::qdmcPacketSize(parameters(2, 44100, 24000), frames, bytes));
		TS_ASSERT_EQUALS(frames, 8192u);
		TS_ASSERT_EQUALS(bytes, 556u);
		TS_ASSERT(!QuickTimeModern::qdmcPacketSize(parameters(3, 44100, 24000), frames, bytes));
		TS_ASSERT(!QuickTimeModern::qdmcPacketSize(parameters(1, 44100, 0), frames, bytes));
	}

	void test_a_packet_with_a_wrong_sum_is_replaced_by_the_one_before_it() {
		Common::Array<byte> damaged(kQdmcMono22Packets, sizeof(kQdmcMono22Packets));
		damaged[370 + 100] ^= 0x40;
		const Common::Array<int16> out = decode(parameters(1, 22050, 16000), damaged.data(), 3);
		TS_ASSERT_EQUALS(hashOf(out), 0x7b0fc942u);
	}

	void test_the_packet_after_a_replaced_one_is_not_replaced_again() {
		Common::Array<byte> damaged(kQdmcMono22Packets, sizeof(kQdmcMono22Packets));
		damaged[370 + 100] ^= 0x40;
		damaged[2 * 370 + 37] ^= 0x01;
		const Common::Array<int16> out = decode(parameters(1, 22050, 16000), damaged.data(), 3);
		TS_ASSERT_EQUALS(hashOf(out), 0xe97258abu);
	}

	void test_the_numbers_of_the_stream_come_from_the_extension_of_the_description() {
		QdmcParameters p;
		TS_ASSERT(QuickTimeModern::qdmcParametersFromExtension(kQdmcExtension, sizeof(kQdmcExtension), p));
		TS_ASSERT_EQUALS(p.version, 1);
		TS_ASSERT_EQUALS(p.channels, 1);
		TS_ASSERT_EQUALS(p.sampleRate, 11127);
		TS_ASSERT_EQUALS(p.bitRate, 8000);

		// Another format in the first atom, or no numbers
		Common::Array<byte> other(kQdmcExtension, sizeof(kQdmcExtension));
		other[8] = 'Z';
		TS_ASSERT(!QuickTimeModern::qdmcParametersFromExtension(other.data(), other.size(), p));
		TS_ASSERT(!QuickTimeModern::qdmcParametersFromExtension(kQdmcExtension, 12, p));
	}

	void test_the_layout_of_a_description_has_the_packet_of_the_stream() {
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(1, 11127, 2048, 184, kQdmcExtension, sizeof(kQdmcExtension))));
		TS_ASSERT_EQUALS(layout.format, (QuickTime::OSType)QuickTimeModern::kSoundFormatQdmc);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 2048u);
		TS_ASSERT_EQUALS(layout.packetBytes, 184u);
		TS_ASSERT_EQUALS(layout.decodedBits(), 16);

		// A description whose channels are not the ones of the stream is not played
		QuickTimeModern::SoundLayout stereo;
		TS_ASSERT(!stereo.setFromDescription(description(2, 11127, 2048, 184, kQdmcExtension, sizeof(kQdmcExtension))));
		QuickTimeModern::SoundLayout none;
		TS_ASSERT(!none.setFromDescription(description(1, 11127, 2048, 184, nullptr, 0)));
	}

	void test_the_sound_decoder_decodes_packets_as_the_decoder_of_the_format_does() {
		byte extension[64];
		memcpy(extension, kQdmcExtension, sizeof(extension));
		WRITE_BE_UINT32(extension + 12 + 8 + 8, 22050);
		WRITE_BE_UINT32(extension + 12 + 8 + 12, 16000);
		WRITE_BE_UINT32(extension + 12 + 8 + 4, 1);
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(1, 22050, 4096, 370, extension, sizeof(extension))));
		QuickTimeModern::SoundDecoder decoder(layout);
		Common::Array<int16> out;
		decoder.decode(kQdmcMono22Packets, 2 * 4096, out);
		decoder.decode(kQdmcMono22Packets + 2 * 370, 4096, out);
		TS_ASSERT_EQUALS(out.size(), 3u * 4096);
		TS_ASSERT_EQUALS(hashOf(out), 0x24b268fcu);
	}


	// A movie of one track of QDMC sound, three packets in one chunk, at the rate of the sound
	// hardware of 3.0
	void test_a_movie_with_qdmc_sound_plays_the_samples_of_the_decoder() {
		using namespace QuickTimeTestAtoms;

		QuickTimeModernSoundTest::SoundSpec spec;
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = 22050;
		spec.version = 1;
		spec.frames = 3 * 4096;
		spec.framesPerChunk = 3 * 4096;
		spec.chunkBytes = 3 * 370;
		for (uint i = 0; i < sizeof(kQdmcMono22Packets); i++)
			spec.data.push_back(kQdmcMono22Packets[i]);

		Writer w;
		w.u32(52 + 64).u32(MKTAG('Q', 'D', 'M', 'C')).zeros(6).u16(1);
		w.u16(1).u16(0).tag("test");
		w.u16(1).u16(16).u16(0).u16(0).u32(22050u << 16);
		w.u32(4096).u32(370).u32(370).u32(2);
		w.u32(64).tag("wave").u32(12).tag("frma").tag("QDMC").u32(36).tag("QDCA");
		w.u32(1).u32(1).u32(22050).u32(16000).u32(4096).u32(128).u32(370);
		w.u32(8).u32(0);
		spec.description = w.data();

		// One edit at the rate of the media: the duration of the track in ticks is not a whole
		// number of frames
		Common::Array<EditSpec> edits;
		edits.push_back(EditSpec(334, 0, 0x10000));

		QuickTimeModernSoundTest::Player player(QuickTime::kVersion3_0);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)));
		player.start();
		const Common::Array<int16> out = player.run(500);
		const Common::Array<int16> expected = decode(parameters(1, 22050, 16000), kQdmcMono22Packets, 3);

		// The movie starts a few frames in; from the first sound on, the frames are the ones of the
		// decoder, in both channels
		uint first = 0;
		while (2 * first + 1 < out.size() && out[2 * first] == 0)
			first++;

		uint start = 0;
		while (start < expected.size() && expected[start] == 0)
			start++;

		uint wrong = 0;
		for (uint i = 0; i < 6000 && 2 * (first + i) + 1 < out.size() && start + i < expected.size(); i++) {
			if (out[2 * (first + i)] != expected[start + i] || out[2 * (first + i) + 1] != expected[start + i])
				wrong++;
		}

		TS_ASSERT(first < 600);
		TS_ASSERT_EQUALS(wrong, 0u);
	}

	// QUICKTIME_QDMC_STREAMS: a folder with streams.txt, a name to a line, and for every name
	// <name>.bin, the packets with the numbers of the stream in front of them as seven little
	// endian words (version, channels, rate, bit rate, bytes of a packet, frames of a packet,
	// packets), and <name>_ref.pcm, the samples that the original made of them, little endian.
	// Without the folder the test passes at once.
	void test_the_streams_of_a_folder_decode_to_the_samples_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_QDMC_STREAMS");
		if (folder.empty())
			return;

		Common::Array<byte> list;
		if (!QuickTimeAtomsFiles::readWholeFile(folder + "/streams.txt", list))
			return;

		Common::Array<Common::String> names;
		Common::String name;
		for (uint i = 0; i <= list.size(); i++) {
			if (i == list.size() || list[i] == '\n') {
				if (!name.empty())
					names.push_back(name);

				name.clear();
			} else {
				name += (char)list[i];
			}
		}

		for (uint n = 0; n < names.size(); n++) {
			Common::Array<byte> packets, expected;
			TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(folder + "/" + names[n] + ".bin", packets));
			TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(folder + "/" + names[n] + "_ref.pcm", expected));
			if (packets.size() <= 28 || expected.empty())
				continue;

			const byte *head = packets.data();
			const Common::Array<int16> out = decode(parameters(READ_LE_UINT32(head + 4), READ_LE_UINT32(head + 8), READ_LE_UINT32(head + 12)),
					head + 28, READ_LE_UINT32(head + 24));
			TSM_ASSERT_EQUALS(names[n].c_str(), out.size() * 2, expected.size());
			uint wrong = 0;
			for (uint i = 0; i < out.size() && 2 * i + 1 < expected.size(); i++) {
				if (expected[2 * i] != (byte)(out[i] & 0xff) || expected[2 * i + 1] != (byte)((uint16)out[i] >> 8))
					wrong++;
			}

			TSM_ASSERT_EQUALS(names[n].c_str(), wrong, 0u);
		}
	}
};
