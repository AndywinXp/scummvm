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

static const char *const kTimeblockCodes[18] = {
	"", "110a", "112p", "102p", "104p", "106p", "207a", "210a", "212p", "202p", "205p", "202a", "307a", "310a",
	"312p", "303p", "306p", "309p"
};

static const char *const kLocationCodes[85] = {
	"non", "off", "bal", "b21", "bmb", "pl3", "r21", "b29", "r29", "cdb", "cd1", "cs3", "cs8", "cs5", "cse",
	"pl6", "gri", "cs2", "cs6", "tr1", "tr2", "csd", "pl2", "du1", "du2", "b27", "r27", "din", "rc1", "b25",
	"r25", "hal", "kit", "lby", "pho", "b31", "r31", "lhe", "lmb", "lhi", "ler", "pl4", "vg1", "arm", "vgr",
	"lhm", "pl1", "map", "mop", "r33", "mcf", "ms2", "ms3", "mcb", "plo", "pou", "rl2", "rl1", "cem", "chu",
	"rc2", "rc3", "rc4", "roq", "clo", "bec", "te3", "te4", "t4a", "te6", "te1", "te2", "te5", "xxx", "ma1",
	"mag", "ma2", "ma3", "vr1", "bet", "b23", "wdb", "r23", "wod", "pl5"
};

static const char *const kIntVarNames[48] = {
	"Unknown", "MoselyOnCandyPath102p", "TwoMenState", "MaidCleaningPath210a", "MaidCaught210a",
	"MontreauxPathUpStairs212p", "FiveMinTimer202p", "WhereIsCharacter", "Te3Pend", "LSRState", "Te3ScaleState",
	"SidScanner", "SidAnalyzed", "HandshakeSteps", "HandshakeStep1", "HandshakeStep2", "HandshakeStep3",
	"HandshakeStep4", "HandshakeStep5", "DonutQuest1", "DonutQuest2", "DonutQuest3", "DonutQuest4",
	"DonutCurrentQuestion", "Donut", "Te1SwordCount", "Te1TileRow", "Te1TileColumn", "Te1GabeRow",
	"Te1GabeColumn", "Te1MoveType", "Te1MoveCode", "Te1TileState", "Cs2Head1", "Cs2Head2", "Cs2Head3",
	"Cs2Head4", "Cs2Head5", "InitHeads", "Following", "MoselyLocation", "ValidToTape", "BikeLocation",
	"DirtyGlassPrint", "numPrintsCard", "EnterLer307a", "EmilioPath", "TwoMenCar"
};

