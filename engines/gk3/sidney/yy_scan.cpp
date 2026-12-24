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

#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/sidney/cow.h"
#include "gk3/sidney/sidney_content_node.h"
#include "gk3/sidney/sidney_content_node_image.h"
#include "gk3/sidney/sidney_content_node_list.h"
#include "gk3/sidney/sidney_content_node_p.h"
#include "gk3/sidney/sidney_content_node_text.h"
#include "gk3/sidney/yy_scan.h"

namespace Gk3 {

static const int32 kParagraphNodeHeight = 15;
static const int32 kLineBreakNodeHeight = 0;

static const int32 kLexDeadState = 295;
static const int32 kLexTableLimit = 724;

static const char *const kCommentEndMarker = "-->";
static const char *const kLessThanString = "<";
static const char *const kGreaterThanString = ">";
static const char *const kClosingQuoteText = "\"";
static const char *const kAmpersandString = "&";

static const int32 kLexActions[197] = {
	62, 61, 74, 73, 74, 73, 74, 73, 74, 73, 74, 73, 74, 73, 74, 73, 74, 73, 74, 73,
	74, 63, 73, 74, 73, 74, 73, 74, 61, 74, 62, 74, 62, 73, 74, 62, 74, 63, 74, 63,
	74, 72, 74, 73, 74, 74, 73, 71, 70, 69, 68, 67, 62, 73, 73, 56, 55, 54, 73, 73,
	73, 73, 52, 73, 73, 73, 73, 73, 73, 73, 73, 73, 73, 51, 73, 73, 73, 73, 73, 50,
	73, 73, 73, 73, 73, 49, 73, 73, 73, 73, 48, 47, 46, 45, 44, 43, 73, 73, 73, 73,
	34, 73, 73, 73, 27, 73, 73, 73, 19, 73, 73, 73, 73, 18, 73, 73, 73, 73, 17, 73,
	73, 73, 16, 73, 73, 73, 73, 73, 73, 73, 15, 73, 73, 73, 73, 73, 73, 73, 73, 14,
	73, 10, 58, 73, 73, 73, 7, 60, 73, 9, 57, 73, 73, 73, 6, 59, 73, 73, 73, 73,
	26, 73, 5, 53, 28, 66, 42, 40, 39, 37, 35, 29, 24, 22, 8, 20, 31, 11, 13, 4,
	2, 41, 38, 36, 30, 25, 23, 21, 12, 3, 65, 1, 33, 64, 32, 0, 0
};

static const int32 kLexAcceptIndex[297] = {
	0, 1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 24, 26, 28, 30, 32, 35, 37, 39,
	40, 41, 43, 45, 46, 47, 47, 47, 47, 47, 47, 47, 48, 48, 48, 49, 50, 51, 51, 51,
	52, 53, 54, 55, 55, 55, 55, 55, 55, 55, 55, 56, 56, 56, 57, 57, 57, 57, 57, 58,
	59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78,
	79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 90, 90, 90, 90, 90, 90, 90, 90,
	90, 90, 90, 91, 91, 91, 91, 91, 92, 92, 92, 93, 93, 93, 94, 94, 94, 94, 94, 95,
	95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114,
	115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134,
	135, 136, 137, 138, 139, 140, 141, 143, 144, 145, 146, 148, 149, 151, 152, 153, 154, 156, 157, 158,
	159, 160, 161, 162, 164, 164, 164, 164, 164, 164, 164, 165, 165, 165, 165, 165, 165, 165, 166, 166,
	166, 166, 166, 166, 166, 167, 167, 167, 167, 168, 168, 169, 169, 170, 170, 171, 172, 172, 172, 172,
	173, 173, 174, 174, 175, 175, 175, 176, 176, 177, 177, 177, 178, 179, 179, 179, 179, 179, 179, 179,
	179, 179, 180, 180, 180, 180, 180, 181, 181, 181, 181, 181, 181, 181, 181, 181, 181, 182, 182, 183,
	183, 184, 185, 185, 185, 185, 186, 187, 187, 188, 188, 188, 189, 189, 189, 189, 189, 190, 190, 190,
	190, 190, 191, 191, 191, 192, 192, 193, 193, 193, 193, 194, 195, 195, 195, 196, 0
};

static const int32 kLexStartStates[3] = {
	0, 0, 0
};

static const int32 kLexNext[726] = {
	23, 23, 23, 23, 23, 23, 23, 23, 23, 18, 19, 18, 23, 18, 23, 23, 23, 23, 23, 23,
	23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 23, 11, 23, 21, 23, 23, 23, 20, 22,
	22, 22, 23, 15, 22, 16, 22, 14, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 22, 22,
	1, 14, 14, 23, 23, 8, 5, 12, 22, 22, 10, 22, 22, 22, 22, 22, 9, 22, 22, 22,
	13, 22, 22, 2, 6, 22, 7, 22, 3, 4, 22, 23, 23, 23, 23, 23, 23, 8, 5, 12,
	22, 22, 10, 22, 22, 22, 22, 22, 9, 22, 22, 22, 13, 22, 22, 2, 6, 22, 7, 22,
	3, 4, 22, 23, 23, 23, 23, 23, 24, 24, 24, 43, 63, 24, 24, 24, 40, 40, 40, 40,
	40, 40, 40, 40, 40, 40, 74, 24, 24, 30, 31, 32, 24, 33, 24, 24, 24, 24, 24, 24,
	24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
	80, 30, 31, 32, 34, 33, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24,
	24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 29, 35, 36, 37, 34, 38, 27, 39,
	41, 42, 86, 26, 47, 25, 48, 49, 28, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 44,
	50, 51, 52, 53, 29, 35, 36, 37, 45, 38, 27, 39, 41, 42, 46, 26, 47, 25, 48, 49,
	28, 54, 55, 56, 57, 58, 59, 60, 61, 62, 91, 44, 50, 51, 52, 53, 69, 70, 71, 72,
	45, 65, 68, 73, 75, 76, 46, 77, 67, 78, 79, 81, 82, 54, 55, 56, 57, 58, 59, 60,
	61, 62, 66, 64, 83, 84, 85, 87, 69, 70, 71, 72, 88, 65, 68, 73, 75, 76, 89, 77,
	67, 78, 79, 81, 82, 90, 98, 99, 100, 101, 93, 96, 102, 103, 66, 64, 83, 84, 85, 87,
	94, 97, 104, 105, 88, 106, 95, 107, 92, 108, 89, 108, 109, 110, 111, 112, 113, 90, 98, 99,
	100, 101, 93, 96, 102, 103, 114, 115, 116, 108, 117, 118, 94, 97, 104, 105, 119, 106, 95, 107,
	92, 108, 120, 108, 109, 110, 111, 112, 113, 121, 122, 123, 124, 125, 126, 127, 128, 129, 114, 115,
	116, 130, 117, 118, 131, 132, 133, 134, 119, 135, 136, 137, 138, 139, 120, 140, 141, 142, 143, 144,
	145, 121, 122, 123, 124, 146, 126, 127, 128, 147, 150, 151, 148, 130, 152, 153, 131, 132, 149, 134,
	154, 135, 136, 137, 155, 139, 156, 140, 141, 142, 157, 144, 145, 158, 159, 160, 161, 162, 163, 164,
	166, 167, 150, 151, 148, 168, 152, 153, 169, 170, 149, 172, 154, 173, 174, 175, 176, 179, 156, 180,
	181, 182, 157, 165, 183, 158, 159, 160, 161, 162, 163, 196, 178, 167, 171, 197, 198, 168, 195, 204,
	169, 177, 199, 208, 201, 173, 174, 175, 200, 179, 202, 180, 185, 182, 203, 165, 205, 210, 212, 206,
	207, 209, 211, 213, 178, 214, 171, 215, 216, 217, 194, 187, 218, 177, 199, 189, 201, 184, 188, 219,
	200, 193, 202, 221, 191, 190, 203, 222, 205, 186, 192, 206, 207, 209, 211, 213, 223, 228, 220, 229,
	216, 217, 194, 187, 218, 230, 232, 189, 226, 184, 188, 224, 233, 193, 234, 235, 191, 190, 236, 222,
	237, 186, 192, 238, 239, 225, 240, 241, 227, 242, 220, 229, 243, 244, 245, 246, 231, 230, 256, 257,
	258, 259, 260, 224, 233, 261, 234, 235, 262, 265, 236, 263, 237, 264, 266, 238, 239, 225, 240, 269,
	227, 242, 255, 249, 243, 244, 245, 251, 270, 247, 250, 257, 268, 259, 271, 272, 253, 252, 273, 274,
	262, 248, 254, 263, 275, 264, 276, 279, 277, 267, 280, 269, 281, 282, 255, 249, 283, 284, 290, 251,
	270, 247, 250, 278, 288, 289, 291, 272, 253, 252, 273, 274, 292, 248, 254, 293, 275, 285, 294, 279,
	277, 267, 280, 295, 295, 282, 295, 295, 283, 295, 286, 295, 287, 295, 295, 278, 288, 289, 295, 295,
	295, 295, 295, 295, 292, 295, 295, 293, 295, 285, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 295, 286, 295, 287, 0
};

static const int32 kLexCheck[726] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 22, 22, 22, 42, 62, 22, 22, 22, 17, 17, 17, 17,
	17, 17, 17, 17, 17, 17, 73, 22, 22, 29, 30, 28, 22, 32, 22, 22, 22, 22, 22, 22,
	22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22,
	79, 29, 30, 28, 33, 32, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22,
	22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 20, 27, 26, 25, 33, 37, 20, 38,
	13, 41, 85, 20, 46, 20, 47, 48, 20, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 43,
	49, 45, 51, 52, 20, 27, 26, 25, 43, 37, 20, 38, 13, 41, 43, 20, 46, 20, 47, 48,
	20, 44, 54, 55, 56, 57, 12, 59, 60, 61, 90, 43, 49, 45, 51, 52, 68, 69, 70, 71,
	43, 11, 11, 72, 67, 75, 43, 76, 11, 77, 78, 66, 81, 44, 54, 55, 56, 57, 12, 59,
	60, 61, 11, 11, 82, 83, 84, 65, 68, 69, 70, 71, 87, 11, 11, 72, 67, 75, 88, 76,
	11, 77, 78, 66, 81, 89, 97, 98, 99, 100, 91, 91, 101, 96, 11, 11, 82, 83, 84, 65,
	91, 91, 103, 104, 87, 105, 91, 106, 91, 95, 88, 95, 108, 109, 94, 111, 112, 89, 97, 98,
	99, 100, 91, 91, 101, 96, 93, 114, 115, 95, 116, 117, 91, 91, 103, 104, 92, 105, 91, 106,
	91, 95, 119, 95, 108, 109, 94, 111, 112, 64, 121, 122, 123, 124, 10, 126, 127, 128, 93, 114,
	115, 9, 116, 117, 130, 131, 132, 8, 92, 134, 135, 136, 137, 7, 119, 139, 140, 141, 142, 6,
	144, 64, 121, 122, 123, 145, 10, 126, 127, 146, 149, 150, 5, 9, 151, 152, 130, 131, 5, 8,
	153, 134, 135, 136, 154, 7, 148, 139, 140, 141, 156, 6, 144, 157, 158, 159, 160, 161, 162, 163,
	4, 165, 149, 150, 5, 167, 151, 152, 168, 169, 5, 3, 153, 171, 173, 174, 175, 178, 148, 179,
	180, 177, 156, 4, 182, 157, 158, 159, 160, 161, 162, 195, 2, 165, 3, 196, 194, 167, 1, 203,
	168, 2, 198, 207, 200, 171, 173, 174, 198, 178, 201, 179, 1, 177, 202, 4, 199, 209, 211, 205,
	206, 193, 192, 191, 2, 213, 3, 190, 189, 216, 1, 1, 217, 2, 198, 1, 200, 1, 1, 218,
	198, 1, 201, 188, 1, 1, 202, 220, 199, 1, 1, 205, 206, 193, 192, 191, 222, 227, 188, 225,
	189, 216, 1, 1, 217, 229, 230, 1, 187, 1, 1, 187, 224, 1, 233, 234, 1, 1, 235, 220,
	236, 1, 1, 237, 238, 187, 239, 240, 187, 186, 188, 225, 242, 243, 244, 245, 230, 229, 255, 254,
	257, 253, 259, 187, 224, 252, 233, 234, 251, 264, 235, 262, 236, 263, 250, 237, 238, 187, 239, 267,
	187, 186, 185, 185, 242, 243, 244, 185, 269, 185, 185, 254, 249, 253, 270, 248, 185, 185, 272, 273,
	251, 185, 185, 262, 274, 263, 275, 278, 247, 249, 279, 267, 280, 277, 185, 185, 282, 283, 289, 185,
	269, 185, 185, 247, 287, 288, 286, 248, 185, 185, 272, 273, 285, 185, 185, 292, 274, 184, 293, 278,
	247, 249, 279, -1, -1, 277, -1, -1, 282, -1, 184, -1, 184, -1, -1, 247, 287, 288, -1, -1,
	-1, -1, -1, -1, 285, -1, -1, 292, -1, 184, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
	-1, -1, 184, -1, 184, 0
};

