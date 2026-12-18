/*
 * FLOW v1.0 - Ultra-Minimalist IR-Only Firmware for M5Stick3S
 * Features:
 *   - Pixel Wave Boot Animation via M5.Display
 *   - Zero Wi-Fi / BT bloat (instant boot, max battery)
 *   - TV Power ON/OFF toggle across major IR protocols
 *
 * Libraries required:
 *   - M5Unified
 *   - IRremoteESP8266 (IRsend)
 */

#include <M5Unified.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>

// M5Stick3S built-in IR emitter pin (adjust if using an external IR hat)
const uint16_t kIrLedPin = 46;
IRsend irsend(kIrLedPin);

struct TVProfile {
  const char* name;
  const char* proto;
  uint64_t code;
  uint16_t bits;
};

const TVProfile tvProfiles[] = {
  { "UNIVERSAL", "MULTI-TX", 0x20DF10EF, 32 }, // Sweeps NEC/Samsung/Sony
  { "SAMSUNG",   "NEC/SAM",  0xE0E040BF, 32 },
  { "LG",        "NEC",      0x20DF10EF, 32 },
  { "SONY",      "SIRC-12",  0xA90,      12 },
  { "PANASONIC", "KASEIKYO", 0x40040100BCBD, 48 },
  { "TCL",       "NEC",      0xF00F22DD, 32 }
};

const int numProfiles = sizeof(tvProfiles) / sizeof(tvProfiles[0]);
int currentProfile = 0;

// ---------------------------------------------------------
// Pixel Wave Boot Animation (240x135 landscape)
// ---------------------------------------------------------
void playPixelWaveBoot() {
  const int W = M5.Display.width();
  const int H = M5.Display.height();
  const int block = 6; // Crisp pixel grid size

  for (int frame = 0; frame < 55; frame++) {
    M5.Display.startWrite();
    for (int y = 0; y < H; y += block) {
      for (int x = 0; x < W; x += block) {
        float wave = sinf((x * 0.08f) - (frame * 0.28f)) +
                     cosf((y * 0.12f) + (frame * 0.18f));
        if (wave > 0.85f) {
          M5.Display.fillRect(x, y, block - 1, block - 1, TFT_CYAN);
        } else if (wave > 0.25f) {
          M5.Display.fillRect(x, y, block - 1, block - 1, 0x0359); // Deep electric blue
        } else {
          M5.Display.fillRect(x, y, block - 1, block - 1, TFT_BLACK);
        }
      }
    }

    // Fade/glitch in "FLOW" title near the end of the wave
    if (frame > 22) {
      M5.Display.setTextDatum(MC_DATUM);
      M5.Display.setTextSize(4);
      M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
      M5.Display.drawString("FLOW", W / 2, H / 2 - 4);
      M5.Display.setTextSize(1);
      M5.Display.setTextColor(TFT_CYAN, TFT_BLACK);
      M5.Display.drawString("IR-ONLY v1.0", W / 2, H / 2 + 24);
    }
    M5.Display.endWrite();
    delay(25);
  }
  delay(300);
}

// ---------------------------------------------------------
// Minimal UI Screen
// ---------------------------------------------------------
void drawMenu(const char* statusMsg = "READY") {
  M5.Display.fillScreen(TFT_BLACK);
  const int W = M5.Display.width();
  const int H = M5.Display.height();

  // Header
  M5.Display.setTextSize(1);
  M5.Display.setTextDatum(TL_DATUM);
  M5.Display.setTextColor(TFT_CYAN);
  M5.Display.drawString("FLOW v1.0", 8, 6);
  M5.Display.setTextDatum(TR_DATUM);
  M5.Display.setTextColor(TFT_GREEN);
  M5.Display.printf("BAT %d%%", M5.Power.getBatteryLevel());

  M5.Display.drawLine(0, 20, W, 20, 0x0359);

  // Selected TV Brand
  M5.Display.setTextDatum(MC_DATUM);
  M5.Display.setTextSize(3);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.drawString(tvProfiles[currentProfile].name, W / 2, H / 2 - 8);

  // Protocol & Status
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(TFT_CYAN);
  M5.Display.drawString(tvProfiles[currentProfile].proto, W / 2, H / 2 + 20);
  M5.Display.setTextColor(statusMsg[0] == 'T' ? TFT_ORANGE : TFT_DARKGREY);
  M5.Display.drawString(statusMsg, W / 2, H / 2 + 36);

  // Footer
  M5.Display.drawLine(0, H - 18, W, H - 18, 0x2104);
  M5.Display.setTextDatum(BL_DATUM);
  M5.Display.setTextColor(TFT_LIGHTGREY);
  M5.Display.drawString("[A] POWER", 8, H - 4);
  M5.Display.setTextDatum(BR_DATUM);
  M5.Display.drawString("[B] NEXT", W - 8, H - 4);
}

// ---------------------------------------------------------
// Send IR TV Power Signal
// ---------------------------------------------------------
void sendTVPower() {
  drawMenu("TX IR PULSE...");
  const TVProfile& p = tvProfiles[currentProfile];

  if (currentProfile == 0) {
    // Universal sweep: Samsung, LG, Sony
    irsend.sendSAMSUNG(0xE0E040BF, 32);
    delay(40);
    irsend.sendNEC(0x20DF10EF, 32);
    delay(40);
    irsend.sendSony(0xA90, 12, 2);
  } else if (strcmp(p.name, "SAMSUNG") == 0) {
    irsend.sendSAMSUNG(p.code, p.bits);
  } else if (strcmp(p.name, "SONY") == 0) {
    irsend.sendSony(p.code, p.bits, 2);
  } else if (strcmp(p.name, "PANASONIC") == 0) {
    irsend.sendPanasonic64(p.code);
  } else {
    irsend.sendNEC(p.code, p.bits);
  }

  delay(220);
  drawMenu("READY");
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(1); // Landscape 240x135
  irsend.begin();

  playPixelWaveBoot();
  drawMenu("READY");
}

void loop() {
  M5.update();

  if (M5.BtnA.wasPressed()) {
    sendTVPower();
  }
  if (M5.BtnB.wasPressed()) {
    currentProfile = (currentProfile + 1) % numProfiles;
    drawMenu("READY");
  }
  delay(15);
}