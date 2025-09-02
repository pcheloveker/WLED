#include "wled.h"

// Red Signal Effect: two red fronts moving from center towards opposite ends
static uint16_t mode_red_signal(void) {
  static int16_t leftPos = 0;
  static int16_t rightPos = 0;
  static uint32_t lastReset = 0;
  static bool isRunning = true;
  
  // Initialize positions at center
  if (leftPos == 0 && rightPos == 0) {
    leftPos = (SEGLEN - 1) / 2;
    rightPos = (SEGLEN - 1) / 2;
  }
  
  // Check if we need to reset (fires disappeared)
  if (leftPos < -10 || (uint32_t)rightPos > SEGLEN + 10) {
    if (strip.now - lastReset > 500) { // 500ms pause
      leftPos = (SEGLEN - 1) / 2;
      rightPos = (SEGLEN - 1) / 2;
      lastReset = strip.now;
      isRunning = true;
    } else {
      isRunning = false;
    }
  }
  
  if (isRunning) {
    SEGMENT.fadeToBlackBy(60); // Faster fading

    // Left front (5 LEDs)
    for (int16_t i = leftPos; i >= leftPos - 5 && i >= 0; i--) {
      SEGMENT.setPixelColor((uint16_t)i, RED);
    }

    // Right front (5 LEDs)
    for (int16_t i = rightPos; i <= rightPos + 5 && (uint32_t)i < SEGLEN; i++) {
      SEGMENT.setPixelColor((uint16_t)i, RED);
    }

    leftPos--;
    rightPos++;
  } else {
    delay(500); // Pause when not running
  }

  return 10; // Delay between frames (ms)
}

static const char _data_FX_MODE_RED_SIGNAL[] PROGMEM = "Red Signal@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class RedSignalEffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t redSignalEffectId = 255; // Will be set to actual ID after adding effect
  
 public:
  void setup() override {
    // Add the Red Signal effect and get its actual ID
    redSignalEffectId = strip.addEffect(255, &mode_red_signal, _data_FX_MODE_RED_SIGNAL);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Red Signal effect ID: "));
    DEBUG_PRINTLN(redSignalEffectId);
  }
  
  void loop() override {
    if (!enabled) return;
    
    // This effect doesn't use buttons, it's just available as a regular effect
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/red_signal"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      // Activate the effect
      strip.getSegment(0).setMode(redSignalEffectId);
      request->send(200, "application/json", "{\"status\":\"Red Signal effect activated\"}");
    });
    
    server.on(F("/red_signal"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"effect_id\":%u}",
              redSignalEffectId);
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static RedSignalEffectUsermod red_signal_effect;
REGISTER_USERMOD(red_signal_effect);
