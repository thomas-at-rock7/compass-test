#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_LIS2MDL.h>

// STEMMA QT wiring to Pico default Wire (I2C0):
//   SDA -> GPIO4 (pin 6)
//   SCL -> GPIO5 (pin 7)
//   VIN -> 3V3   (pin 36)
//   GND -> GND   (pin 38, or any GND)

Adafruit_LIS2MDL mag = Adafruit_LIS2MDL(12345);

// Hard-iron offsets (uT), subtracted from raw readings. Persisted in
// flash-backed EEPROM; recalibrate any time by sending 'c' over serial.
struct Calibration {
  uint32_t magic;
  float offsetX;
  float offsetY;
  float offsetZ;
};

const uint32_t CAL_MAGIC = 0x4C49534D;  // "LISM"
const int CAL_EEPROM_ADDR = 0;
const unsigned long CAL_DURATION_MS = 20000;

Calibration cal = {0, 0.0f, 0.0f, 0.0f};

// Exponential moving average of the raw field vector. Smoothing the vector
// components (not the heading) avoids glitches at the 0/360 degree wrap.
const float EMA_ALPHA = 0.15f;
const unsigned long SAMPLE_INTERVAL_MS = 20;
const unsigned long PRINT_INTERVAL_MS = 200;
float emaX = 0, emaY = 0, emaZ = 0;
bool emaInitialized = false;

// Min/max of the reported heading since boot or the last 'r' reset.
float headingMin = 0, headingMax = 0;
bool headingRangeInitialized = false;

// 5-second rolling average heading. Averages the corrected field vector
// (one entry per printed reading) rather than the angle, so it is
// well-behaved across the 0/360 degree wrap.
const int ROLL_SAMPLES = 5000 / PRINT_INTERVAL_MS;
float rollX[ROLL_SAMPLES], rollY[ROLL_SAMPLES];
int rollIndex = 0, rollCount = 0;

const char *cardinal(float heading) {
  static const char *dirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int idx = (int)((heading + 22.5) / 45.0) % 8;
  return dirs[idx];
}

void printOffsets() {
  Serial.print("Hard-iron offsets (uT): X=");
  Serial.print(cal.offsetX, 1);
  Serial.print(" Y=");
  Serial.print(cal.offsetY, 1);
  Serial.print(" Z=");
  Serial.println(cal.offsetZ, 1);
}

void loadCalibration() {
  Calibration stored;
  EEPROM.get(CAL_EEPROM_ADDR, stored);
  if (stored.magic == CAL_MAGIC) {
    cal = stored;
    Serial.println("Loaded calibration from flash.");
    printOffsets();
  } else {
    Serial.println("No stored calibration - readings are UNCALIBRATED.");
    Serial.println("Send 'c' over serial to calibrate.");
  }
}

void saveCalibration() {
  cal.magic = CAL_MAGIC;
  EEPROM.put(CAL_EEPROM_ADDR, cal);
  EEPROM.commit();
  Serial.println("Calibration saved to flash.");
}

