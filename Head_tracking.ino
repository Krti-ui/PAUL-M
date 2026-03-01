#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <LedControl.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();
#define SERVOMIN  150
#define SERVOMAX  600
#define PAN_CHAN  1
#define TILT_CHAN 0

float currPan = 90.0, currTilt = 90.0;
int targetPan = 90, targetTilt = 90;
const float smoothingFactor = 0.05;
const float MAX_SERVO_STEP  = 2.0;
unsigned long lastServoUpdate = 0;

#define DIN_PIN 12
#define CS_PIN  10
#define CLK_PIN 11
LedControl lc = LedControl(DIN_PIN, CLK_PIN, CS_PIN, 2);

byte eyeOpen[8] = {
  B00111100,
  B01111110,
  B11000011,
  B11000011,
  B11000011,
  B11000011,
  B01111110,
  B00111100
};

byte eyeClosed[8] = {
  B00000000,
  B00000000,
  B00000000,
  B11111111,
  B11111111,
  B00000000,
  B00000000,
  B00000000
};

byte eyeLeft[8] = {
  B00111100,
  B01111110,
  B11000011,
  B11100001,
  B11100001,
  B11000011,
  B01111110,
  B00111100
};

byte eyeRight[8] = {
  B00111100,
  B01111110,
  B11000011,
  B10000111,
  B10000111,
  B11000011,
  B01111110,
  B00111100
};

byte eyeUp[8] = {
  B00111100,
  B01111110,
  B11111111,
  B11111111,
  B11000011,
  B11000011,
  B01111110,
  B00111100
};

byte eyeDown[8] = {
  B00111100,
  B01111110,
  B11000011,
  B11000011,
  B11111111,
  B11111111,
  B01111110,
  B00111100
};

unsigned long lastBlinkTime  = 0;
unsigned long lastGazeUpdate = 0;
const int blinkInterval = 5000;
const int blinkDuration = 150;
const int gazeInterval  = 100;
bool isBlinking = false;
int lastGaze = 0;

#define GAZE_THRESHOLD 20

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(20);

  pwm.begin();
  pwm.setPWMFreq(60);
  updateServo(PAN_CHAN,  currPan);
  updateServo(TILT_CHAN, currTilt);

  lc.shutdown(0, false);
  lc.shutdown(1, false);
  lc.setIntensity(0, 5);
  lc.setIntensity(1, 5);
  lc.clearDisplay(0);
  lc.clearDisplay(1);

  drawEyes(eyeOpen);
}

void loop() {
  if (Serial.available() > 0) {
    String data = Serial.readStringUntil('\n');
    int pIdx = data.indexOf('P');
    int tIdx = data.indexOf('T');
    if (pIdx != -1 && tIdx != -1) {
      targetPan  = data.substring(pIdx + 1, tIdx).toInt();
      targetTilt = data.substring(tIdx + 1).toInt();
    }
  }

  if (millis() - lastServoUpdate >= 15) {
    lastServoUpdate = millis();

    if (abs(currPan - targetPan) > 0.5) {
      float panStep = (targetPan - currPan) * smoothingFactor;
      panStep = constrain(panStep, -MAX_SERVO_STEP, MAX_SERVO_STEP);
      currPan += panStep;
      updateServo(PAN_CHAN, currPan);
    }

    if (abs(currTilt - targetTilt) > 0.5) {
      float tiltStep = (targetTilt - currTilt) * smoothingFactor;
      tiltStep = constrain(tiltStep, -MAX_SERVO_STEP, MAX_SERVO_STEP);
      currTilt += tiltStep;
      updateServo(TILT_CHAN, currTilt);
    }
  }

  if (!isBlinking && (millis() - lastBlinkTime >= blinkInterval)) {
    isBlinking = true;
    lastBlinkTime = millis();
    drawEyes(eyeClosed);
  } else if (isBlinking && (millis() - lastBlinkTime >= blinkDuration)) {
    isBlinking = false;
    lastBlinkTime = millis();
    lastGaze = -1;  // Force gaze redraw after blink opens
    drawEyes(eyeOpen);
  }

  if (!isBlinking && (millis() - lastGazeUpdate >= gazeInterval)) {
    lastGazeUpdate = millis();

    float panDiff  = currPan  - 90.0;
    float tiltDiff = currTilt - 90.0;

    int newGaze = 0;

    if (abs(panDiff) > abs(tiltDiff)) {
      if (panDiff < -GAZE_THRESHOLD)     newGaze = 1;  // left
      else if (panDiff > GAZE_THRESHOLD) newGaze = 2;  // right
    } else {
      if (tiltDiff > GAZE_THRESHOLD)      newGaze = 3;  // up
      else if (tiltDiff < -GAZE_THRESHOLD) newGaze = 4; // down
    }

    if (newGaze != lastGaze) {
      lastGaze = newGaze;
      switch (newGaze) {
        case 0: drawEyes(eyeOpen);  break;
        case 1: drawEyes(eyeLeft);  break;
        case 2: drawEyes(eyeRight); break;
        case 3: drawEyes(eyeUp);    break;
        case 4: drawEyes(eyeDown);  break;
      }
    }
  }
}

void updateServo(uint8_t channel, float angle) {
  angle = constrain(angle, 0, 180);
  int pulse = map(angle, 0, 180, SERVOMIN, SERVOMAX);
  pwm.setPWM(channel, 0, pulse);
}

void drawEyes(byte pattern[8]) {
  for (int row = 0; row < 8; row++) {
    lc.setRow(0, row, pattern[row]);
    lc.setRow(1, row, pattern[row]);
  }
}