static const char *const kFlagNames[187] = {
	"Unknown", "EmilioLeaving", "GraceListening", "SeenButhaneDig307a", "StepLeftMirror", "MoselyDlgComplete",
	"FingerPrint", "TalkedToButhane", "IntroWilkes24", "WilkesLer", "TalkButh106p", "R33Sneak",
	"EmilioUpStairs", "EmilioInLbyForScott", "StartEmilioToCem", "Te3GabeAtAltar", "Te3FirstPendGrab",
	"Te3FirstPendDrop", "MaidCartInWay", "StaircaseOpen", "ChatMosAboutButhane", "OverhearEgyptian",
	"GoToEstelle", "KnockMosTour", "TalkedMosLHM202a", "KnowTiltedSquare", "InPhoneConversation",
	"MaidJeanLeavingR23", "MaidLetIntoWilkes", "End307a", "PickedUpMasking", "bridgescene", "LHETurning",
	"FiveMinTimerPhone", "CaughtByMontreaux", "BuchelliLeavingChurch", "InConversation",
	"InConversationAboutWilkes", "JeanWalkingStairs", "Te6ClickedOnFloor", "Te6GabeWalk", "Te6Talisman",
	"Te6DemonWalk", "Te6Topics", "Te6ClickedOnSARCOPHAGUS", "PlayerKnowsAll", "ToldGraceDugManu", "112pMidTB",
	"106pMidTB", "UsingScanner", "solomon_dlg", "magi_dlg", "soul_dlg", "templefloorplan_dlg", "GotClueNote1",
	"GotClueNote2", "GotClueNote3", "GotClueNote4", "UseCoordBEC", "UseCoordMCF", "UseCoordLER",
	"SeenEmilioMop", "SeenBuchelliMop", "SeenLadyHMop", "SeenMoselyMop", "SeenLHRoomSwitch",
	"KnowEmiliosMuslim", "ShownMoseHandshake", "SeenRegister", "R25DoorUnlocked", "HalLbyLeft", "RC1RC2Left",
	"Vampire", "RA", "Asmodeus", "Quaternity", "StMichael", "Pythagoras", "Chessboard", "Duality", "Solomon",
	"StVincent", "SolomonTemple", "Soul", "Hexagram", "Seal", "AlchemyTiltedSquare", "TempleFloorplan",
	"Chessboard_dlg", "AlchemySquaringCircle_dlg", "AlchemyTiltedSquare_dlg", "OsirisEntry_dlg",
	"StVincentEncycl_dlg", "Aquarius", "Pisces", "Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo", "Libra",
	"Scorpio", "Ophiuchus", "Sagittarius", "Capricorn", "Egg", "PlacedSunriseLine", "LockedCircle",
	"SizedSquare", "PlacedMeridianLine", "LockedSquare", "PlacedGrid", "PlacedTombLine", "PlacedWalls",
	"LockedHexagram", "PlacedTempleDivisions", "MarkedTheSite", "PlacedSerpent", "ArcadiaComplete",
	"ArcadiaTranslated", "StartArcadiaAnagram", "AnalyzedGeomParchment1", "AnalyzedGeomParchment2",
	"AnalyzedGeomPainting1", "AnalyzedGeomPainting3", "AnalyzedBasePainting3", "GotThemApples",
	"PlayedParch1FrenchMsg", "SavedHexagram", "SavedArcadiaText", "PlayedEmptyFilelistDialog", "GabeBeenInEMail",
	"GabeSawSuspects", "GraceSawSuspects", "PlayedEstelleFPDialog", "MatchedMosely", "MatchedButhane",
	"MatchedBuchelli", "MatchedEstelle", "IDedBuchelliVehicle", "IDedEmilioVehicle", "IDedAbbeVehicle",
	"IDedHowardVehicle", "IDedEstelleVehicle", "IDedWilkesVehicle", "IDedMoselyVehicle", "OpenedTempleDiagram",
	"OpenedHermeticDiagram", "TranslatedAbbeTape", "TranslatedBuchTape", "TranslatedSUM", "GabeLinkedMap",
	"GabeLinkedParchment1", "GabeLinkedParchment2", "CopyBuchelliVehicle", "CopyEmilioVehicle",
	"CopyAbbeVehicle", "CopyHowardVehicle", "CopyWilkesVehicle", "CopyMoselyVehicle", "AnsweringWho",
	"GraceOnChair", "GotPMoselyPrint", "GotMLarryPrint", "GotMGabePrint", "GotMButhanePrint",
	"GotMBuchelliPrint", "GotMMoselyPrint", "GotMGracePrint", "GotLGracePrint", "GotLEstellePrint",
	"GotGunButhanePrint", "GotMirrorHowardPrint", "GotSuitcaseBuchelliPrint", "GotCigPackAbbePrint",
	"GotImmortalsMontreauxPrint", "GotWaterBottleEstellePrint", "GotWaterBottleEstellePrintGrace",
	"GotWineBuchelliPrint", "FountPrint0", "FountPrint1", "FountPrint2", "GPSOn", "NoGPSTurnOff", "AllSwords",
	"CrossedBridge"
};