static const int32 kLexDefault[296] = {
	295, 295, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 295, 17, 22, 295, 295, 295,
	295, 295, 295, 295, 22, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	17, 22, 22, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 22,
	22, 22, 22, 295, 22, 22, 22, 22, 22, 22, 22, 22, 22, 22, 295, 22, 22, 22, 22, 22,
	295, 22, 22, 22, 22, 22, 295, 22, 22, 22, 22, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 22, 22, 22, 22, 295, 22, 22, 22, 295, 22, 22, 22, 295, 22, 22, 22, 22, 295, 22,
	22, 22, 22, 295, 22, 22, 22, 295, 22, 22, 22, 22, 22, 22, 22, 295, 22, 22, 22, 22,
	22, 22, 22, 22, 295, 22, 295, 22, 22, 22, 295, 22, 295, 22, 22, 22, 295, 22, 22, 22,
	22, 295, 22, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295,
	295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 295, 0
};

static const int32 kLexBase[296] = {
	0, 465, 419, 410, 399, 367, 350, 337, 331, 328, 329, 216, 187, 141, 725, 725, 181, 88, 725, 725,
	147, 725, 89, 725, 725, 149, 130, 129, 66, 72, 70, 725, 74, 100, 725, 725, 725, 134, 139, 725,
	725, 138, 70, 172, 192, 172, 151, 155, 155, 156, 725, 172, 159, 725, 184, 179, 195, 183, 725, 191,
	189, 187, 71, 725, 316, 231, 208, 201, 197, 195, 210, 210, 201, 85, 725, 205, 222, 222, 221, 119,
	725, 212, 239, 238, 237, 161, 725, 239, 247, 247, 209, 264, 297, 287, 285, 278, 264, 253, 259, 260,
	253, 263, 725, 264, 259, 276, 265, 725, 280, 269, 725, 285, 272, 725, 283, 284, 291, 294, 725, 302,
	725, 322, 307, 320, 332, 725, 328, 327, 336, 725, 326, 330, 345, 725, 336, 332, 336, 351, 725, 342,
	338, 342, 357, 725, 332, 341, 368, 725, 379, 363, 352, 358, 356, 358, 383, 725, 375, 382, 372, 376,
	371, 379, 390, 398, 725, 388, 725, 389, 399, 408, 725, 400, 725, 398, 406, 415, 725, 414, 387, 410,
	419, 725, 423, 725, 608, 557, 516, 506, 481, 449, 465, 447, 446, 448, 464, 446, 450, 725, 430, 434,
	439, 433, 445, 438, 725, 450, 450, 442, 725, 455, 725, 456, 725, 463, 725, 725, 451, 448, 507, 725,
	476, 725, 524, 725, 505, 491, 725, 495, 725, 476, 534, 725, 725, 499, 504, 496, 501, 498, 506, 518,
	555, 725, 508, 517, 525, 533, 725, 579, 562, 570, 552, 529, 543, 525, 523, 536, 725, 538, 725, 540,
	725, 725, 533, 529, 547, 725, 725, 551, 725, 539, 572, 725, 554, 563, 575, 584, 725, 588, 570, 574,
	590, 725, 588, 595, 725, 607, 604, 587, 589, 596, 725, 725, 607, 616, 725, 725
};

