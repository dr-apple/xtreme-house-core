// Gemeinsam für alle xtreme-house-Module: Neustart-Knopf in Home Assistant.
// Befehl: <gBase>/reboot/set (Payload egal). Die Firmware plant dann den Neustart ein.
#ifndef XTREME_HOUSE_DEVICE_BUTTON_H
#define XTREME_HOUSE_DEVICE_BUTTON_H

#include <Arduino.h>

inline String xhRebootTopic(const String &gBase) {
  return gBase + "/reboot/set";
}

inline String xhRebootDiscoveryTopic(const String &gBase) {
  return "homeassistant/button/" + gBase + "_reboot/config";
}

inline String xhRebootDiscoveryPayload(const String &gBase, const String &deviceName, const String &model,
                                       const String &area, const String &swVersion = "") {
  String p = String("{\"name\":\"Neustart\",\"unique_id\":\"") + gBase + "_reboot\",\"command_topic\":\"" +
             xhRebootTopic(gBase) +
             "\",\"payload_press\":\"PRESS\",\"entity_category\":\"config\",\"icon\":\"mdi:restart\","
             "\"device\":{\"identifiers\":[\"" +
             gBase + "\"],\"name\":\"" + deviceName + "\",\"model\":\"" + model + "\",\"manufacturer\":\"xtreme house\"";
  if (swVersion.length()) p += String(",\"sw_version\":\"") + swVersion + "\"";
  if (area.length()) p += String(",\"suggested_area\":\"") + area + "\"";
  return p + "}}";
}

#endif
