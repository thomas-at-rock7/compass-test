#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_LIS2MDL.h>

// STEMMA QT wiring to Pico default Wire (I2C0):
//   SDA -> GPIO4 (pin 6)
//   SCL -> GPIO5 (pin 7)
//   VIN -> 3V3   (pin 36)
//   GND -> GND   (pin 38, or any GND)

Adafruit_LIS2MDL mag = Adafruit_LIS2MDL(12345);

const char *cardinal(float heading) {
  static const char *dirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int idx = (int)((heading + 22.5) / 45.0) % 8;
  return dirs[idx];
}

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    delay(10);
  }

  if (!mag.begin()) {
    Serial.println("Could not find LIS2MDL, check wiring!");
    while (1) {
      delay(10);
    }
  }

  Serial.println("LIS2MDL found, streaming heading...");
}

void loop() {
  sensors_event_t event;
  mag.getEvent(&event);

  float heading = atan2(event.magnetic.y, event.magnetic.x) * 180.0 / PI;
  if (heading < 0) {
    heading += 360;
  }

  Serial.print("X: ");
  Serial.print(event.magnetic.x, 1);
  Serial.print(" Y: ");
  Serial.print(event.magnetic.y, 1);
  Serial.print(" Z: ");
  Serial.print(event.magnetic.z, 1);
  Serial.print(" uT  Heading: ");
  Serial.print(heading, 1);
  Serial.print(" deg (");
  Serial.print(cardinal(heading));
  Serial.println(")");

  delay(200);
}