YyScan::YyScan(int32 size) : _inputHandle(0), _bufferSize(size), _yytext(nullptr), _stateStack(nullptr), _pushbackCount(0), _startCondition(0), _ownsBuffers(true), _lineNumber(1), _previousChar(10), _tokenPos(0), _savedChar(0), _lval(0), _dbcsFlag(false), _dbcsSplit(false) {
	_yytext = new char[size + 1];
	_stateStack = new int32[size + 1];
}

YyScan::YyScan(int32 size, char *text, int unused, int32 *states) : _inputHandle(0), _bufferSize(size), _yytext(text), _stateStack(states), _pushbackCount(0), _startCondition(0), _ownsBuffers(false), _lineNumber(1), _previousChar(10), _tokenPos(0), _savedChar(0), _lval(0), _dbcsFlag(false), _dbcsSplit(false) {
	if (size < 20 || !text || !states) {
		yyError("Bad space for scanner!");
		error("YyScan::YyScan(): Bad space for scanner!");
	}
}

YyScan::~YyScan() {
	if (_ownsBuffers) {
		delete[] _yytext;
		delete[] _stateStack;
	}

	for (uint32 i = 0; i < _tokenStrings.size(); i++)
		free(_tokenStrings[i]);
}

char *YyScan::copyTokenString(const char *text) {
	char *copy = scumm_strdup(text);

	_tokenStrings.push_back(copy);
	return copy;
}

