// Written by tools/mekanism_sounds.py. Mekanism's machine sounds, MIT, see MekanismMod/sounds/LICENSE.txt.
#pragma once
#include <stdint.h>
enum { LOOP_ENRICHMENT_CHAMBER, LOOP_CRUSHER, LOOP_ENERGIZED_SMELTER, LOOP_METALLURGIC_INFUSER, LOOP_HEAT, LOOP_BIO, LOOP_ELECTROLYTIC_SEPARATOR, LOOP_GAS_BURNING, LOOP_FISSION_REACTOR, LOOP_GEIGER_SLOW, LOOP_PURIFICATION_CHAMBER, LOOP_CHEMICAL_INJECTION_CHAMBER, LOOP_CHEMICAL_DISSOLUTION_CHAMBER, LOOP_CHEMICAL_WASHER, LOOP_CHEMICAL_CRYSTALLIZER, LOOP_PRESSURIZED_REACTION_CHAMBER, LOOP_RESISTIVE_HEATER, NUM_LOOPS };
enum { LOOP_RATE = 22050, LOOP_BYTES = 472847 };
struct LoopData { uint32_t offset, samples; int16_t start, index; };     // bytes into loops.bin, two samples a byte, decoder at the start
static const LoopData LOOPS[NUM_LOOPS] = {
    {0, 89852, -523, 39},      // enrichment_chamber, 4.07 s
    {44926, 39942, 130, 1},      // crusher, 1.81 s
    {64897, 52602, -401, 55},      // energized_smelter, 2.39 s
    {91198, 31842, -335, 35},      // metallurgic_infuser, 1.44 s
    {107119, 28172, -433, 25},      // heat, 1.28 s
    {121205, 60894, -1511, 47},      // bio, 2.76 s
    {151652, 43650, 165, 45},      // electrolytic_separator, 1.98 s
    {173477, 52244, -720, 50},      // gas_burning, 2.37 s
    {199599, 75278, -132, 1},      // fission_reactor, 3.41 s
    {237238, 80400, 0, 0},      // geiger_slow, 3.65 s
    {277438, 79182, -113, 13},      // purification_chamber, 3.59 s
    {317029, 43302, -110, 26},      // chemical_injection_chamber, 1.96 s
    {338680, 26490, -333, 37},      // chemical_dissolution_chamber, 1.20 s
    {351925, 88692, -1084, 36},      // chemical_washer, 4.02 s
    {396271, 55476, -1200, 34},      // chemical_crystallizer, 2.52 s
    {424009, 53260, -1197, 42},      // pressurized_reaction_chamber, 2.42 s
    {450639, 44416, -1422, 22},      // resistive_heater, 2.01 s
};
