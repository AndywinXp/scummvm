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

#include "common/textconsole.h"

#include "gk3/gk3.h"

namespace Gk3 {

static const int kInvItemTableCount = 142;

static const int kInvItemNouns[kInvItemTableCount] = {
	0, 5, 11, 102, 119, 123, 124, 126, 137, 138,
	169, 171, 172, 173, 176, 184, 193, 196, 243, 244,
	245, 246, 267, 268, 269, 270, 271, 272, 288, 313,
	402, 407, 417, 418, 419, 448, 449, 450, 451, 452,
	460, 461, 506, 518, 522, 527, 530, 531, 532, 533,
	534, 535, 536, 537, 539, 540, 542, 583, 597, 599,
	616, 617, 627, 628, 629, 635, 636, 637, 638, 639,
	668, 679, 713, 718, 756, 765, 775, 781, 790, 798,
	804, 808, 809, 811, 818, 819, 820, 821, 822, 823,
	824, 825, 826, 827, 828, 829, 830, 831, 832, 833,
	834, 835, 836, 837, 859, 907, 908, 933, 943, 946,
	952, 963, 964, 1029, 1030, 1031, 1033, 1034, 1035, 1071,
	1078, 1096, 1131, 1156, 1166, 1170, 1186, 1187, 1237, 1253,
	1254, 1255, 1256, 1257, 1258, 1291, 1310, 1311, 1312, 1314,
	1316, 1317
};

static const int kInvItemVerbs[kInvItemTableCount] = {
	0, 1, 2, 5, 6, 7, 8, 9, 10, 11,
	13, 14, 15, 16, 17, 18, 20, 21, 22, 23,
	24, 25, 32, 33, 34, 35, 36, 37, 41, 42,
	48, 50, 54, 55, 56, 64, 65, 66, 67, 68,
	69, 69, 72, 73, 74, 77, 80, 81, 82, 84,
	85, 86, 87, 88, 89, 90, 91, 94, 95, 96,
	98, 99, 100, 101, 102, 103, 104, 105, 106, 107,
	115, 116, 119, 120, 128, 129, 131, 132, 133, 135,
	137, 138, 139, 140, 142, 143, 144, 145, 146, 147,
	148, 149, 150, 151, 152, 153, 154, 155, 156, 157,
	158, 159, 160, 161, 163, 167, 168, 172, 175, 176,
	180, 184, 185, 191, 192, 193, 194, 195, 196, 201,
	203, 206, 209, 210, 301, 304, 306, 307, 314, 322,
	323, 324, 325, 326, 327, 335, 337, 338, 339, 340,
	341, 342
};

int Gk3Engine::getInvItemNoun(int item, int *noun) {
	int index = invItemToTableIndex(item);

	if (index < 0 || index >= kInvItemTableCount) {
		warning("Gk3Engine::getInvItemNoun(): item %d is outside the table", item);
		*noun = 0;
		return 0;
	}

	*noun = kInvItemNouns[index];
	return *noun;
}

int Gk3Engine::getInvItemVerb(int item, int *verb) {
	int index = invItemToTableIndex(item);

	if (index < 0 || index >= kInvItemTableCount) {
		warning("Gk3Engine::getInvItemVerb(): item %d is outside the table", item);
		*verb = 0;
		return 0;
	}

	*verb = kInvItemVerbs[index];
	return *verb;
}

} // End of namespace Gk3