int YyScan::yyInput() {
	byte character = 0;
	bool success = g_engine->getFileMgr()->read(_inputHandle, &character, 1, 1);

	if (g_engine->isChineseBuild()) {
		_dbcsFlag = character > 0xA0;
		_dbcsSplit = false;
	}

	if (success)
		return character;

	return -1;
}

void YyScan::terminateToken() {
	_savedChar = _yytext[_tokenPos];

	if (_dbcsFlag) {
		_yytext[1] = 0;
		_dbcsSplit = true;
	} else {
		_yytext[_tokenPos] = 0;
	}
}

int YyScan::yyWrap() {
	return 1;
}

int YyScan::yyOutput(int character) {
	warning("YyScan::yyOutput(): the character %d has no output stream", character);
	return character;
}

void YyScan::yyFatal(const char *message) {
	yyError("%s", message);
	error("YyScan::yyFatal(): %s", message);
}

int YyScan::yyEcho() {
	warning("YyScan::yyEcho(): the text '%s' has no output stream", _yytext);
	return 0;
}

void YyScan::yyError(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String message = Common::String::vformat(format, arguments);

	va_end(arguments);

	if (_lineNumber)
		warning("YyScan::yyError(): %d: %s", _lineNumber, message.c_str());
	else
		warning("YyScan::yyError(): %s", message.c_str());
}