static const char *const kScoreNames[385] = {
	"e_110a_r25_tape", "e_110a_r25_hanger", "e_110a_din_enter", "e_110a_lby_read_register",
	"e_110a_lby_talk_jean_tour", "e_110a_lby_talk_jean_two_men", "e_110a_lby_talk_emilio_introduce",
	"e_110a_lby_talk_emilio_checkin", "e_110a_pho_phone_prince_james", "e_110a_rc1_talk_madeline_checkin",
	"e_110a_rc1_talk_madeline_tour", "e_110a_rc1_look_at_grail_book", "e_110a_ms2_talk_girard_introduce",
	"e_110a_ms2_talk_girard_treasure_2nd_time", "e_110a_ms2_talk_girard_grail",
	"e_110a_ms3_hoverhear_howard_estelle", "e_110a_ms3_talk_howard_estelle_introduce",
	"e_110a_ms3_talk_howard_estelle_treasure", "e_112p_lby_overhear_butane_wilkes",
	"e_112p_din_talk_wilkes_introduce", "e_112p_hal_watch_room_change", "e_112p_chu_watch_abbe_buchelli",
	"e_112p_chu_talk_abbe_introduce", "e_112p_chu_talk_abbe_templars", "e_112p_chu_talk_abbe_church_2nd_time",
	"e_112p_chu_talk_abbe_holy_grail", "e_112p_chu_talk_abbe_magdalen_2nd_time",
	"e_112p_chu_talk_buchelli_introduce", "e_112p_chu_talk_buchelli_checkin", "e_112p_chu_talk_buchelli_treasure",
	"e_112p_r33_talk_mosley_case", "e_112p_r33_talk_mosley_grace", "e_112p_r33_talk_mosley_shattenjager",
	"e_112p_r33_sneak_catch_emilio", "e_112p_hal_pickup_emilio_glass", "e_102p_mop_talk_rent_bike",
	"e_102p_mop_disguise_gabe", "e_102p_ms2_pickup_cap", "e_102p_cem_pickup_spray_bottle",
	"e_102p_rc3_masking_tape_cat", "e_102p_rc3_spray_bottle_cat", "e_102p_rc3_pickup_tape",
	"e_102p_lby_pickup_candy", "e_102p_lby_talk_howard_estelle_room_change", "e_102p_lby_push_buzzer_r33",
	"e_102p_lby_pickup_pen", "e_102p_hal_candy_table", "e_102p_hal_pickup_mosely_steal_passport",
	"e_102p_r33_pickup_gold_coat", "e_102p_din_pickup_syrup", "e_102p_inventory_pen_draw_moustache",
	"e_102p_inventory_complete_mosley_disguise", "e_102p_map_follow_wilkes", "e_102p_map_follow_buthane",
	"e_talk_wilkes_introduce", "e_talk_wilkes_grail", "e_talk_wilkes_treasure", "e_talk_wilkes_machine",
	"e_notebook_wilkes_license", "e_102p_cd1_zoom_in_madeline", "e_102p_tr1_wallet_taxi_driver_2nd_time",
	"e_102p_tr2_talk_marci_train_from_naples", "e_102p_tr2_talk_marci_otr_arrivals",
	"e_102p_tr2_think_about_arrivals", "e_104p_lhm_talk_mosely_chat_2nd_time", "e_notebook_mosely_license",
	"e_104p_cd1_zoom_in_mosely_buthane_collide", "e_notebook_emilio_license", "e_104p_cem_overhear_abbe_buthane",
	"e_104p_lhe_knock", "e_104p_lhi_talk_larry_grail", "e_104p_lhi_talk_larry_rlc",
	"e_104p_lhi_talk_larry_templars_1st_time", "e_104p_lhi_talk_larry_templars_2nd_time",
	"e_104p_lhi_talk_larry_treasure_2nd_time", "e_106p_cem_hide_behind_tomb", "e_106p_cem_overhear_abbe_phone",
	"e_105p_cem_tape_recorde_abbe_phone", "e_106p_din_overhear_buchelli_wilkes", "e_106p_lby_talk_simone_checkin",
	"e_106p_lby_talk_simone_two_men_trunk", "e_106p_map_follow_two_men", "e_106p_lhe_hide_behind_tree",
	"e_notebook_buchelli_license", "e_notebook_howard_estelle_license",
	"e_106p_r25_talk_grace_about_prince_james_men", "e_106p_r25_talk_grace_about_abbe",
	"e_106p_r25_handshake_correct", "e_207a_r25_pickup_fingerprint_kit", "e_sidney_search_vampires",
	"e_sidney_search_grail", "e_207a_hal_pickup_book", "e_207a_din_talk_buthan_tour_group",
	"e_207a_ma3_talk_abbe_introduce", "e_207a_pou_madeline_pulls_postcard",
	"e_207a_pou_madeline_mentions_et_in_arcadia_ego", "e_207a_pou_sketchpad_emilio_doodle",
	"e_207a_cd1_madeline_mentions_chateau_templar", "e_207a_cd1_overhear_buthane_wilkes",
	"e_207a_cd1_overhear_howard_estelle", "e_207a_cd1_talk_buthane_serpent_rouge",
	"e_207a_cd1_talk_buthane_t_flirt", "e_207a_cd1_talk_mosely_gabriel", "e_207a_cd1_talk_mosely_treasure",
	"e_210a_r25_pickup_fingerprint_kit", "e_210a_r29_exit_balcony", "e_210a_r29_enter_from_balcony",
	"e_210a_r29_turn_lock", "e_210a_r29_pickup_map", "e_210a_r29_move_up_case",
	"e_210a_r29_fingerprint_kit_on_gun", "e_210a_r29_map_drawer", "e_210a_r31_exit_balcony",
	"e_210a_r31_enter_from_balcony", "e_210a_r31_turn_lock", "e_210a_r31_search_bed",
	"e_210a_r31_pickup_parchments", "e_210a_r31_parchments_folder", "e_210a_r31_pickup_suppuration_h",
	"e_210a_r31_fingerprint_kit_mirror", "e_210a_r27_unlock_dumb_waiter", "e_210a_r27_enter_from_dumb_waiter",
	"e_210a_r27_search_bed", "e_210a_r21_unlock_dumb_waiter", "e_210a_r21_enter_from_dumb_waiter",
	"e_210a_r21_open_dresser", "e_210a_r21_search_pants", "e_210a_r21_fingerprint_kit_suitcase",
	"e_210a_r23_unlock_dumb_waiter", "e_210a_r23_enter_from_dumb_waiter", "e_210a_r23_inspect_letter",
	"e_210a_lby_talk_jean_food", "e_210a_kit_climb_into_dumb_waiter", "e_210a_suppuration_h_on_window_eeew",
	"e_210a_open_window", "e_210a_pickup_magazine", "e_210a_fingerprint_kit_cigarette_pack",
	"e_sidney_add_parch1", "e_sidney_add_parch2", "e_sidney_add_map", "e_sidney_add_tape_abbe",
	"e_sidney_add_fingerprint_howard", "e_sidney_add_fingerprint_buthane", "e_sidney_add_fingerprint_abbe",
	"e_sidney_add_fingerprint_buchelli", "e_sidney_add_license_howard", "e_sidney_add_license_emilio",
	"e_sidney_add_license_wilkes", "e_sidney_add_license_buchelli", "e_sidney_add_license_mosely",
	"e_sidney_translate_tape_abbe", "e_sidney_suspect_link_fingerprint_howard",
	"e_sidney_suspect_link_fingerprint_buthane", "e_sidney_suspect_link_fingerprint_abbe",
	"e_sidney_suspect_link_fingerprint_buchelli", "e_sidney_suspect_link_license_wilkes",
	"e_sidney_suspect_link_license_emilio", "e_sidney_suspect_link_license_mosely",
	"e_sidney_suspect_link_license_buchelli", "e_sidney_suspect_link_license_howard", "e_212p_cs8_chat_abbe",
	"e_212p_cse_climb_back_wall", "e_212p_cse_climb_vines", "e_212p_cse_open_cellar_doors",
	"e_212p_cs3_open_trunk", "e_212p_cs3_hide_wardrobe", "e_212p_cs3_move_blanket",
	"e_212p_cs3_skethcpad_symbols", "e_212p_cs2_fingerprint_kit_immortals_book", "e_212p_cs2_read_immortals_book",
	"e_212p_cs2_move_chair_under_protrait", "e_212p_cs2_cu_montreaux_eyes", "e_212p_cs2_flip_hidden_switch",
	"e_212p_cs2_five_heads_into_pentagram", "e_212p_cs6_enter", "e_212p_cs6_talk_old_lady",
	"e_202p_hal_glass_madelines_door", "e_202p_hal_glass_howards_door", "e_202p_lby_chat_wilkes",
	"e_202p_lby_emilio_estelle_collide", "e_202p_lby_fingerprint_kit_wilke_glass",
	"e_202p_lby_fingerprint_kit_buchelli_glass", "e_202p_lby_jean_wakeup_call", "e_202p_pho_overhear_buchelli",
	"e_202p_pho_tape_recorder_buchelli", "e_202p_pho_call_prince_james", "e_202p_r25_talk_grace_abbe",
	"e_202p_r25_talk_grace_priory", "e_202p_r25_talk_grace_bloodline_2nd_time", "e_202p_r25_talk_grace_treasure",
	"e_202p_r25_talk_grace_grail", "e_202p_r25_fingerprint_kit_soda_bottle", "e_sidney_add_fingerprint_wilkes",
	"e_sidney_add_tape_buchelli", "e_sidney_translate_tape_buchelli", "e_sidney_suspect_link_fingerprint_wilkes",
	"e_sidney_makeid_print", "e_202p_ma3_talk_abbe_dead_guys", "e_202p_arm_talk_mosely",
	"e_202p_arm_vampire_answer", "e_202p_arm_think_dead_faces", "e_202p_arm_find_pool_o_blood",
	"e_202p_arm_vision_vampires_1", "e_202p_arm_vision_vampires_2", "e_202p_vgr_look_tire_tracks",
	"e_202p_vg1_enter", "e_202p_vg1_notepad_copy_tires", "e_202p_lhi_talk_larry_dead_guys_2nd_time",
	"e_202p_lhi_talk_larry_dead_guys_3rd_time", "e_202p_lhi_talk_larry_freemason", "e_202p_lhe_hanger_window",
	"e_202p_map_follow_howard", "e_202p_wod_talk_estelle_howard", "e_202p_wod_talk_estelle_site_2nd_time",
	"e_202p_cse_tire_tread_match", "e_202p_cse_reporter_montreaux", "e_202p_cse_talk_montreaux_grail",
	"e_202p_cse_talk_montreaux_murder", "e_202p_cse_talk_montreaux_viticulture_2nd_time",
	"e_202p_cse_talk_montreaux_viticulture_3rd_time", "e_205p_hal_pickup_howard_glass",
	"e_205p_lby_enter_gabe_moseley_leave", "e_205p_lby_enter_bridge_start_scene",
	"e_205p_din_overhear_gabe_mosely", "e_205p_rc2_pickup_envelope", "e_205p_inventory_fingerprint_kit_envelope",
	"e_205p_chu_pickup_pamphlet", "e_205p_chu_trace_statue", "e_205p_off_talk_abbe_sunrise_line",
	"e_205p_off_talk_abbe_magdalen", "e_sidney_add_fingerprint_montreaux", "e_sidney_add_fingerprint_lsr_unknown",
	"e_sidney_add_hermetical_symbols_from_serres", "e_sidney_suspect_link_fingerprint_montreaux",
	"e_sidney_analysis_symbols_from_serres", "e_sidney_map_aquarius", "e_sidney_analysis_anomalies_parch1",
	"e_sidney_analysis_anomalies_parch2", "e_sidney_analysis_gemoetry_parch2", "e_sidney_analysis_gemoetry_parch1",
	"e_sidney_analysis_view_rotation_parch2", "e_sidney_map_circle", "e_sidney_search_quaternity",
	"e_sidney_search_st_michael", "e_sidney_search_pythagoras", "e_sidney_map_aries", "e_sidney_map_serres",
	"e_sidney_map_taurus", "e_sidney_search_asmodeus", "e_sidney_search_chessboard", "e_sidney_search_duality",
	"e_sidney_map_gemini", "e_302a_lhe_hide_behind_tree", "e_302a_lhb_shovel_dirt",
	"e_302a_plo_harley_black_sedan", "e_302a_inventory_fingerprint_kit_manuscript", "e_302a_lhm_talk_mosely",
	"e_307a_read_manuscript", "e_307a_pickup_keys", "e_307a_rmosely_room_key_r33", "e_307a_r33_move_clothes",
	"e_307a_din_chat_buchelli", "e_307a_lhm_chat_buthane", "e_307a_ms2_wallet_postcard1",
	"e_307a_ms2_wallet_postcard2", "e_307a_ms2_wallet_postcard3", "e_307a_mop_pickup_binocs",
	"e_307a_ler_pickup_note_in_cave", "e_307a_ler_coordinate_device_mark_x", "e_307a_ler_shovel_dig_x",
	"e_307a_ler_use_tenier", "e_307a_ler_click_point_up", "e_sidney_add_postcard_1", "e_sidney_add_postcard_2",
	"e_sidney_add_postcard_3", "e_sidney_search_solomon", "e_sidney_analysis_view_words_poussin",
	"e_sidney_analysis_view_words_tenier", "e_sidney_analysis_gemoetry_poussin", "e_sidney_map_poussin",
	"e_sidney_search_st_vincent", "e_sidney_search_temple_solomon", "e_sidney_analysis_send_email_for_floor_plan",
	"e_sidney_map_virgo", "e_sidney_search_soul", "e_sidney_search_hexagram", "e_sidney_search_seal",
	"e_sidney_map_libra", "e_310a_hal_overhear_jean_roxanne", "e_310a_hal_enter_r23_see_jean_roxanne",
	"e_310a_hal_see_mosely_sneak_from_r25", "e_310a_hal_see_madeline_exit_r33", "e_310a_clo_roxanne_open_r23",
	"e_310a_r33_talk_mosely_grace", "e_310a_lby_talk_jean_wilkes", "e_310a_lhm_look_footprint",
	"e_310a_wdb_enter", "e_310a_wdb_pickup_letter", "e_310a_wdb_look_blood_pool", "e_310a_wdb_look_knee_indents",
	"e_310a_pou_talk_emilio", "e_sidney_add_fingerprint_larry", "e_sidney_suspect_link_fingerprint_larry",
	"e_310a_lhi_talk_montreaux", "e_310a_lhi_talk_throne", "e_310a_lhi_talk_rlc", "e_310a_r25_talk_grace_grail",
	"e_310a_r25_talk_grace_prince_james", "e_310a_r25_talk_grace_throne", "e_310a_r25_talk_grace_bloodline",
	"e_312p_hal_see_buchelli_sneak", "e_sidney_email_open_temple_diagram", "e_sidney_map_temple",
	"e_sidney_map_scorpio", "e_312p_lby_overhear_prince_james_jean", "e_312p_din_overhear_howard_estelle",
	"e_312p_mcb_pickup_note", "e_312p_bec_pickup_handkerchief", "e_312p_bec_pickup_note_from_cave",
	"e_312p_bec_coordinate_device_find_cave", "e_312p_bec_shovel_cave", "e_312p_mcf_coordinate_device_mark_x",
	"e_312p_mcf_shovel_dig", "e_312p_mcf_pickup_note", "e_312p_cd1_binoc_see_buchelli_bike",
	"e_312p_bmb_shovel_dig", "e_312p_bmb_fingerprint_kit_manuscript1", "e_312p_bmb_fingerprint_kit_manuscript2",
	"e_312p_bmb_fingerprint_kit_manuscript3", "e_312p_bmb_pickup_manuscript", "e_312p_wod_talk_howard_treasure",
	"e_sidney_add_sum_note", "e_sidney_translate_sum", "e_sidney_translate_arcadia",
	"e_sidney_analysis_complete_anagram", "e_sidney_map_saggittarius", "e_sidney_add_manuscript_prints_buthane",
	"e_sidney_add_manuscript_prints_mosley", "e_sidney_add_manuscript_prints_buchelli",
	"e_sidney_analysis_link_manuscript_prints_buthane", "e_sidney_analysis_link_manuscript_prints_mosley",
	"e_sidney_analysis_link_manuscript_prints_buchelli", "e_303p_din_answer_1st_theif_mosely",
	"e_303p_din_answer_1st_theif_buthane", "e_303p_din_answer_1st_theif_buchelli", "e_303p_din_answer_buried",
	"e_303p_din_manuscript_no_prints", "e_303p_din_manuscript_prints", "e_303p_din_seen_buchellis_collar_and_stub",
	"e_303p_bet_enter", "e_303p_bet_talk_prince_james_bloodline", "e_303p_bet_talk_prince_james_negociations",
	"e_303p_bet_talk_prince_james_viticulture", "e_303p_ma3_talk_abbe_treasure", "e_303p_ma3_talk_abbe_montreaux",
	"e_303p_ma3_talk_abbe_excavations", "e_303p_ma3_talk_abbe_throne", "e_303p_wod_fingerprint_kit_water_bottle",
	"e_sidney_suspect_link_fingerprint_estelle", "e_sidney_add_fingerprint_estelle", "e_303p_cse_climb_gate",
	"e_303p_cse_open_garage_door", "e_303p_gri_inspect_bats", "e_sidney_suspect_link_fingerprint_lsr_unknown",
	"e_sidney_email_open_symbols_from_serres", "e_303p_lby_talk_estelle_serpent_rouge",
	"e_303p_lby_talk_estelle_egyption_artifacts", "e_303p_r31_take_vampire_cup_photo",
	"e_303p_cem_hide_watch_emilio_mesmi", "e_303p_hal_knock_r27", "e_temple_chessboard", "e_temple_grab_pendulum",
	"e_temple_drop_platform", "e_temple_correct_symbols_scale", "e_temple_radio_grace_about_solomon",
	"e_temple_pickup_glove", "e_temple_glove_fire_bowl", "e_temple_place_stone_on_demon",
	"e_temple_select_mirror", "e_temple_select_yinyang", "e_temple_veil_chamber_door_opens",
	"e_temple_solve_bridge", "e_temple_radio_grace_about_demon", "e_temple_get_on_sarcophagus",
	"e_temple_kill_demon"
};

