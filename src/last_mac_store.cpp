#include "last_mac_store.h"
#include "config.h"
#include <Arduino.h>
#include <Preferences.h>

namespace bms {

static Preferences s_prefs;

std::string PreferencesLastMacStore::load() {
    s_prefs.begin(config::kNvsNamespace, true);
    String s = s_prefs.getString(config::kNvsKeyLastMac, "");
    s_prefs.end();
    if (s.length() == 17) {
        Serial.printf("[NVS] Last connected: %s\n", s.c_str());
        return std::string(s.c_str());
    }
    Serial.println("[NVS] No last device");
    return {};
}

void PreferencesLastMacStore::save(const std::string& mac) {
    if (mac.size() != 17) return;
    s_prefs.begin(config::kNvsNamespace, false);
    s_prefs.putString(config::kNvsKeyLastMac, mac.c_str());
    s_prefs.end();
    Serial.printf("[NVS] Saved: %s\n", mac.c_str());
}

void PreferencesLastMacStore::clear() {
    s_prefs.begin(config::kNvsNamespace, false);
    s_prefs.remove(config::kNvsKeyLastMac);
    s_prefs.end();
}

}  // namespace bms