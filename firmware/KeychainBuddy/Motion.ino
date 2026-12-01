static bool refValid = false;
static float refRoll = 0, refPitch = 0;
static unsigned long downSince = 0;
static bool mpuOk = false;

static void mpuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

void motionInit() {
  mpuWrite(0x6B, 0x00);
  mpuWrite(0x1A, 0x03);
  mpuWrite(0x1C, 0x00);
  Wire.beginTransmission(MPU_ADDR);
  mpuOk = Wire.endTransmission() == 0;
}

void motionResetRef() {
  refValid = false;
}

void motionResetFaceDown() {
  downSince = 0;
  motion.faceDown = false;
}

void motionUpdate() {
  static unsigned long last = 0, shakeAt = 0;
  static int lowCount = 0;
  motion.shake = false;
  motion.freefall = false;
  if (!mpuOk || !tick(last, MOTION_MS)) return;

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return;
  if (Wire.requestFrom((int)MPU_ADDR, (int)6) != 6) return;
  int16_t rx = (Wire.read() << 8) | Wire.read();
  int16_t ry = (Wire.read() << 8) | Wire.read();
  int16_t rz = (Wire.read() << 8) | Wire.read();

  motion.ax = rx / 16384.0f;
  motion.ay = ry / 16384.0f;
  motion.az = rz / 16384.0f;
  motion.mag = sqrtf(motion.ax * motion.ax + motion.ay * motion.ay + motion.az * motion.az);
  unsigned long now = millis();

  if (motion.mag > SHAKE_G && now - shakeAt > 800) {
    motion.shake = true;
    shakeAt = now;
  }
  lowCount = motion.mag < FREEFALL_G ? lowCount + 1 : 0;
  if (lowCount == 2) motion.freefall = true;

  if (motion.az * Z_SIGN < -FACEDOWN_G) {
    if (!downSince) downSince = now;
    motion.faceDown = now - downSince >= FACEDOWN_MS;
  } else {
    downSince = 0;
    motion.faceDown = false;
  }

  if (fabsf(motion.mag - 1.0f) < 0.25f) {
    float roll = atan2f(motion.ax, sqrtf(motion.ay * motion.ay + motion.az * motion.az)) * 57.2958f;
    float pitch = atan2f(motion.ay, sqrtf(motion.ax * motion.ax + motion.az * motion.az)) * 57.2958f;
    if (!refValid) {
      refRoll = roll;
      refPitch = pitch;
      refValid = true;
    }
    refRoll += (roll - refRoll) * 0.01f;
    refPitch += (pitch - refPitch) * 0.01f;
    float dr = (roll - refRoll) * TILT_X_SIGN;
    float dp = (pitch - refPitch) * TILT_Y_SIGN;
    motion.tiltX = dr > TILT_DEG ? 1 : (dr < -TILT_DEG ? -1 : 0);
    motion.tiltY = dp > TILT_DEG ? 1 : (dp < -TILT_DEG ? -1 : 0);
  }
}
