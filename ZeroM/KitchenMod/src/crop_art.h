#pragma once
// Made by tools/kitchen_art.py: every crop picture, in the order of farm::LIST.
#include "../include/icon_zerom_tomato.h"
#include "../include/icon_zerom_tomato_0.h"
#include "../include/icon_zerom_tomato_1.h"
#include "../include/icon_zerom_tomato_2.h"
#include "../include/icon_zerom_tomato_3.h"
#include "../include/icon_zerom_tomato_seeds.h"
#include "../include/icon_zerom_onion.h"
#include "../include/icon_zerom_onion_0.h"
#include "../include/icon_zerom_onion_1.h"
#include "../include/icon_zerom_onion_2.h"
#include "../include/icon_zerom_onion_3.h"
#include "../include/icon_zerom_garlic.h"
#include "../include/icon_zerom_garlic_0.h"
#include "../include/icon_zerom_garlic_1.h"
#include "../include/icon_zerom_garlic_2.h"
#include "../include/icon_zerom_garlic_3.h"
#include "../include/icon_zerom_cabbage.h"
#include "../include/icon_zerom_cabbage_0.h"
#include "../include/icon_zerom_cabbage_1.h"
#include "../include/icon_zerom_cabbage_2.h"
#include "../include/icon_zerom_cabbage_3.h"
#include "../include/icon_zerom_cabbage_seeds.h"
#include "../include/icon_zerom_spinach.h"
#include "../include/icon_zerom_spinach_0.h"
#include "../include/icon_zerom_spinach_1.h"
#include "../include/icon_zerom_spinach_2.h"
#include "../include/icon_zerom_spinach_3.h"
#include "../include/icon_zerom_spinach_seeds.h"
#include "../include/icon_zerom_corn.h"
#include "../include/icon_zerom_corn_0.h"
#include "../include/icon_zerom_corn_1.h"
#include "../include/icon_zerom_corn_2.h"
#include "../include/icon_zerom_corn_3.h"
#include "../include/icon_zerom_corn_seeds.h"
#include "../include/icon_zerom_rice.h"
#include "../include/icon_zerom_rice_0.h"
#include "../include/icon_zerom_rice_1.h"
#include "../include/icon_zerom_rice_2.h"
#include "../include/icon_zerom_rice_3.h"
#include "../include/icon_zerom_beans.h"
#include "../include/icon_zerom_beans_0.h"
#include "../include/icon_zerom_beans_1.h"
#include "../include/icon_zerom_beans_2.h"
#include "../include/icon_zerom_beans_3.h"
#include "../include/icon_zerom_cucumber.h"
#include "../include/icon_zerom_cucumber_0.h"
#include "../include/icon_zerom_cucumber_1.h"
#include "../include/icon_zerom_cucumber_2.h"
#include "../include/icon_zerom_cucumber_3.h"
#include "../include/icon_zerom_cucumber_seeds.h"
#include "../include/icon_zerom_eggplant.h"
#include "../include/icon_zerom_eggplant_0.h"
#include "../include/icon_zerom_eggplant_1.h"
#include "../include/icon_zerom_eggplant_2.h"
#include "../include/icon_zerom_eggplant_3.h"
#include "../include/icon_zerom_eggplant_seeds.h"
#include "../include/icon_zerom_bell_pepper.h"
#include "../include/icon_zerom_bell_pepper_0.h"
#include "../include/icon_zerom_bell_pepper_1.h"
#include "../include/icon_zerom_bell_pepper_2.h"
#include "../include/icon_zerom_bell_pepper_3.h"
#include "../include/icon_zerom_bell_pepper_seeds.h"
#include "../include/icon_zerom_chili.h"
#include "../include/icon_zerom_chili_0.h"
#include "../include/icon_zerom_chili_1.h"
#include "../include/icon_zerom_chili_2.h"
#include "../include/icon_zerom_chili_3.h"
#include "../include/icon_zerom_chili_seeds.h"
#include "../include/icon_zerom_strawberry.h"
#include "../include/icon_zerom_strawberry_0.h"
#include "../include/icon_zerom_strawberry_1.h"
#include "../include/icon_zerom_strawberry_2.h"
#include "../include/icon_zerom_strawberry_3.h"
#include "../include/icon_zerom_blueberry.h"
#include "../include/icon_zerom_blueberry_0.h"
#include "../include/icon_zerom_blueberry_1.h"
#include "../include/icon_zerom_blueberry_2.h"
#include "../include/icon_zerom_blueberry_3.h"
#include "../include/icon_zerom_grape.h"
#include "../include/icon_zerom_grape_0.h"
#include "../include/icon_zerom_grape_1.h"
#include "../include/icon_zerom_grape_2.h"
#include "../include/icon_zerom_grape_3.h"
#include "../include/icon_zerom_pineapple.h"
#include "../include/icon_zerom_pineapple_0.h"
#include "../include/icon_zerom_pineapple_1.h"
#include "../include/icon_zerom_pineapple_2.h"
#include "../include/icon_zerom_pineapple_3.h"
static const unsigned char *const ITEM_ART[][2] = {
    {ZEROM_TOMATO,ZEROM_TOMATO_SEEDS},
    {ZEROM_ONION,nullptr},
    {ZEROM_GARLIC,nullptr},
    {ZEROM_CABBAGE,ZEROM_CABBAGE_SEEDS},
    {ZEROM_SPINACH,ZEROM_SPINACH_SEEDS},
    {ZEROM_CORN,ZEROM_CORN_SEEDS},
    {ZEROM_RICE,nullptr},
    {ZEROM_BEANS,nullptr},
    {ZEROM_CUCUMBER,ZEROM_CUCUMBER_SEEDS},
    {ZEROM_EGGPLANT,ZEROM_EGGPLANT_SEEDS},
    {ZEROM_BELL_PEPPER,ZEROM_BELL_PEPPER_SEEDS},
    {ZEROM_CHILI,ZEROM_CHILI_SEEDS},
    {ZEROM_STRAWBERRY,nullptr},
    {ZEROM_BLUEBERRY,nullptr},
    {ZEROM_GRAPE,nullptr},
    {ZEROM_PINEAPPLE,nullptr},
};
static const unsigned char *const PLANT_ART[][4] = {
    {ZEROM_TOMATO_0,ZEROM_TOMATO_1,ZEROM_TOMATO_2,ZEROM_TOMATO_3},
    {ZEROM_ONION_0,ZEROM_ONION_1,ZEROM_ONION_2,ZEROM_ONION_3},
    {ZEROM_GARLIC_0,ZEROM_GARLIC_1,ZEROM_GARLIC_2,ZEROM_GARLIC_3},
    {ZEROM_CABBAGE_0,ZEROM_CABBAGE_1,ZEROM_CABBAGE_2,ZEROM_CABBAGE_3},
    {ZEROM_SPINACH_0,ZEROM_SPINACH_1,ZEROM_SPINACH_2,ZEROM_SPINACH_3},
    {ZEROM_CORN_0,ZEROM_CORN_1,ZEROM_CORN_2,ZEROM_CORN_3},
    {ZEROM_RICE_0,ZEROM_RICE_1,ZEROM_RICE_2,ZEROM_RICE_3},
    {ZEROM_BEANS_0,ZEROM_BEANS_1,ZEROM_BEANS_2,ZEROM_BEANS_3},
    {ZEROM_CUCUMBER_0,ZEROM_CUCUMBER_1,ZEROM_CUCUMBER_2,ZEROM_CUCUMBER_3},
    {ZEROM_EGGPLANT_0,ZEROM_EGGPLANT_1,ZEROM_EGGPLANT_2,ZEROM_EGGPLANT_3},
    {ZEROM_BELL_PEPPER_0,ZEROM_BELL_PEPPER_1,ZEROM_BELL_PEPPER_2,ZEROM_BELL_PEPPER_3},
    {ZEROM_CHILI_0,ZEROM_CHILI_1,ZEROM_CHILI_2,ZEROM_CHILI_3},
    {ZEROM_STRAWBERRY_0,ZEROM_STRAWBERRY_1,ZEROM_STRAWBERRY_2,ZEROM_STRAWBERRY_3},
    {ZEROM_BLUEBERRY_0,ZEROM_BLUEBERRY_1,ZEROM_BLUEBERRY_2,ZEROM_BLUEBERRY_3},
    {ZEROM_GRAPE_0,ZEROM_GRAPE_1,ZEROM_GRAPE_2,ZEROM_GRAPE_3},
    {ZEROM_PINEAPPLE_0,ZEROM_PINEAPPLE_1,ZEROM_PINEAPPLE_2,ZEROM_PINEAPPLE_3},
};
