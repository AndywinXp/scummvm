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
#include "video/quicktime/modern/sound_purevoice.h"

// Qualcomm PureVoice. The packets are of streams that the encoder made from speech (the quarter
// rate among them) and of a stream of random packets of every rate, with some that no rate says;
// the number that follows each is the checksum (FNV-1a over the bytes of the samples, low byte
// first) of what the original decoded them to.

namespace {

// Twelve frames of speech at the full rate, 35 bytes each
const byte kPureVoiceFullRate[420] = {
	4, 223, 14, 56, 21, 200, 0, 237, 233, 146, 72, 162, 133, 135, 19, 36, 117, 163, 63, 128, 7, 47, 114, 35,
	119, 122, 153, 228, 34, 170, 72, 109, 204, 33, 0, 4, 222, 93, 53, 67, 164, 233, 10, 80, 100, 169, 130, 66,
	30, 206, 116, 42, 193, 66, 33, 63, 54, 243, 51, 147, 172, 215, 238, 98, 98, 214, 61, 237, 48, 128, 4, 138,
	139, 56, 202, 51, 90, 251, 11, 166, 51, 165, 216, 224, 237, 238, 44, 146, 32, 8, 133, 69, 75, 243, 114, 51,
	132, 72, 200, 166, 156, 5, 136, 4, 64, 4, 219, 125, 133, 79, 152, 82, 241, 125, 239, 41, 75, 254, 130, 210,
	205, 172, 242, 218, 189, 151, 179, 154, 243, 122, 103, 131, 206, 56, 122, 212, 15, 235, 8, 64, 4, 215, 78, 116,
	23, 57, 177, 139, 72, 159, 54, 230, 244, 142, 195, 245, 236, 68, 252, 161, 7, 27, 50, 251, 17, 24, 216, 10,
	68, 50, 69, 34, 170, 59, 192, 4, 200, 93, 56, 218, 152, 153, 65, 150, 1, 180, 171, 121, 72, 194, 141, 74,
	72, 32, 8, 30, 177, 179, 99, 255, 190, 144, 110, 196, 136, 215, 63, 13, 38, 192, 4, 200, 254, 86, 148, 209,
	87, 188, 120, 19, 82, 34, 190, 101, 51, 247, 115, 213, 222, 0, 1, 198, 92, 131, 197, 181, 211, 50, 120, 239,
	34, 90, 14, 13, 192, 4, 75, 108, 241, 17, 73, 140, 132, 174, 162, 75, 29, 33, 63, 85, 78, 148, 228, 157,
	80, 57, 218, 13, 141, 224, 150, 87, 21, 82, 119, 101, 99, 214, 6, 0, 4, 207, 108, 114, 156, 85, 50, 20,
	131, 230, 81, 202, 165, 79, 123, 49, 217, 113, 99, 210, 45, 213, 148, 173, 47, 177, 150, 215, 72, 139, 81, 167,
	18, 35, 0, 4, 40, 208, 241, 20, 201, 34, 157, 116, 97, 75, 173, 213, 227, 68, 175, 156, 242, 131, 147, 44,
	222, 5, 14, 40, 177, 210, 212, 76, 55, 171, 100, 213, 23, 192, 4, 206, 240, 185, 154, 101, 50, 213, 136, 142,
	216, 4, 65, 11, 181, 154, 22, 71, 43, 148, 146, 235, 182, 117, 22, 88, 29, 23, 186, 139, 77, 154, 183, 4,
	64, 4, 73, 194, 122, 181, 94, 105, 108, 207, 120, 231, 4, 198, 75, 134, 146, 91, 53, 83, 63, 38, 102, 254,
	190, 139, 94, 41, 216, 176, 143, 126, 129, 215, 13, 64,
};

// Twelve frames of speech at the half rate, 17 bytes each
const byte kPureVoiceHalfRate[204] = {
	3, 211, 125, 59, 71, 72, 0, 251, 220, 243, 162, 75, 205, 0, 6, 47, 80, 3, 94, 93, 119, 19, 43, 0,
	49, 38, 141, 148, 202, 150, 100, 72, 174, 80, 3, 215, 11, 183, 67, 39, 176, 68, 150, 8, 83, 10, 75, 93,
	231, 174, 80, 3, 208, 253, 135, 111, 42, 74, 92, 218, 91, 17, 74, 122, 83, 72, 33, 64, 3, 207, 11, 55,
	215, 40, 35, 201, 59, 136, 85, 74, 54, 85, 41, 146, 80, 3, 202, 93, 210, 233, 32, 216, 241, 246, 84, 216,
	105, 218, 81, 65, 82, 80, 3, 192, 253, 132, 65, 50, 36, 0, 135, 153, 85, 10, 224, 108, 21, 36, 80, 3,
	223, 11, 55, 67, 162, 121, 171, 162, 118, 24, 12, 109, 96, 182, 58, 80, 3, 223, 43, 58, 235, 177, 193, 148,
	168, 214, 86, 237, 178, 98, 83, 84, 80, 3, 207, 29, 245, 215, 43, 210, 237, 45, 207, 21, 10, 116, 125, 15,
	44, 48, 3, 135, 11, 86, 137, 32, 254, 140, 162, 147, 12, 74, 190, 14, 42, 36, 96, 3, 134, 75, 132, 18,
	168, 208, 225, 51, 110, 17, 202, 248, 107, 144, 20, 96,
};

// 35 frames of speech at the full and the half rate, three of them at the quarter rate; every frame
// has 35 bytes of which the rate uses what it needs
const byte kPureVoiceQuarterRate[1225] = {
	4, 175, 89, 119, 78, 128, 0, 96, 89, 4, 6, 255, 116, 162, 6, 59, 160, 239, 167, 0, 2, 214, 52, 195,
	208, 200, 213, 208, 203, 245, 32, 12, 138, 59, 128, 4, 220, 139, 53, 70, 176, 0, 74, 18, 20, 166, 36, 68,
	220, 178, 133, 234, 19, 66, 206, 162, 54, 74, 123, 72, 57, 192, 70, 252, 196, 98, 91, 205, 9, 128, 4, 207,
	59, 212, 19, 58, 17, 155, 243, 91, 189, 42, 196, 222, 166, 230, 11, 82, 226, 151, 12, 162, 98, 131, 124, 71,
	211, 12, 218, 34, 194, 139, 40, 57, 0, 4, 1, 181, 240, 207, 49, 32, 82, 79, 148, 153, 1, 76, 88, 128,
	109, 196, 82, 78, 128, 3, 182, 242, 10, 255, 155, 82, 10, 204, 168, 216, 77, 76, 61, 64, 4, 196, 253, 50,
	203, 43, 235, 81, 227, 182, 50, 134, 245, 254, 163, 237, 232, 98, 16, 145, 156, 51, 202, 203, 104, 43, 212, 204,
	240, 30, 207, 21, 71, 9, 192, 4, 138, 75, 182, 18, 177, 56, 27, 15, 55, 43, 35, 172, 42, 136, 89, 102,
	194, 32, 197, 71, 32, 26, 242, 239, 146, 155, 10, 104, 200, 194, 38, 205, 45, 128, 4, 69, 117, 122, 180, 183,
	19, 203, 113, 221, 184, 251, 16, 213, 1, 65, 81, 119, 227, 185, 242, 217, 52, 100, 215, 199, 131, 10, 186, 248,
	245, 85, 143, 21, 128, 4, 67, 80, 196, 212, 59, 48, 203, 177, 239, 77, 168, 190, 223, 5, 253, 46, 134, 32,
	21, 64, 88, 164, 220, 166, 215, 30, 51, 64, 165, 55, 96, 180, 31, 0, 4, 214, 172, 113, 204, 91, 251, 77,
	52, 214, 74, 82, 5, 169, 117, 131, 21, 210, 95, 211, 44, 64, 12, 197, 138, 113, 31, 245, 72, 91, 127, 37,
	144, 10, 128, 4, 32, 220, 112, 152, 77, 34, 52, 230, 42, 206, 147, 0, 71, 84, 63, 248, 133, 175, 82, 178,
	214, 21, 196, 235, 250, 209, 247, 72, 115, 73, 35, 210, 10, 128, 4, 56, 240, 211, 148, 225, 51, 13, 160, 189,
	107, 200, 13, 77, 116, 155, 118, 52, 139, 47, 151, 211, 126, 213, 116, 42, 153, 150, 142, 147, 68, 118, 183, 13,
	128, 4, 217, 240, 120, 186, 77, 73, 117, 230, 57, 219, 132, 45, 225, 91, 98, 56, 69, 57, 152, 39, 95, 141,
	133, 159, 100, 168, 26, 248, 229, 111, 158, 24, 5, 128, 4, 71, 109, 247, 63, 219, 250, 46, 27, 123, 96, 192,
	142, 13, 99, 69, 120, 135, 227, 135, 173, 103, 197, 149, 144, 63, 230, 86, 214, 107, 92, 117, 54, 16, 128, 4,
	146, 95, 121, 222, 219, 105, 13, 171, 120, 213, 134, 238, 163, 78, 154, 56, 114, 201, 30, 22, 100, 158, 70, 172,
	82, 156, 84, 38, 89, 62, 94, 181, 30, 64, 4, 141, 31, 233, 23, 91, 154, 213, 140, 7, 87, 129, 149, 173,
	78, 106, 247, 151, 119, 44, 36, 219, 29, 190, 24, 71, 28, 24, 234, 95, 188, 93, 24, 60, 0, 4, 154, 141,
	209, 22, 210, 121, 254, 35, 67, 215, 199, 181, 209, 142, 113, 247, 104, 7, 163, 165, 95, 5, 157, 134, 201, 239,
	120, 200, 1, 113, 156, 27, 9, 0, 4, 23, 77, 75, 116, 216, 168, 30, 94, 147, 88, 66, 173, 69, 103, 152,
	245, 215, 141, 24, 25, 219, 214, 29, 158, 24, 214, 54, 224, 225, 52, 55, 213, 16, 0, 4, 84, 226, 43, 153,
	81, 129, 68, 214, 110, 205, 34, 177, 15, 76, 117, 20, 67, 33, 184, 136, 87, 164, 189, 116, 141, 81, 116, 56,
	97, 40, 157, 49, 1, 64, 4, 68, 244, 210, 145, 200, 235, 189, 178, 9, 100, 200, 117, 187, 97, 188, 182, 71,
	67, 153, 42, 219, 149, 229, 193, 19, 156, 182, 112, 107, 179, 112, 90, 11, 128, 4, 216, 252, 160, 152, 97, 204,
	30, 39, 176, 96, 44, 93, 255, 135, 105, 55, 120, 77, 14, 136, 98, 206, 4, 194, 181, 209, 188, 116, 63, 69,
	210, 58, 56, 128, 4, 84, 250, 50, 201, 213, 202, 133, 229, 155, 85, 75, 225, 3, 71, 202, 119, 71, 53, 29,
	157, 225, 165, 173, 75, 169, 94, 246, 118, 247, 133, 190, 89, 17, 192, 4, 76, 218, 175, 138, 105, 227, 221, 201,
	127, 222, 110, 102, 33, 135, 87, 23, 246, 159, 29, 186, 229, 94, 197, 89, 135, 215, 88, 118, 199, 113, 117, 59,
	16, 192, 4, 88, 234, 230, 20, 101, 219, 109, 190, 131, 214, 109, 29, 199, 151, 98, 119, 54, 41, 157, 182, 100,
	190, 165, 74, 254, 32, 54, 118, 245, 128, 85, 183, 46, 128, 4, 80, 234, 221, 100, 109, 210, 126, 41, 163, 242,
	102, 30, 107, 103, 144, 88, 73, 123, 29, 40, 224, 166, 190, 127, 169, 238, 210, 116, 235, 3, 150, 246, 26, 64,
	4, 64, 202, 69, 98, 209, 202, 149, 11, 7, 105, 4, 182, 151, 87, 110, 247, 148, 219, 91, 172, 221, 205, 205,
	100, 10, 30, 20, 12, 87, 88, 138, 247, 46, 192, 4, 223, 88, 134, 21, 221, 172, 206, 229, 42, 109, 130, 127,
	157, 131, 134, 153, 36, 169, 0, 7, 137, 139, 9, 82, 40, 77, 32, 0, 254, 4, 20, 96, 12, 128, 4, 194,
	139, 49, 71, 128, 0, 40, 16, 82, 133, 2, 148, 178, 0, 27, 160, 209, 66, 0, 13, 0, 216, 40, 126, 4,
	6, 160, 0, 118, 8, 30, 129, 49, 0, 2, 222, 107, 56, 231, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 222, 107, 56,
	231, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 2, 198, 107, 48, 23, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 33, 114, 199, 106, 128,
	0, 216, 67, 7, 2, 95, 192, 250, 23, 220, 2, 158, 145, 180, 125, 255, 87, 239, 135, 6, 109, 92, 140, 45,
	188, 137, 89, 13, 64, 4, 49, 106, 114, 228, 125, 241, 111, 55, 196, 118, 228, 150, 243, 136, 137, 216, 121, 229,
	100, 42, 121, 78, 158, 92, 120, 170, 57, 144, 157, 88, 71, 249, 49, 128, 4, 33, 106, 70, 106, 78, 65, 77,
	152, 170, 114, 228, 6, 149, 152, 111, 182, 198, 3, 228, 211, 231, 181, 101, 149, 171, 114, 121, 147, 147, 127, 133,
	25, 41, 64, 4, 61, 86, 133, 196, 212, 216, 29, 130, 65, 215, 136, 185, 9, 249, 144, 186, 198, 61, 230, 146,
	95, 45, 220, 170, 214, 94, 212, 156, 73, 132, 182, 251, 10, 0, 4, 44, 86, 100, 202, 230, 114, 205, 211, 244,
	211, 235, 76, 145, 73, 91, 180, 56, 197, 167, 174, 92, 206, 118, 88, 161, 33, 53, 160, 129, 73, 79, 243, 49,
	64,
};

// 40 random packets of 35 bytes: every rate, a blank frame, packets whose numbers cannot be a
// frame, and rates that do not exist
const byte kPureVoiceAllRates[1400] = {
	4, 131, 179, 209, 180, 82, 194, 216, 29, 16, 106, 5, 173, 58, 131, 226, 103, 162, 202, 16, 48, 227, 89, 161,
	167, 214, 8, 27, 134, 40, 75, 22, 123, 45, 250, 3, 224, 168, 236, 92, 171, 132, 235, 165, 149, 58, 178, 3,
	152, 18, 69, 181, 173, 152, 28, 220, 52, 210, 157, 222, 83, 164, 123, 142, 190, 96, 99, 226, 194, 43, 2, 47,
	166, 127, 92, 8, 245, 22, 46, 157, 201, 26, 233, 40, 221, 42, 85, 14, 182, 143, 16, 228, 34, 67, 143, 119,
	7, 161, 177, 26, 2, 214, 124, 228, 78, 4, 105, 126, 35, 174, 136, 95, 150, 96, 48, 147, 220, 91, 223, 125,
	21, 91, 189, 144, 173, 76, 116, 147, 21, 55, 139, 9, 108, 200, 17, 25, 171, 234, 18, 234, 1, 235, 138, 14,
	219, 30, 149, 109, 238, 102, 93, 47, 85, 134, 246, 54, 240, 185, 222, 216, 30, 28, 27, 67, 195, 242, 83, 205,
	145, 138, 31, 205, 242, 14, 169, 4, 156, 141, 62, 152, 123, 123, 120, 66, 93, 32, 211, 123, 186, 26, 39, 147,
	120, 164, 90, 191, 114, 4, 6, 126, 124, 237, 179, 49, 128, 218, 92, 39, 16, 17, 15, 219, 163, 179, 25, 199,
	171, 40, 22, 67, 223, 107, 235, 200, 159, 232, 91, 115, 181, 149, 103, 175, 3, 245, 145, 37, 113, 198, 55, 225,
	69, 248, 175, 31, 229, 255, 71, 161, 198, 210, 194, 135, 242, 244, 178, 112, 154, 248, 250, 209, 94, 140, 239, 129,
	250, 58, 240, 173, 38, 121, 177, 43, 103, 70, 125, 248, 122, 227, 27, 198, 4, 113, 86, 37, 189, 127, 243, 183,
	18, 21, 152, 56, 15, 43, 21, 20, 147, 111, 107, 56, 25, 81, 152, 62, 247, 130, 234, 237, 207, 48, 75, 22,
	145, 81, 118, 4, 118, 220, 125, 67, 41, 51, 189, 233, 58, 227, 41, 160, 209, 185, 152, 215, 151, 118, 1, 143,
	246, 136, 161, 95, 29, 144, 17, 244, 203, 33, 95, 208, 20, 32, 4, 189, 239, 158, 113, 99, 119, 247, 159, 151,
	80, 215, 153, 218, 29, 196, 54, 226, 29, 249, 26, 115, 102, 224, 57, 8, 143, 7, 219, 248, 111, 78, 152, 25,
	247, 4, 174, 1, 108, 48, 224, 226, 89, 204, 93, 49, 149, 163, 117, 197, 131, 226, 221, 47, 14, 239, 152, 169,
	170, 212, 116, 112, 13, 254, 180, 151, 132, 111, 27, 181, 2, 45, 66, 47, 194, 30, 173, 62, 216, 100, 88, 240,
	177, 197, 127, 112, 207, 192, 217, 135, 156, 244, 206, 98, 251, 74, 94, 116, 2, 176, 71, 254, 166, 122, 151, 2,
	240, 80, 149, 153, 181, 82, 36, 248, 180, 243, 200, 154, 117, 172, 84, 180, 56, 6, 54, 255, 207, 205, 190, 20,
	13, 97, 208, 135, 45, 220, 118, 183, 94, 50, 1, 7, 115, 2, 133, 184, 90, 123, 210, 128, 140, 62, 84, 136,
	170, 137, 190, 63, 243, 133, 222, 195, 139, 96, 210, 46, 58, 251, 185, 242, 150, 240, 163, 51, 91, 2, 217, 165,
	30, 69, 10, 77, 52, 193, 143, 148, 133, 114, 172, 193, 100, 118, 17, 244, 33, 30, 228, 106, 251, 72, 192, 29,
	150, 154, 36, 136, 116, 67, 244, 70, 3, 251, 121, 134, 199, 44, 181, 220, 129, 121, 103, 74, 110, 150, 104, 95,
	137, 153, 48, 237, 46, 102, 239, 32, 219, 130, 126, 189, 196, 38, 167, 112, 211, 100, 39, 4, 190, 238, 102, 64,
	36, 155, 54, 3, 189, 132, 245, 223, 170, 123, 13, 113, 154, 102, 143, 230, 252, 55, 65, 71, 24, 55, 192, 21,
	140, 136, 110, 234, 48, 250, 4, 107, 197, 218, 126, 69, 157, 203, 133, 197, 95, 248, 80, 159, 51, 204, 0, 22,
	134, 107, 132, 34, 129, 56, 97, 37, 19, 245, 248, 33, 185, 221, 72, 63, 251, 1, 220, 137, 8, 209, 171, 146,
	108, 82, 49, 2, 233, 211, 86, 5, 68, 245, 66, 193, 13, 43, 198, 221, 116, 206, 126, 254, 242, 167, 128, 115,
	25, 109, 54, 67, 3, 189, 203, 7, 138, 225, 217, 67, 124, 172, 184, 88, 223, 88, 31, 166, 218, 81, 38, 105,
	64, 9, 45, 240, 80, 0, 23, 120, 129, 123, 173, 232, 204, 224, 116, 0, 244, 90, 217, 30, 92, 214, 157, 172,
	191, 191, 34, 163, 76, 206, 44, 177, 146, 27, 149, 77, 135, 204, 104, 78, 90, 98, 187, 241, 195, 123, 75, 59,
	237, 205, 4, 95, 86, 152, 197, 69, 110, 178, 43, 110, 105, 147, 175, 50, 190, 56, 135, 186, 150, 106, 229, 155,
	193, 0, 161, 214, 79, 32, 232, 188, 101, 16, 123, 59, 222, 4, 217, 97, 184, 130, 247, 29, 252, 132, 50, 241,
	26, 155, 173, 202, 98, 255, 236, 41, 117, 40, 218, 161, 157, 180, 222, 130, 194, 115, 127, 47, 152, 153, 45, 138,
	3, 33, 47, 26, 70, 169, 123, 225, 169, 213, 40, 51, 230, 81, 235, 131, 157, 123, 175, 7, 17, 93, 178, 92,
	8, 247, 5, 203, 219, 74, 18, 34, 163, 219, 145, 4, 50, 2, 165, 112, 104, 40, 81, 195, 214, 29, 235, 137,
	20, 153, 124, 61, 46, 125, 12, 138, 233, 214, 145, 11, 33, 5, 107, 99, 109, 254, 168, 179, 43, 82, 4, 189,
	35, 154, 66, 125, 242, 157, 67, 170, 42, 167, 158, 121, 217, 63, 197, 141, 19, 236, 14, 40, 218, 81, 76, 62,
	27, 78, 42, 224, 179, 117, 94, 38, 29, 3, 0, 16, 205, 86, 186, 94, 57, 94, 128, 72, 156, 179, 44, 100,
	104, 136, 50, 176, 32, 69, 10, 125, 77, 25, 219, 9, 35, 192, 159, 36, 252, 20, 147, 235, 4, 88, 124, 62,
	172, 234, 53, 76, 25, 233, 155, 68, 178, 1, 150, 121, 190, 43, 201, 142, 238, 100, 52, 234, 43, 122, 180, 99,
	211, 201, 161, 108, 136, 42, 49, 3, 247, 239, 239, 230, 47, 39, 153, 194, 130, 11, 198, 255, 157, 167, 154, 46,
	89, 85, 237, 245, 214, 126, 197, 175, 51, 209, 193, 122, 153, 34, 137, 201, 17, 68, 1, 232, 91, 5, 68, 22,
	129, 133, 31, 140, 246, 232, 71, 202, 154, 80, 154, 126, 62, 192, 1, 176, 210, 222, 31, 216, 145, 244, 77, 128,
	226, 146, 21, 26, 52, 3, 216, 157, 176, 61, 128, 13, 193, 46, 88, 53, 197, 242, 112, 117, 64, 214, 195, 199,
	69, 41, 36, 151, 28, 53, 182, 2, 243, 180, 181, 6, 69, 15, 6, 208, 3, 170, 200, 39, 84, 75, 240, 232,
	55, 200, 99, 102, 79, 44, 72, 147, 222, 11, 12, 104, 88, 252, 37, 83, 186, 28, 243, 43, 39, 235, 230, 244,
	150, 56, 42, 2, 16, 210, 167, 143, 254, 185, 24, 193, 21, 18, 81, 168, 199, 72, 207, 83, 99, 9, 178, 235,
	147, 206, 252, 217, 140, 67, 177, 212, 40, 245, 30, 157, 211, 34, 2, 74, 191, 23, 94, 109, 217, 35, 147, 53,
	84, 177, 121, 218, 152, 170, 105, 203, 48, 71, 34, 60, 189, 185, 20, 61, 156, 242, 208, 126, 179, 31, 214, 53,
	153, 3, 192, 237, 116, 120, 3, 57, 130, 147, 202, 185, 202, 56, 217, 107, 19, 3, 219, 198, 73, 57, 251, 14,
	112, 119, 234, 217, 55, 57, 203, 96, 208, 121, 71, 38, 4, 222, 60, 162, 191, 122, 9, 241, 195, 216, 170, 96,
	178, 249, 23, 106, 131, 96, 113, 47, 114, 82, 103, 131, 117, 19, 107, 43, 216, 65, 41, 79, 199, 28, 135, 2,
	93, 84, 55, 19, 188, 253, 34, 214, 14, 33, 203, 91, 33, 150, 173, 84, 44, 151, 78, 118, 230, 118, 100, 201,
	11, 191, 139, 225, 198, 207, 192, 87, 93, 173, 4, 197, 238, 185, 6, 84, 180, 3, 232, 248, 115, 190, 183, 120,
	45, 106, 178, 159, 155, 160, 20, 11, 165, 103, 7, 83, 41, 199, 36, 245, 6, 4, 43, 19, 0, 4, 96, 177,
	151, 255, 67, 27, 74, 112, 236, 14, 149, 29, 89, 142, 251, 213, 192, 130, 56, 185, 249, 194, 237, 218, 232, 90,
	233, 132, 196, 172, 98, 66, 33, 108,
};

}

class QuickTimeModernSoundPureVoiceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::PureVoiceDecoder PureVoiceDecoder;

	static uint32 hashOf(const Common::Array<int16> &samples) {
		uint32 hash = 0x811c9dc5u;
		for (uint i = 0; i < samples.size(); i++) {
			hash = (hash ^ ((uint16)samples[i] & 0xff)) * 0x01000193u;
			hash = (hash ^ ((uint16)samples[i] >> 8)) * 0x01000193u;
		}

		return hash;
	}

	// The filters of ten taps have a form that sums in another order until the first postfilter of
	// the process has run, for every decoder after it: a blank frame runs it, so what follows is
	// the same whatever the tests before did
	static void settle() {
		PureVoiceDecoder decoder;
		const byte blank = 0;
		int16 out[PureVoiceDecoder::kFrameSamples];
		decoder.decodePacket(&blank, 1, out);
	}

	static Common::Array<int16> decode(PureVoiceDecoder &decoder, const byte *packets, uint count, uint stride) {
		Common::Array<int16> out;
		out.resize(count * PureVoiceDecoder::kFrameSamples);
		for (uint i = 0; i < count; i++)
			decoder.decodePacket(packets + i * stride, stride, out.data() + i * PureVoiceDecoder::kFrameSamples);

		return out;
	}

	static QuickTime::SampleDescription description(int channels, int rate, int packetBytes) {
		QuickTime::SampleDescription d;
		d.kind = QuickTime::kMediaSound;
		d.format = MKTAG('Q', 'c', 'l', 'p');
		d.sound.version = 1;
		d.sound.channels = (uint16)channels;
		d.sound.sampleSize = 16;
		d.sound.sampleRate = (uint32)rate << 16;
		d.sound.samplesPerPacket = 160;
		d.sound.bytesPerPacket = packetBytes;
		d.sound.bytesPerFrame = packetBytes;
		d.sound.bytesPerSample = 2;
		return d;
	}

