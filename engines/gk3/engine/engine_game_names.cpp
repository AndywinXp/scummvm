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

#include "gk3/gk3.h"

namespace Gk3 {

static const char *const kTimeblockNames[18] = {
	"No_Time", "Day1_10a", "Day1_12p", "Day1_2p", "Day1_4p", "Day1_6p", "Day2_7a", "Day2_10a", "Day2_12p",
	"Day2_2p", "Day2_5p", "Day2_2a", "Day3_7a", "Day3_10a", "Day3_12p", "Day3_3p", "Day3_6p", "Day3_9p"
};

static const char *const kLocationNames[85] = {
	"No_Location", "Abbes_Office", "Balconies", "Buchellis_Bathroom", "Buchelli_Hiding_Place",
	"Buchelli_Hiding_Place_Parking_Lot", "Buchellis_Room", "Buthanes_Bathoom", "Buthanes_Room", "C_Blanch_Bottom",
	"C_De_Blanchfort", "C_De_Serras_Attic", "C_De_Serras_Barn", "C_De_Serras_Basement", "C_De_Serras_Courtyard",
	"C_De_Serras_EXT", "C_De_Serras_Garage", "C_De_Serras_Library", "C_De_Serras_Winepress", "Couiza_EXT",
	"Couiza_INT", "Coume_Sourde", "Coume_Sourde_Parking_Lot", "Dumb_Waiter_1", "Dumb_Waiter_2", "Emilios_Bathroom",
	"Emilios_Room", "Hotel_Dining_Room", "Hotel_Exterior", "Hotel_Gabes_Bathroom", "Hotel_Gabes_Room", "Hotel_Hall",
	"Hotel_Kitchen", "Hotel_Lobby", "Hotel_Phone_Room", "Howards_Bathroom", "Howards_Room", "Larrys_House_EXT",
	"Larrys_Manuscript_Place", "Larrys_Study", "LErmitage", "LErmitage_Parking_Lot", "LFauteuil_Across_Road",
	"LFauteuil_du_Diable", "LFauteuil_Parking", "LHomme_Mort", "LHomme_Mort_Parking_Lot", "Map", "Moped_Courtyard",
	"Moselys_Room", "Mount_Cardou_Site", "Museum_Lower", "Museum_Upper", "NE_Arm_Hexagram",
	"Parking_Lot_Blanch_Cardou", "Poussins_Tomb", "Rennes_le_Bains_Bar", "Rennes_le_Bains_EXT", "RLC_Cemetary",
	"RLC_Church", "RLC_Street_2", "RLC_Street_3", "RLC_Street_4", "Roque_Negre", "Supply_Closet", "SW_Arm_Hexagram",
	"Temple_Circle_Chamber", "Temple_Hexagram", "Temple_Hexagram_Prechamber", "Temple_Holy_of_Holies",
	"Temple_Porch", "Temple_Square", "Temple_Veil_Chamber", "Temporary_Location", "Tour_Magdala_Bottom",
	"Tour_Magdala_EXT", "Tour_Magdala_Stairs", "Tour_Magdala_Top", "Valley_Roads", "Villa_Bethania_INT",
	"Wilkes_Bathroom", "Wilkes_Dead_Place", "Wilkes_Room", "Woods_Site", "Woods_Site_Parking"
};

static const char *const kCreationModeNames[5] = {
	"default", "dynamic", "placement", "core", "ghost"
};

const char *Gk3Engine::timeblockToName(int timeblock) {
	return lookupName(kTimeblockNames, 18, timeblockToIndex(timeblock), "timeblockToName");
}

const char *Gk3Engine::locationToName(int location) {
	return lookupName(kLocationNames, 85, locationToIndex(location), "locationToName");
}

const char *Gk3Engine::getCreationModeName(int mode) {
	return lookupName(kCreationModeNames, 5, mode, "getCreationModeName");
}

} // End of namespace Gk3
