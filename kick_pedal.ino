/*
  Air-drums kick pedal
  MakerBoard (ESP32) + MPU-6050 IMU on the foot

  A kick is a sudden spike in acceleration, above the steady 1 g of gravity.
  Strap the IMU to the top of the shoe and tap the floor. Each detected kick
  sends "KICK" over USB serial at 115200 baud for the Processing sound sketch.

  Wiring (MPU-6050 / GY-521):
    VCC -> 3.3V
    GND -> GND
    SDA -> GPIO 21
    SCL -> GPIO 22
  Leave AD0 unconnected or tied to GND (I2C address 0x68).
 v  ffff
  While tuning, watch "delta" in Serial Monitor at 115200 baud.
  Set KICK_DELTA_G a bit below the number you see on a real tap.
*/

#include <Wire.h>

// --- pins -------------------------------------------------
static const int SDA_PIN = 21;
static const int SCL_PIN = 22;
// --- MPU-6050 ---------------------------------------------
static const uint8_t MPU_ADDR_PRIMARY = 0x68;
static const uint8_t MPU_ADDR_ALT = 0x69;
static const uint8_t REG_PWR_MGMT_1 = 0x6B;
static const uint8_t REG_ACCEL_CONFIG = 0x1C;
static const uint8_t REG_ACCEL_XOUT_H = 0x3B;
// ACCEL_CONFIG = 0x10 selects +/- 8 g. Sensitivity is 4096 counts per g.
static const float ACCEL_LSB_PER_G = 4096.0f;

// --- kick detector (tune these) ---------------------------
// How many g above the resting level counts as a tap.
static const float KICK_DELTA_G = 1.2f;
// Ignore further spikes for this long, so one tap is one hit.
static const unsigned long COOLDOWN_MS = 180;
// Sample about 200 times a second.
static const unsigned long SAMPLE_MS = 5;

uint8_t mpuAddr = MPU_ADDR_PRIMARY;
float baselineG = 1.0f;
bool armed = false;
unsigned long lastKickMs = 0;
unsigned long lastSampleMs = 0;
int kickCount = 0;

bool writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(mpuAddr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool mpuPresent(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

// ax, ay, az in g. Returns false if the read fails.
bool readAccelG(float &ax, float &ay, float &az) {
  Wire.beginTransmission(mpuAddr);
  Wire.write(REG_ACCEL_XOUT_H);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(mpuAddr, (uint8_t)6) != 6) {
    return false;
  }

  int16_t rawX = (Wire.read() << 8) | Wire.read();
  int16_t rawY = (Wire.read() << 8) | Wire.read();
  int16_t rawZ = (Wire.read() << 8) | Wire.read();

  ax = rawX / ACCEL_LSB_PER_G;
  ay = rawY / ACCEL_LSB_PER_G;
  az = rawZ / ACCEL_LSB_PER_G;
  return true;
}

float magnitudeG(float ax, float ay, float az) {
  return sqrtf(ax * ax + ay * ay + az * az);
}

void setup() {
  Serial.begin(115200);

  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);

  if (!mpuPresent(MPU_ADDR_PRIMARY) && mpuPresent(MPU_ADDR_ALT)) {
    mpuAddr = MPU_ADDR_ALT;
  }

  if (!mpuPresent(mpuAddr)) {
    Serial.println("MPU-6050 not found. Check 3.3V, GND, SDA=21, SCL=22.");
    while (true) {
      delay(500);
    }
  }

  // Wake the chip (it boots asleep) and set the accel to +/- 8 g
  // so a hard stomp does not clip at +/- 2 g.
  writeReg(REG_PWR_MGMT_1, 0x00);
  delay(50);
  writeReg(REG_ACCEL_CONFIG, 0x10);
  delay(50);

  // Learn the resting acceleration (about 1 g) before listening for kicks.
  float sum = 0.0f;
  int got = 0;
  for (int i = 0; i < 40; i++) {
    float ax, ay, az;
    if (readAccelG(ax, ay, az)) {
      sum += magnitudeG(ax, ay, az);
      got++;
    }
    delay(10);
  }
  if (got > 0) {
    baselineG = sum / got;
  }
  armed = true;

  Serial.print("Ready. Resting magnitude ");
  Serial.print(baselineG, 2);
  Serial.println(" g. Tap your foot.");
  Serial.println("Hold the foot still for the first second.");

}

void loop() {
  unsigned long now = millis();
  if (now - lastSampleMs < SAMPLE_MS) {
    return;
  }
  lastSampleMs = now;

  float ax, ay, az;
  if (!readAccelG(ax, ay, az)) {
    return;
  }

  float mag = magnitudeG(ax, ay, az);
  float delta = mag - baselineG;
  bool cooling = (now - lastKickMs) < COOLDOWN_MS;

  if (armed && !cooling && delta >= KICK_DELTA_G) {
    lastKickMs = now;
    kickCount++;
    Serial.println("KICK");
    Serial.print("Hit ");
    Serial.print(kickCount);
    Serial.print("  delta ");
    Serial.print(delta, 2);
    Serial.println(" g");
    return;
  }

  // Follow slow changes (shifting the shoe) only while the signal is quiet,
  // so a kick does not drag the baseline up with it.
  if (!cooling && fabsf(delta) < (KICK_DELTA_G * 0.4f)) {
    baselineG = baselineG * 0.98f + mag * 0.02f;
  }

  // Print a line a few times a second so you can tune KICK_DELTA_G.
  static unsigned long lastPrint = 0;
  if (now - lastPrint > 200) {
    lastPrint = now;
    Serial.print("mag ");
    Serial.print(mag, 2);
    Serial.print("  baseline ");
    Serial.print(baselineG, 2);
    Serial.print("  delta ");
    Serial.println(delta, 2);
  }
}
