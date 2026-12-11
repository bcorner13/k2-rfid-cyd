#pragma once
/**
 * @file filament_profile.h
 * @brief Single filament profile: brand, name, material type, color, temps, weight.
 *
 * Used by FilamentDB (loaded from material_database.json) and by SpoolData
 * when creating a new spool from a library selection. Weight defaults to
 * 1000 g for new spools; JSON does not currently supply weight.
 */
#include <Arduino.h>
#include <string>
#include <vector>

struct FilamentProfile {
    String id;
    String tag_id; // local brands only: the main-DB id written to the tag (empty = write id)
    String brand;
    String name; // e.g., Hyper PLA
    String material_type; // e.g., PLA, PETG
    uint32_t color_hex;
    String color_name; // e.g., #FFFFFF
    std::vector<uint32_t> colors; // every color the DB lists for this product (colors[0] == color_hex)
    std::vector<String> color_names; // parallel to colors: DB English name, "" if none
    std::vector<uint8_t> color_alphas; // parallel to colors: 0xFF opaque, 0x80 translucent, 0x00 clear
    uint16_t nozzle_temp;
    uint16_t bed_temp;
    uint16_t nozzle_min = 0;   // nozzle_temperature_range_low, 0 = unknown
    uint16_t nozzle_max = 0;   // nozzle_temperature_range_high
    uint32_t weight_g = 1000; // Default for new spools

    // Default constructor
    FilamentProfile() : id(""), brand(""), name(""), material_type(""), color_hex(0xFFFFFF), color_name("#FFFFFF"), nozzle_temp(0), bed_temp(0) {}

    // Constructor for convenience
    FilamentProfile(String id, String brand, String name, String type, uint32_t color, String colorStr, uint16_t nozzle, uint16_t bed)
        : id(id), brand(brand), name(name), material_type(type), color_hex(color), color_name(colorStr), nozzle_temp(nozzle), bed_temp(bed) {}
};