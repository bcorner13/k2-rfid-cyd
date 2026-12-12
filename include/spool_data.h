#pragma once
/**
 * @file spool_data.h
 * @brief CFS tag payload: fixed-length string encoding and in-memory representation.
 *
 * SpoolData can be built from a FilamentProfile (for writing to tag) or from
 * a raw RFID string (reading from tag). The 5-char material ID is on-tag;
 * brand is not stored on-tag (lost on read). trim_copy() is used so tag
 * fields match UI dropdown options. See docs/rfid/creality-k2plus-rfid-spec.md.
 */

#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>
#include <algorithm>
#include <vector>
#include "filament_profile.h"
#include "cfs_weight.h"
#include "local_materials.h"

// Helper to format strings
inline std::string format_hex(uint32_t val, int digits) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%0*X", digits, val);
    return std::string(buf);
}

// Trim leading/trailing spaces (for tag field matching with dropdown options)
inline std::string trim_copy(const std::string& s) {
    size_t first = s.find_first_not_of(' ');
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(' ');
    return s.substr(first, last - first + 1);
}

struct SpoolData {
  public:
    SpoolData() = default;

    // Constructor from FilamentProfile (for writing to tag)
    explicit SpoolData(const FilamentProfile& profile) {
        _displayName = std::string(profile.name.c_str());
        _brandName = trim_copy(profile.brand.c_str());
        _materialType = trim_copy(profile.material_type.c_str());
        _profileId = trim_copy(profile.id.c_str());    // device-side lookups (colours); "HB001" for a local brand
        _materialId = tagMaterialId(_profileId, trim_copy(profile.tag_id.c_str()));   // what goes on the tag, e.g. "01001"
        _materialColorNumeric = profile.color_hex;
        _materialColorString = profile.color_name.c_str();
        _materialWeight = cfs::snapWeight(profile.weight_g);

        // Defaults for new tags
        _materialVendor = "0276"; // Creality Default
        _materialBatch = "A2";
        _materialDate = "AB124";
        _reserve = "000000";
        _serialNum = std::to_string(random(100000, 999999));

        _generateSpooldataString();
    }

    // Constructor from Raw RFID String (Reading from Tag)
    explicit SpoolData(const std::string& spooldata_in) {
        _spooldata = spooldata_in; // 🟢 Store exact original string
        std::string spooldata = spooldata_in;

        size_t last_numeric_pos = spooldata.find_last_of("0123456789");
        if (last_numeric_pos != std::string::npos) {
            spooldata.erase(last_numeric_pos + 1);
        } else {
            spooldata.clear();
        }

        if (spooldata.length() < 34) {
            return; // 🟢 Keep _spooldata but fail parse
        }

        _materialDate = spooldata.substr(0, 5);
        _materialVendor = spooldata.substr(5, 4);
        _materialBatch = spooldata.substr(9, 2);
        _materialType = trim_copy(spooldata.substr(12, 5));
        _materialId = _materialType;   // keep the raw code before mapping to a display name
        _profileId = _materialId;

        // Map known vendor codes to brand names used in the DB / UI brand dropdown.
        // 0276 = Creality (confirmed). Unknown vendors fall back to "Generic" (index 0).
        if (_materialVendor == "0276") _brandName = "Creality";

        // The material field is the DB id ("05001"). The display name/type is resolved
        // against material_database.json by the caller (applyProfile). A hard-coded
        // code->name table used to live here and was wrong (05001 showed "Hyper PLA";
        // the DB says CR-Silk).

        try {
            _materialColorNumeric = std::stoi(spooldata.substr(18, 6), nullptr, 16);
        } catch (...) { _materialColorNumeric = 0; }

        char col_str[8];
        snprintf(col_str, sizeof(col_str), "#%06X", _materialColorNumeric);
        _materialColorString = std::string(col_str);

        try {
            int len = std::stoi(spooldata.substr(24, 4));
            _materialWeight = _convertMaterialWeight(len);
        } catch (...) { _materialWeight = 0; }

        _serialNum = spooldata.substr(28, 6);
        if (spooldata.length() > 34) {
            _reserve = spooldata.substr(34);
        } else {
            _reserve = "";
        }

        _spooldata = spooldata;
    }

    // Getters
    std::string getRawData() const { return _spooldata; }
    std::string getDisplayName() const { return _displayName; }
    std::string getType() const { return _materialType; }
    std::string getBrand() const { return _brandName; }
    std::string getColorName() const { return _materialColorString; }
    uint32_t getColorHex() const { return _materialColorNumeric; }
    uint32_t getWeight() const { return _materialWeight; }
    std::string getMaterialId() const { return _materialId; }   // on the tag
    std::string getProfileId() const { return _profileId; }     // in FilamentDB (differs for local brands)

    // Setters
    // Snapped to a CFS spool size (250/500/600/750/1000 g): the tag can't hold anything else.
    void setWeight(uint32_t w) {
        _materialWeight = cfs::snapWeight(w);
        _generateSpooldataString();
    }

    // Fill display fields (brand, name, type) from the DB profile matching the tag's
    // material id. Color, weight and the raw payload are left as read from the tag.
    void applyProfile(const FilamentProfile& p) {
        _brandName = trim_copy(p.brand.c_str());
        _displayName = std::string(p.name.c_str());
        _materialType = trim_copy(p.material_type.c_str());
    }

    void setMaterialId(const char* id) {
        _materialId = id ? trim_copy(std::string(id)) : "";
        _profileId = _materialId;
        _generateSpooldataString();
    }

    void setType(const char* t) {
        _materialType = t ? trim_copy(std::string(t)) : "";
        _generateSpooldataString();
    }

    void setColor(uint32_t hex) {
        _materialColorNumeric = hex;
        // Update the string representation too!
        char col_str[8];
        snprintf(col_str, sizeof(col_str), "#%06X", _materialColorNumeric);
        _materialColorString = std::string(col_str);

        _generateSpooldataString();
    }

    // Generate the raw string for writing
    void _generateSpooldataString() {
      _spooldata = "";
      _spooldata += _materialDate;
      _spooldata += _materialVendor;
      _spooldata += _materialBatch;
      _spooldata += "1";

      // Material field carries the DB id ("01001"), not the display type ("PLA").
      std::string type = _materialId;
      while(type.length() < 5) type += " ";
      if(type.length() > 5) type = type.substr(0,5);
      _spooldata += type;

      char col_str[8];
      snprintf(col_str, sizeof(col_str), "0%06X", _materialColorNumeric);
      _spooldata += col_str;

      uint32_t len = _convertMaterialLength(_materialWeight);
      char len_str[8];
      snprintf(len_str, sizeof(len_str), "%04d", len);
      _spooldata += len_str;

      _spooldata += _serialNum;

      std::transform(_spooldata.begin(), _spooldata.end(), _spooldata.begin(), ::toupper);
    }

  private:
    std::string _spooldata = "";
    std::string _displayName = "";
    std::string _materialBatch = "";
    std::string _materialDate = "";
    std::string _materialVendor = "";
    std::string _materialType = "";
    std::string _materialId = "";
    std::string _profileId = "";
    std::string _brandName = ""; // Added brand name member
    uint32_t _materialWeight = 0;
    uint32_t _materialColorNumeric = 0;
    std::string _materialColorString = "";
    std::string _serialNum = "";
    std::string _reserve = "";

    uint32_t _convertMaterialLength(const uint32_t& weight) {
      return cfs::weightToLength(weight);
    }

    uint32_t _convertMaterialWeight(const uint32_t& length) {
      return cfs::lengthToWeight(length);
    }
};