int YyScan::yyLex() {
	int32 endOfInput = 0;
	int32 tokenPos = _tokenPos;

	_yytext[tokenPos] = _savedChar;

	do {
		for (;;) {
			_tokenPos = tokenPos;

			if (tokenPos > 0) {
				_previousChar = _yytext[tokenPos - 1];

				do {
					--tokenPos;

					if (_yytext[tokenPos] == 10)
						++_lineNumber;
				} while (tokenPos > 0);
			}

			int32 consumed = _tokenPos;

			_pushbackCount -= consumed;

			if (_pushbackCount > 0)
				memmove(_yytext, &_yytext[consumed], _pushbackCount);

			tokenPos = 0;

			int32 state = kLexStartStates[_startCondition + (_previousChar == 10)];

			_stateStack[0] = state;

			int32 stage = 0;

			while (stage == 0) {
				if (tokenPos >= _bufferSize)
					yyFatal("Token buffer overflow");

				int32 character;

				if (tokenPos >= _pushbackCount) {
					character = -1;

					if (!endOfInput)
						character = yyInput();

					if (character == -1) {
						if (tokenPos) {
							endOfInput = 1;
							stage = 1;
						} else {
							stage = 3;
						}

						break;
					}

					_pushbackCount = tokenPos + 1;
					_yytext[tokenPos] = character;
				} else {
					character = (byte)_yytext[tokenPos];
				}

				for (;;) {
					int32 index = character + kLexBase[state];

					if (index <= kLexTableLimit && kLexCheck[index] == state) {
						state = kLexNext[index];
						break;
					}

					if (state == kLexDeadState)
						break;

					state = kLexDefault[state];
				}

				_stateStack[++tokenPos] = state;

				if (state == kLexDeadState)
					stage = 2;
				else if (kLexBase[state] > kLexTableLimit && kLexDefault[state] == kLexDeadState)
					stage = 1;
			}

			if (stage == 3)
				break;

			if (stage == 1 && state != kLexDeadState)
				++tokenPos;

			bool restart = false;
			int32 length = tokenPos - 1;

			if (length > 0) {
				int32 position = length;

				do {
					int32 acceptState = _stateStack[position];
					int32 actionIndex = kLexAcceptIndex[acceptState];

					if (actionIndex < kLexAcceptIndex[acceptState + 1]) {
						_tokenPos = position;
						terminateToken();

						int32 rule = kLexActions[actionIndex] & 0x1FF;

						if (_dbcsFlag && rule != 72 && rule != 73)
							rule = 73;

						switch (rule) {
						case 0:
							return 260;
						case 1:
							return 261;
						case 2:
							return 262;
						case 3:
							return 263;
						case 4:
							return 264;
						case 5:
						case 0x35:
							return 267;
						case 6:
						case 0x3B:
							return 273;
						case 7:
						case 0x3C:
							return 274;
						case 8:
							return 265;
						case 9:
						case 0x39:
							return 271;
						case 0xA:
						case 0x3A:
							return 272;
						case 0xB:
							return 275;
						case 0xC:
							return 276;
						case 0xD:
							return 302;
						case 0xE:
							return 303;
						case 0xF:
							return 304;
						case 0x10:
							return 305;
						case 0x11:
							return 307;
						case 0x12:
							return 306;
						case 0x13:
							return 314;
						case 0x14:
							return 277;
						case 0x15:
							return 278;
						case 0x16:
							return 279;
						case 0x17:
							return 280;
						case 0x18:
							return 281;
						case 0x19:
							return 282;
						case 0x1A:
							return 284;
						case 0x1B:
							return 283;
						case 0x1C:
							return 285;
						case 0x1D:
							return 286;
						case 0x1E:
							return 287;
						case 0x1F:
							return 288;
						case 0x20:
							return 289;
						case 0x21:
							return 313;
						case 0x22:
							return 315;
						case 0x23:
							return 309;
						case 0x24:
							return 310;
						case 0x25:
							return 311;
						case 0x26:
							return 312;
						case 0x27:
							return 308;
						case 0x28:
							return 290;
						case 0x29:
							return 291;
						case 0x2A:
							return 292;
						case 0x2B:
							return 293;
						case 0x2C:
							return 294;
						case 0x2D:
							return 296;
						case 0x2E:
							return 295;
						case 0x2F:
							return 297;
						case 0x30:
							return 298;
						case 0x31:
							return 299;
						case 0x32:
							return 300;
						case 0x33:
							return 301;
						case 0x34:
							return 266;
						case 0x36:
							return 268;
						case 0x37:
							return 269;
						case 0x38:
							return 270;
						case 0x3D:
						case 0x4A:
							return (int8)_yytext[0];
						case 0x3E: {
							const char *digits = _yytext;
							int32 sign = 1;
							int32 value = 0;

							while (*digits == ' ' || (*digits >= 9 && *digits <= 13))
								digits++;

							if (*digits == '-') {
								sign = -1;
								digits++;
							} else if (*digits == '+') {
								digits++;
							}

							while (*digits >= '0' && *digits <= '9') {
								value = value * 10 + (*digits - '0');
								digits++;
							}

							_lval = sign * value;
							return 257;
						}
						case 0x42:
							yySkipUntil(kCommentEndMarker);
							break;
						case 0x44:
							_lval = (intptr)kLessThanString;
							return 258;
						case 0x45:
							_lval = (intptr)kGreaterThanString;
							return 258;
						case 0x46:
							_lval = (intptr)kClosingQuoteText;
							return 258;
						case 0x47:
							_lval = (intptr)kAmpersandString;
							return 258;
						case 0x48: {
							char buffer[512];
							Common::String joined;
							bool overflowed = false;
							int32 count = 1;
							char *write = &buffer[1];

							buffer[0] = '"';
							buffer[511] = 0;

							for (;;) {
								int stringChar = yyReadStringChar('"', 23644);

								if (stringChar < 0)
									break;

								bool hasRoom = count < 0x1FE;

								*write = stringChar;

								if (hasRoom) {
									++write;
									++count;
								} else {
									joined += buffer;
									write = buffer;
									count = 1;
									overflowed = true;
								}
							}

							write[1] = 0;
							*write = '"';

							if (!overflowed) {
								_lval = (intptr)copyTokenString(buffer);
								return 259;
							}

							joined += buffer;
							_lval = (intptr)copyTokenString(joined.c_str());
							return 258;
						}
						case 0x49: {
							char buffer[512];
							Common::String joined;
							int32 count = 1;
							char *write = buffer;
							Cow *parser = g_engine->getSidneyContentParser();

							buffer[0] = 0;
							buffer[511] = 0;
							joined += _yytext;

							for (;;) {
								int textChar = -1;

								if (parser)
									textChar = parser->readTextChar();
								else
									warning("YyScan::yyLex(): there is no content parser");

								if (textChar < 0)
									break;

								bool hasRoom = count < 0x1FF;

								*write = textChar;

								if (hasRoom) {
									++write;
									++count;
								} else {
									if (_dbcsFlag) {
										if (!_dbcsSplit)
											joined += buffer[0];
									} else {
										joined += buffer;
									}

									write = buffer;
									count = 1;
								}
							}

							*write = 0;
							yyUnput(60);

							if (buffer[0])
								joined += buffer;

							_lval = (intptr)copyTokenString(joined.c_str());
							return 258;
						}
						default:
							break;
						}

						_yytext[_tokenPos] = _savedChar;
						tokenPos = _tokenPos;
						restart = true;

						break;
					}

					--position;
				} while (position > 0);
			}

			if (restart)
				continue;

			tokenPos = 1;
			yyOutput(_yytext[0]);
		}

		endOfInput = 0;
	} while (!yyWrap());

	return 0;
}