// Collect min/max on each axis while the user rotates the sensor through
// all orientations, then take the midpoint as the hard-iron offset.
void runCalibration() {
  Serial.println();
  Serial.println("=== Hard-iron calibration ===");
  Serial.println("Slowly rotate the sensor through ALL orientations");
  Serial.println("(full circles flat, on its side, and end over end)...");

  float minV[3] = {1e6, 1e6, 1e6};
  float maxV[3] = {-1e6, -1e6, -1e6};

  unsigned long start = millis();
  unsigned long lastReport = 0;
  while (millis() - start < CAL_DURATION_MS) {
    sensors_event_t event;
    mag.getEvent(&event);
    float v[3] = {event.magnetic.x, event.magnetic.y, event.magnetic.z};
    for (int i = 0; i < 3; i++) {
      minV[i] = min(minV[i], v[i]);
      maxV[i] = max(maxV[i], v[i]);
    }

    unsigned long elapsed = millis() - start;
    if (elapsed - lastReport >= 5000) {
      lastReport = elapsed;
      Serial.print((CAL_DURATION_MS - elapsed) / 1000);
      Serial.println("s remaining...");
    }
    delay(20);
  }

  cal.offsetX = (maxV[0] + minV[0]) / 2;
  cal.offsetY = (maxV[1] + minV[1]) / 2;
  cal.offsetZ = (maxV[2] + minV[2]) / 2;

  Serial.println("Calibration complete.");
  printOffsets();

  // Sanity check: with good coverage each axis should span roughly twice
  // Earth's field strength (~25-65 uT depending on location).
  for (int i = 0; i < 3; i++) {
    if (maxV[i] - minV[i] < 30.0f) {
      Serial.print("WARNING: axis ");
      Serial.print("XYZ"[i]);
      Serial.println(" saw a small range - rotate more fully and recalibrate.");
    }
  }

  saveCalibration();
  Serial.println();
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

  // 50 Hz gives plenty of samples to average between 5 Hz prints.
  mag.setDataRate(LIS2MDL_RATE_50_HZ);

  mag.printSensorDetails();

  EEPROM.begin(256);
  loadCalibration();
}

void loop() {
  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 'c') {
      runCalibration();
      emaInitialized = false;
      headingRangeInitialized = false;
      rollCount = 0;
      rollIndex = 0;
    } else if (cmd == 'r') {
      headingRangeInitialized = false;
      Serial.println("Heading min/max reset.");
    }
  }

  sensors_event_t event;
  mag.getEvent(&event);

  if (!emaInitialized) {
    emaX = event.magnetic.x;
    emaY = event.magnetic.y;
    emaZ = event.magnetic.z;
    emaInitialized = true;
  } else {
    emaX += EMA_ALPHA * (event.magnetic.x - emaX);
    emaY += EMA_ALPHA * (event.magnetic.y - emaY);
    emaZ += EMA_ALPHA * (event.magnetic.z - emaZ);
  }

  static unsigned long lastPrint = 0;
  if (millis() - lastPrint < PRINT_INTERVAL_MS) {
    delay(SAMPLE_INTERVAL_MS);
    return;
  }
  lastPrint = millis();

  float x = emaX - cal.offsetX;
  float y = emaY - cal.offsetY;
  float z = emaZ - cal.offsetZ;

  // NOTE: heading is only valid with the sensor level. Tilt compensation
  // needs pitch/roll from an accelerometer, which this board doesn't have.
  // Y is negated to convert the sensor's anticlockwise angle to a clockwise
  // compass heading; flip the sign back if the board is mounted face-down.
  float heading = atan2(-y, x) * 180.0 / PI;
  if (heading < 0) {
    heading += 360;
  }

  rollX[rollIndex] = x;
  rollY[rollIndex] = y;
  rollIndex = (rollIndex + 1) % ROLL_SAMPLES;
  rollCount = min(rollCount + 1, ROLL_SAMPLES);

  float sumX = 0, sumY = 0;
  for (int i = 0; i < rollCount; i++) {
    sumX += rollX[i];
    sumY += rollY[i];
  }
  float avgHeading = atan2(-sumY, sumX) * 180.0 / PI;
  if (avgHeading < 0) {
    avgHeading += 360;
  }

  if (!headingRangeInitialized) {
    headingMin = heading;
    headingMax = heading;
    headingRangeInitialized = true;
  } else {
    headingMin = min(headingMin, heading);
    headingMax = max(headingMax, heading);
  }

  Serial.print("X: ");
  Serial.print(x, 1);
  Serial.print(" Y: ");
  Serial.print(y, 1);
  Serial.print(" Z: ");
  Serial.print(z, 1);
  Serial.print(" uT  Heading: ");
  Serial.print(heading, 1);
  Serial.print(" deg (");
  Serial.print(cardinal(heading));
  Serial.print(")  Avg(5s): ");
  Serial.print(avgHeading, 1);
  Serial.print("  Min: ");
  Serial.print(headingMin, 1);
  Serial.print(" Max: ");
  Serial.println(headingMax, 1);

  delay(SAMPLE_INTERVAL_MS);
}