public:
	void setUp() {
		Common::install_null_g_system();
		settle();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_twelve_frames_of_speech_at_the_full_rate_decode_to_the_samples_of_the_original() {
		PureVoiceDecoder decoder;
		const Common::Array<int16> out = decode(decoder, kPureVoiceFullRate, 12, 35);
		TS_ASSERT_EQUALS(out.size(), 12u * 160);
		TS_ASSERT_EQUALS(hashOf(out), 0x5bdd71a3u);
	}

	void test_twelve_frames_of_speech_at_the_half_rate_decode_to_the_samples_of_the_original() {
		PureVoiceDecoder decoder;
		const Common::Array<int16> out = decode(decoder, kPureVoiceHalfRate, 12, 17);
		TS_ASSERT_EQUALS(hashOf(out), 0x252ee548u);
	}

	void test_frames_at_the_quarter_rate_between_the_others_decode_to_the_samples_of_the_original() {
		PureVoiceDecoder decoder;
		const Common::Array<int16> out = decode(decoder, kPureVoiceQuarterRate, 35, 35);
		TS_ASSERT_EQUALS(hashOf(out), 0x8b47818bu);
	}

	void test_every_rate_and_the_frames_that_are_lost_decode_to_the_samples_of_the_original() {
		PureVoiceDecoder decoder;
		const Common::Array<int16> out = decode(decoder, kPureVoiceAllRates, 40, 35);
		TS_ASSERT_EQUALS(hashOf(out), 0xa920f215u);
	}

	void test_a_restart_starts_the_stream_over() {
		PureVoiceDecoder decoder;
		const Common::Array<int16> first = decode(decoder, kPureVoiceAllRates, 40, 35);
		decoder.restart();
		const Common::Array<int16> second = decode(decoder, kPureVoiceAllRates, 40, 35);
		TS_ASSERT_EQUALS(hashOf(first), hashOf(second));
	}

	void test_a_packet_that_is_missing_is_a_frame_that_is_lost() {
		PureVoiceDecoder decoder;
		int16 out[PureVoiceDecoder::kFrameSamples];
		decoder.decodePacket(kPureVoiceFullRate, 35, out);
		decoder.decodePacket(kPureVoiceFullRate, 0, out);

		// The second frame carries on from the first one with its gain lowered: it is not silent
		bool sound = false;
		for (int i = 0; i < PureVoiceDecoder::kFrameSamples; i++)
			sound = sound || out[i] != 0;

		TS_ASSERT(sound);
	}

	void test_the_layout_of_a_description_has_the_packet_of_its_rate() {
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(1, 8000, 35)));
		TS_ASSERT_EQUALS(layout.format, (QuickTime::OSType)QuickTimeModern::kSoundFormatQclp);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 160u);
		TS_ASSERT_EQUALS(layout.packetBytes, 35u);
		TS_ASSERT_EQUALS(layout.decodedBits(), 16);

		QuickTimeModern::SoundLayout half;
		TS_ASSERT(half.setFromDescription(description(1, 8000, 17)));
		TS_ASSERT_EQUALS(half.packetBytes, 17u);

		// A packet of more than 35 bytes, or two channels, is not PureVoice
		QuickTimeModern::SoundLayout big;
		TS_ASSERT(!big.setFromDescription(description(1, 8000, 40)));
		QuickTimeModern::SoundLayout stereo;
		TS_ASSERT(!stereo.setFromDescription(description(2, 8000, 35)));
	}

	void test_the_sound_decoder_decodes_the_packets_as_the_decoder_of_the_format_does() {
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(1, 8000, 35)));
		QuickTimeModern::SoundDecoder decoder(layout);
		Common::Array<int16> out;
		decoder.decode(kPureVoiceFullRate, 5 * 160, out);
		decoder.decode(kPureVoiceFullRate + 5 * 35, 7 * 160, out);
		TS_ASSERT_EQUALS(out.size(), 12u * 160);
		PureVoiceDecoder reference;
		TS_ASSERT_EQUALS(hashOf(out), hashOf(decode(reference, kPureVoiceFullRate, 12, 35)));
	}


	// A movie of one track of PureVoice sound at the rate of the sound hardware of 3.0, so that the
	// frames are those of the decoder
	void test_a_movie_with_purevoice_sound_plays_the_samples_of_the_decoder() {
		using QuickTimeTestAtoms::EditSpec;

		QuickTimeModernSoundTest::SoundSpec spec;
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = 22050;
		spec.version = 1;
		spec.frames = 12 * 160;
		spec.framesPerChunk = 12 * 160;
		spec.chunkBytes = 12 * 35;
		for (uint i = 0; i < sizeof(kPureVoiceFullRate); i++)
			spec.data.push_back(kPureVoiceFullRate[i]);

		spec.description = QuickTimeModernSoundTest::packetDescription(MKTAG('Q', 'c', 'l', 'p'), 1, 22050, 160, 35);
		// One edit at the rate of the media: the duration of the track in ticks is not a whole
		// number of frames
		Common::Array<EditSpec> edits;
		edits.push_back(EditSpec(52, 0, 0x10000));

		QuickTimeModernSoundTest::Player player(QuickTime::kVersion3_0);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)));
		player.start();
		const Common::Array<int16> out = player.run(200);
		PureVoiceDecoder reference;
		const Common::Array<int16> expected = decode(reference, kPureVoiceFullRate, 12, 35);

		uint first = 0;
		while (2 * first + 1 < out.size() && out[2 * first] == 0)
			first++;

		uint start = 0;
		while (start < expected.size() && expected[start] == 0)
			start++;

		uint wrong = 0;
		uint compared = 0;
		for (uint i = 0; 2 * (first + i) + 1 < out.size() && start + i < expected.size(); i++, compared++) {
			if (out[2 * (first + i)] != expected[start + i] || out[2 * (first + i) + 1] != expected[start + i])
				wrong++;
		}

		TS_ASSERT(compared > 1000);
		TS_ASSERT_EQUALS(wrong, 0u);
	}

	// QUICKTIME_PUREVOICE_STREAMS: a folder with streams.txt, a name to a line, and for every name
	// <name>.bin, the packet count and the bytes of a packet as two little endian words and then
	// the packets, and <name>_ref.pcm, the samples that the original made of them, little endian.
	// Without the folder the test passes at once.
	void test_the_streams_of_a_folder_decode_to_the_samples_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_PUREVOICE_STREAMS");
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
			if (packets.size() <= 8 || expected.empty())
				continue;

			const uint count = READ_LE_UINT32(packets.data());
			const uint stride = READ_LE_UINT32(packets.data() + 4);
			PureVoiceDecoder decoder;
			const Common::Array<int16> out = decode(decoder, packets.data() + 8, count, stride);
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