int YyScan::yyReset() {
	_previousChar = 10;
	_startCondition = 0;
	_pushbackCount = 0;
	_tokenPos = 0;
	_lineNumber = 1;
	return 0;
}

int YyScan::yyReadChar() {
	int32 pushbackCount = _pushbackCount;
	int32 tokenPos = _tokenPos;
	int result;

	if (pushbackCount <= tokenPos) {
		result = yyInput();
	} else {
		--pushbackCount;
		_pushbackCount = pushbackCount;
		memmove(&_yytext[tokenPos], &_yytext[tokenPos + 1], pushbackCount - tokenPos);
		result = (byte)_savedChar;
		terminateToken();
	}

	_previousChar = result;

	if (result == 10)
		++_lineNumber;

	return result;
}

int YyScan::yyUnput(int character) {
	if (_pushbackCount < _bufferSize) {
		if (_pushbackCount > _tokenPos) {
			_yytext[_tokenPos] = _savedChar;
			memmove(&_yytext[_tokenPos + 1], &_yytext[_tokenPos], _pushbackCount - _tokenPos);
			_yytext[_tokenPos] = 0;
		}

		++_pushbackCount;
		_savedChar = character;

		if (character == 10)
			--_lineNumber;
	} else {
		yyFatal("Push-back buffer overflow");
	}

	return character;
}

void YyScan::yySkipUntil(const char *terminator) {
	const char *match = terminator;

	if (!*terminator)
		return;

	for (;;) {
		int character = yyReadChar();

		if (character == -1)
			break;

		char expected = *match++;

		if (character != expected) {
			match = terminator;

			if (character == *terminator)
				match = terminator + 1;
		}

		if (!*match)
			return;
	}

	yyError("end of file in comment");
}

int YyScan::yyReadStringChar(int endChar, int escapeChar) {
	int result;

	for (;;) {
		result = yyReadChar();

		int character = result;

		if (result == endChar)
			return -1;

		if (result <= 0 || result == 10) {
			yyError("unterminated string");
			yyUnput(character);
			return -1;
		}

		if (result != escapeChar)
			return result;

		result = yyReadChar();

		if (result > 98)
			break;

		if (result == 98)
			return 8;

		if (result == 10)
			continue;

		if (result < 48)
			return result;

		if (result > 55) {
			if (result == 63)
				return 63;

			if (result == 97)
				return 7;

			return result;
		}

		int value = result - 48;
		int digitCount = 1;

		for (;;) {
			int digit = yyReadChar();

			character = digit;

			if (digit < 48 || digit > 55 || digitCount > 3)
				break;

			value = digit + 8 * value - 48;
			digitCount++;
		}

		yyUnput(character);
		return value;
	}

	switch (result) {
	case 'f':
		return 12;
	case 'n':
		return 10;
	case 'r':
		return 13;
	case 't':
		return 9;
	case 'v':
		return 11;
	default:
		break;
	}

	if (result != 120)
		return result;

	int value = 0;
	int digitCount = 1;
	int digit;

	for (;;) {
		digit = yyReadChar();

		if (digit >= 48 && digit <= 57) {
			digit -= 48;
		} else if (digit >= 97 && digit <= 102) {
			digit -= 87;
		} else if (digit >= 65 && digit <= 70) {
			digit -= 55;
		} else {
			break;
		}

		value = digit + 16 * value;

		if (++digitCount > 3)
			break;
	}

	yyUnput(digit);

	if (digitCount == 1)
		return 120;

	return value;
}

Cow::Cow() : YyScan(100), _currentNode(nullptr), _italic(false), _bold(false), _underline(false), _fontSize(0) {
	_fontStack.push_back("f_times");
	_linkStack.push_back("");
}

Cow::~Cow() {
}

