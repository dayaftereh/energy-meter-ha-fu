// Compile/link API probe for the isolated ota_lab PlatformIO environment only.
// No update server endpoint is exposed; never run this from firmware V1.2.3.
#if defined(ENERGY_METER_OTA_LAB)
#include <Arduino.h>
#include <Updater.h>
#include <LittleFS.h>
extern "C" bool ota_lab_updater_api_probe(Stream& image, size_t bytes) {
  // Not called by the firmware. This function merely verifies library compatibility.
  if (!Update.begin(bytes)) return false;
  size_t written = Update.writeStream(image);
  if (written != bytes) {
    Update.end(false);
    return false;
  }
  return Update.end();
}
#endif
