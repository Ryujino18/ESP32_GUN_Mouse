#include <BleConnectionStatus.h>
#include <BleMouse.h>

#include <Wire.h>
#include <MPU6050.h>
#include <BleMouse.h>

MPU6050 mpu;
BleMouse bleMouse("ESP32 Gun", "ESP32", 100);

#define BUTTON_PIN      4
#define SAMPLE_RATE_MS  4

// ── Paste your values from the dashboard above ────────────────────────────
#define SENSITIVITY     14.0f
#define X_TRIM          1.00f   // >1.0 = faster X, <1.0 = slower X
#define Y_TRIM          1.00f
#define ACCEL_POWER     1.6f
#define DEADZONE_DPS    0.250f
#define KALMAN_Q        0.0010f
#define KALMAN_R        0.030f
// ─────────────────────────────────────────────────────────────────────────

float gyroX_offset = 0, gyroY_offset = 0;

struct Kalman {
  float Q, R, P = 1.0f, x = 0.0f;
  Kalman(float q, float r) : Q(q), R(r) {}
  float update(float z) {
    P += Q;
    float K = P / (P + R);
    x += K * (z - x);
    P *= (1.0f - K);
    return x;
  }
};

Kalman kalX(KALMAN_Q, KALMAN_R);
Kalman kalY(KALMAN_Q, KALMAN_R);

// Sub-pixel accumulators — carry fractional pixels between frames
// This is the #1 fix for "tiny movements feel dead"
float accumX = 0.0f, accumY = 0.0f;

// ── Multi-pass calibration with thermal stabilisation ────────────────────
void calibrateGyro() {
  Serial.println("\n=== CALIBRATION — place flat, don't touch ===");

  // Pass 1: coarse — warm up the gyro thermal steady state
  Serial.println("Warming up (2s)...");
  for (int i = 0; i < 500; i++) {
    int16_t ax,ay,az,gx,gy,gz;
    mpu.getMotion6(&ax,&ay,&az,&gx,&gy,&gz);
    delay(4);
  }

  // Pass 2: fine — 3000 samples at full rate
  const int N = 3000;
  Serial.println("Sampling...");
  double sumX=0, sumY=0, sumX2=0, sumY2=0;

  for (int i = 0; i < N; i++) {
    int16_t ax,ay,az,gx,gy,gz;
    mpu.getMotion6(&ax,&ay,&az,&gx,&gy,&gz);
    sumX  += gx;   sumY  += gy;
    sumX2 += (double)gx*gx;
    sumY2 += (double)gy*gy;
    delay(2);
  }

  gyroX_offset = sumX / N;
  gyroY_offset = sumY / N;

  float varX = (sumX2/N) - gyroX_offset*gyroX_offset;
  float varY = (sumY2/N) - gyroY_offset*gyroY_offset;

  Serial.printf("Offset  X=%.3f  Y=%.3f\n", gyroX_offset, gyroY_offset);
  Serial.printf("Noise   X=%.1f  Y=%.1f  %s\n", varX, varY,
    (varX>3000||varY>3000) ? "!! REDO — device was moving" : "OK");

  // Pass 3: residual drift check — 200 samples to confirm offset is stable
  double check=0;
  for (int i=0; i<200; i++){
    int16_t ax,ay,az,gx,gy,gz;
    mpu.getMotion6(&ax,&ay,&az,&gx,&gy,&gz);
    check += fabsf((gx - gyroX_offset)/65.5f);
    delay(2);
  }
  float residual = check / 200.0f;
  Serial.printf("Residual drift: %.4f dps  %s\n", residual,
    residual < 0.15f ? "Excellent" : residual < 0.35f ? "Good" : "Acceptable");
  Serial.println("=== Done ===\n");
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  Wire.setClock(400000);

  mpu.initialize();
  mpu.setDLPFMode(MPU6050_DLPF_BW_42);
  mpu.setFullScaleGyroRange(MPU6050_GYRO_FS_500);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  bleMouse.begin();

  delay(3000);
  calibrateGyro();
}

float applyCurve(float dps) {
  float s = (dps < 0) ? -1.0f : 1.0f;
  return s * powf(fabsf(dps), ACCEL_POWER);
}

void loop() {
  if (!bleMouse.isConnected()) { delay(100); return; }

  uint32_t t0 = micros();

  int16_t ax,ay,az,gx,gy,gz;
  mpu.getMotion6(&ax,&ay,&az,&gx,&gy,&gz);

  float dpsX = (gx - gyroX_offset) / 65.5f;
  float dpsY = (gy - gyroY_offset) / 65.5f;

  // Soft deadzone — ramps out smoothly instead of hard cutoff
  // avoids the "stutter at low speed" artifact
  const float DZ = DEADZONE_DPS;
  const float DZ_FADE = DZ * 1.5f;
  auto softDZ = [&](float v) -> float {
    float av = fabsf(v);
    if (av < DZ) return 0.0f;
    if (av < DZ_FADE) return v * ((av - DZ) / (DZ_FADE - DZ));
    return v;
  };
  dpsX = softDZ(dpsX);
  dpsY = softDZ(dpsY);

  // Kalman
  float filtX = kalX.update(dpsX);
  float filtY = kalY.update(dpsY);

  // Sensitivity + per-axis trim + acceleration curve
  const float dt = SAMPLE_RATE_MS / 1000.0f;
  float fX = applyCurve(filtY) * SENSITIVITY * X_TRIM * dt;  // gyroY → mouseX
  float fY = applyCurve(filtX) * SENSITIVITY * Y_TRIM * dt;  // gyroX → mouseY

  fX = constrain(fX, -50.0f, 50.0f);
  fY = constrain(fY, -50.0f, 50.0f);

  // Sub-pixel accumulator — no movement is lost to rounding
  accumX += fX;
  accumY += fY;

  int8_t moveX = (int8_t)accumX;
  int8_t moveY = (int8_t)accumY;
  accumX -= moveX;   // keep the fractional remainder
  accumY -= moveY;

  bleMouse.move(-moveX, moveY);

  // Debounced button
  static bool     lastBtn = HIGH;
  static uint32_t btnMs   = 0;
  bool cur = digitalRead(BUTTON_PIN);
  if (cur != lastBtn && millis() - btnMs > 30) {
    if (cur == LOW) bleMouse.click(MOUSE_LEFT);
    lastBtn = cur; btnMs = millis();
  }

  uint32_t elapsed = (micros() - t0) / 1000;
  if (elapsed < SAMPLE_RATE_MS) delay(SAMPLE_RATE_MS - elapsed);
}