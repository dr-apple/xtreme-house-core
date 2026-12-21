// Gemeinsam für alle xtreme-house-Module: IP-Adresse als Diagnose-Sensor in Home Assistant.
// Die IP steht im Firmware-Status (<gBase>/fw/state, Feld "ip") und bekommt einen eigenen Sensor.
#ifndef XTREME_HOUSE_DEVICE_IP_H
#define XTREME_HOUSE_DEVICE_IP_H

#include <Arduino.h>

// Discovery-Topic des IP-Sensors
inline String xhIpDiscoveryTopic(const String &gBase) {
  return "homeassistant/sensor/" + gBase + "_ip/config";
}

// Discovery-Nachricht des IP-Sensors. deviceName = Hauptgerätename, model = z. B. "16-Kanal Relais",
// area = optionaler Raum (leer = keiner).
inline String xhIpDiscoveryPayload(const String &gBase, const String &deviceName, const String &model,
                                   const String &area) {
  String p = String("{\"name\":\"IP-Adresse\",\"unique_id\":\"") + gBase + "_ip\",\"state_topic\":\"" + gBase +
             "/fw/state\",\"value_template\":\"{{ value_json.ip }}\",\"entity_category\":\"diagnostic\","
             "\"icon\":\"mdi:ip-network\",\"device\":{\"identifiers\":[\"" +
             gBase + "\"],\"name\":\"" + deviceName + "\",\"model\":\"" + model + "\",\"manufacturer\":\"xtreme house\"";
  if (area.length()) p += String(",\"suggested_area\":\"") + area + "\"";
  return p + "}}";
}

#endif