const char *Gk3Engine::timeblockToCode(int value) {
	return lookupName(kTimeblockCodes, 18, timeblockToIndex(value), "timeblockToCode");
}

bool Gk3Engine::parseTimeblockCode(const char *text, int *value) {
	int index = searchStringTable(kTimeblockCodes, 18, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::locationToCode(int value) {
	return lookupName(kLocationCodes, 85, locationToIndex(value), "locationToCode");
}

bool Gk3Engine::parseLocationCode(const char *text, int *value) {
	int index = searchStringTable(kLocationCodes, 85, text, false);

	*value = index != -1 ? index : 0;
	return index != -1;
}

const char *Gk3Engine::getIntVarName(int value) {
	return lookupName(kIntVarNames, 48, intVarToTableIndex(value), "getIntVarName");
}

bool Gk3Engine::findIntVarByName(const char *text, int *value) {
	int index = searchStringTable(kIntVarNames, 48, text, false);
	if (index != -1)
		index--;

	*value = index;
	return index != -1;
}

const char *Gk3Engine::getFlagName(int value) {
	return lookupName(kFlagNames, 187, flagToTableIndex(value), "getFlagName");
}

bool Gk3Engine::findFlagByName(const char *text, int *value) {
	int index = searchStringTable(kFlagNames, 187, text, false);

	*value = index == -1 ? -1 : index - 1;
	return index != -1;
}

const char *Gk3Engine::getScoreName(int value) {
	return lookupName(kScoreNames, 385, value, "getScoreName");
}

bool Gk3Engine::lookupScoreName(const char *text, int *value) {
	int index = searchStringTable(kScoreNames, 385, text, false);
	if (index == -1)
		return false;

	*value = index;
	return true;
}

} // End of namespace Gk3