void Cow::yyError(const char *message, ...) {
	if (Gk3Engine::isDeveloperMode())
		warning("Syntax not Handled.");
}

StdDeque<SidneyContentNode *> *Cow::finishNodes() {
	if (_currentNode) {
		_nodes.push_back(_currentNode);
		_currentNode = nullptr;
	}

	return &_nodes;
}

void Cow::reset() {
	while (_nodes.size())
		_nodes.pop_back();

	while (_fontStack.size() > 1)
		_fontStack.pop_back();

	delete _currentNode;
	_currentNode = nullptr;
	_bold = false;
	_italic = false;
}

void Cow::setTitle(const Common::String &title) {
	if (Gk3Engine::isDeveloperMode())
		warning("Title string: %s", title.c_str());
}

void Cow::setBodyColor(int kind, int color) {
	if (kind == 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Background color change to %d.", color);
	}
}

void Cow::setBodyBackground(int kind, const Common::String &name) {
	if (Gk3Engine::isDeveloperMode())
		warning("Background change picture to %s.", name.c_str());
}

void Cow::finishBody() {
	if (Gk3Engine::isDeveloperMode())
		warning("Background finished. Process it now.");
}

void Cow::setFontSize(int size) {
	if (Gk3Engine::isDeveloperMode())
		warning("Font change to %d.", size);
}

void Cow::endFont() {
	if (Gk3Engine::isDeveloperMode())
		warning("End last font, go to default.");

	if (_fontStack.size() > 1)
		_fontStack.pop_back();
}

void Cow::addText(const Common::String &text) {
	if (Gk3Engine::isDeveloperMode())
		warning("Text Added.");

	Common::String source = text;
	uint32 position = 0;

	while (true) {
		uint32 found = source.find(' ', position);

		if (found == Common::String::npos)
			found = source.find('\t', position);

		if (found == Common::String::npos)
			found = source.find('\r', position);

		if (found == Common::String::npos)
			found = source.find('\n', position);

		if (found == Common::String::npos)
			break;

		position = found;

		if (found != source.size()) {
			do {
				if (!Common::isSpace(source[position]))
					break;

				position++;
			} while (source.size() != position);
		}

		source.replace(found, position - found, " ");
	}

	SidneyContentNodeText *textNode;

	if (_currentNode && (_currentNode->getNodeType() == 0 || _currentNode->getNodeType() == 2)) {
		textNode = static_cast<SidneyContentNodeText *>(_currentNode);
	} else {
		if (_currentNode)
			_nodes.push_back(_currentNode);

		textNode = new SidneyContentNodeText();
		_currentNode = textNode;
	}

	Font *font = g_engine->getFontMgr()->getFont(buildFontName(_fontStack.back()).c_str());

	textNode->addText(source, font, _linkStack.back(), _bold, _italic);
}

void Cow::addNumber(int value) {
	if (Gk3Engine::isDeveloperMode())
		warning("Number as text to add: %d.", value);

	addText(Common::String::format("%d", value));
}

void Cow::setList(bool begin, bool ordered) {
	if (ordered) {
		if (begin) {
			if (Gk3Engine::isDeveloperMode())
				warning("Ordered List started.");
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Ordered List finished.");
		}
	} else if (begin) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unordered List started.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Unordered List finished.");
	}

	if (!begin) {
		if (_currentNode)
			_nodes.push_back(_currentNode);

		_currentNode = nullptr;
	}
}

void Cow::addListItem() {
	if (Gk3Engine::isDeveloperMode())
		warning("Next list item being processed.");

	if (_currentNode)
		_nodes.push_back(_currentNode);

	_currentNode = new SidneyContentNodeList();
}

void Cow::addImage(const Common::String &name) {
	if (Gk3Engine::isDeveloperMode())
		warning("Add picture: %s.", name.c_str());

	Common::String spriteName;

	if (name.empty())
		warning("Cow::addImage(): the image name is empty");
	else if (name.size() > 1)
		spriteName = Common::String(name.c_str() + 1, name.size() - 2);

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeImage *imageNode = new SidneyContentNodeImage();

	_currentNode = imageNode;
	imageNode->setSprite(spriteName);
}

void Cow::modifyImageAlignment(int alignment, bool done) {
	if (Gk3Engine::isDeveloperMode())
		warning("Modify picture alignment, enum: %d , Done? %d.", alignment, done);
}

void Cow::modifyImageValue(int kind, int value, bool done) {
	if (Gk3Engine::isDeveloperMode())
		warning("Modify picture with alignment: %d, Done? %d.", kind, done);
}

void Cow::setFont(const Common::String &fontName) {
	if (Gk3Engine::isDeveloperMode())
		warning("Font change to %s.", fontName.c_str());

	Common::String name;

	if (fontName.empty())
		warning("Cow::setFont(): the font name is empty");
	else if (fontName.size() > 1)
		name = Common::String(fontName.c_str() + 1, fontName.size() - 2);

	if (g_engine->getFontMgr()->getFont(name.c_str()))
		_fontStack.push_back(name);
}

