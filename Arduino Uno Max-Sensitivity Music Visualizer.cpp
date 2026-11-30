/*
 * Arduino Uno Music Visualizer (Max Piezo Sensitivity)
 *
 * Project Description:
 *   Reads ambient music/sound from a standalone external speaker using a passive
 *   piezo buzzer/disc wired to A0. Displays a "SOUND LEVEL" header with live
 *   percentage and 8 dancing equalizer bars on a 0.96" I2C SSD1306 OLED, and
 *   drives a Blue LED on D9 during high sound peaks.
 *
 * Wiring Summary:
 *   - 0.96" OLED: VCC -> 5V, GND -> GND, SDA -> A4, SCL -> A5
 *   - Piezo Disc: (+) -> A0, (-) -> GND, plus 1M Ohm resistor between A0 and GND
 *   - Blue LED:   (+) -> 220 Ohm resistor -> D9, (-) -> GND
 *   - Speaker:    Separate external audio source (not electrically connected)
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// --- Pin Definitions ---
const int PIEZO_PIN    = A0; // Piezo (+) input
const int BLUE_LED_PIN = 9;  // Blue LED (+) PWM pin

// --- Maximum Sensitivity Tuning ---
#define NUM_BARS 8
const int SAMPLE_WINDOW = 25; // 25ms audio capture window (~40 FPS)
const int NOISE_FLOOR   = 2;  // Minimal floor so faint sounds still register
const int MAX_PEAK      = 45; // Low ceiling for maximum sensitivity (1.1V internal ref)
const int LED_THRESHOLD = 55; // Sound % (0-100) where the Blue LED lights up

uint8_t barHeights[NUM_BARS];
const float barWeights[NUM_BARS] = {0.78, 0.96, 1.00, 0.88, 0.94, 1.00, 0.82, 0.68};

void setup() {
  pinMode(BLUE_LED_PIN, OUTPUT);
  digitalWrite(BLUE_LED_PIN, LOW);

  // Switch ADC reference from 5.0V to 1.1V INTERNAL on Arduino Uno (ATmega328P)
  // This boosts piezo sensitivity by ~4.5x for picking up airborne/surface sound
  analogReference(INTERNAL);

  // Discard first few readings after changing analogReference
  for (int i = 0; i < 10; i++) {
    analogRead(PIEZO_PIN);
  }

  Wire.begin();
  Wire.setClock(400000); // 400kHz I2C for fast, responsive bar animation

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for (;;); // Halt if OLED is not detected at 0x3C
  }

  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);

  for (int i = 0; i < NUM_BARS; i++) {
    barHeights[i] = 2;
  }
}

void loop() {
  // 1. Sample Peak-to-Peak voltage from the Piezo sensor
  unsigned long startMillis = millis();
  int signalMax = 0;
  int signalMin = 1023;

  while (millis() - startMillis < SAMPLE_WINDOW) {
    int sample = analogRead(PIEZO_PIN);
    if (sample > signalMax) signalMax = sample;
    if (sample < signalMin) signalMin = sample;
  }

  int peakToPeak = signalMax - signalMin;
  if (peakToPeak <= NOISE_FLOOR) {
    peakToPeak = 0;
  } else {
    peakToPeak -= NOISE_FLOOR;
  }

  // Map amplified piezo signal to 0 - 100%
  int levelPercent = map(constrain(peakToPeak, 0, MAX_PEAK), 0, MAX_PEAK, 0, 100);

  // 2. Drive Blue LED on high sound peaks
  if (levelPercent >= LED_THRESHOLD) {
    int brightness = map(levelPercent, LED_THRESHOLD, 100, 150, 255);
    analogWrite(BLUE_LED_PIN, brightness);
  } else {
    analogWrite(BLUE_LED_PIN, 0);
  }

  // 3. Calculate bar heights with fast attack and smooth falloff
  const int topMargin = 15;
  const int maxBarHeight = SCREEN_HEIGHT - topMargin - 2;

  for (int i = 0; i < NUM_BARS; i++) {
    int targetHeight = 2;

    if (levelPercent > 0) {
      float jitter = random(82, 118) / 100.0;
      targetHeight = (int)((levelPercent / 100.0) * maxBarHeight * barWeights[i] * jitter);
      targetHeight = constrain(targetHeight, 2, maxBarHeight);
    }

    if (targetHeight > barHeights[i]) {
      barHeights[i] = targetHeight;
    } else if (barHeights[i] > 2) {
      barHeights[i] = max(2, barHeights[i] - 3);
    }
  }

  // 4. Render OLED interface ("SOUND LEVEL" + percentage + divider + 8 bars)
  display.clearDisplay();

  display.setCursor(2, 1);
  display.print(F("SOUND LEVEL"));

  display.setCursor(98, 1);
  if (levelPercent < 10) display.print(' ');
  if (levelPercent < 100) display.print(' ');
  display.print(levelPercent);
  display.print('%');

  display.drawFastHLine(0, 11, SCREEN_WIDTH, WHITE);

  int slotWidth = SCREEN_WIDTH / NUM_BARS; // 16px per slot
  int barWidth  = slotWidth - 4;           // 12px wide bars with 4px spacing

  for (int i = 0; i < NUM_BARS; i++) {
    int x = i * slotWidth + 2;
    int y = SCREEN_HEIGHT - barHeights[i] - 1;
    display.fillRect(x, y, barWidth, barHeights[i], WHITE);
  }

  display.display();
}