void Cow::setBold(bool on) {
	if (on) {
		if (Gk3Engine::isDeveloperMode())
			warning("setting font to bold.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("clearing font from bold.");
	}

	_bold = on;
}

void Cow::setItalic(bool on) {
	if (on) {
		if (Gk3Engine::isDeveloperMode())
			warning("setting font to italic.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("clearing font from italic.");
	}

	_italic = on;
}

void Cow::setParagraph(bool begin, int alignment) {
	if (alignment) {
		switch (alignment) {
		case 1:
			if (Gk3Engine::isDeveloperMode())
				warning("Paragraph started aligned to the left.");

			break;
		case 2:
			if (Gk3Engine::isDeveloperMode())
				warning("Paragraph started aligned to the right.");

			break;
		case 3:
			if (Gk3Engine::isDeveloperMode())
				warning("Paragraph started aligned to center.");

			break;
		default:
			break;
		}
	} else if (begin) {
		if (Gk3Engine::isDeveloperMode())
			warning("Paragraph started.");
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Paragraph ending.");
	}

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeP *paragraphNode = new SidneyContentNodeP();

	paragraphNode->setHeight(kParagraphNodeHeight);
	_currentNode = paragraphNode;
}

void Cow::addLineBreak() {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a line break.");

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeP *lineBreakNode = new SidneyContentNodeP();

	lineBreakNode->setHeight(kLineBreakNodeHeight);
	_currentNode = lineBreakNode;
}

void Cow::addHorizontalRule(int alignment, int width) {
	if (alignment) {
		switch (alignment) {
		case 1:
			if (width) {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line left with width %d.", width);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line left.");
			}

			break;
		case 2:
			if (width) {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line right with width %d.", width);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line right.");
			}

			break;
		case 3:
			if (width) {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line center with width %d.", width);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Horiz. Line center.");
			}

			break;
		default:
			break;
		}
	} else if (width) {
		if (Gk3Engine::isDeveloperMode())
			warning("Horiz. Line no alignment with width %d.", width);
	} else {
		if (Gk3Engine::isDeveloperMode())
			warning("Horiz. Line no alignment, no width.");
	}

	if (_currentNode)
		_nodes.push_back(_currentNode);

	SidneyContentNodeImage *imageNode = new SidneyContentNodeImage();

	imageNode->setSprite("horizontalrule");
	_currentNode = imageNode;
}

void Cow::startLink(const Common::String &link) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a link: %s.", link.c_str());

	Common::String target;

	if (link.empty())
		warning("Cow::startLink(): the link is empty");
	else if (link.size() > 1)
		target = Common::String(link.c_str() + 1, link.size() - 2);

	_linkStack.push_back(target);
}

void Cow::addLinkToNumber(const Common::String &link, int number) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a link: %s to the integer %d.", link.c_str(), number);
}

void Cow::endLink() {
	if (_linkStack.size() > 1)
		_linkStack.pop_back();
}

void Cow::addNameLink(const Common::String &name) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a name link: %s.", name.c_str());
}

void Cow::addVariable(const Common::String &name, const Common::String &value) {
	if (Gk3Engine::isDeveloperMode())
		warning("Adding a variable: %s with value: %s.", name.c_str(), value.c_str());
}

Common::String Cow::buildFontName(Common::String baseName) {
	if (_italic)
		baseName += "_i";

	if (_bold)
		baseName += "_b";

	if (_linkStack.size() > 1)
		baseName += "_l";
	else if (_underline)
		baseName += "_u";

	if (_fontSize > 0) {
		baseName += Common::String::format("%d", _fontSize);
		baseName += "_2";
	}

	return baseName;
}

int Cow::readTextChar() {
	int character = yyReadChar();

	if (character == 60)
		return -1;

	if (character <= 0) {
		yyError("unterminated string");
		yyUnput(character);
		return -1;
	}

	if (character <= 10) {
		character = yyReadChar();

		if (character == 60)
			return -1;
	}

	if (character != 92)
		return character;

	int result = yyReadChar();

	if (result <= 102) {
		if (result == 102)
			return 12;

		if (result < 48)
			return result;

		if (result > 55) {
			switch (result) {
			case '?':
				return 63;
			case 'a':
				return 7;
			case 'b':
				return 8;
			default:
				break;
			}

			return result;
		}

		int value = result - 48;
		int next;

		for (int digits = 1;; digits++) {
			next = yyReadChar();

			if (next < 48 || next > 55 || digits > 3)
				break;

			value = next + 8 * value - 48;
		}

		yyUnput(next);
		return value;
	}

	switch (result) {
	case 'n':
		return 10;
	case 'r':
		return 13;
	case 't':
		return 9;
	case 'v':
		return 11;
	default:
		break;
	}

	if (result != 120)
		return result;

	int value = 0;
	int count = 1;
	int digit;

	while (true) {
		digit = yyReadChar();

		if (digit >= 48 && digit <= 57)
			digit -= 48;
		else if (digit >= 97 && digit <= 102)
			digit -= 87;
		else if (digit >= 65 && digit <= 70)
			digit -= 55;
		else
			break;

		value = digit + 16 * value;
		count++;

		if (count > 3)
			break;
	}

	yyUnput(digit);

	if (count == 1)
		return 120;

	return value;
}

} // End of namespace Gk3
